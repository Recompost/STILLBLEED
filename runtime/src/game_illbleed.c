/* Illbleed's descriptor for the shared menus (gamedesc.h). */
#include "gamedesc.h"
#include "hostopt.h"
#include "bugreport.h"   /* stillbleed_version */

#include <stdio.h>
#include <string.h>

static const game_desc k_desc = {"STILL", "BLEED", 0xECEAE6u, 0xF26522u, stillbleed_version};
const game_desc *game_desc_get(void) { return &k_desc; }

/* The current area's stage-table name (cheats_area_name: "HZ00A", "HB01A"
 * ...; findings skill illbleed.md, "Park areas" and "Stage table") as words.
 * Only names the findings tie to a stage are used: the park's areas, and the
 * first attraction (HB, "The Homerun of Death"); the other attractions' own
 * names were never decoded, so they are just "Attraction".  Anything else
 * (menus, the finale's stages, no area) gives "": the list then shows only
 * the time. */
void game_area_name(sh4_ctx *c, char *out, size_t cap) {
    if (!cap) return;
    out[0] = 0;
    const char *n = cheats_area_name(c);
    if (!n || strlen(n) < 4) return;
    static const char *const park[8] = {"Park",          "Photo studio",     "Drug store",     "Visitor Bank",
                                        "Cinema Zone",   "Michael's Museum", "Emergency Room", "Cemetery"};
    const char *w = NULL;
    if (n[0] == 'H' && n[1] == 'Z' && n[2] == '0' && n[3] >= '0' && n[3] <= '7') w = park[n[3] - '0'];
    else if (n[0] == 'H' && n[1] == 'B') w = "The Homerun of Death";
    else if (n[0] == 'H' && (n[1] == 'C' || n[1] == 'S' || n[1] == 'T' || n[1] == 'K' || n[1] == 'M')) w = "Attraction";
    if (w) snprintf(out, cap, "%s", w);
}

static void freecam_changed(void) {
    if (!g_hostopt.freecam) freecam_reset();
}
static const game_toggle k_toggles[] = {
    {"Right-stick camera", &g_hostopt.freecam, 0, freecam_changed},
    {"First-person free look", &g_hostopt.cam1p_freelook, 0, NULL},
    {"Invert camera left / right", &g_hostopt.cam3p_invert_x, 0, NULL},
    {"Invert camera up / down", &g_hostopt.cam3p_invert_y, 0, NULL},
    {"Invert first-person left / right", &g_hostopt.cam1p_invert_x, 0, NULL},
    /* the game's own first-person up/down is inverted: the row shows what the
     * player gets (Settings > Controls does the same) */
    {"Invert first-person up / down", &g_hostopt.cam1p_invert_y, 1, NULL},
    {"Always run on full tilt", &g_hostopt.run_full_tilt, 0, NULL},
};
int game_quick_toggles(const game_toggle **out) {
    *out = k_toggles;
    return (int)(sizeof k_toggles / sizeof k_toggles[0]);
}
