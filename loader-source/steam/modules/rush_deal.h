/* The choice of a reward: three cards are dealt face down, turn over one after
 * another, and the one that is taken flies to where it belongs. The card of a new
 * unit stays: it turns over into the window of the roll (rush_roll.h). Both threads
 * ask these functions, so the sounds and the picture cannot drift apart. Times
 * are milliseconds. No engine access, no drawing. */
#ifndef RUSH_DEAL_H
#define RUSH_DEAL_H
#include "rush_roll.h"

enum { CH_W = 430, CH_H = 640, CH_PITCH = 492, CH_Y = 578,                                    /* a card, the row of cards */
       CH_FIRST = 260, CH_NEXT = 150, CH_FLY = 480, CH_TURN_AT = 1040, CH_TURN_NEXT = 280, CH_TURN = 460,
       CH_READY = CH_TURN_AT + 2 * CH_TURN_NEXT + CH_TURN + 40, CH_GUARD = 220,                /* a press that hurries the deal must not take a card */
       CT_GATHER = 360, CT_COUNT = 480, CT_COUNTED = 1380, CT_LEAVE = 540,
       CT_WHIRL = 1000, CT_EDGE = 260 };                                                      /* the card of a unit: its shapes run faster and faster, then it turns until its edge shows */
/* What Deneb sold (rush_stand.h): one card alone, which turns over once the cauldron boils. */
enum { CS_TURN = 2300, CS_READY = CS_TURN + CH_TURN + 40 };
static inline int ch_fly_at(int k) { return CH_FIRST + k * CH_NEXT; }
static inline int ch_turn_at(int k) { return CH_TURN_AT + k * CH_TURN_NEXT; }
static inline int ch_ready_at(const RushFrame *f) { return f->stall ? CS_READY : CH_READY; }
static inline float ch_part(int64_t t, int from, int length) { const float v = (float)(t - from) / (float)length; return v <= 0 ? 0 : v >= 1 ? 1 : v; }
static inline int ch_x(int k) { return RC_W / 2 + (k - 1) * CH_PITCH; }
static inline int ch_hit(int x, int y) {
    for (int k = 0; k < RUSH_GIFTS; ++k) if (x >= ch_x(k) - CH_W / 2 && x < ch_x(k) + CH_W / 2 && y >= CH_Y - CH_H / 2 && y < CH_Y + CH_H / 2) return k;
    return -1;
}
/* How long the taken card stays in the middle, and when all is over. The card of a unit never leaves.
 * What Deneb sold is the player's already: there a press only puts the card away. */
static inline int ch_hold(const RushFrame *f, const RushOffer *o) { return o->kind == RG_UNIT ? 1 << 28 : f->stall ? 0 : o->kind == RG_GOTH ? CT_COUNTED + 420 : 1120; }
static inline int ch_end(const RushFrame *f, const RushOffer *o) { return ch_hold(f, o) + CT_LEAVE; }
/* How far the card of a unit has turned into the roll, 0 to 1. */
static inline float ch_edge(const RushFrame *f, uint64_t now) { return f->choice && f->reel ? ch_part((int64_t)(now - f->reel_at), -CT_EDGE, CT_EDGE) : 0; }
/* Which dark shape runs over that card: in peace, then faster and faster. */
static inline float ch_shape(float t, int64_t since) {
    const float s = since < 0 ? 0 : (float)since, w = CT_WHIRL;
    return t / 700.f + (s < w ? s * s : w * w + 2 * w * (s - w)) / (420.f * 420.f);
}
/* How many cards have landed, how many show their face. */
static inline unsigned ch_landed(int64_t t) { unsigned n = 0; for (int k = 0; k < RUSH_GIFTS; ++k) n += t >= CH_FIRST + k * CH_NEXT + CH_FLY * 3 / 4; return n; }
static inline unsigned ch_turned(int64_t t) { unsigned n = 0; for (int k = 0; k < RUSH_GIFTS; ++k) n += t >= CH_TURN_AT + k * CH_TURN_NEXT + CH_TURN / 2; return n; }
/* The war funds while the new money is counted in. */
static inline unsigned ch_count(const RushOffer *o, int64_t since) {
    return o->before + (unsigned)((float)(o->after - o->before) * ro_ease(ch_part(since, CT_COUNT, CT_COUNTED - CT_COUNT)) + .5f);
}
#endif
