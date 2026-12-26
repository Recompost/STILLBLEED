/* test_shown: the counts of what reached the display (shown.c) */
#include "shown.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } \
    } while (0)

int main(void) {
    shown_stats s;
    const double r = 1000.0 / 60.0;
    /* 600 even ones, one new drawing every second vblank, 20 ms from drawing to display */
    shown_reset();
    shown_set(r, 1);
    for (int i = 0; i < 600; i++) {
        const double t = 1000 + i * r;
        const uint64_t render = 1 + (uint64_t)i / 2;
        if (!(i & 1)) shown_render_begin(render, t - 20);
        shown_note((uint64_t)i, render, t - 5, t + ((i * 7) % 5) * 0.1);   /* the driver's answers wobble */
    }
    shown_get(&s);
    CHECK(s.handed == 600 && s.shown == 600 && !s.skipped && !s.late && !s.unsure);
    CHECK(s.longest_ms < r + 1);
    CHECK(fabs(s.delay_med - 20) < 0.5 && s.delay_max < 21);
    /* one replaced, then a gap of three refreshes, then an unknown one: its gap does not count */
    double t = 1000 + 600 * r;
    shown_note(600, 301, t, t);
    shown_note(601, 302, t, t + 0.1);
    t += 3 * r;
    shown_note(602, 303, t, t);
    shown_note(603, 304, t, SHOWN_NO_TIME);
    t += 100 * r;
    shown_note(604, 305, t, t);
    shown_get(&s);
    CHECK(s.skipped == 1 && s.late == 1 && s.unsure == 1);
    CHECK(fabs(s.longest_ms - 3 * r) < 0.5 && s.longest_vb == 602);
    shown_break();   /* a pause */
    t += 500 * r;
    shown_note(700, 306, t, t);
    shown_get(&s);
    CHECK(s.late == 1);
    /* 144 Hz: 2 and 3 refreshes in turn is what the display can do, 5 is not */
    shown_reset();
    shown_set(1000.0 / 144, 1);
    t = 0;
    for (int i = 0; i < 100; i++) { t += (i % 5 < 3 ? 2 : 3) * 1000.0 / 144; shown_note((uint64_t)i, 0, t, t); }
    shown_get(&s);
    CHECK(s.late == 0);
    shown_note(100, 0, t, t + 5000.0 / 144);
    shown_get(&s);
    CHECK(s.late == 1);
    /* a queue two pictures long: left out one at a time until it is gone, then never again */
    shown_reset();
    shown_set(r, 1);
    int queue = 2, out = 0;
    t = 5000;
    for (int i = 0; i < 1200; i++, t += r) {
        if (shown_drain(t)) { out++; if (queue) queue--; continue; }
        shown_note((uint64_t)i, 0, t, t + 11 + queue * r);
    }
    CHECK(out == 2 && queue == 0);
    /* a display that is simply slow: a few tries in ten minutes */
    shown_reset();
    shown_set(r, 1);
    out = 0;
    for (int i = 0; i < 36000; i++, t += r) {
        if (shown_drain(t)) { out++; continue; }
        shown_note((uint64_t)i, 0, t, t + 45);
    }
    CHECK(out >= 1 && out <= 6);
    /* after that, another swapchain with a queue: noticed within three seconds */
    shown_break();
    queue = 1;
    int left = 0;
    for (int i = 0; i < 180; i++, t += r) {
        if (shown_drain(t)) { queue = 0; left++; continue; }
        shown_note((uint64_t)i, 0, t, t + 5.4 + queue * r);
    }
    CHECK(left == 1 && queue == 0);
    /* a queue of just one refresh and a little (19.5 ms measured): gone within a second */
    shown_break();
    queue = 1;
    left = 0;
    for (int i = 0; i < 60; i++, t += r) {
        if (shown_drain(t)) { queue = 0; left++; continue; }
        shown_note((uint64_t)i, 0, t, t + 2.8 + (i & 3) + queue * r);
    }
    CHECK(left == 1 && queue == 0);
    /* under a refresh is no queue: where in the refresh the hand-over falls */
    shown_break();
    for (int i = 0; i < 600; i++, t += r) {
        if (shown_drain(t)) left++;
        shown_note((uint64_t)i, 0, t, t + 16.2);
    }
    CHECK(left == 1);
    /* held: nothing counts, nor the way back */
    shown_reset();
    shown_set(r, 1);
    shown_note(1, 0, 1000, 1010);
    shown_hold(1);
    shown_note(1, 0, 1100, 1110);
    shown_note(1, 0, 3000, 3010);
    shown_hold(0);
    shown_note(2, 0, 9000, 9010);
    shown_note(3, 0, 9000 + r, 9010 + r);
    shown_get(&s);
    CHECK(s.handed == 3 && s.shown == 3 && !s.late && s.longest_ms < r + 1);
    shown_reset();
    shown_set(r, 1);
    for (int i = 0; i < 101; i++) shown_note((uint64_t)i, 0, 1000 + i * r, 1010 + i * r);
    char b[600];
    shown_text(b, sizeof b);
    CHECK(strstr(b, "pictures handed over") != NULL);
    printf("test_shown: %d failures\n", fails);
    return fails != 0;
}
