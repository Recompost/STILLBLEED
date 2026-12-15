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

/* The assists, in the order of Settings' Assists page (overlay.cpp
 * page_s_access, which has the full descriptions; cheats.c acts on the
 * options).  The Pulse limit's own limit (cheat_pulse_cap) is set in Settings
 * only.  Infinite adrenaline and Free Horror Monitor use are left out while
 * the game's value for them is not known (Settings greys them then). */
static const game_assist k_assists[] = {
    {"Invincibility", "cheat_invincible", "Your life stays at its maximum.", "On: your life stays full.",
     &g_hostopt.cheat_invincible, 0},
    {"No bleeding", "cheat_no_bleed", "Injuries never start the bleeding that drains your life until it is treated.",
     "On: injuries never start bleeding.", &g_hostopt.cheat_no_bleed, 0},
    {"One-hit kills", "cheat_one_hit_kill",
     "Any hit that does damage defeats an enemy. Bosses made of several parts need each part hit once. Hits the game "
     "blocks (armour, stagger) still don't count. Damage to you is unchanged.",
     "On: one hit defeats an enemy.", &g_hostopt.cheat_one_hit_kill, 0},
    {"Infinite adrenaline", "cheat_adrenaline", "The adrenaline gauge stays full.", "On: the adrenaline gauge stays full.",
     &g_hostopt.cheat_adrenaline, 0},
    {"Pulse limit", "cheat_pulse", "Your pulse never rises above the limit set below, so a racing heart cannot kill you.",
     "On: your pulse stays below its limit.", &g_hostopt.cheat_pulse, 0},
    {"Free Horror Monitor use", "cheat_monitor",
     "You carry the Horror Monitor in every stage, also before the graveyard and after an attraction takes it away: R "
     "then A opens its view. Its pick-ups still work. Turning it off keeps a monitor you found yourself.",
     "On: you always carry the Horror Monitor.", &g_hostopt.cheat_monitor, 0},
    {"Max money", "cheat_money",
     "Your money stays at $99,999,999, the most the game allows: buy anything in the shops. It is kept topped up while "
     "on; switching it off leaves what you have.",
     "On: your money stays at $99,999,999.", &g_hostopt.cheat_money, 0},
};
enum { N_ASSISTS = (int)(sizeof k_assists / sizeof k_assists[0]) };
int game_assists(const game_assist **out) {
    static game_assist avail[N_ASSISTS];
    int n = 0;
    for (int i = 0; i < N_ASSISTS; i++) {
        const int *v = k_assists[i].value;
        if ((v == &g_hostopt.cheat_adrenaline && !g_cheats_adrenaline_known) ||
            (v == &g_hostopt.cheat_monitor && !g_cheats_monitor_known))
            continue;
        avail[n++] = k_assists[i];
    }
    *out = avail;
    return n;
}
int game_assists_on(void) {
    const game_assist *a;
    int n = game_assists(&a), on = 0;
    for (int i = 0; i < n; i++) on += *a[i].value != 0;
    return on;
}
