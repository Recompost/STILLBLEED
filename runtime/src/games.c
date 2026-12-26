/* The game this build registers with the runtime: see the runtime's game.h
 * sh4rt_registry. */
#include "games.h"

#ifdef _WIN32
#define ROWS(r) (&(r))   /* the Settings rows are the overlay's (Windows) */
#else
#define ROWS(r) NULL
#endif

/* Illbleed (USA): 1ST_READ.BIN is 1,390,308 bytes */
static const sh4rt_game_def k_illbleed = {
    .id = "illbleed", .name = "Illbleed", .boot_size = 1390308u, .boot_has = NULL, .ops = &game_ops_illbleed,
    .rows = ROWS(ov_rows_illbleed),
};

static const sh4rt_game_def *const k_games[] = {&k_illbleed, NULL};
/* an unknown boot file shows Illbleed's menus, assists and developer
 * readouts, as STILLBLEED always did; before the boot file is identified the
 * game is Illbleed (the first) */
const sh4rt_game_registry sh4rt_registry = {.games = k_games, .unknown_menus = &k_illbleed};
