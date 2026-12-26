/* The runtime's switches in the environment: DCRT_<NAME>.
 *
 * Until 2026-12 they were called ILLBLEED_<NAME>, and the installer's, the
 * updater's and the launchers' STILLBLEED_<NAME> (the first game's names).
 * Those still work: scripts, tests and launchers on players' PCs use them.
 * This file is the only place that knows them; everything else reads a switch
 * with dcrt_getenv("DCRT_<NAME>") (or dcrt_wgetenv) and sets one with
 * dcrt_setenv.
 *
 * The rule when both are set: the DCRT_ name wins, also when it is set to
 * nothing.  Between the old ones ILLBLEED_ comes first (no name exists with
 * both).
 *
 * A game's own modules use it too, for their own switches: the name may be
 * given with any of the prefixes, so an old getenv("ILLBLEED_X") only needs
 * dcrt_getenv in its place.  A name without one of them is read as it is.
 *
 * Header only by default: the installer and some tests compile single files.
 * The runtime's own libraries are compiled with DCRT_ENV_SHARED and use the
 * one copy in runtime/src/dcrt_env.c: a copy per file gave the game many
 * functions with one name, and ld.lld then places them by heap address, so
 * players' builds would differ from the official SHA-256. */
#ifndef DCRT_ENV_H
#define DCRT_ENV_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifndef DCRT_ENV_PREFIXES   /* (1 in test_env_noalias only: the control that must fail) */
#define DCRT_ENV_PREFIXES 3
#endif
#define DCRT_ENV_NAME_MAX 128
/* out of line, as getenv is: compiled into their callers they made functions
 * that run all the time larger (pvr_ta_write, holly_write) */
#ifdef DCRT_ENV_IMPL   /* (dcrt_env.c only) */
#define DCRT_ENV_FN __attribute__((noinline))
#define DCRT_ENV_REST
#else
#define DCRT_ENV_FN static __attribute__((noinline, unused))
#define DCRT_ENV_REST static inline
#endif

#if defined(DCRT_ENV_SHARED) || defined(DCRT_ENV_IMPL)
#ifdef __cplusplus
extern "C" {
#endif
const char *dcrt_env_rest(const char *name);
const char *dcrt_getenv(const char *name);
void dcrt_setenv(const char *name, const char *v);
#ifdef _WIN32
const wchar_t *dcrt_wgetenv(const wchar_t *name);
#endif
#ifdef __cplusplus
}
#endif
#endif

#if !defined(DCRT_ENV_SHARED) || defined(DCRT_ENV_IMPL)

/* the prefixes, the one that counts first */
static inline const char *dcrt_env_prefix(int i) {
    static const char *const p[3] = {"DCRT_", "ILLBLEED_", "STILLBLEED_"};
    return p[i];
}

/* the part after a known prefix ("WINDOW"; of "DCRT_WINDOW=0" also "WINDOW=0"), or NULL */
DCRT_ENV_REST const char *dcrt_env_rest(const char *name) {
    for (int i = 0; i < DCRT_ENV_PREFIXES; i++) {
        const size_t n = strlen(dcrt_env_prefix(i));
        if (!strncmp(name, dcrt_env_prefix(i), n)) return name + n;
    }
    return NULL;
}

/* the name with prefix i; 0: too long */
static inline int dcrt_env_name(char out[DCRT_ENV_NAME_MAX], int i, const char *rest) {
    const size_t p = strlen(dcrt_env_prefix(i)), n = strlen(rest) + 1;
    if (p + n > DCRT_ENV_NAME_MAX) return 0;
    memcpy(out, dcrt_env_prefix(i), p);
    memcpy(out + p, rest, n);
    return 1;
}

DCRT_ENV_FN const char *dcrt_getenv(const char *name) {
    const char *rest = dcrt_env_rest(name);
    if (!rest) return getenv(name);
    for (int i = 0; i < DCRT_ENV_PREFIXES; i++) {
        char k[DCRT_ENV_NAME_MAX];
        const char *v = dcrt_env_name(k, i, rest) ? getenv(k) : NULL;
        if (v) return v;
    }
    return NULL;
}

static inline void dcrt_env_put1(const char *name, const char *v) {   /* v NULL: unset */
#ifdef _WIN32
    _putenv_s(name, v ? v : "");
#else
    if (v) setenv(name, v, 1);
    else unsetenv(name);
#endif
}

/* set it for this process and its children; NULL or "": unset.  The old
 * names are taken away, so there is one value. */
DCRT_ENV_FN void dcrt_setenv(const char *name, const char *v) {
    const char *rest = dcrt_env_rest(name);
    if (v && !*v) v = NULL;
    if (!rest) { dcrt_env_put1(name, v); return; }
    for (int i = 0; i < DCRT_ENV_PREFIXES; i++) {
        char k[DCRT_ENV_NAME_MAX];
        if (dcrt_env_name(k, i, rest) && (i == 0 || getenv(k))) dcrt_env_put1(k, i == 0 ? v : NULL);
    }
}

#ifdef _WIN32
/* one "NAME=value" of a wide environment block is one of the runtime's switches
 * (the installer clears them before it starts the game) */
static inline int dcrt_env_is_switch_w(const wchar_t *e) {
    for (int i = 0; i < 2; i++) {   /* (not STILLBLEED_: a launcher's variables stay) */
        const char *p = dcrt_env_prefix(i);
        size_t n = 0;
        while (p[n] && (e[n] == (wchar_t)p[n] || e[n] == (wchar_t)(p[n] | 0x20))) n++;
        if (!p[n]) return 1;
    }
    return 0;
}

DCRT_ENV_FN const wchar_t *dcrt_wgetenv(const wchar_t *name) {
    char k8[DCRT_ENV_NAME_MAX], k[DCRT_ENV_NAME_MAX];
    size_t n = 0;
    while (name[n] && n + 1 < sizeof k8 && name[n] < 0x80) { k8[n] = (char)name[n]; n++; }
    k8[n] = 0;
    const char *rest = name[n] ? NULL : dcrt_env_rest(k8);
    if (!rest) return _wgetenv(name);
    for (int i = 0; i < DCRT_ENV_PREFIXES; i++) {
        wchar_t w[DCRT_ENV_NAME_MAX];
        if (!dcrt_env_name(k, i, rest)) continue;
        for (n = 0; (w[n] = (wchar_t)(unsigned char)k[n]) != 0; n++) {}
        const wchar_t *v = _wgetenv(w);
        if (v) return v;
    }
    return NULL;
}
#endif
#endif   /* the code */

#endif
