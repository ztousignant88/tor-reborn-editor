/* How the enemies of a battle stand, and why nothing of it is a copy: in one tight formation, newly put together from parts (the
 * finished ones are in rush-mode.dat, made by tools/formations.py), scattered over the map as in the PSP's random battles, or spread
 * out by one of the layouts below. The places are looked for on the ground of this map each time. Part of rush_mode.h; game thread.
 * The dice are the run's own, so the same three battles lie there after a load. */
#ifndef RUSH_TROOP_H
#define RUSH_TROOP_H
#include "rush_ground.h"
enum { TR_FRONT, TR_SHOT, TR_CAST, TR_HEAL, TR_BEAST, TR_MASTER };                      /* the first four as in RushForm.role */
enum { TR_CLUMP, TR_SCATTER, TR_LAYOUT, TR_FORM = 64 };                                 /* RushCard.how: TR_LAYOUT + a layout, TR_FORM + the number of a front line */
enum { TL_LINE, TL_HIGH, TL_TWO, TL_POSTS, TL_COURT, TL_AMBUSH, TL_HUNT, TL_ROOFS, TL_GATE, TL_COLUMN, TL_NEST, TL_WAVES, TL_THREE, TL_HILL, TL_COUNT };
static const char *const tr_named[TL_COUNT] = {"line", "high ground", "two camps", "posts", "court", "ambush", "hunt", "roofs", "gate", "column", "nests", "waves", "three armies", "hill"};
static unsigned tr_role(unsigned job) {
    static const uint8_t shot[] = {2, 12, 13, 52, 123, 124}, cast[] = {3, 5, 15, 16, 17, 22, 57, 60, 61, 62, 97, 125, 126, 129, 130, 131, 138, 139, 140}, heal[] = {4, 53, 54, 55, 56, 73, 113, 114};
    if (job > 80 && job < 97) job -= 80;                     /* the Templars, one for each of the sixteen */
    if (job == 14) return TR_MASTER;
    if ((job >= 27 && job < 44) || (job >= 151 && job < 165)) return TR_BEAST;
    return memchr(shot, (int)job, sizeof shot) ? TR_SHOT : memchr(cast, (int)job, sizeof cast) ? TR_CAST : memchr(heal, (int)job, sizeof heal) ? TR_HEAL : TR_FRONT;
}
/* +0x94 of a row: how the unit thinks. 0 is the game's word for "the player gives the orders", on whatever side it stands, and
 * so it is in every row of a recruit. Somebody of those who fights for another side thinks like the story's own soldiers:
 * the same people in the same class, else the class, else what most of its kind have; of several the one nearest to this level. */
enum { RUSH_MIND = 0x94 };
static uint8_t rush_mind(const uint8_t *row, unsigned level) {
    static const uint8_t most[] = {[TR_FRONT] = 12, [TR_SHOT] = 23, [TR_CAST] = 63, [TR_HEAL] = 53, [TR_BEAST] = 12, [TR_MASTER] = 33};
    unsigned best = ~0u;
    uint8_t mind = most[tr_role(row[6])];
    for (unsigned i = 0; i < rush_data.n_foes; ++i) {
        const RushFoe *f = rush_data.foes + i;
        if (f->job != row[6] || !f->row[RUSH_MIND]) continue;
        const unsigned off = (memcmp(f->row + 2, row + 2, 2) ? 256u : 0) + (unsigned)abs((int)f->gear - (int)level);
        if (off < best) { best = off; mind = f->row[RUSH_MIND]; }
    }
    return mind;
}
static void rush_think(uint8_t *row, unsigned level) { if (!row[RUSH_MIND]) row[RUSH_MIND] = rush_mind(row, level); }
static int tr_low(unsigned role) { return role == TR_FRONT || role == TR_BEAST; }       /* they stand in front */

/* ---- the field: how far each tile is from our twelve places ---- */
typedef struct { uint16_t c[GD_CELLS]; unsigned n; } TrList;
static struct {
    uint16_t block[12];
    uint8_t mine[GD_CELLS], d[GD_CELLS], gap[GD_CELLS];      /* our places; steps from them; tiles from them as the crow flies */
    float h, x, y;                                           /* the middle of ours and how high it is */
    unsigned top, near_;                                     /* the farthest tile; the sizes of this start fit only close by */
    unsigned nearest;                                        /* no enemy is closer than so many tiles */
    TrList all;                                              /* where an enemy may stand */
    uint16_t used[32]; unsigned n_used;
} tr;
static float tr_dice(void) { return (float)rush_random(1000) / 1000.f; }
static int tr_field(const RushCard *card, int leap) {
    const RushStart *st = rush_data.starts + card->start;
    unsigned n = 0;
    float h = 0;
    if (!gd_open(card->map)) return 0;
    memset(tr.mine, 0, sizeof tr.mine);
    tr.x = tr.y = 0;
    for (unsigned i = 0; i < 12; ++i) {
        uint8_t at[2];
        ry_place(st, i, at);
        if (at[0] > 31 || at[1] > 31) continue;
        tr.block[n] = (uint16_t)(at[0] + 32 * at[1]);
        tr.mine[tr.block[n]] = 1;
        h += gd.all[tr.block[n]] == GD_NONE ? 0 : gd.all[tr.block[n]];
        tr.x += at[0]; tr.y += at[1];
        ++n;
    }
    if (!n) return 0;
    tr.h = h / (float)n; tr.x /= (float)n; tr.y /= (float)n;
    gd_walk(tr.d, tr.block, n, leap, NULL);
    tr.near_ = !(st->afar >> min((unsigned)card->bring, 12u) & 1) && st->close >> min((unsigned)card->bring, 12u) & 1;
    tr.nearest = tr.near_ ? 4 : 5;
    tr.top = tr.all.n = tr.n_used = 0;
    for (unsigned c = 0; c < GD_CELLS; ++c) {
        tr.gap[c] = 255;
        if (tr.d[c] == 255 || tr.mine[c]) continue;
        for (unsigned i = 0; i < n; ++i) tr.gap[c] = (uint8_t)min((unsigned)tr.gap[c], gd_man(c, tr.block[i]));
        tr.top = max(tr.top, (unsigned)tr.d[c]);
        if (tr.gap[c] >= tr.nearest) tr.all.c[tr.all.n++] = (uint16_t)c;
    }
    return tr.all.n > 0;
}
static float tr_up(unsigned c) { return (float)gd.z[c] - tr.h; }
static int tr_ok(unsigned c, unsigned low, unsigned high) { return tr.d[c] != 255 && !tr.mine[c] && tr.gap[c] >= min(low, tr.near_ ? tr.nearest : low) && tr.d[c] <= high; }
static int tr_free(unsigned c, unsigned space) {
    for (unsigned i = 0; i < tr.n_used; ++i) if (tr.used[i] == c || gd_man(c, tr.used[i]) < space) return 0;
    return 1;
}
static unsigned tr_apart(unsigned c, unsigned most) { for (unsigned i = 0; i < tr.n_used; ++i) most = min(most, gd_man(c, tr.used[i])); return most; }
static void tr_shuffle(TrList *l) { for (unsigned i = l->n; i > 1; --i) { const unsigned j = rush_random(i); const uint16_t t = l->c[i - 1]; l->c[i - 1] = l->c[j]; l->c[j] = t; } }
/* The tile of a list (c in the terms) that costs least among those that are free and SPACE tiles from everybody. -1: none. */
#define TR_PICK(best, list, space, cost) do { \
    float least_ = 1e9f; best = -1; \
    for (unsigned i_ = 0; i_ < (list)->n; ++i_) { \
        const unsigned c = (list)->c[i_]; \
        if (!tr_free(c, space)) continue; \
        const float v_ = (float)(cost); \
        if (v_ < least_) { least_ = v_; best = (int)c; } \
    } } while (0)
#define TR_LIST(list, test) do { (list)->n = 0; for (unsigned i_ = 0; i_ < tr.all.n; ++i_) { const unsigned c = tr.all.c[i_]; if (test) (list)->c[(list)->n++] = (uint16_t)c; } } while (0)
static int tr_take(int c, uint8_t at[2]) {
    if (c < 0 || tr.n_used >= 32) return 0;
    tr.used[tr.n_used++] = (uint16_t)c;
    at[0] = (uint8_t)(c & 31); at[1] = (uint8_t)(c >> 5);
    return 1;
}

/* ---- in formation ---- */
static unsigned tr_facing(float x, float y) {                /* from there to our middle */
    const float dx = tr.x - x, dy = tr.y - y, a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy;
    return a >= b ? (dx > 0 ? 0 : 2) : dy > 0 ? 1 : 3;
}
/* Ground for this formation: level enough, three of four exactly in their place and the others beside it, better a bit above us, bows and
 * healers on the higher tiles. */
static int tr_form(const RushForm *f, int flip, uint8_t at[][2]) {
    static TrList from;
    const unsigned lo = tr.near_ ? 5 : 9, hi = lo + 8, n = f->n, front = f->role[0];
    float best = -1;
    uint16_t cell[16];
    TR_LIST(&from, tr.d[c] >= lo && tr.d[c] <= hi && tr.gap[c] >= lo - 1);
    tr_shuffle(&from);
    for (unsigned k = 0; k < min(from.n, 140u); ++k) {
        const unsigned p = from.c[k], way = tr_facing((float)(p & 31), (float)(p >> 5));
        const int fx = gd_way[way][0], fy = gd_way[way][1], z = gd.z[p];
        const int beside[5][2] = {{0, 0}, {-fx, -fy}, {fy, -fx}, {-fy, fx}, {fx, fy}};
        unsigned good = 0, i = 0;
        float low = 0, high = 0;
        for (; i < n; ++i) {
            const int a = f->at[i] >> 4, b = ((f->at[i] & 15) - 8) * (flip ? -1 : 1), x = (int)(p & 31) - fx * a - fy * b, y = (int)(p >> 5) - fy * a + fx * b;
            int found = -1;
            for (unsigned t = 0; t < 5 && found < 0; ++t) {
                const int c = gd_at(x + beside[t][0], y + beside[t][1]);
                if (c < 0 || tr.d[c] == 255 || tr.mine[c] || abs(gd.z[c] - z) > 4 || tr.gap[c] + 2u < lo - 1 || abs(tr.d[c] - tr.d[p] - a) > 5 + abs(b)) continue;
                unsigned j = 0;
                while (j < i && cell[j] != c) ++j;
                if (j < i) continue;
                found = c;
                good += !t;
            }
            if (found < 0) break;
            cell[i] = (uint16_t)found;
            if (i < front) low += gd.z[found]; else high += gd.z[found];
        }
        if (i < n || good * 4 < n * 3) continue;
        const float over = front && front < n ? high / (float)(n - front) - low / (float)front : 0, up = (float)z - tr.h;
        const float v = 4.f * (float)good / (float)n + min(3.f, over) * .6f + min(3.f, up) * .4f + tr_dice() + 20;
        if (v <= best) continue;
        best = v;
        for (unsigned j = 0; j < n; ++j) { at[j][0] = (uint8_t)(cell[j] & 31); at[j][1] = (uint8_t)(cell[j] >> 5); }
    }
    return best > 0;
}

/* ---- scattered, as in the PSP's random battles ---- */
/* Twenty places are looked for and only as many taken as there are enemies, so nobody knows where the gaps are. Bows high, healers far
 * back, everybody a place of their own. The fewer they are, the nearer. */
static int tr_scatter(const uint8_t *role, unsigned n, uint8_t at[][2]) {
    static TrList from;
    const unsigned seats = min(20u, n + 2 + n / 2), hi = min(32u, 11 + 2 * n);
    float z = 0, d = 0;
    unsigned order[20], got = 0;
    TR_LIST(&from, tr.d[c] <= hi);
    if (from.n < 2 * n + 2) return 0;
    for (unsigned i = 0; i < from.n; ++i) { z += gd.z[from.c[i]]; d += tr.d[from.c[i]]; }
    z /= (float)from.n; d /= (float)from.n;
    for (unsigned r = 0; r < 4; ++r)                         /* bows first, then healers, magic, the rest */
        for (unsigned i = 0; i < seats; ++i) {
            const unsigned who = role[i % n], rank = who == TR_SHOT ? 0 : who == TR_HEAL ? 1 : who == TR_CAST ? 2 : 3;
            if (rank == r) order[got++] = i;
        }
    /* Which of the seats are left empty: the places are made for all of them. */
    tr.n_used = 0;
    unsigned filled = 0, empty = seats - n;
    for (unsigned k = 0; k < seats; ++k) {
        const unsigned i = order[k], who = role[i % n];
        int pick = -1;
        float best = -1e9f;
        for (unsigned t = 0; t < 90; ++t) {
            const unsigned c = from.c[rush_random(from.n)], s = tr_apart(c, 9);
            if (s < 2) continue;
            const float up = (float)gd.z[c] - z, back = (float)tr.d[c] - d;
            float v = (float)min(s, 4u) * 1.5f + tr_dice() * 3;
            if (who == TR_SHOT) v += min(4.f, max(-4.f, up)) * .8f;
            else if (who == TR_HEAL) v += min(3.f, max(-3.f, up)) * .4f + min(6.f, back) * .25f;
            else if (who == TR_CAST) v += min(6.f, back) * .2f;
            else v -= min(4.f, max(-4.f, up)) * .3f + min(6.f, back) * .08f;
            if (v > best) { best = v; pick = (int)c; }
        }
        if (pick < 0) { if (i >= n && empty) { --empty; continue; } return 0; }
        uint8_t to[2];
        if (!tr_take(pick, to)) return 0;
        if (i < n) { memcpy(at[i], to, 2); ++filled; }
    }
    return filled == n;
}

/* ---- the layouts ---- */
/* who: the enemies in the order fighters, beast tamers, bows, magic, healers. */
static unsigned tr_depth(unsigned role) { return role == TR_FRONT || role == TR_BEAST ? 0 : role == TR_MASTER ? 2 : role == TR_HEAL ? 4 : 3; }
/* A small army around a tile, looking our way: fighters first, bows behind them and high, healers last. */
static int tr_squad(unsigned at_, const uint8_t *role, const uint8_t *who, unsigned n, unsigned from, unsigned step, unsigned wide, uint8_t at[][2]) {
    static uint8_t near_[GD_CELLS];
    static TrList l;
    const uint16_t seed = (uint16_t)at_;
    float ux = (float)(at_ & 31) - tr.x, uy = (float)(at_ >> 5) - tr.y;
    const float far_ = sqrtf(ux * ux + uy * uy);
    unsigned side[5] = {0};
    if (far_ < 1) return 0;
    ux /= far_; uy /= far_;
    gd_walk(near_, &seed, 1, 1, tr.mine);
    TR_LIST(&l, near_[c] <= wide + 3 && tr_ok(c, 7, 34));
    for (unsigned k = from; k < n; k += step) {
        const unsigned r = role[who[k]], back = tr_depth(r), s = side[back]++;
        const float want = !s ? 0 : (float)((s + 1) / 2) * (s & 1 ? 2.f : -2.f);
        int p;
#define TR_COST ({ const float dx = (float)(c & 31) - tr.x, dy = (float)(c >> 5) - tr.y, a = dx * ux + dy * uy - (far_ + (float)back - 1.2f), b = -dx * uy + dy * ux - want; \
                   (a < 0 ? -a : a) * 1.6f + (b < 0 ? -b : b) + tr_dice() * .8f - (r == TR_SHOT || r == TR_CAST ? min(6.f, (float)gd.z[c] - (float)gd.z[at_]) * .7f : 0); })
        TR_PICK(p, &l, 2, TR_COST);
        if (p < 0) TR_PICK(p, &l, 1, TR_COST);
#undef TR_COST
        if (!tr_take(p, at[who[k]])) return 0;
    }
    return 1;
}
static void tr_ring(TrList *l, unsigned lo, unsigned hi) { TR_LIST(l, tr.d[c] >= lo && tr.d[c] <= hi && tr.gap[c] >= max(5u, lo - 3)); }
static float tr_angle(unsigned c) { return atan2f((float)(c >> 5) - tr.y, (float)(c & 31) - tr.x); }
static float tr_turn(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a < 0 ? -a : a; }
/* So many tiles with room around them, far from each other and seen from us in different directions. */
static int tr_centres(uint16_t *out, unsigned want, unsigned lo, unsigned hi, unsigned apart, float angle) {
    static TrList l;
    unsigned n = 0;
    tr_ring(&l, lo, hi);
    tr_shuffle(&l);
    for (unsigned i = 0; i < l.n && n < want; ++i) {
        const unsigned p = l.c[i];
        unsigned fits = 1, room = 0;
        for (unsigned k = 0; k < n; ++k) fits &= gd_man(p, out[k]) >= apart && tr_turn(tr_angle(p) - tr_angle(out[k])) >= angle;
        for (unsigned k = 0; k < tr.all.n && fits; ++k) room += gd_man(p, tr.all.c[k]) <= 2;
        if (fits && room >= 6) out[n++] = (uint16_t)p;
    }
    return n == want;
}
static int tr_line(const uint8_t *role, const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList l;
    tr_ring(&l, 11, 14);
    for (unsigned t = 0; l.n && t < 12; ++t) {
        const unsigned p = l.c[rush_random(l.n)];
        unsigned room = 0;
        for (unsigned k = 0; k < tr.all.n; ++k) room += gd_man(p, tr.all.c[k]) <= 3;
        if (room >= 12) return tr_squad(p, role, who, n, 0, 1, 7, at);
    }
    return 0;
}
/* On a height: bows, magic and healers on the crown, the others at its foot. */
static int tr_high(const uint8_t *role, const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList tops, crown, foot;
    static uint8_t near_[GD_CELLS];
    TR_LIST(&tops, tr.gap[c] >= 8 && tr_up(c) >= 4 && tr.d[c] >= 10 && tr.d[c] < 40);
    for (unsigned t = 0; t < 8 && tops.n; ++t) {
        int top = -1;
        for (unsigned k = 0; k < 6; ++k) { const unsigned c = tops.c[rush_random(tops.n)]; if (top < 0 || gd.z[c] > gd.z[top]) top = (int)c; }
        const uint16_t seed = (uint16_t)top;
        unsigned k = 0, ups = 0;
        gd_walk(near_, &seed, 1, 1, NULL);
        for (unsigned i = 0; i < n; ++i) ups += !tr_low(role[i]);
        TR_LIST(&crown, near_[c] != 255 && gd_man(c, seed) <= 4 && tr_ok(c, 7, 40) && gd.z[c] + 2 >= gd.z[seed]);
        TR_LIST(&foot, near_[c] != 255 && gd_man(c, seed) <= 7 && tr_ok(c, 7, 40) && gd.z[c] + 2 <= gd.z[seed] && tr.d[c] < tr.d[seed]);
        if (!ups || crown.n < max(3u, ups + 1) || foot.n < n - ups + 1) continue;
        tr.n_used = 0;
        for (; k < n; ++k) {
            int p;
            if (tr_low(role[who[k]])) TR_PICK(p, &foot, 2, (float)abs((int)tr.d[seed] - 5 - (int)tr.d[c]) + (float)gd_man(c, seed) * .3f + tr_dice() * 2);
            else TR_PICK(p, &crown, 2, (float)gd_man(c, seed) * .3f - (float)gd.z[c] + tr_dice());
            if (p < 0 && tr_low(role[who[k]])) TR_PICK(p, &foot, 1, (float)gd_man(c, seed));
            if (p < 0) TR_PICK(p, &crown, 1, (float)gd_man(c, seed));
            if (!tr_take(p, at[who[k]])) break;
        }
        if (k == n) return 1;
    }
    return 0;
}
static int tr_groups(const uint8_t *role, const uint8_t *who, unsigned n, unsigned g, unsigned lo, unsigned hi, unsigned apart, float angle, unsigned wide, uint8_t at[][2]) {
    uint16_t mid[8];
    if (g < 2 || g > 8 || !tr_centres(mid, g, lo, hi, apart, angle)) return 0;
    for (unsigned i = 0; i < g; ++i) if (!tr_squad(mid[i], role, who, n, i, g, wide, at)) return 0;
    return 1;
}
/* One sits far back and high, three guards beside it, the others along the way there. */
static int tr_court(const uint8_t *role, const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList far_, guard, way;
    static uint8_t back[GD_CELLS];
    int seat = -1, p;
    TR_LIST(&far_, tr.gap[c] >= 10 && tr.d[c] >= min(17u, tr.top * 3 / 4) && tr.d[c] <= 24);
    if (!far_.n || tr.top < 14) return 0;
    for (unsigned k = 0; k < 12; ++k) { const unsigned c = far_.c[rush_random(far_.n)]; if (seat < 0 || tr_up(c) + (float)tr.d[c] * .4f > tr_up((unsigned)seat) + (float)tr.d[seat] * .4f) seat = (int)c; }
    const uint16_t seed = (uint16_t)seat;
    gd_walk(back, &seed, 1, 1, NULL);
    TR_LIST(&guard, back[c] <= 4 && gd_man(c, seed) <= 2);
    TR_LIST(&way, tr.gap[c] >= 7 && tr.d[c] >= 9 && tr.d[c] + 4 <= tr.d[seed] && back[c] != 255 && tr.d[c] + back[c] <= tr.d[seed] + 3);
    if (!tr_take(seat, at[0])) return 0;                     /* the first of them is the one it is all about */
    unsigned stay = min(3u, (n - 1) / 2);
    for (unsigned k = 0; k < n; ++k) {
        const unsigned i = who[k];
        if (!i) continue;
        if (stay && tr_low(role[i])) { TR_PICK(p, &guard, 1, (float)tr.d[c] + tr_dice()); if (p >= 0) --stay; }
        else p = -1;
        if (p < 0) TR_PICK(p, &way, 3, tr_dice() * 4 - (tr_low(role[i]) ? 0 : min(4.f, tr_up(c))) + (float)abs((int)tr.d[c] - (int)((float)tr.d[seed] * (tr_low(role[i]) ? .55f : .72f))));
        if (p < 0) TR_PICK(p, &way, 1, tr_dice());
        if (!tr_take(p, at[i])) return 0;
    }
    return 1;
}
/* From the front and from both sides at once. */
static int tr_ambush(const uint8_t *role, const uint8_t *who, unsigned n, const RushStart *st, uint8_t at[][2]) {
    static TrList part[3];
    const float ahead = atan2f((float)gd_way[st->side & 3][1], (float)gd_way[st->side & 3][0]);
    for (unsigned k = 0; k < 3; ++k) part[k].n = 0;
    for (unsigned i = 0; i < tr.all.n; ++i) {
        const unsigned c = tr.all.c[i];
        float a = tr_angle(c) - ahead;
        while (a > 3.14159265f) a -= 6.2831853f;
        while (a < -3.14159265f) a += 6.2831853f;
        if (tr.d[c] >= 9 && tr.d[c] <= 13 && tr.gap[c] >= 6 && a < .6f && a > -.6f) part[0].c[part[0].n++] = (uint16_t)c;
        else if (tr.d[c] >= 7 && tr.d[c] <= 12 && a > .9f && a < 2.4f) part[1].c[part[1].n++] = (uint16_t)c;
        else if (tr.d[c] >= 7 && tr.d[c] <= 12 && a < -.9f && a > -2.4f) part[2].c[part[2].n++] = (uint16_t)c;
    }
    if (part[0].n < 5 || part[1].n < 5 || part[2].n < 5) return 0;
    for (unsigned k = 0; k < n; ++k) {
        const TrList *l = part + k % 3;
        int p;
        TR_PICK(p, l, 2, (float)tr.d[c] * .6f - (role[who[k]] == TR_SHOT ? tr_up(c) * .5f : 0) + tr_dice() * 3);
        if (p < 0) TR_PICK(p, l, 1, (float)tr.d[c]);
        if (!tr_take(p, at[who[k]])) return 0;
    }
    return 1;
}
/* A loose crowd at one distance, everybody apart. */
static int tr_hunt(const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList l;
    tr_ring(&l, 9, 15);
    for (unsigned k = 0; k < n; ++k) {
        int p;
        TR_PICK(p, &l, 3, tr_dice() * 4 - (float)tr_apart(c, 6) * .8f);
        if (p < 0) TR_PICK(p, &l, 2, tr_dice());
        if (!tr_take(p, at[who[k]])) return 0;
    }
    return 1;
}
/* Bows and magic on edges and roofs all around. */
static int tr_roofs(const uint8_t *role, const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList tops, front, back;
    unsigned ups = 0;
    for (unsigned i = 0; i < n; ++i) ups += role[i] == TR_SHOT || role[i] == TR_CAST;
    tops.n = 0;
    for (unsigned i = 0; i < tr.all.n; ++i) {
        const unsigned c = tr.all.c[i];
        int edge = 0;
        for (unsigned k = 0; k < 4; ++k) { const int q = gd_at((int)(c & 31) + gd_way[k][0], (int)(c >> 5) + gd_way[k][1]); edge |= q >= 0 && gd.z[q] != GD_NONE && gd.z[q] + 2 <= gd.z[c]; }
        if (edge && tr_up(c) >= 3 && tr.gap[c] >= 7 && tr.gap[c] <= 15 && tr.d[c] <= 24) tops.c[tops.n++] = (uint16_t)c;
    }
    if (ups < 2 || ups * 3 < n || tops.n < 2 * ups) return 0;
    tr_ring(&front, 9, 13);
    tr_ring(&back, 13, 20);
    for (unsigned k = 0; k < n; ++k) {
        const unsigned r = role[who[k]];
        int p;
        if (r == TR_SHOT || r == TR_CAST) {
            TR_PICK(p, &tops, 3, tr_dice() * 4 - min(6.f, tr_up(c)) * .5f - (float)tr_apart(c, 5) * .6f);
            if (p < 0) TR_PICK(p, &tops, 2, tr_dice());
        } else TR_PICK(p, r == TR_HEAL ? &back : &front, 2, tr_dice() * 3 - (float)tr_apart(c, 4));
        if (!tr_take(p, at[who[k]])) return 0;
    }
    return 1;
}
/* A narrow place on the only way to the ground behind it: fighters in it, the others behind. */
static int tr_gate(const uint8_t *role, const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList far_, line, plug, room;
    static uint8_t back[GD_CELLS], shut[GD_CELLS], left[GD_CELLS], best[GD_CELLS];
    unsigned least = 99, all = 0;
    int gate = -1;
    TR_LIST(&far_, tr.gap[c] >= 8 && tr.d[c] >= 15);
    if (far_.n < n) return 0;
    const uint16_t goal = far_.c[rush_random(far_.n)];
    gd_walk(back, &goal, 1, 1, NULL);
    TR_LIST(&line, back[c] != 255 && tr.d[c] + back[c] <= tr.d[goal] + 1 && tr.d[c] >= 9 && tr.d[c] <= min(16, tr.d[goal] - 5) && tr.gap[c] >= 7);
    tr_shuffle(&line);
    for (unsigned c = 0; c < GD_CELLS; ++c) all += tr.d[c] != 255;
    for (unsigned k = 0; k < min(line.n, 24u); ++k) {
        const unsigned g = line.c[k];
        unsigned wide = 0, open = 0;
        memset(shut, 0, sizeof shut);
        for (unsigned c = 0; c < GD_CELLS; ++c) if (tr.d[c] != 255 && gd_man(c, g) <= 2 && abs(tr.d[c] - tr.d[g]) <= 1) { shut[c] = 1; ++wide; }
        if (wide > 5 || wide >= least) continue;
        gd_walk(left, tr.block, 12, 1, shut);
        for (unsigned c = 0; c < GD_CELLS; ++c) open += left[c] != 255;
        if (left[goal] != 255 || all < open + wide + n + 4) continue;
        least = wide; gate = (int)g;
        memcpy(best, shut, sizeof best);
    }
    if (gate < 0) return 0;
    gd_walk(left, tr.block, 12, 1, best);
    TR_LIST(&plug, best[c]);
    TR_LIST(&room, left[c] == 255 && !best[c] && tr.d[c] <= tr.d[gate] + 8);
    for (unsigned k = 0; k < n; ++k) {
        const unsigned r = role[who[k]];
        int p = -1;
        if (tr_low(r)) TR_PICK(p, &plug, 1, tr_dice());
        if (p < 0) TR_PICK(p, &room, 1, ({ const float v = (float)gd_man(c, (unsigned)gate) - 1.5f - (float)tr_depth(r); (v < 0 ? -v : v) - (r == TR_SHOT || r == TR_CAST ? min(5.f, tr_up(c)) * .5f : 0) + tr_dice(); }));
        if (!tr_take(p, at[who[k]])) return 0;
    }
    return 1;
}
/* On the march: two by two along the way. */
static int tr_column(const uint8_t *who, unsigned n, uint8_t at[][2]) {
    static TrList far_, way;
    static uint8_t back[GD_CELLS];
    int goal = -1;
    TR_LIST(&far_, tr.gap[c] >= 8 && tr.d[c] >= 20 && tr.d[c] <= 30);
    if (!far_.n) return 0;
    for (unsigned k = 0; k < 10; ++k) { const unsigned c = far_.c[rush_random(far_.n)]; if (goal < 0 || tr.d[c] > tr.d[goal]) goal = (int)c; }
    const uint16_t seed = (uint16_t)goal;
    gd_walk(back, &seed, 1, 1, NULL);
    TR_LIST(&way, back[c] != 255 && tr.d[c] + back[c] <= tr.d[goal] + 2 && tr.d[c] >= 9 && tr.gap[c] >= 7);
    const float step = (float)(min(27, (int)tr.d[goal]) - 9) / (float)max(1u, (n - 1) / 2);
    for (unsigned k = 0; k < n; ++k) {
        int p;
        TR_PICK(p, &way, 1, ({ const float v = (float)tr.d[c] - 9 - (float)(k / 2) * step; (v < 0 ? -v : v) * 2 + tr_dice(); }));
        if (!tr_take(p, at[who[k]])) return 0;
    }
    return 1;
}
static int tr_layout(unsigned what, const RushStart *st, const uint8_t *role, unsigned n, uint8_t at[][2]) {
    static const uint8_t rank[] = {0, 2, 3, 4, 0, 1};        /* TR_FRONT ... TR_MASTER */
    static TrList near_;
    uint8_t who[RUSH_FOES];
    unsigned got = 0, beasts = 0;
    float z = 0;
    for (unsigned r = 0; r < 5; ++r) for (unsigned i = 0; i < n; ++i) if (rank[role[i]] == r) who[got++] = (uint8_t)i;
    for (unsigned i = 0; i < n; ++i) beasts += role[i] == TR_BEAST;
    tr.n_used = 0;
    switch (what) {
    case TL_LINE: return tr_line(role, who, n, at);
    case TL_HIGH: return tr_high(role, who, n, at);
    case TL_TWO: return tr_groups(role, who, n, 2, 9, 16, 8, .6f, 5, at);
    case TL_POSTS: { const unsigned g = max(3u, (10 * n + 13) / 26); return tr_groups(role, who, n, g, 8, 24, 7, 0, 4, at) || (tr.n_used = 0, tr_groups(role, who, n, g, 8, 24, 5, 0, 4, at)); }
    case TL_COURT: return tr_court(role, who, n, at);
    case TL_AMBUSH: return tr_ambush(role, who, n, st, at);
    case TL_HUNT: return tr_hunt(who, n, at);
    case TL_ROOFS: return tr_roofs(role, who, n, at);
    case TL_GATE: return tr_gate(role, who, n, at);
    case TL_COLUMN: return tr_column(who, n, at);
    case TL_NEST: return beasts * 3 >= n && tr_groups(role, who, n, max(2u, (2 * n + 3) / 7), 9, 20, 6, 0, 4, at);
    case TL_HILL:                                            /* only where we begin high up: they come from below, on three sides */
        TR_LIST(&near_, tr.gap[c] <= 12);
        for (unsigned i = 0; i < near_.n; ++i) z += gd.z[near_.c[i]];
        return near_.n >= 30 && tr.h - z / (float)near_.n >= 3 && tr_groups(role, who, n, 3, 8, 15, 6, .5f, 4, at);
    default: return 0;
    }
}
/* Everybody on ground of their own that can be reached, and nobody too near. */
static int tr_sound(const RushCard *card) {
    for (unsigned i = 0; i < card->foes; ++i) {
        const int c = gd_at(card->foe_tile[i][0], card->foe_tile[i][1]);
        if (c < 0 || tr.d[c] == 255 || tr.mine[c] || tr.gap[c] < (tr.near_ ? 2u : 3u)) return 0;
        for (unsigned j = 0; j < i; ++j) if (!memcmp(card->foe_tile[i], card->foe_tile[j], 2)) return 0;
    }
    return 1;
}
#undef TR_PICK
#undef TR_LIST
#endif
