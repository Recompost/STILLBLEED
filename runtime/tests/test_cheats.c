/* Illbleed's assists (cheats.c, cheats.h): the pure rules behind the one-hit
 * kills, the money and the Horror Monitor.  (In the runtime's test_settings
 * until the cheats left the runtime's headers.) */
#include "cheats.h"

#include <stdio.h>

static int g_fail, g_pass;

#define CHECK(cond) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)
#define CHECK_EQ(a, b) do { \
    long long a_ = (long long)(a), b_ = (long long)(b); \
    if (a_ == b_) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, a_, b_); } \
} while (0)

int main(void) {
    /* one-hit kills: which HP readings start a life to arm (cheats.c) */
    CHECK(cheats_enemy_new_life(-1, 30, 30));   /* first seen */
    CHECK(cheats_enemy_new_life(-1, 12, 30));
    CHECK(cheats_enemy_new_life(0, 30, 30));    /* seen dead, then a new enemy in the slot */
    CHECK(cheats_enemy_new_life(1, 30, 30));    /* armed, then back at full HP: a respawn */
    CHECK(cheats_enemy_new_life(20, 30, 30));
    CHECK(!cheats_enemy_new_life(1, 1, 30));    /* armed and unchanged */
    CHECK(!cheats_enemy_new_life(1, 12, 30));   /* raised, not to full: left alone */
    CHECK(!cheats_enemy_new_life(30, 30, 30));  /* full and unchanged */
    CHECK(!cheats_enemy_new_life(30, 20, 30));  /* a hit (handled as a hit, not a new life) */
    /* ... which object the boss rule takes, so the enemy rule leaves it alone */
    CHECK(cheats_boss_rule_owns(0x8CD25448u, 641, 0x8CD25448u, 641));    /* the Queen Worm: one object */
    CHECK(cheats_boss_rule_owns(0x8CD25848u, 241, 0x8CD25848u, 241));    /* Killerman */
    CHECK(!cheats_boss_rule_owns(0x8CD25848u, 22, 0x8CD25848u, 180));    /* a Toy Hunter ring: bar = sum of 8 */
    CHECK(!cheats_boss_rule_owns(0x8CD25A48u, 22, 0x8CD25848u, 180));    /* another ring */
    CHECK(!cheats_boss_rule_owns(0x8CD25848u, 30, 0x8CD25848u, -1));     /* no boss (bar -1) */
    CHECK(!cheats_boss_rule_owns(0x8CD25848u, 30, 0u, -1));
    /* ... and the armour bit (3) of +0x24 at the hit update's entry */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 1, 1) == 0x10);   /* armed, alive at HP 1: cleared */
    CHECK(cheats_enemy_hit_flags(0x10, 1, 1, 1) == 0x10);   /* not armoured: unchanged */
    CHECK(cheats_enemy_hit_flags(0x18, 0, 1, 1) == 0x18);   /* not armed by the assist */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 1, 0) == 0x18);   /* HP 0: dying, the game's own course */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 1, 5) == 0x18);   /* above 1 (raised by the game) */
    CHECK(cheats_enemy_hit_flags(0x18, 1, 0, 1) == 0x18);   /* dead */
    /* ... and the doll's wake-up hit (+0xA1 at its on-hit handler, HP already lowered) */
    CHECK(cheats_doll_wake(1, 1, 0, 0));     /* armed, the hit took it 1 -> 0, not awake: the hit kills */
    CHECK(!cheats_doll_wake(1, 1, 0, 1));    /* already awake: the game kills it itself */
    CHECK(!cheats_doll_wake(0, 1, 0, 0));    /* not armed by the assist (assist off: never called) */
    CHECK(!cheats_doll_wake(1, 1, 1, 0));    /* no damage reached HP (cannot happen here; left alone) */
    CHECK(!cheats_doll_wake(1, 0, 0, 0));    /* dead */

    /* the value held: the game's own maximum, only while a stage is loaded and
     * the money is one the game could hold (sub_8C055D08 clamps to 0..99,999,999) */
    CHECK_EQ(cheats_money_target(391320, 1), 99999999);
    CHECK_EQ(cheats_money_target(0, 1), 99999999);
    CHECK_EQ(cheats_money_target(99999649, 1), 99999999);   /* after a purchase */
    CHECK_EQ(cheats_money_target(99999999, 1), 99999999);   /* already there: no write */
    CHECK_EQ(cheats_money_target(391320, 0), 391320);       /* no stage loaded (title, menus) */
    CHECK_EQ(cheats_money_target(-5, 1), -5);               /* not a value the game holds */
    CHECK_EQ(cheats_money_target(100000000, 1), 100000000);

    /* ---- Horror Monitor assist: what turning it off takes back ---- */
    {
        int owned = 0;
        /* on, a stage loaded, no monitor: the assist gives it and owns it */
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(owned, 1);
        CHECK_EQ(cheats_monitor_count(1, 1, 1, 0, &owned), 1);   /* held: no write */
        CHECK_EQ(owned, 1);
        /* off in the monitor view: waits; then taken back */
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 1, &owned), 1);
        CHECK_EQ(owned, 1);
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 0, &owned), 0);
        CHECK_EQ(owned, 0);
        CHECK_EQ(cheats_monitor_count(0, 1, 0, 0, &owned), 0);   /* off afterwards: nothing */
        /* the game's own pick-up with the assist on (count 1 -> 2 under the raised
         * maximum): found, so turning off keeps it */
        owned = 0;
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(1, 1, 2, 0, &owned), 1);
        CHECK_EQ(owned, 0);
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 0, &owned), 1);
        /* found before the assist was switched on (count already 1): kept */
        owned = 0;
        CHECK_EQ(cheats_monitor_count(1, 1, 1, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(0, 1, 1, 0, &owned), 1);
        /* the game took it (attraction start, soft reset, new game): forgotten;
         * no stage loaded (title): nothing written */
        owned = 0;
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(1, 0, 0, 0, &owned), 0);
        CHECK_EQ(owned, 0);
        CHECK_EQ(cheats_monitor_count(1, 0, 1, 0, &owned), 1);
        /* given again in the next stage, then off at the title: taken back */
        CHECK_EQ(cheats_monitor_count(1, 1, 0, 0, &owned), 1);
        CHECK_EQ(cheats_monitor_count(0, 0, 1, 0, &owned), 0);
        /* off with a count the game changed (not 1): forgotten, never written */
        owned = 1;
        CHECK_EQ(cheats_monitor_count(0, 1, 2, 0, &owned), 2);
        CHECK_EQ(owned, 0);
    }
    printf("test_cheats: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
