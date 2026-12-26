/* The registry of the runtime built on its own (the top-level CMakeLists.txt):
 * no game, so every boot file runs as game.h sh4rt_game_other.  A game's build
 * has its own sh4rt_registry instead (docs/DEVELOPING.md). */
#include "game.h"

static const sh4rt_game_def *const k_none[] = {NULL};
const sh4rt_game_registry sh4rt_registry = {.games = k_none};
