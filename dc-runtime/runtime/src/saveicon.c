/* The game's VMU save icon for the quick save / load indicator (saveicon.h).
 * The locator and the 4-bit-to-RGBA conversion are setup's own
 * (tools/setup/vmuicon.c, compiled in here with BMP-only .ico images), so the
 * indicator shows exactly the picture the desktop icon is made from. */
#define VMUICON_NO_PNG
#include "../../tools/setup/vmuicon.c"

#include "saveicon.h"
#include "gamedesc.h"
#include "discfile.h"
#include "sh4rt.h"  /* gdrom_open, hle_find_disc */
#include "dcrt_env.h"
#include "game.h"   /* sh4rt_game_identify: --write-icon names the boot file's game */

#include <stdio.h>
#include <stdlib.h>

static uint8_t g_icon[32 * 32 * 4];
static int g_icon_ok;

/* Games other than Illbleed (another game): the icon from the save code's VMS header
 * description (setup's vmuicon_locate_vms, the same search setup makes the
 * desktop icon with) */
int saveicon_locate_vms(const uint8_t *bin, size_t n, size_t *pal_off, size_t *bmp_off, char *why, size_t wcap) {
    return vmuicon_locate_vms(bin, n, VMUICON_LOAD_ADDR, pal_off, bmp_off, why, wcap);
}

int saveicon_from_file(const uint8_t *file, size_t n, uint8_t rgba32[32 * 32 * 4], char *why, size_t wcap) {
    if (n < VMUICON_BYTES) {
        snprintf(why, wcap, "%zu bytes, an icon has %u", n, (unsigned)VMUICON_BYTES);
        return -1;
    }
    if (!vmuicon_looks_like_icon(file, file + VMUICON_PAL_BYTES)) {
        snprintf(why, wcap, "it does not hold an icon (no colours, or fewer than 4 used)");
        return -1;
    }
    vmuicon_to_rgba(file, file + VMUICON_PAL_BYTES, rgba32);
    return 0;
}

int saveicon_load_disc(void) {
    const char *name = game_text_get()->save_icon_file;
    if (!name) return 0;
    uint32_t lba, size;
    uint8_t b[VMUICON_BYTES];
    char why[200];
    g_icon_ok = 0;
    if (discfile_find(name, &lba, &size) != 0) snprintf(why, sizeof why, "not on the disc");
    else if (size >= sizeof b && discfile_read(lba, 0, sizeof b, b) != 0) snprintf(why, sizeof why, "it could not be read");
    else g_icon_ok = saveicon_from_file(b, size < sizeof b ? size : sizeof b, g_icon, why, sizeof why) == 0;
    if (g_icon_ok) fprintf(stderr, "[saveicon] the game's VMU save icon: %s on the disc (the quick save / load indicator)\n", name);
    else fprintf(stderr, "[saveicon] no save icon: %s: %s (quick saves show text)\n", name, why);
    return g_icon_ok ? 0 : -1;
}

int saveicon_load_boot(const char *path) {
    g_icon_ok = 0;
    if (game_text_get()->save_icon_file) return 0;   /* saveicon_load_disc's */
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) {
        fprintf(stderr, "[saveicon] no save icon: the boot file could not be opened (quick saves show text)\n");
        return -1;
    }
    uint8_t *bin = NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    if (n > 0 && n <= 64L << 20 && fseek(f, 0, SEEK_SET) == 0 && (bin = (uint8_t *)malloc((size_t)n)) &&
        fread(bin, 1, (size_t)n, f) != (size_t)n) {
        free(bin);
        bin = NULL;
    }
    fclose(f);
    if (!bin) {
        fprintf(stderr, "[saveicon] no save icon: the boot file could not be read (quick saves show text)\n");
        return -1;
    }
    size_t off = 0, boff = 0;
    char why[256];
    int r;
    if (!game_text_get()->save_icon_vms) {   /* setup's locator (Illbleed) */
        r = vmuicon_locate(bin, (size_t)n, VMUICON_LOAD_ADDR, &off, why, sizeof why);
        boff = off + VMUICON_PAL_BYTES;
    } else {
        r = saveicon_locate_vms(bin, (size_t)n, &off, &boff, why, sizeof why);
    }
    if (r == 0) {
        vmuicon_to_rgba(bin + off, bin + boff, g_icon);
        g_icon_ok = 1;
        fprintf(stderr, "[saveicon] the game's VMU save icon: found in the boot file (the quick save / load indicator)\n");
    } else {
        fprintf(stderr, "[saveicon] no save icon: %s (quick saves show text)\n", why);
    }
    free(bin);
    return r;
}

const uint8_t *saveicon_rgba(void) { return g_icon_ok ? g_icon : NULL; }

void saveicon_scale(const uint8_t rgba32[32 * 32 * 4], int size, uint8_t *out) { vmuicon_scale(rgba32, size, out); }

static const int ico_sizes[] = {16, 32, 48, 256};

uint8_t *saveicon_make_ico(const uint8_t rgba32[32 * 32 * 4], size_t *len) {
    return vmuicon_make_ico_rgba(rgba32, ico_sizes, (int)(sizeof ico_sizes / sizeof ico_sizes[0]), len);
}

int saveicon_write_ico(const char *boot, const char *out) {
    /* which game: Illbleed's icon is found by its save name, others' by
     * their VMS header description (saveicon_load_boot) */
    FILE *f = boot ? fopen(boot, "rb") : NULL;
    if (f) {
        uint8_t *bin = NULL;
        long n = -1;
        if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
        if (n > 0 && n <= 64L << 20 && fseek(f, 0, SEEK_SET) == 0 && (bin = (uint8_t *)malloc((size_t)n)) &&
            fread(bin, 1, (size_t)n, f) == (size_t)n)
            sh4rt_game_identify(bin, (size_t)n);
        free(bin);
        fclose(f);
    }
    int none = saveicon_load_boot(boot) != 0;
    if (!none && game_text_get()->save_icon_file) {
        const char *gdi = dcrt_getenv("DCRT_GDI");
        char found[1024];
        if ((!gdi || !*gdi) && hle_find_disc(boot, found, sizeof found) == 0) gdi = found;
        none = !gdi || !*gdi || gdrom_open(gdi) != 0 || saveicon_load_disc() != 0;
        gdrom_close();
    }
    if (none) {
        fprintf(stderr, "[saveicon] --write-icon: no icon in %s\n", boot ? boot : "(no boot file)");
        return 1;
    }
    size_t len = 0;
    uint8_t *ico = saveicon_make_ico(g_icon, &len);
    FILE *o = ico ? fopen(out, "wb") : NULL;
    int ok = o && fwrite(ico, 1, len, o) == len;
    if (o && fclose(o) != 0) ok = 0;
    free(ico);
    if (!ok) {
        fprintf(stderr, "[saveicon] --write-icon: cannot write %s\n", out);
        if (o) remove(out);
        return 1;
    }
    fprintf(stderr, "[saveicon] wrote %s (%zu bytes: 16, 32, 48 and 256 px, from the game's VMU save icon)\n", out, len);
    return 0;
}
