/* Illbleed's registration and rules (games.c, ill_pad.c): how its boot file
 * is recognised, every hardware / renderer flag and hook the runtime asks the
 * descriptor for, an unknown boot file's menus, the keyboard's fight test
 * the title state for Settings' Title screen, its presets and options and its
 * assists table.  A change here changes the game's picture, sound, save states,
 * controls or settings. */
#include "games.h"
#include "illbleed.h"
#include "titlereset.h"
#include "kbm.h"
#include "hostopt.h"
#include "gamedesc.h"
#include "product_game.h"   /* the installer's names (written from config/package.json) */
#include "test_game.h"   /* the runtime's tests: the models its own tests use */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fail, g_pass;
#define CHECK(cond) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void test_registry(void) {
#ifdef _WIN32
    _putenv_s("DCRT_GAME", "");
#else
    unsetenv("DCRT_GAME");
#endif
    const sh4rt_game_def *g[2] = {sh4rt_game_find("illbleed"), sh4rt_game_find("other")};
    CHECK(g[0] && g[1] == &sh4rt_game_other);
    if (!g[0]) return;
    CHECK(sh4rt_game() == g[0]);   /* before detection */

    /* the boot files: Illbleed's is 1,390,308 bytes; anything else is unknown */
    static uint8_t boot[1390308];
    static const struct { const char *text; size_t size; int want; } f[] = {
        {"", 1390308, 0}, {"", 1390307, 1}, {"", 100, 1}, {"OTHER", 2000000, 1},
    };
    for (size_t i = 0; i < sizeof f / sizeof f[0]; i++) {
        memset(boot, 0, 64);
        memcpy(boot + 32, f[i].text, strlen(f[i].text));
        sh4rt_game_identify(boot, f[i].size);
        CHECK(sh4rt_game() == g[f[i].want]);
    }
    static const char *const ids[] = {"illbleed", "anything"};
    for (int i = 0; i < 2; i++) {
#ifdef _WIN32
        _putenv_s("DCRT_GAME", ids[i]);
#else
        setenv("DCRT_GAME", ids[i], 1);
#endif
        sh4rt_game_identify(boot, 1);
        CHECK(sh4rt_game() == g[i]);
        /* an unknown game shows Illbleed's menus and readouts */
        CHECK(sh4rt_game_menus() == g[0]);
        CHECK(game_desc_get() == g[0]->ops->desc);
    }

    /* the flags and hooks: Illbleed, other */
#define FLAG(name, i, o) {#name, {g[0]->ops->hw.name, g[1]->ops->hw.name}, {i, o}}
#define HOOK(name, i, o) {#name, {g[0]->ops->name != 0, g[1]->ops->name != 0}, {i, o}}
    const struct { const char *name; int got[2], want[2]; } t[] = {
        FLAG(released_model, 1, 0),
        FLAG(ta_follows_aspect, 0, 0),
        FLAG(aica_oneshot_clears_kyonb, 0, 0),
        FLAG(aica_released_model, 1, 0),
        FLAG(no_fb_dither, 1, 0),
        FLAG(bgnd_tag_low_address, 1, 0),
        FLAG(no_pixel_rules, 1, 0),
        FLAG(rtt_native, 1, 0),
        FLAG(no_edge_clamp, 1, 0),
        FLAG(stretch_screen_effects, 0, 0),
        FLAG(sharp_2d_uncapped, 0, 0),
        FLAG(msaa_depth_upfront, 0, 0),
        FLAG(integer_scale, 0, 0),
        FLAG(auto_light, 1, 0),
        FLAG(auto_max, 5, 0),
        FLAG(oversize_flat_3d, 1, 0),
        FLAG(joined_flat_3d, 1, 0), FLAG(utc_clock, 1, 0),
        HOOK(screen_2d_layer, 0, 0),
        HOOK(disc_swap_state_io, 0, 0),
        HOOK(skip_glyph, 0, 0),
        HOOK(hook, 1, 0),
        HOOK(pad_assists, 1, 0),
        HOOK(pad_override, 1, 0),
        HOOK(pad_view, 1, 0),
        HOOK(state_loaded, 1, 0),
        HOOK(safe_point, 1, 0),
        HOOK(overlay_vblank, 1, 0),
        HOOK(screen_space, 1, 0),
        HOOK(kbm_on_map, 1, 0),
        HOOK(kbm_combat, 1, 0),
        HOOK(title_reset, 1, 0),
        HOOK(title_words, 1, 0),
        HOOK(ui_sound_start, 1, 0),
        HOOK(cam_reset, 1, 0),
        HOOK(cam_recentre, 1, 0),
        HOOK(status_log_on, 1, 0),
        HOOK(status_log_vblank, 1, 0),
        HOOK(walk_pos, 1, 0),
        HOOK(walk_cam, 1, 0),
#ifdef _WIN32
        {"rows", {g[0]->rows == &ov_rows_illbleed, g[1]->rows != NULL}, {1, 0}},
#endif
    };
    for (size_t k = 0; k < sizeof t / sizeof t[0]; k++)
        for (int i = 0; i < 2; i++) {
            if (t[k].got[i] != t[k].want[i])
                fprintf(stderr, "  %s for %s: %d, want %d\n", t[k].name, g[i]->id, t[k].got[i], t[k].want[i]);
            CHECK(t[k].got[i] == t[k].want[i]);
        }
    /* walk-to: the player's position and the camera (findings skill illbleed.md) */
    CHECK(g[0]->ops->walk_pos == 0x8C168208u && g[0]->ops->walk_cam == 0x8C1A5140u);
    /* the runtime's own tests, built without a game, use the same model */
    CHECK(!memcmp(&g[0]->ops->hw, &k_test_hw_released, sizeof(game_hw)));
}

/* the keyboard's context binding: the fight test */
static void test_context(void) {
    CHECK(kbm_combat_from(5, 0));                      /* a fight */
    CHECK(!kbm_combat_from(0, 0));                     /* exploring */
    CHECK(!kbm_combat_from(12, 0));                    /* an encounter about to start / just over */
    CHECK(!kbm_combat_from(13, 1));                    /* its first frame */
    CHECK(!kbm_combat_from(6, 0));                     /* the fight won */
    CHECK(!kbm_combat_from(14, 0));                    /* dying */
    CHECK(!kbm_combat_from(5, 3));                     /* VISITOR STATUS over a fight */
    CHECK(!kbm_combat_from(5, 1));                     /* an event scene */
    CHECK(!kbm_combat_from(0xFFFFFFFFu, 0));
}

/* Settings' Title screen: Illbleed's modes as the runtime's, and where the
 * reset may be pressed (the runtime's titlereset.c) */
static void test_title(void) {
    titlereset t;
    memset(&t, 0, sizeof t);
    CHECK(tr_unavailable(&t, ill_title_mode(2)) == TR_OK);   /* play, pause screens, map */
    CHECK(tr_unavailable(&t, ill_title_mode(3)) == TR_OK);   /* the intro story */
    CHECK(tr_unavailable(&t, ill_title_mode(4)) == TR_OK);   /* LOAD GAME / OPTIONS */
    CHECK(tr_unavailable(&t, ill_title_mode(7)) == TR_OK);   /* the minigame */
    CHECK(tr_unavailable(&t, ill_title_mode(0)) == TR_AT_TITLE);   /* boot, movies, title: the combination quits there */
    CHECK(tr_unavailable(&t, ill_title_mode(1)) == TR_AT_TITLE);   /* the boot movies */
    CHECK(tr_unavailable(&t, ill_title_mode(5)) == TR_AT_TITLE);   /* never seen: not guessed */
    CHECK(tr_unavailable(&t, ill_title_mode(0xFFFF0003u)) == TR_OK);   /* the s16 read sign-extended */
    CHECK(ill_title_mode(0) == 0 && ill_title_mode(1) == 1 && ill_title_mode(5) == 5);   /* passed as they are */
    CHECK(title_screen_from(ill_title_mode(0), 3) == TITLE_PRESS_START);
    CHECK(title_screen_from(ill_title_mode(0), 4) == TITLE_MENU);
    CHECK(title_screen_from(ill_title_mode(3), 3) == TITLE_NONE);
}

/* Settings: Enhanced's right-stick camera keeps its angle (1.1.1's eased
 * back; Original still does), every 1.1.1 option is Illbleed's,
 * another game's options are not; the assists table is Settings' list */
static void test_settings(void) {
#ifdef _WIN32
    _putenv_s("DCRT_GAME", "illbleed");
#else
    setenv("DCRT_GAME", "illbleed", 1);
#endif
    static uint8_t boot[64];
    sh4rt_game_identify(boot, 1);
    CHECK(sh4rt_game() == sh4rt_game_find("illbleed"));
    CHECK(hostopt_preset_value(PRESET_ENHANCED, "freecam_mode") == FREECAM_HOLD);
    CHECK(hostopt_preset_value(PRESET_ORIGINAL, "freecam_mode") == FREECAM_RETURN);
    CHECK(hostopt_preset_value(PRESET_ENHANCED, "freecam") == 1);
    CHECK(hostopt_preset_value(PRESET_ENHANCED, "run_full_tilt") == 1);
    static const char *const used[] = {"freecam_mode", "spot_hints", "run_full_tilt", "cheat_pulse", "cheat_money",
                                       "bugreport_strip", "menu_sounds", "quick_saves", "key_layout", NULL};
    for (int i = 0; used[i]; i++) CHECK(!hostopt_opt_unused(used[i]));
    static const char *const unused[] = {"movie_skip", "snow_steps", "movement", "cheat_no_encounters",
                                         "cheat_infinite_ammo", "smooth_slowdowns", "dither", "integer_scale", NULL};
    for (int i = 0; unused[i]; i++) CHECK(hostopt_opt_unused(unused[i]));
    hostopt_preset_apply(PRESET_ENHANCED);
    CHECK(g_hostopt.freecam_mode == FREECAM_HOLD && hostopt_preset_match(PRESET_ENHANCED));
    const game_assist *a;
    int n = game_assists(&a);
    CHECK(n == 7);
    if (n == 7) {
        CHECK(a[0].value == &g_hostopt.cheat_invincible && !strcmp(a[0].key, "cheat_invincible"));
        CHECK(a[4].value == &g_hostopt.cheat_pulse && a[6].value == &g_hostopt.cheat_money);
    }
}

#define CHECK_EQI(a, b) CHECK((a) == (b))
static void env(const char *k, const char *v) {
#ifdef _WIN32
    _putenv_s(k, v ? v : "");
#else
    if (v) setenv(k, v, 1); else unsetenv(k);
#endif
}

/* an ini from before layout 3: key_attack was X, which only jumps */
static void one_ini(const char *text) {
    FILE *f = fopen("test_kbm2.ini", "w");
    fputs(text, f);
    fclose(f);
    env("DCRT_INI", "test_kbm2.ini");
    hostopt_reload();
    remove("test_kbm2.ini");
}
static void test_attack_layout(void) {
    /* 1.1.1's own file */
    one_ini("preset = enhanced\nkey_action = E, Enter\nkey_attack = Space\nkey_context = Mouse1\nkey_layout = 2\n");
    CHECK_EQI(g_hostopt.kb[KA_ATTACK], 0x20);
    CHECK_EQI(g_hostopt.kb[KA_FIGHT], 'F');
    CHECK_EQI(g_hostopt.kb[KA_CONTEXT], KBM_VK_LBUTTON);
    CHECK_EQI(g_hostopt.key_layout, KBM_LAYOUT_FIGHT);
    /* a player who tried to attack with F, or with the left button: they attack now */
    one_ini("preset = enhanced\nkey_attack = Space, F\nkey_context = Mouse1\nkey_layout = 2\n");
    CHECK_EQI(g_hostopt.kb[KA_ATTACK], 0x20);
    CHECK_EQI(g_hostopt.kb[KA_FIGHT], 'F');
    one_ini("preset = enhanced\nkey_attack = Mouse1\nkey_context = none\nkey_layout = 2\n");
    CHECK_EQI(g_hostopt.kb[KA_ATTACK], 0x20);
    CHECK_EQI(g_hostopt.kb[KA_CONTEXT], KBM_VK_LBUTTON);
    CHECK_EQI(g_hostopt.kb[KA_FIGHT], 'F');
    /* F is another action's: the next free key, nothing bound twice */
    one_ini("preset = enhanced\nkey_attack = Space\nkey_context = Mouse1\nkey_cancel = F\nkey_map = G\nkey_layout = 2\n");
    CHECK_EQI(g_hostopt.kb[KA_CANCEL], 'F');
    CHECK_EQI(g_hostopt.kb[KA_FIGHT], 'C');
    /* v0.7.31's file: Space jumps, F attacks */
    one_ini("preset = enhanced\nkey_action = E, Space, Enter\nkey_attack = F\nkey_context = Mouse1\n");
    CHECK_EQI(g_hostopt.kb[KA_ACTION], kbm_fight_bind[KA_ACTION]);
    CHECK_EQI(g_hostopt.kb[KA_ATTACK], 0x20);
    CHECK_EQI(g_hostopt.kb[KA_FIGHT], 'F');
    /* layout 3: a player's own lines are read as they are, attack left empty too */
    one_ini("preset = enhanced\nkey_jump = F\nkey_attack = none\nkey_context = none\nkey_layout = 3\n");
    CHECK_EQI(g_hostopt.kb[KA_ATTACK], 'F');
    CHECK_EQI(g_hostopt.kb[KA_FIGHT], 0);
    CHECK_EQI(g_hostopt.kb[KA_CONTEXT], 0);
    env("DCRT_INI", "none");
    hostopt_reload();
}

/* every action on another key: saved, read back, and it presses what the action presses */
static uint8_t g_down[256];
static int key_down(void *u, int vk) { (void)u; return g_down[vk & 0xFF]; }
static void test_rebind_all(void) {
    static const int keys[KA_COUNT] = {'I', 'K', 'J', 'L', 'U', 'Y', 'H', 'N', 0x05, 'B', 'O', '1', '2', '3', '4', '5', '6', '7'};
    static const struct { int a; uint32_t buttons; int lt, rt; } want[] = {
        {KA_ACTION, 1 << 2, 0, 0}, {KA_CANCEL, 1 << 1, 0, 0}, {KA_ATTACK, 1 << 10, 0, 0}, {KA_CONTEXT, 1 << 9, 0, 0},
        {KA_FIGHT, 1 << 9, 0, 0}, {KA_MAP, 1 << 9, 0, 0}, {KA_START, 1 << 3, 0, 0}, {KA_RECENTRE, 0, 255, 0},
        {KA_FIRST, 0, 0, 255}, {KA_DUP, 1 << 4, 0, 0}, {KA_DDOWN, 1 << 5, 0, 0}, {KA_DLEFT, 1 << 6, 0, 0},
        {KA_DRIGHT, 1 << 7, 0, 0}};
    FILE *f = fopen("test_kbm3.ini", "w");
    fputs("preset = enhanced\nkey_layout = 3\n", f);
    fclose(f);
    env("DCRT_INI", "test_kbm3.ini");
    hostopt_reload();
    memcpy(g_hostopt.kb, keys, sizeof keys);
    CHECK(hostopt_save() == 0);
    memset(g_hostopt.kb, 0, sizeof g_hostopt.kb);
    hostopt_reload();
    CHECK(!memcmp(g_hostopt.kb, keys, sizeof keys));
    CHECK(g_hostopt.preset == PRESET_ENHANCED);   /* keys are no preset's */
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        kbm_pad p;
        memset(g_down, 0, sizeof g_down);
        g_down[keys[want[i].a]] = 1;
        kbm_map(g_hostopt.kb, key_down, NULL, 1, 1, &p);
        CHECK(p.buttons == want[i].buttons && p.lt == want[i].lt && p.rt == want[i].rt);
        for (int s = 0; s < KBM_SLOTS; s++) {   /* the default key does nothing any more */
            int vk = kbm_bind_get(kbm_fight_bind[want[i].a], s);
            memset(g_down, 0, sizeof g_down);
            g_down[vk] = vk != 0;
            kbm_map(g_hostopt.kb, key_down, NULL, 1, 1, &p);
            CHECK(!p.any);
        }
    }
    remove("test_kbm3.ini");
    env("DCRT_INI", "none");
    hostopt_reload();
}

int main(void) {
    test_registry();
    test_context();
    test_title();
    test_settings();
    test_attack_layout();
    test_rebind_all();
    printf("test_illbleed: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
