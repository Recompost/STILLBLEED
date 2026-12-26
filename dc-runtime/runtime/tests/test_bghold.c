/* test_bghold: when the game holds in the background (bghold.c) */
#include "bghold.h"

#include <stdio.h>

static int fails;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } \
    } while (0)

static int after(int *away, const bghold_in *in, int n) {
    int r = 0;
    while (n--) r = bghold_want(away, in);
    return r;
}

int main(void) {
    int away = 0;
    const bghold_in focus = {.option = 1, .windowed = 1, .ours = 1};
    bghold_in in = focus;
    CHECK(!after(&away, &in, 1000));
    in.ours = 0;   /* another program: not for a moment only, then until it is back */
    CHECK(!after(&away, &in, BGHOLD_AWAY - 1));
    CHECK(!bghold_want(&away, &focus));
    CHECK(!after(&away, &in, BGHOLD_AWAY - 1));
    CHECK(bghold_want(&away, &in) && after(&away, &in, 100000));
    in.busy = 1;   /* a save asked for meanwhile gets its fields, then it holds at once */
    CHECK(!after(&away, &in, 50));
    in.busy = 0;
    CHECK(bghold_want(&away, &in));
    CHECK(!bghold_want(&away, &focus) && away == 0);
    in = focus;    /* minimised: at once, also when Windows still calls it the front window */
    in.iconic = 1;
    CHECK(bghold_want(&away, &in));
    /* off, scripted, without a window: never; forced: also in a script, not without a window */
    in.ours = 0;
    in.option = 0;
    CHECK(!after(&away, &in, 100));
    in.option = 1;
    in.scripted = 1;
    CHECK(!after(&away, &in, 100));
    in.forced = 1;
    CHECK(after(&away, &in, 100));
    in.option = 0;
    CHECK(after(&away, &in, 100));
    in.windowed = 0;
    CHECK(!after(&away, &in, 100));
    printf("test_bghold: %d failures\n", fails);
    return fails != 0;
}
