/* Menu sounds: short sounds for the host's own menus (Settings, the start
 * screen, the quick menu), played by host code and mixed into the output
 * after the game's audio (audio_out.c), never through the emulated AICA /
 * ARM7: the guest cannot tell, and guest state, determinism and the golden
 * hashes are unchanged.
 *
 * ui_sound(id) asks for one; any thread may call it, it never waits.  It
 * does nothing while Settings > Audio > Menu sounds (menu_sounds) is off.
 * The level follows the master volume and sits a little below the game.
 *
 * Where the sounds come from: a game's own, read from the player's disc at
 * start-up: a table in its descriptor (gamedesc.h menu_sounds, menusound.c),
 * or a loader of its own (ui_sound_start) that calls ui_sound_set.  Every
 * sound a game does not have is a built-in one generated in code (no asset
 * files). */
#ifndef UI_SOUND_H
#define UI_SOUND_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { UI_SND_MOVE, UI_SND_SELECT, UI_SND_BACK, UI_SND_TICK, UI_SND_SAVED, UI_SND_DENY };
void ui_sound(int id);
/* Menus only: the overlay sets this every vblank (a menu open: Settings,
 * the quick menu, the start screen, the first-launch question; and the
 * window has the focus).  While it is 0, ui_sound() does nothing, so an
 * in-game call (a quick save, a toast) stays silent; a sound already
 * started plays to its end (the close's own BACK). */
void ui_sound_menu(int open_and_focused);
int ui_sound_menu_open(void);

/* ---- the runtime's side ---- */
#define UI_SND_COUNT 6
#define UI_SND_RATE 44100u

/* Install a sound for id: mono s16 at 44.1 kHz, copied; gain_q15 its level
 * before the menu-sound level (32768 = as given).  Safe while the output
 * runs (published once complete; a voice already playing keeps the old
 * one).  0 on success. */
int ui_sound_set(int id, const int16_t *pcm, uint32_t n, int gain_q15);
/* the id's sound back to the built-in one */
void ui_sound_set_builtin(int id);
/* "game" when installed by ui_sound_set, else "built-in" */
const char *ui_sound_source(int id);
/* the id's sound alone at full menu level and master volume 100% (tests,
 * the samples written for listening): up to cap mono frames, the count
 * (out NULL: its whole length) */
uint32_t ui_sound_render(int id, int16_t *out, uint32_t cap);

/* Output side (the audio thread; audio_out.c): mix the playing sounds into
 * n packed stereo frames (L | R << 16) just handed to the device.  dry: the
 * game's queue has run dry (its last frames already faded out, e.g. the game
 * paused under Settings): while a sound plays, more frames (silence plus the
 * sound) are added after the n so the device keeps about UI_SND_LEAD frames
 * queued (pad: frames still queued in the device), at most avail in all.
 * Returns the frame count to hand to the device (n when nothing was added). */
#define UI_SND_LEAD 1323u   /* 30 ms */
uint32_t ui_sound_output(uint32_t *frames, uint32_t n, uint32_t avail, uint32_t pad, int dry);
/* a sound is playing or asked for */
int ui_sound_busy(void);
/* forget the requests and stop every voice (tests) */
void ui_sound_reset(void);

/* called by audio_out_init once host audio runs, once: the game's loader
 * (gamedesc.h ui_sound_start), which reads its own sounds on a thread of its
 * own; a game without one keeps the built-in sounds */
void ui_sound_game_start(void);

/* menusound.c: the descriptor's table.  decode: one row's bytes (from its
 * offset on) to mono s16 at UI_SND_RATE, malloc'd; 0, or -1 with why */
struct game_menu_sound;
int menusound_decode(const struct game_menu_sound *m, const uint8_t *d, uint32_t n, int16_t **out, uint32_t *out_n, char *why,
                     size_t cap);
void menusound_set_boot(const char *path);   /* main.c: where the boot file is */
void menusound_start(void);
int ui_sound_logging(void);   /* DCRT_UI_SOUND_LOG=1 */

#ifdef __cplusplus
}
#endif
#endif
