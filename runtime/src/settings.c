/* Host options (hostopt.h): defaults, illbleed.ini, environment variables.
 *
 * illbleed.ini sits next to illbleed.exe (ILLBLEED_INI=<path> to use another
 * file, ILLBLEED_INI=none to ignore it).  It is plain `key = value` lines;
 * `#` / `;` start comments and [sections] are ignored.  An environment
 * variable always wins over the file.  The overlay menu writes the file about
 * a second after a change, when it is closed, and at exit (overlay.cpp
 * autosave_tick); every write replaces the file whole (ini_commit).
 *
 *   key               variable                      values (default)
 *   preset            ILLBLEED_PRESET               original enhanced custom (original): the
 *                     Settings screen's mode.  original / enhanced in a file set that preset's
 *                     values first (the file's own keys then win); a file with settings but no
 *                     preset key (older builds) is custom and keeps every value; no file (or
 *                     an empty one) = first launch: the Settings screen asks once.  Preset
 *                     values: k_presets below
 *   aspect            ILLBLEED_ASPECT               4:3 16:9 16:10 21:9 32:9 auto (4:3); auto = the
 *                     display's own aspect within 4:3..32:9 (the window's client area, in
 *                     fullscreen the monitor's mode; display.h dm_auto_wide), followed live
 *   scale             ILLBLEED_SCALE                auto 1..8 (2), Vulkan internal resolution (640x480
 *                     times N); auto = the smallest N whose picture is at least as tall (and,
 *                     wider than 4:3, as wide) as the output's letterboxed picture: 1080p 3x,
 *                     1440p 3x, 4K 5x (2400 lines, filtered down to 2160)
 *   aa                ILLBLEED_AA                   off msaa2 msaa4 msaa8 ssaa2 (off) anti-aliasing:
 *                     MSAA (punch-through edges sample-shaded, per-pixel translucency and
 *                     shadows per sample) or SSAA 2x (renders at twice the scale, up to the
 *                     device's image size limit); clamped to what the GPU supports
 *   display_mode      ILLBLEED_DISPLAY_MODE         windowed borderless exclusive (windowed)
 *                     borderless = a borderless window over the whole monitor at its
 *                     desktop resolution; exclusive = the monitor switched to
 *                     fullscreen_resolution / fullscreen_refresh (any mode the driver lists,
 *                     including DSR/VSR resolutions above the panel's) with the window over it.
 *                     Alt+Enter toggles windowed <-> fullscreen_mode and saves the choice
 *   fullscreen_mode   ILLBLEED_FULLSCREEN_MODE      borderless exclusive (borderless) Alt+Enter target
 *   fullscreen_resolution ILLBLEED_FULLSCREEN_RESOLUTION  desktop or WxH, e.g. 3840x2160 (desktop)
 *   fullscreen_refresh ILLBLEED_FULLSCREEN_REFRESH  0 = auto, or Hz (0); auto takes 59 Hz (=59.94,
 *                     the game's rate), then 60, 120, ..., then the desktop's rate
 *   vsync             ILLBLEED_VSYNC                0/1 (0) FIFO presentation (waits for the display;
 *                     the choice with G-SYNC / FreeSync); 0 = mailbox, never waits
 *   texture_filter    ILLBLEED_TEXFILTER            game nearest anisotropic (game)
 *   hud_filter        ILLBLEED_HUD_FILTER           smooth sharp (smooth): screen-space 2D (HUD, text,
 *                     menus) drawn about 1:1 with bilinear filtering; sharp samples it as the
 *                     native picture scaled up (pvr_gpu.frag sharpTexture), smooth = the game's
 *                     bilinear like every other draw.  Vulkan above 1x only
 *   gamma             ILLBLEED_GAMMA                0.60..1.80 (1.00) display calibration of the
 *                     presented picture: out = in^(1 / gamma) on the 8-bit values (hostopt.h
 *                     hostopt_gamma_lut), above 1 brighter in the dark end; 1.00 = the picture
 *                     unchanged (the pass is skipped).  Not a preset option (every preset keeps
 *                     it), host only; Settings > Display > Calibrate brightness sets it
 *   smooth_textures   ILLBLEED_SMOOTH_TEXTURES      0/1 (0) smooth distant textures: textures the game
 *                     sends without mipmaps get generated ones, and 3D draws the game filters
 *                     bilinearly sample them trilinear + anisotropic 16x (less shimmer on
 *                     floors and stairs at a distance); 2D never.  Vulkan only
 *   oit               ILLBLEED_OIT                  0/1 (1) per-pixel translucency
 *   modvol            ILLBLEED_MODVOL               0/1 (1) modifier volumes (shadows)
 *   perf              ILLBLEED_PERF                 0/1 (0) performance readout
 *   frame_graph       ILLBLEED_FRAME_GRAPH          0/1 (0) frame-time graph: per-vblank SH-4 /
 *                     render / AICA / other / pacing wait, the field budget, underruns
 *   pace_spin         ILLBLEED_PACE_SPIN_MS         0..16 (4) ms at the end of each pacing wait
 *                     spent awake (yielding) instead of in a timer wait: a core left idle
 *                     most of the field clocked down, and a few frames a second ran 2-3x
 *                     slower on a quiet machine
 *   priority          ILLBLEED_PRIORITY             normal high (high): high = the process at
 *                     above-normal priority, the emulation thread one step higher and the
 *                     audio output thread registered with MMCSS ("Pro Audio"), so other
 *                     busy processes (a parallel build) do not slow the game down
 *   volume            ILLBLEED_VOLUME               0..100 (100) master volume
 *   audio_limiter     ILLBLEED_AUDIO_LIMITER        0/1 (0)
 *   dsp               ILLBLEED_AICA_DSP             0/1 (1) AICA effect DSP (reverb)
 *   menu_sounds       ILLBLEED_MENU_SOUNDS          0/1 (0)  host only: sounds in Settings, the start
 *                     screen and the quick menu (ui_sound.h: the game's own, read from its disc,
 *                     else built-in ones), mixed after the game's audio; Enhanced on, Original off.
 *                     A custom ini without the key keeps them off
 *   rumble            ILLBLEED_RUMBLE               0..100 (100), 0 = off
 *   spot_hints        ILLBLEED_SPOT_HINTS           off subtle (off): subtle = a heartbeat
 *                     on the heavy motor near spots where the Horror Monitor can still be used
 *                     (traprumble.c).  An old "guided" / 2 (an unbuilt mode, dropped before
 *                     1.0) is read as subtle and written back as subtle.  The old key
 *                     trap_rumble / ILLBLEED_TRAP_RUMBLE = 0/1 is still read as off / subtle
 *                     (not written any more)
 *   trap_strength     ILLBLEED_TRAP_STRENGTH        0..100 (40) the hint's strength (0 = silent)
 *   map_<button>      ILLBLEED_MAP_<BUTTON>         Dreamcast button for an XInput button
 *                     (a b x y lb rb start ls rs)   A B X Y Start Up Down Left Right L R C Z D none
 *   quick_saves       ILLBLEED_QUICK_SAVES          0/1 (0)  host only: F5 / F9 / Shift+F9, the input
 *                     script's `savestate quick` / `loadstate quick` / `quick-backup` and the
 *                     Developer page's slots save and load anywhere; off = they only say so
 *                     (savestate.c sh4rt_ss_quick_allowed).  ILLBLEED_SAVESTATE / LOADSTATE,
 *                     script items with a file and bug reports are never affected.  Enhanced on,
 *                     Original off; a custom ini without the key (or one without a preset key,
 *                     written before the option existed) loads it on, as those builds had it
 *   pad_quick_chord   ILLBLEED_PAD_QUICK_CHORD      0/1 (0)  host only, not a preset option: on the pad,
 *                     Back + RB quick saves and Back + LB quick loads (Back first, then the
 *                     shoulder; padcombo.h padc_quick_chord), as F5 / F9 do, quick_saves
 *                     permitting.  Off: those are chords like any other (Steam Input's own)
 *   save_indicator    ILLBLEED_SAVE_INDICATOR       icon text off (icon)  host only, not a preset option: a
 *                     successful quick save / load shows the game's VMU save icon above the Horror
 *                     Monitor (orange border saved, purple loaded; read from the boot file at start-up,
 *                     saveicon.h; without it the text), the text toast, or nothing; failures always
 *                     show the text
 *   fast_loading      ILLBLEED_FAST_LOADING         0/1 (0)  guest-changing (timing only): DMA disc
 *                     reads complete ~0.1 ms after the request instead of at the drive's ~2 MB/s
 *                     (hle.c); the game's own code, callbacks and order are unchanged
 *   run_full_tilt     ILLBLEED_RUN_FULL_TILT        0/1 (0)  guest-changing: full tilt always runs
 *   menu_heading_jump ILLBLEED_MENU_HEADING_JUMP    0/1 (0)  guest-changing (input only): L / R in the
 *                     Items list jump to the previous / next heading (menujump.h)
 *   map_zoom          ILLBLEED_MAP_ZOOM             0/1 (0)  guest-changing: L / R (and the mouse wheel)
 *                     on the in-game map zoom out / in through the map's own scale, one code
 *                     literal set while the map is up (mapzoom.h)
 *   minigame_stick_dpad ILLBLEED_MINIGAME_STICK_DPAD 0/1 (0)  guest-changing (input only): in the
 *                     bonus minigame (game mode 7), which reads only the D-pad, the left stick
 *                     (and WASD) past a dead zone also press the D-pad, 8-way (minigame.h)
 *   cheat_invincible  ILLBLEED_CHEAT_INVINCIBLE     0/1 (0)  guest-changing
 *   cheat_pulse       ILLBLEED_CHEAT_PULSE          0/1 (0)  guest-changing
 *   cheat_pulse_cap   ILLBLEED_CHEAT_PULSE_CAP      40..200 (50)
 *   cheat_monitor     ILLBLEED_CHEAT_MONITOR        0/1 (0)  guest-changing
 *   cheat_adrenaline  ILLBLEED_CHEAT_ADRENALINE     0/1 (0)  guest-changing
 *   cheat_no_bleed    ILLBLEED_CHEAT_NO_BLEED       0/1 (0)  guest-changing: injuries never bleed
 *   cheat_one_hit_kill ILLBLEED_CHEAT_ONE_HIT_KILL 0/1 (0)  guest-changing: a hit on a boss kills it; regular enemies' HP set to 1
 *   cheat_money       ILLBLEED_CHEAT_MONEY          0/1 (0)  guest-changing: money held at the game's own
 *                     maximum, $99,999,999 (cheats.c); never set by a preset
 *   freecam           ILLBLEED_FREECAM             0/1 (0)  guest-changing while it moves the camera
 *   freecam_mode      ILLBLEED_FREECAM_MODE         return hold (return)
 *   stick_camera_sensitivity ILLBLEED_STICK_CAMERA_SENSITIVITY 0.25..3.00 (1.00) the right stick's
 *                     turn and tilt rate (right-stick camera, first-person free look; the mouse has
 *                     mouse_sensitivity).  Host only, not a preset option.  The old key
 *                     freecam_speed / ILLBLEED_FREECAM_SPEED (percent, 10..300) is still read,
 *                     clamped to 25..300, and not written any more
 *   freecam_follow_delay ILLBLEED_FREECAM_FOLLOW_DELAY 0..10 (2) s of right-stick idle before the
 *                     game's camera follow resumes (0 = never; LT resumes at once)
 *   cam3p_invert_x    ILLBLEED_CAM3P_INVERT_X       0/1 (0)  free camera (right stick)
 *   cam3p_invert_y    ILLBLEED_CAM3P_INVERT_Y       0/1 (0)
 *   cam1p_invert_x    ILLBLEED_CAM1P_INVERT_X       0/1 (0)  the game's first-person look
 *   cam1p_invert_y    ILLBLEED_CAM1P_INVERT_Y       0/1 (0)  (analog stick flipped only in that view)
 *   developer_menu    ILLBLEED_DEVELOPER_MENU       0/1 (0)  developer mode: the Developer tab in
 *                     Settings and Shift+F1.  The launch flag --dev wins over both; the variable
 *                     and the flag are never written to the file (it keeps its own value), the
 *                     switch in Settings > Help (advanced options) sets it and saves it
 *   start_screen      ILLBLEED_START_SCREEN         0/1 (1)  the start screen with a window (overlay.cpp:
 *                     held at the first vblank until Start; never in deterministic runs)
 *   show_advanced     ILLBLEED_SHOW_ADVANCED        0/1 (0)  Settings shows its advanced options
 *   update_check      ILLBLEED_UPDATE_CHECK         0/1 (0)  host only, not a preset option: look for a
 *                     new release once a day at start-up (updater.h); off = only Settings > Help
 *                     "Check for updates".  Setup writes it (its "Automatically check for updates"
 *                     box); a file with only this key is still a first launch, and without the key
 *                     the first-launch question offers it
 *   renderer          ILLBLEED_RENDERER             auto vulkan software (auto)  host only, not a preset
 *                     option, read at start-up (Settings > Display > Renderer says it applies at the
 *                     next start): auto = Vulkan unless a Vulkan start crashed before (vulkan_crashed),
 *                     vulkan = always try it, software = never (the old ILLBLEED_RENDERER=soft is read
 *                     as software).  Without a usable Vulkan 1.3 device the software renderer is used
 *                     anyway.  rendersel.h has the crash guard
 *   vulkan_crashed    ILLBLEED_VULKAN_CRASHED       0/1 (0)  written by the game: the crash guard found
 *                     that a Vulkan start died (rendersel.h); with renderer = auto the software renderer
 *                     is used until Settings tries Vulkan again.  Neither key alone makes the file a
 *                     player's settings (the first launch still asks)
 *   vmu_cards         ILLBLEED_VMU_CARDS            1..4 (1)  memory cards plugged in: A1, then B1, C1,
 *                     D1, each its own file (vmucards.h); host only, not a preset option; read
 *                     once at start-up (Settings > Saves says it applies at the next start)
 *   key_layout        ILLBLEED_KEY_LAYOUT           0..2 (2)  written by the game: the key layout the
 *                     bindings belong to.  An ini without it (v0.7.31 or older) is read with that
 *                     build's action / attack defaults and goes through kbm_migrate_space (kbm.h:
 *                     Space jumps / attacks, E / Enter examine, F unbound); every save writes 2, so
 *                     it runs once
 *
 * The options that existing modules read from their variables at start-up
 * (aspect, scale, oit, modvol, audio_limiter, dsp, vsync) are passed to them by
 * setting the variable from the file when it is unset.
 */
#include "hostopt.h"
#include "display.h"
#include "pvr.h"
#include "rendersel.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* the defaults, also for test programs that never call hostopt_init */
hostopt g_hostopt = {.scale = 2, .fullscreen_mode = DM_BORDERLESS, .gamma = GAMMA_DEFAULT, .pace_spin = 4, .oit = 1, .modvol = 1, .priority = PRIORITY_HIGH, .volume = 100, .dsp = 1, .rumble = 100,
                     .map = {DCB_A, DCB_B, DCB_X, DCB_Y, DCB_LTRIG, DCB_RTRIG, DCB_START, DCB_NONE, DCB_NONE},
                     .trap_strength = 40, .cheat_pulse_cap = 50, .stick_cam_sens = 100, .freecam_follow_delay = 2,
                     .kb = KBM_DEFAULTS_INIT, .mouse_sens = 40, .key_layout = KBM_LAYOUT_SPACE, .start_screen = 1, .vmu_cards = 1};
volatile int g_audio_volume_q15 = 32768;
volatile int g_present_gamma = GAMMA_DEFAULT;

/* hostopt.h: out = in^(1 / g) on the stored 8-bit values.  A pure power
 * keeps both ends (0 -> 0, 255 -> 255: nothing clips, black stays black) and
 * is monotonic; g > 1 lifts the dark end most, where Illbleed's detail sits
 * (it was made for CRT televisions, which showed more of it than a modern
 * display's sRGB curve does).  A separate brightness lift (black raised) is
 * left out on purpose: it greys the blacks, and the power curve already
 * brings up shadow detail.  Computed in double and rounded, so every caller
 * (the GPU pass through its table, the GDI picture, the calibration symbol)
 * gets the same 256 values. */
void hostopt_gamma_lut(int gamma_x100, uint8_t lut[256]) {
    if (gamma_x100 < GAMMA_MIN) gamma_x100 = GAMMA_MIN;
    if (gamma_x100 > GAMMA_MAX) gamma_x100 = GAMMA_MAX;
    const double e = 100.0 / (double)gamma_x100;
    for (int k = 0; k < 256; k++) {
        double v = gamma_x100 == GAMMA_DEFAULT ? (double)k : 255.0 * pow((double)k / 255.0, e);
        int r = (int)floor(v + 0.5);
        lut[k] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
    }
}

/* new choices go at the end: the click test's aspect=<n> and older tests use
 * the indices (illbleed.ini stores the names) */
const char *const hostopt_aspects[] = {"4:3", "16:9", "16:10", "21:9", "32:9", "auto"};
const int hostopt_naspects = 6;
/* the same float expressions as dm_auto_wide (display_modes.c), so Auto on a
 * 16:9 screen is exactly 16:9; auto's own entry is unused (hostopt_aspect_wide) */
static const float k_aspect_wide[] = {1.f, (16.f / 9.f) / (4.f / 3.f), (16.f / 10.f) / (4.f / 3.f), (21.f / 9.f) / (4.f / 3.f),
                                      (32.f / 9.f) / (4.f / 3.f), 0.f};

const char *const hostopt_dcb_names[DCB_COUNT] = {"none", "A", "B", "X", "Y", "Start", "Up", "Down",
                                                  "Left", "Right", "L", "R", "C", "Z", "D"};
const char *const hostopt_xb_names[XB_COUNT] = {"A", "B", "X", "Y", "LB", "RB", "Start", "LS", "RS"};

/* T_X100: a decimal kept in hundredths ("1.25" = 125; lo / hi in hundredths) */
enum { T_INT, T_ASPECT, T_TEXF, T_DCB, T_FCMODE, T_PRIO, T_SCALE, T_AA, T_DMODE, T_FSMODE, T_RES, T_PRESET, T_SPOT, T_KEYS, T_HUDF, T_X100, T_SAVEIND, T_RENDERER };
typedef struct {
    const char *key, *env;
    int *field;
    int type, lo, hi, def;
    int guest;
    int alias;             /* an old key read into another option's field; never written */
} opt_def;

const char *const hostopt_preset_names[3] = {"original", "enhanced", "custom"};
static const char *const k_spot_names[2] = {"off", "subtle"};
const char *const hostopt_saveind_names[3] = {"icon", "text", "off"};

#define O(f) &g_hostopt.f
static opt_def k_opts[] = {
    {"preset", "ILLBLEED_PRESET", O(preset), T_PRESET, 0, 2, PRESET_ORIGINAL, 0},
    {"aspect", "ILLBLEED_ASPECT", O(aspect), T_ASPECT, 0, ASPECT_AUTO, 0, 0},
    {"scale", "ILLBLEED_SCALE", O(scale), T_SCALE, 0, 8, 2, 0},
    {"aa", "ILLBLEED_AA", O(aa), T_AA, 0, AA_COUNT - 1, AA_OFF, 0},
    {"display_mode", "ILLBLEED_DISPLAY_MODE", O(display_mode), T_DMODE, 0, 2, DM_WINDOWED, 0},
    {"fullscreen_mode", "ILLBLEED_FULLSCREEN_MODE", O(fullscreen_mode), T_FSMODE, 1, 2, DM_BORDERLESS, 0},
    {"fullscreen_resolution", "ILLBLEED_FULLSCREEN_RESOLUTION", O(fullscreen_res), T_RES, 0, 0x7FFFFFFF, 0, 0},
    {"fullscreen_refresh", "ILLBLEED_FULLSCREEN_REFRESH", O(fullscreen_refresh), T_INT, 0, 1000, 0, 0},
    {"vsync", "ILLBLEED_VSYNC", O(vsync), T_INT, 0, 1, 0, 0},
    {"texture_filter", "ILLBLEED_TEXFILTER", O(tex_filter), T_TEXF, 0, 2, TEXF_GAME, 0},
    {"hud_filter", "ILLBLEED_HUD_FILTER", O(hud_filter), T_HUDF, 0, 1, HUDF_SMOOTH, 0},
    {"gamma", "ILLBLEED_GAMMA", O(gamma), T_X100, GAMMA_MIN, GAMMA_MAX, GAMMA_DEFAULT, 0},
    {"smooth_textures", "ILLBLEED_SMOOTH_TEXTURES", O(smooth_tex), T_INT, 0, 1, 0, 0},
    {"oit", "ILLBLEED_OIT", O(oit), T_INT, 0, 1, 1, 0},
    {"modvol", "ILLBLEED_MODVOL", O(modvol), T_INT, 0, 1, 1, 0},
    {"perf", "ILLBLEED_PERF", O(perf), T_INT, 0, 1, 0, 0},
    {"frame_graph", "ILLBLEED_FRAME_GRAPH", O(frame_graph), T_INT, 0, 1, 0, 0},
    {"pace_spin", "ILLBLEED_PACE_SPIN_MS", O(pace_spin), T_INT, 0, 16, 4, 0},
    {"priority", "ILLBLEED_PRIORITY", O(priority), T_PRIO, 0, 1, PRIORITY_HIGH, 0},
    {"volume", "ILLBLEED_VOLUME", O(volume), T_INT, 0, 100, 100, 0},
    {"audio_limiter", "ILLBLEED_AUDIO_LIMITER", O(limiter), T_INT, 0, 1, 0, 0},
    {"dsp", "ILLBLEED_AICA_DSP", O(dsp), T_INT, 0, 1, 1, 0},
    {"menu_sounds", "ILLBLEED_MENU_SOUNDS", O(menu_sounds), T_INT, 0, 1, 0, 0},
    {"rumble", "ILLBLEED_RUMBLE", O(rumble), T_INT, 0, 100, 100, 0},
    {"trap_rumble", "ILLBLEED_TRAP_RUMBLE", O(spot_hints), T_INT, 0, 1, SPOT_OFF, 0, 1},   /* old name */
    {"spot_hints", "ILLBLEED_SPOT_HINTS", O(spot_hints), T_SPOT, 0, 1, SPOT_OFF, 0},
    {"trap_strength", "ILLBLEED_TRAP_STRENGTH", O(trap_strength), T_INT, 0, 100, 40, 0},
    {"map_a", "ILLBLEED_MAP_A", O(map[XB_A]), T_DCB, 0, DCB_COUNT - 1, DCB_A, 0},
    {"map_b", "ILLBLEED_MAP_B", O(map[XB_B]), T_DCB, 0, DCB_COUNT - 1, DCB_B, 0},
    {"map_x", "ILLBLEED_MAP_X", O(map[XB_X]), T_DCB, 0, DCB_COUNT - 1, DCB_X, 0},
    {"map_y", "ILLBLEED_MAP_Y", O(map[XB_Y]), T_DCB, 0, DCB_COUNT - 1, DCB_Y, 0},
    {"map_lb", "ILLBLEED_MAP_LB", O(map[XB_LB]), T_DCB, 0, DCB_COUNT - 1, DCB_LTRIG, 0},
    {"map_rb", "ILLBLEED_MAP_RB", O(map[XB_RB]), T_DCB, 0, DCB_COUNT - 1, DCB_RTRIG, 0},
    {"map_start", "ILLBLEED_MAP_START", O(map[XB_START]), T_DCB, 0, DCB_COUNT - 1, DCB_START, 0},
    {"map_ls", "ILLBLEED_MAP_LS", O(map[XB_LTHUMB]), T_DCB, 0, DCB_COUNT - 1, DCB_NONE, 0},
    {"map_rs", "ILLBLEED_MAP_RS", O(map[XB_RTHUMB]), T_DCB, 0, DCB_COUNT - 1, DCB_NONE, 0},
    {"quick_saves", "ILLBLEED_QUICK_SAVES", O(quick_saves), T_INT, 0, 1, 0, 0},
    {"pad_quick_chord", "ILLBLEED_PAD_QUICK_CHORD", O(pad_quick_chord), T_INT, 0, 1, 0, 0},
    {"save_indicator", "ILLBLEED_SAVE_INDICATOR", O(save_indicator), T_SAVEIND, 0, 2, SAVEIND_ICON, 0},
    {"fast_loading", "ILLBLEED_FAST_LOADING", O(fast_loading), T_INT, 0, 1, 0, 1},
    {"run_full_tilt", "ILLBLEED_RUN_FULL_TILT", O(run_full_tilt), T_INT, 0, 1, 0, 1},
    {"menu_heading_jump", "ILLBLEED_MENU_HEADING_JUMP", O(menu_heading_jump), T_INT, 0, 1, 0, 1},
    {"map_zoom", "ILLBLEED_MAP_ZOOM", O(map_zoom), T_INT, 0, 1, 0, 1},
    {"minigame_stick_dpad", "ILLBLEED_MINIGAME_STICK_DPAD", O(minigame_stick_dpad), T_INT, 0, 1, 0, 1},
    {"cheat_invincible", "ILLBLEED_CHEAT_INVINCIBLE", O(cheat_invincible), T_INT, 0, 1, 0, 1},
    {"cheat_pulse", "ILLBLEED_CHEAT_PULSE", O(cheat_pulse), T_INT, 0, 1, 0, 1},
    {"cheat_pulse_cap", "ILLBLEED_CHEAT_PULSE_CAP", O(cheat_pulse_cap), T_INT, 40, 200, 50, 0},
    {"cheat_monitor", "ILLBLEED_CHEAT_MONITOR", O(cheat_monitor), T_INT, 0, 1, 0, 1},
    {"cheat_adrenaline", "ILLBLEED_CHEAT_ADRENALINE", O(cheat_adrenaline), T_INT, 0, 1, 0, 1},
    {"cheat_no_bleed", "ILLBLEED_CHEAT_NO_BLEED", O(cheat_no_bleed), T_INT, 0, 1, 0, 1},
    {"cheat_one_hit_kill", "ILLBLEED_CHEAT_ONE_HIT_KILL", O(cheat_one_hit_kill), T_INT, 0, 1, 0, 1},
    {"cheat_money", "ILLBLEED_CHEAT_MONEY", O(cheat_money), T_INT, 0, 1, 0, 1},
    {"freecam", "ILLBLEED_FREECAM", O(freecam), T_INT, 0, 1, 0, 1},
    {"freecam_mode", "ILLBLEED_FREECAM_MODE", O(freecam_mode), T_FCMODE, 0, 1, FREECAM_RETURN, 0},
    {"freecam_speed", "ILLBLEED_FREECAM_SPEED", O(stick_cam_sens), T_INT, 25, 300, 100, 0, 1},   /* old name, percent */
    {"stick_camera_sensitivity", "ILLBLEED_STICK_CAMERA_SENSITIVITY", O(stick_cam_sens), T_X100, 25, 300, 100, 0},
    {"freecam_follow_delay", "ILLBLEED_FREECAM_FOLLOW_DELAY", O(freecam_follow_delay), T_INT, 0, 10, 2, 0},
    {"cam3p_invert_x", "ILLBLEED_CAM3P_INVERT_X", O(cam3p_invert_x), T_INT, 0, 1, 0, 0},
    {"cam3p_invert_y", "ILLBLEED_CAM3P_INVERT_Y", O(cam3p_invert_y), T_INT, 0, 1, 0, 0},
    {"cam1p_invert_x", "ILLBLEED_CAM1P_INVERT_X", O(cam1p_invert_x), T_INT, 0, 1, 0, 0},
    {"cam1p_invert_y", "ILLBLEED_CAM1P_INVERT_Y", O(cam1p_invert_y), T_INT, 0, 1, 0, 0},
    {"cam1p_freelook", "ILLBLEED_CAM1P_FREELOOK", O(cam1p_freelook), T_INT, 0, 1, 0, 1},
    {"mouse_sensitivity", "ILLBLEED_MOUSE_SENS", O(mouse_sens), T_INT, 1, 200, 40, 0},
    {"mouse_invert_y", "ILLBLEED_MOUSE_INVERT_Y", O(mouse_invert_y), T_INT, 0, 1, 0, 0},
#define K(a, name, env) {"key_" name, "ILLBLEED_KEY_" env, O(kb[a]), T_KEYS, 0, 0x7FFFFFFF, 0, 0}
    K(KA_FORWARD, "forward", "FORWARD"), K(KA_BACK, "back", "BACK"), K(KA_LEFT, "left", "LEFT"),
    K(KA_RIGHT, "right", "RIGHT"), K(KA_WALK, "walk", "WALK"), K(KA_ACTION, "action", "ACTION"),
    K(KA_CANCEL, "cancel", "CANCEL"), K(KA_ATTACK, "attack", "ATTACK"), K(KA_CONTEXT, "context", "CONTEXT"),
    K(KA_MAP, "map", "MAP"),
    K(KA_START, "start", "START"), K(KA_RECENTRE, "recentre", "RECENTRE"),
    K(KA_FIRST, "first_person", "FIRST_PERSON"), K(KA_DUP, "dpad_up", "DPAD_UP"),
    K(KA_DDOWN, "dpad_down", "DPAD_DOWN"), K(KA_DLEFT, "dpad_left", "DPAD_LEFT"),
    K(KA_DRIGHT, "dpad_right", "DPAD_RIGHT"),
#undef K
    {"key_layout", "ILLBLEED_KEY_LAYOUT", O(key_layout), T_INT, 0, KBM_LAYOUT_SPACE, KBM_LAYOUT_SPACE, 0},
    {"bugreport_savestate", "ILLBLEED_BUGREPORT_SAVESTATE", O(bugreport_state), T_INT, 0, 1, 0, 0},
    {"developer_menu", "ILLBLEED_DEVELOPER_MENU", O(developer_menu), T_INT, 0, 1, 0, 0},
    {"start_screen", "ILLBLEED_START_SCREEN", O(start_screen), T_INT, 0, 1, 1, 0},
    {"show_advanced", "ILLBLEED_SHOW_ADVANCED", O(show_advanced), T_INT, 0, 1, 0, 0},
    {"update_check", "ILLBLEED_UPDATE_CHECK", O(update_check), T_INT, 0, 1, 0, 0},
    {"vmu_cards", "ILLBLEED_VMU_CARDS", O(vmu_cards), T_INT, 1, 4, 1, 0},
    {"renderer", "ILLBLEED_RENDERER", O(renderer), T_RENDERER, 0, 2, RENDERER_AUTO, 0},
    {"vulkan_crashed", "ILLBLEED_VULKAN_CRASHED", O(vulkan_crashed), T_INT, 0, 1, 0, 0},
};
#undef O
#define NOPTS ((int)(sizeof k_opts / sizeof k_opts[0]))

static char g_ini[1024];

/* key bindings: the defaults are kbm.h's (packed, not in the table) */
static int opt_default(const opt_def *o) {
    if (o->type == T_KEYS) return kbm_default_bind[o->field - g_hostopt.kb];
    return o->def;
}

float hostopt_aspect_wide(int idx) {
    if (idx == ASPECT_AUTO) return pvr_wide_auto() ? pvr_wide_factor() : 1.f;
    return idx >= 0 && idx < hostopt_naspects ? k_aspect_wide[idx] : 1.f;
}

void hostopt_apply_aspect(int idx) {
    pvr_set_wide_auto(idx == ASPECT_AUTO);
    if (idx == ASPECT_AUTO) display_aspect_auto_now();
    else pvr_set_wide_factor(hostopt_aspect_wide(idx));
}

static int ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

/* value text -> int; returns 0 if it does not parse */
static int parse(const opt_def *o, const char *v, int *out) {
    int x = 0, lo = o->lo;
    switch (o->type) {
    case T_ASPECT:
        for (int i = 0; i < hostopt_naspects; i++)
            if (!strcmp(v, hostopt_aspects[i]) || (i == ASPECT_AUTO && ieq(v, "auto"))) { *out = i; return 1; }
        return 0;
    case T_TEXF:
        if (ieq(v, "game") || ieq(v, "bilinear") || !strcmp(v, "0")) x = TEXF_GAME;
        else if (ieq(v, "nearest") || ieq(v, "point") || !strcmp(v, "1")) x = TEXF_NEAREST;
        else if (ieq(v, "anisotropic") || ieq(v, "aniso") || !strcmp(v, "2")) x = TEXF_ANISO;
        else return 0;
        *out = x;
        return 1;
    case T_DCB:
        for (int i = 0; i < DCB_COUNT; i++)
            if (ieq(v, hostopt_dcb_names[i])) { *out = i; return 1; }
        return 0;
    case T_HUDF:
        if (ieq(v, "smooth") || ieq(v, "game") || !strcmp(v, "0")) *out = HUDF_SMOOTH;
        else if (ieq(v, "sharp") || !strcmp(v, "1")) *out = HUDF_SHARP;
        else return 0;
        return 1;
    case T_SAVEIND:
        for (int i = 0; i < 3; i++)
            if (ieq(v, hostopt_saveind_names[i]) || (v[0] == '0' + i && !v[1])) { *out = i; return 1; }
        return 0;
    case T_FCMODE:
        if (ieq(v, "return") || !strcmp(v, "0")) *out = FREECAM_RETURN;
        else if (ieq(v, "hold") || !strcmp(v, "1")) *out = FREECAM_HOLD;
        else return 0;
        return 1;
    case T_PRIO:
        if (ieq(v, "normal") || !strcmp(v, "0")) *out = PRIORITY_NORMAL;
        else if (ieq(v, "high") || !strcmp(v, "1")) *out = PRIORITY_HIGH;
        else return 0;
        return 1;
    case T_SCALE:
        if (ieq(v, "auto") || !strcmp(v, "0")) { *out = 0; return 1; }
        lo = 1;   /* a number: 1..8 */
        break;
    case T_AA:
        for (int i = 0; i < AA_COUNT; i++)
            if (ieq(v, dm_aa_names[i])) { *out = i; return 1; }
        if (!strcmp(v, "0")) { *out = AA_OFF; return 1; }
        return 0;
    case T_DMODE:
        for (int i = 0; i < 3; i++)
            if (ieq(v, dm_mode_names[i]) || (v[0] == '0' + i && !v[1])) { *out = i; return 1; }
        if (ieq(v, "fullscreen")) { *out = DM_BORDERLESS; return 1; }
        return 0;
    case T_FSMODE:
        if (ieq(v, "borderless") || !strcmp(v, "1")) *out = DM_BORDERLESS;
        else if (ieq(v, "exclusive") || !strcmp(v, "2")) *out = DM_EXCLUSIVE;
        else return 0;
        return 1;
    case T_RES: {
        int w, h;
        if (!dm_parse_res(v, &w, &h)) return 0;
        *out = w << 16 | h;
        return 1;
    }
    case T_KEYS: {   /* "E, Space, Enter" / "none" (kbm.h names) */
        /* F1, F5, F9 and F12 are the window's own (Settings, save states, bug
         * report): dropped as the menu refuses them (key_action = F9 both
         * loaded a state and pressed A); a list of only those is ignored */
        int p;
        if (!kbm_bind_parse(v, &p)) return 0;
        int kept = p;
        for (int s = 0; s < KBM_SLOTS; s++) {
            int vk = kbm_bind_get(p, s);
            if (vk && kbm_key_reserved(vk)) kept = kbm_bind_remove(kept, vk);
        }
        if (kept != p) fprintf(stderr, "[settings] %s: reserved key(s) not bound (F1, F5, F9, F12)\n", o->key);
        if (p && !kept) return 0;
        *out = kept;
        return 1;
    }
    case T_X100: {   /* "1.25", "1", "0.6" */
        char *end;
        double d = strtod(v, &end);
        if (end == v || d != d) return 0;
        while (isspace((unsigned char)*end)) end++;
        if (*end) return 0;
        d = floor(d * 100.0 + 0.5);
        x = d < (double)lo ? lo : d > (double)o->hi ? o->hi : (int)d;
        *out = x;
        return 1;
    }
    case T_PRESET:
        for (int i = 0; i < 3; i++)
            if (ieq(v, hostopt_preset_names[i]) || (v[0] == '0' + i && !v[1])) { *out = i; return 1; }
        return 0;
    case T_RENDERER:
        return rsel_parse_renderer(v, out);
    case T_SPOT:
        for (int i = 0; i < 2; i++)
            if (ieq(v, k_spot_names[i]) || (v[0] == '0' + i && !v[1])) { *out = i; return 1; }
        /* "guided" / 2: an unbuilt placeholder mode, dropped before 1.0; an
         * old ini or variable with it loads as subtle (and is saved as subtle) */
        if (ieq(v, "guided") || !strcmp(v, "2")) { *out = SPOT_SUBTLE; return 1; }
        return 0;
    default: break;
    }
    char *end;
    long l = strtol(v, &end, 10);
    if (end == v) return 0;
    x = (int)l;
    if (x < lo) x = lo;
    if (x > o->hi) x = o->hi;
    *out = x;
    return 1;
}

static void format(const opt_def *o, int v, char *buf, size_t cap) {
    switch (o->type) {
    case T_ASPECT: snprintf(buf, cap, "%s", hostopt_aspects[v >= 0 && v < hostopt_naspects ? v : 0]); break;
    case T_TEXF: snprintf(buf, cap, "%s", v == TEXF_NEAREST ? "nearest" : v == TEXF_ANISO ? "anisotropic" : "game"); break;
    case T_DCB: snprintf(buf, cap, "%s", hostopt_dcb_names[v >= 0 && v < DCB_COUNT ? v : 0]); break;
    case T_FCMODE: snprintf(buf, cap, "%s", v == FREECAM_HOLD ? "hold" : "return"); break;
    case T_HUDF: snprintf(buf, cap, "%s", v == HUDF_SHARP ? "sharp" : "smooth"); break;
    case T_SAVEIND: snprintf(buf, cap, "%s", hostopt_saveind_names[v >= 0 && v < 3 ? v : 0]); break;
    case T_PRIO: snprintf(buf, cap, "%s", v == PRIORITY_NORMAL ? "normal" : "high"); break;
    case T_SCALE:
        if (v <= 0) snprintf(buf, cap, "auto");
        else snprintf(buf, cap, "%d", v);
        break;
    case T_AA: snprintf(buf, cap, "%s", dm_aa_names[v >= 0 && v < AA_COUNT ? v : 0]); break;
    case T_DMODE: snprintf(buf, cap, "%s", dm_mode_names[v >= 0 && v < 3 ? v : 0]); break;
    case T_FSMODE: snprintf(buf, cap, "%s", v == DM_EXCLUSIVE ? "exclusive" : "borderless"); break;
    case T_RES:
        if (v <= 0) snprintf(buf, cap, "desktop");
        else snprintf(buf, cap, "%dx%d", (v >> 16) & 0x7FFF, v & 0xFFFF);
        break;
    case T_PRESET: snprintf(buf, cap, "%s", hostopt_preset_names[v >= 0 && v < 3 ? v : PRESET_CUSTOM]); break;
    case T_SPOT: snprintf(buf, cap, "%s", k_spot_names[v == SPOT_OFF ? SPOT_OFF : SPOT_SUBTLE]); break;
    case T_KEYS: kbm_bind_format(v, buf, cap); break;
    case T_RENDERER: snprintf(buf, cap, "%s", rsel_renderer_names[v >= 0 && v < 3 ? v : 0]); break;
    case T_X100: snprintf(buf, cap, "%d.%02d", v / 100, v % 100); break;   /* lo >= 0 */
    default: snprintf(buf, cap, "%d", v); break;
    }
}

static const opt_def *find(const char *key) {
    for (int i = 0; i < NOPTS; i++)
        if (ieq(key, k_opts[i].key)) return &k_opts[i];
    return NULL;
}

static char g_env_ours[NOPTS];   /* load() set this variable (a reload takes it back) */
/* An ILLBLEED_* variable fixes an option for one run; it must not end up in
 * illbleed.ini when the file is saved for another change (a volume change
 * after a launch with ILLBLEED_CHEAT_INVINCIBLE=1 wrote cheat_invincible = 1
 * for every later launch).  So load() keeps each option's value from the file
 * (or the defaults and the file's preset) and the value after the variables,
 * and hostopt_save writes the file's value for an option a variable fixed
 * that the session has not changed since. */
static int g_file_val[NOPTS];    /* as illbleed.ini had it */
static int g_load_val[NOPTS];    /* after the environment */
static char g_env_fixed[NOPTS];  /* a player's variable set it (ILLBLEED_PRESET: every preset option) */
/* Set this session: changed since load (seen by hostopt_session_note, which
 * the Settings screen calls at every change, and hostopt_save), or a preset
 * chosen in the UI (every preset option and the label, hostopt_preset_choose).
 * A deliberate choice equal to the variable's value is the player's and is
 * written; value equality with g_load_val could not tell (review round 2 N7:
 * Original picked under ILLBLEED_FREECAM=0 with an Enhanced ini kept the
 * file's free camera on). */
static char g_session_set[NOPTS];
static int g_session_snap[NOPTS];
void hostopt_session_note(void) {
    for (int i = 0; i < NOPTS; i++) {
        if (*k_opts[i].field != g_session_snap[i]) g_session_set[i] = 1;
        g_session_snap[i] = *k_opts[i].field;
    }
}
int hostopt_session_flag(const int *field) {
    for (int i = 0; i < NOPTS; i++)
        if (k_opts[i].field == field && g_session_set[i]) return 1;
    return 0;
}
/* after the revert put the value back: the revert itself is not a choice */
void hostopt_session_restore(const int *field, int set) {
    hostopt_session_note();   /* the value going back is seen here, not at the next change */
    for (int i = 0; i < NOPTS; i++)
        if (k_opts[i].field == field) g_session_set[i] = (char)(set != 0);
}

/* fixed by the player's environment (not a variable load() set for a module) */
int hostopt_env_set(const char *key) {
    const opt_def *o = find(key);
    if (o && g_env_ours[o - k_opts]) return 0;
    const char *e = o ? getenv(o->env) : NULL;
    return e && *e;
}

static void ini_path_init(void) {
    const char *e = getenv("ILLBLEED_INI");
    if (e && *e) {
        if (ieq(e, "none") || !strcmp(e, "0")) g_ini[0] = 0;
        else snprintf(g_ini, sizeof g_ini, "%s", e);
        return;
    }
#ifdef _WIN32
    char d[1024];
    DWORD n = GetModuleFileNameA(NULL, d, (DWORD)sizeof d);
    if (n == 0 || n >= sizeof d) { snprintf(g_ini, sizeof g_ini, "illbleed.ini"); return; }
    char *s = strrchr(d, '\\');
    if (s) s[1] = 0;
    else d[0] = 0;
    snprintf(g_ini, sizeof g_ini, "%sillbleed.ini", d);
#else
    snprintf(g_ini, sizeof g_ini, "illbleed.ini");
#endif
}

const char *hostopt_ini_path(void) { return g_ini; }

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    return s;
}

static void set_env(const char *name, const char *v) {
#ifdef _WIN32
    _putenv_s(name, v);
#else
    setenv(name, v, 1);
#endif
}

/* ---- presets ----
 * Original = every preset option at its default (k_opts), so a fresh start
 * without illbleed.ini is exactly Original and runs the game as the
 * Dreamcast does.  Enhanced values below.  Keys of options this build does
 * not have are skipped (the display options arrive with display.h). */
#if defined(__has_include)
#if __has_include("display.h")
#define HAVE_DISPLAY_MODES 1
#endif
#endif
typedef struct { const char *key; int enhanced; } preset_def;
static const preset_def k_presets[] = {
    {"aspect", ASPECT_AUTO},          /* the screen's own (16:9 on a 16:9 screen); was 16:9 before v0.7.27 */
#ifdef HAVE_DISPLAY_MODES
    {"display_mode", 1},              /* borderless fullscreen */
    {"fullscreen_mode", 1},           /* Alt+Enter goes to borderless */
    {"scale", 0},                     /* auto */
    {"aa", 2},                        /* msaa4 */
#endif
    {"texture_filter", TEXF_GAME},
    {"hud_filter", HUDF_SHARP},       /* crisp HUD, text and menus at a high internal resolution */
    {"smooth_textures", 1},          /* generated mipmaps + anisotropic: no shimmer at a distance */
    {"fast_loading", 1},              /* disc reads at once; Original keeps the drive's timing */
    {"freecam", 1},                 /* right-stick camera */
    {"freecam_mode", FREECAM_RETURN},
    /* stick_camera_sensitivity (was freecam_speed) is not one: a personal
     * setting like the mouse's, 1.00 until the player changes it */
    {"freecam_follow_delay", 0},      /* never re-centres by itself (L does, as in the game) */
    {"cam3p_invert_x", 0},            /* right = turn right */
    {"cam3p_invert_y", 0},            /* up = look up */
    /* the game's own first-person look: x right = turn right, y pushed up =
     * look down (flight style).  Enhanced flips Y only, so up = look up. */
    {"cam1p_invert_x", 0},
    {"cam1p_invert_y", 1},
    {"cam1p_freelook", 1},            /* first person: look all round (mouse / right stick too) */
    {"run_full_tilt", 1},
    {"menu_heading_jump", 1},         /* L / R in the Items list: previous / next heading */
    {"map_zoom", 1},                  /* L / R or the wheel on the in-game map: zoom out / in */
    {"minigame_stick_dpad", 1},       /* the stick as the D-pad in the bonus minigame */
    {"spot_hints", SPOT_SUBTLE},
    {"quick_saves", 1},               /* F5 / F9 anywhere; Original saves only where the game lets you */
    {"menu_sounds", 1},               /* sounds in Settings, the start screen and the quick menu (ui_sound.h) */
};
#define NPRESET ((int)(sizeof k_presets / sizeof k_presets[0]))

int hostopt_preset_value(int preset, const char *key) {
    for (int i = 0; i < NPRESET; i++) {
        if (!ieq(key, k_presets[i].key)) continue;
        const opt_def *o = find(key);
        if (!o) return -1;
        return preset == PRESET_ENHANCED ? k_presets[i].enhanced : o->def;
    }
    return -1;
}

void hostopt_preset_apply(int preset) {
    if (preset != PRESET_ORIGINAL && preset != PRESET_ENHANCED) return;
    for (int i = 0; i < NPRESET; i++) {
        const opt_def *o = find(k_presets[i].key);
        if (o) *o->field = preset == PRESET_ENHANCED ? k_presets[i].enhanced : o->def;
    }
    g_hostopt.preset = preset;
}

/* a preset chosen in the UI: its options and the label are the player's */
void hostopt_preset_choose(int preset) {
    hostopt_session_note();   /* anything changed before it is seen first */
    hostopt_preset_apply(preset);
    for (int i = 0; i < NPRESET; i++) {
        const opt_def *o = find(k_presets[i].key);
        if (!o) continue;
        for (int j = 0; j < NOPTS; j++)   /* the aliases of the same field too */
            if (k_opts[j].field == o->field) g_session_set[j] = 1;
    }
    for (int j = 0; j < NOPTS; j++)
        if (k_opts[j].field == &g_hostopt.preset) g_session_set[j] = 1;
    hostopt_session_note();
}

int hostopt_preset_match(int preset) {
    if (preset != PRESET_ORIGINAL && preset != PRESET_ENHANCED) return 0;
    for (int i = 0; i < NPRESET; i++) {
        const opt_def *o = find(k_presets[i].key);
        if (o && *o->field != (preset == PRESET_ENHANCED ? k_presets[i].enhanced : o->def)) return 0;
    }
    return 1;
}

void hostopt_preset_touch(void) {
    if (hostopt_preset_match(g_hostopt.preset)) return;
    g_hostopt.preset = hostopt_preset_match(PRESET_ORIGINAL)   ? PRESET_ORIGINAL
                       : hostopt_preset_match(PRESET_ENHANCED) ? PRESET_ENHANCED
                                                               : PRESET_CUSTOM;
}

/* ---- developer mode (hostopt.h) ---- */
static int g_dev_flag;   /* --dev */
static int g_dev_file;   /* developer_menu as illbleed.ini has it (written back as is) */
static const char *g_dev_how;   /* switched this session: "Settings" (Help > Advanced) */

void hostopt_set_dev_flag(int on) { g_dev_flag = on != 0; }
int hostopt_developer(void) { return g_dev_flag || g_hostopt.developer_menu; }

const char *hostopt_developer_source(void) {
    if (g_dev_flag) return "--dev";
    if (g_dev_how) return g_dev_how;
    if (hostopt_env_set("developer_menu")) return "ILLBLEED_DEVELOPER_MENU";
    return g_dev_file ? "illbleed.ini" : "default";
}

/* switch what is in effect (also off from --dev, for this session) and save
 * it, unless save is 0 (the caller saves later) */
static int dev_set(int on, const char *how, const char *log, int save) {
    g_dev_flag = 0;
    g_hostopt.developer_menu = on;
    g_dev_file = on;
    g_dev_how = how;
    if (save) hostopt_save();
    fprintf(stderr, "[settings] developer mode %s (%s)%s\n", on ? "on" : "off", log, save ? "" : ", saved later");
    return on;
}
int hostopt_developer_set(int on) { return dev_set(on != 0, "Settings", "Settings", 1); }
int hostopt_developer_set_unsaved(int on) { return dev_set(on != 0, "Settings", "Settings", 0); }

/* the Space layout migration at the last load (KBM_MIGRATED_*, 0 = none) */
static int g_keys_migrated;
const char *hostopt_take_keys_notice(void) {
    int m = g_keys_migrated;
    g_keys_migrated = 0;
    if (m == KBM_MIGRATED_SWAP) return "Space now jumps (and attacks in a fight); E examines";
    if (m == KBM_MIGRATED_ADDED) return "Space now also jumps (and attacks in a fight)";
    return NULL;
}

static int g_first_launch;
int hostopt_first_launch(void) { return g_first_launch; }
void hostopt_first_launch_done(void) { g_first_launch = 0; }

static int g_update_chosen;   /* illbleed.ini has update_check (or the player chose it now) */
int hostopt_update_check_chosen(void) { return g_update_chosen || hostopt_env_set("update_check"); }
void hostopt_update_check_set(int on) {
    g_hostopt.update_check = on != 0;
    g_update_chosen = 1;
    hostopt_session_note();
}

/* the modules that read their variable at start-up get the value */
static int startup_var(const opt_def *o) {
    return o->field == &g_hostopt.aspect || o->field == &g_hostopt.scale || o->field == &g_hostopt.oit ||
           o->field == &g_hostopt.modvol || o->field == &g_hostopt.limiter || o->field == &g_hostopt.dsp ||
           o->field == &g_hostopt.vsync;
}

/* Load order: defaults; the file's `preset` (original / enhanced: its values
 * first); the file's other keys; ILLBLEED_PRESET; the other variables.  The
 * label: a file with settings but no `preset` key (written before presets
 * existed) is Custom and keeps every value; a stored preset whose values no
 * longer all hold is Custom; no file, or one with nothing in it, is the
 * first launch (Original values until the player picks). */
static void load(void) {
    for (int i = 0; i < NOPTS; i++) {
        *k_opts[i].field = opt_default(&k_opts[i]);
        if (g_env_ours[i]) { set_env(k_opts[i].env, ""); g_env_ours[i] = 0; }
    }
    g_first_launch = 0;
    g_update_chosen = 0;
    ini_path_init();
    int from_file = 0, file_preset = -1;
    static struct { const opt_def *o; int x; } ent[256];
    int nent = 0;
    FILE *f = g_ini[0] ? fopen(g_ini, "r") : NULL;
    if (f) {
        char line[512];
        int lineno = 0;
        while (fgets(line, sizeof line, f)) {
            lineno++;
            char *s = trim(line);
            if (!*s || *s == '#' || *s == ';' || *s == '[') continue;
            char *eq = strchr(s, '=');
            if (!eq) continue;
            *eq = 0;
            char *k = trim(s), *v = trim(eq + 1);
            const opt_def *o = find(k);
            int x;
            if (!o || !parse(o, v, &x)) {
                fprintf(stderr, "[settings] %s:%d: ignored '%s'\n", g_ini, lineno, k);
                continue;
            }
            if (o->field == &g_hostopt.preset) { file_preset = x; continue; }
            if (nent < (int)(sizeof ent / sizeof ent[0])) { ent[nent].o = o; ent[nent].x = x; nent++; }
            /* setup writes update_check before the game's first start: that
             * key alone is not "settings" (the first launch still asks) */
            if (o->field == &g_hostopt.update_check) { g_update_chosen = 1; continue; }
            /* the renderer and the crash guard's record (rendersel.h) are
             * written at start-up when a Vulkan start died: not settings either */
            if (o->field == &g_hostopt.renderer || o->field == &g_hostopt.vulkan_crashed) continue;
            from_file++;
        }
        fclose(f);
    }
    hostopt_preset_apply(file_preset);   /* original / enhanced; custom: nothing */
    for (int i = 0; i < nent; i++) {
        /* Enhanced's aspect was 16:9 until it became Auto: an ini saved as
         * Enhanced with 16:9 holds the old preset value, so it takes the new
         * one (the same picture on a 16:9 screen) and stays Enhanced */
        if (file_preset == PRESET_ENHANCED && ent[i].o->field == &g_hostopt.aspect && ent[i].x == ASPECT_16_9) {
            fprintf(stderr, "[settings] Enhanced: aspect 16:9 in the ini is the old preset value: Auto\n");
            continue;
        }
        *ent[i].o->field = ent[i].x;
    }
    g_keys_migrated = 0;
    if (from_file) {
        int had_context = 0, had_action = 0, had_attack = 0, file_layout = 0;
        for (int i = 0; i < nent; i++) {
            had_context |= ent[i].o->field == &g_hostopt.kb[KA_CONTEXT];
            had_action |= ent[i].o->field == &g_hostopt.kb[KA_ACTION];
            had_attack |= ent[i].o->field == &g_hostopt.kb[KA_ATTACK];
            if (ent[i].o->field == &g_hostopt.key_layout) file_layout = ent[i].x;
        }
        /* an ini from v0.7.31 or older: a missing action / attack line meant
         * that build's default, not this one's (kbm_migrate_space) */
        if (file_layout < KBM_LAYOUT_SPACE) {
            if (!had_action) g_hostopt.kb[KA_ACTION] = KBM_V0731_ACTION_DEFAULT;
            if (!had_attack) g_hostopt.kb[KA_ATTACK] = KBM_V0731_ATTACK_DEFAULT;
        }
        /* v0.7.15: Mouse1 moved from attack to context (kbm.h) */
        if (kbm_migrate_context(g_hostopt.kb, had_context))
            fprintf(stderr, "[settings] key bindings: an ini from before the context binding (action or attack): "
                            "attack %s, context %s\n",
                    kbm_bind_has(g_hostopt.kb[KA_ATTACK], KBM_VK_LBUTTON) ? "keeps Mouse1" : "without Mouse1",
                    kbm_bind_has(g_hostopt.kb[KA_CONTEXT], KBM_VK_LBUTTON) ? "Mouse1" : "without Mouse1");
        /* v0.7.32: Space jumps / attacks (X), E / Enter examine (A), F unbound */
        if (file_layout < KBM_LAYOUT_SPACE) {
            char ab[48], xb[48];
            g_keys_migrated = kbm_migrate_space(g_hostopt.kb);
            kbm_bind_format(g_hostopt.kb[KA_ACTION], ab, sizeof ab);
            kbm_bind_format(g_hostopt.kb[KA_ATTACK], xb, sizeof xb);
            fprintf(stderr, "[settings] key bindings: an ini from before the Space layout: %s (action %s, attack %s)\n",
                    g_keys_migrated == KBM_MIGRATED_SWAP    ? "Space moved to attack, F unbound"
                    : g_keys_migrated == KBM_MIGRATED_ADDED ? "Space added to attack"
                                                            : "the player's own, kept",
                    ab, xb);
        }
        g_hostopt.key_layout = KBM_LAYOUT_SPACE;   /* migrated (or kept): the next save says so */
    }
    /* quick saves: every build before the option had F5 / F9 on.  A custom
     * ini without the key, or one without a preset key (always custom), is
     * such a player's own mix: it keeps them on.  original / enhanced files
     * take the preset's value above. */
    if (file_preset == PRESET_CUSTOM || (file_preset < 0 && from_file)) {
        int had_quick = 0;
        for (int i = 0; i < nent; i++) had_quick |= ent[i].o->field == &g_hostopt.quick_saves;
        if (!had_quick) g_hostopt.quick_saves = 1;
        /* v0.7.26's minigame_stick_dpad: a custom ini from before it takes
         * the Enhanced value (on), not the default.  A file without the key
         * can't mean the player chose off: the key didn't exist (owner,
         * v0.7.26 walk-through: Custom players mostly started from Enhanced) */
        int had_mg = 0;
        for (int i = 0; i < nent; i++) had_mg |= ent[i].o->field == &g_hostopt.minigame_stick_dpad;
        if (!had_mg) g_hostopt.minigame_stick_dpad = 1;
    }
    g_dev_file = g_hostopt.developer_menu;   /* what the file says (the variable may override it below) */
    g_dev_how = NULL;
    if (file_preset < 0) {
        g_hostopt.preset = from_file ? PRESET_CUSTOM : PRESET_ORIGINAL;
        g_first_launch = g_ini[0] && !from_file;
    } else {
        g_hostopt.preset = file_preset;
        if (file_preset != PRESET_CUSTOM && !hostopt_preset_match(file_preset)) g_hostopt.preset = PRESET_CUSTOM;
    }
    for (int i = 0; i < NOPTS; i++) {
        g_file_val[i] = *k_opts[i].field;
        g_env_fixed[i] = 0;
    }
    int from_env = 0, x;
    const char *pe = getenv("ILLBLEED_PRESET");
    if (pe && *pe && parse(&k_opts[0], pe, &x)) {
        hostopt_preset_apply(x);
        from_env++;
        if (x == PRESET_ORIGINAL || x == PRESET_ENHANCED)
            for (int i = 0; i < NPRESET; i++) {
                const opt_def *o = find(k_presets[i].key);
                if (o) g_env_fixed[o - k_opts] = 1;
            }
    }
    for (int i = 0; i < NOPTS; i++) {
        if (k_opts[i].field == &g_hostopt.preset) continue;
        const char *e = getenv(k_opts[i].env);
        if (e && *e && parse(&k_opts[i], e, &x)) { *k_opts[i].field = x; from_env++; g_env_fixed[i] = 1; }
    }
    if (from_env) hostopt_preset_touch();
    /* modules that read their variable at start-up get the file's (or the
     * preset's) value when the variable is unset and the value is not the default */
    for (int i = 0; i < NOPTS; i++) {
        const opt_def *o = &k_opts[i];
        const char *e = getenv(o->env);
        if (o->alias || !startup_var(o) || (e && *e)) continue;
        int in_file = 0;
        for (int j = 0; j < nent; j++) in_file |= ent[j].o == o;
        if (!in_file && *o->field == o->def) continue;
        char buf[64];
        format(o, *o->field, buf, sizeof buf);
        set_env(o->env, buf);
        g_env_ours[i] = 1;
    }
    /* ILLBLEED_ASPECT may also be a number: keep the nearest preset for the menu */
    const char *a = getenv("ILLBLEED_ASPECT");
    if (a && *a && !strchr(a, ':') && !ieq(a, "auto")) {
        float w = (float)atof(a) / (4.f / 3.f);
        int best = 0;
        for (int i = 1; i < hostopt_naspects; i++)
            if (i != ASPECT_AUTO && fabsf(k_aspect_wide[i] - w) < fabsf(k_aspect_wide[best] - w)) best = i;
        g_hostopt.aspect = best;
        for (int i = 0; i < NOPTS; i++)
            if (k_opts[i].field == &g_hostopt.aspect) g_env_fixed[i] = 1;
    }
    for (int i = 0; i < NOPTS; i++) {   /* an old name's variable fixes the option it reads into */
        if (!g_env_fixed[i]) continue;
        for (int j = 0; j < NOPTS; j++)
            if (k_opts[j].field == k_opts[i].field) g_env_fixed[j] = 1;
    }
    for (int i = 0; i < NOPTS; i++) {
        g_load_val[i] = g_session_snap[i] = *k_opts[i].field;
        g_session_set[i] = 0;
    }
    if (from_file || from_env)
        fprintf(stderr, "[settings] %d option(s) from %s, %d from the environment%s\n", from_file,
                g_ini[0] ? g_ini : "(no ini)", from_env, hostopt_guest_modified() ? " - guest-changing options ON" : "");
    fprintf(stderr, "[settings] preset %s%s\n", hostopt_preset_names[g_hostopt.preset],
            g_first_launch ? " (first launch: the Settings screen asks)" : file_preset < 0 && from_file ? " (no preset key: kept as custom)" : "");
    g_audio_volume_q15 = g_hostopt.volume * 32768 / 100;
    g_present_gamma = g_hostopt.gamma;
    if (g_hostopt.gamma != GAMMA_DEFAULT) fprintf(stderr, "[settings] display gamma %.2f (the presented picture only)\n", g_hostopt.gamma / 100.0);
    pvr_vk_set_tex_filter(g_hostopt.tex_filter);
    pvr_vk_set_aa(g_hostopt.aa);
}

void hostopt_init(void) {
    static int done;
    if (done) return;
    done = 1;
    load();
}

void hostopt_reload(void) { load(); }

/* illbleed.ini is written whole to <ini>.tmp and then moved over the old
 * file, so a crash, a kill or a full disk part-way leaves the old file:
 * truncated in place, an empty file reads back as the first launch and a
 * half-written one loses the rest of the player's settings (seen in play-testing).
 * The move is retried for a moment while another program (a virus scanner,
 * a sync or backup tool) holds the file.  A failure is logged with its
 * reason; the caller gets -1. */
static FILE *ini_begin(char *tmp, size_t cap) {
    snprintf(tmp, cap, "%s.tmp", g_ini);
    FILE *f = fopen(tmp, "w");
    if (!f) fprintf(stderr, "[settings] CANNOT WRITE %s: %s (%s)\n", g_ini, strerror(errno), tmp);
    return f;
}
static int ini_commit(FILE *f, const char *tmp) {
    int ok = !ferror(f);
    if (fflush(f) != 0) ok = 0;
    int err = errno;
    if (fclose(f) != 0) ok = 0, err = errno;
    if (!ok) {
        fprintf(stderr, "[settings] CANNOT WRITE %s: %s (the old file is kept)\n", g_ini, strerror(err));
        remove(tmp);
        return -1;
    }
#ifdef _WIN32
    for (int attempt = 0;; attempt++) {
        if (MoveFileExA(tmp, g_ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 0;
        DWORD e = GetLastError();
        if (attempt >= 5 || (e != ERROR_SHARING_VIOLATION && e != ERROR_ACCESS_DENIED && e != ERROR_LOCK_VIOLATION)) {
            fprintf(stderr, "[settings] CANNOT WRITE %s: moving %s over it failed (error %lu; the old file is kept)\n",
                    g_ini, tmp, (unsigned long)e);
            remove(tmp);
            return -1;
        }
        Sleep(40);
    }
#else
    if (rename(tmp, g_ini) == 0) return 0;
    fprintf(stderr, "[settings] CANNOT WRITE %s: %s (the old file is kept)\n", g_ini, strerror(errno));
    remove(tmp);
    return -1;
#endif
}

int hostopt_save(void) {
    if (!g_ini[0]) return -1;
    char tmp[sizeof g_ini + 8];
    FILE *f = ini_begin(tmp, sizeof tmp);
    if (!f) return -1;
    fprintf(f,"# STILLBLEED settings (written by Settings: F1, or the quick menu on Back / Esc).\n"
               "# preset = original | enhanced | custom; the values below are what is used.\n"
               "# Environment variables (ILLBLEED_*) override these; see runtime/src/settings.c.\n");
    g_first_launch = 0;
    /* the values to write: an option a variable fixed, unchanged since, keeps
     * the file's value (see g_env_fixed); the preset label then follows what
     * is written (the file's label while its values all hold) */
    int wv[NOPTS], ip = 0, subst = 0;
    hostopt_session_note();
    for (int i = 0; i < NOPTS; i++) {
        wv[i] = *k_opts[i].field;
        if (k_opts[i].field == &g_hostopt.preset) { ip = i; continue; }
        if (g_env_fixed[i] && !g_session_set[i] && wv[i] != g_file_val[i]) {
            wv[i] = g_file_val[i];
            subst = 1;
        }
    }
    if (subst) {
        int cur[NOPTS];
        for (int i = 0; i < NOPTS; i++) {
            cur[i] = *k_opts[i].field;
            if (i != ip && !k_opts[i].alias) *k_opts[i].field = wv[i];
        }
        if (!g_session_set[ip]) {   /* the label was not chosen this session */
            g_hostopt.preset = g_file_val[ip];
            if (g_hostopt.preset != PRESET_CUSTOM) hostopt_preset_touch();
        } else {
            hostopt_preset_touch();
        }
        wv[ip] = g_hostopt.preset;
        for (int i = 0; i < NOPTS; i++) *k_opts[i].field = cur[i];
    }
    for (int i = 0; i < NOPTS; i++) {
        char buf[64];
        if (k_opts[i].alias) continue;
        /* developer mode: the file's own value (--dev and the variable are not saved) */
        int v = k_opts[i].field == &g_hostopt.developer_menu ? g_dev_file : wv[i];
        format(&k_opts[i], v, buf, sizeof buf);
        fprintf(f, "%s = %s\n", k_opts[i].key, buf);
    }
    if (ini_commit(f, tmp) != 0) return -1;
    fprintf(stderr, "[settings] saved %s\n", g_ini);
    return 0;
}

int hostopt_save_renderer_state(void) {
    if (!g_ini[0]) return -1;
    /* the file as it is, less its renderer / vulkan_crashed lines */
    char *keep = NULL;
    size_t n = 0, cap = 0;
    FILE *f = fopen(g_ini, "r");
    if (f) {
        char line[512];
        while (fgets(line, sizeof line, f)) {
            char tmp[512];
            snprintf(tmp, sizeof tmp, "%s", line);
            char *eq = strchr(tmp, '=');
            if (eq) {
                *eq = 0;
                char *k = trim(tmp);
                if (ieq(k, "renderer") || ieq(k, "vulkan_crashed")) continue;
            }
            size_t l = strlen(line);
            if (n + l + 1 > cap) {
                size_t nc = (cap ? cap * 2 : 4096) + l;
                char *nb = (char *)realloc(keep, nc);
                if (!nb) { free(keep); fclose(f); return -1; }
                keep = nb;
                cap = nc;
            }
            memcpy(keep + n, line, l);
            n += l;
            keep[n] = 0;
        }
        fclose(f);
    }
    char tmp[sizeof g_ini + 8];
    f = ini_begin(tmp, sizeof tmp);
    if (!f) { free(keep); return -1; }
    if (n) {
        fwrite(keep, 1, n, f);
        if (keep[n - 1] != '\n') fputc('\n', f);
    }
    free(keep);
    char buf[64];
    format(find("renderer"), g_hostopt.renderer, buf, sizeof buf);
    fprintf(f, "renderer = %s\nvulkan_crashed = %d\n", buf, g_hostopt.vulkan_crashed ? 1 : 0);
    if (ini_commit(f, tmp) != 0) return -1;
    fprintf(stderr, "[settings] %s: renderer = %s, vulkan_crashed = %d\n", g_ini, buf, g_hostopt.vulkan_crashed ? 1 : 0);
    return 0;
}

/* bug reports (bugreport.c): the options in effect as illbleed.ini lines;
 * the ones an ILLBLEED_* variable fixed and the ones off their default say so */
size_t hostopt_format_active(char *out, size_t cap) {
    size_t n = 0;
    if (!cap) return 0;
    out[0] = 0;
    for (int i = 0; i < NOPTS; i++) {
        const opt_def *o = &k_opts[i];
        if (o->alias) continue;
        char v[64], d[64];
        int dev = o->field == &g_hostopt.developer_menu;
        format(o, dev ? hostopt_developer() : *o->field, v, sizeof v);
        format(o, opt_default(o), d, sizeof d);
        int env = hostopt_env_set(o->key);
        char note[112] = "";
        if (dev) snprintf(note, sizeof note, "    # developer mode %s (%s)", hostopt_developer() ? "on" : "off", hostopt_developer_source());
        else if (env) snprintf(note, sizeof note, "    # set by %s", o->env);
        else if (*o->field != opt_default(o) && o->field != &g_hostopt.preset) snprintf(note, sizeof note, "    # default %s", d);
        int k = snprintf(out + n, cap - n, "%s = %s%s\n", o->key, v, note);
        if (k < 0 || (size_t)k >= cap - n) { out[n] = 0; break; }
        n += (size_t)k;
    }
    return n;
}

int hostopt_guest_modified(void) {
    for (int i = 0; i < NOPTS; i++)
        if (k_opts[i].guest && *k_opts[i].field) return 1;
    return 0;
}

int hostopt_assists_on(void) {
    const hostopt *o = &g_hostopt;
    return o->cheat_invincible || o->cheat_pulse || o->cheat_monitor || o->cheat_adrenaline || o->cheat_no_bleed ||
           o->cheat_one_hit_kill || o->cheat_money;
}

void hostopt_vanilla(void) {
    for (int i = 0; i < NOPTS; i++)
        if (k_opts[i].guest) *k_opts[i].field = 0;
    freecam_reset();
}

/* Scheduling priority.  With other processes busy (a parallel build) the
 * emulation thread at normal priority lost time slices and the game fell to
 * 15-18 vblank/s.  The emulation thread is the one that must keep up; the
 * presenter and the texture-decode workers run in the same process class
 * (above every normal-class thread); the decode workers are waited on by
 * the emulation thread, so they are not starved by it either: it blocks
 * while they run.  The audio output thread is already TIME_CRITICAL; MMCSS
 * also keeps it ahead of other processes' time-critical threads. */
void hostopt_priority_init(void) {
#ifdef _WIN32
    if (g_hostopt.priority != PRIORITY_HIGH) {
        fprintf(stderr, "[settings] priority normal\n");
        return;
    }
    /* a launcher that asked for a lower class (start /belownormal, a test
     * harness) keeps it */
    DWORD cls = GetPriorityClass(GetCurrentProcess());
    BOOL p = cls == NORMAL_PRIORITY_CLASS ? SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS) : FALSE;
    BOOL t = SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    fprintf(stderr, "[settings] priority high: process %s, emulation thread above normal%s\n",
            p ? "above normal" : cls == NORMAL_PRIORITY_CLASS ? "class not raised (failed)" : "class kept as started",
            t ? "" : " (failed)");
#endif
}

void *hostopt_audio_thread_begin(void) {
#ifdef _WIN32
    if (g_hostopt.priority != PRIORITY_HIGH) return NULL;
    typedef HANDLE(WINAPI * set_fn)(LPCWSTR, LPDWORD);
    static set_fn set;
    static int loaded;
    if (!loaded) {
        loaded = 1;
        HMODULE m = LoadLibraryA("avrt.dll");
        if (m) set = (set_fn)(void (*)(void))GetProcAddress(m, "AvSetMmThreadCharacteristicsW");
    }
    DWORD idx = 0;
    HANDLE h = set ? set(L"Pro Audio", &idx) : NULL;
    fprintf(stderr, "[audio] output thread %s\n", h ? "registered with MMCSS (Pro Audio)" : "not registered with MMCSS");
    return h;
#else
    return NULL;
#endif
}

void hostopt_audio_thread_end(void *h) {
#ifdef _WIN32
    if (!h) return;
    typedef BOOL(WINAPI * revert_fn)(HANDLE);
    HMODULE m = GetModuleHandleA("avrt.dll");
    revert_fn revert = m ? (revert_fn)(void (*)(void))GetProcAddress(m, "AvRevertMmThreadCharacteristics") : NULL;
    if (revert) revert((HANDLE)h);
#else
    (void)h;
#endif
}

/* push every host option into its module (live switching) */
void hostopt_apply_all(void) {
    hostopt *o = &g_hostopt;
    hostopt_apply_aspect(o->aspect);
    pvr_vk_set_scale((unsigned)o->scale);
    pvr_vk_set_tex_filter(o->tex_filter);
    pvr_vk_set_aa(o->aa);
    pvr_vk_set_vsync(o->vsync);
    pvr_set_oit(o->oit);
    pvr_set_modvol(o->modvol);
    aica_set_limiter(o->limiter);
    g_dsp_on = o->dsp;
    g_audio_volume_q15 = o->volume * 32768 / 100;
    g_present_gamma = o->gamma;
}
