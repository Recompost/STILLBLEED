/* Illbleed's pad and keyboard rules (illbleed.h): the first-person invert,
 * the keyboard's fight test, and the title state for Settings' Title
 * screen. */
#include "illbleed.h"
#include "cheats.h"     /* cheats_player_free */
#include "hostopt.h"
#include "sh4.h"

/* First-person look inversion.  The R trigger puts Illbleed in its
 * first-person view: camera mode byte 0x8C1A397A becomes 4 (a mode the game
 * forces; the D-pad cannot select it) and the player state 0x8C168220 becomes
 * 7; the analog stick (PDS_PERIPHERAL x1/y1) then turns and tilts the view.
 * The stick bytes the game reads are flipped here only while mode 4 is on and
 * the player is in control, so the guest sees ordinary pad data and nothing
 * changes when the options are off. */
#define CAM_MODE_1P   4
#define CAM_MODE_ADDR 0x8C1A397Au

static uint8_t flip_axis(uint8_t v) { return v == 0 ? 0xFF : (uint8_t)(256 - v); }   /* mirror about 0x80 */

void ill_stick_filter(sh4_ctx *c, uint8_t *joyx, uint8_t *joyy) {
    if (!g_hostopt.cam1p_invert_x && !g_hostopt.cam1p_invert_y) return;
    if (!c || c->ram[SH4_RAM_OFF(CAM_MODE_ADDR)] != CAM_MODE_1P) return;
    if (!cheats_player_free(c)) return;
    if (g_hostopt.cam1p_invert_x) *joyx = flip_axis(*joyx);
    if (g_hostopt.cam1p_invert_y) *joyy = flip_axis(*joyy);
}

int kbm_combat_from(uint32_t mode, uint32_t lock) { return mode == 5 && lock == 0; }

/* The modes where the reset was seen to take the game back to the title
 * (findings: play with its pause screens and map, the intro story, the card
 * and OPTIONS screens, the minigame): the runtime's mode 2.  Mode 0 is the
 * boot sequence and the title itself, mode 1 the boot movies: there the
 * combination makes the game's main function return, which on the
 * Dreamcast is the way back to the console's own menu, and here ends
 * STILLBLEED.  Never pressed there; nor in a mode never seen (no guess):
 * those pass as they are, and the runtime presses only in mode 2. */
uint32_t ill_title_mode(uint32_t mode) {
    mode &= 0xFFFFu;
    return mode == 2 || mode == 3 || mode == 4 || mode == 7 ? 2u : mode;
}

void ill_title_words(sh4_ctx *c, uint32_t *mode, uint32_t *phase) {
    *mode = ill_title_mode(sh4_read16(c, TR_MODE));
    *phase = sh4_read32(c, TR_PHASE);
}
