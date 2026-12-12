/* Bug reports (bugreport.h): F12, Settings > Help, the input-script item
 * `bugreport` or ILLBLEED_BUGREPORT_AT=<vblank>.
 *
 * Emulation thread (bugreport_vblank at the start of pvr_vblank): creates the
 * folder, asks for a save state into it (sh4rt_ss_request: taken at the next
 * safe point and coded and written by the savestate writer thread, as F5
 * does), copies what belongs to the emulation thread (input ring, options,
 * frame-time data, place in the game, display state) and asks pvr_vblank for
 * the presented picture (bugreport_frame).  Then a worker thread writes the
 * PNG, system.txt and the rest, waits for the save state, copies the log
 * last (so it includes the save) and posts the result, which the next
 * vblank shows as a toast.  Nothing is uploaded.
 *
 * Privacy: every text file and the issue URL's values go through
 * bugrep_redact_names (the profile folder in its ANSI and UTF-8 forms, any
 * <drive>\Users\<name> also in MSYS / WSL form, and <root>home\<name>, become
 * %USERPROFILE%; the account and profile names as a folder of another rooted
 * path become %USERNAME%; bugreport.h).  system.txt names no user,
 * computer or device path. */
#include "bugreport.h"
#include "aica.h"
#include "display.h"
#include "hostopt.h"
#include "input_script.h"
#include "pvr.h"
#include "rendersel.h"
#include "savestate.h"
#include "sh4rt.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t hostprof_session_copy(float **work, float **interval, uint64_t *from_vblank);   /* spg.c */

/* ------------------------------------------------------------------------
 * Input ring: port A as the game saw it, one entry per change
 * ---------------------------------------------------------------------- */
#define IN_RING   16384
#define IN_WINDOW 3600   /* vblanks kept in a report: 60 s */
typedef struct { uint64_t v; ins_pad p; } in_ent;
static in_ent g_in[IN_RING];
static uint64_t g_in_n;

static int pad_same(const ins_pad *a, const ins_pad *b) {
    return a->buttons == b->buttons && a->lt == b->lt && a->rt == b->rt && a->x == b->x && a->y == b->y;
}
static int pad_idle(const ins_pad *p) { return !p->buttons && !p->lt && !p->rt && p->x == 0x80 && p->y == 0x80; }

void bugreport_input_feed(uint64_t v, uint32_t buttons, uint8_t lt, uint8_t rt, uint8_t x, uint8_t y) {
    ins_pad p;
    p.buttons = buttons;
    p.lt = lt;
    p.rt = rt;
    p.x = x;
    p.y = y;
    if (g_in_n) {
        in_ent *e = &g_in[(g_in_n - 1) % IN_RING];
        if (pad_same(&e->p, &p)) return;
        if (e->v == v) { e->p = p; return; }   /* several polls in one vblank: the last one wins */
    }
    in_ent *e = &g_in[g_in_n % IN_RING];
    e->v = v;
    e->p = p;
    g_in_n++;
}

/* the last IN_WINDOW vblanks up to `now` as input-script lines (malloc'd) */
static char *input_text(uint64_t now) {
    size_t cap = 4096 + 96 * (size_t)(g_in_n < IN_RING ? g_in_n : IN_RING), n = 0;
    char *out = (char *)malloc(cap);
    if (!out) return NULL;
    uint64_t from = now > IN_WINDOW ? now - IN_WINDOW : 0;
    /* oldest entry of this timeline inside the window (a state load sets the
     * vblank count back: entries before it belong to another timeline) */
    uint64_t first = g_in_n, avail = g_in_n < IN_RING ? g_in_n : IN_RING;
    for (uint64_t k = 0; k < avail; k++) {
        uint64_t i = g_in_n - 1 - k;
        const in_ent *e = &g_in[i % IN_RING];
        if (e->v > now) break;
        if (k && e->v > g_in[(i + 1) % IN_RING].v) break;
        first = i;
        if (e->v <= from) break;
    }
    n += (size_t)snprintf(out + n, cap - n,
        "# STILLBLEED bug report: controller input (port A) of the last %d s before the report, as the game\n"
        "# saw it, in the input-script format (runtime/src/input_script.h):\n"
        "#   <vblank> <buttons> <frames> [x= y= lt= rt=]\n"
        "# Times are this session's vblank numbers; the report was made at vblank %llu.  Idle stretches\n"
        "# have no line.  The save state in this folder is taken at the END of this input, so the lines\n"
        "# show what was pressed before the problem; replaying them needs a state saved at or before the\n"
        "# first line's vblank (ILLBLEED_INPUT_SCRIPT=input.txt with ILLBLEED_LOADSTATE=<that state>).\n",
        IN_WINDOW / 60, (unsigned long long)now);
    int lines = 0;
    for (uint64_t i = first; i < g_in_n; i++) {
        const in_ent *e = &g_in[i % IN_RING];
        uint64_t start = e->v < from ? from : e->v;
        uint64_t end = i + 1 < g_in_n ? g_in[(i + 1) % IN_RING].v : now + 1;
        if (pad_idle(&e->p) || end <= start) continue;
        char line[256];
        ins_format(line, sizeof line, start, end - start, &e->p);
        if (n + strlen(line) + 2 >= cap) break;
        n += (size_t)snprintf(out + n, cap - n, "%s\n", line);
        lines++;
    }
    if (!lines) snprintf(out + n, cap - n, "# (no input in this window)\n");
    return out;
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <shellapi.h>

void overlay_message(const char *msg);   /* overlay.cpp: a toast */

/* ------------------------------------------------------------------------
 * The job: what the emulation thread hands the worker
 * ---------------------------------------------------------------------- */
typedef struct {
    char dir[1024], name[64], why[32], state[1100];
    SYSTEMTIME when;
    uint64_t vblank;
    double t0;                              /* QPC ms at the start */
    double hold_ms;                         /* emulation thread time spent on the snapshot */
    uint32_t *px;                           /* the picture */
    int w, h;
    char frame_what[96];
    char *input, *settings;
    char ini[1024];
    /* place in the game */
    char area[32];
    uint32_t stage;
    float x, y, z;
    int in_scene, cam_mode, character, monitor, assists;
    /* frame times */
    float *work, *interval;
    size_t nsum;
    uint64_t sum_from;
    hostprof_frame hist[HOSTPROF_HISTORY];
    int nhist;
    uint64_t underruns, dropped;
    audio_out_detail ad;
    /* display and renderer */
    int dmode, dw, dh, dhz, window;
    char renderer[160], aa[32];
    char presenter[288];             /* pvr_presenter_text: what shows the picture */
    unsigned scale, scale_setting;
    float wide;
    /* for the GitHub issue form (filled by system_text and perf_summary) */
    char os[200], cpu[220], gpu[300], ram[48], perf[400], launcher[64];
    int with_state;                         /* the zip includes the save state (opt-in) */
} bug_job;

static volatile LONG g_requested;
static char g_req_why[32];
static volatile LONG g_busy;                /* from the start of a report until its toast */
static volatile LONG g_done;                /* the worker finished: g_done_msg to show */
static char g_done_msg[1400];
static bug_job *g_job;                      /* waiting for its frame (emulation thread) */
static HANDLE g_worker;
static volatile LONG g_exiting;
static uint64_t g_at = ~0ull;               /* ILLBLEED_BUGREPORT_AT */
static int g_init;

static double br_now_ms(void) {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)f.QuadPart;
}

void bugreport_request(const char *why) {
    snprintf(g_req_why, sizeof g_req_why, "%s", why ? why : "request");
    InterlockedExchange(&g_requested, 1);
}
int bugreport_busy(void) { return g_busy != 0 || g_requested != 0; }

/* ------------------------------------------------------------------------
 * Files
 * ---------------------------------------------------------------------- */
/* every form of the user's names (USERPROFILE and USERNAME, ANSI and UTF-8;
 * bugreport.h): read on the worker thread for each report */
static const bugrep_names *names(void) {
    static bugrep_names nm;
    bugrep_names_from_env(&nm);
    return &nm;
}

/* text through the redaction into a file; 1 on success */
static int write_redacted(const char *dir, const char *file, const char *text) {
    char path[1200];
    snprintf(path, sizeof path, "%s\\%s", dir, file);
    size_t n = strlen(text), cap = n * 6 + 64;   /* a 2-letter user name grows 5x as %USERNAME% */
    char *r = (char *)malloc(cap);
    if (!r) return 0;
    size_t rn = bugrep_redact_names(text, names(), r, cap);
    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(r, 1, rn, f) == rn;
    if (f && fclose(f) != 0) ok = 0;
    free(r);
    return ok;
}

static int write_bytes(const char *dir, const char *file, const void *p, size_t n) {
    char path[1200];
    snprintf(path, sizeof path, "%s\\%s", dir, file);
    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(p, 1, n, f) == n;
    if (f && fclose(f) != 0) ok = 0;
    return ok;
}

/* a growing text buffer */
typedef struct { char *p; size_t n, cap; } sbuf;
static void sb_printf(sbuf *b, const char *fmt, ...) {
    va_list ap;
    for (;;) {
        size_t room = b->cap - b->n;
        va_start(ap, fmt);
        int k = b->p ? vsnprintf(b->p + b->n, room, fmt, ap) : -1;
        va_end(ap);
        if (k >= 0 && (size_t)k < room) { b->n += (size_t)k; return; }
        size_t nc = b->cap ? b->cap * 2 : 4096;
        if (k >= 0 && nc < b->n + (size_t)k + 1) nc = b->n + (size_t)k + 1024;
        char *q = (char *)realloc(b->p, nc);
        if (!q) return;
        b->p = q;
        b->cap = nc;
    }
}

static void mkdirs(const char *path) {
    char t[1024];
    snprintf(t, sizeof t, "%s", path);
    for (char *p = t + 1; *p; p++) {
        if ((*p == '\\' || *p == '/') && p[-1] != ':') {
            char c = *p;
            *p = 0;
            CreateDirectoryA(t, NULL);
            *p = c;
        }
    }
    CreateDirectoryA(t, NULL);
}

static void br_dir_of(const char *path, char *out, size_t cap) {
    snprintf(out, cap, "%s", path);
    char *s = strrchr(out, '\\'), *s2 = strrchr(out, '/');
    if (s2 > s) s = s2;
    if (s) *s = 0;
    else snprintf(out, cap, ".");
}

/* where reports go (bugreport.h) */
void bugreport_dir(char *out, size_t cap) {
    const char *e = getenv("ILLBLEED_BUGREPORT_DIR");
    if (e && *e) { snprintf(out, cap, "%s", e); return; }
    char d[1024];
    const char *vmu = getenv("ILLBLEED_VMU");
    if (vmu && *vmu) br_dir_of(vmu, d, sizeof d);
    else {
        char exe[1024];
        DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
        if (n == 0 || n >= sizeof exe) snprintf(exe, sizeof exe, ".\\x");
        br_dir_of(exe, d, sizeof d);
    }
    snprintf(out, cap, "%s\\bugreports", d);
}

/* ------------------------------------------------------------------------
 * system.txt
 * ---------------------------------------------------------------------- */
static int reg_str(const char *key, const char *val, char *out, DWORD cap) {
    DWORD sz = cap;
    out[0] = 0;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, key, val, RRF_RT_REG_SZ, NULL, out, &sz) != ERROR_SUCCESS) { out[0] = 0; return 0; }
    return 1;
}
static int reg_dword(const char *key, const char *val, DWORD *out) {
    DWORD sz = sizeof *out;
    return RegGetValueA(HKEY_LOCAL_MACHINE, key, val, RRF_RT_REG_DWORD, NULL, out, &sz) == ERROR_SUCCESS;
}

static void trim_spaces(char *s) {
    char *p = s;
    while (*p == ' ') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && s[n - 1] == ' ') s[--n] = 0;
}

static void sys_windows(sbuf *b, bug_job *j) {
    typedef LONG(WINAPI * rtl_fn)(OSVERSIONINFOEXW *);
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    rtl_fn rtl = nt ? (rtl_fn)(void (*)(void))GetProcAddress(nt, "RtlGetVersion") : NULL;
    OSVERSIONINFOEXW vi;
    memset(&vi, 0, sizeof vi);
    vi.dwOSVersionInfoSize = sizeof vi;
    if (rtl) rtl(&vi);
    const char *cv = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    char product[128], disp[64], name[160];
    DWORD ubr = 0;
    reg_str(cv, "ProductName", product, sizeof product);
    if (!reg_str(cv, "DisplayVersion", disp, sizeof disp)) reg_str(cv, "ReleaseId", disp, sizeof disp);
    reg_dword(cv, "UBR", &ubr);
    bugrep_windows_name(product, vi.dwBuildNumber, name, sizeof name);
    snprintf(j->os, sizeof j->os, "%s%s%s (build %lu.%lu)", name, disp[0] ? " " : "", disp, (unsigned long)vi.dwBuildNumber, (unsigned long)ubr);
    sb_printf(b, "Windows:     %s%s%s, version %lu.%lu build %lu.%lu%s\n", name, disp[0] ? " " : "", disp,
              (unsigned long)vi.dwMajorVersion, (unsigned long)vi.dwMinorVersion, (unsigned long)vi.dwBuildNumber,
              (unsigned long)ubr, sizeof(void *) == 8 ? ", 64-bit" : "");
    typedef const char *(*wine_fn)(void);
    wine_fn wine = nt ? (wine_fn)(void (*)(void))GetProcAddress(nt, "wine_get_version") : NULL;
    if (wine) {
        sb_printf(b, "Wine:        %s (Proton / Wine, not Windows)\n", wine());
        size_t l = strlen(j->os);
        snprintf(j->os + l, sizeof j->os - l, " on Wine %s", wine());
    }
}

static void sys_cpu_ram(sbuf *b, bug_job *j) {
    char cpu[160] = "";
    DWORD mhz = 0;
    const char *ck = "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    reg_str(ck, "ProcessorNameString", cpu, sizeof cpu);
    reg_dword(ck, "~MHz", &mhz);
    trim_spaces(cpu);
    int cores = 0, threads = 0, eff[4] = {0, 0, 0, 0}, maxeff = 0;
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, NULL, &len);
    uint8_t *buf = len ? (uint8_t *)malloc(len) : NULL;
    if (buf && GetLogicalProcessorInformationEx(RelationProcessorCore, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf, &len)) {
        for (DWORD at = 0; at < len;) {
            PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX p = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)(buf + at);
            if (p->Relationship == RelationProcessorCore) {
                cores++;
                for (WORD g = 0; g < p->Processor.GroupCount; g++) {
                    KAFFINITY m = p->Processor.GroupMask[g].Mask;
                    while (m) { threads += (int)(m & 1); m >>= 1; }
                }
                /* EfficiencyClass: the byte after Flags (not in every SDK's headers) */
                int ec = ((const BYTE *)&p->Processor.Flags)[1];
                if (ec >= 0 && ec < 4) eff[ec]++;
                if (ec > maxeff && ec < 4) maxeff = ec;
            }
            if (!p->Size) break;
            at += p->Size;
        }
    }
    free(buf);
    sb_printf(b, "CPU:         %s", cpu[0] ? cpu : "(unknown)");
    if (mhz) sb_printf(b, ", %lu MHz", (unsigned long)mhz);
    sb_printf(b, "\n             %d cores, %d threads", cores, threads);
    if (maxeff > 0) sb_printf(b, " (hybrid: %d performance, %d efficiency cores)", eff[maxeff], cores - eff[maxeff]);
    snprintf(j->cpu, sizeof j->cpu, "%s (%d cores, %d threads)", cpu[0] ? cpu : "unknown", cores, threads);
    sb_printf(b, "\n");
    MEMORYSTATUSEX ms;
    memset(&ms, 0, sizeof ms);
    ms.dwLength = sizeof ms;
    if (GlobalMemoryStatusEx(&ms)) {
        char t[32], a[32];
        bugrep_bytes(ms.ullTotalPhys, t, sizeof t);
        bugrep_bytes(ms.ullAvailPhys, a, sizeof a);
        sb_printf(b, "RAM:         %s (%s free at the time of the report)\n", t, a);
        snprintf(j->ram, sizeof j->ram, "%s", t);
    }
}

static void sys_gpu(sbuf *b, bug_job *j) {
    pvr_vk_handles h;
    if (pvr_vk_get_handles(&h) && h.get_instance_proc) {
        PFN_vkGetPhysicalDeviceProperties2 props2 =
            (PFN_vkGetPhysicalDeviceProperties2)(void (*)(void))h.get_instance_proc(h.instance, "vkGetPhysicalDeviceProperties2");
        PFN_vkGetPhysicalDeviceMemoryProperties memp =
            (PFN_vkGetPhysicalDeviceMemoryProperties)(void (*)(void))h.get_instance_proc(h.instance, "vkGetPhysicalDeviceMemoryProperties");
        VkPhysicalDeviceDriverProperties drv;
        memset(&drv, 0, sizeof drv);
        drv.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
        VkPhysicalDeviceProperties2 pr;
        memset(&pr, 0, sizeof pr);
        pr.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
        pr.pNext = &drv;
        if (props2) {
            props2((VkPhysicalDevice)h.phys, &pr);
            const VkPhysicalDeviceProperties *p = &pr.properties;
            char dv[48];
            bugrep_vk_driver_version(p->vendorID, p->driverVersion, dv, sizeof dv);
            sb_printf(b, "GPU:         %s (vendor 0x%04X, device 0x%04X)\n", p->deviceName, p->vendorID, p->deviceID);
            int same = !strcmp(drv.driverInfo, dv);
            sb_printf(b, "Driver:      %s %s%s%s%s, Vulkan %u.%u.%u\n", drv.driverName[0] ? drv.driverName : "?",
                      drv.driverInfo[0] ? drv.driverInfo : dv, same || !drv.driverInfo[0] ? "" : " (driver version ",
                      same || !drv.driverInfo[0] ? "" : dv, same || !drv.driverInfo[0] ? "" : ")", VK_API_VERSION_MAJOR(p->apiVersion),
                      VK_API_VERSION_MINOR(p->apiVersion), VK_API_VERSION_PATCH(p->apiVersion));
            snprintf(j->gpu, sizeof j->gpu, "%s, driver %s (%s)", p->deviceName, drv.driverInfo[0] ? drv.driverInfo : dv, drv.driverName[0] ? drv.driverName : "Vulkan");
        }
        if (memp) {
            VkPhysicalDeviceMemoryProperties mp;
            memset(&mp, 0, sizeof mp);
            memp((VkPhysicalDevice)h.phys, &mp);
            uint64_t vram = 0;
            for (uint32_t i = 0; i < mp.memoryHeapCount; i++)
                if ((mp.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) && mp.memoryHeaps[i].size > vram) vram = mp.memoryHeaps[i].size;
            char t[32];
            bugrep_bytes(vram, t, sizeof t);
            sb_printf(b, "VRAM:        %s (largest device-local heap)\n", t);
        }
    } else {
        sb_printf(b, "GPU:         no Vulkan device in use (software renderer)\n");
    }
    sb_printf(b, "Presenter:   %s\n", j->presenter);
    sb_printf(b, "Renderer:    %s", j->renderer);
    if (j->scale) sb_printf(b, ", internal resolution %ux (%s), anti-aliasing %s", j->scale, j->scale_setting ? "set" : "auto", j->aa);
    sb_printf(b, ", aspect %.4f\n", 4.0 / 3.0 * j->wide);
    /* every display adapter Windows knows (laptops: integrated + discrete) */
    char seen[8][128];
    int nseen = 0;
    DISPLAY_DEVICEA dd;
    for (DWORD i = 0; nseen < 8; i++) {
        memset(&dd, 0, sizeof dd);
        dd.cb = sizeof dd;
        if (!EnumDisplayDevicesA(NULL, i, &dd, 0)) break;
        if (dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) continue;
        int dup = 0;
        for (int k = 0; k < nseen; k++) dup |= !strcmp(seen[k], dd.DeviceString);
        if (dup || !dd.DeviceString[0]) continue;
        snprintf(seen[nseen++], sizeof seen[0], "%s", dd.DeviceString);
    }
    for (int k = 0; k < nseen; k++) sb_printf(b, "%s %s\n", k ? "            " : "Adapters:   ", seen[k]);
    if (!j->gpu[0] && nseen) snprintf(j->gpu, sizeof j->gpu, "%s (software renderer: no Vulkan device)", seen[0]);
}

static BOOL CALLBACK monitor_cb(HMONITOR m, HDC dc, LPRECT r, LPARAM lp) {
    (void)dc;
    (void)r;
    sbuf *b = (sbuf *)lp;
    MONITORINFOEXA mi;
    memset(&mi, 0, sizeof mi);
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(m, (MONITORINFO *)&mi)) return TRUE;
    DEVMODEA dm;
    memset(&dm, 0, sizeof dm);
    dm.dmSize = sizeof dm;
    EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm);
    DISPLAY_DEVICEA mon;
    memset(&mon, 0, sizeof mon);
    mon.cb = sizeof mon;
    EnumDisplayDevicesA(mi.szDevice, 0, &mon, 0);
    char adapter[128] = "";
    DISPLAY_DEVICEA ad;
    for (DWORD i = 0;; i++) {
        memset(&ad, 0, sizeof ad);
        ad.cb = sizeof ad;
        if (!EnumDisplayDevicesA(NULL, i, &ad, 0)) break;
        if (!strcmp(ad.DeviceName, mi.szDevice)) { snprintf(adapter, sizeof adapter, "%s", ad.DeviceString); break; }
    }
    sb_printf(b, "             %lux%lu at %lu Hz, %lu-bit%s - %s on %s\n", (unsigned long)dm.dmPelsWidth,
              (unsigned long)dm.dmPelsHeight, (unsigned long)dm.dmDisplayFrequency, (unsigned long)dm.dmBitsPerPel,
              (mi.dwFlags & MONITORINFOF_PRIMARY) ? " (primary)" : "", mon.DeviceString[0] ? mon.DeviceString : "monitor",
              adapter[0] ? adapter : "?");
    return TRUE;
}

static void sys_display(sbuf *b, const bug_job *j) {
    sb_printf(b, "Displays:\n");
    EnumDisplayMonitors(NULL, NULL, monitor_cb, (LPARAM)b);
    if (j->window)
        sb_printf(b, "Game:        %s, %dx%d", dm_mode_names[j->dmode >= 0 && j->dmode < 3 ? j->dmode : 0], j->dw, j->dh);
    else
        sb_printf(b, "Game:        headless (no window)");
    if (j->window && j->dhz) sb_printf(b, " at %d Hz", j->dhz);
    sb_printf(b, ", VSync %s\n", g_hostopt.vsync ? "on" : "off");
}

/* XInput's capabilities structure, declared here (no xinput.h dependency) */
typedef struct {
    BYTE type, subtype;
    WORD flags;
    BYTE pad[12];          /* XINPUT_GAMEPAD */
    WORD vib[2];           /* XINPUT_VIBRATION */
} xi_caps;
typedef struct { BYTE type, level; } xi_battery;

static void sys_controllers(sbuf *b) {
    sb_printf(b, "Controllers:\n");
    HMODULE xi = LoadLibraryA("xinput1_4.dll");
    if (!xi) xi = LoadLibraryA("xinput9_1_0.dll");
    typedef DWORD(WINAPI * caps_fn)(DWORD, DWORD, xi_caps *);
    typedef DWORD(WINAPI * bat_fn)(DWORD, BYTE, xi_battery *);
    caps_fn caps = xi ? (caps_fn)(void (*)(void))GetProcAddress(xi, "XInputGetCapabilities") : NULL;
    bat_fn bat = xi ? (bat_fn)(void (*)(void))GetProcAddress(xi, "XInputGetBatteryInformation") : NULL;
    int nxi = 0;
    static const char *const sub[] = {"unknown", "gamepad", "wheel", "arcade stick", "flight stick", "dance pad",
                                      "guitar", "guitar", "drum kit", "?", "?", "guitar (bass)", "?", "?", "?", "?",
                                      "?", "?", "?", "arcade pad"};
    for (DWORD u = 0; caps && u < 4; u++) {
        xi_caps c;
        memset(&c, 0, sizeof c);
        if (caps(u, 0, &c) != ERROR_SUCCESS) continue;
        nxi++;
        const char *s = c.subtype < sizeof sub / sizeof sub[0] ? sub[c.subtype] : "?";
        sb_printf(b, "             XInput slot %lu: %s%s", (unsigned long)u, s, (c.flags & 0x0004) ? ", wireless" : "");
        xi_battery bt;
        if (bat && bat(u, 0, &bt) == ERROR_SUCCESS) {
            static const char *const bty[] = {"disconnected", "wired", "alkaline battery", "NiMH battery"};
            static const char *const lvl[] = {"empty", "low", "medium", "full"};
            if (bt.type >= 2 && bt.type <= 3) sb_printf(b, ", %s %s", bty[bt.type], lvl[bt.level & 3]);
        }
        sb_printf(b, "%s\n", nxi == 1 ? " (the game reads this one: player 1)" : "");
    }
    if (!caps) sb_printf(b, "             XInput not available\n");
    else if (!nxi) sb_printf(b, "             no XInput controller connected\n");
    /* HID game controllers (also those XInput does not see: DualShock,
     * DualSense, Switch Pro, generic pads); names only, no device paths */
    typedef BOOLEAN(WINAPI * hidstr_fn)(HANDLE, PVOID, ULONG);
    HMODULE hid = LoadLibraryA("hid.dll");
    hidstr_fn prod = hid ? (hidstr_fn)(void (*)(void))GetProcAddress(hid, "HidD_GetProductString") : NULL;
    UINT n = 0;
    GetRawInputDeviceList(NULL, &n, sizeof(RAWINPUTDEVICELIST));
    RAWINPUTDEVICELIST *list = n ? (RAWINPUTDEVICELIST *)calloc(n, sizeof *list) : NULL;
    if (list && GetRawInputDeviceList(list, &n, sizeof *list) != (UINT)-1) {
        char seen[16][160];
        int nseen = 0;
        for (UINT i = 0; i < n; i++) {
            if (list[i].dwType != RIM_TYPEHID) continue;
            RID_DEVICE_INFO info;
            memset(&info, 0, sizeof info);
            info.cbSize = sizeof info;
            UINT sz = sizeof info;
            if (GetRawInputDeviceInfoA(list[i].hDevice, RIDI_DEVICEINFO, &info, &sz) == (UINT)-1) continue;
            if (info.hid.usUsagePage != 1 || (info.hid.usUsage != 4 && info.hid.usUsage != 5 && info.hid.usUsage != 8)) continue;
            char name[512];
            UINT nl = sizeof name;
            if (GetRawInputDeviceInfoA(list[i].hDevice, RIDI_DEVICENAME, name, &nl) == (UINT)-1) name[0] = 0;
            name[sizeof name - 1] = 0;
            int is_xi = strstr(name, "IG_") != NULL;
            char product[128] = "";
            if (prod && name[0]) {
                HANDLE hd = CreateFileA(name, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
                if (hd != INVALID_HANDLE_VALUE) {
                    WCHAR w[128];
                    memset(w, 0, sizeof w);
                    if (prod(hd, w, sizeof w - sizeof(WCHAR)))
                        WideCharToMultiByte(CP_UTF8, 0, w, -1, product, (int)sizeof product, NULL, NULL);
                    CloseHandle(hd);
                }
            }
            char line[160];
            snprintf(line, sizeof line, "HID %s %04lX:%04lX %s%s", info.hid.usUsage == 5 ? "gamepad" : info.hid.usUsage == 4 ? "joystick" : "controller",
                     (unsigned long)info.hid.dwVendorId, (unsigned long)info.hid.dwProductId,
                     product[0] ? product : "(no name)", is_xi ? " (XInput)" : " (not XInput: the game does not read it)");
            int dup = 0;
            for (int k = 0; k < nseen; k++) dup |= !strcmp(seen[k], line);
            if (dup || nseen >= 16) continue;
            snprintf(seen[nseen++], sizeof seen[0], "%s", line);
            sb_printf(b, "             %s\n", line);
        }
    }
    free(list);
    sb_printf(b, "             keyboard: always read while the game window has the focus\n");
    if (hid) FreeLibrary(hid);
    if (xi) FreeLibrary(xi);
}

static void sys_audio(sbuf *b, const bug_job *j) {
    const char *e = getenv("ILLBLEED_AUDIO");
    sb_printf(b, "Audio:       %s, target latency %.0f ms, rate adjustment %d ppm, %llu underruns, %llu frames dropped\n",
              j->ad.null_device ? "null device (silent)" : (e && e[0] == '0' && !e[1]) ? "off (ILLBLEED_AUDIO=0)" : "WASAPI shared",
              j->ad.target_ms, (int)j->ad.rate_adj_ppm, (unsigned long long)j->underruns, (unsigned long long)j->dropped);
}

static char *system_text(bug_job *j) {
    sbuf b = {0, 0, 0};
    char exe[1024] = "";
    GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
    sb_printf(&b, "STILLBLEED system information (bug report %s)\n\n", j->name);
    sb_printf(&b, "STILLBLEED:  %s\n", stillbleed_build_info);
    sb_printf(&b, "Executable:  %s\n", exe);
#if defined(__clang__)
    sb_printf(&b, "Compiler:    clang %d.%d.%d%s\n", __clang_major__, __clang_minor__, __clang_patchlevel__,
#if defined(__MINGW32__)
              " (mingw)"
#else
              " (clang-cl)"
#endif
    );
#endif
    sys_windows(&b, j);
    sys_cpu_ram(&b, j);
    sys_gpu(&b, j);
    sys_display(&b, j);
    sys_controllers(&b);
    sys_audio(&b, j);
    return b.p;
}

/* ------------------------------------------------------------------------
 * report.txt
 * ---------------------------------------------------------------------- */
static int cmp_f(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

static void perf_summary(sbuf *b, bug_job *j) {
    double field = hostprof_field_ms(), over_pct = 0;
    float sw99 = 0, si99 = 0, simax = 0, rw99 = 0, ri99 = 0;
    uint32_t ur_recent = 0;
    if (j->nsum >= 2) {
        qsort(j->work, j->nsum, sizeof(float), cmp_f);
        qsort(j->interval, j->nsum, sizeof(float), cmp_f);
        sw99 = bugrep_pct(j->work, j->nsum, .99);
        si99 = bugrep_pct(j->interval, j->nsum, .99);
        simax = j->interval[j->nsum - 1];
        sb_printf(b, "This session (%zu vblanks from %llu; the field is %.2f ms):\n", j->nsum, (unsigned long long)j->sum_from, field);
        sb_printf(b, "  work per vblank      p50 %.2f  p95 %.2f  p99 %.2f  max %.2f ms\n", bugrep_pct(j->work, j->nsum, .5),
                  bugrep_pct(j->work, j->nsum, .95), sw99, j->work[j->nsum - 1]);
        sb_printf(b, "  interval (pacing)    p50 %.2f  p95 %.2f  p99 %.2f  max %.2f ms\n", bugrep_pct(j->interval, j->nsum, .5),
                  bugrep_pct(j->interval, j->nsum, .95), si99, simax);
        size_t over = 0;
        for (size_t i = 0; i < j->nsum; i++) over += j->work[i] > field;
        over_pct = 100.0 * (double)over / (double)j->nsum;
        sb_printf(b, "  vblanks over the field budget: %zu (%.2f%%)\n", over, over_pct);
    } else {
        sb_printf(b, "This session: no frame-time data yet.\n");
    }
    if (j->nhist >= 2) {
        float w[HOSTPROF_HISTORY], iv[HOSTPROF_HISTORY];
        double lag = 0;
        for (int i = 0; i < j->nhist; i++) {
            w[i] = j->hist[i].work;
            iv[i] = j->hist[i].interval;
            if (j->hist[i].lag > lag) lag = j->hist[i].lag;
        }
        qsort(w, (size_t)j->nhist, sizeof(float), cmp_f);
        qsort(iv, (size_t)j->nhist, sizeof(float), cmp_f);
        ur_recent = j->hist[j->nhist - 1].underruns - j->hist[0].underruns;
        rw99 = bugrep_pct(w, (size_t)j->nhist, .99);
        ri99 = bugrep_pct(iv, (size_t)j->nhist, .99);
        sb_printf(b, "Last %d vblanks (%.1f s) before the report:\n", j->nhist, j->nhist / 59.94);
        sb_printf(b, "  work p50 %.2f  p99 %.2f  max %.2f ms; interval p50 %.2f  p99 %.2f  max %.2f ms; "
                     "up to %.1f ms behind real time\n",
                  bugrep_pct(w, (size_t)j->nhist, .5), rw99, w[j->nhist - 1], bugrep_pct(iv, (size_t)j->nhist, .5), ri99,
                  iv[j->nhist - 1], lag);
        sb_printf(b, "  audio underruns in this window: %u\n", ur_recent);
    }
    sb_printf(b, "Audio underruns since start: %llu (frames dropped: %llu; target latency now %.0f ms)\n",
              (unsigned long long)j->underruns, (unsigned long long)j->dropped, j->ad.target_ms);
    sb_printf(b, "(Speed problems show as work over the field budget; sync problems as intervals far from the field\n"
                 " with normal work, or underruns with low work.  log.txt has the [frametime], [audio] and [aica] lines.)\n");
    snprintf(j->perf, sizeof j->perf,
             "session: work p99 %.2f ms, interval p99 %.2f / max %.2f ms, %.2f%% of vblanks over the %.2f ms field; "
             "last %.0f s: work p99 %.2f, interval p99 %.2f ms, %u underruns; underruns since start %llu",
             sw99, si99, simax, over_pct, field, j->nhist / 59.94, rw99, ri99, ur_recent, (unsigned long long)j->underruns);
}

static char *report_text(bug_job *j, const char *files, int state_ok, int state_in_zip, const char *log_note) {
    sbuf b = {0, 0, 0};
    const SYSTEMTIME *t = &j->when;
    sb_printf(&b, "STILLBLEED bug report\n=====================\n\n");
    sb_printf(&b, "Please answer the three questions below (here, or in the GitHub issue form:\n"
                  "Settings (F1) > Help > \"Open a bug report on GitHub\"), then send %s.zip\n"
                  "(see \"Reporting bugs\" in README.md).\n\n", j->name);
    sb_printf(&b, "1. What happened?\n\n\n\n");
    sb_printf(&b, "2. What did you expect to happen?\n\n\n\n");
    sb_printf(&b, "3. Can you make it happen again? (always / sometimes / once) If so, how?\n\n\n\n");
    sb_printf(&b, "-----------------------------------------------------------------------------\n");
    sb_printf(&b, "Created:     %04d-%02d-%02d %02d:%02d:%02d (local time), from %s\n", t->wYear, t->wMonth, t->wDay, t->wHour,
              t->wMinute, t->wSecond, j->why);
    sb_printf(&b, "Version:     %s\n", stillbleed_build_info);
    if (j->launcher[0]) sb_printf(&b, "Launcher:    %s\n", j->launcher);
    sb_printf(&b, "Play time:   vblank %llu (%.1f min of game time since start or since the loaded state's start)\n",
              (unsigned long long)j->vblank, (double)j->vblank / 59.94 / 60.0);
    if (j->area[0] && strcmp(j->area, "-"))
        sb_printf(&b, "Where:       area %s (stage 0x%X), position %.1f %.1f %.1f, %s, camera mode %d\n", j->area, j->stage,
                  j->x, j->y, j->z, j->in_scene ? "in a scene" : "in play", j->cam_mode);
    else
        sb_printf(&b, "Where:       no stage loaded (title, menus or loading)\n");
    sb_printf(&b, "Preset:      %s%s\n", hostopt_preset_names[g_hostopt.preset >= 0 && g_hostopt.preset < 3 ? g_hostopt.preset : 2],
              j->assists ? " (assists on)" : "");
    sb_printf(&b, "Developer:   developer mode %s (%s)\n", hostopt_developer() ? "on" : "off", hostopt_developer_source());
    sb_printf(&b, "Picture:     %s; shown with %s\n", j->frame_what, j->presenter);
    if (!state_ok)
        sb_printf(&b, "Save state:  NOT written (no safe point was reached in time; the rest of the report is complete)\n");
    else if (state_in_zip)
        sb_printf(&b, "Save state:  savestate.ilbstate, also in the zip (you chose to include it: it holds the game's memory,\n"
                      "             so send the zip privately, never attach it to a public issue)\n");
    else
        sb_printf(&b, "Save state:  savestate.ilbstate, in this folder only: not in the zip%s (it holds the game's memory;\n"
                      "             to include it, tick \"Include a save state\" in Settings > Help and report again)\n",
                  j->with_state ? " because the zip would exceed 25 MB" : "");
    sb_printf(&b, "Log:         %s\n\n", log_note);
    perf_summary(&b, j);
    sb_printf(&b, "\nFiles:\n%s", files);
    sb_printf(&b, "\nPrivacy: paths have your user folder replaced by %%USERPROFILE%%.  Nothing was sent anywhere.\n");
    return b.p;
}


/* ------------------------------------------------------------------------
 * The log: the game's error output, when it goes to a file
 * ---------------------------------------------------------------------- */
#define LOG_HEAD (1u << 20)        /* a very long log: the first MiB ... */
#define LOG_TAIL (16u << 20)       /* ... and the last 16 MiB (the zip stays under 25 MB) */

static int copy_log(const char *dir, char *note, size_t ncap) {
    WCHAR wpath[1024];
    const char *lp = sh4rt_log_path();   /* logfile.c: the session log (saves\log.txt or $ILLBLEED_LOG) */
    HANDLE eh = GetStdHandle(STD_ERROR_HANDLE);
    fflush(stderr);   /* stderr is fully buffered: also with ILLBLEED_LOG=0 and "2> file" (N9) */
    if (lp) {
        Sleep(50);                       /* the tee thread copies the last lines */
        if (!MultiByteToWideChar(CP_ACP, 0, lp, -1, wpath, 1024)) {
            snprintf(note, ncap, "not included: the log file's path is unknown");
            return 0;
        }
    } else if (!eh || eh == INVALID_HANDLE_VALUE || GetFileType(eh) != FILE_TYPE_DISK) {
        snprintf(note, ncap, "not included: there is no log file this session (ILLBLEED_LOG=0?)");
        const char *t = "There was no log file in this session (ILLBLEED_LOG=0 turns it off), so there is no log to copy.\n"
                        "Start the game without ILLBLEED_LOG=0, or redirect the error output\n"
                        "(illbleed.exe <1ST_READ.BIN> 2> log.txt), and make the report again.\n";
        write_bytes(dir, "log.txt", t, strlen(t));
        return 0;
    } else {
        DWORD n = GetFinalPathNameByHandleW(eh, wpath, 1024, FILE_NAME_NORMALIZED);
        if (!n || n >= 1024) { snprintf(note, ncap, "not included: the log file's path is unknown"); return 0; }
    }
    HANDLE f = CreateFileW(wpath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        snprintf(note, ncap, "not included: the log file cannot be opened for reading (error %lu)", (unsigned long)GetLastError());
        return 0;
    }
    LARGE_INTEGER sz;
    GetFileSizeEx(f, &sz);
    uint64_t size = (uint64_t)sz.QuadPart;
    int cut = size > (uint64_t)LOG_HEAD + LOG_TAIL;
    size_t want = cut ? LOG_HEAD + LOG_TAIL : (size_t)size;
    char *buf = (char *)malloc(want + 256);
    if (!buf) { CloseHandle(f); snprintf(note, ncap, "not included: out of memory"); return 0; }
    size_t got = 0;
    DWORD r;
    size_t part1 = cut ? LOG_HEAD : want;
    while (got < part1 && ReadFile(f, buf + got, (DWORD)(part1 - got > (1u << 24) ? (1u << 24) : part1 - got), &r, NULL) && r) got += r;
    if (cut) {
        /* both cuts at a line (review round 2 N10): a cut inside a path
         * leaves a fragment with the user name that redaction cannot see */
        size_t h = got;
        while (h > 0 && buf[h - 1] != '\n') h--;
        if (h) got = h;
        static const char gap[] = "\n[bugreport] ... (log shortened: the middle is left out) ...\n";
        memcpy(buf + got, gap, sizeof gap - 1);
        got += sizeof gap - 1;
        LARGE_INTEGER at;
        at.QuadPart = (LONGLONG)(size - LOG_TAIL);
        SetFilePointerEx(f, at, NULL, FILE_BEGIN);
        size_t t0 = got, end = got + LOG_TAIL;
        while (got < end && ReadFile(f, buf + got, (DWORD)(end - got > (1u << 24) ? (1u << 24) : end - got), &r, NULL) && r) got += r;
        char *nl = (char *)memchr(buf + t0, '\n', got - t0);
        size_t skip = nl ? (size_t)(nl + 1 - (buf + t0)) : got - t0;
        memmove(buf + t0, buf + t0 + skip, got - t0 - skip);
        got -= skip;
    }
    CloseHandle(f);
    /* NULs (a file the writer pre-extended) would end the text early */
    for (size_t i = 0; i < got; i++)
        if (!buf[i]) buf[i] = ' ';
    buf[got] = 0;
    int ok = write_redacted(dir, "log.txt", buf);
    free(buf);
    char sizes[32];
    bugrep_bytes(size, sizes, sizeof sizes);
    snprintf(note, ncap, "log.txt, the session log up to the report (%s%s)", sizes, cut ? ", shortened in the middle" : "");
    return ok;
}

/* ------------------------------------------------------------------------
 * The worker
 * ---------------------------------------------------------------------- */
static int file_exists(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

static char *read_all(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *t = NULL;
    if (!fseek(f, 0, SEEK_END)) {
        long len = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (len >= 0 && (t = (char *)malloc((size_t)len + 1)) != NULL) {
            *n = fread(t, 1, (size_t)len, f);
            t[*n] = 0;
        }
    }
    fclose(f);
    return t;
}

/* <folder>.zip next to the folder: every file of the report, the save state
 * only with `with_state`; returns the zip's size (0: not written) */
static size_t make_zip(const bug_job *j, const char *zip, int with_state) {
    static const struct { const char *name; int deflate; } k[] = {
        {"report.txt", 1}, {"system.txt", 1}, {"settings.txt", 1}, {"illbleed.ini", 1}, {"input.txt", 1},
        {"log.txt", 1}, {"setup.log", 1}, {"screenshot.png", 0}, {"savestate.ilbstate", 1}};
    bugrep_zip_entry e[9];
    char *data[9];
    char names[9][96];
    int n = 0;
    for (int i = 0; i < 9; i++) {
        if (!strcmp(k[i].name, "savestate.ilbstate") && !with_state) continue;
        char path[1200];
        snprintf(path, sizeof path, "%s\\%s", j->dir, k[i].name);
        size_t len = 0;
        char *t = read_all(path, &len);
        if (!t) continue;
        data[n] = t;
        snprintf(names[n], sizeof names[n], "%s/%s", j->name, k[i].name);   /* unpacks into a folder of the report's name */
        e[n].name = names[n];
        e[n].data = t;
        e[n].size = len;
        e[n].deflate = k[i].deflate;
        n++;
    }
    size_t zn = 0;
    uint8_t *z = n ? bugrep_zip(e, n, j->when.wYear, j->when.wMonth, j->when.wDay, j->when.wHour, j->when.wMinute,
                                j->when.wSecond, &zn) : NULL;
    for (int i = 0; i < n; i++) free(data[i]);
    if (!z) return 0;
    char tmp[1200];
    snprintf(tmp, sizeof tmp, "%s.tmp", zip);
    FILE *f = fopen(tmp, "wb");
    int ok = f && fwrite(z, 1, zn, f) == zn;
    if (f && fclose(f) != 0) ok = 0;
    free(z);
    if (ok) ok = MoveFileExA(tmp, zip, MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) { DeleteFileA(tmp); return 0; }
    return zn;
}

static char g_done_zip[1100], g_done_url[BUGREP_URL_MAX + 64];
static char g_last_zip[1100], g_last_url[BUGREP_URL_MAX + 64];
static int g_have_last;

static DWORD WINAPI br_worker(LPVOID arg) {
    bug_job *j = (bug_job *)arg;
    sbuf files = {0, 0, 0};
    int fails = 0;
    char why_fail[256] = "";
#define NOTE_FILE(ok, file, what) do { \
        if (ok) sb_printf(&files, "  %-19s %s\n", file, what); \
        else { fails++; if (!why_fail[0]) snprintf(why_fail, sizeof why_fail, "cannot write %s", file); \
               sb_printf(&files, "  %-19s NOT WRITTEN\n", file); } } while (0)
    /* screenshot */
    if (j->px && j->w > 0 && j->h > 0) {
        size_t pn = 0;
        uint8_t *png = bugrep_png(j->px, j->w, j->h, &pn);
        char what[96];
        snprintf(what, sizeof what, "the last presented picture, %dx%d", j->w, j->h);
        NOTE_FILE(png && write_bytes(j->dir, "screenshot.png", png, pn), "screenshot.png", what);
        free(png);
    } else {
        sb_printf(&files, "  %-19s none (video off at the time of the report)\n", "screenshot.png");
    }
    free(j->px);
    j->px = NULL;
    /* input, settings */
    NOTE_FILE(j->input && write_redacted(j->dir, "input.txt", j->input), "input.txt",
              "the last 60 s of controller input (input-script format)");
    NOTE_FILE(j->settings && write_redacted(j->dir, "settings.txt", j->settings), "settings.txt",
              "the options in effect, the preset, ILLBLEED_* variables");
    if (j->ini[0] && file_exists(j->ini)) {
        size_t n = 0;
        char *t = read_all(j->ini, &n);
        if (t && n > (1u << 20)) t[1u << 20] = 0;
        NOTE_FILE(t && write_redacted(j->dir, "illbleed.ini", t), "illbleed.ini", "a copy of the settings file");
        free(t);
    }
    /* system */
    double ts = br_now_ms();
    char *sys = system_text(j);
    NOTE_FILE(sys && write_redacted(j->dir, "system.txt", sys), "system.txt", "Windows, CPU, RAM, GPU and driver, displays, controllers");
    free(sys);
    double sys_ms = br_now_ms() - ts;
    /* the save state: written by the savestate writer thread at the next safe point */
    int state_ok = 0;
    for (int i = 0; j->state[0] && i < 1200; i++) {   /* up to 60 s; 3 s more once the process is exiting */
        if (file_exists(j->state)) { state_ok = 1; break; }
        if (g_exiting && i > 60) break;
        Sleep(50);
    }
    if (state_ok) sb_printf(&files, "  %-19s a save state at the moment of the report (in the zip only if you opted in)\n", "savestate.ilbstate");
    else sb_printf(&files, "  %-19s NOT WRITTEN (no safe point within 60 s)\n", "savestate.ilbstate");
    /* the log last: it then has the save state's line */
    char log_note[320];
    int log_ok = copy_log(j->dir, log_note, sizeof log_note);
    sb_printf(&files, "  %-19s %s\n", "log.txt", log_ok ? "the session log up to the report" : "see the Log line above");
    /* the installer's log (review H3): logs\setup.log beside the exe of an
     * installed game.  Redacted when the installer wrote it, and again here
     * (an older installer wrote it as is); the last 1 MB. */
    {
        char exe[1024], sl[1100];
        DWORD en = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
        char *slash = en && en < sizeof exe ? strrchr(exe, '\\') : NULL;
        if (slash) {
            *slash = 0;
            snprintf(sl, sizeof sl, "%s\\logs\\setup.log", exe);
            size_t sn = 0;
            char *st = file_exists(sl) ? read_all(sl, &sn) : NULL;
            if (st) {
                const char *s = st;
                if (sn > (1u << 20)) {   /* the last 1 MB from a line start (N10) */
                    const char *nl = strchr(st + sn - (1u << 20), '\n');
                    s = nl ? nl + 1 : st + sn;
                }
                NOTE_FILE(write_redacted(j->dir, "setup.log", s), "setup.log", "the installer's log (how this game was built)");
                free(st);
            }
        }
    }
    sb_printf(&files, "  %-19s this file\n", "report.txt");
    /* report.txt and the zip; with the state opted in but too big for a
     * GitHub attachment, both again without it */
    char zip[1100];
    snprintf(zip, sizeof zip, "%s.zip", j->dir);
    int in_zip = j->with_state && state_ok, rep_ok = 0;
    size_t zn = 0;
    for (int attempt = 0; attempt < 2; attempt++) {
        char *rep = report_text(j, files.p ? files.p : "", state_ok, in_zip, log_note);
        rep_ok = rep && write_redacted(j->dir, "report.txt", rep);
        free(rep);
        zn = make_zip(j, zip, in_zip);
        if (!in_zip || (zn && zn <= BUGREP_ZIP_MAX)) break;
        fprintf(stderr, "[bugreport] the zip with the save state is %.1f MB, over GitHub's 25 MB: made again without it\n", zn / 1e6);
        in_zip = 0;
    }
    if (!rep_ok) { fails++; if (!why_fail[0]) snprintf(why_fail, sizeof why_fail, "cannot write report.txt"); }
    if (!zn) { fails++; if (!why_fail[0]) snprintf(why_fail, sizeof why_fail, "cannot write the zip"); }
    free(files.p);
    /* the prefilled GitHub issue (opened only by the player's click) */
    bugrep_kv kv[] = {{"version", stillbleed_version}, {"launcher", j->launcher}, {"os", j->os}, {"cpu", j->cpu},
                      {"gpu", j->gpu}, {"ram", j->ram}, {"performance", j->perf}};
    /* the values go into a URL the player may open: redacted as the files
     * are (STILLBLEED_LAUNCHER can be a path) */
    static char kv_red[sizeof kv / sizeof kv[0]][1024];
    for (size_t i = 0; i < sizeof kv / sizeof kv[0]; i++) {
        bugrep_redact_names(kv[i].value ? kv[i].value : "", names(), kv_red[i], sizeof kv_red[i]);
        kv[i].value = kv_red[i];
    }
    bugrep_issue_url(STILLBLEED_GITHUB_REPO, kv, (int)(sizeof kv / sizeof kv[0]), g_done_url, sizeof g_done_url);
    snprintf(g_done_zip, sizeof g_done_zip, "%s", zn ? zip : j->dir);
    double total = br_now_ms() - j->t0;
    fprintf(stderr, "[bugreport] %s %s: state %s (%s the zip), log %s, zip %.2f MB, %d file error(s); %.0f ms in all, "
                    "%.1f ms holding the emulation (system queries %.0f ms)\n",
            rep_ok && !fails ? "saved" : "INCOMPLETE", j->dir, state_ok ? "ok" : "missing", in_zip ? "in" : "not in",
            log_ok ? "ok" : "missing", zn / 1e6, fails, total, j->hold_ms, sys_ms);
    if (rep_ok && !fails)
        snprintf(g_done_msg, sizeof g_done_msg, "Bug report saved: %s (%s). %s", zip,
                 in_zip ? "with the save state: send it privately" : "save state not included",
                 g_done_url[0] ? "F1 > Help: Open a bug report on GitHub" : "Send this zip as README.md describes");
    else
        snprintf(g_done_msg, sizeof g_done_msg, "Bug report failed: %s (%s)", why_fail[0] ? why_fail : "unknown error", j->dir);
    free(j->input);
    free(j->settings);
    free(j->work);
    free(j->interval);
    free(j);
    InterlockedExchange(&g_done, 1);
    return 0;
#undef NOTE_FILE
}

static void at_exit(void) {
    InterlockedExchange(&g_exiting, 1);
    if (g_worker) {
        WaitForSingleObject(g_worker, 15000);
        CloseHandle(g_worker);
        g_worker = NULL;
    }
}

/* ------------------------------------------------------------------------
 * Emulation thread
 * ---------------------------------------------------------------------- */
static void fail_now(const char *msg) {
    fprintf(stderr, "[bugreport] failed: %s\n", msg);
    char m[1200];
    snprintf(m, sizeof m, "Bug report failed: %s", msg);
    overlay_message(m);
    InterlockedExchange(&g_busy, 0);
}

static void env_settings(sbuf *b) {
    sb_printf(b, "\n# ILLBLEED_* environment variables of this session\n");
    int any = 0;
    LPCH env = GetEnvironmentStringsA();
    for (LPCH p = env; p && *p; p += strlen(p) + 1)
        if (!_strnicmp(p, "ILLBLEED_", 9)) { sb_printf(b, "#   %s\n", p); any = 1; }
    if (env) FreeEnvironmentStringsA(env);
    if (!any) sb_printf(b, "#   (none)\n");
}

static int start_job(sh4_ctx *c, uint64_t vblank) {
    double t0 = br_now_ms();
    bug_job *j = (bug_job *)calloc(1, sizeof *j);
    if (!j) { fail_now("out of memory"); return 0; }
    j->t0 = t0;
    j->vblank = vblank;
    snprintf(j->why, sizeof j->why, "%s", g_req_why);
    GetLocalTime(&j->when);
    bugrep_folder_name(j->when.wYear, j->when.wMonth, j->when.wDay, j->when.wHour, j->when.wMinute, j->when.wSecond, j->name,
                       sizeof j->name);
    char base[1024];
    bugreport_dir(base, sizeof base);
    mkdirs(base);
    snprintf(j->dir, sizeof j->dir, "%s\\%s", base, j->name);
    char name0[sizeof j->name];
    snprintf(name0, sizeof name0, "%s", j->name);
    for (int k = 2; file_exists(j->dir) && k < 100; k++) {   /* two reports in one second: -2, -3, ... */
        char nm[sizeof j->name + 8];
        snprintf(nm, sizeof nm, "%s-%d", name0, k);
        snprintf(j->name, sizeof j->name, "%s", nm);
        snprintf(j->dir, sizeof j->dir, "%s\\%s", base, j->name);
    }
    if (!CreateDirectoryA(j->dir, NULL)) {
        char m[1200];
        snprintf(m, sizeof m, "cannot create %s (error %lu)", j->dir, (unsigned long)GetLastError());
        free(j);
        fail_now(m);
        return 0;
    }
    /* the save state, as F5 takes it (the writer thread codes and writes it) */
    snprintf(j->state, sizeof j->state, "%s\\savestate.ilbstate", j->dir);
    if (!sh4rt_ss_save_queued(j->state)) j->state[0] = 0;   /* a queue of its own: F5 / F9 cannot replace it */
    /* the emulation thread's data */
    j->input = input_text(vblank);
    size_t scap = 16384;
    j->settings = (char *)malloc(scap);
    if (j->settings) {
        sbuf sb = {0, 0, 0};
        const char *ini = hostopt_ini_path();
        snprintf(j->ini, sizeof j->ini, "%s", ini);
        sb_printf(&sb, "# STILLBLEED options in effect at the time of the report (illbleed.ini format)\n"
                       "# preset: %s; settings file: %s\n", hostopt_preset_names[g_hostopt.preset >= 0 && g_hostopt.preset < 3 ? g_hostopt.preset : 2],
                  ini[0] ? ini : "none (ILLBLEED_INI=none)");
        hostopt_format_active(j->settings, scap);
        sb_printf(&sb, "%s", j->settings);
        env_settings(&sb);
        free(j->settings);
        j->settings = sb.p;
    }
    if (c && c->ram) {
        game_stats s;
        cheats_read(c, &s);
        snprintf(j->area, sizeof j->area, "%s", cheats_area_name(c));
        j->stage = s.stage_id;
        j->x = s.px;
        j->y = s.py;
        j->z = s.pz;
        j->in_scene = s.in_scene;
        j->cam_mode = s.cam_mode;
        j->character = s.character;
        j->monitor = s.monitor;
    }
    j->assists = hostopt_assists_on();
    j->nsum = hostprof_session_copy(&j->work, &j->interval, &j->sum_from);
    j->nhist = hostprof_history(j->hist, HOSTPROF_HISTORY);
    uint32_t fill = 0;
    audio_out_stats(&j->underruns, &j->dropped, &fill);
    audio_out_info(&j->ad);
    j->window = !sh4rt_headless();
    j->dmode = display_current(&j->dw, &j->dh, &j->dhz);
    pvr_vk_handles vh;
    if (pvr_renderer_is_vulkan() && pvr_vk_get_handles(&vh)) {
        snprintf(j->renderer, sizeof j->renderer, "Vulkan (%s)", pvr_vk_device_name());
        j->scale = pvr_vk_scale();
        j->scale_setting = pvr_vk_scale_setting();
        snprintf(j->aa, sizeof j->aa, "%s", pvr_vk_aa_status());
    } else {
        snprintf(j->renderer, sizeof j->renderer, "%s", rsel_why_text(pvr_renderer_why()));
    }
    snprintf(j->presenter, sizeof j->presenter, "%s", pvr_presenter_text());
    j->wide = pvr_wide_factor();
    j->with_state = g_hostopt.bugreport_state != 0;
    const char *la = getenv("STILLBLEED_LAUNCHER");   /* set by a launcher (RecompLauncher, Quiver) */
    snprintf(j->launcher, sizeof j->launcher, "%s", la && *la ? la : "");
    j->hold_ms = br_now_ms() - t0;
    g_job = j;
    fprintf(stderr, "[bugreport] %s at vblank %llu: writing %s\n", j->why, (unsigned long long)vblank, j->dir);
    overlay_message("Creating a bug report...");
    return 1;
}

int bugreport_vblank(sh4_ctx *c, uint64_t vblank) {
    if (!g_init) {
        g_init = 1;
        const char *e = getenv("ILLBLEED_BUGREPORT_AT");
        if (e && *e) g_at = strtoull(e, NULL, 10);
    }
    if (g_done) {   /* the worker finished: its toast */
        InterlockedExchange(&g_done, 0);
        if (g_worker) { CloseHandle(g_worker); g_worker = NULL; }
        memcpy(g_last_zip, g_done_zip, sizeof g_last_zip);
        memcpy(g_last_url, g_done_url, sizeof g_last_url);
        g_have_last = 1;
        overlay_message(g_done_msg);
        InterlockedExchange(&g_busy, 0);
    }
    if (vblank >= g_at) {
        g_at = ~0ull;
        bugreport_request("ILLBLEED_BUGREPORT_AT");
    }
    if (g_job) return 1;   /* still waiting for its frame (should not happen: the same vblank delivers it) */
    if (!g_requested) return 0;
    if (g_busy) {
        InterlockedExchange(&g_requested, 0);
        overlay_message("A bug report is still being written: wait for it, then try again");
        return 0;
    }
    if (sh4rt_ss_pending()) return 0;   /* a quick save / load waits for its safe point: after it */
    InterlockedExchange(&g_requested, 0);
    InterlockedExchange(&g_busy, 1);
    static int registered;
    if (!registered) { registered = 1; atexit(at_exit); }
    return start_job(c, vblank);
}

/* the emulation thread (the Settings screen) */
int bugreport_last(char *zip, size_t zcap, char *url, size_t ucap) {
    if (!g_have_last) return 0;
    snprintf(zip, zcap, "%s", g_last_zip);
    snprintf(url, ucap, "%s", g_last_url);
    return 1;
}

int bugreport_open_issue(void) {
    if (!g_have_last || !g_last_url[0]) return 0;
    HINSTANCE r = ShellExecuteA(NULL, "open", g_last_url, NULL, NULL, SW_SHOWNORMAL);
    fprintf(stderr, "[bugreport] GitHub issue form opened in the browser (%s)\n", (INT_PTR)r > 32 ? "ok" : "failed");
    return (INT_PTR)r > 32;
}

void bugreport_frame(uint32_t *argb, int w, int h, const char *what) {
    bug_job *j = g_job;
    if (!j) { free(argb); return; }
    double t0 = br_now_ms();
    g_job = NULL;
    j->px = argb;
    j->w = argb ? w : 0;
    j->h = argb ? h : 0;
    snprintf(j->frame_what, sizeof j->frame_what, "%s", argb ? what : "none (video off)");
    j->hold_ms = br_now_ms() - j->t0;   /* the snapshot and the picture's readback */
    (void)t0;
    g_worker = CreateThread(NULL, 0, br_worker, j, 0, NULL);
    if (!g_worker) {
        free(j->px);
        free(j->input);
        free(j->settings);
        free(j->work);
        free(j->interval);
        free(j);
        fail_now("cannot start the report thread");
    }
}

#else /* !_WIN32: no reports */

void bugreport_request(const char *why) { (void)why; }
int bugreport_busy(void) { return 0; }
void bugreport_dir(char *out, size_t cap) { if (cap) out[0] = 0; }
int bugreport_last(char *zip, size_t zcap, char *url, size_t ucap) { (void)zip; (void)zcap; (void)url; (void)ucap; return 0; }
int bugreport_open_issue(void) { return 0; }
int bugreport_vblank(sh4_ctx *c, uint64_t vblank) { (void)c; (void)vblank; return 0; }
void bugreport_frame(uint32_t *argb, int w, int h, const char *what) { (void)w; (void)h; (void)what; free(argb); }

#endif
