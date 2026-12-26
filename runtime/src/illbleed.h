/* Illbleed's own modules: what they declare to each other and to the
 * descriptor (game_illbleed.c).  The runtime reaches them only through the
 * descriptor's hooks (dc-runtime gamedesc.h). */
#pragma once
#include "gamedesc.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the public repository: the in-game updater's and the bug report's issue form */
#define STILLBLEED_REPO "Recompost/STILLBLEED"

/* ---- the free camera (freecam.c) ---- */
/* the descriptor's hook: the free camera's entry hooks; 1 if addr is one */
int freecam_hook(sh4_ctx *c, uint32_t addr);
/* per vblank, after the pad was read (overlay_vblank) */
void freecam_vblank(sh4_ctx *c);
/* R3 clicked (the runtime's padc_r3_step, through cam_recentre): re-centre at
 * the next freecam_vblank.  Third person, the player in control (camera
 * modes 0-3, no event): the game's own L re-centre (hostopt_recentre_pulse)
 * and the right-stick camera's offsets cleared, as L does; first person with
 * the free look on: the look back to where the view opened; elsewhere
 * nothing */
void freecam_recentre_request(void);
typedef struct {
    float yaw, pitch, dist;             /* current offsets (radians, scale) */
    int active;                         /* applied this frame */
    const char *why_off;                /* reason it is inactive, or NULL */
    int fl_active;                      /* first-person free look ran at the last camera hook */
    unsigned fl_rebased;                /* times a look offset went into the base (beyond the game's limits) */
} freecam_status;
void freecam_get_status(freecam_status *s);
void freecam_reset(void);
/* after a state load: the offsets and the camera hook's bookkeeping go */
void freecam_state_loaded(void);

/* ---- the spot hints (traprumble.c) ---- */
void traprumble_vblank(sh4_ctx *c);
void traprumble_state_loaded(void);
typedef struct {
    float intensity;                    /* 0..1 */
    float dist;                         /* nearest Horror Monitor spot, world units (-1 none) */
    const char *source;                 /* what it is computed from, or why it is quiet */
    int spots;                          /* monitor spots (not yet found) in range */
    int left, right;                    /* motor values sent this vblank (0..65535) */
} traprumble_status;
void traprumble_get_status(traprumble_status *s);

/* ---- statuslog.c: DCRT_STATUS_LOG (tests), through status_log_on /
 * status_log_vblank ---- */
int statuslog_on(void);
/* show: 'S' GPU picture, 'N' native scan-out, 'B' video off */
void statuslog_vblank(sh4_ctx *c, uint64_t vblank, uint64_t renders, char show);

/* ---- the pad and the keyboard (ill_pad.c) ---- */
/* port A analog stick as the game will read it (0..255, 0x80 centre):
 * flipped per cam1p_invert_x/y while the game's first-person look is active
 * (the descriptor's pad_view) */
void ill_stick_filter(sh4_ctx *c, uint8_t *joyx, uint8_t *joyy);
/* the game mode word (0x8C1A41C4) and event lock (0x8C1A41E8) -> 1 in a
 * fight: mode 5 with the lock 0.  Mode 0 is exploring, 12 an encounter about
 * to start or just over, 13 its first frame, 5 the fight (regular enemies,
 * bosses, HB02B's chaser), 6 the fight won, 14 the player dying (findings
 * skill illbleed.md, "In combat: the game mode word").  Anything else (a
 * value not seen, an event scene) is 0: the keyboard's context binding is
 * then Action. */
#define KBM_GAME_MODE    0x8C1A41C4u
#define KBM_EVENT_LOCK   0x8C1A41E8u
#define KBM_PAUSE_SCREEN 0x8C1A41ECu   /* the pause screen while the lock is 3 (mapzoom.h MZ_SCREEN) */
int kbm_combat_from(uint32_t mode, uint32_t lock);

/* ---- Settings' Title screen (the runtime's titlereset.h) ----
 * Title state (findings skill illbleed.md "Title screens and the soft
 * reset").  Two guest words tell the title screens apart from everything
 * else:
 *   TR_MODE  s16 0x8C1A4FA8, the game mode: 0 boot, movies and title;
 *            2 play (park and attractions); 3 the intro story after NEW
 *            GAME; 4 the memory card / OPTIONS screens; 7 the bonus minigame.
 *   TR_PHASE u32 0x8C1A5C30, the title's phase: 0 the "Michael Reynold's
 *            Virtual Horror Land" card (also 0 before the title: movies);
 *            1-2 the logo coming in (presses ignored); 3 PRESS START
 *            BUTTON (only Start goes on); 4 the NEW GAME / LOAD GAME /
 *            OPTIONS menu (A or Start select); 6 NEW GAME picked; 7 a
 *            screen past the title.  It is not cleared afterwards: in play
 *            it keeps its last value (7 in every save state looked at).
 * The title screens are mode 0 with phase 3 (PRESS START) or 4 (the menu).
 * Soft reset.  The Dreamcast pad's reset (hold A+B+X+Y, press Start) takes
 * Illbleed back to PRESS START (mode 0, phase 3, about 90 vblanks later)
 * from play (park, attractions, a boss fight, the true ending's cut-scene
 * and final boss, the finale), VISITOR STATUS, the map, the intro story
 * (mode 3), the LOAD GAME and OPTIONS screens (mode 4) and the bonus
 * minigame (mode 7); also from the title menu and the "Could not perform
 * autoload." message.  During the boot movies (mode 1), the real-time
 * intro, the logo and PRESS START (mode 0) it makes the game's main
 * function return, which is the Dreamcast's way back to its own menu: the
 * game calls syBtExit and STILLBLEED ends ("[hle] game requested BIOS
 * menu").  So the option is offered only in modes 2, 3, 4 and 7: those are
 * the runtime's mode 2 (ill_title_mode). */
#define TR_MODE  0x8C1A4FA8u   /* s16: 0 boot / title, 2 play, 3 intro story, 4 card UI / OPTIONS, 7 minigame */
#define TR_PHASE 0x8C1A5C30u   /* u32: the title's phase (3 PRESS START, 4 menu; stale after the title) */
/* the game mode (TR_MODE's 16 bits) as the runtime's mode word: 2 for the
 * modes the reset leaves (2, 3, 4, 7), every other value as it is (0 the
 * boot sequence or the title) */
uint32_t ill_title_mode(uint32_t mode);
/* the descriptor's title_words: ill_title_mode of TR_MODE, and TR_PHASE */
void ill_title_words(sh4_ctx *c, uint32_t *mode, uint32_t *phase);

/* ---- the menu sounds (ui_sound_game.c) ---- */
/* the descriptor's ui_sound_start: reads the game's own sounds on a thread
 * of their own */
void ill_ui_sound_start(void);
/* its parser (tests): installs what it finds in a SAMPLE.MLT read through
 * rd (0 = read len bytes at off into dst); returns how many of the six it
 * installed, the reason for the rest in why */
int ui_sound_game_load(int (*rd)(void *ctx, uint32_t off, uint32_t len, uint8_t *dst), void *ctx, uint32_t size, char *why,
                       size_t cap);

#ifdef __cplusplus
}
#endif
