/* Illbleed's own menu sounds (ui_sound_game.c): the SAMPLE.MLT parser on a
 * synthetic file and, given the player's file (argv[1],
 * extracted/files/AMAZON/SAMPLE.MLT), on Illbleed's own.  The runtime's
 * test_ui_sound tests the built-in set, the mix and the volume.
 *
 * UI_SOUND_SAMPLES=<dir> also writes each of the game's sounds as a WAV
 * file there (with argv[1]) for listening. */
#include "ui_sound.h"
#include "illbleed.h"
#include "hostopt.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fail, g_pass;
#define CHECK(cond) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)
#define CHECK_EQ(a, b) do { \
    long long a_ = (long long)(a), b_ = (long long)(b); \
    if (a_ == b_) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, a_, b_); } \
} while (0)

static const char *const k_names[UI_SND_COUNT] = {"move", "select", "back", "tick", "saved", "deny"};
#define MAXF (UI_SND_RATE * 4)

static void write_wav(const char *dir, const char *prefix, const char *name, const int16_t *pcm, uint32_t n) {
    char path[600];
    snprintf(path, sizeof path, "%s/%s_%s.wav", dir, prefix, name);
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); return; }
    uint32_t data = n * 2, v;
    uint16_t s;
    fwrite("RIFF", 1, 4, f); v = 36 + data; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); s = 1; fwrite(&s, 2, 1, f); s = 1; fwrite(&s, 2, 1, f);
    v = UI_SND_RATE; fwrite(&v, 4, 1, f); v = UI_SND_RATE * 2; fwrite(&v, 4, 1, f);
    s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f); fwrite(pcm, 2, n, f);
    fclose(f);
}

static void samples(const char *prefix) {
    const char *dir = getenv("UI_SOUND_SAMPLES");
    if (!dir || !*dir) return;
    static int16_t pcm[MAXF];
    for (int id = 0; id < UI_SND_COUNT; id++) write_wav(dir, prefix, k_names[id], pcm, ui_sound_render(id, pcm, MAXF));
    fprintf(stderr, "wrote the %s sounds to %s\n", prefix, dir);
}

/* ---- the SAMPLE.MLT parser ---- */
typedef struct { const uint8_t *p; uint32_t n; } mem;
static int mem_read(void *ctx, uint32_t off, uint32_t len, uint8_t *dst) {
    const mem *m = (const mem *)ctx;
    if (off > m->n || len > m->n - off) return -1;
    memcpy(dst, m->p + off, len);
    return 0;
}
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* a file like Illbleed's: SOSB bank 0 at 0x160 with the four requests used */
static uint8_t *make_mlt(uint32_t *size, int break_req94) {
    static const struct { int req, lea, oct, fns; } k[4] = {{30, 8683, -1, 461}, {32, 10766, -2, 0}, {42, 24336, 0, 0}, {94, 4398, -2, 613}};
    uint32_t bank = 0x160, desc = 0x10 + 128 * 4, data = desc + 128 * 0x40, total = data;
    for (int i = 0; i < 4; i++) total += (k[i].lea + 1) / 2 + 4;
    uint32_t n = bank + total;
    uint8_t *b = (uint8_t *)calloc(1, n);
    memcpy(b, "SMLT", 4);
    put32(b + 8, 1);
    memcpy(b + 0x20, "SOSB", 4);
    put32(b + 0x20 + 4, 0);
    put32(b + 0x20 + 16, bank);
    put32(b + 0x20 + 20, total);
    uint8_t *s = b + bank;
    memcpy(s, "SOSB", 4);
    put32(s + 12, 128);
    uint32_t at = data;
    uint32_t seed = 99;
    for (int r = 0; r < 128; r++) {
        uint8_t *d = s + desc + r * 0x40;
        put32(s + 0x10 + 4 * r, desc + r * 0x40);
        memcpy(d, "SOSP", 4);
        d[5] = 1;
        put16(d + 10, 100);
        for (int i = 0; i < 4; i++) {
            if (k[i].req != r) continue;
            d[4] = (uint8_t)(at >> 16);
            put16(d + 6, at & 0xFFFF);
            put16(d + 10, (uint32_t)(k[i].lea - (break_req94 && r == 94)));
            put32(d + 16, (uint32_t)(k[i].oct & 15) << 11 | (uint32_t)k[i].fns);
            for (int j = 0; j < (k[i].lea + 1) / 2; j++) {
                seed = seed * 1103515245u + 12345u;
                s[at + j] = (uint8_t)(seed >> 16);
            }
            at += (k[i].lea + 1) / 2 + 4;
        }
    }
    *size = n;
    return b;
}

static void test_parser(void) {
    uint32_t n;
    char why[200];
    uint8_t *b = make_mlt(&n, 0);
    mem m = {b, n};
    CHECK_EQ(ui_sound_game_load(mem_read, &m, n, why, sizeof why), 6);
    for (int id = 0; id < UI_SND_COUNT; id++) CHECK(!strcmp(ui_sound_source(id), "game"));
    static int16_t pcm[MAXF];
    /* request 30 at OCT -1 FNS 461: 8683 samples at 31,977 Hz = 11,974 frames at 44.1 kHz */
    CHECK_EQ(ui_sound_render(UI_SND_MOVE, pcm, MAXF), 11974);
    CHECK_EQ(ui_sound_render(UI_SND_TICK, pcm, MAXF), 3087);   /* 70 ms of it */
    CHECK_EQ(ui_sound_render(UI_SND_DENY, pcm, MAXF), 24336);  /* OCT 0: as stored */
    for (int id = 0; id < UI_SND_COUNT; id++) ui_sound_set_builtin(id);
    free(b);
    /* one descriptor not as on the disc: that sound stays built-in */
    b = make_mlt(&n, 1);
    m.p = b;
    m.n = n;
    CHECK_EQ(ui_sound_game_load(mem_read, &m, n, why, sizeof why), 5);
    CHECK(strstr(why, "94") != NULL);
    CHECK(!strcmp(ui_sound_source(UI_SND_SAVED), "built-in"));
    CHECK(!strcmp(ui_sound_source(UI_SND_MOVE), "game"));
    for (int id = 0; id < UI_SND_COUNT; id++) ui_sound_set_builtin(id);
    /* not a sound file: nothing */
    memcpy(b, "XMLT", 4);
    CHECK_EQ(ui_sound_game_load(mem_read, &m, n, why, sizeof why), 0);
    free(b);
}

/* the player's SAMPLE.MLT: all six are Illbleed's own */
static int test_game_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return 0; }
    fclose(f);
    mem m = {b, (uint32_t)n};
    char why[200];
    CHECK_EQ(ui_sound_game_load(mem_read, &m, (uint32_t)n, why, sizeof why), 6);
    static int16_t pcm[MAXF];
    for (int id = 0; id < UI_SND_COUNT; id++) {
        uint32_t k = ui_sound_render(id, pcm, MAXF);
        int peak = 0;
        for (uint32_t i = 0; i < k; i++) peak = abs(pcm[i]) > peak ? abs(pcm[i]) : peak;
        CHECK(k > 1000 && peak > 1000 && peak < 32768 * 3 / 4);   /* about 10 dB below full scale at most */
    }
    samples("game");
    for (int id = 0; id < UI_SND_COUNT; id++) ui_sound_set_builtin(id);
    free(b);
    return 1;
}

int main(int argc, char **argv) {
    g_hostopt.menu_sounds = 1;
    test_parser();
    int game = argc > 1 && test_game_file(argv[1]);
    printf("test_ui_sound_game: %d passed, %d failed%s\n", g_pass, g_fail, game ? "" : " (no SAMPLE.MLT: the game's own not checked)");
    return g_fail ? 1 : 0;
}
