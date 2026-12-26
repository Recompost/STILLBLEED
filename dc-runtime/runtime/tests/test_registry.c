/* The game registry (game.h, game.c, gamedesc.c) with a made-up game: this
 * file supplies sh4rt_registry itself, as a new game's build does, so it is
 * also the smallest example of one (docs/DEVELOPING.md "Registering the
 * game").  It runs the same with or without a real game in the build. */
#include "gamedesc.h"
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- a new game's registration ---- */
extern const char dcrt_version[];
static const game_desc k_desc = {"MY ", "GAME", 0x9CD6F2u, 0xECEAE6u, dcrt_version, 0u, 0u};
static void area_name(sh4_ctx *c, char *out, size_t cap) {
    (void)c;
    if (cap) out[0] = 0;
}
static int quick_toggles(const game_toggle **out) {
    *out = NULL;
    return 0;
}
static const game_text k_text = {
    .product = "My Game", .game_name = "My Game", .quit_question = "Quit My Game?",
    .about = "A PC recompilation of My Game",
    .notice = "An unofficial fan project. You need your own copy of the game disc.",
    .prompt_lines = {"As on the Dreamcast.", "Widescreen, sharp HUD."},
    .calibrate_desc = "Calibrate once for your screen.", .limiter_desc = "The limiter turns peaks down smoothly.",
    .indicator_desc = "How a quick save or load says it worked.",
    .disc_product = "", .disc_version = "", .update_repo = "",
};
static int layer(float z) { return z == 0.5f; }
static const game_desc_ops k_ops = {
    .desc = &k_desc, .area_name = area_name, .quick_toggles = quick_toggles, .text = &k_text,
    .screen_2d_layer = layer,
};
static const sh4rt_game_def k_mygame = {
    .id = "mygame", .name = "My Game", .boot_size = 1000, .boot_has = "MY GAME", .ops = &k_ops,
};
/* a second one: recognised by its length alone */
static const game_desc_ops k_ops2 = {.desc = &k_desc, .area_name = area_name, .quick_toggles = quick_toggles, .text = &k_text};
static const sh4rt_game_def k_second = {.id = "second", .name = "Second", .boot_size = 2000, .ops = &k_ops2};
static const sh4rt_game_def *const k_games[] = {&k_mygame, &k_second, NULL};
const sh4rt_game_registry sh4rt_registry = {.games = k_games};
/* -------------------------------------------- */

static int g_fail, g_pass;
#define CHECK(cond) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void env_game(const char *v) {
#ifdef _WIN32
    _putenv_s("DCRT_GAME", v);
#else
    if (v[0]) setenv("DCRT_GAME", v, 1);
    else unsetenv("DCRT_GAME");
#endif
}

int main(void) {
    env_game("");
    /* before detection: the first registered game */
    CHECK(sh4rt_game() == &k_mygame && game_ops() == &k_ops && !strcmp(sh4rt_game_name(), "My Game"));
    static uint8_t boot[2000];
    memcpy(boot + 993, "MY GAME", 7);   /* the last seven of 1,000 bytes */
    sh4rt_game_identify(boot, 1000);
    CHECK(sh4rt_game() == &k_mygame);
    sh4rt_game_identify(boot, 999);      /* another length */
    CHECK(sh4rt_game() == &sh4rt_game_other);
    sh4rt_game_identify(boot, 2000);
    CHECK(sh4rt_game() == &k_second);
    boot[993] = 0;                       /* the length alone is not enough */
    sh4rt_game_identify(boot, 1000);
    CHECK(sh4rt_game() == &sh4rt_game_other);
    /* the variable wins; a word nobody registered is "other" */
    env_game("mygame");
    sh4rt_game_identify(boot, 2000);
    CHECK(sh4rt_game() == &k_mygame);
    env_game("nosuchgame");
    sh4rt_game_identify(boot, 2000);
    CHECK(sh4rt_game() == &sh4rt_game_other);
    env_game("");
    CHECK(sh4rt_game_find("second") == &k_second && sh4rt_game_find("other") == &sh4rt_game_other && !sh4rt_game_find("x"));

    /* a hook the game has, and the neutral answers for the ones it lacks */
    sh4rt_game_set(&k_mygame);
    CHECK(game_ops()->screen_2d_layer && game_ops()->screen_2d_layer(0.5f) == 1);
    CHECK(sh4rt_game_menus() == &k_mygame);
    game_cam_reset();      /* no camera assist: nothing */
    game_cam_recentre();
    CHECK(game_status_log_on() == 0);
    game_status_log_vblank(NULL, 1, 1, 'N');
    int w = 0, h = 0;
    CHECK(game_skip_glyph(&w, &h) == NULL);

    /* an unknown boot file: the console's model, every renderer flag 0, no
     * hook; without unknown_menus its own neutral menus */
    sh4rt_game_set(&sh4rt_game_other);
    CHECK(sh4rt_game_menus() == &sh4rt_game_other);
    static const game_hw zero;
    CHECK(!memcmp(&sh4rt_game_other.ops->hw, &zero, sizeof zero));
    CHECK(!game_ops()->screen_2d_layer && !game_ops()->disc_swap_state_io && !game_ops()->skip_glyph && !game_ops()->hook);
    CHECK(!strcmp(sh4rt_game_name(), "unknown game (no game-specific features)"));
    sh4rt_game_set(NULL);
    CHECK(sh4rt_game() == &k_mygame);
    printf("test_registry: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
