/* Host audio output: WASAPI shared mode, 44.1 kHz stereo s16, fed from a
 * lock-free single-producer/single-consumer ring.
 *
 * The emulation thread pushes mixed frames (audio_out_push) and never
 * waits.  Guest time (paced to real time at vblank by spg.c) is the master
 * clock; the audio thread (the consumer) keeps the queued audio near a
 * target latency:
 *
 *   - Target: the frames queued in the ring plus those still in the device
 *     buffer.  It starts at TARGET_BASE (50 ms), grows by TARGET_STEP on
 *     each underrun up to TARGET_MAX (100 ms), and shrinks back by half a
 *     step after each TARGET_DECAY_S seconds without an underrun.
 *   - Drift: the consumer reads the ring through a linear-interpolation
 *     resampler whose rate follows the smoothed queue error (at most
 *     MAX_ADJ = 0.5%, a pitch change of under 9 cents), so device-clock
 *     drift and small excesses are absorbed without dropping frames.
 *   - Large excess (more than SKIP_OVER over the target, e.g. the guest's
 *     catch-up burst after a host stall): the excess is skipped at once with
 *     an XFADE-frame crossfade.
 *   - Underrun (the device would run dry before the next period): what is
 *     queued is written with a short fade to zero at its end, the target
 *     grows, and output resumes faded in once the queue is back at the
 *     target.  Frames that arrived late in the meantime are skipped then, so
 *     a stall does not add latency for good.
 *   - Discontinuity (audio_out_discontinuity, called by a save-state load):
 *     the old timeline's queued frames fade out over FADE frames, silence
 *     tops the queue up to the target at once, and the new timeline fades in
 *     after it; the rate controller is reset.  (spg.c restarts the real-time
 *     schedule at the first vblank after the load, so the emulation does not
 *     owe the loaded frame's host work and keeps the queue at the target.)
 *   - The ring's hard limit (RING_MAX_FILL) is an emergency only: frames
 *     beyond it are dropped and counted.
 *
 * The stream asks WASAPI to convert 44.1 kHz s16 to the mix format
 * (AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, Windows 10+).
 *
 * ILLBLEED_AUDIO=0 disables output (audio_out_init returns -1);
 * ILLBLEED_AUDIO=null plays into a virtual device (a 40 ms buffer drained by
 * the host clock: no sound, same consumer, for headless tests);
 * ILLBLEED_AUDIO_OUT_WAV=<path> records what the consumer hands the device
 * (with the null device, its starved gaps too, as silence).
 *
 * Menu sounds (ui_sound.h) are mixed into what the consumer hands the device,
 * after the game's frames (never into the ring or the AICA); with the game's
 * queue dry (paused under Settings) they add frames of their own.
 */
#include "aica.h"
#include "hostopt.h"
#include "ui_sound.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#pragma comment(lib, "ole32.lib")

#define RATE           44100u
#define RING_FRAMES    32768u          /* power of two, ~740 ms */
#define RING_MAX_FILL  22050u          /* 500 ms: emergency cap, frames past it are dropped */
#define TARGET_BASE    2205u           /* 50 ms */
#define TARGET_STEP    441u            /* +10 ms per underrun */
#define TARGET_MAX     4410u           /* 100 ms */
#define TARGET_DECAY_S 300.0   /* v0.7.2 playtest: at 60 s it was back at 50-60 ms between stalls minutes apart */
#define FADE           331u            /* 7.5 ms: fade-in on resume, fade-out at a discontinuity */
#define TAIL           88u             /* 2 ms fade to zero when the ring runs dry */
#define XFADE          256u            /* 5.8 ms crossfade of a catch-up skip */
#define SKIP_OVER      2646u           /* 60 ms over the target: skip */
#define MAX_ADJ        0.005           /* resampler: +-0.5% */
#define ADJ_FULL       1323.0          /* 30 ms of smoothed error gives MAX_ADJ */
#define EMA_ALPHA      0.02            /* per device period (~10 ms): ~0.5 s */
#define VDEV_BUFFER    1764u           /* null device: 40 ms buffer */
#define VDEV_PERIOD_MS 10

static uint32_t g_ring[RING_FRAMES];  /* packed L | R << 16 */
static volatile LONG g_wpos, g_rpos;  /* free-running frame counters */
static volatile LONG g_disc_pos, g_disc_seq, g_disc_fade;
static volatile LONG g_quit;
static HANDLE g_thread;
static volatile LONG64 g_underruns, g_dropped, g_skipped, g_starved, g_held;
static volatile LONG g_hold;          /* audio_out_hold: the emulation thread is about to stall */
static volatile LONG g_target = TARGET_BASE, g_adj_ppm;
static int g_enabled, g_null;
static FILE *g_tap;
static uint64_t g_tap_frames;

static const GUID k_CLSID_MMDeviceEnumerator =
    {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
static const GUID k_IID_IMMDeviceEnumerator =
    {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
static const GUID k_IID_IAudioClient =
    {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
static const GUID k_IID_IAudioRenderClient =
    {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};

#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#endif

/* ------------------------------------------------------------------------
 * Producer (emulation thread)
 * ---------------------------------------------------------------------- */
void audio_out_push(const int16_t *frames, uint32_t n) {
    if (!g_enabled) return;
    uint32_t w = (uint32_t)g_wpos, r = (uint32_t)g_rpos;
    uint32_t fill = w - r;
    if (fill + n > RING_MAX_FILL) {
        uint32_t room = fill < RING_MAX_FILL ? RING_MAX_FILL - fill : 0;
        InterlockedAdd64(&g_dropped, (LONG64)(n - room));
        n = room;
    }
    extern volatile int g_audio_volume_q15;   /* hostopt.h: master volume, 32768 = unity */
    int vol = g_audio_volume_q15;
    for (uint32_t i = 0; i < n; i++) {
        int16_t l = frames[2 * i], r = frames[2 * i + 1];
        if (vol != 32768) { l = (int16_t)(l * vol >> 15); r = (int16_t)(r * vol >> 15); }
        g_ring[(w + i) & (RING_FRAMES - 1)] = (uint16_t)l | (uint32_t)(uint16_t)r << 16;
    }
    MemoryBarrier();
    InterlockedExchange(&g_wpos, (LONG)(w + n));
}

/* frames pushed from now on belong to a new timeline (a save state was
 * loaded): the consumer fades the old ones out and the new ones in (fade 0:
 * the old hard splice, kept for A/B tests; the change is only logged) */
void audio_out_discontinuity(int fade) {
    if (!g_enabled) return;
    InterlockedExchange(&g_disc_fade, fade);
    InterlockedExchange(&g_disc_pos, g_wpos);
    MemoryBarrier();
    InterlockedIncrement(&g_disc_seq);
}

/* the emulation thread is about to block for a known host operation (a
 * display mode change: 600-800 ms): a queue that runs dry meanwhile fades
 * out and re-buffers like an underrun but is not counted as one (nor raises
 * the target latency); counted in "held" instead */
void audio_out_hold(int on) {
    if (!g_enabled) return;
    static LONG64 reported;
    if (!on && g_hold && g_held != reported) {
        reported = g_held;
        fprintf(stderr, "[audio] host stall announced (display change or Settings pause): output faded and re-buffered, not an "
                        "underrun (%lld so far)\n", (long long)g_held);
    }
    InterlockedExchange(&g_hold, on ? 1 : 0);
}

void audio_out_stats(uint64_t *underruns, uint64_t *dropped, uint32_t *fill) {
    *underruns = (uint64_t)g_underruns;
    *dropped = (uint64_t)g_dropped;
    *fill = (uint32_t)g_wpos - (uint32_t)g_rpos;
}

void audio_out_info(audio_out_detail *d) {
    memset(d, 0, sizeof *d);
    d->skipped = (uint64_t)g_skipped;
    d->starved = (uint64_t)g_starved;
    d->target_ms = (double)g_target * 1000.0 / RATE;
    d->rate_adj_ppm = (int32_t)g_adj_ppm;
    d->null_device = g_null;
}

/* ------------------------------------------------------------------------
 * Consumer (audio thread)
 * ---------------------------------------------------------------------- */
enum { C_BUFFERING, C_PLAYING };
static struct {
    int state;
    uint32_t r;           /* read position (published to g_rpos) */
    double frac, step;    /* resampler phase and rate */
    double q_ema;         /* smoothed queue (ring + device), < 0: unset */
    uint32_t target;
    uint32_t fade_in;     /* frames of fade-in left */
    float last_l, last_r; /* last frame handed to the device */
    LONG disc_seen;
    double t_change;      /* host seconds at the last target change */
    uint32_t silence;     /* frames of silence still to play before the ring (after a discontinuity) */
} C = {C_BUFFERING, 0, 0.0, 1.0, -1.0, TARGET_BASE, 0, 0.f, 0.f, 0, 0.0, 0};

static double host_seconds(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / (double)f.QuadPart;
}
static inline float ring_l(uint32_t p) { return (float)(int16_t)(g_ring[p & (RING_FRAMES - 1)] & 0xFFFFu); }
static inline float ring_r(uint32_t p) { return (float)(int16_t)(g_ring[p & (RING_FRAMES - 1)] >> 16); }
static inline int16_t sat(float v) {
    v = v < 0.f ? v - 0.5f : v + 0.5f;
    return (int16_t)(v < -32768.f ? -32768 : v > 32767.f ? 32767 : (int)v);
}
static inline void ao_put(uint32_t *out, uint32_t *n, float l, float r) {
    out[(*n)++] = (uint16_t)sat(l) | (uint32_t)(uint16_t)sat(r) << 16;
    C.last_l = l;
    C.last_r = r;
}
/* from the last frame written down to zero over up to `len` frames */
static void tail(uint32_t *out, uint32_t *n, uint32_t avail, uint32_t len) {
    float l = C.last_l, r = C.last_r;
    if (l == 0.f && r == 0.f) return;
    if (len > avail - *n) len = avail - *n;
    for (uint32_t i = 1; i <= len; i++) {
        float g = 1.f - (float)i / (float)len;
        ao_put(out, n, l * g, r * g);
    }
    C.last_l = C.last_r = 0.f;
}
static void set_target(uint32_t t, double now) {
    if (t < TARGET_BASE) t = TARGET_BASE;
    if (t > TARGET_MAX) t = TARGET_MAX;
    C.target = t;
    C.t_change = now;
    InterlockedExchange(&g_target, (LONG)t);
}

/* Fills out[0..avail) with what is ready; pad = frames still queued in the
 * device.  Returns the frames written (the device plays silence after). */
static uint32_t consume(uint32_t *out, uint32_t avail, uint32_t pad) {
    uint32_t w = (uint32_t)g_wpos;
    MemoryBarrier();
    LONG seq = g_disc_seq;
    uint32_t dpos = (uint32_t)g_disc_pos;
    uint32_t n = 0;
    double now = host_seconds();

    if (seq != C.disc_seen && !g_disc_fade) {   /* A/B: splice, only say where */
        C.disc_seen = seq;
        fprintf(stderr, "[audio] timeline change (no fade) at output frame ~%llu\n",
                (unsigned long long)(g_tap_frames + ((int32_t)(dpos - C.r) > 0 ? dpos - C.r : 0)));
    }
    if (seq != C.disc_seen) {   /* save state loaded: fade the old timeline out */
        C.disc_seen = seq;
        fprintf(stderr, "[audio] timeline change: fade out at output frame %llu (%u old frames dropped)\n",
                (unsigned long long)g_tap_frames, (int32_t)(dpos - C.r) > 0 ? dpos - C.r : 0);
        if ((int32_t)(dpos - C.r) > 0) {
            if (C.state == C_PLAYING) {
                uint32_t old = dpos - C.r, len = old < FADE ? old : FADE;
                if (len > avail) len = avail;
                for (uint32_t i = 0; i < len; i++) {
                    float g = 1.f - (float)(i + 1) / (float)len;
                    ao_put(out, &n, ring_l(C.r + i) * g, ring_r(C.r + i) * g);
                }
            }
            C.r = dpos;
        }
        tail(out, &n, avail, TAIL);
        /* re-prime at the target at once: silence makes up what the new
         * timeline has not delivered yet, then its frames fade in.  The
         * device never runs dry over the load, and the latency is the
         * target from the first new frame on (no wait for a full queue). */
        uint32_t have = pad + n + (w - C.r);
        C.silence = have < C.target ? C.target - have : 0;
        C.state = C_PLAYING;
        C.fade_in = FADE;
        C.frac = 0.0;
        C.step = 1.0;
        C.q_ema = -1.0;
        InterlockedExchange(&g_adj_ppm, 0);
        InterlockedExchange(&g_rpos, (LONG)C.r);
    }

    uint32_t fill = w - C.r;
    if (C.state == C_BUFFERING) {
        if (fill + pad < C.target || fill < 2) {
            InterlockedExchange(&g_rpos, (LONG)C.r);
            return n;
        }
        /* resume at the target: frames beyond it arrived late (a stall's
         * catch-up), skip them rather than keep the latency */
        uint32_t over = fill + pad - C.target;
        if (over > fill - 2) over = fill - 2;
        if (over) { C.r += over; InterlockedAdd64(&g_skipped, over); fill -= over; }
        C.state = C_PLAYING;
        C.fade_in = FADE;
        C.frac = 0.0;
        C.q_ema = -1.0;
    }

    uint32_t q = fill + pad + C.silence;
    if (C.q_ema < 0.0) C.q_ema = (double)q;
    else C.q_ema += EMA_ALPHA * ((double)q - C.q_ema);

    /* big excess: skip it with a crossfade */
    if (q > C.target + SKIP_OVER && !C.fade_in && !C.silence) {
        uint32_t k = q - C.target;
        if (k + XFADE + 2 > fill) k = fill > XFADE + 2 ? fill - XFADE - 2 : 0;
        if (k >= XFADE && avail - n >= XFADE) {
            for (uint32_t i = 0; i < XFADE; i++) {
                float t = (float)(i + 1) / (float)(XFADE + 1);
                ao_put(out, &n, ring_l(C.r + i) * (1.f - t) + ring_l(C.r + k + i) * t,
                    ring_r(C.r + i) * (1.f - t) + ring_r(C.r + k + i) * t);
            }
            C.r += k + XFADE;
            C.frac = 0.0;
            C.q_ema -= (double)k;
            InterlockedAdd64(&g_skipped, k);
        }
    }

    /* drift: rate follows the smoothed error */
    double adj = (C.q_ema - (double)C.target) * (MAX_ADJ / ADJ_FULL);
    if (adj > MAX_ADJ) adj = MAX_ADJ;
    if (adj < -MAX_ADJ) adj = -MAX_ADJ;
    C.step = 1.0 + adj;
    InterlockedExchange(&g_adj_ppm, (LONG)(adj * 1e6));

    while (n < avail && C.silence) {   /* the re-prime after a discontinuity */
        ao_put(out, &n, 0.f, 0.f);
        C.silence--;
    }
    while (n < avail && (int32_t)(w - C.r) >= 2) {
        float f = (float)C.frac;
        float l = ring_l(C.r) + (ring_l(C.r + 1) - ring_l(C.r)) * f;
        float r = ring_r(C.r) + (ring_r(C.r + 1) - ring_r(C.r)) * f;
        if (C.fade_in) {
            float g = (float)(FADE - C.fade_in + 1) / (float)FADE;
            l *= g;
            r *= g;
            C.fade_in--;
        }
        ao_put(out, &n, l, r);
        C.frac += C.step;
        while (C.frac >= 1.0) { C.frac -= 1.0; C.r++; }
    }

    /* less than a device period left queued: the device will run dry */
    if (pad + n < 441u + 44u) {
        tail(out, &n, avail, TAIL);
        C.state = C_BUFFERING;
        if (g_hold) {   /* an announced host stall (display mode change): faded, not an underrun */
            InterlockedIncrement64(&g_held);
        } else {
            InterlockedIncrement64(&g_underruns);
            set_target(C.target + TARGET_STEP, now);
        }
    } else if (C.target > TARGET_BASE && now - C.t_change > TARGET_DECAY_S) {
        set_target(C.target - TARGET_STEP / 2, now);
    }
    InterlockedExchange(&g_rpos, (LONG)C.r);
    return n;
}

/* ------------------------------------------------------------------------
 * Output tap (ILLBLEED_AUDIO_OUT_WAV)
 * ---------------------------------------------------------------------- */
static void tap_header(FILE *f, uint32_t frames) {
    uint32_t data = frames * 4;
    uint8_t h[44];
    memcpy(h, "RIFF", 4);
    uint32_t v = 36 + data;
    memcpy(h + 4, &v, 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    v = 16; memcpy(h + 16, &v, 4);
    uint16_t s = 1; memcpy(h + 20, &s, 2);
    s = 2; memcpy(h + 22, &s, 2);
    v = RATE; memcpy(h + 24, &v, 4);
    v = RATE * 4; memcpy(h + 28, &v, 4);
    s = 4; memcpy(h + 32, &s, 2);
    s = 16; memcpy(h + 34, &s, 2);
    memcpy(h + 36, "data", 4);
    memcpy(h + 40, &data, 4);
    fseek(f, 0, SEEK_SET);
    fwrite(h, 1, 44, f);
    fseek(f, 0, SEEK_END);
}
static void tap(const uint32_t *frames, uint32_t n, uint32_t silence) {
    if (!g_tap) return;
    static const uint32_t zero[256];
    while (silence) {
        uint32_t k = silence < 256 ? silence : 256;
        fwrite(zero, 4, k, g_tap);
        g_tap_frames += k;
        silence -= k;
    }
    if (n) fwrite(frames, 4, n, g_tap);
    g_tap_frames += n;
}

static void fail(const char *what, HRESULT hr) {
    fprintf(stderr, "[audio] %s failed (0x%08lX): host audio off\n", what, (unsigned long)hr);
}

/* null device: a VDEV_BUFFER-frame buffer drained at RATE by the host clock */
static DWORD WINAPI null_thread(LPVOID arg) {
    HANDLE ready = (HANDLE)arg;
    static uint32_t buf[VDEV_BUFFER];
    LARGE_INTEGER f, t0, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    uint64_t written = 0;
    int started = 0;
    fprintf(stderr, "[audio] null device (ILLBLEED_AUDIO=null): 44100 Hz, buffer %u frames, no sound\n", VDEV_BUFFER);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    void *mm = hostopt_audio_thread_begin();
    SetEvent(ready);
    while (!g_quit) {
        Sleep(VDEV_PERIOD_MS);
        QueryPerformanceCounter(&t);
        uint64_t played = (uint64_t)((double)(t.QuadPart - t0.QuadPart) * RATE / (double)f.QuadPart);
        uint32_t gap = 0;
        if (played > written) {   /* the device ran dry */
            if (started) { gap = (uint32_t)(played - written); InterlockedAdd64(&g_starved, gap); }
            written = played;
        }
        uint32_t pad = (uint32_t)(written - played), avail = VDEV_BUFFER - pad;
        uint32_t n = consume(buf, avail, pad);
        n = ui_sound_output(buf, n, avail, pad, C.state == C_BUFFERING);   /* menu sounds (ui_sound.h) */
        if (n) started = 1;
        tap(buf, n, gap);
        written += n;
    }
    hostopt_audio_thread_end(mm);
    return 0;
}

/* One session on the default device: 1 if it ran and was lost (device
 * removed, default changed, format change...), 0 if it ended because of
 * g_quit, -1 if it could not start.  `ready` is signalled once started. */
static int device_session(HANDLE ready, int quiet) {
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *dev = NULL;
    IAudioClient *ac = NULL;
    IAudioRenderClient *rc = NULL;
    HANDLE ev = NULL;
    int ret = -1;
    HRESULT hr = CoCreateInstance(&k_CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &k_IID_IMMDeviceEnumerator, (void **)&en);
#define CHECK(what) if (FAILED(hr)) { if (!quiet) fail(what, hr); goto out; }
    CHECK("CoCreateInstance(MMDeviceEnumerator)");
    hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev);
    CHECK("GetDefaultAudioEndpoint");
    hr = IMMDevice_Activate(dev, &k_IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&ac);
    CHECK("IMMDevice::Activate");
    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof wf);
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = RATE * 4;
    hr = IAudioClient_Initialize(ac, AUDCLNT_SHAREMODE_SHARED,
                                 AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                     AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                 400000 /* 40 ms */, 0, &wf, NULL);
    CHECK("IAudioClient::Initialize");
    ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    hr = IAudioClient_SetEventHandle(ac, ev);
    CHECK("SetEventHandle");
    UINT32 bufframes = 0;
    IAudioClient_GetBufferSize(ac, &bufframes);
    hr = IAudioClient_GetService(ac, &k_IID_IAudioRenderClient, (void **)&rc);
    CHECK("GetService(IAudioRenderClient)");
    hr = IAudioClient_Start(ac);
    CHECK("IAudioClient::Start");
#undef CHECK
    fprintf(stderr, "[audio] WASAPI shared mode, 44100 Hz s16 stereo, device buffer %u frames\n", bufframes);
    if (ready) SetEvent(ready);
    ret = 0;
    while (!g_quit) {
        WaitForSingleObject(ev, 100);
        UINT32 pad = 0;
        hr = IAudioClient_GetCurrentPadding(ac, &pad);
        if (FAILED(hr)) break;
        UINT32 avail = bufframes - pad;
        if (!avail) continue;
        BYTE *buf;
        hr = IAudioRenderClient_GetBuffer(rc, avail, &buf);
        if (FAILED(hr)) break;
        uint32_t n = consume((uint32_t *)buf, avail, pad);
        n = ui_sound_output((uint32_t *)buf, n, avail, pad, C.state == C_BUFFERING);   /* menu sounds (ui_sound.h) */
        tap((const uint32_t *)buf, n, 0);
        IAudioRenderClient_ReleaseBuffer(rc, n, 0);
    }
    if (!g_quit) {
        fprintf(stderr, "[audio] output device lost (0x%08lX): reopening\n", (unsigned long)hr);
        ret = 1;
    }
    IAudioClient_Stop(ac);
out:
    if (rc) IAudioRenderClient_Release(rc);
    if (ac) IAudioClient_Release(ac);
    if (dev) IMMDevice_Release(dev);
    if (en) IMMDeviceEnumerator_Release(en);
    if (ev) CloseHandle(ev);
    return ret;
}

static DWORD WINAPI audio_thread(LPVOID arg) {
    HANDLE ready = (HANDLE)arg;
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    int com = SUCCEEDED(hr);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    void *mm = hostopt_audio_thread_begin();
    int r = device_session(ready, 0);
    if (r < 0) { g_enabled = 0; SetEvent(ready); }
    /* the device went away (it used to end host audio for the session; the
     * ring then filled and every frame was dropped): open the default one
     * again; the consumer re-buffers to its target and skips what is late */
    while (r != 0 && g_enabled && !g_quit) {
        Sleep(200);
        C.state = C_BUFFERING;   /* resume faded in */
        C.silence = 0;
        C.q_ema = -1.0;
        C.last_l = C.last_r = 0.f;
        r = device_session(NULL, 1);
    }
    hostopt_audio_thread_end(mm);
    if (com) CoUninitialize();
    return 0;
}
int audio_out_init(void) {
    const char *e = getenv("ILLBLEED_AUDIO");
    if (e && e[0] == '0') {
        fprintf(stderr, "[audio] ILLBLEED_AUDIO=0: host audio off\n");
        return -1;
    }
    g_null = e && !strcmp(e, "null");
    const char *tp = getenv("ILLBLEED_AUDIO_OUT_WAV");
    if (tp && tp[0]) {
        g_tap = fopen(tp, "wb");
        if (g_tap) { tap_header(g_tap, 0); atexit(audio_out_shutdown); }   /* the header gets the length at exit */
        else fprintf(stderr, "[audio] cannot write %s\n", tp);
    }
    g_enabled = 1;
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_thread = CreateThread(NULL, 0, g_null ? null_thread : audio_thread, ready, 0, NULL);
    if (!g_thread) { g_enabled = 0; CloseHandle(ready); return -1; }
    WaitForSingleObject(ready, 3000);
    CloseHandle(ready);
    if (g_enabled) ui_sound_game_start();   /* the game's own menu sounds, read on a thread of their own */
    return g_enabled ? 0 : -1;
}

void audio_out_shutdown(void) {
    if (!g_thread) return;
    InterlockedExchange(&g_quit, 1);
    WaitForSingleObject(g_thread, 1000);
    CloseHandle(g_thread);
    g_thread = NULL;
    g_enabled = 0;
    if (g_tap) {
        tap_header(g_tap, (uint32_t)g_tap_frames);
        fclose(g_tap);
        g_tap = NULL;
    }
}

#else  /* !_WIN32: no host output */
int audio_out_init(void) { return -1; }
void audio_out_push(const int16_t *frames, uint32_t n) { (void)frames; (void)n; }
void audio_out_discontinuity(int fade) { (void)fade; }
void audio_out_hold(int on) { (void)on; }
void audio_out_stats(uint64_t *u, uint64_t *d, uint32_t *f) { *u = *d = 0; *f = 0; }
void audio_out_info(audio_out_detail *d) { memset(d, 0, sizeof *d); }
void audio_out_shutdown(void) {}
#endif
