/* Which game is running: see game.h. */
#include "dcrt_env.h"
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const sh4rt_game_def *g_running;   /* NULL until identified: the registry's before_detection */

const sh4rt_game_def *sh4rt_game(void) {
    if (g_running) return g_running;
    if (sh4rt_registry.before_detection) return sh4rt_registry.before_detection;
    return sh4rt_registry.games[0] ? sh4rt_registry.games[0] : &sh4rt_game_other;
}
const sh4rt_game_def *sh4rt_game_menus(void) {
    const sh4rt_game_def *g = sh4rt_game();
    return g == &sh4rt_game_other && sh4rt_registry.unknown_menus ? sh4rt_registry.unknown_menus : g;
}
void sh4rt_game_set(const sh4rt_game_def *g) { g_running = g; }
const sh4rt_game_def *sh4rt_game_find(const char *id) {
    for (const sh4rt_game_def *const *g = sh4rt_registry.games; *g; g++)
        if (!strcmp((*g)->id, id)) return *g;
    return strcmp(sh4rt_game_other.id, id) ? NULL : &sh4rt_game_other;
}

static int has_bytes(const uint8_t *p, size_t n, const char *s) {
    size_t k = strlen(s);
    for (size_t i = 0; i + k <= n; i++)
        if (p[i] == (uint8_t)s[0] && !memcmp(p + i, s, k)) return 1;
    return 0;
}

void sh4rt_game_identify(const uint8_t *boot, size_t size) {
    const char *env = dcrt_getenv("DCRT_GAME");
    const sh4rt_game_def *f = NULL;
    if (env && *env) {
        f = sh4rt_game_find(env);
    } else {
        for (const sh4rt_game_def *const *g = sh4rt_registry.games; *g && !f; g++)
            if (size == (*g)->boot_size && (!(*g)->boot_has || (boot && has_bytes(boot, size, (*g)->boot_has)))) f = *g;
    }
    g_running = f ? f : &sh4rt_game_other;
    /* with the build's version (a play-test log names the exact build) */
    extern const char dcrt_build_info[];
    extern const char *const sh4rt_build_flavor;
    fprintf(stderr, "[game] %s - %s %s (build: %s)\n", sh4rt_game_name(), game_text_get()->product, dcrt_build_info,
            sh4rt_build_flavor);
}

const char *sh4rt_game_name(void) { return sh4rt_game()->name; }
