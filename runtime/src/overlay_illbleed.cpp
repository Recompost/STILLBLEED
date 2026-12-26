/* Illbleed's own Settings rows (the runtime's overlay_internal.h
 * ov_game_rows): the camera, invert, movement and menu rows its modules act
 * on (freecam.c, ill_pad.c, cheats.c, minigame.c, menujump.c, mapzoom.c),
 * the spot hints (traprumble.c), and the developer menu's Stats page and
 * Camera rows. */
#include "overlay_internal.h"
#include "games.h"
#include "hostopt.h"
#include "cheats.h"
#include "illbleed.h"

#include <stdio.h>

static void illov_controls() {
    hostopt *o = &g_hostopt;
    ov_section("CAMERA");
    if (ov_opt_toggle("Right-stick camera", &o->freecam, "freecam",
                      "Turn the third-person camera with the right stick (and the mouse). L, or clicking the right stick in "
                      "(R3), re-centres it.",
                      "Original: off, the game's own camera as on the Dreamcast.") &&
        !o->freecam)
        freecam_reset();
    ov_opt_toggle("First-person free look", &o->cam1p_freelook, "cam1p_freelook",
                  "The game's first-person view (R) turns only 75 degrees each way and tilts 45. Free look: turn all the way "
                  "round, tilt up to 75 degrees, with the mouse or the right stick as well.",
                  "The Horror Monitor aims where you look.");
    ImGui::BeginDisabled(!o->freecam && !o->cam1p_freelook);
    ov_opt_slider("Stick camera sensitivity", &o->stick_cam_sens, 25, 300, 5, 100, "%.2fx", nullptr, "stick_camera_sensitivity",
                  "How fast the right stick turns and tilts the camera (and the first-person free look).",
                  "The mouse has its own sensitivity (Keyboard and mouse, below).");
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!o->freecam);
    ov_opt_slider("Re-centre after", &o->freecam_follow_delay, 0, 10, 1, 1, "%.0f s idle", "never", "freecam_follow_delay",
                  "After you turn the camera it stays where you put it. With a time set, the game's own camera takes over "
                  "again after the right stick has been idle that long.",
                  "L, or clicking the right stick in (R3), re-centres at any time.");
    ImGui::EndDisabled();
    ov_section("INVERT");
    static const char *const k_inv =
        "Not inverted: stick up looks up, right turns right. On the Dreamcast the first-person look is inverted up / down "
        "(Original keeps that).";
    ov_opt_toggle("Invert camera left / right", &o->cam3p_invert_x, "cam3p_invert_x",
                  "The right-stick camera in third person: pushing right turns left.", k_inv);
    ov_opt_toggle("Invert camera up / down", &o->cam3p_invert_y, "cam3p_invert_y",
                  "The right-stick camera in third person: pushing up looks down.", k_inv);
    ov_opt_toggle("Invert first-person left / right", &o->cam1p_invert_x, "cam1p_invert_x",
                  "The first-person view (R, then the stick): pushing right turns left.", k_inv);
    /* the game's own first-person up/down is inverted (stick up looks down):
     * the row shows what the player gets, so it is on when the game's stick
     * is NOT flipped (cam1p_invert_y = 0, as on the Dreamcast) */
    if (ov_opt_toggle_raw("Invert first-person up / down", !o->cam1p_invert_y, "cam1p_invert_y",
                          "The first-person view (R, then the stick): pushing up looks down, as on the Dreamcast.", k_inv)) {
        o->cam1p_invert_y = !o->cam1p_invert_y;
        ov_changed();
    }
    ov_section("MOVEMENT");
    ov_opt_toggle("Always run on full tilt", &o->run_full_tilt, "run_full_tilt",
                  "The game picks walk or run as the stick leaves the centre: a slow push walks until you let go. With this "
                  "on, pushing to full tilt during a walk breaks into a run.");
    ov_opt_toggle("Left stick in the bonus minigame", &o->minigame_stick_dpad, "minigame_stick_dpad",
                  "In the minigame you start after a clear (X + A on Options) the bird moves only with the D-pad: the left "
                  "stick and WASD do nothing in its play. With this on, they press the D-pad in that minigame (8 "
                  "directions); the D-pad still works.",
                  "Only in that minigame: the rest of the game, its menus and the map are unchanged. Off: the bird moves "
                  "with the D-pad and arrow keys only, as on the Dreamcast.");
    ov_section("MENUS");
    ov_opt_toggle("Bumpers jump between item list headings", &o->menu_heading_jump, "menu_heading_jump",
                  "In VISITOR STATUS > ITEM LIST, L / R (LB / RB, the keys for L and R) go to the previous / next heading: "
                  "RECOVERY, THE OTHERS, DOCUMENTS.",
                  "Off: they do nothing there, as on the Dreamcast.");
    ov_opt_toggle("Zoom the map", &o->map_zoom, "map_zoom",
                  "On the map, L / R (LT / LB, RT / RB, the keys for L and R) zoom out / in, as does the mouse wheel; both "
                  "triggers together go back to the game's own scale.",
                  "Off: they do nothing there, as on the Dreamcast.");
}

/* the Horror Monitor's spots (traprumble.c) */
static void illov_gameplay() {
    hostopt *o = &g_hostopt;
    ov_section("SPOT HINTS");
    static const char *const spots[2] = {"Off", "Subtle"};
    int sp = o->spot_hints == SPOT_SUBTLE ? 1 : 0;
    if (ov_opt_choice("Spot hints", &sp, spots, 2, "spot_hints",
                      "Subtle: a soft heartbeat in the controller near spots where the Horror Monitor can be used (after you "
                      "have picked it up). It stops once the monitor has marked the spot.",
                      "It only reads the game: nothing in the game changes.")) {
        o->spot_hints = sp ? SPOT_SUBTLE : SPOT_OFF;
        ov_changed();
    }
    traprumble_status ts;
    traprumble_get_status(&ts);
    char now[48];
    snprintf(now, sizeof now, "Now: %.0f%%", ts.intensity * 100.f);
    ImGui::BeginDisabled(o->spot_hints == SPOT_OFF);
    ov_opt_slider("Hint strength", &o->trap_strength, 0, 100, 5, 1, "%.0f%%", nullptr, "trap_strength",
                  "How strong the spot hint's heartbeat is (0: silent).", o->spot_hints != SPOT_OFF ? now : nullptr);
    ImGui::EndDisabled();
}

/* ---- the developer menu (Shift+F1) ---- */
static const char *cam_mode_name(int m) {
    static const char *const n[] = {"auto follow 1", "auto follow 2", "semi-auto follow 1", "semi-auto follow 2"};
    return m >= 0 && m < 4 ? n[m] : m == 4 ? "first-person look" : "forced by the game";
}

static void illov_dev_stats(sh4_ctx *c) {
    game_stats s;
    cheats_stats(c, &s);
    ImGui::SeparatorText("Game");
    ImGui::Text("Area %s  stage id 0x%08X  camera %d (%s)", cheats_area_name(c), s.stage_id, s.cam_mode,
                cam_mode_name(s.cam_mode));
    ImGui::Text("Character %d  scene %d  music %d  player free %d  position (%.1f, %.1f, %.1f)", s.character, s.in_scene,
                s.control, cheats_player_free(c), s.px, s.py, s.pz);
    if (s.monitor >= 0) ImGui::Text("Horror Monitor: %s", s.monitor ? "owned in this stage" : "not picked up");
    if (ImGui::BeginTable("chars", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("#");
        ImGui::TableSetupColumn("Life");
        ImGui::TableSetupColumn("Adrenaline");
        ImGui::TableSetupColumn("Pulse");
        ImGui::TableSetupColumn("Flags");
        ImGui::TableHeadersRow();
        for (int i = 0; i < GAME_NCHARS; i++) {
            const char_stats &ch = s.ch[i];
            ImGui::TableNextRow();
            if (i == s.character) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(70, 60, 20, 160));
            ImGui::TableNextColumn(); ImGui::Text("%d", i);
            ImGui::TableNextColumn(); ImGui::Text("%.0f / %.0f", ch.life, ch.life_max);
            ImGui::TableNextColumn(); ImGui::Text("%.0f / %.0f", ch.gauge, ch.gauge_max);
            ImGui::TableNextColumn(); ImGui::Text("%.1f", ch.pulse);
            ImGui::TableNextColumn(); ImGui::Text("%08X", ch.flags);
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("Assists (cheats) are in Settings > Assists.");
    traprumble_status ts;
    traprumble_get_status(&ts);
    ImGui::Text("Spot hint: %3.0f%%  motors %d/%d", ts.intensity * 100.f, ts.left, ts.right);
    ImGui::SameLine();
    if (ts.dist >= 0.f) ImGui::TextDisabled("(nearest monitor spot %.1f units, %d in range; %s)", ts.dist, ts.spots, ts.source ? ts.source : "");
    else ImGui::TextDisabled("(%s)", ts.source ? ts.source : "nothing near");
}

/* the Camera page after "When the follow resumes" */
static void illov_dev_camera(sh4_ctx *c) {
    freecam_status fs;
    freecam_get_status(&fs);
    ImGui::Text("Offset: yaw %+.0f deg, pitch %+.0f deg, distance x%.2f", fs.yaw * 57.29578f, fs.pitch * 57.29578f, fs.dist);
    ImGui::Text("State: %s", fs.active ? "moving the camera" : fs.why_off ? fs.why_off : "at the game's camera");
    if (ImGui::Button("Reset offset")) freecam_reset();
    ImGui::TextDisabled("Right stick: turn / tilt; hold the right stick in (RS) and push up/down: nearer/farther;\n"
                        "LT or an R3 click (right stick pressed and let go, not pushed) recentres. Inactive in the game's\n"
                        "forced camera modes and events.");
    game_stats s;
    cheats_stats(c, &s);
    ImGui::Text("Game camera mode: %d (%s); D-pad up/down changes it in play.", s.cam_mode, cam_mode_name(s.cam_mode));
    ImGui::TextDisabled("First-person invert flips the stick the game reads only while its first-person view\n"
                        "is on (camera mode 4) and the player is in control.");
}

const ov_game_rows ov_rows_illbleed = {   /* extern "C": games.h */
    nullptr, nullptr, illov_controls, illov_gameplay, nullptr,
    false,   /* the help beside the list when there is room */
    false,
    true,    /* no Console dither row */
    nullptr,
    false,
    illov_dev_stats,
    illov_dev_camera,
    true,    /* Settings' Assists page: its own list, with the Pulse limit's slider */
};
