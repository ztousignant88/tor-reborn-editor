/* The roll for a new unit: one slot-machine reel that slows down and stops on
 * the unit. Both threads ask these functions, so the sounds and the picture
 * cannot drift apart. No engine access, no drawing. */
#ifndef RUSH_ROLL_H
#define RUSH_ROLL_H
#include "rush_frame.h"
#include <math.h>

enum { RO_OPEN = 380, RO_BOUNCE = 260, RO_SETTLE = 4400, RO_DRUMS = RO_SETTLE - 2000, RO_READY = RO_SETTLE + 900, RO_CLOSE = 560, RO_LAND = 300, RO_STEPS = 31, RO_WIDEN = 280,
       RO_BAND_Y = 262, RO_BAND_H = 428, RO_SLOT_X = 795, RO_SLOT_Y = 290, RO_SLOT_W = 330, RO_SLOT_H = 372,      /* banner, window */
       RO_IN_TOP = RO_SLOT_Y + 14, RO_IN_END = RO_SLOT_Y + 358, RO_FOOT = 606, RO_PITCH = 286, RO_ZOOM = 2 };

/* Milliseconds from the fine clock; GetTickCount64 moves in steps of 16. */
static inline uint64_t rush_ms(void) {
    static LARGE_INTEGER rate;
    LARGE_INTEGER now;
    if (!rate.QuadPart) QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&now);
    return (uint64_t)(now.QuadPart / rate.QuadPart * 1000 + now.QuadPart % rate.QuadPart * 1000 / rate.QuadPart) + 1;
}
/* How many bodies have gone by, t milliseconds in. Fast, then slower and
 * slower, a little too far, and back onto the unit. */
static inline float ro_position(int64_t t) {
    const float over = .13f, span = RO_SETTLE - RO_OPEN / 2 - RO_BOUNCE;
    const float at = (float)(t - RO_OPEN / 2);
    if (at <= 0) return 0;
    if (at < span) {
        const float q = 1 - at / span;
        return (RO_STEPS + over) * (1 - q * sqrtf(q) * (.6f + .4f * q));
    }
    const float v = (at - span) / RO_BOUNCE;
    return v >= 1 ? (float)RO_STEPS : RO_STEPS + over * (1 - v * v * (3 - 2 * v));
}
/* The body at a place on the reel. The last one is the unit. */
static inline unsigned ro_look(int place) { return place >= RO_STEPS ? 0 : 1 + (unsigned)place % (RUSH_LOOKS - 1); }
static inline float ro_ease(float v) { return v <= 0 ? 0 : v >= 1 ? 1 : v * v * (3 - 2 * v); }
/* Which picture of a walk shows, t milliseconds after it began. */
static inline unsigned ro_pace(unsigned steps, unsigned loop, const uint8_t *time, uint64_t t) {
    const unsigned at = (unsigned)(t * 60 / 1000 % loop);
    unsigned k = steps - 1u;
    while (k && time[k] > at) --k;
    return k;
}
static inline unsigned ro_step(const RushBody *w, uint64_t t) { return ro_pace(w->steps, w->loop, w->time, t); }
#endif
