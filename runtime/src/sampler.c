/* Built-in sampling profiler for the emulation thread (host-side only, off by
 * default).  ILLBLEED_SAMPLE_PROF=<file> starts a thread that, every
 * ILLBLEED_SAMPLE_US microseconds (default 500), suspends the emulation
 * thread, records its instruction pointer and the return address one frame
 * up (RtlVirtualUnwind), and resumes it.  At exit the samples are symbolised
 * with dbghelp (build with /Z7 and link /DEBUG for names) and written as two
 * tables, by function and by (function <- caller), most samples first.
 * Needs no admin rights and no external profiler; the cost is ~2-5 us per
 * sample on the sampled thread. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#pragma comment(lib, "dbghelp.lib")

#define NSLOT (1u << 20)
typedef struct { uint64_t ip, ret; } sample_t;
static sample_t *g_s;
static volatile LONG g_n;
static HANDLE g_target;
static volatile int g_stop;
static const char *g_out;
static DWORD g_period_us = 500;

static DWORD WINAPI sampler_thread(LPVOID arg) {
    (void)arg;
    HANDLE timer = CreateWaitableTimerExW(NULL, NULL, 0x00000002 /* high resolution */, TIMER_ALL_ACCESS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    while (!g_stop && (uint32_t)g_n < NSLOT) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)g_period_us * 10;
        if (timer && SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) WaitForSingleObject(timer, INFINITE);
        else Sleep(1);
        if (SuspendThread(g_target) == (DWORD)-1) break;
        CONTEXT ctx;
        memset(&ctx, 0, sizeof ctx);
        ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        if (GetThreadContext(g_target, &ctx)) {
            sample_t s = {ctx.Rip, 0};
            /* the caller: an unwind caught mid fiber switch (or in code
             * without matching unwind data) can read a bad stack address,
             * which must not end the game; the sample then has no caller
             * (SEH: clang-cl / MSVC; other compilers unwind unguarded) */
#ifdef _MSC_VER
            __try {
#else
            {
#endif
                DWORD64 base;
                PRUNTIME_FUNCTION rf = RtlLookupFunctionEntry(ctx.Rip, &base, NULL);
                if (rf) {
                    PVOID hd;
                    DWORD64 ef;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, ctx.Rip, rf, &ctx, &hd, &ef, NULL);
                    s.ret = ctx.Rip;
                } else {   /* leaf function: the return address is at RSP */
                    s.ret = *(DWORD64 *)ctx.Rsp;
                }
#ifdef _MSC_VER
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                s.ret = 0;
            }
#else
            }
#endif
            g_s[g_n] = s;
            InterlockedIncrement(&g_n);
        }
        ResumeThread(g_target);
    }
    return 0;
}

typedef struct { char name[96]; uint64_t n; } agg_t;
static int cmp_agg(const void *a, const void *b) {
    uint64_t x = ((const agg_t *)a)->n, y = ((const agg_t *)b)->n;
    return x < y ? 1 : x > y ? -1 : 0;
}
static void symname(HANDLE p, uint64_t a, char *out, size_t n) {
    char buf[sizeof(SYMBOL_INFO) + 256];
    SYMBOL_INFO *si = (SYMBOL_INFO *)buf;
    memset(buf, 0, sizeof buf);
    si->SizeOfStruct = sizeof(SYMBOL_INFO);
    si->MaxNameLen = 255;
    DWORD64 d = 0;
    if (SymFromAddr(p, a, &d, si)) snprintf(out, n, "%s", si->Name);
    else snprintf(out, n, "0x%llx", (unsigned long long)a);
}
static int add(agg_t **t, int *nt, int *cap, const char *name) {
    for (int i = 0; i < *nt; i++)
        if (!strcmp((*t)[i].name, name)) { (*t)[i].n++; return i; }
    if (*nt == *cap) {
        *cap = *cap ? *cap * 2 : 4096;
        *t = (agg_t *)realloc(*t, (size_t)*cap * sizeof(agg_t));
    }
    snprintf((*t)[*nt].name, sizeof (*t)[*nt].name, "%s", name);
    (*t)[*nt].n = 1;
    return (*nt)++;
}
static void sampler_report(void) {
    if (!g_s) return;
    g_stop = 1;
    Sleep(5);
    LONG n = g_n;
    HANDLE p = GetCurrentProcess();
    /* ILLBLEED_SAMPLE_RAW=<file>: every sample's address as an RVA in the exe
     * (0 = elsewhere), one hex number per line, for line-level attribution
     * (llvm-symbolizer --obj=illbleed.exe at 0x140000000 + RVA) */
    const char *raw = getenv("ILLBLEED_SAMPLE_RAW");
    if (raw && raw[0]) {
        FILE *r = fopen(raw, "w");
        if (r) {
            uint64_t base = (uint64_t)(uintptr_t)GetModuleHandleW(NULL);
            IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(uintptr_t)(base + (uint64_t)((IMAGE_DOS_HEADER *)(uintptr_t)base)->e_lfanew);
            uint64_t size = nt->OptionalHeader.SizeOfImage;
            for (LONG i = 0; i < n; i++) {
                uint64_t ip = g_s[i].ip;
                fprintf(r, "%llx\n", (unsigned long long)(ip >= base && ip < base + size ? ip - base : 0));
            }
            fclose(r);
        }
    }
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(p, NULL, TRUE);
    agg_t *f = NULL, *fc = NULL;
    int nf = 0, cf = 0, nfc = 0, cfc = 0;
    for (LONG i = 0; i < n; i++) {
        char a[96], b[96], ab[200];
        symname(p, g_s[i].ip, a, sizeof a);
        add(&f, &nf, &cf, a);
        symname(p, g_s[i].ret, b, sizeof b);
        snprintf(ab, sizeof ab, "%.60s <- %.60s", a, b);
        add(&fc, &nfc, &cfc, ab);
    }
    qsort(f, (size_t)nf, sizeof *f, cmp_agg);
    qsort(fc, (size_t)nfc, sizeof *fc, cmp_agg);
    FILE *o = fopen(g_out, "w");
    if (o) {
        fprintf(o, "# %ld samples every %lu us of the emulation thread\n# by function\n", (long)n, (unsigned long)g_period_us);
        for (int i = 0; i < nf && i < 4000; i++)
            fprintf(o, "%8llu %6.2f%%  %s\n", (unsigned long long)f[i].n, 100.0 * (double)f[i].n / (double)n, f[i].name);
        fprintf(o, "# by function <- caller\n");
        for (int i = 0; i < nfc && i < 1000; i++)
            fprintf(o, "%8llu %6.2f%%  %s\n", (unsigned long long)fc[i].n, 100.0 * (double)fc[i].n / (double)n, fc[i].name);
        fclose(o);
        fprintf(stderr, "[sampler] %ld samples -> %s\n", (long)n, g_out);
    }
    SymCleanup(p);
}

/* called on the emulation thread */
void sampler_start(void) {
    g_out = getenv("ILLBLEED_SAMPLE_PROF");
    if (!g_out || !g_out[0]) return;
    const char *e = getenv("ILLBLEED_SAMPLE_US");
    if (e && atoi(e) >= 50) g_period_us = (DWORD)atoi(e);
    g_s = (sample_t *)malloc(NSLOT * sizeof *g_s);
    if (!g_s) return;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_target,
                    THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
    CreateThread(NULL, 0, sampler_thread, NULL, 0, NULL);
    atexit(sampler_report);
    fprintf(stderr, "[sampler] sampling the emulation thread every %lu us -> %s\n", (unsigned long)g_period_us, g_out);
}
/* drop what was sampled so far (e.g. the boot) */
void sampler_reset(void) { if (g_s) InterlockedExchange(&g_n, 0); }
#else
void sampler_start(void) {}
void sampler_reset(void) {}
#endif
