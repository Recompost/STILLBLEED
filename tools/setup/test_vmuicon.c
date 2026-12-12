/* test_setup_vmuicon: the VMU-icon-to-ICO converter and the icon locator
 * (tools/setup/vmuicon.c) on a made-up 32x32 icon and a synthetic boot file.
 * No game data: the palette, the picture and the "boot file" are invented
 * here. */
#include "vmuicon.h"

#include "miniz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c, ...)                                   \
    do {                                                \
        if (c) printf("ok    ");                        \
        else { printf("FAIL  "); fails++; }             \
        printf(__VA_ARGS__);                            \
        printf("\n");                                   \
    } while (0)

static unsigned rd16(const uint8_t *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)rd16(p) | (uint32_t)rd16(p + 2) << 16; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* the made-up icon: entry 0 transparent, 1 opaque red, 2 half-transparent
 * green, 3 opaque white; a white frame, a red diagonal, green elsewhere and
 * a transparent top-left 4x4 corner */
static uint8_t ICON[VMUICON_BYTES];
static int pix_index(int x, int y) {
    if (x < 4 && y < 4) return 0;
    if (x == y) return 1;
    if (x == 0 || y == 0 || x == 31 || y == 31) return 3;
    return 2;
}
static void make_icon(void) {
    const unsigned pal[4] = {0x0000, 0xFF00, 0x80F0, 0xFFFF};   /* ARGB4444 */
    memset(ICON, 0, sizeof ICON);
    for (int i = 0; i < 4; i++) { ICON[i * 2] = (uint8_t)pal[i]; ICON[i * 2 + 1] = (uint8_t)(pal[i] >> 8); }
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int i = y * 32 + x, v = pix_index(x, y);
            ICON[VMUICON_PAL_BYTES + i / 2] |= (uint8_t)((i & 1) ? v : v << 4);
        }
}
/* RGBA the converter must give for index v */
static void want_rgba(int v, uint8_t o[4]) {
    static const uint8_t t[4][4] = {{0, 0, 0, 0}, {255, 0, 0, 255}, {0, 255, 0, 136}, {255, 255, 255, 255}};
    memcpy(o, t[v], 4);
}

static void test_rgba_and_scale(void) {
    uint8_t rgba[32 * 32 * 4];
    vmuicon_to_rgba(ICON, ICON + VMUICON_PAL_BYTES, rgba);
    int bad = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            uint8_t w[4];
            want_rgba(pix_index(x, y), w);
            bad += memcmp(rgba + (y * 32 + x) * 4, w, 4) != 0;
        }
    CHECK(!bad, "to_rgba: every pixel (high nibble left, ARGB4444, alpha 0..15 -> 0..255): %d wrong", bad);

    for (int k = 0; k < VMUICON_NSIZES; k++) {
        int s = vmuicon_sizes[k];
        uint8_t *o = (uint8_t *)malloc((size_t)s * (size_t)s * 4);
        vmuicon_scale(rgba, s, o);
        bad = 0;
        for (int y = 0; y < s; y++)
            for (int x = 0; x < s; x++)
                bad += memcmp(o + ((size_t)y * (size_t)s + (size_t)x) * 4, rgba + ((y * 32 / s) * 32 + x * 32 / s) * 4, 4) != 0;
        /* nearest neighbour keeps hard edges: no colour that is not in the icon */
        int foreign = 0;
        for (int i = 0; i < s * s; i++) {
            int in = 0;
            for (int v = 0; v < 4 && !in; v++) {
                uint8_t w[4];
                want_rgba(v, w);
                in = !memcmp(o + i * 4, w, 4);
            }
            foreign += !in;
        }
        CHECK(!bad && !foreign, "scale %d: nearest neighbour (%d wrong, %d blended)", s, bad, foreign);
        free(o);
    }
}

/* the PNG's pixels (8-bit RGBA, filter 0 rows as miniz writes them) */
static uint8_t *png_pixels(const uint8_t *p, size_t n, int *w, int *h) {
    if (n < 8 || memcmp(p, "\x89PNG\r\n\x1a\n", 8)) return NULL;
    uint8_t *z = NULL;
    size_t zn = 0;
    *w = *h = 0;
    for (size_t at = 8; at + 12 <= n;) {
        uint32_t len = be32(p + at);
        const uint8_t *type = p + at + 4, *d = p + at + 8;
        if (at + 12 + len > n) break;
        if (!memcmp(type, "IHDR", 4)) {
            *w = (int)be32(d);
            *h = (int)be32(d + 4);
            if (d[8] != 8 || d[9] != 6) return NULL;
        } else if (!memcmp(type, "IDAT", 4)) {
            z = (uint8_t *)realloc(z, zn + len);
            memcpy(z + zn, d, len);
            zn += len;
        }
        at += 12 + len;
    }
    if (!*w || !z) { free(z); return NULL; }
    mz_ulong rawn = (mz_ulong)((size_t)*h * ((size_t)*w * 4 + 1));
    uint8_t *raw = (uint8_t *)malloc(rawn), *px = (uint8_t *)malloc((size_t)*w * (size_t)*h * 4);
    int ok = mz_uncompress(raw, &rawn, z, (mz_ulong)zn) == MZ_OK;
    for (int y = 0; ok && y < *h; y++) {
        const uint8_t *row = raw + (size_t)y * ((size_t)*w * 4 + 1);
        ok = row[0] == 0;
        memcpy(px + (size_t)y * (size_t)*w * 4, row + 1, (size_t)*w * 4);
    }
    free(z);
    free(raw);
    if (!ok) { free(px); return NULL; }
    return px;
}

static void test_ico(void) {
    size_t n = 0;
    uint8_t *ico = vmuicon_make_ico(ICON, 1, &n);
    CHECK(ico && n > 6 + 16 * VMUICON_NSIZES, "make_ico: a file (%zu bytes)", n);
    if (!ico) return;
    CHECK(rd16(ico) == 0 && rd16(ico + 2) == 1 && rd16(ico + 4) == VMUICON_NSIZES, "ICONDIR: reserved 0, type 1, %d images",
          VMUICON_NSIZES);
    uint8_t rgba[32 * 32 * 4];
    vmuicon_to_rgba(ICON, ICON + VMUICON_PAL_BYTES, rgba);
    size_t prev_end = 6 + 16 * VMUICON_NSIZES;
    for (int k = 0; k < VMUICON_NSIZES; k++) {
        const uint8_t *e = ico + 6 + 16 * k;
        int s = vmuicon_sizes[k];
        uint32_t len = rd32(e + 8), off = rd32(e + 12);
        CHECK(e[0] == (s & 255) && e[1] == (s & 255) && rd16(e + 4) == 1 && rd16(e + 6) == 32,
              "entry %d: %dx%d, 1 plane, 32 bpp", k, s, s);
        CHECK(off == prev_end && (size_t)off + len <= n, "entry %d: data at %u, %u bytes, inside the file", k, off, len);
        prev_end = (size_t)off + len;
        if ((size_t)off + len > n) continue;
        uint8_t *want = (uint8_t *)malloc((size_t)s * (size_t)s * 4);
        vmuicon_scale(rgba, s, want);
        const uint8_t *d = ico + off;
        if (s >= 128) {
            int w, h;
            uint8_t *px = png_pixels(d, len, &w, &h);
            CHECK(px && w == s && h == s && !memcmp(px, want, (size_t)s * (size_t)s * 4),
                  "entry %d: a %dx%d RGBA PNG with the scaled icon", k, s, s);
            free(px);
        } else {
            int bad = 0, maskbad = 0;
            size_t mrow = (size_t)((s + 31) / 32) * 4;
            const uint8_t *px = d + 40, *mask = px + (size_t)s * (size_t)s * 4;
            CHECK(rd32(d) == 40 && rd32(d + 4) == (uint32_t)s && rd32(d + 8) == (uint32_t)s * 2 && rd16(d + 14) == 32 &&
                      len == 40 + (size_t)s * (size_t)s * 4 + mrow * (size_t)s,
                  "entry %d: BITMAPINFOHEADER %dx%d (height doubled), 32 bpp, with its AND mask", k, s, s * 2);
            for (int y = 0; y < s; y++)
                for (int x = 0; x < s; x++) {
                    const uint8_t *q = px + ((size_t)(s - 1 - y) * (size_t)s + (size_t)x) * 4;   /* bottom-up BGRA */
                    const uint8_t *w = want + ((size_t)y * (size_t)s + (size_t)x) * 4;
                    bad += q[0] != w[2] || q[1] != w[1] || q[2] != w[0] || q[3] != w[3];
                    int m = mask[(size_t)(s - 1 - y) * mrow + (size_t)(x >> 3)] >> (7 - (x & 7)) & 1;
                    maskbad += m != (w[3] == 0);
                }
            CHECK(!bad && !maskbad, "entry %d: pixels bottom-up BGRA (%d wrong), AND mask = transparency (%d wrong)", k,
                  bad, maskbad);
        }
        free(want);
    }
    CHECK(prev_end == n, "the images fill the file exactly");
    /* frame 0 of an animated icon: more frames change nothing */
    uint8_t two[VMUICON_BYTES + VMUICON_FRAME_BYTES];
    memcpy(two, ICON, VMUICON_BYTES);
    memset(two + VMUICON_BYTES, 0x11, VMUICON_FRAME_BYTES);
    size_t n2 = 0;
    uint8_t *ico2 = vmuicon_make_ico(two, 2, &n2);
    CHECK(ico2 && n2 == n && !memcmp(ico, ico2, n), "two frames: frame 0 is used");
    CHECK(vmuicon_make_ico(ICON, 0, &n2) == NULL, "no frames: no icon");
    free(ico2);
    free(ico);
}

static void put32le(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void test_locate(void) {
    const uint32_t load = VMUICON_LOAD_ADDR;
    const size_t n = 0x4000, at = 0x2004, pool = 0x1000;
    uint8_t *bin = (uint8_t *)malloc(n);
    for (size_t i = 0; i < n; i++) bin[i] = (uint8_t)(i * 7 + 3);
    /* decoy copies of the name with no icon in front */
    memcpy(bin + 0x300, "ILLBLEED.SAV", 13);
    memcpy(bin + 0x3000, "ILLBLEED.SAV", 13);
    memcpy(bin + at, ICON, VMUICON_BYTES);
    memcpy(bin + at + VMUICON_BYTES, "ILLBLEED.SAV", 13);
    put32le(bin + pool, load + (uint32_t)at);
    put32le(bin + pool + 4, load + (uint32_t)at + VMUICON_PAL_BYTES);
    size_t off = 0;
    char why[300] = "";
    int r = vmuicon_locate(bin, n, load, &off, why, sizeof why);
    CHECK(r == 0 && off == at, "locate: the one copy of the name with the icon and its literal pool (0x%zX) %s", off, why);

    put32le(bin + pool + 4, 0);
    r = vmuicon_locate(bin, n, load, &off, why, sizeof why);
    CHECK(r != 0 && strstr(why, "literal pool"), "locate: without the literal pool, no icon (%s)", why);
    put32le(bin + pool + 4, load + (uint32_t)at + VMUICON_PAL_BYTES);

    uint8_t pal0[VMUICON_PAL_BYTES];
    memcpy(pal0, bin + at, sizeof pal0);
    memset(bin + at, 0, VMUICON_PAL_BYTES);
    r = vmuicon_locate(bin, n, load, &off, why, sizeof why);
    CHECK(r != 0, "locate: an all-zero palette is no icon (%s)", why);
    memcpy(bin + at, pal0, sizeof pal0);

    /* a second icon the same way: ambiguous */
    const size_t at2 = 0x3800;
    memcpy(bin + at2, ICON, VMUICON_BYTES);
    memcpy(bin + at2 + VMUICON_BYTES, "ILLBLEED.SAV", 13);
    put32le(bin + pool + 8, load + (uint32_t)at2);
    put32le(bin + pool + 12, load + (uint32_t)at2 + VMUICON_PAL_BYTES);
    r = vmuicon_locate(bin, n, load, &off, why, sizeof why);
    CHECK(r != 0 && strstr(why, "2 copies"), "locate: two candidates are refused (%s)", why);

    memset(bin, 0, n);
    r = vmuicon_locate(bin, n, load, &off, why, sizeof why);
    CHECK(r != 0 && strstr(why, "not in the boot file"), "locate: no name, no icon (%s)", why);
    r = vmuicon_locate(bin, 5, load, &off, why, sizeof why);
    CHECK(r != 0, "locate: a tiny file (%s)", why);
    free(bin);
}

int main(void) {
    make_icon();
    test_rgba_and_scale();
    test_ico();
    test_locate();
    printf("%s: %d failure(s)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
