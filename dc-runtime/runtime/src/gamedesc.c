/* The running game's descriptor (gamedesc.h), as the game registered it
 * (game.h sh4rt_registry), and a neutral one for an unknown boot file (the
 * hardware probe discs). */
#include "gamedesc.h"
#include "discdata.h"    /* DISCDATA_NAME */
#include "bugreport.h"   /* dcrt_version */
#include "game.h"
#include "savestate.h"

#include <string.h>

const game_desc_ops *game_ops(void) { return sh4rt_game()->ops; }
/* the menus' wordmark, toggles, assists and developer readouts: an unknown
 * boot file may show a registered game's (game.h unknown_menus; no screen of
 * the probe harness shows them) */
static const game_desc_ops *menu_ops(void) { return sh4rt_game_menus()->ops; }

const game_desc *game_desc_get(void) { return menu_ops()->desc; }
const game_text *game_text_get(void) { return game_ops()->text; }
/* the release's names: a game's own, else the neutral ones (gamedesc.h) */
static const char *name_or(const char *v, const char *def) { return v && *v ? v : def; }
const char *game_stub_exe(void) { return name_or(game_text_get()->stub_exe, "DCGame.exe"); }
const char *game_setup_exe(void) { return name_or(game_text_get()->setup_exe, "dcgame-setup.exe"); }
const char *game_data_name(void) { return name_or(game_text_get()->data_name, DISCDATA_NAME); }
const char *game_product(void) { return name_or(game_text_get()->product, "DCGame"); }
const char *game_zip_prefix(void) { return name_or(game_text_get()->zip_prefix, "DCGame"); }
const char *game_zip_dir(void) { return name_or(game_text_get()->zip_dir, "DCGame"); }
const char *game_ini_name(void) { return name_or(game_text_get()->ini_name, "dcgame.ini"); }
const char *game_pipelines_name(void) { return name_or(game_text_get()->pipelines_name, "dcgame_pipelines.bin"); }
const char *game_state_ext(void) { return name_or(game_text_get()->state_ext, ".dcstate"); }
const char *game_local_dir(void) { return name_or(game_text_get()->local_dir, "dcgame"); }
const char *game_window_class(void) { return name_or(game_text_get()->window_class, "DCGameWindow"); }
const char *game_update_repo(void) {
    const char *r = game_text_get()->update_repo;
    return r ? r : "";
}
int game_kbm_fights(void) { return !game_ops()->kbm && game_ops()->kbm_combat; }
const int *game_kbm_defaults(void) { return game_ops()->kbm ? game_ops()->kbm->defaults : game_kbm_fights() ? kbm_fight_bind : kbm_default_bind; }
const char *game_kbm_label(int action) { return (game_ops()->kbm ? game_ops()->kbm->labels : game_kbm_fights() ? kbm_fight_labels : kbm_action_labels)[action]; }
int game_kbm_layout_version(void) { return game_ops()->kbm ? game_ops()->kbm->layout_version : game_kbm_fights() ? KBM_LAYOUT_FIGHT : KBM_LAYOUT_SPACE; }
void game_area_name(sh4_ctx *c, char *out, size_t cap) { menu_ops()->area_name(c, out, cap); }
int game_quick_toggles(const game_toggle **out) { return menu_ops()->quick_toggles(out); }
int game_esc_for_game(void) { return menu_ops()->esc_for_game ? menu_ops()->esc_for_game() : 0; }
int game_has_esc_scenes(void) { return menu_ops()->esc_for_game != NULL; }
int game_pad_lb_game(void) { return game_ops()->pad_lb_game ? game_ops()->pad_lb_game() : 0; }
int game_pad_shoulder(int xb) { return game_ops()->pad_shoulder ? game_ops()->pad_shoulder(xb) : -1; }
int game_assists(const game_assist **out) {
    *out = NULL;
    return menu_ops()->assists ? menu_ops()->assists(out) : 0;
}
int game_assists_on(void) {
    const game_assist *a;
    int n = game_assists(&a), on = 0;
    for (int i = 0; i < n; i++) on += *a[i].value != 0;
    return on;
}

void game_cam_reset(void) {
    if (game_ops()->cam_reset) game_ops()->cam_reset();
}
void game_cam_recentre(void) {
    if (game_ops()->cam_recentre) game_ops()->cam_recentre();
}
int game_status_log_on(void) { return game_ops()->status_log_on ? game_ops()->status_log_on() : 0; }
void game_status_log_vblank(sh4_ctx *c, uint64_t vblank, uint64_t renders, char show) {
    if (game_ops()->status_log_vblank) game_ops()->status_log_vblank(c, vblank, renders, show);
}
const uint8_t *game_skip_glyph(int *w, int *h) { return game_ops()->skip_glyph ? game_ops()->skip_glyph(w, h) : NULL; }

/* The swap's fields are in every game's GDROM section (SS_LAYOUT 3), so the
 * state layout does not depend on the game: phase, disc (s32), the next
 * step's and the last frame's vblank (u64).  A game without one keeps what a
 * loaded state had (zeros otherwise) and saves it again. */
void game_disc_swap_state_io(struct ss_io *io) {
    if (game_ops()->disc_swap_state_io) {
        game_ops()->disc_swap_state_io(io);
        return;
    }
    static struct { int32_t phase, disc; uint64_t at, last; } k;
    SS_VAR(io, k.phase);
    SS_VAR(io, k.disc);
    SS_VAR(io, k.at);
    SS_VAR(io, k.last);
}

/* ---- an unknown game: the console's hardware model, no game features ---- */
static const game_text k_other_text = {
    "dc-runtime",   /* the build's name for a boot file it does not know (reports, the window) */
    NULL,
    "game's",
    "Quit?",
    "A PC recompilation of a Dreamcast game",
    "An unofficial fan project, provided as is, without warranty of any kind. Use it at your own risk.",
    {"As on the Dreamcast.", "Widescreen, sharp HUD, fast loading, save states (F5 / F9).", NULL},
    {"As on the Dreamcast.", "Widescreen fullscreen, sharp HUD, fast loading, save states (F5 / F9)."},
    "Calibrate once for your screen. Above 1.00 brightens the dark parts of the picture, below darkens them; white "
    "and black stay as they are. 1.00 shows the game's picture unchanged.",
    "Where the game's mix goes over full scale, the Dreamcast clips it hard. The limiter turns those peaks down "
    "smoothly instead (1.4 ms ahead).",
    "How a quick save or load says it worked. Icon: the game's own memory card save icon shows for a moment at the "
    "top of the picture, with an orange frame when saved and a purple frame when loaded. Text: a short message "
    "there instead (Quick saved 17:06:22). Off: nothing.",
    NULL,
    "",
    "",
    NULL,
    1,
    1,
    .update_repo = "",   /* never updated from inside */
};
static void other_area_name(sh4_ctx *c, char *out, size_t cap) {
    (void)c;
    if (cap) out[0] = 0;
}
static int other_toggles(const game_toggle **out) {
    *out = NULL;
    return 0;
}
extern const char dcrt_version[];
static const game_desc k_other_desc = {"", "", 0xECEAE6u, 0xECEAE6u, dcrt_version, 0u, 0u};
/* the console's model (probe discs 2-9), the TA independent of the aspect,
 * KYONB as the registers say; no hooks */
static const game_desc_ops k_other_ops = {
    .desc = &k_other_desc,
    .area_name = other_area_name,
    .quick_toggles = other_toggles,
    .text = &k_other_text,
    .hw = {.released_model = 0, .ta_follows_aspect = 0, .aica_oneshot_clears_kyonb = 0, .aica_released_model = 0},
};
const sh4rt_game_def sh4rt_game_other = {
    .id = "other", .name = "unknown game (no game-specific features)", .ops = &k_other_ops,
};
