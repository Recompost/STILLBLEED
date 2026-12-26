/* One copy of a game per settings file (oneinstance.c, Windows; elsewhere
 * every start goes on).  A shortcut double-clicked twice started the game
 * twice: two copies wrote one ini, one log and one memory card, and the second
 * one took the first one's Vulkan start for a crash (rendersel.h).
 *
 * The first copy holds a named mutex for as long as its process lives, however
 * it ends.  A later one shows the first one's window and does not start.  It
 * waits for that window when the first copy is still starting, and goes on by
 * itself when the first copy ends meanwhile (closed and started again at
 * once).  Runs without a window (tests), replays and DCRT_INI=none are not
 * looked at; DCRT_ONE_INSTANCE=0 / 1 turns it off / on whatever the run. */
#ifndef ONEINSTANCE_H
#define ONEINSTANCE_H

#ifdef __cplusplus
extern "C" {
#endif

/* 1: this is the only copy with this settings file and boot file, go on;
 * 0: another one runs, its window was shown; -1: another one runs and had no
 * window in that time.  wait_ms: how long to wait for its window.  show: what
 * to do with that window (an HWND), NULL: restore it and bring it to the
 * front.  Call it on the thread that lives as long as the process. */
int one_instance(const char *ini, const char *boot, unsigned wait_ms, void (*show)(void *hwnd));
void one_instance_release(void);   /* for tests: the end of the process does it */

#ifdef __cplusplus
}
#endif
#endif
