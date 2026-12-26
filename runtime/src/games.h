/* The game this build registers with the runtime (game.h sh4rt_registry,
 * games.c): Illbleed. */
#pragma once
#include "game.h"

#ifdef __cplusplus
extern "C" {
#endif
extern const game_desc_ops game_ops_illbleed;        /* game_illbleed.c */
extern const struct ov_game_rows ov_rows_illbleed;   /* overlay_illbleed.cpp */
#ifdef __cplusplus
}
#endif
