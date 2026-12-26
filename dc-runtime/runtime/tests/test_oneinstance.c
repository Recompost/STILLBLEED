/* One copy per settings file (oneinstance.c): this program starts itself as
 * the first copy.  Its window is off every screen and never takes the focus. */
#include "oneinstance.h"

#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>

static int g_fail, g_pass;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int g_shown;
static DWORD g_shown_pid;
static void show(void *w) {
    g_shown++;
    GetWindowThreadProcessId((HWND)w, &g_shown_pid);
}

/* --hold <ini> <window 0/1> <ms>: the first copy */
static int hold(char **a) {
    if (one_instance(a[2], "boot.bin", 0, show) != 1) return 3;
    HWND w = atoi(a[3]) ? CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "STATIC", "one", WS_POPUP, -32000, -32000, 8, 8,
                                          NULL, NULL, NULL, NULL) : NULL;
    if (w) ShowWindow(w, SW_SHOWNOACTIVATE);
    printf("up\n");
    fflush(stdout);
    Sleep((DWORD)atoi(a[4]));
    return 0;
}
static PROCESS_INFORMATION start(const char *ini, int window, int ms) {
    char exe[1024], cmd[1400], c;
    HANDLE rd, wr;
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    PROCESS_INFORMATION pi;
    STARTUPINFOA si;
    memset(&pi, 0, sizeof pi);
    memset(&si, 0, sizeof si);
    GetModuleFileNameA(NULL, exe, sizeof exe);
    snprintf(cmd, sizeof cmd, "\"%s\" --hold %s %d %d", exe, ini, window, ms);
    CreatePipe(&rd, &wr, &sa, 0);
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = wr;
    CHECK(CreateProcessA(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi));
    CloseHandle(wr);
    DWORD n = 0;
    CHECK(ReadFile(rd, &c, 1, &n, NULL) && n == 1);   /* it holds the name */
    CloseHandle(rd);
    return pi;
}
static void stop(PROCESS_INFORMATION *p) {
    TerminateProcess(p->hProcess, 1);
    WaitForSingleObject(p->hProcess, 5000);
    CloseHandle(p->hThread);
    CloseHandle(p->hProcess);
}

int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "--hold")) return hold(argv);
    char full[1200], cwd[1024];
    CHECK(one_instance("", "boot.bin", 0, show) == 1 && one_instance(NULL, "boot.bin", 0, show) == 1);   /* no settings file */
    CHECK(one_instance("test_one.ini", "boot.bin", 0, show) == 1);   /* alone */
    one_instance_release();

    PROCESS_INFORMATION p = start("test_one.ini", 1, 60000);
    CHECK(one_instance("test_one.ini", "boot.bin", 5000, show) == 0);   /* the first one's window is shown */
    CHECK(g_shown == 1 && g_shown_pid == p.dwProcessId);
    GetCurrentDirectoryA(sizeof cwd, cwd);
    snprintf(full, sizeof full, "%s/./TEST_One.ini", cwd);
    CHECK(one_instance(full, "boot.bin", 5000, show) == 0 && g_shown == 2);   /* the same file, spelled another way */
    CHECK(one_instance("test_other.ini", "boot.bin", 0, show) == 1);   /* other settings: a game of its own */
    one_instance_release();
    CHECK(one_instance("test_one.ini", "other.bin", 0, show) == 1);   /* another game */
    one_instance_release();
    stop(&p);
    CHECK(one_instance("test_one.ini", "boot.bin", 0, show) == 1 && g_shown == 2);   /* the control: ended by force, it holds nothing */
    one_instance_release();

    p = start("test_one.ini", 0, 60000);   /* still starting, no window yet */
    CHECK(one_instance("test_one.ini", "boot.bin", 300, show) == -1 && g_shown == 2);
    stop(&p);
    p = start("test_one.ini", 0, 500);   /* ends while the second one waits: that one goes on */
    CHECK(one_instance("test_one.ini", "boot.bin", 10000, show) == 1 && g_shown == 2);
    one_instance_release();
    stop(&p);
    printf("test_oneinstance: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
#else
int main(void) {
    printf("test_oneinstance: Windows only\n");
    return 0;
}
#endif
