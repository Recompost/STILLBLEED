/* The player's own disc for host features (no game data: a synthetic disc and
 * made-up files).  discfile.c: a file found by its ISO 9660 name, in the root
 * and in a folder, and read across sectors.  saveicon_from_file: an icon that
 * is a file of its own, its palette without alpha made opaque.
 * menusound_decode: ADPCM and 16-bit samples, raw, behind a header, in a WAVE
 * file, against values worked out by hand; damaged tables are refused with a
 * reason. */
#include "discfile.h"
#include "gamedesc.h"
#include "saveicon.h"
#include "sh4rt.h"
#include "ui_sound.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fail, g_pass;
#define CHECK(x) do { if (x) g_pass++; else { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static void put32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> (8 * i)); }
/* one directory record; its length */
static unsigned rec(uint8_t *b, const char *name, uint32_t lba, uint32_t size, int dir) {
    unsigned n = (unsigned)strlen(name), len = (33 + n + 1) & ~1u;
    b[0] = (uint8_t)len;
    put32(b + 2, lba);
    put32(b + 10, size);
    b[25] = dir ? 2 : 0;
    b[32] = (uint8_t)n;
    memcpy(b + 33, name, n);
    return len;
}

#define SECTORS 40
static uint8_t g_disc[SECTORS][2048];

static void test_disc(void) {
    const char *trk = "test_discfile_track03.iso", *gdi = "test_discfile.gdi";
    uint8_t *pvd = g_disc[16];
    pvd[0] = 1;
    memcpy(pvd + 1, "CD001", 5);
    put32(pvd + 156 + 2, 45020);
    put32(pvd + 156 + 10, 4096);
    /* the root: two sectors, the second name only in the second */
    unsigned o = rec(g_disc[20], "FILE", 45030, 3, 0);
    o += rec(g_disc[20] + o, "ICON.ICO;1", 45022, 544, 0);
    rec(g_disc[20] + o, "SOUNDS", 45024, 2048, 1);
    rec(g_disc[21], "LAST.BIN;1", 45026, 5000, 0);
    rec(g_disc[24], "BEEP.ADP;1", 45030, 100, 0);
    for (int i = 0; i < 5000; i++) g_disc[26 + i / 2048][i % 2048] = (uint8_t)(i * 7 + i / 256);
    FILE *f = fopen(trk, "wb");
    CHECK(f != NULL);
    if (!f) return;
    fwrite(g_disc, 1, sizeof g_disc, f);
    fclose(f);
    f = fopen(gdi, "wb");
    if (f) {
        fprintf(f, "1\n3 45000 4 2048 %s 0\n", trk);
        fclose(f);
    }
    uint32_t lba = 0, size = 0;
    CHECK(discfile_find("ICON.ICO", &lba, &size) == -1);   /* no disc yet */
    CHECK(gdrom_open(gdi) == 0);
    CHECK(discfile_find("ICON.ICO", &lba, &size) == 0 && lba == 45022 && size == 544);
    CHECK(discfile_find("last.bin", &lba, &size) == 0 && lba == 45026 && size == 5000);
    uint8_t b[3000];
    CHECK(discfile_read(lba, 1500, 3000, b) == 0);
    int bad = 0;
    for (int i = 0; i < 3000; i++) bad += b[i] != (uint8_t)((i + 1500) * 7 + (i + 1500) / 256);
    CHECK(bad == 0);
    CHECK(discfile_find("SOUNDS/BEEP.ADP", &lba, &size) == 0 && lba == 45030 && size == 100);
    static const char *const none[] = {"ICON.IC", "ICON.ICO2", "SOUNDS", "SOUNDS/ICON.ICO", "ICON.ICO/X", "NONE/BEEP.ADP", "BEEP.ADP", "", "SOUNDS/"};
    for (unsigned i = 0; i < sizeof none / sizeof none[0]; i++) CHECK(discfile_find(none[i], &lba, &size) == -1);
    CHECK(discfile_read(45000 + SECTORS, 0, 10, b) == -1);
    gdrom_close();
    remove(gdi);
    remove(trk);
}

static void test_icon(void) {
    uint8_t f[544] = {0}, px[32 * 32 * 4];
    char why[200] = "";
    for (int i = 0; i < 16; i++) {   /* colour i: red i, green 15 - i, blue 5; no alpha */
        f[2 * i] = (uint8_t)((15 - i) << 4 | 5);
        f[2 * i + 1] = (uint8_t)i;
    }
    for (int i = 0; i < 512; i++) f[32 + i] = (uint8_t)((i * 2 % 16) << 4 | (i * 2 + 1) % 16);   /* high nibble first */
    CHECK(saveicon_from_file(f, sizeof f, px, why, sizeof why) == 0);
    int bad = 0;
    for (int i = 0; i < 32 * 32; i++) {
        int k = i % 16;
        bad += px[4 * i] != k * 17 || px[4 * i + 1] != (15 - k) * 17 || px[4 * i + 2] != 85 || px[4 * i + 3] != 255;
    }
    CHECK(bad == 0);
    f[1] |= 0xF0;   /* one colour with alpha: now the others are transparent */
    CHECK(saveicon_from_file(f, sizeof f, px, why, sizeof why) == 0 && px[3] == 255 && px[7] == 0);
    CHECK(saveicon_from_file(f, 543, px, why, sizeof why) == -1 && strstr(why, "543"));
    memset(f + 32, 0, 512);
    CHECK(saveicon_from_file(f, sizeof f, px, why, sizeof why) == -1 && why[0]);
}

static int dec(const game_menu_sound *m, const uint8_t *d, uint32_t n, int16_t *out, uint32_t *k, char *why) {
    int16_t *p = NULL;
    int r = menusound_decode(m, d, n, &p, k, why, 200);
    if (r == 0) memcpy(out, p, (*k < 1000 ? *k : 1000) * sizeof *out);
    free(p);
    return r;
}

static void test_sound(void) {
    static int16_t out[1000], ref[1000];
    uint8_t d[1000] = {0};
    char why[200] = "";
    uint32_t k = 0;
    /* ADPCM behind a 16-byte header with the length in its low 24 bits */
    d[0] = 200;
    d[3] = 0x5A;                  /* not part of the length */
    d[16] = 0x70;                 /* codes 0, 7 (low nibble first), 8, 0 */
    d[17] = 0x08;
    memset(d + 216, 0x77, 100);   /* past the length: must not be played */
    game_menu_sound m = {.id = UI_SND_MOVE, .header = 16, .header_length24 = 1, .format = MSND_ADPCM, .rate = 44100};
    CHECK(dec(&m, d, 316, out, &k, why) == 0 && k == 400);
    /* step 127: 127 * 1 / 8 = 15; 127 * 15 / 8 = 238; step 127 * 614 / 256 = 304: -304 / 8 = -38;
     * step 304 * 230 / 256 = 273: 273 / 8 = 34 */
    CHECK(out[0] == 15 && out[1] == 253 && out[2] == 215 && out[3] == 249);
    memcpy(ref, out, sizeof ref);
    /* the same samples raw at an offset with a length, and in a WAVE file */
    game_menu_sound r = {.id = UI_SND_MOVE, .length = 200, .format = MSND_ADPCM, .rate = 44100};
    CHECK(dec(&r, d + 16, 300, out, &k, why) == 0 && k == 400 && !memcmp(out, ref, 400 * sizeof *ref));
    uint8_t w[600] = {0};
    memcpy(w, "RIFF", 4);
    memcpy(w + 8, "WAVEfmt ", 8);
    w[16] = 16;
    w[20] = 0x20;
    w[22] = 1;
    put32(w + 24, 44100);
    w[34] = 4;
    memcpy(w + 36, "note", 4);    /* a chunk of an odd length on the way */
    w[40] = 3;
    memcpy(w + 48, "data", 4);
    w[52] = 200;
    memcpy(w + 56, d + 16, 200);
    game_menu_sound v = {.id = UI_SND_MOVE, .format = MSND_WAV};
    CHECK(dec(&v, w, 300, out, &k, why) == 0 && k == 400 && !memcmp(out, ref, 400 * sizeof *ref));
    w[20] = 2;
    CHECK(dec(&v, w, 300, out, &k, why) == -1 && strstr(why, "format 2"));
    /* 16-bit at half the rate: every second frame is a sample, those between are halfway */
    for (int i = 0; i < 400; i++) {
        d[2 * i] = (uint8_t)(i * 40);
        d[2 * i + 1] = (uint8_t)((i * 40) >> 8);
    }
    game_menu_sound p = {.id = UI_SND_MOVE, .format = MSND_PCM16, .rate = 22050};
    CHECK(dec(&p, d, 800, out, &k, why) == 0 && k == 799);
    int bad = 0;
    for (int i = 0; i < 600; i++) bad += out[i] != i * 20;
    CHECK(bad == 0);
    p.max_ms = 10;                /* cut and faded to nothing */
    CHECK(dec(&p, d, 800, out, &k, why) == 0 && k == 441 && out[440] == 0);
    /* wrong tables */
    CHECK(dec(&m, d, 10, out, &k, why) == -1 && strstr(why, "header"));
    m.header = 16;
    put32(d, 5000);
    CHECK(dec(&m, d, 316, out, &k, why) == -1 && strstr(why, "5000"));
    p.rate = 0;
    CHECK(dec(&p, d, 800, out, &k, why) == -1 && strstr(why, "rate"));
    p.rate = 22050;
    memset(d, 0, sizeof d);
    CHECK(dec(&p, d, 800, out, &k, why) == -1 && strstr(why, "silent"));
}

int main(void) {
    test_disc();
    test_icon();
    test_sound();
    printf("test_discfile: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
