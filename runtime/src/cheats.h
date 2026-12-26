/* Illbleed's assists and guest-state reads (cheats.c; addresses in the
 * findings skill, illbleed.md).  The runtime reaches them through the
 * descriptor (game_illbleed.c: hook, safe_point, state_loaded); the free
 * camera, the spot hints, the status log and the developer menu read them
 * directly. */
#pragma once
#include "gamedesc.h"
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- what the developer tools show (statuslog.c, the developer menu's
 * Stats and Camera pages) ---- */
enum { GAME_NCHARS = 5 };
typedef struct {
    uint32_t flags;
    float life, life_max, gauge, gauge_max, pulse;
    float bleed;                        /* bleeding, cc/min (0 = not bleeding) */
} char_stats;
typedef struct {
    uint32_t stage_id;
    int cam_mode, character, in_scene, control;
    float px, py, pz;
    int monitor;                        /* Horror Monitor owned in this stage (-1 unknown) */
    char_stats ch[GAME_NCHARS];
} game_stats;

/* savestate.c safe point (entry of the per-frame function): cheats and run_full_tilt */
void cheats_safe_point(sh4_ctx *c);
/* one-hit kills: does an enemy entry (last HP seen prev, -1 none) at HP hp of
 * max start a new life to arm?  (unit-tested in test_cheats) */
int cheats_enemy_new_life(int prev, int hp, int max);
/* one-hit kills: is enemy obj (maximum max) left to the boss rule?  Only the
 * object the ENEMY bar points at (bar_obj, bar maximum bar_max) with the bar's
 * own maximum: a part of a multi-part boss is not (test_cheats) */
int cheats_boss_rule_owns(uint32_t obj, int max, uint32_t bar_obj, int32_t bar_max);
/* one-hit kills: an enemy's +0x24 flags at its hit update's entry (bit 3, the
 * animation's armour, cleared for an armed enemy alive at HP 1; test_cheats) */
uint32_t cheats_enemy_hit_flags(uint32_t flags, int armed, int alive, int hp);
/* one-hit kills: at the doll's on-hit handler (HP already lowered), set its
 * awake byte +0xA1 so the hit kills?  (armed, alive at HP 0, not yet awake;
 * test_cheats) */
int cheats_doll_wake(int armed, int alive, int hp, int awake);
/* max money: the value the money (s32 0x8C1A3964) is set to at the safe point,
 * the game's own maximum 99,999,999 while a stage is loaded and the value is
 * one the game could hold (0..maximum), else unchanged (test_cheats) */
int32_t cheats_money_target(int32_t money, int stage_loaded);
/* Horror Monitor assist: the count byte to store at the safe point (on: held
 * at 1 while a stage is loaded; off: a count of 1 the assist gave goes back
 * to 0 unless busy, the first-person view); *owned tracks whether the count
 * is the assist's (cheats.c; test_cheats) */
int cheats_monitor_count(int on, int stage_loaded, int count, int busy, int *owned);
void cheats_read(sh4_ctx *c, game_stats *s);
/* the player walks freely: host play options (free camera, full-tilt run,
 * spot hints, first-person invert) may act: the game ran the player task
 * this frame or the last and its event lock 0x8C1A41E8 is 0 (the game's own
 * test before it runs the player's state handler); off in cutscenes, menus,
 * the intro and loading */
int cheats_player_free(sh4_ctx *c);
/* oracle.c sh4rt_hook: the player task's per-frame entry; 1 if addr is it */
int cheats_hook(sh4_ctx *c, uint32_t addr);
/* savestate.c after a state load: reset host-side state that belongs to the
 * old timeline (player-free tracking, the one-hit kills' and the monitor's) */
void cheats_state_loaded(void);
const char *cheats_area_name(sh4_ctx *c);   /* current area, e.g. "HB00A" (static buffer) */
/* cheats_read on a cleared record (monitor -1 until read) */
static inline void cheats_stats(sh4_ctx *c, game_stats *s) {
    memset(s, 0, sizeof *s);
    s->monitor = -1;
    cheats_read(c, s);
}

#ifdef __cplusplus
}
#endif
