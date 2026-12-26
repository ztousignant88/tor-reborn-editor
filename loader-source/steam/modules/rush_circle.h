/* The Chaos Gate: what lies where at which moment. At the left the traits nobody wears, above the circle the altar with
 * three for sale, in the circle a soldier, at the right what this soldier wears, below the army. Both threads ask these
 * functions, so the sounds, the mouse and the picture cannot drift apart. Times are milliseconds. No engine access. */
#ifndef RUSH_CIRCLE_H
#define RUSH_CIRCLE_H
#include "rush_rite.h"
enum { PG_BACK = 1, PG_OBERYTH = 1149,                                    /* Platinum Oberyth, what everything here costs */
       PG_FINE = 0, PG_WAITS, PG_SAME, PG_BODY };                    /* what the page says about a trait on a soldier */
enum { GC_W = 420, GC_H = 560, GC_LEFT = 64, GC_RIGHT = 1436, GC_TOP = 132,                                  /* the two sheets of paper */
       GC_ROWS = 6, GC_ROW = 72, GC_LIST = GC_TOP + 54, GC_MERGE = GC_TOP + 494, GC_MERGE_H = 50,           /* traits in the list, the button below them */
       GC_PLACE = 82, GC_PLACES = GC_TOP + 110,                                                             /* the soldier's three places */
       GC_ICON = 56, GC_X = 960, GC_FOOT = 676, GC_MID = 662,                                               /* where the soldier stands, the middle of the circle */
       GC_STRIP = 844,                                                                                      /* the row of the army, as on the main screen */
       GC_RISE = 620, GC_CLOSE = 300, GC_STEP = 260 };                                                      /* it opens, it closes, another soldier steps in */
static const short gc_orb[3][2] = {{712, 262}, {960, 214}, {1208, 262}};
/* ---- ceremonies ---- */
enum { GV_FLY = 520, GV_END = 1500, GV_THIRD = 2500,                                 /* a trait flies into the soldier; light; a longer one for the third */
       GB_FLY = 620, GB_END = 900,                                                   /* from the altar or from the soldier into the list */
       GM_RISE = 520, GM_MEET = 2100, GM_END = 2450,                                 /* three rise from the list, circle each other, become one light */
       GM_CARD = 90, GM_CARD_FLY = 460, GM_TURN_AT = 560, GM_TURN_NEXT = 170, GM_TURN = 440, GM_READY = GM_TURN_AT + 2 * GM_TURN_NEXT + GM_TURN + 40,
       GM_GO = 620, GM_LAND = 320,
       LV_TURN = 760, LV_WALK = 1060, LV_HALT = 2000, LV_LOOK = 2300, LV_ON = 3550, LV_GONE = 4560,     /* a farewell: turns round, walks, stands, looks back, goes on, is in the light */
       LV_SHUT = 5050, LV_NEW = 4800, LV_FLY = 6000, LV_NEXT = 130, LV_LAND = 640,                       /* the gate of light closes; the new trait; all of them fly into the list */
       LV_Y = 566 };                                                                                    /* the foot of the gate of light, at the far side of the circle */
/* A farewell is done with when the soldier is in the light: from then on act_of holds the new trait as well. */
static inline int gc_left(const RushGate *g) { return g->act == GA_LEAVE && g->act_of[g->act_third & 3]; }
/* Nothing can be pointed at meanwhile. */
static inline int gc_rite(const RushGate *g) { return g->act == GA_MERGE || g->act == GA_LEAVE; }
static inline int64_t gc_lands(unsigned k) { return LV_FLY + LV_NEXT * (int64_t)k + LV_LAND; }
/* How far the soldier has gone, 0 to 1. */
static inline float gc_gone(int64_t t) {
    const float a = (float)(t - LV_WALK) / (LV_HALT - LV_WALK), b = (float)(t - LV_ON - 160) / (LV_GONE - LV_ON - 160);
    return .5f * (a <= 0 ? 0 : a >= 1 ? 1 : a * (2 - a)) + .5f * (b <= 0 ? 0 : b >= 1 ? 1 : b * b);
}
static inline int gc_land(const RushGate *g) { return g->act == GA_GIVE ? GV_FLY : g->act == GA_MERGE ? GM_MEET : GB_FLY; }
static inline int gc_end(const RushGate *g) { return g->act == GA_LEAVE ? (int)gc_lands(g->act_third) + 320 : g->act == GA_GIVE ? g->act_third ? GV_THIRD : GV_END : g->act == GA_MERGE ? GM_END : GB_END; }
/* Is something on its way that the list or the soldier does not show yet? */
static inline int gc_flying(const RushGate *g, uint64_t now) { return g->act && (int64_t)(now - g->act_at) < gc_land(g); }
static inline int gc_picking(const RushGate *g, uint64_t now) { return g->forging && g->taken && (int64_t)(now - g->taken_at) < GM_GO; }
/* How many of the list can be seen: the one that is still flying is the last. */
static inline unsigned gc_shown(const RushGate *g, uint64_t now) {
    if (gc_left(g)) {
        unsigned air = 0;
        for (unsigned k = 0; k <= g->act_third; ++k) air += (int64_t)(now - g->act_at) < gc_lands(k);
        return g->loose_count - (air < g->loose_count ? air : g->loose_count);
    }
    return g->loose_count - (g->loose_count && ((g->act == GA_BUY || g->act == GA_BACK) ? gc_flying(g, now) : gc_picking(g, now)) ? 1u : 0u);
}
static inline int gc_hides(const RushGate *g, uint64_t now, unsigned slot) { return g->act == GA_GIVE && g->act_slot == slot && gc_flying(g, now); }
static inline unsigned gc_last_top(const RushGate *g) { return g->loose_count > GC_ROWS ? g->loose_count - GC_ROWS : 0u; }
static inline int gc_row_y(int i) { return GC_LIST + GC_ROW * i + GC_ROW / 2; }
static inline int gc_slot_y(int i) { return GC_PLACES + GC_PLACE * i + GC_PLACE / 2; }
enum { GC_LIST_X = GC_LEFT + 14 + 6 + GC_ICON / 2, GC_SLOT_X = GC_RIGHT + 14 + 6 + GC_ICON / 2 };           /* the middle of the small pictures */
static inline int gc_card_hit(int x, int y) { return ch_hit(x, y); }
/* Nothing is going on that has to end first. */
static inline int gc_free(const RushGate *g) { return g->open && !g->out && !g->forging && !gc_rite(g); }
/* 1: something is under this point. */
static inline int gc_hit(const RushFrame *f, int x, int y, unsigned *zone, unsigned *row) {
    const RushGate *g = &f->gate;
    if (x >= GC_LEFT + 8 && x < GC_LEFT + GC_W - 8 && y < GC_TOP + GC_H) {
        if (y >= GC_MERGE && y < GC_MERGE + GC_MERGE_H) { *zone = RZ_MERGE; *row = 0; return 1; }
        const int i = (y - GC_LIST) / GC_ROW;
        if (y < GC_LIST || i >= GC_ROWS || g->top + (unsigned)i >= g->loose_count) return 0;
        *zone = RZ_LOOSE; *row = g->top + (unsigned)i;
        return 1;
    }
    if (x >= GC_RIGHT + 8 && x < GC_RIGHT + GC_W - 8 && y >= GC_PLACES && y < GC_PLACES + 3 * GC_PLACE) { *zone = RZ_WORN; *row = (unsigned)(y - GC_PLACES) / GC_PLACE; return f->units != 0; }
    if (x >= GC_RIGHT + 8 && x < GC_RIGHT + GC_W - 8 && y >= GC_MERGE && y < GC_MERGE + GC_MERGE_H) { *zone = RZ_LEAVE; *row = 0; return f->units != 0; }
    if (y >= GC_STRIP && x >= RC_ROW && x < RC_ROW + RC_CELL * (int)f->units) { *zone = RZ_ARMY; *row = (unsigned)(x - RC_ROW) / RC_CELL; return 1; }
    for (unsigned k = 0; k < 3; ++k) if (abs(x - gc_orb[k][0]) < 112 && y >= gc_orb[k][1] - 76 && y < gc_orb[k][1] + 140) { *zone = RZ_ALTAR; *row = k; return 1; }
    return 0;
}
#endif
