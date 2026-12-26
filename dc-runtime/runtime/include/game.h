/* Which game the runtime is running (game.c), and how a game tells the
 * runtime about itself.
 *
 * The runtime names no game.  The game's build supplies one object,
 * sh4rt_registry: its game(s), each with an id, how its boot file is
 * recognised, its descriptor (gamedesc.h game_desc_ops) and its Settings rows
 * (overlay_internal.h ov_game_rows).  Shared code asks the descriptor of the
 * running game and never which game it is (docs/RUNTIME_SPLIT.md
 * "Registering a game").
 *
 * main.c identifies the boot file once, after loading it.  Until then, and in
 * unit tests, which never call main.c, the registry's before_detection runs
 * (by default its first game). */
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "gamedesc.h"

#ifdef __cplusplus
extern "C" {
#endif

struct ov_game_rows;   /* overlay_internal.h (C++) */

typedef struct {
    const char *id;             /* one word: $DCRT_GAME's value ("mygame"); never "other" */
    const char *name;           /* the [game] log line's name */
    /* the game's 1ST_READ.BIN: its length in bytes, and a text in it (NULL:
     * the length is enough) */
    uint32_t boot_size;
    const char *boot_has;
    const game_desc_ops *ops;   /* its descriptor */
    const struct ov_game_rows *rows;   /* its own Settings rows; NULL: none (or no overlay on this platform) */
} sh4rt_game_def;

/* supplied by the game's build (a new game: one entry), linked into sh4rt */
typedef struct {
    const sh4rt_game_def *const *games;   /* NULL-terminated, matched in this order */
    /* the game whose menus, assists and developer readouts an unknown boot
     * file shows; NULL: the neutral ones */
    const sh4rt_game_def *unknown_menus;
    /* the game before the boot file is identified, and in unit tests; NULL:
     * the first of games (&sh4rt_game_other: the neutral one) */
    const sh4rt_game_def *before_detection;
} sh4rt_game_registry;
extern const sh4rt_game_registry sh4rt_registry;

/* an unknown boot file (the probe discs): the console's hardware model and no
 * game feature (gamedesc.c); always there, not in the registry */
extern const sh4rt_game_def sh4rt_game_other;

const sh4rt_game_def *sh4rt_game(void);        /* the running game, never NULL */
const sh4rt_game_def *sh4rt_game_menus(void);  /* ... or, unknown, the registry's unknown_menus */
const sh4rt_game_def *sh4rt_game_find(const char *id);   /* a registered game (or "other"); NULL: none */
void sh4rt_game_set(const sh4rt_game_def *g);  /* NULL: the one before detection again (tests) */

/* identify the game from the loaded boot file (its bytes at 0x8C010000);
 * $DCRT_GAME=<id> overrides, any other value is "other" */
void sh4rt_game_identify(const uint8_t *boot, size_t size);
const char *sh4rt_game_name(void);

#ifdef __cplusplus
}
#endif
