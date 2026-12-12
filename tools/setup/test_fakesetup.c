/* A stand-in for stillbleed-setup.exe in tests/updater/test_apply_update.py
 * and tests/setup/test_install_flow.py: "stillbleed-setup --update --out
 * <game> ..." (or a first install, "--disc <image> --out <game> ...") writes
 * <game>\illbleed.exe (the text of STILLBLEED_FAKESETUP_EXE) and
 * <game>\build.json (version STILLBLEED_FAKESETUP_VERSION, exe_sha256
 * STILLBLEED_FAKESETUP_SHA), as a real install step does, after a few
 * progress lines.
 * STILLBLEED_FAKESETUP_MODE: ok (default), fail (exit 1 before installing,
 * like a failed build), or sha (installs, but build.json names another
 * SHA-256: the installed version then is not ready). */
#include <direct.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *env(const char *k, const char *d) {
    const char *v = getenv(k);
    return v && *v ? v : d;
}

int wmain(int argc, wchar_t **argv) {   /* wide: install folders need not be ANSI */
    const wchar_t *out = NULL, *disc = NULL;
    int update = 0;
    for (int i = 1; i < argc; i++) {
        if (!wcscmp(argv[i], L"--out") && i + 1 < argc) out = argv[++i];
        else if (!wcscmp(argv[i], L"--disc") && i + 1 < argc) disc = argv[++i];
        else if (!wcscmp(argv[i], L"--update")) update = 1;
    }
    if (!out || (!update && !disc)) {
        fprintf(stderr, "error: fake setup: --update --out <game> or --disc <image> --out <game> expected\n");
        return 1;
    }
    const char *mode = env("STILLBLEED_FAKESETUP_MODE", "ok");
    printf("progress 0.10 Checking the installed game data\n");
    printf("progress 0.50 Compiling\n");
    fflush(stdout);
    if (!strcmp(mode, "fail")) {
        printf("error: fake setup: the build failed\n");
        return 1;
    }
    _wmkdir(out);
    wchar_t p[2048];
    swprintf(p, 2048, L"%ls\\illbleed.exe", out);
    FILE *f = _wfopen(p, L"wb");
    if (!f) return 1;
    fputs(env("STILLBLEED_FAKESETUP_EXE", "new game"), f);
    fclose(f);
    swprintf(p, 2048, L"%ls\\build.json", out);
    f = _wfopen(p, L"wb");
    if (!f) return 1;
    fprintf(f, "{\"format\": 1, \"version\": \"%s\", \"exe_sha256\": \"%s\"}\n",
            env("STILLBLEED_FAKESETUP_VERSION", "0.0.0"),
            !strcmp(mode, "sha") ? "0000000000000000000000000000000000000000000000000000000000000000"
                                 : env("STILLBLEED_FAKESETUP_SHA", ""));
    fclose(f);
    printf("progress 1.00 Done: STILLBLEED is ready\n");
    return 0;
}
