/* Shared between overlay.cpp (UI, emulation thread), overlay_vk.cpp
 * (Vulkan drawing: presenter thread, or the emulation thread in the
 * headless test) and overlay_soft.cpp (software rasteriser). */
#ifndef OVERLAY_INTERNAL_H
#define OVERLAY_INTERNAL_H

#include "imgui.h"
#include <memory>
#include <vector>

/* a frame's draw data, deep-copied so another thread can draw it while the
 * next frame is being built */
struct OverlaySnap {
    ImDrawData dd;
    std::vector<ImDrawList *> lists;
    OverlaySnap() = default;
    OverlaySnap(const OverlaySnap &) = delete;
    OverlaySnap &operator=(const OverlaySnap &) = delete;
    ~OverlaySnap() {
        for (ImDrawList *l : lists) IM_DELETE(l);
    }
};
std::shared_ptr<OverlaySnap> overlay_snap_make(const ImDrawData *src);
std::shared_ptr<OverlaySnap> overlay_snap_latest();   /* NULL when nothing is to be drawn */

/* overlay.cpp: the context and its font atlas are built (the Vulkan backend
 * may be initialised against it) */
bool overlay_ctx_ready();

/* overlay_vk.cpp */
bool overlay_vk_ready();                              /* the presenter's backend has its font texture */
/* headless test: draw dd over rgba (W x H, RGBA8, R in the low byte) on the
 * GPU into out (same layout); false without Vulkan */
bool overlay_vk_offscreen(ImDrawData *dd, const uint32_t *rgba, int W, int H, uint32_t *out);

/* overlay_soft.cpp: draw dd over argb (W x H, 0xAARRGGBB) with the font
 * atlas (RGBA8, tw x th) */
void overlay_soft_draw(const ImDrawData *dd, uint32_t *argb, int W, int H, const unsigned char *atlas, int tw, int th);
/* the same into a premultiplied-alpha layer (the Direct3D 11 presenter's overlay_layer) */
void overlay_soft_draw_premul(const ImDrawData *dd, uint32_t *argb, int W, int H, const unsigned char *atlas, int tw, int th);

/* overlay_updates.cpp (the updater's UI, self-contained so any page layout
 * can place it; updater.h does the work) */
void draw_updates_section();        /* "Updates": the check, the release, download and install, the daily option */
void updates_vblank(bool quiet);    /* every windowed vblank: start-up work, notices as toasts (not while quiet) */
/* overlay.cpp, for it: an option changed (saved when Settings closes), and
 * closing the game as the window's close button does (settings saved) */
/* the Settings list's look, for it: a heading, an action row (true: chosen), an
 * On / Off row (true: flipped), text (OV_*), a progress bar with a line above */
enum { OV_MUTED, OV_TEXT, OV_GOOD, OV_WARN };
void ov_section(const char *name);
bool ov_button(const char *label, const char *value, const char *desc);
bool ov_toggle(const char *label, bool v, const char *key, const char *desc);
void ov_info(const char *text, int tone);
void ov_progress(float f, const char *text);
/* an action row with a second paragraph in the description panel; one of n
 * values (Left / Right; true: changed, the caller applies it) */
bool ov_button_note(const char *label, const char *value, const char *desc, const char *note);
bool ov_choice(const char *label, int *idx, const char *const *names, int n, const char *key, const char *desc,
               const char *note);
void overlay_option_changed();
/* an option that applies only at the next start was changed: says so now,
 * and closing Settings names every one still waiting (overlay.cpp) */
void overlay_restart_option(const char *label);
void overlay_close_game();

/* overlay_quickmenu.cpp: the quick menu (Back alone, Esc).  overlay.cpp opens
 * and closes it, pauses the game under it and draws the Quit / Title
 * questions over it; qm_draw draws it and acts on its rows. */
struct qm_look {   /* the Settings screen's faces and colours */
    ImFont *item, *small, *head, *title;
    ImU32 accent, panel, border, line, focus, raised, cap, text, text2, muted, dim;
};
struct qm_ctx {
    float u;          /* the layout unit: the window height / 720 (Settings' g_u) */
    bool focus;       /* the menu has just appeared */
    bool input;       /* keys and pad drive it (no question over it) */
    bool test;        /* a headless test: no animation */
    bool pad_hints;   /* the hints name the pad's buttons */
    bool title_ok;    /* Title screen is available now */
    bool focused;     /* the window has the focus (headless: yes): the menu sounds play only then */
    bool icon;        /* the game's VMU save icon is in the font atlas at icon_uv0..1 */
    ImVec2 icon_uv0, icon_uv1;
};
enum { QM_DO_NONE, QM_DO_CLOSE, QM_DO_SETTINGS, QM_DO_CONTROLS, QM_DO_TITLE, QM_DO_QUIT, QM_DO_LOADED };
void qm_reset(bool sync);          /* opening: Resume focused, columns shut, the quick saves read again */
void qm_shut();
int qm_draw(const qm_look &lk, const qm_ctx &cx);   /* one frame; a QM_DO_* for overlay.cpp */
bool qm_back();                    /* B / Esc: true when a column closed (the menu stays) */
void qm_saved(const char *msg, bool sync);   /* a quick save finished ("Quick saved hh:mm:ss") */
int qm_test(const char *act, const qm_ctx &cx);   /* click test: qm=<row>, qmload=<k>, qmassist=<k>, qmx, qmy, qmright, qmback, qmsel=, qmslide= */
void qm_test_view(int col, const char *focus);    /* screenshot test: 0 the list, 1 Quick load, 2 Camera / movement, 3 Assists */
int qm_test_col(void);                            /* the open column, numbered as qm_test_view's col */

/* overlay_saves.cpp (Settings > Saves: the memory cards; vmucards.h does the work) */
void draw_memory_cards_section();   /* the count, each card's files, back up / restore / delete */
void draw_saves_folder_button();    /* "Open saves folder" */

#endif
