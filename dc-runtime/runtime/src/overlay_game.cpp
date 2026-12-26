/* The running game's own Settings rows (overlay_internal.h ov_game_rows), as
 * the game registered them (game.h sh4rt_game_def.rows). */
#include "overlay_internal.h"
#include "game.h"

static const ov_game_rows k_no_rows = {};

const ov_game_rows *ov_game_rows_get() {
    const ov_game_rows *r = sh4rt_game()->rows;
    return r ? r : &k_no_rows;
}
