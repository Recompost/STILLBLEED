/* A stand-in for dcgame-setup.exe in tests/updater/test_apply_update.py
 * and tests/setup/test_install_flow.py: "dcgame-setup --update --out
 * <game> ..." (or a first install, "--disc <image> --out <game> ...") writes
 * <game>\dcgame.exe (the text of DCRT_FAKESETUP_EXE) and
 * <game>\build.json (version DCRT_FAKESETUP_VERSION, exe_sha256
 * DCRT_FAKESETUP_SHA), as a real install step does, after a few
 * progress lines.
 * DCRT_FAKESETUP_MODE: ok (default), fail (exit 1 before installing,
 * like a failed build), or sha (installs, but build.json names another
 * SHA-256: the installed version then is not ready), or linger (installs,
 * leaving a copy of itself running for DCRT_FAKESETUP_LINGER_S
 * seconds (default 20) that holds this one's output pipe, as a process the
 * build or the game left behind would; its pid is printed as
 * "linger pid <n>").
 * DCRT_FAKESETUP_ARGS=<file>: its arguments, one per line (UTF-8),
 * appended there (what the stub passed it). */
#include "dcrt_env.h"
#include <windows.h>
#include <direct.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *env(const char *k, const char *d) {
    const char *v = dcrt_getenv(k);
    return v && *v ? v : d;
}

int wmain(int argc, wchar_t **argv) {   /* wide: install folders need not be ANSI */
    if (argc == 3 && !wcscmp(argv[1], L"--linger")) {   /* the copy left running */
        Sleep((DWORD)_wtoi(argv[2]) * 1000u);
        return 0;
    }
    {
        const wchar_t *al = dcrt_wgetenv(L"DCRT_FAKESETUP_ARGS");
        FILE *af = al && *al ? _wfopen(al, L"ab") : NULL;
        for (int i = 1; af && i < argc; i++) {
            char u[2048];
            WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, u, sizeof u, NULL, NULL);
            fprintf(af, "%s\n", u);
        }
        if (af) fclose(af);
    }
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
    const char *mode = env("DCRT_FAKESETUP_MODE", "ok");
    printf("progress 0.10 Checking the installed game data\n");
    printf("progress 0.50 Compiling\n");
    fflush(stdout);
    if (!strcmp(mode, "fail")) {
        printf("error: fake setup: the build failed\n");
        return 1;
    }
    _wmkdir(out);
    wchar_t p[2048];
    swprintf(p, 2048, L"%ls\\%hs", out, env("DCRT_FAKESETUP_GAME_EXE", "dcgame.exe"));
    FILE *f = _wfopen(p, L"wb");
    if (!f) return 1;
    fputs(env("DCRT_FAKESETUP_EXE", "new game"), f);
    fclose(f);
    swprintf(p, 2048, L"%ls\\build.json", out);
    f = _wfopen(p, L"wb");
    if (!f) return 1;
    fprintf(f, "{\"format\": 1, \"version\": \"%s\", \"exe_sha256\": \"%s\"}\n",
            env("DCRT_FAKESETUP_VERSION", "0.0.0"),
            !strcmp(mode, "sha") ? "0000000000000000000000000000000000000000000000000000000000000000"
                                 : env("DCRT_FAKESETUP_SHA", ""));
    fclose(f);
    if (!strcmp(mode, "linger")) {
        wchar_t self[MAX_PATH], cmd[MAX_PATH + 64], sys[MAX_PATH];
        GetModuleFileNameW(NULL, self, MAX_PATH);
        swprintf(cmd, MAX_PATH + 64, L"\"%ls\" --linger %hs", self, env("DCRT_FAKESETUP_LINGER_S", "20"));
        GetSystemDirectoryW(sys, MAX_PATH);   /* not the install folder: the test removes it */
        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof si);
        si.cb = sizeof si;
        /* bInheritHandles TRUE: it gets this process's stdout, the stub's pipe */
        if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, sys, &si, &pi)) return 1;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        printf("linger pid %lu\n", (unsigned long)pi.dwProcessId);
    }
    printf("progress 1.00 Done: DCGame is ready\n");
    return 0;
}
