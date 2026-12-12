/* The game's own VMU save icon (the one setup turns into illbleed.exe's
 * icon, tools/setup/vmuicon.c), read at start-up from the player's
 * 1ST_READ.BIN for the quick save / load indicator (overlay.cpp).  Nothing
 * of it is in the repository or the release: it is located in the boot file
 * on the player's PC each run, as setup does. */
#ifndef STILLBLEED_SAVEICON_H
#define STILLBLEED_SAVEICON_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* reads the boot file at path and keeps its icon (frame 0) as 32x32 RGBA;
 * 0 on success, else -1 (logged: the indicator falls back to the text toast) */
int saveicon_load_boot(const char *path);
/* the icon, 32x32 RGBA rows top first, or NULL when it was not found */
const uint8_t *saveicon_rgba(void);

#ifdef __cplusplus
}
#endif

#endif
