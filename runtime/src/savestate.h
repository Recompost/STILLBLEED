/* Save states (savestate.c): the interface device modules implement.
 *
 * Each module that holds guest-visible state has one function
 *     void <module>_state_io(ss_io *io)
 * that moves its state through the stream with SS_VAR / ss_bytes, in the same
 * order for saving and loading (ss_loading(io) tells which).  After loading,
 * a module re-derives what it does not store (host caches, pacing clocks).
 * Host pointers are never stored.  A state is only loaded by the build that
 * wrote it (header build id), so a module may change its layout freely; each
 * section's length is still checked.
 */
#ifndef SAVESTATE_H
#define SAVESTATE_H

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "sh4.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ss_io ss_io;

int ss_loading(const ss_io *io);                 /* 1 while loading */
void ss_bytes(ss_io *io, void *p, size_t n);     /* save: append; load: read */
void ss_skip(ss_io *io, size_t n);               /* load: skip n bytes */
void ss_fail(ss_io *io, const char *msg);        /* the state does not fit this build */
sh4_ctx *ss_ctx(ss_io *io);
#define SS_VAR(io, v) ss_bytes((io), &(v), sizeof(v))

/* ---- module state (one function per module) ---- */
void sh4rt_sched_state_io(sh4_ctx *c, ss_io *io);   /* sched.c: events, INTC, IRQ sources */
int sh4rt_in_events(void);
void sh4rt_poll_finish(sh4_ctx *c, int n);
void holly_state_io(ss_io *io);                     /* holly.c */
void tmu_state_io(ss_io *io);                       /* tmu.c */
void spg_state_io(sh4_ctx *c, ss_io *io);           /* spg.c */
void dma_state_io(ss_io *io);                       /* dma.c */
void mem_state_io(ss_io *io);                       /* memory.c: VRAM, ARAM, OC RAM, SQ, register file */
void hle_state_io(ss_io *io);                       /* hle.c: GD-ROM drive and requests, flash */
void maple_state_io(ss_io *io);                     /* maple.c */
void vmu_state_io(ss_io *io);                       /* maple_vmu.c: LCD, clock; image compared */
void maple_input_state_io(ss_io *io, int script_load); /* maple_input.c: input script position */
void aica_state_io(ss_io *io);                      /* aica.c: registers, ARM7, voices, DSP, RTC */
void pvr_ta_state_io(ss_io *io);                    /* pvr_ta.c: list being built, YUV converter */
void pvr_render_state_io(ss_io *io);                /* pvr_render.c: rendered-bytes mask */
void pvr_display_state_io(ss_io *io);               /* pvr_display.c: widescreen patch, GPU slots */

/* ---- host fibers (fiber.c) ---- */
typedef struct {
    int live, fresh_sy;
    int preempt, poll_n;                            /* parked in sh4_poll by an interrupt */
    uint32_t entry, stack_top, syrec, sytoken;
    sh4_ctx regs;                                   /* ram = NULL */
} sh4rt_fiber_desc;
extern int sh4rt_fiber_idx;                         /* current: 0 main, 1.. others */
int sh4rt_fiber_ss_get(int idx, sh4rt_fiber_desc *d);
int sh4rt_fiber_ss_slot(int i, uint32_t *buf, uint32_t *sp, uint32_t *ret, int *owner);
uint32_t *sh4rt_fiber_ss_token(void);
const char *sh4rt_fiber_ss_busy(void);              /* NULL when a state can be taken */
void sh4rt_fiber_ss_reset(sh4_ctx *c);
void sh4rt_fiber_ss_set_main(uint32_t syrec, uint32_t sytoken);
void sh4rt_fiber_ss_spawn(sh4_ctx *c, int idx, const sh4rt_fiber_desc *d);
jmp_buf *sh4rt_fiber_ss_rearm(sh4_ctx *c, uint32_t buf, uint32_t sp, uint32_t ret);
void sh4rt_fiber_ss_park_jmp(void);
void sh4rt_fiber_ss_park_sy(sh4_ctx *c);
void sh4rt_fiber_describe(FILE *f);

/* ---- running (main.c) and requests (hotkeys, input scripts) ---- */
/* runs boot(c), or the state in $ILLBLEED_LOADSTATE; loads asked for later
 * restart here */
void sh4rt_ss_run(sh4_ctx *c, const char *binary_path, void (*boot)(sh4_ctx *c));
/* Save (load = 0) or load at the next safe point; path NULL = the quick-save
 * slot (F5/F9).  from_script: an input script's `loadstate` (the script keeps
 * its own position). */
void sh4rt_ss_request(int load, const char *path, int from_script);
int sh4rt_ss_pending(void);   /* a request waits for its safe point (bug reports wait for it) */
/* a request waits, a player's save is being written, or its result is not
 * yet shown (the quick menu's "Saving..." lasts while this is 1) */
int sh4rt_ss_busy(void);
/* the quick_saves option (hostopt.h): 1 = F5 / F9 / Shift+F9, the script's
 * `quick` items and the Developer page's slots may go on; 0 = off, and the
 * player has been told ("Quick saves are off (Settings > Saves)", also logged
 * as a [savestate] message).  The callers ask; sh4rt_ss_request does not. */
int sh4rt_ss_quick_allowed(void);
/* the save writer's message ("Quick saved", a failure) now, on the emulation
 * thread: the overlay's paused frame (normally shown at the next safe point) */
void sh4rt_ss_show_posted(void);
/* a save queued apart from the request above (bug reports): taken at the next
 * safe point, never replaced by a later sh4rt_ss_request; 0 if the queue is full */
int sh4rt_ss_save_queued(const char *path);
/* Quick-save backups: before a quick save (path NULL) replaces
 * quicksave.ilbstate, the writer thread renames the old file to
 * quicksave.1.ilbstate, .1 to .2, ... keeping SS_QUICK_BACKUPS (renames
 * only, off the emulation thread).  sh4rt_ss_quick_backup_path: the path of
 * backup k (1 = newest; 0 = the quick slot itself).  sh4rt_ss_load_backup
 * (Shift+F9, script `loadstate quick-backup`): loads the next older backup
 * after the one loaded last (1, 2, ... wrapping; F5 / F9 start again at 1);
 * returns the backup number requested, 0 if there is none. */
#define SS_QUICK_BACKUPS 5
void sh4rt_ss_quick_backup_path(int k, char *out, size_t cap);
/* the writer thread's rotation (exported for test_savestate): 1 rotated, 0
 * no quick save to rotate, -1 a rename failed (the quick save is then still
 * in place and must not be replaced) */
int sh4rt_ss_rotate_backups(const char *path);
int sh4rt_ss_load_backup(int from_script);
/* load-time checks of untrusted files (exported for test_savestate): a
 * header's payload sizes (1 = plausible), and a payload's FIBERS section
 * read and checked as a load would (1 = fits; else why says what is wrong) */
int sh4rt_ss_sizes_ok(uint32_t flags, uint64_t raw_size, uint64_t stored_size);
int sh4rt_ss_check_fibers(const uint8_t *payload, size_t len, char *why, size_t wn);
/* a file header (magic, format, layout, sizes; 1 = loadable), and one module
 * section saved, patched and loaded again (1 = accepted) */
int sh4rt_ss_header_ok(const void *hdr, size_t n, char *why, size_t wn);
int sh4rt_ss_section_test(void (*io_fn)(ss_io *io), size_t (*patch)(uint8_t *buf, size_t len), char *why, size_t wn);
/* the load-after-a-failed-save rule (exported for test_savestate): set the
 * player save writer's state (being written; the last one failed), then take
 * the pending request as the safe point would: 1 = the load was cancelled;
 * the requests are cleared */
void sh4rt_ss_test_writer(int writing, int failed);
int sh4rt_ss_test_load_check(void);
int sh4rt_ss_test_req(void);   /* the request waiting: 0 none, 1 a load, 2 a save */
/* a window exists (pvr_display.c): a player's save / load waits at later
 * safe points while the previous save is still being written, instead of
 * joining the writer on the emulation thread */
void sh4rt_ss_set_interactive(int on);

#ifdef __cplusplus
}
#endif
#endif
