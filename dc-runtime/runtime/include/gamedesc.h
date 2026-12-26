/* What the shared menus need to know about the game: the wordmark and its
 * accent colour, the area a quick save was made in, and the game's own
 * options for the quick menu's small submenu.  The quick menu
 * (overlay_quickmenu.cpp) never names a game: each game registers a
 * descriptor (its game_<name>.c, game.h sh4rt_registry) and gamedesc.c hands
 * out the running game's, so the menu is reused as it is. */
#ifndef GAMEDESC_H
#define GAMEDESC_H

#include <stddef.h>
#include <stdint.h>

#include "kbm.h"   /* kbm_game */
#include "sh4.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* the wordmark, drawn tracked in two colours (0xRRGGBB): word_a then word_b */
    const char *word_a, *word_b;
    uint32_t col_a, col_b;
    const char *version;   /* under the wordmark ("" when unknown) */
    /* the quick menu's accent (the rail, the triangle, the sliders, the
     * switches) and the triangle's lighter half, 0xRRGGBB; 0: Settings' own
     * (orange, and its light 0xFF8A4C) */
    uint32_t accent, accent_hi;
} game_desc;
const game_desc *game_desc_get(void);

/* the area the player is in, for a quick save's label (the quick menu's Quick
 * load list); "" when unknown, short (a few words).  Called on the emulation
 * thread when a quick save is asked for; must only read guest state. */
void game_area_name(sh4_ctx *c, char *out, size_t cap);

/* the quick menu's "Camera / movement" submenu: options of the game's.
 * value: the option (non-zero on); shown_inverted: the row shows the
 * option's opposite (an option stored as "not flipped"); changed: after the
 * player flipped it (may be NULL).  choices / nchoices (optional): a choice of
 * nchoices named values (*value 0..nchoices-1) in place of On / Off; A and
 * Right step to the next (wrapping).  Returns the count. */
typedef struct {
    const char *label;
    int *value;
    int shown_inverted;
    void (*changed)(void);
    const char *const *choices;
    int nchoices;
} game_toggle;
int game_quick_toggles(const game_toggle **out);

/* Esc belongs to the game right now (another game: a scene's fast-forward, a movie's
 * skip), so the quick menu does not open on it; Back still opens it */
int game_esc_for_game(void);
/* the game has such scenes at all (Settings > Help) */
int game_has_esc_scenes(void);
/* the pad's LB is the game's own button now (game_desc_ops pad_lb_game) */
int game_pad_lb_game(void);
/* what the pad's LB / RB (XB_LB / XB_RB) give now in place of their mapping
 * (a DCB_*), or -1 (game_desc_ops pad_shoulder) */
int game_pad_shoulder(int xb);

/* The game's assists (options that change how the game plays): one table
 * that Settings' Assists page and the quick menu's Assists column both draw,
 * so a new entry shows in both.  label, key (the ini key) and desc are
 * Settings'; line is the quick menu's one-line description under the row.
 * value: the option, non-zero while the assist is active (what bug reports
 * record; any one makes the quick menu's row read "Assists · On");
 * shown_inverted: the switch shows its opposite (Settings' "Random
 * encounters" is on while no_encounters is 0).
 * Returns the count (0: the game has none in the table; the quick menu then
 * has no Assists row). */
typedef struct {
    const char *label, *key, *desc, *line;
    int *value;
    int shown_inverted;
} game_assist;
int game_assists(const game_assist **out);
int game_assists_on(void);   /* how many are active */

/* ---- the hardware model a game runs on (docs/RUNTIME_SPLIT.md) ----
 * The default is the console as the probe discs measured it.  A game that
 * was released on an older model keeps it, so its golden hashes and save
 * states stay as released. */
typedef struct {
    /* STILLBLEED's released model (Illbleed): the nominal 27 MHz VGA field,
     * no console power-on PVR values, TA_NEXT_OPB_INIT as a byte address,
     * render-done after a fixed delay (no render-done tail in save states),
     * GD-ROM commands queued (ReqCmd accepts while busy), the watchdog off by
     * default.  0: the console's (the findings "Final fix list") */
    unsigned char released_model;
    /* the guest's TA parameter stream depends on the host's aspect (another game: its
     * widescreen culls a wider view): TA_ITP_CURRENT stays at TA_ISP_BASE and
     * the render-done time comes from the tile count alone, so the game
     * cannot see the aspect */
    unsigned char ta_follows_aspect;
    /* a one-shot (LPCTL 0) clears its KYONB when it ends (another game's driver never
     * clears it; MAME's AICA does this; unconfirmed on hardware) */
    unsigned char aica_oneshot_clears_kyonb;
    /* STILLBLEED's released sound CPU and AICA (Illbleed): the "current"
     * ARM7 cost model (about 8x the console's speed), a FIQ at interrupt
     * level 0, the timer registers reading back their count, and the SH-4
     * seeing the AICA in 32-sample batches.  0: the console's (probe disc 10,
     * hardware-probes.md "Probe disc 10 on hardware"): the hardware ARM7 cost
     * model, no FIQ at level 0, timers reading 0, and the AICA brought up to
     * the SH-4's time at each of its register accesses.  DCRT_ARM_COST=
     * current / hw still picks the cost model alone. */
    unsigned char aica_released_model;

    /* ---- the renderer (0: as measured on the console, or the host's best) ----
     * The first five keep the frames of a game released before those rules
     * were measured (STILLBLEED); each is 0 for a new game. */
    /* no 16-bit dither: neither in the framebuffer words (FB_W_CTRL bit 3 is
     * ignored) nor in the presented picture (hostopt dither) */
    unsigned char no_fb_dither;
    /* ISP_BACKGND_T read as tag address in bits 20:0 and offset in bits 23:21
     * (0: address in bits 23:3, offset in bits 2:0, probe disc 7) */
    unsigned char bgnd_tag_low_address;
    /* the frame without the console's pixel rules (pvr.h PVR_HW_RULES, probe
     * discs 6-9) */
    unsigned char no_pixel_rules;
    /* a texture the game rendered itself is sampled from its native copy in
     * VRAM, not the high-resolution picture (DCRT_RTT_HIRES overrides) */
    unsigned char rtt_native;
    /* above 1x, no bilinear edge clamp: a draw whose texture coordinates lie
     * in [0, 1] samples as it did before the clamp (pvr_vk.c edge_flags,
     * flags 21 / 22), so its edge texels may blend with the wrapped side */
    unsigned char no_edge_clamp;
    /* widescreen: a full-frame filter quad and a fan of untextured triangles
     * from the frame's centre past its edge are stretched over the wide
     * picture like the world under them (0: pillarboxed like any 2D strip) */
    unsigned char stretch_screen_effects;
    /* hud_filter sharp: the prescale factor is not capped at 4 (exact at 5x
     * and above) */
    unsigned char sharp_2d_uncapped;
    /* MSAA: both kinds of depth image are made with the colour image, not at
     * the first frame that needs them (no hitch at the first shadows) */
    unsigned char msaa_depth_upfront;
    /* the option integer_scale works (pvr_vk.c) */
    unsigned char integer_scale;
    /* the internal resolution "Auto" (scale 0; pvr_vk.c auto_scale).  0, 0:
     * the smallest scale whose picture covers the output, up to 8x.
     * auto_light: on an integrated GPU (or DCRT_GPU_CLASS=integrated)
     * the nearest scale instead (display.h dm_auto_scale_light: 1080 lines
     * 2x, not 3x).  auto_max: Auto picks at most this scale (0: 8); a
     * larger output is drawn scaled up, so a very large or virtual display
     * (5K, 8K, a streaming host's made-up screen) does not ask for 6x-8x.
     * A scale chosen in Settings is never capped. */
    unsigned char auto_light;
    unsigned char auto_max;
    /* widescreen: a flat-1/w strip reaching a quarter of the frame past both
     * sides and past the top and bottom is camera-attached 3D (stretched with
     * the world), never a 2D layer left in the 4:3 centre (pvr_rlist.c) */
    unsigned char oversize_flat_3d;
    /* widescreen: a flat-1/w strip that shares a corner with a strip in
     * perspective is part of the 3D world, never a 2D layer, and then so is
     * every flat strip as far away or farther (pvr_rlist.c) */
    unsigned char joined_flat_3d;
    /* the console's clock counts UTC, as this game's released versions did
     * (its saves' dates go on from there); 0: the PC's local time */
    unsigned char utc_clock;
} game_hw;

/* the game's camera assist (game_desc_ops cam_reset / cam_recentre): its
 * offsets dropped (the option turned off, Original applied), and a re-centre
 * asked for (an R3 click); nothing for a game without one */
void game_cam_reset(void);
void game_cam_recentre(void);
/* the game's per-vblank status log for tests (game_desc_ops status_log_*):
 * on (pvr_display.c then scans out every vblank), and one line; 0 / nothing
 * for a game without one */
int game_status_log_on(void);
void game_status_log_vblank(sh4_ctx *c, uint64_t vblank, uint64_t renders, char show);
/* the skip indicator's ">" from the game's own font (white RGBA, w x h);
 * NULL: drawn chevrons */
const uint8_t *game_skip_glyph(int *w, int *h);

/* Strings the shared screens show (Settings, the start screen, the first
 * launch, bug reports, the window); NULL where noted means the shared text */
typedef struct {
    const char *product;       /* the build's name (reports, Settings' About) */
    const char *window_title;  /* NULL: "<product> <version>" */
    const char *game_name;     /* the game ("game's" when unknown) */
    const char *quit_question; /* "Quit <product>?" */
    const char *about;         /* the start screen's line under the wordmark */
    const char *notice;        /* Settings > Help > About's disclaimer */
    const char *mode_lines[3]; /* Settings' Original / Enhanced / Custom lines (NULL: the shared ones) */
    const char *prompt_lines[2];   /* the first launch's Original / Enhanced lines */
    const char *calibrate_desc;    /* Settings > Display > brightness */
    const char *limiter_desc;      /* Settings > Audio > Look-ahead limiter */
    const char *indicator_desc;    /* Settings > Saves > Quick save / load indicator */
    const char *gameplay_desc;     /* the Gameplay tab's one-line description (NULL: the shared one) */
    const char *disc_product, *disc_version;   /* IP.BIN of the game's disc ("" when unknown) */
    const char *issue_repo;    /* GitHub owner/repo for the bug report's issue form; NULL: none */
    /* the VMU save icon, shown by a quick save and load (saveicon.h): in the
     * boot file, or a file of its own on the disc (save_icon_file, at the end) */
    unsigned char window_icon_from_save;   /* the window's icon is that icon too */
    unsigned char save_icon_vms;           /* in the boot file, found by its VMS header (saveicon.c), not setup's locator */
    /* the release's file names, as its installer writes them (tools/setup
     * product.h; a game's package.json).  A released game sets every one of
     * them: NULL is a neutral name ("DCGame.exe", "dcgame-setup.exe",
     * "dcgame.sbd").  stub_exe: the release's top-level exe; setup_exe: the
     * builder in setup\; data_name: disc 1's installed game data in
     * game\data */
    const char *stub_exe, *setup_exe, *data_name;
    /* the in-game updater's GitHub owner/repo; NULL or "": the game is not updated from inside (the
     * updater treats every copy as one to update by hand) */
    const char *update_repo;
    /* the brightness calibration screen's line under its title; NULL:
     * a plain one */
    const char *calibrate_screen;
    /* the assists notice's first sentence (before "Switched on now: ...");
     * NULL: "These options alter the game's original gameplay and
     * balance." */
    const char *assists_notice;
    /* the release zip, for the in-game updater: its name is
     * "<zip_prefix>-v<version>-Windows-x64.zip" and everything in it is under
     * the folder zip_dir (the package descriptor's zip_prefix and dir);
     * NULL: "DCGame" for both */
    const char *zip_prefix, *zip_dir;
    /* the files the game writes (no colon or other character Windows refuses
     * in them); NULL: neutral ones (dcgame.ini, dcgame_pipelines.bin,
     * .dcstate, %LOCALAPPDATA%\\dcgame).  Never change one after a release:
     * a player's settings and quick saves are under it.  A game with names of its own still finds files with the first names
     * (oldnames.c: copied to the new name, the old file stays).
     * local_dir: the folder under %LOCALAPPDATA% for what the game cannot
     * write beside itself.  Bug reports are <zip_prefix>-report-<time> */
    const char *ini_name, *pipelines_name, *state_ext, *local_dir;
    /* the game window's class (capture and overlay programs may know a
     * released game by it); NULL: "DCGameWindow" */
    const char *window_class;
    /* new members only from here on, at the end: a game may fill the ones above
     * by their order, and one put between them would shift its names unnoticed */
    /* the save icon as a file: "NAME.EXT" or "DIR/NAME.EXT" on the disc: 32
     * bytes of palette (16 colours, ARGB4444), then the 32x32 4-bit picture;
     * NULL: it is in the boot file */
    const char *save_icon_file;
} game_text;
/* one of the game's own menu sounds (game_desc_ops menu_sounds) */
enum { MSND_ADPCM, MSND_PCM16, MSND_WAV };   /* the AICA's 4-bit ADPCM; 16-bit little-endian; a RIFF/WAVE file of either */
typedef struct game_menu_sound {
    int id;                 /* UI_SND_* (ui_sound.h); the same file may serve several */
    const char *file;       /* "NAME.EXT" or "DIR/NAME.EXT" on the disc; NULL: in the boot file */
    uint32_t offset;        /* where it begins in the file, its header included */
    uint32_t length;        /* bytes of samples; 0: to the end of the file */
    unsigned header;        /* bytes of header before the samples */
    unsigned char header_length24;   /* the header's first 4 bytes hold the length in their low 24 bits */
    unsigned char format;   /* MSND_* */
    unsigned rate;          /* Hz; WAVE: 0 takes the file's */
    unsigned max_ms;        /* cut (faded) after this; 0: whole, 4 s at most */
    int gain_q15;           /* its level; 0: 32768, as it is */
} game_menu_sound;
/* the running game's game_text names with the neutral ones for NULL (never NULL) */
const char *game_stub_exe(void);
const char *game_setup_exe(void);
const char *game_data_name(void);
const char *game_update_repo(void);   /* "": none */
const char *game_product(void);       /* game_text product */
const char *game_zip_prefix(void);
const char *game_zip_dir(void);
const char *game_ini_name(void);
const char *game_pipelines_name(void);
const char *game_state_ext(void);       /* with its dot */
const char *game_local_dir(void);
const char *game_window_class(void);
/* the first names: what the first game released on this runtime has used since
 * its first version.  Facts about players' disks; never change them. */
#define GAME_FIRST_INI "illbleed.ini"
#define GAME_FIRST_PIPELINES "illbleed_pipelines.bin"
#define GAME_FIRST_STATE_EXT ".ilbstate"
#define GAME_FIRST_LOCAL_DIR "illbleed-recomp"
/* oldnames.c: files with the first names, for a game with names of its own.
 * Each copy is written beside the new name and then renamed to it, never over
 * an existing file; the old file is never changed.
 * dst missing and src there: a copy (1), else 0 */
int oldname_copy(const char *dst, const char *src);
/* every quick save and slot in dir (*.ilbstate and its .thumb), once: a note
 * beside them then says so.  The count copied */
int oldname_states(const char *dir);

/* An Enhanced-preset entry of a game's own (settings.c): key as in the ini,
 * enhanced the value Enhanced gives it (Original: the option's default, or
 * `original` when has_original is set: an option on by default that Original
 * still turns off, as another game's snow_steps since 0.5.7; a start without an ini
 * takes Original's values, so only an ini without the key gets the default) */
typedef struct {
    const char *key;
    int enhanced;
    int has_original, original;
} game_preset;

/* ---- the descriptors (gamedesc.c gives the running game's) ----
 * Every game-specific behaviour the shared runtime needs goes through one of
 * these; shared files never ask which game it is (tools/check_game_split.py). */
struct ss_io;   /* savestate.h */
typedef struct {
    const game_desc *desc;
    void (*area_name)(sh4_ctx *c, char *out, size_t cap);
    int (*quick_toggles)(const game_toggle **out);
    int (*esc_for_game)(void);   /* NULL: never */
    int (*assists)(const game_assist **out);   /* NULL: none in the table */
    const game_text *text;
    game_hw hw;
    /* entry hooks (config/<game>/hooks.txt -> sh4rt_hook): 1 when handled */
    int (*hook)(sh4_ctx *c, uint32_t addr);
    int (*hook_exit)(sh4_ctx *c, uint32_t addr);
    /* the controller on its way to the game (maple_input.c), port A..D:
     * pad_assists before an open menu idles it, pad_override after that and
     * before the recorder (recordings and bug reports hold its presses),
     * pad_view last (what the game sees, not recorded); cond is the port's
     * maple_cond (sh4rt.h) */
    void (*pad_assists)(sh4_ctx *c, int port, void *cond);
    void (*pad_override)(sh4_ctx *c, int port, void *cond);
    void (*pad_view)(sh4_ctx *c, int port, void *cond);
    void (*state_loaded)(sh4_ctx *c);   /* after a save state load (maple_input_state_loaded) */
    void (*safe_point)(sh4_ctx *c);     /* the safe point's entry, every frame (savestate.c) */
    /* the host-side assists at rest (their state as a load leaves it: no
     * camera offset, no look, no fast-forward), so a replay snapshot taken now
     * plays back as recorded (savestate.c roll_point); NULL: always */
    int (*host_at_rest)(sh4_ctx *c);
    void (*overlay_vblank)(sh4_ctx *c); /* once a vblank from the overlay (assists that act on the picture) */
    /* this render is all screen space (a 2D screen: kept 4:3 in widescreen) */
    int (*screen_space)(const sh4_ctx *c);
    /* the game's widescreen patch in pvr_display.c's save-state fields
     * (factor, known flag, written value; the same layout for every game);
     * get may leave *applied at the running factor.  NULL: zeros, nothing */
    void (*wide_state_get)(float *applied, int32_t *known, float *written);
    void (*wide_state_loaded)(sh4_ctx *c, float applied, int32_t known, float written);
    void (*wide_vblank)(sh4_ctx *c);   /* every vblank (pvr_vblank): the game's widescreen patch */
    /* a framebuffer render's zoom (NULL: 1) and whether the sides beside the
     * 4:3 centre are black (NULL: never); another game's cutscene zoom and scope */
    float (*render_zoom)(void);
    int (*pillar)(void);
    /* the menu sounds of our own menus.  The usual way is a table of the
     * game's own sounds (menusound.c reads them from the player's disc);
     * ui_sound_start is for a game that needs a loader of its own and goes
     * first.  Neither: the built-in ones */
    void (*ui_sound_start)(void);
    const struct game_menu_sound *menu_sounds;
    int nmenu_sounds;
    /* the keyboard: the game's map is on screen (the mouse pans it); the
     * context binding is the fight's button now (1) or the explore button (0) */
    int (*kbm_on_map)(const uint8_t *ram);
    int (*kbm_combat)(const uint8_t *ram);
    /* the game's event lock (kbm.h KBM_LOCK_PAUSE: its pause screens; the
     * cursor capture) and its title screen now (titlereset.h TITLE_*: the
     * title's Start keys); NULL: 0 and TITLE_NONE */
    uint32_t (*kbm_event_lock)(const uint8_t *ram);
    int (*kbm_title)(const uint8_t *ram);
    /* the keyboard's own defaults, Settings labels and per-place layouts
     * (kbm.h kbm_game); NULL: STILLBLEED's */
    const kbm_game *kbm;
    /* a bug report's "Where:" line (after "Where: "): area, position and so
     * on; NULL: the area name (game_area_name) alone */
    void (*report_where)(sh4_ctx *c, char *out, size_t cap);
    /* settings.c: the game's own Enhanced entries, and an old ini value to
     * drop (1) when the file says Enhanced (the preset's value then stands) */
    const game_preset *presets;
    int npresets;
    int (*ini_migrate)(int file_preset, const int *field, int value);
    /* the game's soft reset to its title screen drives "Title screen"
     * (titlereset.c: Settings, the quick menu, T); 0: no such row (without
     * title_words the row did nothing, then said "Already going back" for
     * ever: code review D-3) */
    unsigned char title_reset;
    /* the game's state for it as two words (titlereset.h): mode 0 boot or
     * title (phase 3 PRESS START, 4 its menu), 2 the reset may be pressed,
     * anything else not now; NULL: mode and phase 0 (never pressed) */
    void (*title_words)(sh4_ctx *c, uint32_t *mode, uint32_t *phase);
    /* 1: the pad's LB is the game's own button now, not its remapping (another game: the
     * map on foot, lb_map; riding the snowmobile 0, LB is L again); its presses
     * are read with hostopt_lb_game_held (hostopt.h).  It can change from poll
     * to poll.  Any thread; NULL: never */
    int (*pad_lb_game)(void);
    /* the DCB_* the shoulder button xb (XB_LB / XB_RB) gives now, ahead of
     * pad_lb_game and its mapping; -1: those (another game: the next target in a fight,
     * a step in the item and weapon lists).  It can change from poll to poll;
     * a button held across a change gives nothing until let go (hostpad.c).
     * Any thread; NULL: never */
    int (*pad_shoulder)(int xb);
    /* the game fast-forwards its cutscenes (spg_set_fast_forward; another game):
     * Settings > Audio shows "Sound while fast-forwarding" (hostopt ff_audio) */
    unsigned char cutscene_ff;
    /* settings.c: the shared options this game never reads (another game's:
     * another game has no spot hints, no full-tilt running, no Illbleed assists ...),
     * ini keys, NULL-terminated; an old name of a listed option goes with it.
     * For this game they are not written to the ini nor a bug report's
     * settings.txt, not part of Original / Enhanced (matching ignores them),
     * and an ini or variable that has one is read and ignored: the option
     * keeps its default.  NULL: every option is the game's */
    const char *const *unused_options;
    /* an exact-flat strip at this 1/w is one of the game's own 2D layers, drawn
     * 2D in widescreen whatever the shared 1/w test says (pvr_rlist.c
     * strip_2d); NULL: the shared test alone */
    int (*screen_2d_layer)(float z);
    /* an automatic disc swap in progress: exactly the 24 bytes of
     * game_disc_swap_state_io (gamedesc.c); NULL: the game has none */
    void (*disc_swap_state_io)(struct ss_io *io);
    /* the function of the same name above (game_skip_glyph); NULL: none */
    const uint8_t *(*skip_glyph)(int *w, int *h);
    /* the game's camera assist: its offsets dropped (Settings turned it off,
     * Original applied, hostopt_vanilla) and a re-centre at the next vblank
     * (an R3 click: padcombo.h); NULL: nothing (game_cam_reset /
     * game_cam_recentre) */
    void (*cam_reset)(void);
    void (*cam_recentre)(void);
    /* the game's per-vblank status log for tests (game_status_log_on /
     * game_status_log_vblank: called by pvr_display.c, show is 'S' the GPU
     * picture, 'N' the native scan-out, 'B' video off); NULL: none */
    int (*status_log_on)(void);
    void (*status_log_vblank)(sh4_ctx *c, uint64_t vblank, uint64_t renders, char show);
    /* the input script's walk-to (input_script.h): the guest addresses of the
     * player's position (x, y, z floats) and of the camera (eye xyz, target
     * xyz); 0: walk-to stops the script */
    uint32_t walk_pos, walk_cam;
    /* 1: the game has the option "Pause when in background" (hostopt background_pause), on by
     * default and the same in Original and Enhanced.  0: no such option, it plays on */
    int background_pause;
} game_desc_ops;
const game_desc_ops *game_ops(void);            /* the running game's */
const game_text *game_text_get(void);
const int *game_kbm_defaults(void);        /* the running game's default key bindings (KA_COUNT, packed) */
const char *game_kbm_label(int action);    /* ... and its name for an action in Settings (NULL: the game has no such action) */
int game_kbm_fights(void);                 /* the attack key KA_FIGHT is there: kbm_combat and no layout of its own */
int game_kbm_layout_version(void);         /* ... and the key_layout its ini writes */
/* the GDROM save-state section's automatic-swap fields, the same bytes for
 * every game (hle.c) */
void game_disc_swap_state_io(struct ss_io *io);

#ifdef __cplusplus
}
#endif
#endif
