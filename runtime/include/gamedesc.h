/* What the shared menus need to know about the game (game_illbleed.c for
 * this one): the wordmark, the area a quick save was made in, and the game's
 * own options for the quick menu's small submenu.  The quick menu
 * (overlay_quickmenu.cpp) never names a game: another recompilation provides
 * its own descriptor and reuses the menu as it is. */
#ifndef GAMEDESC_H
#define GAMEDESC_H

#include <stddef.h>
#include <stdint.h>

#include "sh4.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* the wordmark, drawn tracked in two colours (0xRRGGBB): word_a then word_b */
    const char *word_a, *word_b;
    uint32_t col_a, col_b;
    const char *version;   /* under the wordmark ("" when unknown) */
} game_desc;
const game_desc *game_desc_get(void);

/* the area the player is in, for a quick save's label (the quick menu's Quick
 * load list); "" when unknown, short (a few words).  Called on the emulation
 * thread when a quick save is asked for; must only read guest state. */
void game_area_name(sh4_ctx *c, char *out, size_t cap);

/* the quick menu's "Camera / movement" submenu: On / Off options of the
 * game's.  value: the option (non-zero on); shown_inverted: the row shows the
 * option's opposite (an option stored as "not flipped"); changed: after the
 * player flipped it (may be NULL).  Returns the count. */
typedef struct {
    const char *label;
    int *value;
    int shown_inverted;
    void (*changed)(void);
} game_toggle;
int game_quick_toggles(const game_toggle **out);

#ifdef __cplusplus
}
#endif
#endif
