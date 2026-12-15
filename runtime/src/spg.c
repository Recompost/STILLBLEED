/* PowerVR2 (CLX2) display timing (SPG) and the few PVR registers the boot
 * path needs to read back.
 *
 * Timing is derived from the registers as the game programs them:
 *   SPG_LOAD     0x005F80D8  vcount [25:16] (lines - 1), hcount [9:0] (pixels - 1)
 *   SPG_CONTROL  0x005F80D0  interlace [4]
 *   FB_R_CTRL    0x005F8044  vclk_div [23]: 1 = 27 MHz pixel clock (VGA), 0 = 13.5 MHz
 *   SPG_VBLANK_INT 0x005F80CC vblank-in line [9:0], vblank-out line [25:16]
 *   SPG_HBLANK_INT 0x005F80C8 line_comp_val [9:0], mode [13:12], hblank_in_interrupt [25:16]
 *   SPG_VBLANK   0x005F80DC  vbstart [9:0], vbend [25:16]  (SPG_STATUS.vsync)
 *   SPG_HBLANK   0x005F80D4  hbstart [9:0], hbend [25:16]  (SPG_STATUS.hblank)
 * line period = (hcount + 1) / pixel clock, halved when interlaced (the line
 * counter then counts half-lines, 525 per field), field = (vcount + 1) lines.
 * NTSC 480i and VGA both come out at 59.94 fields/s.  The pixel clock is its
 * own crystal (hardware: VGA 59.9383 Hz by the AICA RTC, nominal 59.9401),
 * not the SH-4's, so a line is not a whole number of CPU cycles: the field
 * is lines x (hcount + 1) pixel clocks converted to CPU cycles once
 * (rounded; VGA at 199.49 MHz: 3,328,230 cycles, 59.9401 Hz), and line L of a field
 * starts ceil(L x field / lines) cycles into it.  (Until v0.6.0 a line was
 * rounded to whole cycles: 6356 x 525 at 200 MHz = 59.9358 Hz.)
 *
 * SPG_STATUS 0x005F810C: scanline [9:0], fieldnum [10], blank [11],
 * hsync [12], vsync [13], computed from c->cycles.
 *
 * Interrupts (SB_ISTNRM): bit 3 at the vblank-in line, bit 4 at the
 * vblank-out line, bit 5 per SPG_HBLANK_INT mode (0: at line_comp_val,
 * 1: every line_comp_val lines, 2: every line).  Writing STARTRENDER
 * (0x005F8014) renders the TA's list into VRAM (pvr_display.c) and raises
 * render-done (bits 0-2) a little later.  Each vblank-in scans out the
 * framebuffer to the window (pvr_vblank).
 *
 * Host pacing: at each vblank-in the host sleeps until real time catches up
 * with guest time, so the guest runs at 59.94 Hz.  ILLBLEED_FAST=1 disables.
 */
#include "sh4.h"
#include "sh4rt.h"
#include "pvr.h"
#include "aica.h"
#include "hostopt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <timeapi.h>
#include <intrin.h>
#pragma comment(lib, "winmm.lib")
#endif

#define PVR_ID          0x005F8000u
#define PVR_REVISION    0x005F8004u
#define PVR_STARTRENDER 0x005F8014u
#define FB_R_CTRL       0x005F8044u
#define SPG_HBLANK_INT  0x005F80C8u
#define SPG_VBLANK_INT  0x005F80CCu
#define SPG_CONTROL     0x005F80D0u
#define SPG_HBLANK      0x005F80D4u
#define SPG_LOAD        0x005F80D8u
#define SPG_VBLANK      0x005F80DCu
#define SPG_STATUS      0x005F810Cu
#define TA_ISP_BASE     0x005F8128u
#define TA_NEXT_OPB     0x005F8134u
#define TA_ITP_CURRENT  0x005F8138u
#define TA_LIST_INIT    0x005F8144u
#define TA_NEXT_OPB_INIT 0x005F8164u

#define CPU_HZ ((double)sh4rt_cpu_hz)   /* the SH-4 clock (sh4rt.h) */
/* render-done ~2.3 ms after STARTRENDER (the figure another Illbleed port
 * found to work; real time depends on the scene) */
#define RENDER_DONE_DELAY (4096u + 450000u)

/* timing state */
static uint64_t g_origin;      /* cycle at which field g_field0 line 0 began */
static uint64_t g_field0;
static uint64_t g_line_cyc;    /* g_frame_cyc / g_lines (rounded down; informational) */
static uint64_t g_frame_cyc;   /* CPU cycles per field */
static uint32_t g_lines, g_hcount;
static int g_interlace;

static int g_ev_spg, g_ev_render;
static uint64_t g_ev_spg_when;

/* stats / pacing */
static uint64_t g_vblanks, g_renders;
static int g_fast;
#ifdef _WIN32
static LARGE_INTEGER g_qpf, g_pace_t0;
static double g_pace_due;      /* seconds after g_pace_t0 the last vblank was due */
static int g_rebase_next;      /* a state was loaded: restart the schedule at the next vblank */
static int g_pace_sleep;       /* ILLBLEED_PACE_SLEEP=1: wait with Sleep(ms) as before */
static LARGE_INTEGER g_stat_t0;
static uint64_t g_stat_v0, g_stat_cyc0;
#endif

static uint32_t reg(uint32_t a, uint32_t def) {
    uint32_t v = sh4rt_reg_get(a);
    return v ? v : def;
}

static uint32_t vblank_in_line(void)  { return reg(SPG_VBLANK_INT, 0x01500104u) & 0x3FFu; }
static uint32_t vblank_out_line(void) { return (reg(SPG_VBLANK_INT, 0x01500104u) >> 16) & 0x3FFu; }

static uint64_t field_of(uint64_t t) {
    return t < g_origin ? g_field0 : g_field0 + (t - g_origin) / g_frame_cyc;
}
/* cycles from the start of a field to the start of line L (0..g_lines;
 * line g_lines is the next field's line 0) */
static uint64_t line_off(uint32_t L) {
    return ((uint64_t)L * g_frame_cyc + g_lines - 1) / g_lines;
}
/* the line containing offset off (< g_frame_cyc) of a field: the largest L
 * with line_off(L) <= off */
static uint32_t line_at(uint64_t off) {
    return (uint32_t)(off * g_lines / g_frame_cyc);
}
static uint64_t field_start(uint64_t t) {
    return t < g_origin ? g_origin : g_origin + ((t - g_origin) / g_frame_cyc) * g_frame_cyc;
}
static uint32_t line_of(uint64_t t) {
    if (t < g_origin) return 0;
    return line_at((t - g_origin) % g_frame_cyc);
}

/* first time strictly after t at which line L begins */
static uint64_t next_line_start(uint64_t t, uint32_t L) {
    if (L >= g_lines) return UINT64_MAX;
    uint64_t s = field_start(t) + line_off(L);
    while (s <= t) s += g_frame_cyc;
    return s;
}

static uint64_t next_hblank_event(uint64_t t) {
    uint32_t hi = reg(SPG_HBLANK_INT, 0x031D0000u);
    uint32_t mode = (hi >> 12) & 3u, comp = hi & 0x3FFu;
    if (mode == 0) return next_line_start(t, comp);
    if (mode == 2 || (mode == 1 && comp <= 1))   /* the next line's start (lines tile the field exactly) */
        return field_start(t) + line_off(line_of(t) + 1);
    if (mode == 1) {
        uint64_t best = UINT64_MAX;
        for (uint32_t L = 0; L < g_lines; L += comp) {
            uint64_t s = next_line_start(t, L);
            if (s < best) best = s;
        }
        return best;
    }
    return UINT64_MAX;
}

static void spg_schedule(sh4_ctx *c, uint64_t after) {
    uint64_t n = next_line_start(after, vblank_in_line());
    uint64_t m = next_line_start(after, vblank_out_line());
    if (m < n) n = m;
    m = next_line_start(after, 0);          /* field boundary (stats, field number) */
    if (m < n) n = m;
    m = next_hblank_event(after);
    if (m < n) n = m;
    g_ev_spg_when = n;
    sh4rt_event_schedule(c, g_ev_spg, n);
}

static void spg_recompute(sh4_ctx *c) {
    uint32_t load = reg(SPG_LOAD, 0x01060359u);
    uint32_t vcount = (load >> 16) & 0x3FFu, hcount = load & 0x3FFu;
    int interlace = (sh4rt_reg_get(SPG_CONTROL) >> 4) & 1;
    /* pixel clocks per field, and the pixel clock (x2 interlaced: half-lines) */
    uint64_t pixhz = (((sh4rt_reg_get(FB_R_CTRL) >> 23) & 1) ? 27000000u : 13500000u) * (interlace ? 2u : 1u);
    uint32_t lines = vcount + 1;
    if (lines < 2) lines = 2;
    uint64_t frame = (sh4rt_cpu_hz * (hcount + 1) * lines + pixhz / 2) / pixhz;
    if (frame < (uint64_t)lines * 100u) frame = (uint64_t)lines * 100u;
    if (frame == g_frame_cyc && lines == g_lines && hcount == g_hcount && interlace == g_interlace) return;

    /* keep the current field and line across the change */
    uint64_t f = g_frame_cyc ? field_of(c->cycles) : 0;
    uint32_t line = g_frame_cyc ? line_of(c->cycles) : 0;
    if (line >= lines) line = lines - 1;
    g_lines = lines;
    g_hcount = hcount;
    g_interlace = interlace;
    g_frame_cyc = frame;
    g_line_cyc = frame / lines;
    g_origin = c->cycles - line_off(line);
    g_field0 = f;
    fprintf(stderr, "[spg] timing: %u lines, %llu cycles a field%s at %.6f MHz -> %.4f Hz (SPG_LOAD=0x%08X)\n",
            lines, (unsigned long long)frame, interlace ? " (interlaced)" : "", CPU_HZ / 1e6,
            CPU_HZ / (double)g_frame_cyc, load);
    sh4rt_event_cancel(c, g_ev_spg);
    spg_schedule(c, c->cycles);
}

#define PR_SLOTS 64
static uint32_t g_pr_v[PR_SLOTS], g_pr_n[PR_SLOTS];

static void sample_pr(uint32_t pr) {
    for (int i = 0; i < PR_SLOTS; i++)
        if (g_pr_n[i] && g_pr_v[i] == pr) { g_pr_n[i]++; return; }
    for (int i = 0; i < PR_SLOTS; i++)
        if (!g_pr_n[i]) { g_pr_v[i] = pr; g_pr_n[i] = 1; return; }
}

/* host-time profile (sh4rt.h): per vblank interval, the host work of the
 * emulation thread and its parts; underrun events of the host output */
static int64_t g_prof[HOSTPROF_COUNT];
#ifdef _WIN32
static int64_t g_work_t0;               /* host time the interval's work began */
static double g_stall_log;              /* ILLBLEED_STALL_LOG threshold (ms), 0 off */
static double g_disc_slow = 20.0;       /* ILLBLEED_DISC_SLOW_MS: [disc] line above this (ms; 0 = every interval with reads, -1 off) */
static double g_stall_max, g_stall_max_part[HOSTPROF_COUNT];
static uint64_t g_stall_max_vb;
static double g_recent[64];             /* the last 64 intervals' work (ms) */
static double g_lag_ms;                 /* emulation behind real time at the last vblank (ms) */
static double g_lag_recent[64];
static double g_over_recent[64];        /* how late each pacing wait woke up (ms) */
static double g_over_sum, g_over_max;   /* the same over the 5 s statistics period */
static unsigned g_over_n;
static uint64_t g_underruns_seen;
static double g_cpu_recent[64];         /* emulation thread CPU time per interval (ms) */
static uint64_t g_cpu_last;             /* GetThreadTimes kernel+user (100 ns) */
/* the work's own kernel / user time and the process's page faults (soft and
 * hard), from the work start; for the longest interval of each [spg] line */
static uint64_t g_ku_k0, g_ku_u0;
static uint32_t g_ku_pf0;
static double g_stall_max_kern, g_stall_max_user;
static uint32_t g_stall_max_pf;
static uint32_t g_mem_pf0, g_mem_hard0;   /* at the last [spg] line */
static int g_mem_have, g_mem_hard_have;
static double g_flush_max;               /* the longest stderr write-out this period (logfile.c) */
static unsigned g_flush_slow;
static double g_between_max;             /* time between intervals that is not the pacing wait */
static uint64_t g_between_vb;

/* How much of each interval's work the emulation thread was actually
 * running (its cycle time against the TSC, two cheap calls per vblank: a
 * slow field at ~100% ran slow - too much work, a contended or clocked-down
 * core - one far below was descheduled), and for the frame log
 * (ILLBLEED_FRAME_LOG) how many cores other processes kept busy meanwhile. */
static uint64_t g_fl_cyc0;              /* thread cycle time at the work start */
static uint64_t g_fl_tsc0, g_fl_qpc0;   /* TSC rate calibration */
static uint64_t g_fl_sys0, g_fl_proc0;  /* system / process busy time (100 ns) at the last record */
static int64_t g_fl_wall0;
static int g_fl_calib;
static double g_last_run;              /* percent of the last interval's work the thread ran */
static double g_stall_max_run;
/* calib mode: busy fraction of the SMT sibling of the CPU we are on, over
 * the last record's interval (per-CPU idle times from ntdll) */
typedef struct { LARGE_INTEGER idle, kernel, user, r1[2]; ULONG r2; } fl_ppi;
typedef LONG (WINAPI *fl_nqsi_fn)(ULONG, PVOID, ULONG, PULONG);
static double fl_sibling_busy(int64_t now_qpc, unsigned cpu) {
    static fl_nqsi_fn q;
    static fl_ppi prev[64];
    static int64_t prev_t;
    if (!q) q = (fl_nqsi_fn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    fl_ppi cur[64];
    ULONG got = 0;
    if (!q || q(8 /* SystemProcessorPerformanceInformation */, cur, sizeof cur, &got) != 0) return -1;
    unsigned n = got / sizeof(fl_ppi), sib = cpu ^ 1u;
    double r = -1;
    if (prev_t && sib < n && now_qpc > prev_t) {
        double wall = (double)(now_qpc - prev_t) * 1e7 / (double)g_qpf.QuadPart;
        double idle = (double)(cur[sib].idle.QuadPart - prev[sib].idle.QuadPart);
        r = 1.0 - idle / wall;
        if (r < 0) r = 0;
    }
    memcpy(prev, cur, n * sizeof(fl_ppi));
    prev_t = now_qpc;
    return r;
}
static uint64_t ft64(FILETIME f) { return (uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime; }
/* the process's page faults (soft + hard) and working set (K32GetProcessMemoryInfo,
 * found at run time; a microsecond or so) */
typedef struct { DWORD cb, faults; SIZE_T peak_ws, ws, a, b, c, d, pagefile, peak_pagefile; } spg_pmc;
typedef BOOL(WINAPI *spg_gpmi_fn)(HANDLE, spg_pmc *, DWORD);
static int proc_mem(uint32_t *faults, double *ws_mb) {
    static spg_gpmi_fn fn;
    static int tried;
    if (!tried) {
        tried = 1;
        fn = (spg_gpmi_fn)(void (*)(void))GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo");
    }
    spg_pmc pm;
    memset(&pm, 0, sizeof pm);
    if (!fn || !fn(GetCurrentProcess(), &pm, sizeof pm)) return 0;
    *faults = pm.faults;
    if (ws_mb) *ws_mb = (double)pm.ws / 1048576.0;
    return 1;
}
static void ku_now(uint64_t *k, uint64_t *u) {
    FILETIME c, e, kk, uu;
    if (!GetThreadTimes(GetCurrentThread(), &c, &e, &kk, &uu)) { *k = *u = 0; return; }
    *k = ft64(kk);
    *u = ft64(uu);
}
static uint64_t fl_tsc(void) {
#if defined(_M_X64) || defined(__x86_64__)
    return __rdtsc();
#else
    return 0;
#endif
}
static void fl_work_start(void) {
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    g_fl_cyc0 = c;
}
/* percent of `work_ms` the emulation thread ran (every interval: the [spg]
 * line's "ran" of its longest one tells a CPU-bound stall from a thread the
 * host did not schedule) */
static double fl_run_pct(int64_t now_qpc, double work_ms) {
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    uint64_t tsc = fl_tsc();
    double run = 0.0;
    if (!g_fl_tsc0) { g_fl_tsc0 = tsc; g_fl_qpc0 = (uint64_t)now_qpc; }
    else if (g_fl_cyc0 && work_ms > 0 && (uint64_t)now_qpc > g_fl_qpc0) {
        double tsc_per_ms = (double)(tsc - g_fl_tsc0) / ((double)((uint64_t)now_qpc - g_fl_qpc0) * 1000.0 / (double)g_qpf.QuadPart);
        if (tsc_per_ms > 0) run = 100.0 * (double)(c - g_fl_cyc0) / (tsc_per_ms * work_ms);
    }
    return run;
}
/* frame log: other processes' busy cores and our other threads' since the last call */
static uint64_t g_fl_thr0;   /* this thread's CPU time (100 ns) at the last record */
static void fl_sample(int64_t now_qpc, double *others, double *own) {
    FILETIME tc, te, tk, tu;
    uint64_t thr = GetThreadTimes(GetCurrentThread(), &tc, &te, &tk, &tu) ? ft64(tk) + ft64(tu) : 0;
    *own = 0.0;
    FILETIME id, k, u, c0, e0, pk, pu;
    *others = 0.0;
    if (GetSystemTimes(&id, &k, &u) && GetProcessTimes(GetCurrentProcess(), &c0, &e0, &pk, &pu)) {
        uint64_t sys = ft64(k) + ft64(u) - ft64(id), proc = ft64(pk) + ft64(pu);
        if (g_fl_wall0 && now_qpc > g_fl_wall0) {
            double wall = (double)(now_qpc - g_fl_wall0) * 1e7 / (double)g_qpf.QuadPart;   /* 100 ns */
            double o = ((double)(sys - g_fl_sys0) - (double)(proc - g_fl_proc0)) / wall;
            *others = o > 0 ? o : 0.0;
            double w = ((double)(proc - g_fl_proc0) - (double)(thr - g_fl_thr0)) / wall;   /* our other threads */
            *own = w > 0 ? w : 0.0;
        }
        g_fl_thr0 = thr;
        g_fl_sys0 = sys;
        g_fl_proc0 = proc;
        g_fl_wall0 = now_qpc;
    }
}

/* CPU time the emulation thread got: far below its work time means the host
 * did not schedule it (other processes, low priority), not too much work */
static double thread_cpu_ms(void) {
    FILETIME c0, e0, k, u;
    if (!GetThreadTimes(GetCurrentThread(), &c0, &e0, &k, &u)) return 0.0;
    uint64_t t = ((uint64_t)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((uint64_t)u.dwHighDateTime << 32 | u.dwLowDateTime);
    double d = g_cpu_last ? (double)(t - g_cpu_last) / 10000.0 : 0.0;
    g_cpu_last = t;
    return d;
}
#endif

static int g_in_vblank;   /* inside pvr_vblank (spg_event) */
/* the interval's time in none of the named parts: translated code, MMIO, the
 * scheduler.  Pad reads inside pvr_vblank (the overlay's) are in VBLANK already
 * and are not taken off twice; the statistics lines have their own part. */
static double rest_of(const double *p, double work) {
    double r = work - p[HOSTPROF_RENDER] - p[HOSTPROF_GD] - p[HOSTPROF_AICA] - p[HOSTPROF_VBLANK] -
               (p[HOSTPROF_INPUT] - p[HOSTPROF_INPUT_VB]) - p[HOSTPROF_LOG];
    return r > 0 ? r : 0.0;
}

int64_t hostprof_ticks(void) {
#ifdef _WIN32
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
#else
    return 0;
#endif
}
void hostprof_add(int kind, int64_t ticks) {
    if (kind >= 0 && kind < HOSTPROF_COUNT) g_prof[kind] += ticks;
    if (kind == HOSTPROF_INPUT && g_in_vblank) g_prof[HOSTPROF_INPUT_VB] += ticks;   /* the overlay's: in VBLANK already */
}
static double g_gpu_ms, g_gpu_ms_max;   /* this interval: GPU time of the renders completed, the longest one */
static double g_gpu_ms_vb;              /* this vblank (the frame log) */
void hostprof_gpu_ms(double ms) {
    if (ms < 0) return;   /* no timestamp */
    g_gpu_ms += ms;
    g_gpu_ms_vb += ms;
    if (ms > g_gpu_ms_max) g_gpu_ms_max = ms;
}
static uint32_t g_cnt[HOSTCNT_COUNT];
void hostprof_count(int kind, uint32_t n) {
    if (kind >= 0 && kind < HOSTCNT_COUNT) g_cnt[kind] += n;
}

/* per-vblank frame records: ring for the overlay graph, optional CSV log,
 * percentile summary at exit */
static hostprof_frame g_hist[HOSTPROF_HISTORY];
static uint64_t g_hist_n;               /* records written */
static FILE *g_frame_log;
static float *g_sum_work, *g_sum_int;   /* every record's work / interval, for the summary */
static size_t g_sum_n, g_sum_cap;
static double g_sum_part[HOSTPROF_COUNT + 2];
static uint64_t g_sum_v0;               /* summary from this vblank on (ILLBLEED_FRAME_STATS_FROM) */

int hostprof_history(hostprof_frame *out, int n) {
    if (n > HOSTPROF_HISTORY) n = HOSTPROF_HISTORY;
    if ((uint64_t)n > g_hist_n) n = (int)g_hist_n;
    for (int i = 0; i < n; i++) out[i] = g_hist[(g_hist_n - (uint64_t)n + (uint64_t)i) % HOSTPROF_HISTORY];
    return n;
}
double hostprof_field_ms(void) { return g_frame_cyc ? (double)g_frame_cyc / CPU_HZ * 1000.0 : 1000.0 / 59.94; }

/* bug reports (bugreport.c, emulation thread): malloc'd copies of the
 * session's per-vblank work and interval times (the data of the [frametime]
 * summary at exit); returns their count, 0 (nothing allocated) if none */
size_t hostprof_session_copy(float **work, float **interval, uint64_t *from_vblank) {
    *work = *interval = NULL;
    *from_vblank = g_sum_v0;
    if (!g_sum_n) return 0;
    *work = (float *)malloc(g_sum_n * sizeof(float));
    *interval = (float *)malloc(g_sum_n * sizeof(float));
    if (!*work || !*interval) { free(*work); free(*interval); *work = *interval = NULL; return 0; }
    memcpy(*work, g_sum_work, g_sum_n * sizeof(float));
    memcpy(*interval, g_sum_int, g_sum_n * sizeof(float));
    return g_sum_n;
}

static int cmp_float(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}
static float pct(float *v, size_t n, double p) {
    if (!n) return 0.f;
    size_t i = (size_t)(p * (double)(n - 1) + 0.5);
    return v[i];
}
static void frame_summary(void) {
    if (g_frame_log) { fclose(g_frame_log); g_frame_log = NULL; }
    if (g_sum_n < 2) return;
    double n = (double)g_sum_n;
    qsort(g_sum_work, g_sum_n, sizeof(float), cmp_float);
    qsort(g_sum_int, g_sum_n, sizeof(float), cmp_float);
    fprintf(stderr, "[frametime] %zu vblanks from %llu: work p50 %.2f p95 %.2f p99 %.2f max %.2f ms | interval p50 %.2f "
                    "p95 %.2f p99 %.2f max %.2f ms | mean sh4 %.2f render %.2f (list %.2f, gpu wait %.2f) aica %.2f "
                    "vblank %.2f disc %.2f ms\n",
            g_sum_n, (unsigned long long)g_sum_v0, pct(g_sum_work, g_sum_n, .5), pct(g_sum_work, g_sum_n, .95),
            pct(g_sum_work, g_sum_n, .99), g_sum_work[g_sum_n - 1], pct(g_sum_int, g_sum_n, .5),
            pct(g_sum_int, g_sum_n, .95), pct(g_sum_int, g_sum_n, .99), g_sum_int[g_sum_n - 1],
            g_sum_part[HOSTPROF_COUNT] / n, g_sum_part[HOSTPROF_RENDER] / n, g_sum_part[HOSTPROF_RLIST] / n,
            g_sum_part[HOSTPROF_GPU] / n, g_sum_part[HOSTPROF_AICA] / n, g_sum_part[HOSTPROF_VBLANK] / n,
            g_sum_part[HOSTPROF_GD] / n);
}

#ifdef _WIN32
static double g_last_wait_ms;           /* the pacing wait before this interval */
static int64_t g_last_vb_t;             /* QPC of the previous vblank */
static void frame_record(LARGE_INTEGER now, double work, const double *part) {
    hostprof_frame *f = &g_hist[g_hist_n % HOSTPROF_HISTORY];
    double tick_ms = 1000.0 / (double)g_qpf.QuadPart;
    uint64_t ur = 0, dr = 0;
    uint32_t fill = 0;
    audio_out_stats(&ur, &dr, &fill);
    f->vblank = g_vblanks;
    f->work = (float)work;
    f->render = (float)part[HOSTPROF_RENDER];
    f->rlist = (float)part[HOSTPROF_RLIST];
    f->gpu = (float)part[HOSTPROF_GPU];
    f->aica = (float)part[HOSTPROF_AICA];
    f->gd = (float)part[HOSTPROF_GD];
    f->vblank_ms = (float)part[HOSTPROF_VBLANK];
    double sh4 = work - part[HOSTPROF_RENDER] - part[HOSTPROF_AICA] - part[HOSTPROF_GD] - part[HOSTPROF_VBLANK];
    f->sh4 = (float)(sh4 > 0 ? sh4 : 0);
    f->wait = (float)g_last_wait_ms;
    f->interval = g_last_vb_t ? (float)((double)(now.QuadPart - g_last_vb_t) * tick_ms) : 0.f;
    f->lag = (float)g_lag_ms;
    f->underruns = (uint32_t)ur;
    g_last_vb_t = now.QuadPart;
    g_hist_n++;
    if (g_frame_log) {
        double run = g_last_run, others = 0, own = 0, calib = 0, sib = -1;
        fl_sample(now.QuadPart, &others, &own);
        unsigned cpu_now = (unsigned)GetCurrentProcessorNumber();
        if (g_fl_calib) {
            sib = fl_sibling_busy(now.QuadPart, cpu_now);   /* ILLBLEED_FRAME_LOG_CALIB=1 */
            LARGE_INTEGER a, b;
            QueryPerformanceCounter(&a);
            /* an L1-resident pointer chase: latency-bound, so it slows with
             * the core clock but hardly with a busy SMT sibling */
            static volatile uint8_t chase[64];
            static int ready;
            if (!ready) { for (int i = 0; i < 64; i++) chase[i] = (uint8_t)((i * 37 + 11) & 63); ready = 1; }
            uint32_t x = (uint32_t)now.QuadPart & 63;
            for (int i = 0; i < 20000; i++) x = chase[x];   /* volatile reads: the loop stays */
            QueryPerformanceCounter(&b);
            calib = (double)(b.QuadPart - a.QuadPart) * 1e6 / (double)g_qpf.QuadPart;
        }
        fprintf(g_frame_log, "%llu,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f,%u,%.0f,%.2f,%.2f,%u,%u,%u,%.1f,%u,%.2f,%.3f,%.3f\n",
                (unsigned long long)f->vblank, f->work, f->sh4, f->render, f->rlist, f->gpu, f->aica, f->gd, f->vblank_ms,
                f->wait, f->interval, f->lag, f->underruns, run, others, own, g_cnt[HOSTCNT_TEX_DECODE],
                g_cnt[HOSTCNT_TEX_UPLOAD], g_cnt[HOSTCNT_PIPELINE], calib, cpu_now, sib, part[HOSTPROF_INPUT], g_gpu_ms_vb);
    }
    g_gpu_ms_vb = 0;
    if (g_frame_log && (g_hist_n & 15) == 0) fflush(g_frame_log);
    if (g_vblanks >= g_sum_v0 && work > 0 && f->interval > 0) {
        if (g_sum_n == g_sum_cap) {
            size_t nc = g_sum_cap ? g_sum_cap * 2 : 4096;
            float *a = (float *)realloc(g_sum_work, nc * sizeof(float)), *b = a ? (float *)realloc(g_sum_int, nc * sizeof(float)) : NULL;
            if (a) g_sum_work = a;
            if (b) g_sum_int = b;
            if (!a || !b) return;
            g_sum_cap = nc;
        }
        g_sum_work[g_sum_n] = f->work;
        g_sum_int[g_sum_n] = f->interval;
        g_sum_n++;
        for (int k = 0; k < HOSTPROF_COUNT; k++) g_sum_part[k] += part[k];
        g_sum_part[HOSTPROF_COUNT] += f->sh4;
    }
}

static void profile_interval(LARGE_INTEGER now) {
    double tick_ms = 1000.0 / (double)g_qpf.QuadPart;
    double work = g_work_t0 ? (double)(now.QuadPart - g_work_t0) * tick_ms : 0.0;
    double part[HOSTPROF_COUNT];
    for (int k = 0; k < HOSTPROF_COUNT; k++) { part[k] = (double)g_prof[k] * tick_ms; g_prof[k] = 0; }
    const double gpu_ms = g_gpu_ms, gpu_ms_max = g_gpu_ms_max;   /* GPU time of the renders completed (timestamps) */
    g_gpu_ms = g_gpu_ms_max = 0;
    g_last_run = fl_run_pct(now.QuadPart, work);
    double kern_ms = 0, user_ms = 0;
    uint32_t pf_now = 0, pf_d = 0;
    {
        uint64_t k, u;
        ku_now(&k, &u);
        if (g_ku_k0 || g_ku_u0) { kern_ms = (double)(k - g_ku_k0) / 1e4; user_ms = (double)(u - g_ku_u0) / 1e4; }
        if (proc_mem(&pf_now, NULL) && g_ku_pf0) pf_d = pf_now - g_ku_pf0;
    }
    frame_record(now, work, part);
    {   /* an interval with slow disc reads: which part of them (gdrom.c) */
        gdrom_times gt;
        gdrom_times_take(&gt);
        char on_thread[96] = "";
        if (gt.async_reads)
            snprintf(on_thread, sizeof on_thread, " | %u of the reads on the disc thread (the game did not wait for them)",
                     gt.async_reads);
        if (g_disc_slow >= 0 && gt.reads && gt.ms >= g_disc_slow)
            fprintf(stderr, "[disc] vblank %llu: %.1f ms in %u read(s) of %u sectors (slowest %.1f ms: FAD %u + %u) = "
                            "first-read checks %.1f (%u chunks: file %.1f, CRC %.1f) + file reads %.1f (%u) + copy %.1f + "
                            "other %.1f | thread kernel %.0f, user %.0f ms; %u page faults; the interval: %.1f ms work, ran %.0f%%%s\n",
                    (unsigned long long)g_vblanks, gt.ms, gt.reads, gt.sectors, gt.max_ms, gt.max_fad, gt.max_count,
                    gt.check_io_ms + gt.check_crc_ms, gt.chunks, gt.check_io_ms, gt.check_crc_ms, gt.read_io_ms, gt.runs,
                    gt.copy_ms, gt.ms - gt.check_io_ms - gt.check_crc_ms - gt.read_io_ms - gt.copy_ms, gt.kernel_ms,
                    gt.user_ms, gt.faults, work, g_last_run, on_thread);
    }
    g_recent[g_vblanks & 63] = work;
    g_lag_recent[g_vblanks & 63] = g_lag_ms;
    g_cpu_recent[g_vblanks & 63] = thread_cpu_ms();   /* this interval's work and the pacing wait before it */
    if (work > g_stall_max) {
        g_stall_max = work;
        g_stall_max_vb = g_vblanks;
        g_stall_max_run = g_last_run;
        g_stall_max_kern = kern_ms;
        g_stall_max_user = user_ms;
        g_stall_max_pf = pf_d;
        memcpy(g_stall_max_part, part, sizeof part);
    }
    {   /* an interval past the stall watch's threshold: what the thread was doing (stallwatch.c) */
        static char sw[4096];   /* named stack frames: not on the emulation thread's stack */
        if (stallwatch_report(sw, sizeof sw, work)) {
            unsigned sl = 0;   /* the stderr write-outs so far this period (the [spg] line takes the rest) */
            double fl = sh4rt_log_flush_take(&sl);
            if (fl > g_flush_max) g_flush_max = fl;
            g_flush_slow += sl;
            fprintf(stderr, "[stallwatch] vblank %llu: %.1f ms work (render %.1f = gpu wait %.1f + list %.1f + pipelines %.1f + "
                            "GPU memory %.1f + texture copies %.1f + rest, "
                            "gpu time %.1f (longest %.1f); disc %.1f, aica %.1f, vblank %.1f, "
                            "pad %.1f, statistics lines %.1f, SH-4 and the rest %.1f; ran %.0f%%, thread kernel %.0f "
                            "user %.0f ms, %u page faults; longest stderr write-out %.1f ms this period; %u texture decodes, %u uploads, "
                            "%u GPU allocations, %u GPU images freed, %u pipelines) | %s\n",
                    (unsigned long long)g_vblanks, work, part[HOSTPROF_RENDER], part[HOSTPROF_GPU], part[HOSTPROF_RLIST],
                    part[HOSTPROF_VK_PIPE], part[HOSTPROF_VK_MEM], part[HOSTPROF_VK_TEX],
                    gpu_ms, gpu_ms_max, part[HOSTPROF_GD], part[HOSTPROF_AICA],
                    part[HOSTPROF_VBLANK], part[HOSTPROF_INPUT], part[HOSTPROF_LOG], rest_of(part, work), g_last_run,
                    kern_ms, user_ms, pf_d, g_flush_max, g_cnt[HOSTCNT_TEX_DECODE], g_cnt[HOSTCNT_TEX_UPLOAD],
                    g_cnt[HOSTCNT_GPU_REALLOC], g_cnt[HOSTCNT_GPU_FREE], g_cnt[HOSTCNT_PIPELINE], sw);
        }
    }
    if (g_stall_log > 0 && work > g_stall_log)
        fprintf(stderr, "[stall] vblank %llu: %.1f ms host work (render %.1f = list %.1f + gpu wait %.1f + rest; "
                        "gpu time %.1f, longest %.1f; "
                        "disc %.1f, aica %.1f, vblank %.1f, pad %.1f, statistics lines %.1f, other %.1f; ran %.0f%%) | "
                        "%u texture decodes, "
                        "%u uploads, %u GPU allocations, %u GPU images freed, %u pipelines\n",
                (unsigned long long)g_vblanks, work, part[HOSTPROF_RENDER], part[HOSTPROF_RLIST], part[HOSTPROF_GPU],
                gpu_ms, gpu_ms_max,
                part[HOSTPROF_GD], part[HOSTPROF_AICA], part[HOSTPROF_VBLANK], part[HOSTPROF_INPUT], part[HOSTPROF_LOG],
                rest_of(part, work), g_last_run, g_cnt[HOSTCNT_TEX_DECODE],
                g_cnt[HOSTCNT_TEX_UPLOAD], g_cnt[HOSTCNT_GPU_REALLOC], g_cnt[HOSTCNT_GPU_FREE], g_cnt[HOSTCNT_PIPELINE]);
    memset(g_cnt, 0, sizeof g_cnt);
    uint64_t ur = 0, dr = 0;
    uint32_t fill = 0;
    audio_out_stats(&ur, &dr, &fill);
    if (ur != g_underruns_seen) {
        double mx = 0, lag = 0, over_work = 0, over_wake = 0, over_wake_max = 0, work_sum = 0, cpu_sum = 0;
        int n_over = 0;
        double field_ms = (double)g_frame_cyc / CPU_HZ * 1000.0;
        for (int i = 0; i < 64; i++) {
            work_sum += g_recent[i];
            cpu_sum += g_cpu_recent[i];
            if (g_recent[i] > mx) mx = g_recent[i];
            if (g_lag_recent[i] > lag) lag = g_lag_recent[i];
            if (g_recent[i] > field_ms) { n_over++; over_work += g_recent[i] - field_ms; }
            over_wake += g_over_recent[i];
            if (g_over_recent[i] > over_wake_max) over_wake_max = g_over_recent[i];
        }
        audio_out_detail od;
        audio_out_info(&od);
        fprintf(stderr, "[audio] underrun %llu at vblank %llu (host %.3f s): longest emulation interval of the last "
                        "64 vblanks %.1f ms, emulation up to %.1f ms behind real time; target latency now %.0f ms "
                        "| %d of 64 intervals over a field (%.1f ms over in all), pacing waits %.1f ms late in all "
                        "(max %.2f); emulation thread CPU %.0f ms of %.0f ms work (%.0f%%; GPU waits lower it, "
                        "far lower: the host did not schedule it)\n",
                (unsigned long long)ur, (unsigned long long)g_vblanks, (double)now.QuadPart / (double)g_qpf.QuadPart,
                mx, lag, od.target_ms, n_over, over_work, over_wake, over_wake_max, cpu_sum, work_sum,
                work_sum > 0 ? 100.0 * cpu_sum / work_sum : 0.0);
        g_underruns_seen = ur;
    }
}
#endif

#ifdef _WIN32
/* Wait until the QPC time `until`: a high-resolution waitable timer for all
 * but the last few ms, then a spin.  Sleep(ms) truncated to whole
 * milliseconds and woke up to a scheduler tick late (more when the timer
 * resolution request is not honoured, e.g. Windows 11 with the window in
 * the background), and each late wake-up became lag the next frames had to
 * make up. */
static void wait_until(int64_t until) {
    static HANDLE timer;
    static int tried;
    if (!tried) {
        tried = 1;
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer) timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
    }
    /* the last pace_spin ms (hostopt.h, default 4) awake: a core idle for
     * most of the field clocks down, and with the GPU render overlapped
     * (pvr_display.c) a few frames a second then ran 2-3x slower on a
     * quiet machine (graveyard: 22 such frames in 30 s at 1 ms, 4 at 4 ms,
     * none at 8 ms) */
    int spin_ms = g_hostopt.pace_spin < 1 ? 1 : g_hostopt.pace_spin;
    const int64_t spin = g_qpf.QuadPart / 1000 * spin_ms;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    int64_t left = until - t.QuadPart;
    if (g_pace_sleep) {   /* ILLBLEED_PACE_SLEEP=1: the old Sleep(ms), for A/B tests */
        DWORD ms = (DWORD)(left * 1000 / g_qpf.QuadPart);
        if (left > 0 && ms) Sleep(ms);
        return;
    }
    if (left > spin + spin / 2) {
        int64_t ticks100ns = (left - spin) * 10000000 / g_qpf.QuadPart;
        LARGE_INTEGER due;
        due.QuadPart = -ticks100ns;   /* relative */
        if (timer && SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) WaitForSingleObject(timer, INFINITE);
        else Sleep((DWORD)(ticks100ns / 10000));
    }
    /* a plain spin: SwitchToThread here could hand the core to another
     * thread for a whole time slice on a loaded host (review 4 B-7).  Four
     * headless one-minute runs of each, interleaved (title and attract,
     * 3,700 vblanks, below-normal priority on a busy PC):
     * the worst wake-up was at most 0.57 ms spinning, up to 13 ms with
     * SwitchToThread and 41 ms with Sleep(0); on the quiet runs all three
     * were within 0.06 ms. */
    for (;;) {
        QueryPerformanceCounter(&t);
        if (t.QuadPart >= until) break;
        YieldProcessor();
    }
}
#endif

void sampler_reset(void);   /* sampler.c */
static uint64_t g_exit_after, g_vb_local;   /* ILLBLEED_EXIT_AFTER_VBLANKS: exit after that many vblanks of this process */

/* ILLBLEED_TEST_CRASH_AT=<vblank>: an access violation there (tests the
 * crash report, logfile.c: the [crash] line and the minidump);
 * ILLBLEED_TEST_CRASH_KIND=overflow: a stack overflow instead (endless
 * recursion on whatever runs the vblank then); =overflow_fiber: the same,
 * at the first vblank from then on that runs on one of the game's host
 * fibers (fiber.c; their stack guarantee is set per fiber) */
static volatile int g_test_depth;
extern int sh4rt_fiber_idx;   /* fiber.c: the current host fiber, 0 the main one */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winfinite-recursion"
#endif
#if defined(__clang__) || defined(__GNUC__)
__attribute__((noinline))
#endif
static int test_recurse(int n) {
    volatile char pad[512];   /* a frame of some size, written so it is kept */
    pad[0] = (char)n;
    g_test_depth = n;
    return test_recurse(n + 1) + pad[0];   /* not a tail call */
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
static void test_crash(void) {
    static int64_t at = -2;
    static uint64_t vblank;
    vblank++;
    if (at == -2) {
        const char *e = getenv("ILLBLEED_TEST_CRASH_AT");
        at = e && *e ? (int64_t)strtoull(e, NULL, 10) : -1;
    }
    if (at < 0 || vblank < (uint64_t)at) return;
    const char *kind = getenv("ILLBLEED_TEST_CRASH_KIND");
    if (kind && (!strcmp(kind, "overflow") || !strcmp(kind, "overflow_fiber"))) {
        if (kind[8] && sh4rt_fiber_idx == 0) return;   /* overflow_fiber: wait for a game fiber */
        ULONG guarantee = 0;   /* 0: read this thread's or fiber's guarantee, unchanged */
        SetThreadStackGuarantee(&guarantee);
        fprintf(stderr, "[spg] test: a stack overflow at vblank %llu on host fiber %d, stack guarantee %lu (ILLBLEED_TEST_CRASH_AT)\n",
                (unsigned long long)vblank, sh4rt_fiber_idx, (unsigned long)guarantee);
        g_test_depth = test_recurse(0);
        return;
    }
    fprintf(stderr, "[spg] test: a crash at vblank %llu (ILLBLEED_TEST_CRASH_AT)\n", (unsigned long long)vblank);
    *(volatile int *)(uintptr_t)16 = 1;
}

static void pace_and_stats(sh4_ctx *c) {
    sample_pr(c->pr);
    test_crash();
    if (g_exit_after && ++g_vb_local >= g_exit_after) {
        fprintf(stderr, "[spg] exit after %llu vblanks (ILLBLEED_EXIT_AFTER_VBLANKS)\n", (unsigned long long)g_vb_local);
        fflush(NULL);
        exit(0);
    }
#ifdef _WIN32
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    stallwatch_work_end();
    profile_interval(now);
    if (!g_fast) {
        /* absolute schedule: vblank k is due at g_pace_t0 + the sum of the
         * field periods since (a field period change does not move the
         * vblanks already due) */
        g_pace_due += (double)g_frame_cyc / CPU_HZ;
        double actual = (double)(now.QuadPart - g_pace_t0.QuadPart) / (double)g_qpf.QuadPart;
        if (g_rebase_next) {
            /* first vblank after a state load: the loaded frame's own host
             * work (texture refill, uploads) is not a debt to make up */
            g_rebase_next = 0;
            g_pace_due = actual;
        }
        g_lag_ms = actual > g_pace_due ? (actual - g_pace_due) * 1000.0 : 0.0;
        g_last_wait_ms = 0.0;
        if (g_pace_due > actual) {
            wait_until(g_pace_t0.QuadPart + (int64_t)(g_pace_due * (double)g_qpf.QuadPart));
            LARGE_INTEGER w;
            QueryPerformanceCounter(&w);
            g_last_wait_ms = (double)(w.QuadPart - now.QuadPart) * 1000.0 / (double)g_qpf.QuadPart;
            double over = (double)(w.QuadPart - g_pace_t0.QuadPart) / (double)g_qpf.QuadPart - g_pace_due;
            g_over_recent[g_vblanks & 63] = over * 1000.0;
            g_over_sum += over * 1000.0;
            if (over * 1000.0 > g_over_max) g_over_max = over * 1000.0;
            g_over_n++;
        } else {
            g_over_recent[g_vblanks & 63] = 0.0;
            if (actual - g_pace_due > 0.25) {
                /* we fell behind (slow host or a long stall): don't try to catch up */
                if (g_stall_log > 0)
                    fprintf(stderr, "[stall] vblank %llu: %.0f ms behind real time, pacing restarts (that much guest "
                                    "audio is late for good)\n", (unsigned long long)g_vblanks,
                            (actual - g_pace_due) * 1000.0);
                g_pace_t0 = now;
                g_pace_due = 0.0;
            }
        }
    }
    {
        LARGE_INTEGER w;
        QueryPerformanceCounter(&w);
        /* between the work's end and its restart, outside every interval: this
         * vblank's [disc] / [stall] / [stallwatch] / underrun lines and the frame
         * log (profile_interval); the pacing wait (and how late it woke) is not in it */
        double between = (double)(w.QuadPart - now.QuadPart) * 1000.0 / (double)g_qpf.QuadPart - g_last_wait_ms;
        if (between > g_between_max) { g_between_max = between; g_between_vb = g_vblanks; }
        g_work_t0 = w.QuadPart;
        fl_work_start();
        ku_now(&g_ku_k0, &g_ku_u0);
        if (!proc_mem(&g_ku_pf0, NULL)) g_ku_pf0 = 0;
        stallwatch_work_begin(w.QuadPart);
    }
    double el = (double)(now.QuadPart - g_stat_t0.QuadPart) / (double)g_qpf.QuadPart;
    if (el >= 5.0) {
        int64_t t_stats = hostprof_ticks();   /* this block is inside the next interval's work: its own part */
        uint64_t irq[SH4_IRQ_COUNT], ch2, g2, lists;
        sh4rt_irq_stats(irq);
        dma_stats(&ch2, &g2, &lists);
        fprintf(stderr,
                "[spg] %.1f vblank/s (host), guest %.1f MHz, vblanks=%llu renders=%llu "
                "ta_lists=%llu ch2=%llu g2=%llu | delivered IRL=%llu TMU0=%llu TMU1=%llu "
                "TMU2=%llu | SR=0x%08X ISTNRM=0x%08X | PR samples:",
                (double)(g_vblanks - g_stat_v0) / el,
                (double)(c->cycles - g_stat_cyc0) / el / 1e6, (unsigned long long)g_vblanks,
                (unsigned long long)g_renders, (unsigned long long)lists,
                (unsigned long long)ch2, (unsigned long long)g2,
                (unsigned long long)irq[SH4_IRQ_IRL], (unsigned long long)irq[SH4_IRQ_TMU0],
                (unsigned long long)irq[SH4_IRQ_TMU1], (unsigned long long)irq[SH4_IRQ_TMU2],
                sh4_get_sr(c), holly_status(0));
        for (int k = 0; k < 4; k++) {   /* most frequent PRs seen at vblank-in */
            int best = -1;
            for (int i = 0; i < PR_SLOTS; i++)
                if (g_pr_n[i] && (best < 0 || g_pr_n[i] > g_pr_n[best])) best = i;
            if (best < 0) break;
            fprintf(stderr, " %08X x%u", g_pr_v[best], g_pr_n[best]);
            g_pr_n[best] = 0;
        }
        {
            const double *p = g_stall_max_part;
            double rest = rest_of(p, g_stall_max);
            fprintf(stderr, " | longest interval %.1f ms at vblank %llu (render %.1f, disc %.1f, aica %.1f, vblank %.1f, "
                            "pad %.1f, statistics lines %.1f, SH-4 and the rest %.1f; ran %.0f%%, kernel %.0f user %.0f ms, "
                            "%u page faults)",
                    g_stall_max, (unsigned long long)g_stall_max_vb, p[HOSTPROF_RENDER], p[HOSTPROF_GD], p[HOSTPROF_AICA],
                    p[HOSTPROF_VBLANK], p[HOSTPROF_INPUT], p[HOSTPROF_LOG], rest, g_stall_max_run, g_stall_max_kern,
                    g_stall_max_user, g_stall_max_pf);
        }
        {   /* memory: the working set and the page faults of the period (hard ones from the stall watch) */
            uint32_t pf = 0, hard = 0;
            double ws = 0;
            if (proc_mem(&pf, &ws)) {
                int hh = stallwatch_hard_faults(&hard);
                fprintf(stderr, " | memory: working set %.0f MB, page faults +%u", ws, g_mem_have ? pf - g_mem_pf0 : 0u);
                if (hh && g_mem_hard_have) fprintf(stderr, " (hard +%u)", hard - g_mem_hard0);
                g_mem_pf0 = pf;
                g_mem_hard0 = hard;
                g_mem_hard_have = hh;
                g_mem_have = 1;
            }
        }
        {   /* the stderr write-outs (logfile.c: the flush thread holds the stream lock meanwhile) and the time between intervals */
            unsigned sl = 0;
            double fl = sh4rt_log_flush_take(&sl);
            if (fl > g_flush_max) g_flush_max = fl;
            fprintf(stderr, " | longest stderr write-out %.1f ms (%u of 20 ms or more) | between intervals at most %.1f ms "
                            "(vblank %llu)", g_flush_max, g_flush_slow + sl, g_between_max, (unsigned long long)g_between_vb);
            g_flush_max = 0;
            g_flush_slow = 0;
            g_between_max = 0;
        }
        fprintf(stderr, " | pacing waits %u, late %.2f ms on average, %.2f at most\n", g_over_n,
                g_over_n ? g_over_sum / g_over_n : 0.0, g_over_max);
        g_over_sum = g_over_max = 0;
        g_over_n = 0;
        g_stall_max = 0;
        memset(g_pr_n, 0, sizeof g_pr_n);
        g_stat_t0 = now;
        g_stat_v0 = g_vblanks;
        g_stat_cyc0 = c->cycles;
        hostprof_add(HOSTPROF_LOG, hostprof_ticks() - t_stats);
    }
#else
    (void)c;
#endif
}

static void spg_event(sh4_ctx *c, void *user) {
    (void)user;
    uint64_t t = g_ev_spg_when;
    uint32_t line = line_of(t);
    if (line == vblank_in_line()) {
        holly_raise(c, 0, 3);
        g_vblanks++;
        int64_t tv = hostprof_ticks();
        g_in_vblank = 1;
        pvr_vblank(c, (int)(field_of(t) & 1));
        g_in_vblank = 0;   /* scan-out, window, dumps (pvr_display.c) */
        hostprof_add(HOSTPROF_VBLANK, hostprof_ticks() - tv);
        pace_and_stats(c);
    }
    if (line == vblank_out_line()) holly_raise(c, 0, 4);
    if (next_hblank_event(t - 1) == t) holly_raise(c, 0, 5);
    spg_schedule(c, t);
}

static void render_done(sh4_ctx *c, void *user) {
    (void)user;
    holly_raise(c, 0, 2);   /* TSP done */
    holly_raise(c, 0, 1);   /* ISP done */
    holly_raise(c, 0, 0);   /* video done */
}

static uint32_t spg_status(sh4_ctx *c) {
    uint64_t t = c->cycles;
    uint32_t line = line_of(t);
    uint32_t px = 0;
    if (t >= g_origin) {
        uint64_t s = line_off(line), len = line_off(line + 1) - s;
        px = (uint32_t)(((t - g_origin) % g_frame_cyc - s) * (g_hcount + 1) / len);
    }
    uint32_t vb = reg(SPG_VBLANK, 0x00150104u), hb = reg(SPG_HBLANK, 0x007E0345u);
    uint32_t vbstart = vb & 0x3FFu, vbend = (vb >> 16) & 0x3FFu;
    uint32_t hbstart = hb & 0x3FFu, hbend = (hb >> 16) & 0x3FFu;
    int vsync = vbstart <= vbend ? (line >= vbstart && line < vbend)
                                 : (line >= vbstart || line < vbend);
    int hblank = hbstart <= hbend ? (px >= hbstart && px < hbend) : (px >= hbstart || px < hbend);
    uint32_t v = line & 0x3FFu;
    if (g_interlace && (field_of(t) & 1)) v |= 1u << 10;
    if (vsync || hblank) v |= 1u << 11;
    if (hblank) v |= 1u << 12;
    if (vsync) v |= 1u << 13;
    return v;
}

static int pvr_read(void *u, sh4_ctx *c, uint32_t a, int size, uint32_t *v) {
    (void)u; (void)size;
    switch (a) {
    case PVR_ID:       *v = 0x17FD11DBu; return 1;
    case PVR_REVISION: *v = 0x00000011u; return 1;
    case SPG_STATUS:   *v = spg_status(c); return 1;
    case TA_LIST_INIT: *v = 0; return 1;      /* self-clearing */
    }
    return 0;
}

static int pvr_write(void *u, sh4_ctx *c, uint32_t a, uint32_t v, int size) {
    (void)u; (void)size;
    switch (a) {
    case PVR_STARTRENDER:
        g_renders++;
        pvr_start_render(c);   /* draws the TA's list into VRAM (pvr_display.c) */
        sh4rt_event_schedule(c, g_ev_render, c->cycles + RENDER_DONE_DELAY);
        return 1;
    case FB_R_CTRL: case SPG_CONTROL: case SPG_LOAD:
        sh4rt_reg_set(a, v);
        spg_recompute(c);
        return 1;
    case SPG_HBLANK_INT: case SPG_VBLANK_INT:
        sh4rt_reg_set(a, v);
        sh4rt_event_cancel(c, g_ev_spg);
        spg_schedule(c, c->cycles);
        return 1;
    case SPG_VBLANK: case SPG_HBLANK:
        sh4rt_reg_set(a, v);
        return 1;
    case TA_LIST_INIT:
        /* starting a list resets the TA's allocation pointers; Kamui reads
         * TA_ITP_CURRENT back for the background polygon */
        if (v & 0x80000000u) {
            ta_list_reset();
            sh4rt_reg_set(TA_NEXT_OPB, sh4rt_reg_get(TA_NEXT_OPB_INIT));
            sh4rt_reg_set(TA_ITP_CURRENT, sh4rt_reg_get(TA_ISP_BASE));
        }
        return 1;
    }
    return 0;
}

void spg_init(sh4_ctx *c) {
    const char *fast = getenv("ILLBLEED_FAST");
    g_fast = fast && fast[0] && fast[0] != '0';
#ifdef _WIN32
    const char *sl = getenv("ILLBLEED_STALL_LOG");
    g_stall_log = sl ? atof(sl) : 0.0;
    const char *ds = getenv("ILLBLEED_DISC_SLOW_MS");
    if (ds && *ds) g_disc_slow = atof(ds);
    stallwatch_init();
    const char *ps = getenv("ILLBLEED_PACE_SLEEP");
    g_pace_sleep = ps && ps[0] == '1';
    const char *fl = getenv("ILLBLEED_FRAME_LOG");
    if (fl && fl[0]) {
        g_frame_log = fopen(fl, "w");
        if (g_frame_log)
            fprintf(g_frame_log, "vblank,work,sh4,render,rlist,gpu,aica,gd,vblank_ms,wait,interval,lag,underruns,"
                                 "run,others,own,tex,up,pipe,calib,cpu,sib,pad,gpu_time\n");
        const char *cal = getenv("ILLBLEED_FRAME_LOG_CALIB");
        g_fl_calib = cal && cal[0] == '1';
    }
    const char *ff = getenv("ILLBLEED_FRAME_STATS_FROM");
    g_sum_v0 = ff ? strtoull(ff, NULL, 10) : 0;
    const char *ev = getenv("ILLBLEED_EXIT_AFTER_VBLANKS");
    g_exit_after = ev ? strtoull(ev, NULL, 10) : 0;
    atexit(frame_summary);
    timeBeginPeriod(1);
    QueryPerformanceFrequency(&g_qpf);
    QueryPerformanceCounter(&g_pace_t0);
    g_stat_t0 = g_pace_t0;
#endif
    /* power-on values of registers the SDK reads back (as Flycast/real HW) */
    static const uint32_t resets[][2] = {
        {0x005F689Cu, 0x0000000Bu},   /* SB_SBREV */
        {0x005F8008u, 0x00000007u},   /* SOFTRESET */
        {0x005F8044u, 0x0000000Du},   /* FB_R_CTRL */
        {0x005F805Cu, 0x2813BE7Fu},   /* FB_R_SIZE */
        {0x005F8098u, 0x00402000u},   /* ISP_FEED_CFG */
        {0x005F80A0u, 0x00000020u},   /* SDRAM_REFRESH */
        {0x005F80A4u, 0x0000001Fu},   /* SDRAM_ARB_CFG */
        {0x005F80A8u, 0x15F28997u},   /* SDRAM_CFG */
        {0x005F80ECu, 0x0000009Du},   /* VO_STARTX */
        {0x005F80F0u, 0x00150015u},   /* VO_STARTY */
    };
    for (size_t i = 0; i < sizeof resets / sizeof resets[0]; i++)
        if (!sh4rt_reg_get(resets[i][0])) sh4rt_reg_set(resets[i][0], resets[i][1]);

    g_ev_spg = sh4rt_event_new(spg_event, NULL, "spg");
    g_ev_render = sh4rt_event_new(render_done, NULL, "render");
    sh4rt_mmio_register(PVR_ID, 0x200u, pvr_read, pvr_write, NULL);
    spg_recompute(c);
    pvr_init(c);
    if (g_fast) fprintf(stderr, "[spg] ILLBLEED_FAST: no real-time pacing\n");
}

/* ---- save states (savestate.c) ---- */
#include "savestate.h"
void spg_state_io(sh4_ctx *c, ss_io *io) {
    SS_VAR(io, g_origin);
    SS_VAR(io, g_field0);
    SS_VAR(io, g_line_cyc);
    SS_VAR(io, g_frame_cyc);
    SS_VAR(io, g_lines);
    SS_VAR(io, g_hcount);
    SS_VAR(io, g_interlace);
    SS_VAR(io, g_ev_spg_when);
    SS_VAR(io, g_vblanks);
    SS_VAR(io, g_renders);
    /* a state from a build with another clock (v0.6.0 and older: 200 MHz,
     * whole-cycle lines, or ILLBLEED_CPU_HZ): re-derive the field length
     * for this clock, keeping the current field and line (the SCHED section,
     * loaded before this one, then gets a rescheduled SPG event).  Same
     * clock: nothing changes. */
    if (ss_loading(io)) spg_recompute(c);
#ifdef _WIN32
    if (ss_loading(io)) {   /* real-time pacing and stats restart from here */
        QueryPerformanceCounter(&g_pace_t0);
        g_pace_due = 0.0;
        g_rebase_next = 1;
        sampler_reset();   /* sampler.c: profile what runs after the load */
        g_work_t0 = 0;   /* the load is not an emulation stall */
        stallwatch_work_end();
        g_stat_t0 = g_pace_t0;
        g_stat_v0 = g_vblanks;
        g_stat_cyc0 = c->cycles;
    }
#else
    (void)c;
#endif
}

void spg_pace_rebase(void) {
#ifdef _WIN32
    g_rebase_next = 1;   /* the paused time is not a debt to make up */
    g_work_t0 = 0;       /* nor an emulation stall */
    stallwatch_work_end();
#endif
}
