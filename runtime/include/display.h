/* Display modes (display_modes.c): windowed / borderless / exclusive
 * fullscreen, the display-mode list of a monitor, the automatic internal
 * resolution and the anti-aliasing names.
 *
 * The decisions are plain functions over a small state and a table of
 * operations (dm_ops), so tests drive them with fake operations
 * (runtime/tests/test_display.c); pvr_display.c supplies the Win32 ones
 * (ChangeDisplaySettingsExW, window styles, EnumDisplaySettingsExW).
 *
 * Exclusive fullscreen = a display mode change of the window's monitor with
 * CDS_FULLSCREEN (a temporary mode: Windows does not store it) plus a popup
 * window covering that monitor.  Virtual super resolutions (NVIDIA DSR,
 * AMD VSR) are ordinary entries of the mode list, so they work the same
 * way: the driver renders the large mode and scales it to the panel.  The
 * desktop mode comes back on leaving exclusive mode, on alt-tab (another
 * program, not a window of this process, keeps the focus for
 * DM_DEACTIVATE_DELAY_MS: the window is minimised; activating it applies the
 * mode again), at exit and from the
 * unhandled-exception filter. */
#ifndef DISPLAY_H
#define DISPLAY_H

#ifdef __cplusplus
extern "C" {
#endif

enum { DM_WINDOWED = 0, DM_BORDERLESS = 1, DM_EXCLUSIVE = 2 };
enum { AA_OFF = 0, AA_MSAA2 = 1, AA_MSAA4 = 2, AA_MSAA8 = 3, AA_SSAA2 = 4, AA_COUNT };

extern const char *const dm_mode_names[3];   /* "windowed", "borderless", "exclusive" */
extern const char *const dm_aa_names[AA_COUNT];   /* "off", "msaa2", "msaa4", "msaa8", "ssaa2" */

typedef struct { int w, h, hz; } dm_mode;

/* ---- pure helpers ---- */
/* "1920x1080" -> 1; "desktop" / "0" -> w = h = 0, 1; else 0 */
int dm_parse_res(const char *s, int *w, int *h);
/* sort by width, height, refresh (descending) and drop duplicates; returns the new count */
int dm_sort_unique(dm_mode *m, int n);
/* the refresh rate to use at w x h: `want` if listed (0 = auto: 59 Hz (the
 * usual listing of 59.94) first, then 60, 119/120, 179/180, 239/240 -
 * whole multiples of the game's 59.94 Hz - then the desktop's rate, then
 * the highest); 0 if the resolution is not listed */
int dm_pick_refresh(const dm_mode *m, int n, int w, int h, int want, int desk_hz);
/* the mode for an exclusive request: w x h (0 x 0 = the desktop's
 * resolution) at dm_pick_refresh; an unlisted size falls back to the
 * desktop mode (returned in *out, 0 if even that fails) */
int dm_pick_mode(const dm_mode *m, int n, int w, int h, int hz, const dm_mode *desk, dm_mode *out);
/* the smallest integer scale whose picture (640x480 x scale, `wide` x as
 * wide) covers the output's letterboxed rectangle for a picture of that
 * aspect: height and width at or above it; clamped to 1..max_scale */
int dm_auto_scale(int out_w, int out_h, float wide, int max_scale);
/* Auto on an integrated GPU (handhelds, laptops without a graphics card):
 * the nearest integer scale to the output's picture height instead of the
 * covering one, so the GPU is not asked to render above the screen's own
 * resolution (1080 lines: 2x, not 3x); at most dm_auto_scale's answer and
 * max_scale, at least 1 */
int dm_auto_scale_light(int out_w, int out_h, float wide, int max_scale);
/* the aspect "Auto": the widescreen factor (aspect / (4/3)) of an output of
 * w x h (the window's client area; in fullscreen the monitor's mode),
 * clamped to 4:3 .. 32:9 (1 .. 2.6667).  Within DM_AUTO_SNAP (relative) of
 * 4:3, 16:10, 16:9, 21:9 or 32:9 it is exactly the menu's value for that
 * ratio (1366x768 is 16:9: the same picture as choosing 16:9); otherwise the
 * output's own ratio (3440x1440: 2.3889 / 1.7917).  0 for an unknown size. */
#define DM_AUTO_SNAP 0.005
float dm_auto_wide(int w, int h);
/* Alt+Enter: windowed <-> the last fullscreen mode (*last_fs: DM_BORDERLESS
 * or DM_EXCLUSIVE, updated when leaving fullscreen); returns the new mode */
int dm_toggle(int mode, int *last_fs);
/* a refresh rate (Hz) that shows the game's 59.94 Hz frames evenly: within
 * 0.5 Hz of a whole multiple of 59.94 or 60 (59.94, 60, 119.88, 120, ...).
 * Anything else (50, 75, 100, 144, 165 Hz) repeats frames unevenly: motion
 * judders.  0 for an unknown rate (<= 0). */
int dm_refresh_even(double hz);
/* Windows' whole-number listing of a rate as Hz: 59 / 119 / 179 / 239 are
 * the NTSC-style 59.94 multiples (60000/1001 x k), anything else as listed */
double dm_refresh_listed(int hz);
/* MSAA sample count of an aa mode (1 for off / ssaa), SSAA factor (1 or 2) */
int dm_aa_samples(int aa);
int dm_aa_ssaa(int aa);
/* the largest supported sample count <= want (supported: bit mask of
 * counts, VkSampleCountFlags); 1 if none */
int dm_clamp_samples(int want, unsigned supported);
/* Whether the Vulkan swapchain tells the driver not to take the display for
 * itself (VK_EXT_full_screen_exclusive DISALLOWED; pvr_vk.c sc_make).  Left
 * alone, the NVIDIA driver makes a window covering its monitor fullscreen
 * exclusive whenever it has the focus (NtGdiDdDDISetVidPnSourceOwner): a
 * borderless window paid 25-60 ms on the emulation thread at every focus
 * change (driver and window-manager locks, ~2160 page faults; the owner's
 * sessions from v0.7.19 on).  Disallowed in windowed and borderless mode;
 * exclusive mode leaves it to the driver.  `env` = ILLBLEED_VK_FSE: "driver"
 * never disallows (as before), "disallow" always does; NULL / other: by mode. */
int dm_fse_disallow(int mode, const char *env);

/* ---- the state machine (tests use fake ops) ---- */
typedef struct {
    void *u;
    /* the monitor the window is on: device name (e.g. \\.\DISPLAY1), its
     * current mode and its rectangle (x0, y0, x1, y1, virtual screen); 0 on failure */
    int (*monitor)(void *u, char *dev, int devcap, dm_mode *cur, int rect[4]);
    /* the registry (desktop) mode of dev, independent of a temporary change */
    int (*desktop_mode)(void *u, const char *dev, dm_mode *out);
    int (*enum_modes)(void *u, const char *dev, dm_mode *out, int cap);
    /* change dev to m with CDS_FULLSCREEN; m == NULL: back to the registry
     * mode.  1 on success */
    int (*set_mode)(void *u, const char *dev, const dm_mode *m);
    /* the window: windowed (restore its saved placement; rect NULL), or a
     * popup covering rect */
    void (*place)(void *u, int kind, const int rect[4]);
    void (*minimize)(void *u);
    void (*log)(void *u, const char *msg);
} dm_ops;

typedef struct {
    int cur;                /* DM_* in effect */
    int changed;            /* the monitor runs our mode (exclusive, not suspended) */
    int suspended;          /* exclusive, deactivated: desktop mode back, window minimised */
    char dev[64];           /* the monitor whose mode we changed */
    dm_mode mode;           /* exclusive: the mode applied */
    int pending;            /* exclusive, another program took the focus: leave at pending_ms + delay */
    double pending_ms;
    int rect[4];            /* borderless / exclusive: the rectangle the window was placed on */
    int unchanged;          /* the last dm_apply found that mode in effect already and did nothing */
} dm_state;

/* how long another program must keep the focus before exclusive mode gives
 * the desktop mode back (a mode switch costs 600-800 ms and the audio) */
#define DM_DEACTIVATE_DELAY_MS 250

/* go to `want` (DM_*) with the exclusive request fs_w x fs_h @ fs_hz (0:
 * desktop / auto); an exclusive mode that cannot be set falls back to
 * borderless (logged).  Returns the mode in effect.
 * Applying what is already in effect (the same kind, on the same monitor
 * rectangle; exclusive: the same mode, not suspended) does nothing at all and
 * sets s->unchanged: re-placing a borderless window over itself left a black
 * screen until alt-tab (v0.7.4 playtest, Enhanced picked while borderless). */
int dm_apply(dm_state *s, const dm_ops *o, int want, int fs_w, int fs_h, int fs_hz);
/* exclusive mode gives the desktop mode back while inactive: active = 1
 * (WM_ACTIVATEAPP TRUE) restores it and cancels a pending deactivation;
 * active = 0 leaves at once (dm_tick uses it) */
void dm_activate(dm_state *s, const dm_ops *o, int active);
/* WM_ACTIVATEAPP FALSE: other_app = the window being activated belongs to
 * another process (lParam's thread).  Inside this process (an overlay, a
 * driver window, a dialog of ours) nothing happens; another program arms a
 * deactivation DM_DEACTIVATE_DELAY_MS later.  `who` names it in the log.
 * Returns 1 if a deactivation is pending. */
int dm_focus_lost(dm_state *s, const dm_ops *o, int other_app, const char *who, double now_ms);
/* every vblank: a pending deactivation is cancelled when the foreground
 * window is ours again, else carried out once the delay is over (returns 1
 * when it left exclusive mode) */
int dm_tick(dm_state *s, const dm_ops *o, int foreground_ours, double now_ms);
/* exit / crash: the desktop mode back (no window changes) */
void dm_restore(dm_state *s, const dm_ops *o);

/* ---- after a state load (pvr_display.c) ----
 * A load drops the GPU pictures, so the first vblanks after it show the
 * native 640x480 framebuffer (a 4:3 flash in widescreen) until the next
 * render.  When a GPU picture was on screen a moment before the load, the
 * window holds that last picture until a GPU picture comes back, at most
 * `cap` vblanks; a native picture that was already showing (a movie) is not
 * held. */
typedef struct { int left, held; } dm_hold;
void dm_hold_start(dm_hold *h, int gpu_recent, int cap);
/* per vblank while a hold may be on: gpu = this vblank's GPU picture slot (-1
 * the native scan-out or none), last = the last GPU picture still presentable
 * (-1 none).  Returns the slot to present (-1: the native picture as usual).
 * *ended: 1 a GPU picture came back, 2 the cap was reached or there was
 * nothing to hold, 0 still holding or no hold. */
int dm_hold_slot(dm_hold *h, int gpu, int last, int *ended);

/* ---- the window's display (pvr_display.c), for the overlay menu ---- */
/* the modes of the window's monitor (sorted, unique), 0 without a window */
int display_list_modes(dm_mode *out, int cap, dm_mode *desktop);
/* apply g_hostopt.display_mode / fullscreen_* at the next vblank */
void display_request_apply(void);
/* Alt+Enter and the menu's Fullscreen switch: windowed <-> last fullscreen
 * mode, saved to illbleed.ini */
void display_toggle_fullscreen(void);
/* what is in effect: DM_*, and the output size (0 x 0 headless) */
int display_current(int *out_w, int *out_h, int *hz);
/* the exact current refresh rate of the monitor the window is on (Hz, e.g.
 * 59.940 or 74.973; QueryDisplayConfig, else the whole-number listing via
 * dm_refresh_listed); 0 headless or unknown */
double display_refresh(void);
/* aspect auto (pvr_wide_auto): take the output's aspect now (the client
 * area; before the window and headless ILLBLEED_OUTPUT_SIZE, else the
 * primary display's mode).  Nothing when the aspect is not auto. */
void display_aspect_auto_now(void);
/* `--list-display-modes`: print every monitor's modes (no window, no change) */
int display_print_modes(void);
/* Win32: the 32-bit progressive modes of a display device; its current
 * (registry = 0) or registry (desktop) mode */
int dm_win_enum(const char *dev, dm_mode *out, int cap);
int dm_win_current(const char *dev, int registry, dm_mode *out);
/* Win32: the exact refresh of dev's active display path (QueryDisplayConfig:
 * the target's refresh numerator / denominator); 0 if not found */
int dm_win_refresh(const char *dev, double *hz);

#ifdef __cplusplus
}
#endif
#endif
