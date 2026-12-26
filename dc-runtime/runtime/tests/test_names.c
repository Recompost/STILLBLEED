/* The names each registered game gives its files (gamedesc.h game_text).  A
 * game left without one gets the runtime's neutral name, so its players'
 * settings, quick saves or pipeline cache would be left behind without a
 * word: every name must be the game's own.  The runtime's own build has no
 * game: there, the neutral names are checked. */
#include "gamedesc.h"
#include "game.h"

#include <stdio.h>
#include <string.h>

static int g_fail, g_pass;
#define CHECK(c, ...) do { if (c) g_pass++; else { g_fail++; fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } while (0)

static int file_ok(const char *s) { return s && *s && !strpbrk(s, "\\/:*?\"<>|"); }

int main(void) {
    int games = 0;
    for (const sh4rt_game_def *const *p = sh4rt_registry.games; *p; p++, games++) {
        const game_text *t = (*p)->ops->text;
        const struct { const char *what, *v; } n[] = {
            {"product", t->product}, {"stub_exe", t->stub_exe}, {"setup_exe", t->setup_exe}, {"data_name", t->data_name},
            {"zip_prefix", t->zip_prefix}, {"zip_dir", t->zip_dir}, {"ini_name", t->ini_name},
            {"pipelines_name", t->pipelines_name}, {"state_ext", t->state_ext}, {"local_dir", t->local_dir},
            {"window_class", t->window_class},
        };
        for (size_t i = 0; i < sizeof n / sizeof n[0]; i++)
            CHECK(file_ok(n[i].v), "%s: no usable %s in its descriptor (\"%s\")", (*p)->id, n[i].what, n[i].v ? n[i].v : "NULL");
        CHECK(t->update_repo != NULL, "%s: update_repo: owner/repo, or \"\" for none", (*p)->id);
        CHECK(t->state_ext && t->state_ext[0] == '.', "%s: state_ext starts with a dot", (*p)->id);
    }
    sh4rt_game_set(&sh4rt_game_other);   /* no names of its own */
    CHECK(!strcmp(game_ini_name(), "dcgame.ini") && !strcmp(game_state_ext(), ".dcstate") &&
              !strcmp(game_pipelines_name(), "dcgame_pipelines.bin") && !strcmp(game_local_dir(), "dcgame") &&
              !strcmp(game_data_name(), "dcgame.sbd") && !*game_update_repo(),
          "the neutral names");
    printf("test_names: %d game(s), %d passed, %d failed\n", games, g_pass, g_fail);
    return g_fail ? 1 : 0;
}
