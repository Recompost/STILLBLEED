/* A file of the disc in the drive, by its name (ISO 9660), read by the
 * runtime itself: not through the game and not on its clock.  For host
 * features that show or play something of the player's own disc. */
#ifndef DCRT_DISCFILE_H
#define DCRT_DISCFILE_H

#include <stdint.h>

/* finds path ("NAME.EXT" or "DIR/NAME.EXT", upper or lower case, without
 * ";1") in the high-density area; 0, else -1 (no disc, no such file) */
int discfile_find(const char *path, uint32_t *lba, uint32_t *size);
/* reads len bytes from byte off of the file at lba; 0, else -1 */
int discfile_read(uint32_t lba, uint32_t off, uint32_t len, uint8_t *dst);

#endif
