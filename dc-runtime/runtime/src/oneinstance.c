/* One copy of a game per settings file: see oneinstance.h. */
#include "oneinstance.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static HANDLE g_mutex, g_map;

/* the same file however it is spelled: full, lower case */
static uint64_t hash_path(uint64_t h, const char *path) {
    char full[2048];
    DWORD n = GetFullPathNameA(path, (DWORD)sizeof full, full, NULL);
    if (!n || n >= sizeof full) snprintf(full, sizeof full, "%s", path);
    CharLowerA(full);
    for (const char *p = full; *p; p++) h = (h ^ (uint8_t)*p) * 0x100000001B3ull;
    return (h ^ 0xFFu) * 0x100000001B3ull;
}

typedef struct { DWORD pid; HWND hwnd; } find_window;
static BOOL CALLBACK find_cb(HWND w, LPARAM p) {
    find_window *f = (find_window *)p;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != f->pid || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
    f->hwnd = w;
    return FALSE;
}

static void bring_to_front(void *hwnd) {
    HWND w = (HWND)hwnd;
    if (IsIconic(w)) ShowWindowAsync(w, SW_RESTORE);   /* Async: never waits for a copy that hangs */
    SetForegroundWindow(w);
}

static int take(DWORD ms) {
    DWORD r = WaitForSingleObject(g_mutex, ms);
    return r == WAIT_OBJECT_0 || r == WAIT_ABANDONED;   /* abandoned: its owner was ended */
}

int one_instance(const char *ini, const char *boot, unsigned wait_ms, void (*show)(void *hwnd)) {
    if (!ini || !*ini || g_mutex) return 1;
    uint64_t h = hash_path(hash_path(0xCBF29CE484222325ull, ini), boot ? boot : "");
    char mname[64], pname[64];
    snprintf(mname, sizeof mname, "Local\\dcrt-one-%016llx", (unsigned long long)h);
    snprintf(pname, sizeof pname, "Local\\dcrt-pid-%016llx", (unsigned long long)h);
    g_mutex = CreateMutexA(NULL, FALSE, mname);
    if (!g_mutex && GetLastError() == ERROR_ACCESS_DENIED)   /* the other one runs as administrator */
        g_mutex = OpenMutexA(SYNCHRONIZE, FALSE, mname);
    if (!g_mutex) return 1;   /* cannot tell: start */
    ULONGLONG t0 = GetTickCount64();
    int mine = take(0), shown = 0;
    while (!mine) {
        DWORD pid = 0;
        HANDLE m = OpenFileMappingA(FILE_MAP_READ, FALSE, pname);
        if (m) {
            const DWORD *p = (const DWORD *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, sizeof *p);
            if (p) { pid = *(volatile const DWORD *)p; UnmapViewOfFile(p); }
            CloseHandle(m);
        }
        find_window f = {pid, NULL};
        if (pid) EnumWindows(find_cb, (LPARAM)&f);
        if (f.hwnd) {
            (show ? show : bring_to_front)(f.hwnd);
            shown = 1;
            mine = take(1500);   /* its window may have been closing */
            break;
        }
        if (GetTickCount64() - t0 >= wait_ms) break;
        mine = take(100);
    }
    if (!mine) {
        CloseHandle(g_mutex);
        g_mutex = NULL;
        return shown ? 0 : -1;
    }
    g_map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(DWORD), pname);
    if (g_map) {
        DWORD *p = (DWORD *)MapViewOfFile(g_map, FILE_MAP_WRITE, 0, 0, sizeof *p);
        if (p) { *(volatile DWORD *)p = GetCurrentProcessId(); UnmapViewOfFile(p); }
    }
    return 1;   /* both stay open until the process ends */
}

void one_instance_release(void) {
    if (g_map) CloseHandle(g_map);
    if (g_mutex) { ReleaseMutex(g_mutex); CloseHandle(g_mutex); }
    g_map = g_mutex = NULL;
}
#else
int one_instance(const char *ini, const char *boot, unsigned wait_ms, void (*show)(void *hwnd)) {
    (void)ini; (void)boot; (void)wait_ms; (void)show;
    return 1;
}
void one_instance_release(void) {}
#endif
