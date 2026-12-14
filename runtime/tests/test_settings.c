/* Settings presets and illbleed.ini (settings.c): Original / Enhanced /
 * Custom, the migration of an ini written before presets existed, the
 * first-launch state, the trap_rumble -> spot_hints alias and save/reload;
 * the display gamma's curve (hostopt_gamma_lut) and the gamma and
 * stick_camera_sensitivity keys (freecam_speed read as the old name).
 * Uses scratch ini files in the working directory. */
#include "hostopt.h"
#include "rendersel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fail, g_pass;

#define CHECK(cond) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)
#define CHECK_EQ(a, b) do { \
    long long a_ = (long long)(a), b_ = (long long)(b); \
    if (a_ == b_) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, a_, b_); } \
} while (0)

static void env(const char *k, const char *v) {
#ifdef _WIN32
    _putenv_s(k, v ? v : "");
#else
    if (v) setenv(k, v, 1);
    else unsetenv(k);
#endif
}

static const char *INI = "test_settings.ini";

static void write_ini(const char *text) {
    FILE *f = fopen(INI, "w");
    if (!f) { fprintf(stderr, "cannot write %s\n", INI); exit(2); }
    fputs(text, f);
    fclose(f);
}

static void load_ini(const char *text) {
    if (text) write_ini(text);
    else remove(INI);
    env("ILLBLEED_INI", INI);
    hostopt_reload();
}

static int file_has(const char *needle) {
    FILE *f = fopen(INI, "r");
    if (!f) return 0;
    char line[512];
    int found = 0;
    while (fgets(line, sizeof line, f))
        if (strstr(line, needle)) found = 1;
    fclose(f);
    return found;
}

/* the user's ini style: written by v0.5/v0.6 (no preset key), cheats and the free camera on */
static const char *OLD_INI =
    "# illbleed-recomp settings (written by the overlay menu, F1).\n"
    "aspect = 16:9\nscale = 3\ntexture_filter = game\noit = 1\nmodvol = 1\nperf = 0\npriority = high\n"
    "volume = 80\naudio_limiter = 0\ndsp = 1\nrumble = 100\ntrap_rumble = 1\ntrap_strength = 40\n"
    "map_a = A\nmap_b = B\nrun_full_tilt = 1\ncheat_invincible = 1\ncheat_pulse = 1\ncheat_pulse_cap = 40\n"
    "cheat_monitor = 1\ncheat_adrenaline = 1\nfreecam = 1\nfreecam_mode = return\nfreecam_speed = 100\n"
    "freecam_follow_delay = 0\ncam3p_invert_x = 0\ncam3p_invert_y = 0\ncam1p_invert_x = 0\ncam1p_invert_y = 0\n";

int main(void) {
    static const char *const clear[] = {"ILLBLEED_PRESET", "ILLBLEED_ASPECT", "ILLBLEED_SCALE", "ILLBLEED_FREECAM",
                                        "ILLBLEED_TRAP_RUMBLE", "ILLBLEED_SPOT_HINTS", "ILLBLEED_RUN_FULL_TILT",
                                        "ILLBLEED_CAM1P_INVERT_Y", "ILLBLEED_FREECAM_FOLLOW_DELAY", "ILLBLEED_VOLUME",
                                        "ILLBLEED_FAST_LOADING", "ILLBLEED_HUD_FILTER", "ILLBLEED_DEVELOPER_MENU",
                                        "ILLBLEED_QUICK_SAVES", "ILLBLEED_CHEAT_MONEY", "ILLBLEED_MENU_SOUNDS"};
    for (size_t i = 0; i < sizeof clear / sizeof clear[0]; i++) env(clear[i], NULL);
    hostopt *o = &g_hostopt;

    /* one-hit kills: which HP readings start a life to arm (cheats.c) */
    CHECK(cheats_enemy_new_life(-1, 30, 30));   /* first seen */
    CHECK(cheats_enemy_new_life(-1, 12, 30));
    CHECK(cheats_enemy_new_life(0, 30, 30));    /* seen dead, then a new enemy in the slot */
    CHECK(cheats_enemy_new_life(1, 30, 30));    /* armed, then back at full HP: a respawn */
    CHECK(cheats_enemy_new_life(20, 30, 30));
    CHECK(!cheats_enemy_new_life(1, 1, 30));    /* armed and unchanged */
    CHECK(!cheats_enemy_new_life(1, 12, 30));   /* raised, not to full: left alone */
    CHECK(!cheats_enemy_new_life(30, 30, 30));  /* full and unchanged */
    CHECK(!cheats_enemy_new_life(30, 20, 30));  /* a hit (handled as a hit, not a new life) */
    /* ... which object the boss rule takes, so the enemy rule leaves it alone */
    CHECK(cheats_boss_rule_owns(0x8CD25448u, 641, 0x8CD25448u, 641));    /* the Queen Worm: one object */
    CHECK(cheats_boss_rule_owns(0x8CD25848u, 241, 0x8CD25848u, 241));    /* Killerman */
    CHECK(!cheats_boss_rule_owns(0x8CD25848u, 22, 0x8CD25848u, 180));    /* a Toy Hunter ring: bar = sum of 8 */
    CHECK(!cheats_boss_rule_owns(0x8CD25A48u, 22, 0x8CD25848u, 180));    /* another ring */
    CHECK(!cheats_boss_rule_owns(0x8CD25848u, 30, 0x8CD25848u, -1));     /* no boss (bar -1) */
    CHECK(!cheats_boss_rule_owns(0x8CD25848u, 30, 0u, -1));
    /* ... and the armour bit (3) of +0x24 at the hit update's entry */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 1, 1) == 0x10);   /* armed, alive at HP 1: cleared */
    CHECK(cheats_enemy_hit_flags(0x10, 1, 1, 1) == 0x10);   /* not armoured: unchanged */
    CHECK(cheats_enemy_hit_flags(0x18, 0, 1, 1) == 0x18);   /* not armed by the assist */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 1, 0) == 0x18);   /* HP 0: dying, the game's own course */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 1, 5) == 0x18);   /* above 1 (raised by the game) */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 0, 1) == 0x18);   /* dead */
    /* ... and the doll's wake-up hit (+0xA1 at its on-hit handler, HP already lowered) */
    CHECK(cheats_doll_wake(1, 1, 0, 0));     /* armed, the hit took it 1 -> 0, not awake: the hit kills */
    CHECK(!cheats_doll_wake(1, 1, 0, 1));    /* already awake: the game kills it itself */
    CHECK(!cheats_doll_wake(0, 1, 0, 0));    /* not armed by the assist (assist off: never called) */
    CHECK(!cheats_doll_wake(1, 1, 1, 0));    /* no damage reached HP (cannot happen here; left alone) */
    CHECK(!cheats_doll_wake(1, 0, 0, 0));    /* dead */

    /* first launch: no file */
    load_ini(NULL);
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK(hostopt_first_launch());
    CHECK(hostopt_preset_match(PRESET_ORIGINAL));
    CHECK(!hostopt_preset_match(PRESET_ENHANCED));
    CHECK_EQ(o->freecam, 0);
    CHECK_EQ(o->aspect, 0);
    CHECK_EQ(o->spot_hints, SPOT_OFF);
    CHECK_EQ(o->quick_saves, 0);        /* Original: saves only where the game lets you */
    CHECK(!hostopt_guest_modified());   /* defaults change nothing in the game */
    /* a file with nothing in it is a first launch too */
    load_ini("# nothing here\n\n[section]\n");
    CHECK(hostopt_first_launch());
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    /* the renderer keys (rendersel.h): read, and not "settings" (still a first launch) */
    load_ini("renderer = software\nvulkan_crashed = 1\n");
    CHECK(hostopt_first_launch());
    CHECK_EQ(o->renderer, RENDERER_SOFTWARE);
    CHECK_EQ(o->vulkan_crashed, 1);
    load_ini("renderer = soft\n");       /* the old ILLBLEED_RENDERER spelling */
    CHECK_EQ(o->renderer, RENDERER_SOFTWARE);
    load_ini("renderer = bogus\n");
    CHECK_EQ(o->renderer, RENDERER_AUTO);
    CHECK_EQ(o->vulkan_crashed, 0);
    /* the crash guard's record at start-up: only those two lines change */
    load_ini("update_check = 1\nrenderer = vulkan\n# keep me\n");
    o->renderer = RENDERER_AUTO;
    o->vulkan_crashed = 1;
    CHECK_EQ(hostopt_save_renderer_state(), 0);
    CHECK(file_has("update_check = 1"));
    CHECK(file_has("# keep me"));
    CHECK(file_has("renderer = auto"));
    CHECK(!file_has("renderer = vulkan"));
    CHECK(file_has("vulkan_crashed = 1"));
    hostopt_reload();
    CHECK(hostopt_first_launch());      /* still asks Original / Enhanced */
    CHECK_EQ(o->vulkan_crashed, 1);
    CHECK_EQ(o->renderer, RENDERER_AUTO);
    load_ini(NULL);
    /* ILLBLEED_INI=none: never asks (tests, repros) */
    env("ILLBLEED_INI", "none");
    hostopt_reload();
    CHECK(!hostopt_first_launch());
    CHECK_EQ(o->preset, PRESET_ORIGINAL);

    /* migration: settings but no preset key -> Custom, every value kept */
    load_ini(OLD_INI);
    CHECK(!hostopt_first_launch());
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->aspect, 1);
    CHECK_EQ(o->scale, 3);
    CHECK_EQ(o->volume, 80);
    CHECK_EQ(o->freecam, 1);
    CHECK_EQ(o->freecam_follow_delay, 0);
    CHECK_EQ(o->run_full_tilt, 1);
    CHECK_EQ(o->cheat_invincible, 1);
    CHECK_EQ(o->cheat_pulse_cap, 40);
    CHECK_EQ(o->cheat_monitor, 1);
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);   /* trap_rumble = 1 */
    CHECK_EQ(o->quick_saves, 1);   /* no key in an ini from before the option: F5 / F9 stay on */
    /* saved: preset key, spot_hints, no trap_rumble; reload gives the same */
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("preset = custom"));
    CHECK(file_has("quick_saves = 1"));
    CHECK(file_has("spot_hints = subtle"));
    CHECK(!file_has("trap_rumble"));
    hostopt_reload();
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(o->cheat_adrenaline, 1);
    CHECK_EQ(o->scale, 3);

    /* Enhanced: preset options set, everything else kept (assists, volume, scale on this build) */
    hostopt_preset_apply(PRESET_ENHANCED);
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK(hostopt_preset_match(PRESET_ENHANCED));
    CHECK_EQ(o->aspect, ASPECT_AUTO);   /* Enhanced: the screen's own aspect */
    CHECK_EQ(o->freecam, 1);
    CHECK_EQ(o->freecam_follow_delay, 0);
    CHECK_EQ(o->cam3p_invert_x, 0);
    CHECK_EQ(o->cam3p_invert_y, 0);
    CHECK_EQ(o->cam1p_invert_x, 0);
    CHECK_EQ(o->cam1p_invert_y, 1);
    CHECK_EQ(o->run_full_tilt, 1);
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(o->cheat_invincible, 1);
    CHECK_EQ(o->volume, 80);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "cam1p_invert_y"), 1);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "freecam_follow_delay"), 2);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "volume"), -1);   /* not a preset option */
    /* fast loading and the sharp HUD filter: Enhanced on, Original off (the drive's timing, the game's filter) */
    CHECK_EQ(o->fast_loading, 1);
    CHECK_EQ(o->hud_filter, HUDF_SHARP);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "fast_loading"), 0);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "hud_filter"), HUDF_SMOOTH);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "smooth_textures"), 0);   /* the game's textures as sent */
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "smooth_textures"), 1);
    /* quick saves (F5 / F9 anywhere): a preset option, Enhanced on, Original off, host only */
    CHECK_EQ(o->quick_saves, 1);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "quick_saves"), 1);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "quick_saves"), 0);
    {
        int g = hostopt_guest_modified();
        o->quick_saves = 0;
        CHECK_EQ(hostopt_guest_modified(), g);   /* not guest-changing */
        hostopt_preset_touch();
        CHECK_EQ(o->preset, PRESET_CUSTOM);
        o->quick_saves = 1;
        hostopt_preset_touch();
        CHECK_EQ(o->preset, PRESET_ENHANCED);
    }
    /* one change -> Custom; undone -> Enhanced again; an assist or the volume changes nothing */
    o->cam3p_invert_x = 1;
    hostopt_preset_touch();
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    o->cam3p_invert_x = 0;
    hostopt_preset_touch();
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    o->cheat_invincible = 0;
    o->volume = 50;
    hostopt_preset_touch();
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    /* No bleeding: an assist ("Assists on" in Settings and bug reports, guest-changing), off by default, never set by a preset */
    CHECK_EQ(o->cheat_no_bleed, 0);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "cheat_no_bleed"), -1);
    o->cheat_no_bleed = 1;
    hostopt_preset_touch();
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK(hostopt_assists_on());
    CHECK(hostopt_guest_modified());
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("cheat_no_bleed = 1"));
    CHECK(file_has("hud_filter = sharp"));
    CHECK(file_has("fast_loading = 1"));
    hostopt_reload();
    CHECK_EQ(o->hud_filter, HUDF_SHARP);
    CHECK_EQ(o->fast_loading, 1);
    CHECK_EQ(o->cheat_no_bleed, 1);
    hostopt_vanilla();
    CHECK_EQ(o->cheat_no_bleed, 0);
    /* One-hit kills: the same kind of assist */
    CHECK_EQ(o->cheat_one_hit_kill, 0);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "cheat_one_hit_kill"), -1);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "cheat_one_hit_kill"), -1);
    CHECK(!hostopt_assists_on());
    o->cheat_one_hit_kill = 1;
    CHECK(hostopt_assists_on());
    CHECK(hostopt_guest_modified());
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("cheat_one_hit_kill = 1"));
    hostopt_reload();
    CHECK_EQ(o->cheat_one_hit_kill, 1);
    hostopt_vanilla();
    CHECK_EQ(o->cheat_one_hit_kill, 0);
    hostopt_preset_apply(PRESET_ENHANCED);
    o->cheat_invincible = 0;
    o->volume = 50;
    o->spot_hints = SPOT_OFF;
    hostopt_preset_touch();
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    /* Original: back to the Dreamcast's behaviour, assists untouched */
    o->cheat_monitor = 1;
    hostopt_preset_apply(PRESET_ORIGINAL);
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK(hostopt_preset_match(PRESET_ORIGINAL));
    CHECK_EQ(o->aspect, 0);
    CHECK_EQ(o->freecam, 0);
    CHECK_EQ(o->freecam_follow_delay, 2);
    CHECK_EQ(o->cam1p_invert_y, 0);
    CHECK_EQ(o->run_full_tilt, 0);
    CHECK_EQ(o->spot_hints, SPOT_OFF);
    CHECK_EQ(o->cheat_monitor, 1);
    /* scale is a preset option only with the display update (Original = 2, Enhanced = auto) */
    if (hostopt_preset_value(PRESET_ORIGINAL, "scale") < 0) CHECK_EQ(o->scale, 3);
    else {
        CHECK_EQ(o->scale, 2);
        CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "scale"), 0);
        CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "display_mode"), 1);
        CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "aa"), 2);
    }
    /* Custom is not something to apply */
    hostopt_preset_apply(PRESET_CUSTOM);
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("preset = original"));
    hostopt_reload();
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK(!hostopt_first_launch());

    /* a hand-written file: preset = enhanced alone gives Enhanced's values */
    load_ini("preset = enhanced\n");
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK(!hostopt_first_launch());
    CHECK_EQ(o->freecam, 1);
    CHECK_EQ(o->cam1p_invert_y, 1);
    CHECK_EQ(o->aspect, ASPECT_AUTO);
    /* the startup variable the aspect module reads was set from the preset ... */
    CHECK(getenv("ILLBLEED_ASPECT") && !strcmp(getenv("ILLBLEED_ASPECT"), "auto"));
    /* an Enhanced ini saved before Enhanced became Auto holds aspect = 16:9:
     * the old preset value, so Auto, still Enhanced; another aspect is the player's */
    load_ini("preset = enhanced\naspect = 16:9\n");
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK_EQ(o->aspect, ASPECT_AUTO);
    load_ini("preset = enhanced\naspect = 21:9\n");
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->aspect, ASPECT_21_9);
    /* ... the file's own keys win and make it Custom */
    load_ini("freecam_follow_delay = 5\npreset = enhanced\n");
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->freecam_follow_delay, 5);
    CHECK_EQ(o->freecam, 1);
    load_ini("preset = original\naspect = 16:9\n");
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->aspect, 1);
    /* ... and a reload takes the variable back */
    load_ini("preset = original\n");
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK_EQ(o->aspect, 0);
    CHECK(!getenv("ILLBLEED_ASPECT") || !*getenv("ILLBLEED_ASPECT"));
    /* aspect values: the old names keep their meaning, 32:9 and auto are new */
    load_ini("preset = custom\naspect = 21:9\n");
    CHECK_EQ(o->aspect, ASPECT_21_9);
    load_ini("preset = custom\naspect = 16:10\n");
    CHECK_EQ(o->aspect, ASPECT_16_10);
    load_ini("preset = custom\naspect = 32:9\n");
    CHECK_EQ(o->aspect, ASPECT_32_9);
    CHECK(getenv("ILLBLEED_ASPECT") && !strcmp(getenv("ILLBLEED_ASPECT"), "32:9"));
    load_ini("preset = custom\naspect = Auto\n");
    CHECK_EQ(o->aspect, ASPECT_AUTO);
    CHECK(getenv("ILLBLEED_ASPECT") && !strcmp(getenv("ILLBLEED_ASPECT"), "auto"));   /* pvr_wide_factor reads it */
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("aspect = auto"));
    hostopt_reload();
    CHECK_EQ(o->aspect, ASPECT_AUTO);
    load_ini("preset = custom\naspect = 2:1\n");   /* not a choice: ignored, the default */
    CHECK_EQ(o->aspect, ASPECT_4_3);
    /* the variable: auto is auto (not the nearest number to atof("auto") = 0,
     * 4:3); a number picks the nearest choice for the menu */
    load_ini(NULL);
    env("ILLBLEED_ASPECT", "auto");
    hostopt_reload();
    CHECK_EQ(o->aspect, ASPECT_AUTO);
    CHECK(hostopt_env_set("aspect"));
    env("ILLBLEED_ASPECT", "3.5556");
    hostopt_reload();
    CHECK_EQ(o->aspect, ASPECT_32_9);
    env("ILLBLEED_ASPECT", "2.3889");   /* 3440x1440 */
    hostopt_reload();
    CHECK_EQ(o->aspect, ASPECT_21_9);
    env("ILLBLEED_ASPECT", NULL);
    CHECK(hostopt_aspect_wide(ASPECT_32_9) > 2.6666f && hostopt_aspect_wide(ASPECT_32_9) < 2.6667f);
    /* spot_hints values; a stored custom stays custom even when it matches */
    load_ini("preset = custom\nspot_hints = subtle\n");
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    load_ini("spot_hints = 0\n");
    CHECK_EQ(o->spot_hints, SPOT_OFF);
    load_ini("spot_hints = 1\n");
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    /* "guided" (an unbuilt placeholder, dropped before 1.0) or 2 from an old
     * ini: loads as subtle and is written back as subtle, never as guided */
    load_ini("preset = custom\nspot_hints = guided\n");
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("spot_hints = subtle"));
    CHECK(!file_has("guided"));
    load_ini("spot_hints = GUIDED\n");
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    load_ini("spot_hints = 2\n");
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    o->volume = 55;   /* any change: the file is written */
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("spot_hints = subtle"));
    CHECK(!file_has("spot_hints = 2"));
    load_ini("spot_hints = 3\n");   /* not a value: the default */
    CHECK_EQ(o->spot_hints, SPOT_OFF);
    /* ... and from the variable */
    env("ILLBLEED_SPOT_HINTS", "guided");
    load_ini("preset = original\nspot_hints = off\n");
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(!file_has("guided"));
    env("ILLBLEED_SPOT_HINTS", "2");
    hostopt_reload();
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    env("ILLBLEED_SPOT_HINTS", NULL);
    load_ini("spot_hints = off\ntrap_rumble = 1\n");   /* the later line wins */
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(o->preset, PRESET_CUSTOM);

    /* environment: the old variable, and ILLBLEED_PRESET */
    env("ILLBLEED_INI", "none");
    env("ILLBLEED_TRAP_RUMBLE", "1");
    hostopt_reload();
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    env("ILLBLEED_TRAP_RUMBLE", NULL);
    env("ILLBLEED_PRESET", "enhanced");
    hostopt_reload();
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK_EQ(o->freecam, 1);
    env("ILLBLEED_CAM1P_INVERT_Y", "0");
    hostopt_reload();
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(o->cam1p_invert_y, 0);
    env("ILLBLEED_CAM1P_INVERT_Y", NULL);
    env("ILLBLEED_PRESET", NULL);

    /* a variable fixes an option for one run: saving for another change
     * writes the file's value, not the variable's (review M6) */
    load_ini("preset = original\nvolume = 80\n");
    env("ILLBLEED_CHEAT_INVINCIBLE", "1");
    env("ILLBLEED_FREECAM", "1");
    env("ILLBLEED_VOLUME", "30");
    hostopt_reload();
    CHECK_EQ(o->cheat_invincible, 1);
    CHECK_EQ(o->freecam, 1);
    CHECK_EQ(o->volume, 30);
    CHECK_EQ(o->preset, PRESET_CUSTOM);   /* in effect: freecam on */
    o->volume = 60;                       /* changed in the session: written */
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("cheat_invincible = 0"));
    CHECK(file_has("freecam = 0"));
    CHECK(file_has("volume = 60"));
    CHECK(file_has("preset = original"));   /* the label of what was written */
    CHECK_EQ(o->cheat_invincible, 1);       /* this run keeps what the variables say */
    CHECK_EQ(o->freecam, 1);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    env("ILLBLEED_CHEAT_INVINCIBLE", NULL);
    env("ILLBLEED_FREECAM", NULL);
    env("ILLBLEED_VOLUME", NULL);
    hostopt_reload();
    CHECK_EQ(o->cheat_invincible, 0);
    CHECK_EQ(o->freecam, 0);
    CHECK_EQ(o->volume, 60);
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    /* ILLBLEED_PRESET likewise: the file's preset and its values stay */
    env("ILLBLEED_PRESET", "enhanced");
    hostopt_reload();
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    o->volume = 70;
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("preset = original"));
    CHECK(file_has("freecam = 0"));
    CHECK(file_has("volume = 70"));
    env("ILLBLEED_PRESET", NULL);
    /* the old name's variable (ILLBLEED_TRAP_RUMBLE) is not written either */
    env("ILLBLEED_TRAP_RUMBLE", "1");
    hostopt_reload();
    CHECK_EQ(o->spot_hints, SPOT_SUBTLE);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("spot_hints = off"));
    env("ILLBLEED_TRAP_RUMBLE", NULL);
    /* changed to something else in the session: the new value is written */
    env("ILLBLEED_FREECAM", "1");
    hostopt_reload();
    o->stick_cam_sens = 150;
    o->freecam = 0;   /* off again: the same as the file, so written as 0 either way */
    o->cheat_invincible = 1;
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("cheat_invincible = 1"));
    CHECK(file_has("freecam = 0"));
    CHECK(file_has("stick_camera_sensitivity = 1.50"));
    CHECK(!file_has("freecam_speed"));   /* the old name is read, never written */
    env("ILLBLEED_FREECAM", NULL);
    /* review round 2 N7: a deliberate choice equal to the variable's value is
     * the player's.  An Enhanced ini, ILLBLEED_FREECAM=0, Original picked in
     * Settings: the file gets Original (free camera off), not Custom with the
     * file's free camera on. */
    load_ini("preset = enhanced\n");
    env("ILLBLEED_FREECAM", "0");
    hostopt_reload();
    CHECK_EQ(o->freecam, 0);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    hostopt_preset_choose(PRESET_ORIGINAL);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("preset = original"));
    CHECK(file_has("freecam = 0"));
    env("ILLBLEED_FREECAM", NULL);
    hostopt_reload();
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK_EQ(o->freecam, 0);
    /* a single option set back to the variable's value after a change: also the player's */
    load_ini("preset = enhanced\n");
    env("ILLBLEED_FREECAM", "0");
    hostopt_reload();
    o->freecam = 1;
    hostopt_session_note();   /* the Settings screen notes each change */
    o->freecam = 0;
    hostopt_session_note();
    o->volume = 55;
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("freecam = 0"));
    /* not touched in the session: the file's value stays */
    hostopt_reload();
    o->volume = 45;
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("freecam = 0"));   /* the file now has 0 (written above) */
    env("ILLBLEED_FREECAM", NULL);
    load_ini("preset = enhanced\n");
    env("ILLBLEED_FREECAM", "0");
    hostopt_reload();
    o->volume = 45;
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("freecam = 1"));   /* untouched: the Enhanced file's free camera stays on */
    env("ILLBLEED_FREECAM", NULL);
    /* review round 3 R3-6: a display change that is reverted is not a choice.
     * The ini has 1920x1080, ILLBLEED_FULLSCREEN_RESOLUTION=1280x720 for one
     * launch; 3840x2160 picked, not kept (the overlay's revert, as
     * overlay.cpp does it: flag taken as the change starts, value and flag
     * back after), Settings closed: the file keeps 1920x1080. */
    load_ini("preset = custom\nfullscreen_resolution = 1920x1080\n");
    env("ILLBLEED_FULLSCREEN_RESOLUTION", "1280x720");
    hostopt_reload();
    CHECK_EQ(o->fullscreen_res, 1280 << 16 | 720);
    {
        int flag = hostopt_session_flag(&o->fullscreen_res);
        CHECK_EQ(flag, 0);
        o->fullscreen_res = 3840 << 16 | 2160;
        hostopt_session_note();                    /* changed() */
        CHECK_EQ(hostopt_session_flag(&o->fullscreen_res), 1);
        o->fullscreen_res = 1280 << 16 | 720;      /* reverted (timer, Revert, or exit before Keep) */
        hostopt_session_restore(&o->fullscreen_res, flag);
        hostopt_session_note();                    /* changed() after the revert sees nothing new */
        CHECK_EQ(hostopt_session_flag(&o->fullscreen_res), 0);
    }
    o->volume = 35;
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("fullscreen_resolution = 1920x1080"));
    CHECK(!file_has("1280x720"));
    CHECK_EQ(o->fullscreen_res, 1280 << 16 | 720);   /* this run keeps the variable's value */
    /* the same without the restore (v0.7.17): the variable's value was written */
    hostopt_reload();
    o->fullscreen_res = 3840 << 16 | 2160;
    hostopt_session_note();
    o->fullscreen_res = 1280 << 16 | 720;
    hostopt_session_note();
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("fullscreen_resolution = 1280x720"));
    /* a flag that was set before the change stays set after its revert */
    load_ini("preset = custom\nfullscreen_resolution = 1920x1080\n");
    hostopt_reload();
    o->fullscreen_res = 2560 << 16 | 1440;  /* the player's own choice, kept ... */
    hostopt_session_note();
    o->fullscreen_res = 1280 << 16 | 720;   /* ... then back to the variable's value (N7) */
    hostopt_session_note();
    {
        int flag = hostopt_session_flag(&o->fullscreen_res);
        CHECK_EQ(flag, 1);
        o->fullscreen_res = 3840 << 16 | 2160;
        hostopt_session_note();
        o->fullscreen_res = 1280 << 16 | 720;
        hostopt_session_restore(&o->fullscreen_res, flag);
    }
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("fullscreen_resolution = 1280x720"));
    env("ILLBLEED_FULLSCREEN_RESOLUTION", NULL);

    /* reserved keys (F1, F5, F9, F12) are never bound from the file, as in the menu */
    load_ini("preset = original\nkey_action = F9, E\nkey_map = F5\n");
    CHECK(!kbm_bind_has(o->kb[KA_ACTION], 0x78));
    CHECK(kbm_bind_has(o->kb[KA_ACTION], 'E'));
    CHECK_EQ(o->kb[KA_MAP], kbm_default_bind[KA_MAP]);   /* only reserved keys: the line is ignored */
    for (int a = 0; a < KA_COUNT; a++)
        for (int s = 0; s < KBM_SLOTS; s++) CHECK(!kbm_key_reserved(kbm_bind_get(o->kb[a], s)));

    /* developer mode: off by default; --dev > ILLBLEED_DEVELOPER_MENU > the ini > default */
    load_ini("preset = original\n");
    CHECK(!hostopt_developer());
    CHECK(!strcmp(hostopt_developer_source(), "default"));
    load_ini("preset = original\ndeveloper_menu = 1\n");
    CHECK(hostopt_developer());
    CHECK(!strcmp(hostopt_developer_source(), "illbleed.ini"));
    CHECK_EQ(o->preset, PRESET_ORIGINAL);   /* not a preset option */
    env("ILLBLEED_DEVELOPER_MENU", "0");    /* the variable wins over the file ... */
    hostopt_reload();
    CHECK(!hostopt_developer());
    CHECK(!strcmp(hostopt_developer_source(), "ILLBLEED_DEVELOPER_MENU"));
    hostopt_set_dev_flag(1);                /* ... and --dev over both */
    CHECK(hostopt_developer());
    CHECK(!strcmp(hostopt_developer_source(), "--dev"));
    hostopt_reload();                       /* the flag outlives a reload */
    CHECK(hostopt_developer());
    /* saving keeps the file's own value: neither the flag nor the variable is written */
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("developer_menu = 1"));
    hostopt_set_dev_flag(0);
    env("ILLBLEED_DEVELOPER_MENU", "1");
    load_ini("preset = original\n");
    CHECK(hostopt_developer());
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("developer_menu = 0"));
    {   /* bug reports: the line says what is in effect and why */
        static char buf[16384];
        hostopt_format_active(buf, sizeof buf);
        CHECK(strstr(buf, "developer_menu = 1    # developer mode on (ILLBLEED_DEVELOPER_MENU)") != NULL);
    }
    /* the Settings switch (Help > Advanced): sets what is in effect, saves
     * it, off even from --dev */
    CHECK_EQ(hostopt_developer_set(0), 0);
    CHECK(!hostopt_developer());
    CHECK(file_has("developer_menu = 0"));
    CHECK(!strcmp(hostopt_developer_source(), "Settings"));
    env("ILLBLEED_DEVELOPER_MENU", NULL);
    CHECK_EQ(hostopt_developer_set(1), 1);
    CHECK(file_has("developer_menu = 1"));
    hostopt_reload();
    CHECK(hostopt_developer());
    CHECK(!strcmp(hostopt_developer_source(), "illbleed.ini"));
    CHECK_EQ(hostopt_developer_set(0), 0);
    CHECK(!hostopt_developer());
    CHECK(file_has("developer_menu = 0"));
    CHECK(!strcmp(hostopt_developer_source(), "Settings"));
    hostopt_set_dev_flag(1);
    CHECK_EQ(hostopt_developer_set(0), 0);
    CHECK(!hostopt_developer());
    CHECK_EQ(hostopt_developer_set(1), 1);
    CHECK(file_has("developer_menu = 1"));
    hostopt_reload();
    CHECK(hostopt_developer());
    CHECK(!strcmp(hostopt_developer_source(), "illbleed.ini"));
    /* review round 5: while a display change waits for Keep the switch is
     * not saved at once (the overlay saves it on close) */
    CHECK_EQ(hostopt_developer_set_unsaved(0), 0);
    CHECK(!hostopt_developer());
    CHECK(file_has("developer_menu = 1"));   /* the file as it was */
    CHECK_EQ(hostopt_save(), 0);             /* Settings closed */
    CHECK(file_has("developer_menu = 0"));
    load_ini("preset = original\n");
    CHECK(!hostopt_developer());

    /* quick saves (F5 / F9): Original off, Enhanced on; a player's custom ini
     * from before the option (no quick_saves key) keeps them on */
    load_ini("preset = original\n");
    CHECK_EQ(o->quick_saves, 0);
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    load_ini("preset = enhanced\n");
    CHECK_EQ(o->quick_saves, 1);
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    load_ini("preset = custom\naspect = 16:9\nfreecam = 1\n");   /* the owner's kind of ini */
    CHECK_EQ(o->quick_saves, 1);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("quick_saves = 1"));
    load_ini("preset = custom\naspect = 16:9\nquick_saves = 0\n");   /* chosen off: kept off */
    CHECK_EQ(o->quick_saves, 0);
    CHECK_EQ(hostopt_save(), 0);
    hostopt_reload();
    CHECK_EQ(o->quick_saves, 0);
    CHECK(file_has("quick_saves = 0"));
    load_ini("preset = original\nquick_saves = 1\n");   /* Original with them on: Custom */
    CHECK_EQ(o->quick_saves, 1);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    env("ILLBLEED_QUICK_SAVES", "0");   /* the variable wins, and is not written */
    load_ini("preset = custom\naspect = 16:9\n");
    CHECK_EQ(o->quick_saves, 0);
    CHECK(hostopt_env_set("quick_saves"));
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("quick_saves = 1"));
    env("ILLBLEED_QUICK_SAVES", "1");
    load_ini(NULL);   /* first launch (Original values) with the variable: on */
    CHECK_EQ(o->quick_saves, 1);
    env("ILLBLEED_QUICK_SAVES", NULL);
    env("ILLBLEED_INI", "none");   /* tests and repros: Original, off */
    hostopt_reload();
    CHECK_EQ(o->quick_saves, 0);

    /* menu sounds (ui_sound.h): Enhanced on, Original off; a custom ini from
     * before the option (no key) keeps them off; ILLBLEED_MENU_SOUNDS wins */
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "menu_sounds"), 1);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "menu_sounds"), 0);
    load_ini("preset = enhanced\n");
    CHECK_EQ(o->menu_sounds, 1);
    load_ini("preset = original\n");
    CHECK_EQ(o->menu_sounds, 0);
    load_ini("preset = custom\naspect = 16:9\nfreecam = 1\n");
    CHECK_EQ(o->menu_sounds, 0);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    load_ini("preset = custom\naspect = 16:9\nmenu_sounds = 1\n");
    CHECK_EQ(o->menu_sounds, 1);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("menu_sounds = 1"));
    hostopt_reload();
    CHECK_EQ(o->menu_sounds, 1);
    load_ini("preset = original\nmenu_sounds = 1\n");   /* Original with them on: Custom */
    CHECK_EQ(o->menu_sounds, 1);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    load_ini("preset = enhanced\nmenu_sounds = 0\n");   /* Enhanced with them off: Custom */
    CHECK_EQ(o->menu_sounds, 0);
    CHECK_EQ(o->preset, PRESET_CUSTOM);
    hostopt_preset_choose(PRESET_ENHANCED);
    CHECK_EQ(o->menu_sounds, 1);
    hostopt_preset_choose(PRESET_ORIGINAL);
    CHECK_EQ(o->menu_sounds, 0);
    env("ILLBLEED_MENU_SOUNDS", "1");
    load_ini("preset = original\n");
    CHECK_EQ(o->menu_sounds, 1);
    env("ILLBLEED_MENU_SOUNDS", NULL);

    /* Max money: an assist, off in both presets and in a custom ini without
     * the key, guest-changing, listed in bug reports (hostopt_assists_on,
     * settings.txt); ILLBLEED_CHEAT_MONEY overrides the file and is not written */
    CHECK_EQ(o->cheat_money, 0);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "cheat_money"), -1);
    CHECK_EQ(hostopt_preset_value(PRESET_ORIGINAL, "cheat_money"), -1);
    load_ini("preset = enhanced\n");
    CHECK_EQ(o->cheat_money, 0);
    load_ini("preset = original\n");
    CHECK_EQ(o->cheat_money, 0);
    load_ini("preset = custom\naspect = 16:9\nfreecam = 1\n");
    CHECK_EQ(o->cheat_money, 0);
    CHECK(!hostopt_assists_on());
    o->cheat_money = 1;
    hostopt_preset_touch();
    CHECK_EQ(o->preset, PRESET_CUSTOM);   /* an assist never changes the mode */
    CHECK(hostopt_assists_on());
    CHECK(hostopt_guest_modified());
    {
        char buf[16384];
        hostopt_format_active(buf, sizeof buf);
        CHECK(strstr(buf, "cheat_money = 1") != NULL);
    }
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("cheat_money = 1"));
    hostopt_reload();
    CHECK_EQ(o->cheat_money, 1);
    hostopt_preset_apply(PRESET_ENHANCED);   /* presets leave assists as they are */
    CHECK_EQ(o->cheat_money, 1);
    hostopt_preset_apply(PRESET_ORIGINAL);
    CHECK_EQ(o->cheat_money, 1);
    hostopt_vanilla();
    CHECK_EQ(o->cheat_money, 0);
    env("ILLBLEED_CHEAT_MONEY", "1");   /* the variable wins over the file ... */
    load_ini("preset = original\ncheat_money = 0\n");
    CHECK_EQ(o->cheat_money, 1);
    CHECK(hostopt_env_set("cheat_money"));
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("cheat_money = 0"));   /* ... and is not written */
    env("ILLBLEED_CHEAT_MONEY", "0");
    load_ini("preset = custom\ncheat_money = 1\n");
    CHECK_EQ(o->cheat_money, 0);
    env("ILLBLEED_CHEAT_MONEY", NULL);
    env("ILLBLEED_INI", "none");   /* tests and repros: off */
    hostopt_reload();
    CHECK_EQ(o->cheat_money, 0);
    /* the value held: the game's own maximum, only while a stage is loaded and
     * the money is one the game could hold (sub_8C055D08 clamps to 0..99,999,999) */
    CHECK_EQ(cheats_money_target(391320, 1), 99999999);
    CHECK_EQ(cheats_money_target(0, 1), 99999999);
    CHECK_EQ(cheats_money_target(99999649, 1), 99999999);   /* after a purchase */
    CHECK_EQ(cheats_money_target(99999999, 1), 99999999);   /* already there: no write */
    CHECK_EQ(cheats_money_target(391320, 0), 391320);       /* no stage loaded (title, menus) */
    CHECK_EQ(cheats_money_target(-5, 1), -5);               /* not a value the game holds */
    CHECK_EQ(cheats_money_target(100000000, 1), 100000000);

    /* ---- Horror Monitor assist: what turning it off takes back ---- */
    {
        int owned = 0;
        /* on, a stage loaded, no monitor: the assist gives it and owns it */
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(owned, 1);
        CHECK_EQ(cheats_monitor_count(1, 1, 1, 0, &owned), 1);   /* held: no write */
        CHECK_EQ(owned, 1);
        /* off in the monitor view: waits; then taken back */
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 1, &owned), 1);
        CHECK_EQ(owned, 1);
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 0, &owned), 0);
        CHECK_EQ(owned, 0);
        CHECK_EQ(cheats_monitor_count(0, 1, 0, 0, &owned), 0);   /* off afterwards: nothing */
        /* the game's own pick-up with the assist on (count 1 -> 2 under the raised
         * maximum): found, so turning off keeps it */
        owned = 0;
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(1, 1, 2, 0, &owned), 1);
        CHECK_EQ(owned, 0);
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 0, &owned), 1);
        /* found before the assist was switched on (count already 1): kept */
        owned = 0;
        CHECK_EQ(cheats_monitor_count(1, 1, 1, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 0, &owned), 1);
        /* the game took it (attraction start, soft reset, new game): forgotten;
         * no stage loaded (title): nothing written */
        owned = 0;
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(1, 0, 0, 0, &owned), 0);
        CHECK_EQ(owned, 0);
        CHECK_EQ(cheats_monitor_count(1, 0, 1, 0, &owned), 1);
        /* given again in the next stage, then off at the title: taken back */
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(0, 0, 1, 0, &owned), 0);
        /* off with a count the game changed (not 1): forgotten, never written */
        owned = 1;
        CHECK_EQ(cheats_monitor_count(0, 1, 2, 0, &owned), 2);
        CHECK_EQ(owned, 0);
    }

    /* ---- display gamma (calibration): the curve ---- */
    {
        uint8_t lut[256], prev[256];
        hostopt_gamma_lut(GAMMA_DEFAULT, lut);
        int ident = 1;
        for (int k = 0; k < 256; k++) ident &= lut[k] == k;
        CHECK(ident);                                  /* 1.00: the identity */
        int mono = 1, ends = 1, order = 1, bright = 1, dark = 1;
        for (int g = GAMMA_MIN; g <= GAMMA_MAX; g++) {
            hostopt_gamma_lut(g, lut);
            ends &= lut[0] == 0 && lut[255] == 255;   /* black stays black, nothing clips */
            for (int k = 1; k < 256; k++) mono &= lut[k] >= lut[k - 1];
            if (g > GAMMA_DEFAULT)
                for (int k = 0; k < 256; k++) bright &= lut[k] >= k;
            if (g < GAMMA_DEFAULT)
                for (int k = 0; k < 256; k++) dark &= lut[k] <= k;
            if (g > GAMMA_MIN)
                for (int k = 0; k < 256; k++) order &= lut[k] >= prev[k];   /* more gamma: never darker */
            memcpy(prev, lut, sizeof lut);
        }
        CHECK(mono);
        CHECK(ends);
        CHECK(bright);
        CHECK(dark);
        CHECK(order);
        hostopt_gamma_lut(150, lut);                   /* out = 255 * (in / 255)^(1 / 1.5) */
        CHECK_EQ(lut[12], 33);                         /* 255 * (12/255)^(2/3) = 33.2 */
        CHECK_EQ(lut[128], 161);                       /* 161.06 */
        hostopt_gamma_lut(70, lut);
        CHECK_EQ(lut[128], 95);                        /* 255 * (128/255)^(1/0.7) = 95.3 */
        uint8_t a[256], b[256];
        hostopt_gamma_lut(10, a);                      /* out of range: clamped */
        hostopt_gamma_lut(GAMMA_MIN, b);
        CHECK(!memcmp(a, b, 256));
        hostopt_gamma_lut(999, a);
        hostopt_gamma_lut(GAMMA_MAX, b);
        CHECK(!memcmp(a, b, 256));
    }
    /* ---- gamma and stick_camera_sensitivity: keys, defaults, presets ---- */
    env("ILLBLEED_GAMMA", NULL);
    env("ILLBLEED_STICK_CAMERA_SENSITIVITY", NULL);
    env("ILLBLEED_FREECAM_SPEED", NULL);
    load_ini(NULL);                                    /* first launch */
    CHECK_EQ(o->gamma, 100);
    CHECK_EQ(g_present_gamma, 100);
    CHECK_EQ(o->stick_cam_sens, 100);
    load_ini("preset = enhanced\n");
    CHECK_EQ(o->gamma, 100);
    CHECK_EQ(o->stick_cam_sens, 100);
    load_ini("preset = original\n");
    CHECK_EQ(o->gamma, 100);
    load_ini("preset = custom\nvolume = 50\n");        /* a Custom ini without the keys */
    CHECK_EQ(o->gamma, 100);
    CHECK_EQ(o->stick_cam_sens, 100);
    load_ini("volume = 50\n");                         /* no preset key (an older build's) */
    CHECK_EQ(o->gamma, 100);
    /* not preset options: a calibrated gamma or a sensitivity keeps Original / Enhanced */
    load_ini("preset = original\ngamma = 1.35\nstick_camera_sensitivity = 2.5\n");
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK_EQ(o->gamma, 135);
    CHECK_EQ(g_present_gamma, 135);
    CHECK_EQ(o->stick_cam_sens, 250);
    CHECK(!hostopt_guest_modified());                  /* neither changes the guest */
    hostopt_preset_choose(PRESET_ENHANCED);
    CHECK_EQ(o->gamma, 135);                           /* presets leave them as they are */
    CHECK_EQ(o->stick_cam_sens, 250);
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK(hostopt_preset_match(PRESET_ENHANCED));
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "gamma"), -1);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "stick_camera_sensitivity"), -1);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "freecam_speed"), -1);
    hostopt_preset_choose(PRESET_ORIGINAL);
    CHECK_EQ(o->gamma, 135);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("gamma = 1.35"));
    CHECK(file_has("stick_camera_sensitivity = 2.50"));
    CHECK(file_has("preset = original"));
    hostopt_reload();
    CHECK_EQ(o->gamma, 135);
    CHECK_EQ(o->stick_cam_sens, 250);
    /* parsing and the ranges */
    load_ini("gamma = 0.6\nstick_camera_sensitivity = 0.25\n");
    CHECK_EQ(o->gamma, 60);
    CHECK_EQ(o->stick_cam_sens, 25);
    load_ini("gamma = 9\nstick_camera_sensitivity = 0.1\n");   /* clamped */
    CHECK_EQ(o->gamma, 180);
    CHECK_EQ(o->stick_cam_sens, 25);
    load_ini("gamma = 0.1\nstick_camera_sensitivity = 7\n");
    CHECK_EQ(o->gamma, 60);
    CHECK_EQ(o->stick_cam_sens, 300);
    load_ini("gamma = 1.15\n");                        /* 1.15 * 100 = 114.99...: rounded */
    CHECK_EQ(o->gamma, 115);
    load_ini("gamma = bright\n");                      /* not a number: ignored, the default */
    CHECK_EQ(o->gamma, 100);
    /* the old key freecam_speed (percent) is still read, clamped to 0.25x */
    load_ini("freecam_speed = 150\n");
    CHECK_EQ(o->stick_cam_sens, 150);
    load_ini("freecam_speed = 10\n");
    CHECK_EQ(o->stick_cam_sens, 25);
    load_ini("freecam_speed = 150\nstick_camera_sensitivity = 0.5\n");   /* the later line wins */
    CHECK_EQ(o->stick_cam_sens, 50);
    load_ini("preset = enhanced\nfreecam_speed = 200\n");   /* no longer a preset option: stays Enhanced */
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    CHECK_EQ(o->stick_cam_sens, 200);
    /* the variables */
    env("ILLBLEED_GAMMA", "1.5");
    env("ILLBLEED_STICK_CAMERA_SENSITIVITY", "0.75");
    load_ini("preset = original\ngamma = 1.2\n");
    CHECK_EQ(o->gamma, 150);
    CHECK_EQ(g_present_gamma, 150);
    CHECK_EQ(o->stick_cam_sens, 75);
    CHECK_EQ(o->preset, PRESET_ORIGINAL);
    CHECK(hostopt_env_set("gamma"));
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("gamma = 1.20"));                   /* the variable is not written */
    {
        char buf[8192];
        hostopt_format_active(buf, sizeof buf);
        CHECK(strstr(buf, "gamma = 1.50    # set by ILLBLEED_GAMMA") != NULL);
    }
    env("ILLBLEED_GAMMA", NULL);
    env("ILLBLEED_STICK_CAMERA_SENSITIVITY", NULL);
    env("ILLBLEED_FREECAM_SPEED", "250");              /* the old variable too */
    load_ini("preset = original\n");
    CHECK_EQ(o->stick_cam_sens, 250);
    env("ILLBLEED_FREECAM_SPEED", NULL);
    env("ILLBLEED_INI", "none");
    hostopt_reload();
    CHECK_EQ(o->gamma, 100);
    CHECK_EQ(g_present_gamma, 100);

    /* the whole file replaced at once (seen in play-testing): no .tmp left after a
     * save; a save that cannot write (no such folder) returns -1 and leaves
     * nothing; the crash guard's rewrite keeps the other lines */
    {
        char tmp[64];
        snprintf(tmp, sizeof tmp, "%s.tmp", INI);
        load_ini("preset = enhanced\n");
        o->gamma = 130;
        hostopt_session_note();
        CHECK_EQ(hostopt_save(), 0);
        CHECK(file_has("gamma = 1.30"));
        FILE *t = fopen(tmp, "r");
        CHECK(t == NULL);
        if (t) fclose(t);
        CHECK_EQ(hostopt_save_renderer_state(), 0);
        CHECK(file_has("gamma = 1.30"));
        CHECK(file_has("vulkan_crashed = 0"));
        t = fopen(tmp, "r");
        CHECK(t == NULL);
        if (t) fclose(t);
        env("ILLBLEED_INI", "no_such_folder_test_settings/illbleed.ini");
        hostopt_reload();
        CHECK(hostopt_first_launch());
        CHECK_EQ(hostopt_save(), -1);
        CHECK_EQ(hostopt_save_renderer_state(), -1);
        t = fopen("no_such_folder_test_settings/illbleed.ini.tmp", "r");
        CHECK(t == NULL);
        if (t) fclose(t);
        env("ILLBLEED_INI", "none");
        hostopt_reload();
    }
    /* pad_quick_chord (Back + RB / LB quick save / load): off by default, in
     * no preset, kept through a preset change, read from the file and the
     * variable, written back */
    load_ini(NULL);
    CHECK_EQ(o->pad_quick_chord, 0);
    CHECK_EQ(hostopt_preset_value(PRESET_ENHANCED, "pad_quick_chord"), -1);
    load_ini("preset = enhanced\npad_quick_chord = 1\n");
    CHECK_EQ(o->pad_quick_chord, 1);
    CHECK_EQ(o->preset, PRESET_ENHANCED);
    hostopt_preset_choose(PRESET_ORIGINAL);
    CHECK_EQ(o->pad_quick_chord, 1);
    CHECK_EQ(hostopt_save(), 0);
    CHECK(file_has("pad_quick_chord = 1"));
    load_ini("pad_quick_chord = 0\n");
    CHECK_EQ(o->pad_quick_chord, 0);
    env("ILLBLEED_PAD_QUICK_CHORD", "1");
    hostopt_reload();
    CHECK_EQ(o->pad_quick_chord, 1);
    CHECK(hostopt_env_set("pad_quick_chord"));
    env("ILLBLEED_PAD_QUICK_CHORD", NULL);
    load_ini("pad_quick_chord = 7\n");   /* out of range: clamped to on */
    CHECK_EQ(o->pad_quick_chord, 1);

    remove(INI);
    printf("test_settings: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
