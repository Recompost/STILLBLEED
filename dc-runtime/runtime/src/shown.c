/* What reached the display: the counts (shown.h).  The waiting thread is the
 * renderer's (pvr_vk.c). */
#include "shown.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "dcrt_env.h"

#define BEGIN_RING 64
#define FIRST 400.0             /* ms after a change before the queue is looked for */
static struct { volatile uint64_t render; volatile double ms; } B[BEGIN_RING];

static host_lock L = HOST_LOCK_INIT;
static shown_stats S;
static double g_last_ms = SHOWN_NO_TIME;
static double g_delay[SHOWN_RING];
static unsigned g_ndelay;
static uint64_t g_last_render;
static double g_wait[SHOWN_WAIT];   /* handed over -> shown, since the last change of the queue */
static unsigned g_nwait;
static double g_drain_at, g_drain_every = FIRST, g_drain_was;
static int g_log = -1;
static int g_held;
static FILE *g_csv;

void shown_render_begin(uint64_t render, double now_ms) {
    const unsigned i = (unsigned)(render % BEGIN_RING);
    B[i].render = 0;
    B[i].ms = now_ms;
    B[i].render = render;
}

static void csv_line(uint64_t vb, uint64_t render, double handed, double t, double gap, double delay) {
    if (g_log < 0) {
        const char *e = dcrt_getenv("DCRT_SHOWN_LOG");
        g_log = e && *e;
        if (g_log && (g_csv = fopen(e, "w")) != NULL) fprintf(g_csv, "vblank,render,handed_ms,shown_ms,gap_ms,delay_ms\n");
    }
    if (!g_csv) return;
    fprintf(g_csv, "%llu,%llu,%.3f,%.3f,%.3f,%.3f\n", (unsigned long long)vb, (unsigned long long)render, handed, t, gap, delay);
    if ((S.handed & 63) == 0) fflush(g_csv);
}

void shown_note(uint64_t vblank, uint64_t render, double handed_ms, double t_ms) {
    host_lock_acquire(&L);
    if (g_held) {
        g_last_ms = SHOWN_NO_TIME;
        g_nwait = 0;
        host_lock_release(&L);
        return;
    }
    S.handed++;
    double gap = -1, delay = -1;
    if (t_ms < 0) {
        S.unsure++;
        g_last_ms = SHOWN_NO_TIME;   /* the time across it is not known */
        g_nwait = 0;
    } else {
        if (handed_ms >= g_drain_at) g_wait[g_nwait++ % SHOWN_WAIT] = t_ms - handed_ms;
        const double r = S.refresh_ms > 0 ? S.refresh_ms : 1000.0 / 60.0;
        gap = g_last_ms < 0 ? -1 : t_ms - g_last_ms;
        if (gap >= 0 && gap < r * 0.25) S.skipped++;   /* shown at the same moment as the one before: that one never was */
        else {
            S.shown++;
            /* every vblank hands one over: more than one refresh (or, on a faster display, than the
             * field needs) is a picture that stayed too long */
            double want = r;
            while (want < 1000.0 / 60.5) want += r;
            if (gap > want + r * 0.5) S.late++;
            if (gap > S.longest_ms) { S.longest_ms = gap; S.longest_vb = vblank; }
        }
        g_last_ms = t_ms;
        if (render && render != g_last_render) {
            const unsigned i = (unsigned)(render % BEGIN_RING);
            const double b = B[i].ms;
            if (B[i].render == render && t_ms >= b) {
                delay = t_ms - b;
                g_delay[g_ndelay++ % SHOWN_RING] = delay;
            }
            g_last_render = render;
        }
    }
    csv_line(vblank, render, handed_ms, t_ms, gap, delay);
    host_lock_release(&L);
}

void shown_hold(int on) {
    host_lock_acquire(&L);
    g_held = on;
    g_last_ms = SHOWN_NO_TIME;
    g_nwait = 0;
    host_lock_release(&L);
}

int shown_drain(double now_ms) {
    static int on = -1;
    if (on < 0) {
        const char *e = dcrt_getenv("DCRT_QUEUE_DRAIN");
        on = !(e && e[0] == '0');
    }
    if (!on || !S.measured || S.refresh_ms <= 0) return 0;
    int go = 0;
    host_lock_acquire(&L);
    if (g_nwait >= SHOWN_WAIT && now_ms - g_drain_at >= g_drain_every) {
        double lo = 1e9;
        for (int i = 0; i < SHOWN_WAIT; i++) lo = g_wait[i] < lo ? g_wait[i] : lo;
        /* the last try did not make it shorter: seldom from now on (to about 17 minutes) */
        if (g_drain_was > 0) g_drain_every = lo > g_drain_was - S.refresh_ms * 0.5 ? g_drain_every * 4 : 1000;
        if (g_drain_every > 1e6) g_drain_every = 1e6;
        g_drain_was = 0;
        /* every one of them more than a refresh (and what the desktop needs to take it up) */
        if (lo > S.refresh_ms * 1.1 && now_ms - g_drain_at >= g_drain_every) {
            go = 1;
            g_drain_was = lo;
            g_drain_at = now_ms;
            g_nwait = 0;
            S.drained++;
        }
    }
    host_lock_release(&L);
    return go;
}

void shown_break(void) {
    host_lock_acquire(&L);
    g_nwait = 0;
    g_drain_every = FIRST;   /* another swapchain or mode: earlier tries say nothing about it */
    g_drain_was = 0;
    g_last_ms = SHOWN_NO_TIME;
    host_lock_release(&L);
}
void shown_set(double refresh_ms, int measured) {
    host_lock_acquire(&L);
    if (refresh_ms > 0) S.refresh_ms = refresh_ms;
    S.measured = measured;
    host_lock_release(&L);
}
static int cmp_d(const void *a, const void *b) {
    const double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}
void shown_get(shown_stats *s) {
    static double v[SHOWN_RING];
    host_lock_acquire(&L);
    *s = S;
    const unsigned n = g_ndelay < SHOWN_RING ? g_ndelay : SHOWN_RING;
    if (n) {
        memcpy(v, g_delay, n * sizeof *v);
        qsort(v, n, sizeof *v, cmp_d);
        s->delay_med = v[n / 2];
        s->delay_max = v[n - 1];
    }
    const unsigned nw = g_nwait < SHOWN_WAIT ? g_nwait : SHOWN_WAIT;
    if (nw) {
        memcpy(v, g_wait, nw * sizeof *v);
        qsort(v, nw, sizeof *v, cmp_d);
        s->wait_med = v[nw / 2];
    }
    host_lock_release(&L);
}
void shown_text(char *b, size_t n) {
    shown_stats s;
    shown_get(&s);
    if (!s.handed && !s.measured) snprintf(b, n, "not measured (no driver support, or no Vulkan window)");
    else
        snprintf(b, n, "%llu pictures handed over, %llu reached the display, %llu replaced before it, %llu without an answer; "
                       "%llu stayed too long, longest gap %.1f ms (vblank %llu); from the start of a drawing to the display "
                       "%.1f ms, at most %.1f (last %u), of it %.1f after the hand-over; %u left out to empty the queue; refresh %.3f ms",
                 (unsigned long long)s.handed, (unsigned long long)s.shown, (unsigned long long)s.skipped,
                 (unsigned long long)s.unsure, (unsigned long long)s.late, s.longest_ms, (unsigned long long)s.longest_vb,
                 s.delay_med, s.delay_max, g_ndelay < SHOWN_RING ? g_ndelay : SHOWN_RING, s.wait_med, s.drained, s.refresh_ms);
}
void shown_reset(void) {
    memset(&S, 0, sizeof S);
    memset(B, 0, sizeof B);
    g_last_ms = SHOWN_NO_TIME;
    g_ndelay = 0;
    g_last_render = 0;
    g_nwait = 0;
    g_drain_at = g_drain_was = 0;
    g_drain_every = FIRST;
}
