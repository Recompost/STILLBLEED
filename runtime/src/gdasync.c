/* The disc thread (gdasync.h): GD-ROM DMA reads off the emulation thread.
 *
 * One read at a time, as the drive has: hle.c submits a read when the drive
 * starts it, and releases it when it has delivered it (or aborted it, or a
 * state load replaced it).  A job holds its own staging buffer and two
 * references (the emulation thread's, the disc thread's); the last one to
 * let go frees it, so neither thread ever waits for the other.  The disc
 * thread reads in runs of up to RUN sectors through gdrom_read_sectors
 * (which serialises the image with any synchronous read: PIO and stream
 * reads, the boot's IP.BIN) and publishes the count of sectors ready from
 * the start after each run.  A run that fails is retried sector by sector,
 * so the read stops at exactly the sector a synchronous read would have
 * failed on, with the reason taken with that read.
 *
 * No read-ahead: replayed against the device (FILE_FLAG_NO_BUFFERING, the
 * attraction-1 route's 158 reads) a 64-1024-sector read-ahead cut the
 * reads' waited time by 4-21% in total, left the slowest read where it was
 * (~12 ms) and read up to 4x as much again from the drive: see timing.md. */
#include "gdasync.h"
#include "sh4rt.h"

#include <stdlib.h>
#include <string.h>

int gdasync_policy(const char *async, int headless, int deterministic) {
    if (async && *async) return atoi(async) != 0;
    return !headless && !deterministic;
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

enum { RUN = 64 };

struct gdjob {
    volatile LONG refs;
    uint32_t fad, count;
    int raw;
    uint32_t ssz;
    uint8_t *buf;
    volatile LONG ready;       /* sectors [0, ready) are in buf */
    volatile LONG failed_at;   /* the sector that failed, -1 none */
    volatile LONG fail_why;    /* its DISCIMG_ERR_* */
    volatile LONG cancel;      /* the emulation thread let go */
    int64_t t_submit;
    volatile LONG64 t_done;
};

/* The hand-off is lock-free: the emulation thread swaps the new job into
 * g_next and sets an auto-reset event; the disc thread swaps it out.  (It was
 * a critical section the disc thread also took: a disc thread preempted
 * while holding it would have held up the emulation thread's submit.) */
static gdjob *volatile g_next; /* submitted, not yet taken by the thread */
static HANDLE g_wake;
static HANDLE g_thread;
static DWORD g_thread_id;
static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;

static int64_t qpc(void) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

static void job_unref(gdjob *j) {
    if (InterlockedDecrement(&j->refs) == 0) {
        free(j->buf);
        free(j);
    }
}

static void gd_run_job(gdjob *j) {
    /* tests: a slow drive (ILLBLEED_DISC_DELAY_MS before each read) */
    const char *dl = getenv("ILLBLEED_DISC_DELAY_MS");
    if (dl && atoi(dl) > 0) Sleep((DWORD)atoi(dl));
    uint32_t i = 0;
    while (i < j->count && !j->cancel) {
        uint32_t n = j->count - i < RUN ? j->count - i : RUN;
        uint8_t *dst = j->buf + (size_t)i * j->ssz;
        if (n == 1 || gdrom_read_sectors(j->fad + i, n, dst, j->raw) != 0) {
            /* sector by sector: the read stops at the one that fails */
            uint32_t k = 0;
            int why = 0;
            for (; k < n; k++) {
                if (gdrom_read_sectors_why(j->fad + i + k, 1, dst + (size_t)k * j->ssz, j->raw, &why) != 0) break;
                InterlockedExchange(&j->ready, (LONG)(i + k + 1));
            }
            if (k < n) {
                InterlockedExchange(&j->fail_why, (LONG)why);
                InterlockedExchange(&j->failed_at, (LONG)(i + k));
                break;
            }
        }
        i += n;
        InterlockedExchange(&j->ready, (LONG)i);
    }
    InterlockedExchange64(&j->t_done, qpc());
}

static DWORD WINAPI disc_thread(LPVOID arg) {
    (void)arg;
    for (;;) {
        gdjob *j;
        while (!(j = (gdjob *)InterlockedExchangePointer((PVOID volatile *)&g_next, NULL)))
            WaitForSingleObject(g_wake, INFINITE);
        if (!j->cancel) gd_run_job(j);
        job_unref(j);
    }
}

static BOOL CALLBACK start_thread(PINIT_ONCE o, PVOID p, PVOID *ctx) {
    (void)o; (void)p; (void)ctx;
    g_wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (g_wake) g_thread = CreateThread(NULL, 0, disc_thread, NULL, 0, &g_thread_id);
    /* mostly waiting on the drive; when it has work the game is waiting for it */
    if (g_thread) SetThreadPriority(g_thread, THREAD_PRIORITY_ABOVE_NORMAL);
    return TRUE;
}

gdjob *gdasync_submit(uint32_t fad, uint32_t count, int raw) {
    InitOnceExecuteOnce(&g_once, start_thread, NULL, NULL);
    if (!g_thread || !count) return NULL;
    gdjob *j = (gdjob *)calloc(1, sizeof *j);
    if (!j) return NULL;
    j->ssz = raw ? 2352u : 2048u;
    j->buf = (uint8_t *)malloc((size_t)count * j->ssz);
    if (!j->buf) { free(j); return NULL; }
    j->fad = fad;
    j->count = count;
    j->raw = raw;
    j->failed_at = -1;
    j->refs = 2;
    j->t_submit = qpc();
    /* an older job not yet taken: one read at a time, so it was released */
    gdjob *old = (gdjob *)InterlockedExchangePointer((PVOID volatile *)&g_next, j);
    if (old) job_unref(old);
    SetEvent(g_wake);
    return j;
}

uint32_t gdasync_fad(const gdjob *j) { return j->fad; }
uint32_t gdasync_count(const gdjob *j) { return j->count; }
int gdasync_raw(const gdjob *j) { return j->raw; }

int gdasync_settled(gdjob *j, uint32_t n, int32_t *failed_at) {
    /* failed_at is published after ready, so a failure seen here comes with
     * every sector before it */
    LONG f = InterlockedCompareExchange(&j->failed_at, 0, 0);
    LONG r = InterlockedCompareExchange(&j->ready, 0, 0);
    *failed_at = f;
    if (f >= 0 && (uint32_t)f < n) return (uint32_t)r >= (uint32_t)f;
    return (uint32_t)r >= n;
}

const uint8_t *gdasync_sector(const gdjob *j, uint32_t i) { return j->buf + (size_t)i * j->ssz; }
int gdasync_fail_why(gdjob *j) { return (int)InterlockedCompareExchange(&j->fail_why, 0, 0); }

double gdasync_host_ms(const gdjob *j) {
    int64_t t = (int64_t)InterlockedCompareExchange64((volatile LONG64 *)&j->t_done, 0, 0);
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return t ? (double)(t - j->t_submit) * 1000.0 / (double)f.QuadPart : 0.0;
}

void gdasync_release(gdjob *j) {
    if (!j) return;
    InterlockedExchange(&j->cancel, 1);
    job_unref(j);
}

int gdasync_on_thread(void) { return g_thread && GetCurrentThreadId() == g_thread_id; }

#else   /* no thread: every read is synchronous */
gdjob *gdasync_submit(uint32_t fad, uint32_t count, int raw) { (void)fad; (void)count; (void)raw; return NULL; }
uint32_t gdasync_fad(const gdjob *j) { (void)j; return 0; }
uint32_t gdasync_count(const gdjob *j) { (void)j; return 0; }
int gdasync_raw(const gdjob *j) { (void)j; return 0; }
int gdasync_settled(gdjob *j, uint32_t n, int32_t *failed_at) { (void)j; (void)n; *failed_at = -1; return 1; }
const uint8_t *gdasync_sector(const gdjob *j, uint32_t i) { (void)j; (void)i; return NULL; }
int gdasync_fail_why(gdjob *j) { (void)j; return 0; }
double gdasync_host_ms(const gdjob *j) { (void)j; return 0; }
void gdasync_release(gdjob *j) { (void)j; }
int gdasync_on_thread(void) { return 0; }
#endif
