/* "Pause when in background" (hostopt background_pause): when the game holds
 * because its window is minimised or another program has the focus.  Only the
 * decision, once per vblank and once per turn of the held loop; the holding is
 * pvr_display.c's, the same way as for the Settings screen. */
#ifndef DCRT_BGHOLD_H
#define DCRT_BGHOLD_H

/* vblanks in a row without the focus before it counts: Windows has no
 * foreground window at all for a moment while it changes from one to another */
#define BGHOLD_AWAY 6

typedef struct {
    int option;     /* the player's setting */
    int windowed;   /* there is a window */
    int scripted;   /* a script, a tape or a run with an end: never */
    int forced;     /* DCRT_TEST_BACKGROUND_PAUSE=1: also when scripted, whatever the setting */
    int ours;       /* the window with the focus is one of this program's */
    int iconic;     /* minimised */
    int busy;       /* a save, a load or a bug report needs the game to run on */
} bghold_in;

/* 1: hold.  *away is the count, 0 at the start. */
int bghold_want(int *away, const bghold_in *in);

#endif
