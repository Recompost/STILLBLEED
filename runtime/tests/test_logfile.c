/* The session log's tee (logfile.c) with an original output that never
 * reads (review M7: a console stuck in a text selection, a launcher that
 * stopped reading its pipe).  The test runs itself as a child whose stderr
 * is a pipe nobody reads; the child writes far more than the pipe holds.
 * Before the fix the tee thread blocked on that pipe, the log file stopped
 * and every later fprintf(stderr) blocked: the child hung.  Now the child
 * must finish quickly and its log file must hold every line. */
#include "sh4rt.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINES 12000   /* ~1 MB: past the 64 KiB pipe and the console's 256 KiB queue */
#define LINE_FMT "[test] line %06d of the log, padded to be a little longer than usual\n"

static int child(void) {
    sh4rt_log_init();
    if (!sh4rt_log_path()) { fprintf(stdout, "child: no log file\n"); return 3; }
    ULONGLONG t0 = GetTickCount64();
    for (int i = 0; i < LINES; i++) fprintf(stderr, LINE_FMT, i);
    ULONGLONG t1 = GetTickCount64();
    sh4rt_log_flush();
    fprintf(stdout, "child: %d lines written in %llu ms, log flushed in %llu ms\n", LINES,
            (unsigned long long)(t1 - t0), (unsigned long long)(GetTickCount64() - t1));
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "child")) return child();

    char log[MAX_PATH + 64], tmp[MAX_PATH];
    GetTempPathA(sizeof tmp, tmp);
    snprintf(log, sizeof log, "%sstillbleed_test_logfile_%lu.txt", tmp, (unsigned long)GetCurrentProcessId());
    DeleteFileA(log);
    SetEnvironmentVariableA("ILLBLEED_LOG", log);

    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 4096)) { fprintf(stderr, "CreatePipe failed\n"); return 2; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);   /* the read end stays here, never read */

    char exe[MAX_PATH], cmd[MAX_PATH + 16];
    GetModuleFileNameA(NULL, exe, sizeof exe);
    snprintf(cmd, sizeof cmd, "\"%s\" child", exe);
    STARTUPINFOA si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = wr;
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(exe, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        fprintf(stderr, "CreateProcess failed (%lu)\n", GetLastError());
        return 2;
    }
    CloseHandle(wr);
    int fail = 0;
    DWORD r = WaitForSingleObject(pi.hProcess, 30000);
    if (r != WAIT_OBJECT_0) {
        fprintf(stderr, "FAIL: the child hangs writing to stderr (the stalled output blocks it)\n");
        TerminateProcess(pi.hProcess, 9);
        WaitForSingleObject(pi.hProcess, 5000);
        fail = 1;
    } else {
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        if (code != 0) { fprintf(stderr, "FAIL: child exit code %lu\n", code); fail = 1; }
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(rd);

    /* every line in the file, in order */
    FILE *f = fopen(log, "rb");
    if (!f) { fprintf(stderr, "FAIL: no log file %s\n", log); return 1; }
    char line[256], want[256];
    int next = 0, bad = 0;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "[test] ", 7)) continue;
        snprintf(want, sizeof want, LINE_FMT, next);
        if (strcmp(line, want)) { bad++; if (bad < 4) fprintf(stderr, "unexpected: %s", line); }
        next++;
    }
    fclose(f);
    DeleteFileA(log);
    char prev[MAX_PATH + 64];
    snprintf(prev, sizeof prev, "%sstillbleed_test_logfile_%lu.prev.txt", tmp, (unsigned long)GetCurrentProcessId());
    DeleteFileA(prev);
    if (next != LINES || bad) {
        fprintf(stderr, "FAIL: the log file has %d of %d lines (%d wrong)\n", next, LINES, bad);
        fail = 1;
    }
    printf("test_logfile: %s (%d lines in the file)\n", fail ? "FAILED" : "passed", next);
    return fail;
}
