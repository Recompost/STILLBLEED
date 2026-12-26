/* The game's own VMU save icon (tools/setup/vmuicon.c makes the exe's icon
 * from it), read at start-up on the player's PC for the quick save / load
 * indicator (overlay.cpp): from the player's 1ST_READ.BIN, or, for a game
 * whose descriptor names one (gamedesc.h save_icon_file), from a file of its
 * own on the player's disc.  Nothing of it is in the repository or the
 * release. */
#ifndef DCRT_SAVEICON_H
#define DCRT_SAVEICON_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* reads the boot file at path and keeps its icon (frame 0) as 32x32 RGBA;
 * 0 on success, else -1 (logged: the indicator falls back to the text toast) */
int saveicon_load_boot(const char *path);
/* the same from the disc file save_icon_file, once the disc is open; 0 when
 * the game names none */
int saveicon_load_disc(void);
/* its bytes to 32x32 RGBA; 0, or -1 with the reason in why */
int saveicon_from_file(const uint8_t *file, size_t n, uint8_t rgba32[32 * 32 * 4], char *why, size_t wcap);
/* games other than Illbleed (another game): the palette and frame-0 offsets in the boot
 * file from the save code's VMS header description (saveicon.c); 0 or -1 */
int saveicon_locate_vms(const uint8_t *bin, size_t n, size_t *pal_off, size_t *bmp_off, char *why, size_t wcap);
/* the icon, 32x32 RGBA rows top first, or NULL when it was not found */
const uint8_t *saveicon_rgba(void);
/* nearest-neighbour scale of a 32x32 RGBA icon to size x size RGBA */
void saveicon_scale(const uint8_t rgba32[32 * 32 * 4], int size, uint8_t *out);
/* a .ico (16, 32, 48 and 256 px, BMP images with alpha) of a 32x32 RGBA
 * icon: malloc'd (free()), or NULL */
uint8_t *saveicon_make_ico(const uint8_t rgba32[32 * 32 * 4], size_t *len);
/* <game exe> --write-icon <out.ico> [<1ST_READ.BIN>]: the game's icon (the
 * player's own boot file, or the disc hle_find_disc finds beside it) to out;
 * 0, else 1 (logged).  The shortcut icon of
 * a package, made from the local disc at package time, never committed. */
int saveicon_write_ico(const char *boot, const char *out);

#ifdef __cplusplus
}
#endif

#endif
