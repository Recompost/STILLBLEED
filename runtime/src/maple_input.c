/* Host input for the Maple controller on port A: XInput (loaded at run time
 * from xinput1_4.dll, else xinput9_1_0.dll, so there is no import library
 * dependency) merged with the keyboard (GetAsyncKeyState, only while a window
 * of this process or its console has the focus).  Headless runs
 * (ILLBLEED_WINDOW=0) read neither and drive no motors (maple_input_host_enabled).
 *
 * Default mapping (keyboard and mouse: kbm.h, rebindable):
 *   Xbox pad                   Dreamcast           Keyboard / mouse
 *   A / B / X / Y              A / B / X / Y       E Enter / Q Backspace / Space / Tab M
 *   -                          A exploring, X in a fight   Mouse1 (context, kbm_combat_from)
 *   Start                      Start               P (Esc: the quick menu)
 *   Back (View)                - (host shortcut: the quick menu; padcombo.h)
 *   D-pad                      D-pad               arrow keys
 *   left stick                 analog stick        W A S D (full tilt; LShift held: walk)
 *                              (also the D-pad in the bonus minigame: minigame.h)
 *   LT / RT (analog)           L / R triggers      R Mouse3 / Mouse2 V (full pull)
 *   LB / RB                    L / R full pull
 * The left stick has a radial dead zone (XInput's 7849) and is rescaled
 * outside it.  Dreamcast button bits (active low): 0 C, 1 B, 2 A, 3 Start,
 * 4 Up, 5 Down, 6 Left, 7 Right, 8 Z, 9 Y, 10 X, 11 D, 12-15 second D-pad.
 * Jump Pack vibration drives the pad's two motors.
 * ILLBLEED_INPUT_SCRIPT=<file> replaces port A with a script timed in guest
 * vblanks until it ends; ILLBLEED_INPUT_RECORD=<file> records port A in the
 * same format (input_script.h). */
#include "maple_internal.h"
#include "input_script.h"
#include "hostopt.h"
#include "bugreport.h"
#include "kbm.h"
#include "menujump.h"
#include "mapzoom.h"
#include "minigame.h"
#include "titlereset.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ILLBLEED_RUMBLE_LOG=1: one stderr line per Jump Pack condition (tests) */
static int rumble_log(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("ILLBLEED_RUMBLE_LOG"); v = e && *e && *e != '0'; }
    return v;
}


#define DC_C     (1u << 0)
#define DC_B     (1u << 1)
#define DC_A     (1u << 2)
#define DC_START (1u << 3)
#define DC_UP    (1u << 4)
#define DC_DOWN  (1u << 5)
#define DC_LEFT  (1u << 6)
#define DC_RIGHT (1u << 7)
#define DC_Y     (1u << 9)
#define DC_X     (1u << 10)

static uint8_t axis(double v) {   /* -1..1 -> 0..255, 0x80 centre */
    double a = 128.0 + v * 127.5;
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return (uint8_t)lround(a);
}

/* Host input (the real pad's buttons, sticks and motors, and the keyboard) is
 * off in headless runs (ILLBLEED_WINDOW=0): a test's guest must never see
 * whoever is using the machine.  Port A reads the host pad once an input
 * script has ended, and XInput is not tied to a window or its focus: ctest's
 * savestate_roundtrip (script finished at vblank 950, hashes at 1100) took the
 * play-tester's controller and its hashes changed between runs (v0.7.16).
 * ILLBLEED_HOST_INPUT=0/1 overrides either way. */
int sh4rt_headless_value(const char *w) {
    if (!w) return 0;
    while (*w == ' ' || *w == '\t') w++;
    if (*w != '0') return 0;
    w++;
    while (*w == ' ' || *w == '\t' || *w == '\r' || *w == '\n') w++;
    return *w == 0;
}
int sh4rt_headless(void) { return sh4rt_headless_value(getenv("ILLBLEED_WINDOW")); }

int maple_host_input_policy(const char *window, const char *host_input) {
    if (host_input && *host_input) return host_input[0] != '0';
    return !sh4rt_headless_value(window);
}
static int g_test_xinput;   /* maple_input_test_xinput: fake XInput functions, host input on */
int maple_input_host_enabled(void) {
    static int v = -1;
    if (g_test_xinput) return 1;
    if (v < 0) {
        v = maple_host_input_policy(getenv("ILLBLEED_WINDOW"), getenv("ILLBLEED_HOST_INPUT"));
        if (!v)
            fprintf(stderr, "[maple] host input off: the real pad, its motors and the keyboard are not read "
                            "(headless; ILLBLEED_HOST_INPUT=1 reads them)\n");
    }
    return v;
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* XInput's structures, declared here to avoid depending on xinput.h */
typedef struct {
    WORD wButtons;
    BYTE bLeftTrigger, bRightTrigger;
    SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} xi_gamepad;
typedef struct {
    DWORD dwPacketNumber;
    xi_gamepad Gamepad;
} xi_state;
typedef struct {
    WORD wLeftMotorSpeed, wRightMotorSpeed;
} xi_vibration;
typedef DWORD(WINAPI *xi_get_state_fn)(DWORD, xi_state *);
typedef DWORD(WINAPI *xi_set_state_fn)(DWORD, xi_vibration *);

#define XI_DPAD_UP    0x0001
#define XI_DPAD_DOWN  0x0002
#define XI_DPAD_LEFT  0x0004
#define XI_DPAD_RIGHT 0x0008
#define XI_START      0x0010
#define XI_LSHOULDER  0x0100
#define XI_RSHOULDER  0x0200
#define XI_A          0x1000
#define XI_B          0x2000
#define XI_X          0x4000
#define XI_Y          0x8000
#define XI_LEFT_DEADZONE 7849

static int g_xi_loaded;
static HMODULE g_xi_dll;
static xi_get_state_fn g_xi_get;
static xi_set_state_fn g_xi_set;
static volatile LONG g_xi_user = -1;    /* user index in use, -1 = none (set by the reader) */
static ULONGLONG g_xi_next_scan;        /* when to look for a pad again */
static ULONGLONG g_rumble_until;
static int g_rumbling;

/* tests (runtime/tests/test_padthreads.c): the pad threads over fake XInput
 * functions, so no real pad is read or driven */
void maple_input_test_xinput(void *get_state, void *set_state) {
    g_xi_loaded = 1;
    g_xi_get = (xi_get_state_fn)get_state;
    g_xi_set = (xi_set_state_fn)set_state;
    g_test_xinput = 1;
}

static void xi_load(void) {
    if (g_xi_loaded) return;
    g_xi_loaded = 1;
    static const char *const dlls[] = {"xinput1_4.dll", "xinput9_1_0.dll", "xinput1_3.dll"};
    for (size_t i = 0; i < sizeof dlls / sizeof dlls[0] && !g_xi_dll; i++)
        g_xi_dll = LoadLibraryA(dlls[i]);
    if (!g_xi_dll) return;
    g_xi_get = (xi_get_state_fn)(void (*)(void))GetProcAddress(g_xi_dll, "XInputGetState");
    g_xi_set = (xi_set_state_fn)(void (*)(void))GetProcAddress(g_xi_dll, "XInputSetState");
}

/* XInput calls that took long: logged, a few times a session */
static void xi_slow(const char *what, int64_t t0) {
    int64_t dt = hostprof_ticks() - t0;
    static LARGE_INTEGER f;
    static volatile LONG logged;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    double ms = (double)dt * 1000.0 / (double)f.QuadPart;
    if (ms >= 4.0 && InterlockedIncrement(&logged) <= 20)
        fprintf(stderr, "[pad] %s took %.1f ms (on a pad thread: the emulation did not wait for it)\n", what, ms);
}

static void mot_pad_changed(void);

/* XInputGetState on an empty slot is slow, so empty slots are rescanned at
 * most once a second.  Runs on the reader thread (below). */
static int xi_read_direct(xi_state *st) {
    int ok = 0;
    ULONGLONG now = GetTickCount64();
    int64_t t0 = hostprof_ticks();
    LONG user = g_xi_user;
    if (user >= 0) {
        if (g_xi_get((DWORD)user, st) == ERROR_SUCCESS) { ok = 1; goto done; }
        InterlockedExchange(&g_xi_user, -1);
        mot_pad_changed();
        g_xi_next_scan = 0;
    }
    if (now < g_xi_next_scan) goto done;
    g_xi_next_scan = now + 1000;
    for (DWORD u = 0; u < 4; u++) {
        if (g_xi_get(u, st) == ERROR_SUCCESS) {
            InterlockedExchange(&g_xi_user, (LONG)u);
            mot_pad_changed();
            ok = 1;
            break;
        }
    }
done:
    xi_slow("XInputGetState", t0);
    return ok;
}

/* Pad reads go through a reader thread with a deadline.  XInput can spend
 * a long time inside a call (it re-enumerates the devices after a device
 * change, a CPU-bound SetupAPI walk of hundreds of ms); on the emulation
 * thread that was a whole stalled field (v0.7.18 play-test, attraction 4, an
 * Xbox One pad: 182-296 ms fields, the thread running throughout, no
 * render/disc/aica time, no stall when the same input was replayed
 * headless).  Each read asks the thread and waits at most XI_WAIT_MS, so
 * normally the pad is read at the same moment as before; a read that has
 * not answered by then leaves the game the previous pad state, and no new
 * read is asked until it answers.  Nothing reaches the guest but the pad
 * values it would have read a moment earlier or later. */
#define XI_WAIT_MS 3
static HANDLE g_rd_req, g_rd_done, g_rd_thread;
static volatile LONG g_rd_busy;         /* a read asked and not yet answered */
static xi_state g_rd_st;                /* the reader's answer */
static int g_rd_ok;
static xi_state g_xi_last;              /* the newest answer the emulation took */
static int g_xi_last_ok;
static int64_t g_xi_last_t;
static SRWLOCK g_rd_lock = SRWLOCK_INIT;

static DWORD WINAPI rd_thread(LPVOID arg) {
    (void)arg;
    for (;;) {
        WaitForSingleObject(g_rd_req, INFINITE);
        xi_state st;
        memset(&st, 0, sizeof st);
        int ok = xi_read_direct(&st);
        g_rd_st = st;
        g_rd_ok = ok;
        /* done is signalled before busy is cleared (review 4 A-5): a poll can
         * only post a new request after it sees busy at 0, and by then this
         * answer's signal is already set, so the ResetEvent before the new
         * request clears it.  The other way round, a poll between the two
         * reset the event and posted a request; this SetEvent then satisfied
         * the new wait at once and the poll copied g_rd_st while the thread
         * was writing the next answer.  SetEvent is a full barrier: the
         * answer is written before either. */
        SetEvent(g_rd_done);
        InterlockedExchange(&g_rd_busy, 0);
    }
}

static int xi_read(xi_state *st) {
    if (!maple_input_host_enabled()) return 0;
    xi_load();
    if (!g_xi_get) return 0;
    int64_t t0 = hostprof_ticks();
    AcquireSRWLockExclusive(&g_rd_lock);
    static LARGE_INTEGER f;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    if (!g_rd_thread) {
        g_rd_req = CreateEventW(NULL, FALSE, FALSE, NULL);
        g_rd_done = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (g_rd_req && g_rd_done) g_rd_thread = CreateThread(NULL, 64 * 1024, rd_thread, NULL, 0, NULL);
        if (g_rd_thread) SetThreadPriority(g_rd_thread, GetThreadPriority(GetCurrentThread()));
    }
    if (!g_rd_thread) {   /* no thread: read here, as before */
        g_xi_last_ok = xi_read_direct(&g_xi_last);
    } else if (g_xi_last_t && (t0 - g_xi_last_t) * 1000 < f.QuadPart) {
        /* read under 1 ms ago (the overlay and the game in the same vblank): the same answer */
    } else if (!g_rd_busy) {
        ResetEvent(g_rd_done);   /* the thread is idle: no answer is on its way */
        InterlockedExchange(&g_rd_busy, 1);
        SetEvent(g_rd_req);
        if (WaitForSingleObject(g_rd_done, XI_WAIT_MS) == WAIT_OBJECT_0) {
            g_xi_last = g_rd_st;
            g_xi_last_ok = g_rd_ok;
            g_xi_last_t = t0;
        } else {
            static int warned;
            if (warned++ < 5)
                fprintf(stderr, "[pad] XInput did not answer in %d ms: the game keeps the previous pad state until "
                                "it does\n", XI_WAIT_MS);
        }
    }   /* else a slow read is still out: the previous state (its answer is dropped, the next read is fresh) */
    *st = g_xi_last;
    int ok = g_xi_last_ok;
    ReleaseSRWLockExclusive(&g_rd_lock);
    hostprof_add(HOSTPROF_INPUT, hostprof_ticks() - t0);
    return ok;
}

/* Motor writes go to a thread of their own, for the same reason (XInput
 * can stall inside any call; the spot hints' heartbeat changes the motor
 * speed every vblank while it beats).  The emulation thread only stores the
 * newest speeds; the thread sends them, skipping any that were replaced
 * meanwhile.  Nothing the guest sees depends on when the motors turn. */
static volatile LONG g_mot_want = -1;   /* left << 16 | right, the newest request */
static LONG g_mot_sent = -1;            /* the motor thread's last write */
static LONG g_mot_sent_gen;             /* g_mot_gen at that write */
static volatile LONG g_mot_gen;         /* +1 whenever the pad is lost or found */
static volatile LONG g_mot_user = -1;   /* the pad to write to */
static volatile LONG g_mot_stopping;    /* the process is ending: the motors stay off */
static HANDLE g_mot_event, g_mot_thread;

static void mot_write(LONG v, LONG user) {
    xi_vibration x = {(WORD)((uint32_t)v >> 16), (WORD)(v & 0xFFFF)};
    int64_t t0 = hostprof_ticks();
    g_xi_set((DWORD)user, &x);
    xi_slow("XInputSetState", t0);
}

/* The pad was lost or found (the reader thread, xi_read_direct): a pad that
 * comes back has its motors off, whatever was last sent, and a request made
 * while it was away was dropped (review 4 A-6: the next rumble at the same
 * strength posted nothing).  The next request is sent whatever it is. */
static void mot_pad_changed(void) {
    InterlockedIncrement(&g_mot_gen);
    InterlockedExchange(&g_mot_want, -1);
}

static DWORD WINAPI mot_thread(LPVOID arg) {
    (void)arg;
    for (;;) {
        WaitForSingleObject(g_mot_event, INFINITE);
        LONG v = g_mot_want, user = g_mot_user, gen = g_mot_gen;
        if (v < 0 || (v == g_mot_sent && gen == g_mot_sent_gen) || user < 0) continue;
        /* at exit (A-6): xi_motors_off_sync may have written 0 after v was
         * loaded above; checked just before the write, and again after it in
         * case the exit came during the write, which then is undone */
        if (g_mot_stopping) continue;
        mot_write(v, user);
        if (g_mot_stopping && v) mot_write(0, user);
        g_mot_sent = v;
        g_mot_sent_gen = gen;
    }
}

static void xi_motors(WORD left, WORD right) {
    if (!g_xi_set || g_xi_user < 0 || g_mot_stopping || !maple_input_host_enabled()) return;
    LONG v = (LONG)((uint32_t)left << 16 | right);
    if (!g_mot_thread) {
        g_mot_event = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (g_mot_event) g_mot_thread = CreateThread(NULL, 64 * 1024, mot_thread, NULL, 0, NULL);
        if (!g_mot_thread) {   /* no thread: write here, as before */
            mot_write(v, g_xi_user);
            return;
        }
    }
    InterlockedExchange(&g_mot_user, g_xi_user);
    if (InterlockedExchange(&g_mot_want, v) != v) SetEvent(g_mot_event);
}

/* at exit: the motors off now, whatever the thread is doing (a write it is
 * in the middle of finishes first in the driver) */
static void xi_motors_off_sync(void) {
    if (!g_xi_set || g_xi_user < 0 || !maple_input_host_enabled()) return;
    InterlockedExchange(&g_mot_stopping, 1);   /* before the write: the thread writes nothing after it */
    InterlockedExchange(&g_mot_want, 0);
    mot_write(0, g_xi_user);
}


static void host_poll(int port, maple_cond *out) {
    uint32_t pressed = 0;
    int lt = 0, rt = 0;
    double sx = 0, sy = 0;
    memset(out, 0, sizeof *out);
    out->joy2x = out->joy2y = 0x80;

    if (port == 0) {
        xi_state st;
        if (xi_read(&st)) {
            WORD b = st.Gamepad.wButtons;
            lt = st.Gamepad.bLeftTrigger;
            rt = st.Gamepad.bRightTrigger;
            /* the D-pad, and A/B/X/Y/Start/LB/RB per the remapping; what was
             * held as a menu closed waits for its release (hostpad.c) */
            pressed |= hostopt_map_buttons(b, &lt, &rt);
            double x = st.Gamepad.sThumbLX, y = st.Gamepad.sThumbLY;
            double mag = sqrt(x * x + y * y);
            if (mag > XI_LEFT_DEADZONE) {
                double scaled = (mag - XI_LEFT_DEADZONE) / (32767.0 - XI_LEFT_DEADZONE);
                if (scaled > 1) scaled = 1;
                sx = x / mag * scaled;
                sy = -y / mag * scaled;   /* Dreamcast: down is positive */
            }
        }
        {   /* keyboard and mouse buttons per the key bindings (kbm.c): merged
             * with the pad, the keys' stick wins while a movement key is down */
            kbm_pad kp;
            kbm_poll(&kp);
            pressed |= kp.buttons;
            if (kp.lt > lt) lt = kp.lt;
            if (kp.rt > rt) rt = kp.rt;
            if (kp.stick) { sx = kp.sx; sy = kp.sy; }
        }
        {   /* ILLBLEED_AUTOSTART=first,period: press Start for 4 condition
             * reads at read #first, first+period, ... (scripted runs) */
            static int init, first = -1, period;
            static unsigned reads;
            if (!init) {
                const char *e = getenv("ILLBLEED_AUTOSTART");
                init = 1;
                if (e && *e) {
                    first = atoi(e);
                    const char *comma = strchr(e, ',');
                    period = comma ? atoi(comma + 1) : 0;
                }
            }
            if (first >= 0 && (int)reads >= first) {
                unsigned k = reads - (unsigned)first;
                if (period > 0) k %= (unsigned)period;
                if (k < 4) pressed |= DC_START;
            }
            reads++;
        }
        if (g_rumbling && GetTickCount64() >= g_rumble_until) {
            xi_motors(0, 0);
            g_rumbling = 0;
        }
    }
    out->buttons = (uint16_t)~pressed;
    out->ltrig = (uint8_t)lt;
    out->rtrig = (uint8_t)rt;
    out->joyx = axis(sx);
    out->joyy = axis(sy);
}

static unsigned g_game_rumble_starts;
unsigned maple_input_game_rumble_starts(void) { return g_game_rumble_starts; }
int maple_input_game_rumbling(void) { return g_rumbling; }

void maple_input_rumble(int port, int level, uint32_t ms) {
    if (port != 0) return;
    if (rumble_log())
        fprintf(stderr, "[rumble] vblank %llu: level %d for %u ms\n", (unsigned long long)holly_raise_count(0, 3), level, ms);
    if (level > 0 && ms) g_game_rumble_starts++;   /* the spot hint mutes after it (traprumble.c) */
    xi_load();
    if (level <= 0 || ms == 0) {
        if (g_rumbling) xi_motors(0, 0);
        g_rumbling = 0;
        return;
    }
    if (level > 7) level = 7;
    WORD speed = (WORD)(level * 65535 / 7 * g_hostopt.rumble / 100);   /* rumble strength (settings.c) */
    xi_motors(speed, speed);
    g_rumbling = 1;
    g_rumble_until = GetTickCount64() + ms;
}

/* at exit (maple_input_shutdown): not through the motor thread, the process is ending */
static void rumble_stop(void) {
    /* also whenever the motor thread ran: it may hold a request it has not
     * written yet, and the process ends before it would send the stop after it */
    if (g_rumbling || g_mot_thread || (g_mot_want != 0 && g_mot_want != -1)) xi_motors_off_sync();
    g_rumbling = 0;
}

/* both motors off whatever drove them (the game's Jump Pack or a spot hint) */
static void motors_off(void) {
    xi_motors(0, 0);
    g_rumbling = 0;
}

/* hostopt.h: raw pad for the overlay / free camera; spot-hint motors
 * mixed under the game's Jump Pack (they wait while it rumbles) */
int maple_input_xinput(host_pad *out) {
    xi_state st;
    memset(out, 0, sizeof *out);
    if (!xi_read(&st)) return 0;
    out->connected = 1;
    out->buttons = st.Gamepad.wButtons;
    out->lt = st.Gamepad.bLeftTrigger;
    out->rt = st.Gamepad.bRightTrigger;
    out->lx = st.Gamepad.sThumbLX; out->ly = st.Gamepad.sThumbLY;
    out->rx = st.Gamepad.sThumbRX; out->ry = st.Gamepad.sThumbRY;
    return 1;
}
void maple_input_aux_motors(int left, int right) {
    if (g_rumbling) return;
    xi_load();
    xi_motors((WORD)left, (WORD)right);
}

#else /* !_WIN32: no host input */

static void host_poll(int port, maple_cond *out) {
    (void)port;
    memset(out, 0, sizeof *out);
    out->buttons = 0xFFFF;
    out->joyx = out->joyy = out->joy2x = out->joy2y = 0x80;
}
static unsigned g_game_rumble_starts;
void maple_input_rumble(int port, int level, uint32_t ms) { (void)ms; if (port == 0 && level > 0) g_game_rumble_starts++; }
unsigned maple_input_game_rumble_starts(void) { return g_game_rumble_starts; }
int maple_input_game_rumbling(void) { return 0; }
static void rumble_stop(void) {}
static void motors_off(void) {}
int maple_input_xinput(host_pad *out) { memset(out, 0, sizeof *out); return 0; }
void maple_input_aux_motors(int left, int right) { (void)left; (void)right; }

#endif

/* the emulation pauses (Settings open): the motors would otherwise run until
 * the game's next condition; it sends the next one itself after the pause */
void maple_input_motors_off(void) { motors_off(); }

/* ------------------------------------------------------------------------
 * ILLBLEED_INPUT_SCRIPT / ILLBLEED_INPUT_RECORD (input_script.h), port A.
 * The clock is the vblank-in count (SB_ISTNRM bit 3 raises), which is the
 * frame number ILLBLEED_DUMP_FRAMES uses.
 * ---------------------------------------------------------------------- */
static int g_script_init, g_script_on;
static ins_script g_script;
static ins_recorder g_rec;
static ins_pad g_script_hp;   /* the scripted pad at the last poll (BACK included) */
static int g_script_hp_on;

int maple_input_script_hostpad(host_pad *out) {
    static const struct { uint32_t ins; uint16_t xi; } m[] = {
        {INS_BACK, 0x0020}, {INS_RS, 0x0080}, {INS_LB, 0x0100}, {INS_RB, 0x0200}, {INS_START, 0x0010}, {INS_A, 0x1000}, {INS_B, 0x2000}, {INS_X, 0x4000},
        {INS_Y, 0x8000}, {INS_UP, 0x0001}, {INS_DOWN, 0x0002}, {INS_LEFT, 0x0004}, {INS_RIGHT, 0x0008}};
    memset(out, 0, sizeof *out);
    if (!g_script_hp_on || g_script.done) return 0;
    for (size_t i = 0; i < sizeof m / sizeof m[0]; i++)
        if (g_script_hp.buttons & m[i].ins) out->buttons |= m[i].xi;
    out->lt = g_script_hp.lt;
    out->rt = g_script_hp.rt;
    out->connected = 1;
    return 1;
}

static uint32_t script_read(void *user, uint32_t addr, int size) {
    sh4_ctx *c = (sh4_ctx *)user;
    if (!c || !c->ram || !SH4_IS_RAM(addr)) return 0;
    return size == 1 ? sh4_read8(c, addr) : size == 2 ? sh4_read16(c, addr) : sh4_read32(c, addr);
}

static void script_dump_ram(void *user, const char *path) {
    sh4_ctx *c = (sh4_ctx *)user;
    FILE *f = c && c->ram ? fopen(path, "wb") : NULL;
    if (!f) { fprintf(stderr, "[input] cannot write %s\n", path); return; }
    fwrite(c->ram, 1, 0x01000000u, f);
    fclose(f);
}

static void script_poke(void *user, uint32_t addr, int size, uint32_t value) {
    sh4_ctx *c = (sh4_ctx *)user;
    if (!c || !c->ram || !SH4_IS_RAM(addr)) { fprintf(stderr, "[input] poke 0x%08X: not RAM (ignored)\n", addr); return; }
    if (size == 1) sh4_write8(c, addr, value);
    else if (size == 2) sh4_write16(c, addr, value);
    else sh4_write32(c, addr, value);
}

static void script_hash(void *user, const char *label, uint64_t v) {
    sh4rt_state_hash((sh4_ctx *)user, label, v);
}

void sh4rt_ss_request(int load, const char *path, int from_script);   /* savestate.c */
int sh4rt_ss_load_backup(int from_script);
int sh4rt_ss_quick_allowed(void);
/* `savestate quick` / `loadstate quick` = F5 / F9 (the quick slot, with its
 * backups rotated), `loadstate quick-backup` = Shift+F9.  They stand for the
 * player's keys, so they follow the quick_saves option as the keys do (with
 * it off: the message, nothing saved or loaded; a headless test can check
 * that path).  Items with a file are a developer tool and always work, as do
 * ILLBLEED_SAVESTATE / LOADSTATE: the tests and repro routes rely on them. */
static void script_state(void *user, int load, const char *path, uint64_t v) {
    (void)user;
    (void)v;
    int quick = !strcmp(path, "quick"), backup = !strcmp(path, "quick-backup");
    if ((quick || (backup && load)) && !sh4rt_ss_quick_allowed()) return;
    if (quick) sh4rt_ss_request(load, NULL, load);
    else if (backup) {
        if (load) sh4rt_ss_load_backup(1);
        else fprintf(stderr, "[input] savestate quick-backup: backups are only loaded (each `savestate quick` keeps one); ignored\n");
    } else sh4rt_ss_request(load, path, load);
}

static void script_report(void *user) {
    (void)user;
    bugreport_request("input script");
}

static void script_init(void) {
    g_script_init = 1;
    maple_input_host_enabled();   /* says so in the log at once when host input is off */
    const char *path = getenv("ILLBLEED_INPUT_SCRIPT");
    if (path && *path) {
        char err[256];
        if (ins_load(&g_script, path, err, sizeof err) == 0) {
            g_script_on = 1;
            fprintf(stderr, "[input] script %s: %zu items\n", path, g_script.n);
        } else {
            fprintf(stderr, "[input] script %s: %s (ignored)\n", path, err);
        }
    }
    const char *rec = getenv("ILLBLEED_INPUT_RECORD");
    if (rec && *rec) {
        FILE *f = fopen(rec, "w");
        if (f) fprintf(stderr, "[input] recording port A to %s\n", rec);
        else fprintf(stderr, "[input] cannot write %s\n", rec);
        ins_rec_open(&g_rec, f);
    }
}

/* kbm.c: the running script's wheel= at this vblank */
float maple_input_script_wheel(void) {
    if (!g_script_init) script_init();
    return g_script_on && !g_script.done ? g_script.kb_wheel : 0.f;
}

/* kbm.c: the running script's keys= / mouse= at this vblank */
void maple_input_script_kbm(const uint8_t **keys, int *nkeys, float *mx, float *my) {
    if (!g_script_init) script_init();
    int on = g_script_on && !g_script.done;
    *keys = g_script.kb_keys;
    *nkeys = on ? g_script.kb_nkeys : 0;
    *mx = on ? g_script.kb_mx : 0.f;
    *my = on ? g_script.kb_my : 0.f;
}

static void pad_from_cond(ins_pad *p, const maple_cond *c) {
    p->buttons = (uint16_t)~c->buttons;
    p->lt = c->ltrig;
    p->rt = c->rtrig;
    p->x = c->joyx;
    p->y = c->joyy;
}

void maple_input_poll(sh4_ctx *c, int port, maple_cond *out) {
    if (!g_script_init) script_init();
    if (port == 0) sh4rt_state_hash_poll(c, holly_raise_count(0, 3));   /* ILLBLEED_HASH_AT */
    if (port == 0 && g_script_on) {
        uint64_t v = holly_raise_count(0, 3);
        ins_pad p;
        g_script.dump_ram = script_dump_ram;
        g_script.hash = script_hash;
        g_script.state = script_state;
        g_script.poke = script_poke;
        g_script.report = script_report;
        g_script.dump_user = c;
        if (ins_step(&g_script, v, script_read, c, &p)) {
            /* keys= : the virtual keys through the key bindings; also with
             * none, so a scripted recentre key (kbm_recentre_held) is let go */
            kbm_pad kp;
            kbm_map_virtual(g_script.kb_keys, g_script.kb_nkeys, &kp);
            if (g_script.kb_nkeys) {
                p.buttons |= kp.buttons;
                if (kp.lt > p.lt) p.lt = (uint8_t)kp.lt;
                if (kp.rt > p.rt) p.rt = (uint8_t)kp.rt;
                if (kp.stick) { p.x = axis(kp.sx); p.y = axis(kp.sy); }
            }
            /* BACK (the pad's Back, never the game's): the overlay's Back
             * shortcuts see it (maple_input_script_hostpad), and L is
             * withheld from the game as with the real pad (hostpad.c) */
            g_script_hp = p;
            g_script_hp_on = 1;
            if (hostopt_l_blocked((p.buttons & INS_BACK) ? 0x0020 : 0, p.lt)) p.lt = 0;
            memset(out, 0, sizeof *out);
            out->buttons = (uint16_t)~p.buttons;
            out->ltrig = p.lt;
            out->rtrig = p.rt;
            out->joyx = p.x;
            out->joyy = p.y;
            out->joy2x = out->joy2y = 0x80;
        } else {
            g_script.kb_nkeys = 0;
            g_script.kb_mx = g_script.kb_my = 0.f;
            g_script_hp_on = 0;
            host_poll(port, out);
        }
        /* a `bugreport` just before: it starts at a later vblank and needs a
         * safe point for its state, so the exit waits until it is written */
        static int exit_waits;
        if (g_script.exit_requested && bugreport_busy() && !exit_waits++)
            fprintf(stderr, "[input] exit waits for the bug report being made\n");
        if (g_script.exit_requested && !bugreport_busy()) {
            fflush(NULL);
            exit(g_script.exit_code);
        }
        if (g_script.failed) {   /* a wait timed out: headless test runs end here (exit code 3) */
            if (sh4rt_headless()) {
                fprintf(stderr, "[input] script failed: exiting (headless)\n");
                fflush(NULL);
                exit(3);
            }
        }
    } else {
        host_poll(port, out);
    }
    /* R3's re-centre: the L of a short L press, after the pad's own L filter
     * (hostpad.c); nothing at all unless an R3 click started it */
    if (port == 0 && hostopt_recentre_inject(holly_raise_count(0, 3))) out->ltrig = 255;
    /* the bonus minigame reads only the D-pad: the stick (and WASD) as the
     * D-pad there (minigame_stick_dpad; nothing changed with it off or in
     * any other mode).  Before the recorder, as the heading jump below */
    minigame_dpad_poll(c, port, &out->buttons, out->joyx, out->joyy, holly_raise_count(0, 3));
    /* L / R in the Items list: the previous / next heading (menu_heading_jump;
     * nothing read or changed with it off).  Before the recorder, so a
     * recording has the Left / Right presses the game got */
    if (port == 0)
        menujump_poll(c, &out->buttons, &out->ltrig, &out->rtrig, out->joyx, out->joyy, holly_raise_count(0, 3));
    if (port == 0) mapzoom_poll(c, &out->ltrig, &out->rtrig, holly_raise_count(0, 3));   /* L / R on the map */
    if (port == 0)   /* the mouse pans the map; the pad's directions win */
        mappan_poll(c, (uint16_t)~out->buttons, out->joyx, out->joyy, holly_raise_count(0, 3));
    if (port == 0 && g_hostopt_capture) {   /* overlay menu open: the game sees an idle pad (also a scripted one) */
        out->buttons = 0xFFFF;
        out->ltrig = out->rtrig = 0;
        out->joyx = out->joyy = 0x80;
    }
    /* Settings' Title screen: the soft reset's A+B+X+Y, then Start, in place
     * of the pad while it runs (titlereset.h; nothing at all otherwise).
     * Before the recorder, so a recording and a bug report have it */
    if (port == 0) titlereset_poll(&out->buttons, &out->ltrig, &out->rtrig, &out->joyx, &out->joyy);
    if (port == 0) {
        ins_pad p;
        pad_from_cond(&p, out);
        bugreport_input_feed(holly_raise_count(0, 3), p.buttons, p.lt, p.rt, p.x, p.y);   /* the report's last 60 s */
        if (g_rec.f) ins_rec_feed(&g_rec, holly_raise_count(0, 3), &p);
    }
    if (port == 0) hostopt_stick_filter(c, &out->joyx, &out->joyy);   /* first-person invert (hostpad.c) */
}

/* After a state load (savestate.c).  The host motors belong to the old
 * timeline: a rumble running at F9 would otherwise go on until its auto-stop
 * (the loaded game never sends the power-0 condition that ends it).  Stop
 * them, forget the start count (the spot hint's mute, traprumble.c), then
 * resync with the loaded game: its rumble pattern player (FUN_8C029636, run
 * each frame; FUN_8C0295DE starts a pattern) keeps {s32 frames left in the
 * current step, s32 step} at the u32 in its literal pool 0x8C029694 and the
 * steps as {u8 flags, s8 power, u8 frequency, u8 increment; s32 frames} at
 * the pool word 0x8C0296A0 (the step's vibration first: FUN_8C0295F6 sends
 * table + step * 8 through pdVibStart).  Frames left > 0 means the step
 * before the current one is vibrating now; the game sends the next step (or
 * the stop) itself when the count runs out. */
#define VIB_PLAYER_POOL 0x8C029694u
#define VIB_STEPS_POOL  0x8C0296A0u
void maple_input_state_loaded(sh4_ctx *c) {
    motors_off();
    g_game_rumble_starts = 0;
    hostopt_recentre_pulse(0, 0);   /* an R3 re-centre's L belongs to the old timeline */
    menujump_state_loaded();        /* and so does a heading jump */
    mapzoom_state_loaded();
    titlereset_state_loaded();      /* and a return to the title being pressed */
    if (rumble_log()) fprintf(stderr, "[rumble] state load: motors off\n");
    if (!c || !c->ram) return;
    uint32_t pl = sh4_read32(c, VIB_PLAYER_POOL), steps = sh4_read32(c, VIB_STEPS_POOL);
    if (!SH4_IS_RAM(pl) || !SH4_IS_RAM(steps)) return;
    int32_t left = (int32_t)sh4_read32(c, pl), step = (int32_t)sh4_read32(c, pl + 4u);
    if (left <= 0 || step < 1 || step > 4096) return;
    uint32_t v = steps + (uint32_t)(step - 1) * 8u;
    if (!SH4_IS_RAM(v + 3u)) return;
    int flags = sh4_read8(c, v), power = (int8_t)sh4_read8(c, v + 1u);
    int level = power < 0 ? -power : power;
    if (level > 7) level = 7;
    if (!level) return;
    uint32_t ms = (flags & 1) ? (uint32_t)(left + 2) * 1000u / 60u : 250u;
    fprintf(stderr, "[maple] state load: the game's rumble resumes (level %d, %d frames left)\n", level, left);
    maple_input_rumble(0, level, ms);
}

void maple_input_shutdown(void) {
    rumble_stop();
    if (g_rec.f) {
        ins_rec_close(&g_rec, holly_raise_count(0, 3));
        fclose(g_rec.f);
        g_rec.f = NULL;
    }
}

/* ---- save states (savestate.c): the input script's position.  A state
 * loaded under the same script resumes it where it was; a different script,
 * or a load the script itself asked for (`loadstate`), keeps the running
 * script's position and restarts its clock at the loaded vblank. ---- */
#include "savestate.h"
static uint64_t script_id(void) {
    uint64_t h = 1469598103934665603ull;
#define SCRIPT_MIX(x) do { uint64_t x_ = (uint64_t)(x); h = (h ^ x_) * 1099511628211ull; } while (0)
    SCRIPT_MIX(g_script.n);
    for (size_t i = 0; i < g_script.n; i++) {
        const ins_item *it = &g_script.items[i];
        SCRIPT_MIX(it->kind); SCRIPT_MIX(it->relative); SCRIPT_MIX(it->time); SCRIPT_MIX(it->frames);
        SCRIPT_MIX(it->pad.buttons | it->pad.lt << 16 | (uint64_t)it->pad.rt << 24 |
                   (uint64_t)it->pad.x << 32 | (uint64_t)it->pad.y << 40);
        SCRIPT_MIX(it->addr); SCRIPT_MIX(it->value); SCRIPT_MIX(it->size); SCRIPT_MIX(it->every);
        SCRIPT_MIX(it->timeout);
        for (const char *p = it->text ? it->text : ""; *p; p++) SCRIPT_MIX((unsigned char)*p);
    }
#undef SCRIPT_MIX
    return h;
}

void maple_input_state_io(ss_io *io, int script_load) {
    if (!g_script_init) script_init();
    struct {
        uint64_t id;
        int on;
        uint64_t next, base, last_end, wait_since, wait_next_press;
        int started, nact, done, failed;
        ins_active act[16];
    } s;
    memset(&s, 0, sizeof s);
    if (!ss_loading(io)) {
        s.id = g_script_on ? script_id() : 0;
        s.on = g_script_on;
        s.next = g_script.next;
        s.base = g_script.base;
        s.last_end = g_script.last_end;
        s.wait_since = g_script.wait_since;
        s.wait_next_press = g_script.wait_next_press;
        s.started = g_script.started;
        s.nact = g_script.nact;
        s.done = g_script.done;
        s.failed = g_script.failed;
        memcpy(s.act, g_script.act, sizeof s.act);
    }
    SS_VAR(io, s);
    if (!ss_loading(io) || !g_script_on) return;
    /* keys= / mouse= presses are not in the state (timed on the old
     * timeline): none held after a load, like the cleared act list below */
    g_script.nkact = 0;
    g_script.kb_nkeys = 0;
    g_script.kb_mx = g_script.kb_my = g_script.kb_wheel = 0.f;
    if (!script_load && s.on && s.id == script_id() && s.next <= g_script.n) {
        g_script.next = (size_t)s.next;
        g_script.base = s.base;
        g_script.last_end = s.last_end;
        g_script.wait_since = s.wait_since;
        g_script.wait_next_press = s.wait_next_press;
        g_script.started = s.started;
        g_script.nact = s.nact < 0 || s.nact > 16 ? 0 : s.nact;
        g_script.done = s.done;
        g_script.failed = s.failed;
        memcpy(g_script.act, s.act, sizeof s.act);
        fprintf(stderr, "[savestate] input script resumes at item %llu\n", (unsigned long long)s.next);
    } else {
        uint64_t v = holly_raise_count(0, 3);
        g_script.started = 1;
        g_script.base = g_script.last_end = v;
        g_script.wait_since = 0;
        g_script.nact = 0;
        fprintf(stderr, "[savestate] input script continues at item %zu, clock restarted at vblank %llu\n",
                g_script.next, (unsigned long long)v);
    }
}
