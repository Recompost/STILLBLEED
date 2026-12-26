/* A file of the disc in the drive (discfile.h).  ISO 9660, ECMA-119: the
 * primary volume descriptor in sector 16 of the session, directory records
 * with the extent at +2, the size at +10, flags at +25, the name at +33. */
#include "discfile.h"
#include "sh4rt.h"   /* gdrom_* */

#include <string.h>

static uint32_t df_le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static int df_upper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

/* one name (nl characters) in the directory at lba */
static int df_in_dir(uint32_t *lba, uint32_t *size, const char *name, size_t nl, int want_dir) {
    uint8_t s[2048];
    uint32_t nsec = *size / 2048u + (*size % 2048u != 0);
    if (nsec > 256u) nsec = 256u;   /* a damaged size must not mean a million reads */
    for (uint32_t k = 0; k < nsec; k++) {
        if (gdrom_read_sectors(*lba + 150u + k, 1, s, 0) != 0) return -1;
        for (uint32_t o = 0; o + 34u <= 2048u && s[o]; o += s[o]) {
            uint32_t fl = s[o + 32];
            if (s[o] < 34u || o + s[o] > 2048u || 33u + fl > s[o]) break;
            if (!!(s[o + 25] & 2) != want_dir || fl < nl || (fl > nl && s[o + 33 + nl] != ';')) continue;
            size_t i = 0;
            while (i < nl && df_upper(s[o + 33 + i]) == df_upper((unsigned char)name[i])) i++;
            if (i < nl) continue;
            *lba = df_le32(s + o + 2);
            *size = df_le32(s + o + 10);
            return 0;
        }
    }
    return -1;
}

int discfile_find(const char *path, uint32_t *lba, uint32_t *size) {
    uint8_t pvd[2048];
    if (!path || !*path || !gdrom_is_open() || gdrom_read_sectors(GDROM_HD_START_FAD + 16, 1, pvd, 0) != 0 || pvd[0] != 1 ||
        memcmp(pvd + 1, "CD001", 5))
        return -1;
    uint32_t l = df_le32(pvd + 156 + 2), n = df_le32(pvd + 156 + 10);
    for (;;) {
        const char *sep = strchr(path, '/');
        size_t nl = sep ? (size_t)(sep - path) : strlen(path);
        if (!nl || df_in_dir(&l, &n, path, nl, sep != NULL) != 0) return -1;
        if (!sep) break;
        path = sep + 1;
    }
    *lba = l;
    *size = n;
    return 0;
}

int discfile_read(uint32_t lba, uint32_t off, uint32_t len, uint8_t *dst) {
    uint8_t s[2048];
    while (len) {
        uint32_t in = off % 2048u, k = 2048u - in < len ? 2048u - in : len;
        if (gdrom_read_sectors(lba + 150u + off / 2048u, 1, s, 0) != 0) return -1;
        memcpy(dst, s + in, k);
        dst += k;
        off += k;
        len -= k;
    }
    return 0;
}
