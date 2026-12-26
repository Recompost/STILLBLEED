/* What reached the display (shown.c).
 *
 * The presenter hands every picture over with a number; a small thread waits
 * until the display shows that number (VK_KHR_present_wait) and gives the time
 * here.  Host only: nothing of it reaches the game, and nothing waits for it.
 * Without the extension only the hand-overs are counted.
 *
 * "Uneven" is measured between new pictures of the game: the time a picture
 * stayed, against the refreshes it should have stayed for the vblanks it was
 * on.  DCRT_SHOWN=0 turns the waiting off; DCRT_SHOWN_LOG=<csv> writes a line
 * per picture. */
#ifndef SHOWN_H
#define SHOWN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t handed;      /* pictures handed to the display */
    uint64_t shown;       /* that reached it */
    uint64_t skipped;     /* replaced by a newer one before they did */
    uint64_t late;        /* on the display a refresh or more longer than the one before should have been */
    uint64_t unsure;      /* no answer from the driver (window hidden, swapchain made again) */
    double longest_ms;    /* the longest time without a new hand-over on the display */
    uint64_t longest_vb;  /* the vblank of the picture that ended it */
    double delay_med, delay_max;   /* start of the game's drawing -> on the display, the last SHOWN_RING */
    double refresh_ms;    /* the display's period used */
    int measured;         /* the driver tells */
    unsigned drained;     /* pictures left out to empty the queue (shown_drain) */
    double wait_med;      /* handed over -> on the display, the last SHOWN_WAIT */
} shown_stats;

#define SHOWN_RING 1024
#define SHOWN_NO_TIME (-1.0)

void shown_render_begin(uint64_t render, double now_ms);   /* emulation thread: the game started this drawing */
/* the presenter's side, in the order of the hand-overs.  t_ms: when the display showed it, or SHOWN_NO_TIME */
void shown_note(uint64_t vblank, uint64_t render, double handed_ms, double t_ms);
void shown_break(void);            /* a pause, a load, a hidden window: the next gap does not count */
void shown_set(double refresh_ms, int measured);
void shown_get(shown_stats *s);
/* Pictures can stand in a queue before the display.  One is handed over and
 * one is shown per refresh, so a queue that formed at the start (a slow first
 * picture) never empties, and every picture is a refresh or two later than it
 * need be: measured 11, 27 and 41 ms in the same place.  1: leave this picture
 * out, and the queue is one shorter from then on.  Asked by the presenter
 * before each picture; DCRT_QUEUE_DRAIN=0 never.  When it does not help it
 * is tried ever more rarely. */
#define SHOWN_WAIT 24
/* 1: the game is held (Settings, the background): pictures are not counted, nor the time until
 * the first one after it; 0: counted again */
void shown_hold(int on);
int shown_drain(double now_ms);
/* one line (no newline) for the log and the bug report */
void shown_text(char *b, size_t n);
void shown_reset(void);            /* tests */

#ifdef __cplusplus
}
#endif
#endif
