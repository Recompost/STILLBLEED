/* dcrt_env.h: the runtime's switches under their new names (DCRT_X) and the
 * old ones (ILLBLEED_X, STILLBLEED_X), and what counts when both are set.
 * Built a second time without the aliases (test_env_noalias), where it must
 * fail: that is what shows this test can see a lost alias. */
#include "dcrt_env.h"

#include <stdio.h>

static int g_fail, g_pass;
#define CHECK(cond) do { \
    if (cond) g_pass++; \
    else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void put(const char *k, const char *v) { dcrt_env_put1(k, v); }   /* that very name */
static int is(const char *name, const char *want) {
    const char *v = dcrt_getenv(name);
    return want ? v && !strcmp(v, want) : !v;
}
static int same(const char *a, const char *b) { return a && !strcmp(a, b); }   /* NULL in the control build */
static void clear(void) {
    put("DCRT_T_X", NULL);
    put("ILLBLEED_T_X", NULL);
    put("STILLBLEED_T_X", NULL);
}

int main(void) {
    clear();
    CHECK(is("DCRT_T_X", NULL));
    /* each name alone */
    put("DCRT_T_X", "new");
    CHECK(is("DCRT_T_X", "new"));
    clear();
    put("ILLBLEED_T_X", "old");
    CHECK(is("DCRT_T_X", "old"));
    clear();
    put("STILLBLEED_T_X", "old2");
    CHECK(is("DCRT_T_X", "old2"));
    /* both: the new one wins, whichever was set first */
    put("ILLBLEED_T_X", "old");
    CHECK(is("DCRT_T_X", "old"));
    put("DCRT_T_X", "new");
    CHECK(is("DCRT_T_X", "new"));
    /* a game's module that still asks by an old name: the same rule */
    CHECK(is("ILLBLEED_T_X", "new"));
    CHECK(is("STILLBLEED_T_X", "new"));
    clear();
    put("DCRT_T_X", "new");
    CHECK(is("ILLBLEED_T_X", "new"));
    /* set by the program: one value, the old names gone; and unset */
    put("ILLBLEED_T_X", "old");
    put("STILLBLEED_T_X", "old2");
    dcrt_setenv("DCRT_T_X", "ours");
    CHECK(is("DCRT_T_X", "ours"));
    CHECK(!getenv("ILLBLEED_T_X") && !getenv("STILLBLEED_T_X"));
    put("ILLBLEED_T_X", "old");
    dcrt_setenv("DCRT_T_X", "");
    CHECK(is("DCRT_T_X", NULL));
    /* a name that is none of ours is read as it is, and only that one */
    put("T_X", "plain");
    CHECK(is("T_X", "plain") && is("DCRT_T_X", NULL));
    put("T_X", NULL);
    /* the part after the prefix, also of a whole NAME=value line */
    CHECK(same(dcrt_env_rest("DCRT_A=1"), "A=1") && same(dcrt_env_rest("ILLBLEED_A"), "A") && !dcrt_env_rest("PATH=x"));
    /* longer than any name: not found, no overrun */
    {
        char k[400];
        memset(k, 'X', sizeof k);
        memcpy(k, "DCRT_", 5);
        k[sizeof k - 1] = 0;
        CHECK(!dcrt_getenv(k));
    }
#ifdef _WIN32
    {
        const wchar_t *w;
        clear();
        _putenv_s("STILLBLEED_T_X", "wide");
        w = dcrt_wgetenv(L"DCRT_T_X");
        CHECK(w && !wcscmp(w, L"wide"));
        _putenv_s("DCRT_T_X", "w2");
        w = dcrt_wgetenv(L"DCRT_T_X");
        CHECK(w && !wcscmp(w, L"w2"));
        w = dcrt_wgetenv(L"PATH");
        CHECK(w && _wgetenv(L"PATH") && !wcscmp(w, _wgetenv(L"PATH")));
        CHECK(dcrt_env_is_switch_w(L"DCRT_A=1") && dcrt_env_is_switch_w(L"ILLBLEED_A=1") &&
              dcrt_env_is_switch_w(L"Dcrt_A=1") && !dcrt_env_is_switch_w(L"STILLBLEED_LAUNCHER=x") &&
              !dcrt_env_is_switch_w(L"DCRTX=1") && !dcrt_env_is_switch_w(L"PATH=x"));
    }
#endif
    clear();
    printf("test_env: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
