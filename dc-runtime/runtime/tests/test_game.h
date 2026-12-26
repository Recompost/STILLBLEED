/* Which game a test runs as (game.h sh4rt_game_set).
 *
 * test_game(id): the registered game, for a section about that game's own
 * texts, presets or keys.  A build without it (each game's build registers
 * only its own game; the runtime built on its own, DCRT_TESTS_NO_GAME, none)
 * gets NULL and skips the section, with a line saying so: each section runs
 * in the build of the game it is about.
 *
 * test_model(id): for the hardware models both games stand for: the
 * registered game, or on its own the neutral game with that game's model
 * ("illbleed": the released one; "d2": the console's, with another game's renderer
 * flags).  The game repository's test_games checks these against the real ones. */
#pragma once
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const game_hw k_test_hw_released = {
    .released_model = 1, .aica_released_model = 1,
    .no_fb_dither = 1, .bgnd_tag_low_address = 1, .no_pixel_rules = 1, .rtt_native = 1, .no_edge_clamp = 1,
    .auto_light = 1, .auto_max = 5, .oversize_flat_3d = 1, .joined_flat_3d = 1, .utc_clock = 1,
};
static const game_hw k_test_hw_console = {
    .ta_follows_aspect = 1, .aica_oneshot_clears_kyonb = 1,
    .stretch_screen_effects = 1, .sharp_2d_uncapped = 1, .msaa_depth_upfront = 1, .integer_scale = 1,
};

static inline const sh4rt_game_def *test_game(const char *id) {
    const sh4rt_game_def *g = sh4rt_game_find(id);
    if (g) return g;
    printf("not run: a section about the game \"%s\" (not in this build)\n", id);
    return NULL;
}

static inline const sh4rt_game_def *test_model(const char *id) {
    const sh4rt_game_def *g = sh4rt_game_find(id);
    if (g) return g;
    static game_desc_ops ops[2];
    static sh4rt_game_def def[2];
    const int con = !strcmp(id, "d2");
    ops[con] = *sh4rt_game_other.ops;
    ops[con].hw = con ? k_test_hw_console : k_test_hw_released;
    def[con] = sh4rt_game_other;
    def[con].id = id;
    def[con].ops = &ops[con];
    return &def[con];
}
