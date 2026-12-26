/* A game's own menu sounds from its descriptor's table (gamedesc.h
 * game_menu_sound): read from the player's disc or boot file at start-up,
 * decoded, brought to 44.1 kHz and installed with ui_sound_set.  A game that
 * keeps them another way (a sound bank) has its own ui_sound_start instead.
 * Every sound that cannot be had stays the built-in one, and one log line
 * says which and why.  Plain C but for the thread. */
#include "ui_sound.h"
#include "dcrt_env.h"
#include "discfile.h"
#include "gamedesc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define MS_MAX_BYTES (2u << 20)   /* a menu sound is short: more is a wrong table */
#define MS_MAX_SECONDS 4u         /* played at most */

static uint32_t ms_le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned ms_le16(const uint8_t *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }

/* the AICA's 4-bit ADPCM (aica_voice.c), low nibble first */
static void ms_adpcm(const uint8_t *src, uint32_t n, int16_t *out) {
    static const int32_t step[8] = {230, 230, 230, 230, 307, 409, 512, 614};
    int32_t pred = 0, q = 127;
    for (uint32_t i = 0; i < n; i++) {
        unsigned code = (i & 1) ? src[i >> 1] >> 4 : src[i >> 1] & 15, mag = code & 7;
        int32_t d = (q * (int32_t)(2 * mag + 1)) >> 3;
        if (d > 0x7FFF) d = 0x7FFF;
        pred = (code & 8) ? pred - d : pred + d;
        pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        q = (q * step[mag]) >> 8;
        q = q < 127 ? 127 : q > 24576 ? 24576 : q;
        out[i] = (int16_t)pred;
    }
}

int menusound_decode(const struct game_menu_sound *m, const uint8_t *d, uint32_t n, int16_t **out, uint32_t *out_n, char *why,
                     size_t cap) {
#define FAIL(...) do { snprintf(why, cap, __VA_ARGS__); return -1; } while (0)
    unsigned fmt = m->format, rate = m->rate, ch = 1;
    if (fmt == MSND_WAV) {
        if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) FAIL("not a WAVE file");
        uint32_t at = 12, dn = 0;
        const uint8_t *data = NULL;
        unsigned tag = 0, bits = 0, wrate = 0;
        while (at <= n && n - at >= 8 && !data) {
            uint32_t len = ms_le32(d + at + 4), left = n - at - 8;
            const uint8_t *b = d + at + 8;
            if (!memcmp(d + at, "fmt ", 4) && len >= 16 && len <= left) {
                tag = ms_le16(b);
                ch = ms_le16(b + 2);
                wrate = ms_le32(b + 4);
                bits = ms_le16(b + 14);
            } else if (!memcmp(d + at, "data", 4)) {
                data = b;
                dn = len < left ? len : left;
            }
            if (len > left) break;
            at += 8 + len + (len & 1);
        }
        if (tag == 1 && bits == 16 && (ch == 1 || ch == 2)) fmt = MSND_PCM16;
        else if (tag == 0x20 && bits == 4 && ch == 1) fmt = MSND_ADPCM;   /* Yamaha's ADPCM is the AICA's */
        else FAIL("WAVE format %u, %u bits, %u channels is not read here", tag, bits, ch);
        if (!data) FAIL("a WAVE file without samples");
        if (!rate) rate = wrate;
        d = data;
        n = dn;
    } else {
        if (m->header > n) FAIL("%u bytes, shorter than its header", n);
        uint32_t len = m->length ? m->length : n - m->header;
        if (m->header_length24) {
            if (m->header < 4) FAIL("header_length24 needs a header of 4 bytes or more");
            len = ms_le32(d) & 0xFFFFFFu;
        }
        if (len > n - m->header) FAIL("%u bytes of samples named, %u there", len, n - m->header);
        d += m->header;
        n = len;
    }
    if (rate < 1000 || rate > 96000) FAIL("a rate of %u Hz", rate);
    uint32_t cnt = fmt == MSND_ADPCM ? n * 2 : n / 2 / ch;
    if (fmt != MSND_ADPCM && fmt != MSND_PCM16) FAIL("format %u", fmt);
    if (cnt < 32) FAIL("no samples");
    int16_t *in = (int16_t *)malloc(cnt * sizeof *in);
    const double step = (double)rate / UI_SND_RATE;
    uint32_t max = m->max_ms ? (uint32_t)((uint64_t)m->max_ms * UI_SND_RATE / 1000u) : UI_SND_RATE * MS_MAX_SECONDS;
    if (max > UI_SND_RATE * MS_MAX_SECONDS) max = UI_SND_RATE * MS_MAX_SECONDS;
    uint32_t want = (uint32_t)((double)(cnt - 1) / step) + 1, k = want < max ? want : max;
    int16_t *o = k ? (int16_t *)malloc(k * sizeof *o) : NULL;
    if (!in || !o) {
        free(in);
        free(o);
        FAIL("no memory");
    }
    if (fmt == MSND_ADPCM) ms_adpcm(d, cnt, in);
    else
        for (uint32_t i = 0; i < cnt; i++)
            in[i] = ch == 1 ? (int16_t)ms_le16(d + 2 * i)
                            : (int16_t)(((int)(int16_t)ms_le16(d + 4 * i) + (int16_t)ms_le16(d + 4 * i + 2)) / 2);
    int loud = 0;
    for (uint32_t i = 0; i < k; i++) {   /* linear, as the AICA plays */
        double p = i * step;
        uint32_t j = (uint32_t)p;
        double a = in[j], b = j + 1 < cnt ? in[j + 1] : 0.0;
        o[i] = (int16_t)lrint(a + (b - a) * (p - j));
        loud |= o[i] > 64 || o[i] < -64;
    }
    free(in);
    if (!loud) {
        free(o);
        FAIL("silent");
    }
    /* the end faded: 20 ms when cut short, else 3 ms */
    uint32_t fade = k < want ? UI_SND_RATE / 50 : UI_SND_RATE * 3 / 1000;
    if (fade > k) fade = k;
    for (uint32_t i = 0; i < fade; i++) o[k - 1 - i] = (int16_t)((int32_t)o[k - 1 - i] * (int32_t)i / (int32_t)fade);
    *out = o;
    *out_n = k;
    return 0;
#undef FAIL
}

static char g_ms_boot[1024];
void menusound_set_boot(const char *path) { snprintf(g_ms_boot, sizeof g_ms_boot, "%s", path ? path : ""); }

/* the bytes a table row speaks of: from its offset to its end (or the file's) */
static uint8_t *ms_read(const struct game_menu_sound *m, uint32_t *n, char *why, size_t cap) {
    uint32_t lba = 0, size = 0;
    FILE *f = NULL;
    if (m->file) {
        if (discfile_find(m->file, &lba, &size) != 0) { snprintf(why, cap, "%s is not on the disc", m->file); return NULL; }
    } else {
        long l = -1;
        f = g_ms_boot[0] ? fopen(g_ms_boot, "rb") : NULL;
        if (f && fseek(f, 0, SEEK_END) == 0) l = ftell(f);
        if (l <= 0) {
            if (f) fclose(f);
            snprintf(why, cap, "the boot file cannot be read");
            return NULL;
        }
        size = (uint32_t)l;
    }
    uint8_t *b = NULL;
    uint32_t len = m->offset < size ? size - m->offset : 0;
    if (m->length && (uint64_t)m->header + m->length < len) len = m->header + m->length;
    if (!len) snprintf(why, cap, "offset %u is past the end", m->offset);
    else if (len > MS_MAX_BYTES) snprintf(why, cap, "%u bytes: give its length", len);
    else if (!(b = (uint8_t *)malloc(len))) snprintf(why, cap, "no memory");
    else if (f ? fseek(f, (long)m->offset, SEEK_SET) != 0 || fread(b, 1, len, f) != len : discfile_read(lba, m->offset, len, b) != 0) {
        snprintf(why, cap, "%s could not be read", m->file ? m->file : "the boot file");
        free(b);
        b = NULL;
    }
    if (f) fclose(f);
    *n = len;
    return b;
}

static void ms_run(void) {
    static const char *const names[UI_SND_COUNT] = {"move", "select", "back", "tick", "saved", "deny"};
    const char *e = dcrt_getenv("DCRT_MENU_SOUND_SOURCE");   /* builtin: never the game's (tests, A/B) */
    if (e && !strcmp(e, "builtin")) {
        fprintf(stderr, "[ui_sound] menu sounds: built-in (DCRT_MENU_SOUND_SOURCE=builtin)\n");
        return;
    }
    const game_desc_ops *g = game_ops();
    char left[700] = "";
    int own = 0;
    for (int id = 0; id < UI_SND_COUNT; id++) {
        char why[160] = "the game names none";
        int ok = 0;
        for (int i = 0; i < g->nmenu_sounds; i++) {
            const struct game_menu_sound *m = &g->menu_sounds[i];
            if (m->id != id) continue;
            uint32_t n = 0, k = 0;
            int16_t *pcm = NULL;
            uint8_t *b = ms_read(m, &n, why, sizeof why);
            if (b && menusound_decode(m, b, n, &pcm, &k, why, sizeof why) == 0)
                ok = ui_sound_set(id, pcm, k, m->gain_q15 ? m->gain_q15 : 32768) == 0;
            free(pcm);
            free(b);
        }
        own += ok;
        if (ok && ui_sound_logging()) {   /* DCRT_UI_SOUND_LOG=1 */
            uint32_t k = ui_sound_render(id, NULL, 0);
            fprintf(stderr, "[ui_sound] %s: the game's, %u frames\n", names[id], k);
        }
        if (!ok) snprintf(left + strlen(left), sizeof left - strlen(left), "%s%s: %s", left[0] ? "; " : "", names[id], why);
    }
    if (own == UI_SND_COUNT) fprintf(stderr, "[ui_sound] menu sounds: the game's own\n");
    else if (own) fprintf(stderr, "[ui_sound] menu sounds: the game's own, %d of %d built-in (%s)\n", UI_SND_COUNT - own, UI_SND_COUNT, left);
    else fprintf(stderr, "[ui_sound] menu sounds: built-in (%s)\n", left);
}

#ifdef _WIN32
static DWORD WINAPI ms_thread(LPVOID arg) {
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    ms_run();
    return 0;
}
#endif
void menusound_start(void) {
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, ms_thread, NULL, 0, NULL);
    if (t) { CloseHandle(t); return; }
#endif
    ms_run();
}
