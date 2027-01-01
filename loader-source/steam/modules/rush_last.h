/* The last eight challenges of the Palace. Four change what a fall, a kill or a spell means:
 *   Blood Magic      the game knows spells that are paid with HP, it only has none. For one battle all of them are.
 *   Bloodlust        whoever fells somebody has the next turn: their waiting time ends at once.
 *   Parting Gift     whoever falls bursts at the end of the turn, before the game looks who has won.
 *   The Dead ...     everybody is undead, as the game understands it; what happens to ours is taken back afterwards.
 * and four change who is there:
 *   Strangers        six borrowed soldiers join for this battle, and the game's own line-up offers nobody else.
 *   Let It Sleep     a dragon of the game's third side, which stays out of it until it is attacked.
 *   Hold the Gate    the game's own reinforcements, without end, and ten rounds that decide it instead of the last enemy.
 *   Your Own Dead    the enemies' list is written from the graves of this run.
 * All of it is put back when the battle is over, and what a save may hold in the middle of one when the map is there.
 * Part of rush_hall.h, inside rush_rules.h; game thread. */
#ifndef RUSH_LAST_H
#define RUSH_LAST_H
enum { LE_SPELLS = 480, LE_HP = 1, LE_MP = 2, LE_SPELL = 34, LE_PRICE = 0x475804, LE_HIDES = 0x23, LE_SHOWS = 0x19,
       LE_WAIT = 0x144, LE_HURT = 30, LE_UNDEAD = 0x20, LE_STILLED = 2,
       LE_ASLEEP = 4, LE_NEUTRAL = 4, LE_DRAGON = 27, LE_DRAGONS = 9, LE_ENDLESS = 200, LE_WAVES = 8, LE_GUARD = 10,
       LE_BURST = 121, LE_LOAD = 60, LE_HIT = 14, LE_NEXT = 44, LE_LONG = 110, LE_ROOM = 6 };

static unsigned le_dead(void);
/* Somebody has to know a spell, enough of ours have to be dead, and six strangers need six free places in the army. */
static int le_possible(const RushDare *d) {
    unsigned casts = 0, free_ = 0;
    if (d->feat == RX_DEAD) return le_dead() >= 4;
    if (d->feat == RX_SLEEPER || d->feat == RX_GATE) return fd_soldiers() >= 3;
    if (d->feat == RX_STRANGERS) {
        for (unsigned i = 0; i < RUSH_PLACES; ++i) free_ += !mm_base[RUSH_ARMY + i * RUSH_SOLDIER];
        return fd_soldiers() >= 5 && free_ >= LE_SIX;
    }
    if (d->feat != RX_BLOOD) return 1;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) { const uint8_t *ch = pw_soldier(i); for (unsigned k = 0; ch && k < 4; ++k) casts += rv_u16(ch + 0xfc + 2 * k) != 0; }
    return casts != 0;
}

/* ---- Blood Magic ---- */
static struct { uint8_t *rows, *at[LE_SPELLS]; unsigned n, shown; } le_blood;
static void le_stanch(void) {
    const uint8_t hides = LE_HIDES;
    if (le_blood.n && es_table(0xd68348, 0x84).rows == le_blood.rows)              /* a table the game has read anew is not ours any more */
        for (unsigned i = 0; i < le_blood.n; ++i) if (*le_blood.at[i] == LE_HP) *le_blood.at[i] = LE_MP;
    if (le_blood.shown && mm_base[LE_PRICE] == LE_SHOWS) mm_write(mm_base + LE_PRICE, &hides, 1);
    le_blood.n = le_blood.shown = 0;
}
/* Every spell that costs MP costs as many HP. Finishing moves and skills stay as they are. The game never lets anybody pay
 * with their last HP; its lists hide such a price, for no spell of its own has one, so they are told to show it. */
static unsigned le_bleed(void) {
    const EsTable goods = es_table(0xd68318, 0x35), fx = es_table(0xd68348, 0x84);
    const uint8_t shows = LE_SHOWS;
    if (le_blood.n && fx.rows == le_blood.rows && *le_blood.at[0] == LE_HP) return le_blood.n;
    le_stanch();
    if (!goods.rows || !fx.rows) return 0;
    le_blood.rows = (uint8_t *)fx.rows;
    for (unsigned i = 0; i < goods.count && le_blood.n < LE_SPELLS; ++i) {
        const uint8_t *g = goods.rows + (size_t)i * goods.stride;
        const unsigned id = rv_u16(g + 4);
        uint8_t *cost = id < fx.count ? (uint8_t *)fx.rows + (size_t)id * fx.stride + 7 : NULL;
        if (g[2] != LE_SPELL || !id || !cost || *cost != LE_MP || !rr_writable(cost)) continue;
        *cost = LE_HP;
        le_blood.at[le_blood.n++] = cost;
    }
    if (le_blood.n && mm_base[LE_PRICE] == LE_HIDES) le_blood.shown = mm_write(mm_base + LE_PRICE, &shows, 1) != 0;
    rush_log("Rush: %u spells cost HP now%s.", le_blood.n, le_blood.shown ? "" : ", but the lists do not show how much");
    return le_blood.n;
}

/* ---- Bloodlust ---- */
static void le_hungry(const uint8_t *u) {
    const unsigned who = u[VS_UNIT_SLOT] + 1u;
    for (unsigned i = 0; i < pf.eager_n; ++i) if (pf.eager[i] == who) return;
    if (pf.eager_n < sizeof pf.eager) pf.eager[pf.eager_n++] = (uint8_t)who;
}
/* Right before the game looks whose turn it is: the lowest waiting time, and of two alike the first on its list. */
static void le_again(uint8_t *pool) {
    while (pf.eager_n) {
        const unsigned i = pf.eager[0] - 1u;
        uint8_t *u = pool + i * VS_UNIT_STRIDE;
        const uint16_t now = 0, soon = 1;
        wchar_t name[40];
        --pf.eager_n;
        memmove(pf.eager, pf.eager + 1, pf.eager_n);
        if (i >= rk_units() || !rk_stands(u, i)) continue;
        for (unsigned k = 0; k < rk_units(); ++k) { uint8_t *o = pool + k * VS_UNIT_STRIDE; if (k != i && rk_stands(o, k) && (int16_t)rv_u16(o + LE_WAIT) <= 0) memcpy(o + LE_WAIT, &soon, 2); }
        memcpy(u + LE_WAIT, &now, 2);
        rk_called(name, u);
        rk_say(0, L"%ls acts again.", name, NULL);
        ++pf.again;
        return;
    }
}

/* ---- Parting Gift ---- */
typedef struct { void **vtable; unsigned done, tick, who, loading, count; int fx; uint32_t tile; uint8_t *battle; } LeBurst;
static int le_on_map(uint32_t tile) { return !(tile & 0xffe0ffe0u); }
/* Somebody who stood when a turn began and has fallen since. Whoever left alive has not. */
static unsigned le_fallen(const uint8_t *pool) {
    for (unsigned i = 0; i < rk_units(); ++i) if (pf.place[i] && !rv_u16(pool + i * VS_UNIT_STRIDE + 0x148)) return i;
    return RK_MOST;
}
static int le_both(const uint8_t *pool) {
    unsigned side = 0;
    for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; if (rk_stands(u, i) && u[VS_CHARACTER + 0x50] < 3) side |= u[VS_CHARACTER + 0x50]; }
    return side == 3;
}
static void le_places(const uint8_t *pool) {
    for (unsigned i = 0; i < rk_units(); ++i) {
        const uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (rk_stands(u, i)) pf.place[i] = le_on_map(rv_u32(u + 0x14)) ? rv_u32(u + 0x14) + 1 : 0;
        else if (rv_u16(u + 0x148)) pf.place[i] = 0;
    }
}
static void le_let_go(LeBurst *b) { if (b->fx) ((void (*)(int))(mm_base + 0x311780))(b->fx); b->fx = 0; }
static void le_burst_end(LeBurst *b) {
    if (b->done) return;
    le_let_go(b);
    b->done = 1;
    if (b->count) rush_log("Rush: %u of the fallen burst.", b->count);
}
static void *le_burst_free(void *object, unsigned flags) {
    le_burst_end(object);
    if (flags & 1u) HeapFree(GetProcessHeap(), 0, object);
    return object;
}
/* As poison takes HP: the game counts, shows the number, and lets fall who has none left. */
static void le_hurt(uint8_t *u, unsigned amount) {
    static uint32_t dice;
    _Alignas(16) uint8_t result[64] = {0};
    pd_roll(1);
    dice = pd.dice;
    void *hit = ((void *(*)(void *, void *, int, void *))(mm_base + 0x341eb0))(u, result, (int)amount, NULL);
    ((void (*)(void *, int))(mm_base + 0x33d770))(hit, 1);
    if (((uint8_t (*)(const void *))(mm_base + 0x343e40))(u + 0x2f0))
        rv_direct_fall(u, &dice, rv_u32(u + 0x2f0), (unsigned)((int (*)(void *, unsigned))(mm_base + 0x331a00))(u + VS_CHARACTER, 1), 1, 1, 0);
}
static void le_blast(uint8_t *pool, uint32_t tile) {
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (!rk_stands(u, i) || !le_on_map(rv_u32(u + 0x14)) || rv_distance(rv_u32(u + 0x14), tile) != 1) continue;
        le_hurt(u, max(rv_u16(u + VS_CHARACTER + 0x12e) * (unsigned)LE_HURT / 100, 1u));
        ++pf.burnt;
    }
}
/* A burst of the game's own over a tile, the one an orb of fire makes. */
static int le_ready(LeBurst *b) {
    if (!b->loading) b->fx = ((int (*)(int, uint8_t))(mm_base + 0x3124d0))(LE_BURST, 0);
    if (!b->fx) return 1;
    const int state = ((int (*)(int))(mm_base + 0x311b00))(b->fx);
    if (state == 1 && b->loading < LE_LOAD) { ++b->loading; return 0; }
    if (state != 2) le_let_go(b);
    return 1;
}
static void le_show(LeBurst *b) {
    _Alignas(16) float point[4] = {0};
    _Alignas(16) uint8_t params[0x50] = {0};
    if (!b->fx) { b->fx = rv_arrival_cloud(b->tile); return; }
    ((void *(*)(void *, int, int))(mm_base + 0x2dc4a0))(point, b->tile & 65535, b->tile >> 16);
    ((void (*)(void *, int, int))(mm_base + 0x311690))(params, b->fx, 4);
    memcpy(params + 0x20, point, sizeof point);
    ((void (*)(void *))(mm_base + 0x312540))(params);
    ((void (*)(int, const void *))(mm_base + 0x312a30))(b->fx, point);
}
static void le_burst_update(void *object) {
    LeBurst *b = object;
    uint8_t *pool = rv_primary();
    if (b->done) return;
    if (!pool || !rk_is(RX_BURST) || b->battle != rv_ptr(mm_base + 0xd6ad30) || b->battle[0x2e4e]) { le_burst_end(b); return; }
    if (!b->who) {                                            /* the next one; whoever fell to a burst bursts too, once */
        const unsigned i = le_fallen(pool);
        if (i >= RK_MOST || !le_both(pool)) { le_burst_end(b); return; }
        const uint32_t here = rv_u32(pool + i * VS_UNIT_STRIDE + 0x14);
        b->tile = le_on_map(here) ? here : pf.place[i] - 1;
        pf.place[i] = 0;
        b->who = i + 1;
        b->tick = b->loading = 0;
    }
    if (!b->tick) {
        if (!le_ready(b)) return;
        le_show(b);
        ++b->count; ++pf.bursts;
    }
    const unsigned t = b->tick++;
    if (t == LE_HIT) le_blast(pool, b->tile);
    if (t && b->fx && ((uint8_t (*)(int))(mm_base + 0x312330))(b->fx)) le_let_go(b);
    if (t >= LE_LONG || (t >= LE_NEXT && !b->fx)) { le_let_go(b); b->who = 0; }
}
static uint8_t le_burst_done(void *object) { return ((LeBurst *)object)->done != 0; }
static uint8_t le_burst_no(void *object) { (void)object; return 0; }
static void le_burst_none(void *object) { (void)object; }
static void *le_burst_vt[] = {(void *)le_burst_free, (void *)le_burst_update, (void *)le_burst_done, (void *)le_burst_no, (void *)le_burst_none, (void *)le_burst_none, (void *)le_burst_none};
/* At the end of a turn the game lines up what is still to happen; behind it stand its own wait until nobody falls any more,
 * the story's events and the question who has won. */
static void le_gifts(uint8_t *battle, uint8_t *queue) {
    uint8_t *pool = rv_primary();
    void (*append)(void *, void *) = (void (*)(void *, void *))(mm_base + 0x3ab5f0);
    if (!queue || !pool || battle != rv_ptr(mm_base + 0xd6ad30) || battle[0x2e4e]) return;
    const unsigned i = le_fallen(pool), head = rv_u32(queue + 0x88), tail = rv_u32(queue + 0x8c);
    if (i >= RK_MOST || !le_both(pool) || head >= 16 || tail >= 16 || ((tail - head) & 15) > LE_ROOM) return;       /* no room: with the next turn */
    LeBurst *job = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *job);
    if (!job) return;
    job->vtable = le_burst_vt;
    job->battle = battle;
    uint8_t *u = pool + i * VS_UNIT_STRIDE;
    void *look = u[0x10] ? ((void *(*)(uint8_t *, uint8_t *))(mm_base + 0x35f5b0))(battle, u) : NULL;
    if (look) append(queue, look);
    const unsigned was = rv_u32(queue + 0x8c);
    append(queue, job);
    if (rv_u32(queue + 0x8c) == was) HeapFree(GetProcessHeap(), 0, job);
}

/* ---- The Dead Don't Stay Down ---- */
/* The army as it was before this battle: whoever is exorcised in it is gone for the game, but not for the Palace. */
static struct { unsigned on, back, won; uint32_t seed; uint8_t soldier[RUSH_PLACES][RUSH_SOLDIER]; } le_keep;
static int le_is_undead(const uint8_t *ch) { return ((uint8_t (*)(const uint8_t *))(mm_base + 0x334710))(ch) != 0; }
static uint8_t *le_bit(unsigned place) { return pd.undead + place / 8; }
/* The enemies come undead from their list. Ours are from the first turn on. */
static void le_curse(uint8_t *pool) {
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE, *ch = u + VS_CHARACTER;
        if (!rk_stands(u, i) || ch[0x50] != 1 || ch[0x51] >= RUSH_PLACES || ch[0x4e] & LE_UNDEAD) continue;
        *le_bit(ch[0x51]) |= (uint8_t)(1u << (ch[0x51] & 7));
        ch[0x4e] |= LE_UNDEAD;
    }
}
static int le_cursed(unsigned place) { return place < RUSH_PLACES && *le_bit(place) >> (place & 7) & 1; }
/* It is won. The game counts no undead among those who learn something from it, and nobody of ours was one before. */
static void le_rest(void) {
    uint8_t *pool = rv_primary();
    if (!pool) return;
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE, *ch = u + VS_CHARACTER;
        if (!u[0x10] || u[VS_UNIT_SLOT] != i || ch[0x50] != 1 || !le_cursed(ch[0x51])) continue;
        ch[0x4e] &= (uint8_t)~LE_UNDEAD;
        if (!rv_u16(u + 0x148)) memcpy(u + 0x148, ch + 0x12e, 2);
        if (starting_status_active(u + VS_CONDITIONS, LE_STILLED)) starting_status_remove_native(u + VS_CONDITIONS, LE_STILLED, u);
    }
}
/* The same in the army's own records. */
static void le_lay(void) {
    unsigned n = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) if (le_cursed(i) && pw_soldier(i)) { mm_base[RUSH_ARMY + i * RUSH_SOLDIER + 0x40 + 0x4e] &= (uint8_t)~LE_UNDEAD; ++n; }
    if (n) rush_log("Rush: %u of ours are among the living again.", n);
    memset(pd.undead, 0, sizeof pd.undead);
}
static void le_copy(void) {
    memcpy(le_keep.soldier, mm_base + RUSH_ARMY, sizeof le_keep.soldier);
    le_keep.on = 1;
    le_keep.back = 0;
    le_keep.seed = rush_run() ? rush_run()->seed : 0;
    le_keep.won = rush_run() ? rush_run()->won : 0;
}
/* After a save was read, and when a battle is over: only the same battle of the same run may still ask for its soldiers. */
static void le_same(void) {
    const RushRecord *run = rush_run();
    if (!run || run->seed != le_keep.seed || run->won != le_keep.won) le_keep.on = 0;
}
/* Gives back who is missing, into the same place: the game takes the first free one, so the free ones before it count as taken meanwhile. */
static unsigned le_return(void) {
    unsigned n = 0;
    for (unsigned i = 0; le_keep.on && i < RUSH_PLACES; ++i) {
        uint8_t *was = le_keep.soldier[i], *now = mm_base + RUSH_ARMY + i * RUSH_SOLDIER, held[RUSH_PLACES] = {0};
        uint16_t id[11] = {0};
        unsigned count[11];
        if (!was[0] || now[0]) continue;
        for (unsigned k = 0; k < 11; ++k) { memcpy(id + k, was + 0x40 + (k < 7 ? 0x54 + 2 * k : 0x104 + 2 * (k - 7)), 2); count[k] = id[k] ? rg_owned(id[k]) : 0; }
        for (unsigned k = 0; k < i; ++k) if (!mm_base[RUSH_ARMY + k * RUSH_SOLDIER]) held[k] = mm_base[RUSH_ARMY + k * RUSH_SOLDIER] = 1;
        const uint8_t *got = ((uint8_t *(*)(void *, void *, void *, unsigned))COOP_ENGINE(0x31bd40))(mm_base + RUSH_PARTY, was + 0x40, was + 2, 1);
        for (unsigned k = 0; k < i; ++k) if (held[k]) mm_base[RUSH_ARMY + k * RUSH_SOLDIER] = 0;
        if (got != now) { rush_log("Rush: the soldier of army place %u could not come back.", i); continue; }
        memcpy(now, was, RUSH_SOLDIER);
        for (unsigned k = 0; k < 11; ++k) if (id[k] && rg_owned(id[k]) != count[k]) lo_set(id[k], count[k]);
        ++n;
    }
    if (n) rush_log("Rush: %u of ours were laid to rest for good. The Palace gives them back.", n);
    le_keep.back += n;
    return n;
}

static void ev_prepare(uint8_t *row, const RushCard *card);
static unsigned ev_rows(uint8_t *rows, uint8_t *pairs, const RushCard *card, unsigned level, unsigned room), ev_left(const uint8_t *pool, unsigned mask, unsigned n);
/* ---- Let It Sleep ---- */
static uint8_t *le_stage(void) { return rv_ptr(mm_base + 0xe8f9c8); }
static void le_order(unsigned at, uint8_t value) { uint8_t *s = le_stage(); if (s && mm_readable(s, 230) && s[at] != value) mm_write(s + at, &value, 1); }
/* The free tile nearest to the middle between us and them. */
static int le_middle(const RushCard *card, uint8_t at[2]) {
    const RushStart *st = rush_data.starts + card->start;
    const uint8_t *walk = rush_data.rival_walk + 256 * card->map;
    uint8_t party[12][2];
    int x = 0, y = 0, best = 1 << 30, n = max((int)card->foes, 1);
    for (unsigned i = 0; i < 12; ++i) ry_place(st, i, party[i]);
    for (unsigned i = 0; i < card->foes; ++i) { x += card->foe_tile[i][0]; y += card->foe_tile[i][1]; }
    x = (x / n + party[5][0]) / 2; y = (y / n + party[5][1]) / 2;
    for (unsigned q = 0; q < 1024; ++q) {
        const uint8_t here[2] = {(uint8_t)(q & 31), (uint8_t)(q >> 5)};
        int far_ = 99;
        if (!(walk[q >> 3] >> (q & 7) & 1)) continue;
        for (unsigned i = 0; i < 12; ++i) far_ = min(far_, (int)fk_far(here, party[i]));
        for (unsigned i = 0; i < card->foes; ++i) far_ = min(far_, (int)fk_far(here, card->foe_tile[i]));
        const int bad = !far_ ? 1 << 30 : abs(here[0] - x) + abs(here[1] - y) + (far_ < 3 ? (3 - far_) * 8 : 0);
        if (bad < best) { best = bad; memcpy(at, here, 2); }
    }
    return best < 1 << 30;
}
static unsigned le_dragon(const RushCard *card, unsigned level) {
    const uint32_t dice = rush.seed;                          /* the run's own dice are left alone */
    unsigned row = 0xffff;
    for (unsigned k = 0; k < LE_DRAGONS && row == 0xffff; ++k) row = rush_foe_row(LE_DRAGON + (card->map * 7u + card->start * 3u + rush.won + k) % LE_DRAGONS, level);
    if (row != 0xffff) row = rush_foe_later(row, level);
    rush.seed = dice;
    return row;
}
static uint8_t *le_third(uint8_t *pool) {
    for (unsigned i = 0; i < rk_units(); ++i) { uint8_t *u = pool + i * VS_UNIT_STRIDE; if (u[0x10] && u[VS_UNIT_SLOT] == i && u[VS_CHARACTER + 0x50] == 3) return u; }
    return NULL;
}
/* It sleeps until it is hurt or has slept enough (stays: not yet). Then the third side is at war with everybody. */
static void le_doze(uint8_t *pool, int first, int stays) {
    uint8_t *u = le_third(pool);
    const unsigned hp = u ? rv_u16(u + 0x148) : 0;
    if (first) {
        pf.dragon = hp ? 1 : 0; pf.dragon_hp = hp;
        /* The previous attempt may have woken the dragon and turned its side hostile. */
        if (hp && stays) le_order(0x1b, LE_NEUTRAL);
    }
    if (pf.dragon != 1) return;
    if (hp >= pf.dragon_hp && stays) {
        pf.dragon_hp = hp;
        if (!starting_status_active(u + VS_CONDITIONS, LE_ASLEEP) && rv_apply_mark(u, LE_ASLEEP)) starting_status_pin(u + VS_CONDITIONS, LE_ASLEEP, starting_status_row(LE_ASLEEP));
        return;
    }
    pf.dragon = 2;
    le_order(0x1b, 0);
    if (!hp) return;
    if (starting_status_active(u + VS_CONDITIONS, LE_ASLEEP)) starting_status_remove_native(u + VS_CONDITIONS, LE_ASLEEP, u);
    rk_say(0, L"The dragon wakes!", NULL, NULL);
}

/* ---- Hold the Gate ---- */
/* The six places of the enemies that are farthest from us: that is where the others come in. */
static void le_doors(uint8_t *row, const RushCard *card) {
    const RushStart *st = rush_data.starts + card->start;
    const unsigned n = min((unsigned)st->tiles, 18u);
    uint8_t party[12][2], order[18];
    for (unsigned i = 0; i < 12; ++i) ry_place(st, i, party[i]);
    for (unsigned i = 0; i < n; ++i) {
        unsigned at = i;
        while (at && fk_far(st->tile[order[at - 1]], party[5]) < fk_far(st->tile[i], party[5])) { order[at] = order[at - 1]; --at; }
        order[at] = (uint8_t)i;
    }
    for (unsigned k = 0; n && k < 6; ++k) {
        const uint8_t *t = st->tile[order[k % n]];
        row[0x3c + 3 * k] = t[0]; row[0x3d + 3 * k] = t[1];
        row[0x3e + 3 * k] = (uint8_t)ry_toward(t[0], t[1], (const uint8_t (*)[2])party, min(12u, (unsigned)card->bring), st->face);
    }
}
/* What the battle's own record needs for a challenge, before it is written. The hall's rule is not in force yet, only sworn. */
static void le_prepare(uint8_t *row, const RushCard *card) {
    const RushDare *d = rush_run() ? rush_dare(pd.sworn) : NULL;
    ev_prepare(row, card);
    if (!d) return;
    if (d->feat == RX_SLEEPER) { row[0x13] = 1; row[0x15] = 0; row[0x1b] = LE_NEUTRAL; }
    if (d->feat == RX_GATE) { row[0x14] = LE_ENDLESS; row[0xd4] = 0; row[0xd5] = 1; le_doors(row, card); }
}
/* More rows behind the enemies of the card. Returns how many there are now. */
static unsigned le_more(uint8_t *rows, uint8_t *pairs, const RushCard *card, unsigned level, unsigned room) {
    unsigned n = ev_rows(rows, pairs, card, level, room);
    uint8_t at[2];
    if (rk_is(RX_SLEEPER) && n < room && n < RUSH_FOES && le_middle(card, at)) {
        const RushFoe *f = rush_foe(le_dragon(card, level));
        uint8_t *r = rows + 196 * n;
        if (!f) return n;
        memcpy(r, f->row, 196);
        rush_dress(r, level, f->gear ? f->gear : 1);
        r[8] = r[9] = r[0x11] = 0;
        r[0x0a] = at[0]; r[0x0b] = at[1]; r[0x0d] = 1; r[0x10] = 3;
        r[0x0c] = (uint8_t)ry_toward(at[0], at[1], (const uint8_t (*)[2])card->foe_tile, card->foes, 0);
        memcpy(pairs + 8 * n++, &f->actor, 8);
        rush_log("Rush: a dragon of class %u sleeps at %u,%u.", f->job, at[0], at[1]);
    } else if (rk_is(RX_GATE)) {
        for (unsigned i = 0; i < min((unsigned)card->foes, (unsigned)LE_WAVES) && n < room; ++i, ++n) {        /* rows of kind 2 are what the game draws reinforcements from */
            memcpy(rows + 196 * n, rows + 196 * i, 196);
            memcpy(pairs + 8 * n, pairs + 8 * i, 8);
            rows[196 * n + 0x0d] = 2; rows[196 * n + 0x0e] = 20; rows[196 * n + 0x1a] = 0;
        }
    }
    return n;
}
/* How many of a side are still to be beaten (mask 4: the enemies). The gate is held when the rounds are over, not before. */
static unsigned (*le_next_left[3])(void *, unsigned);
static unsigned le_left(unsigned k, void *pool, unsigned mask) {
    const unsigned n = le_next_left[k](pool, mask);
    return mask != 4 || !rk_is(RX_GATE) || !pf.shown ? ev_left(pool, mask, n) : !pf.pieces ? 0 : max(n, 1u);
}
static unsigned le_left_0(void *pool, unsigned mask) { return le_left(0, pool, mask); }
static unsigned le_left_1(void *pool, unsigned mask) { return le_left(1, pool, mask); }
static unsigned le_left_2(void *pool, unsigned mask) { return le_left(2, pool, mask); }
/* The rule did not take: nobody else may come, or the battle would never end. */
static void le_off(void) { if (rk_is(RX_GATE)) le_order(0x14, 0); }

/* ---- Your Own Dead ---- */
static unsigned le_dead(void) { unsigned n = 0; for (unsigned i = 0; i < pd.graves; ++i) n += pd.grave[i].what == PD_SOLDIER; return n; }
/* The last one who fell stands first, in what they wore. i: the place in the enemies' list; who: which of ours, from the last. */
static void le_raise(uint8_t *row, uint8_t *pair, unsigned i, unsigned level, unsigned who) {
    unsigned at = PD_GRAVES;
    row[0x1e] = 1;
    for (unsigned k = 0, n = 0; k < pd.graves && at == PD_GRAVES; ++k) if (pd.grave[pd.graves - 1 - k].what == PD_SOLDIER && n++ == who) at = pd.graves - 1 - k;
    if (at == PD_GRAVES || i >= RUSH_FOES) return;
    const PdGrave *g = pd.grave + at;
    const PdKit *kit = pd.kit + at;
    const EsTable goods = es_table(0xd68318, 0x35);
    const RushFoe *f = fk_like(g->job);
    uint8_t keep[4];
    unsigned own = 0;
    memcpy(keep, row + 0x0a, 4);
    memcpy(row, f->row, 196);
    memcpy(row + 2, &g->sheet, 2);
    row[6] = g->job; row[0x98] = g->element; row[0x1b] = row[0x1c] = 0;
    rush_dress(row, level, f->gear ? f->gear : 1);
    for (unsigned k = 0; k < 7; ++k) own |= kit->gear[k];
    if (own) {
        memset(row + RD_SKILL, 0, 16); memset(row + RD_GEAR, 0, 28); memset(row + RD_BAG, 0, 16); memset(row + RD_ARCANA, 0, 8);
        for (unsigned k = 0; k < 4; ++k) { memcpy(row + RD_SKILL + 4 * k, g->skill + k, 2); row[RD_SKILL + 4 * k + 2] = g->skill[k] != 0; }
        for (unsigned k = 0; k < 7; ++k) memcpy(row + RD_GEAR + 4 * k, kit->gear + k, 2);
        for (unsigned k = 0; k < 4; ++k) memcpy(row + RD_BAG + 4 * k, kit->bag + k, 2);
        for (unsigned k = 0, n = 0; k < 4 && goods.rows; ++k) if (kit->spell[k] > 1000 && kit->spell[k] - 1000u < goods.count) memcpy(row + RD_ARCANA + 2 * n++, goods.rows + (kit->spell[k] - 1000u) * goods.stride + 4, 2);
        rd_ranks(row, level, 0);
    }
    memcpy(row + 0x0a, keep, 4);
    row[8] = row[9] = row[0x11] = 0;
    row[0x10] = 2; row[0x1e] = 1;
    memcpy(pair, &f->actor, 8);
    fk_look(row, pair);
    memcpy(pf.lent[i], g->trait, PL_MOST);
    for (unsigned k = 0; k < PL_MOST; ++k) if (!rv_trait(pf.lent[i][k]) || !rush_trait(pf.lent[i][k])) pf.lent[i][k] = 0;
    memcpy(pf.called[i], g->name, FK_NAME);
    pf.called[i][FK_NAME - 1] = 0;
    ++pf.risen;
}

/* ---- Strangers ---- */
static unsigned rush_join_as(const RushFoe *f, unsigned level, unsigned guest);
static unsigned le_team(void) { return pd.guest.team && pd.guest.team <= RUSH_TEAMS ? pd.guest.team : 1 + rush.won % RUSH_TEAMS; }
static const RushFoe *le_member(unsigned code) {
    for (unsigned i = 0; i < rush_data.n_pool && i < rush_data.n_heroes; ++i) {
        const RushWho *w = rush_data.pool + i;
        if (code < RUSH_ANY ? w->number == code : code >= RUSH_SINGER ? w->kind == 3 && (w->job == FD_SING) == (code == RUSH_SINGER) : w->kind == 1 && w->job == code - RUSH_ANY) return rush_data.heroes + i;
    }
    return NULL;
}
static int le_guest(const uint8_t *ch) {                      /* which of the six; -1: nobody of them */
    if (ch[0x50] == 1 && ch[0x51] < RUSH_PLACES) for (unsigned k = 0; k < LE_SIX; ++k) if (pd.guest.place[k] == ch[0x51] + 1 && pd.guest.sheet[k] == rv_u16(ch)) return (int)k;
    return -1;
}
static uint8_t *le_lines(void) { return ((uint8_t *(*)(void))COOP_ENGINE(0x2c80e0))() + 0x5af6; }      /* the saved line-ups: five times twelve places of x, y, army place, spare; then which one is used */
static uint16_t le_owned[2000];
/* Three of the story's variables for each of its fifty people: with the army, what became of them, where. */
static const uint16_t le_tales[3] = {0x1d6, 0x208, 0x23a};
static unsigned le_tale(unsigned j, unsigned who) { return ((unsigned (*)(void *, unsigned))COOP_ENGINE(0x2cdbd0))(mm_base + RUSH_PLAY, le_tales[j] + who); }
static void le_untell(void) {
    for (unsigned k = 0; k < LE_SIX; ++k) for (unsigned j = 0; pd.guest.who[k] && pd.guest.who[k] < 50 && j < 3; ++j)
        ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x2cf2a0))(mm_base + RUSH_PLAY, le_tales[j] + pd.guest.who[k], pd.guest.told[j][pd.guest.who[k]]);
}
/* What the six brought goes with them, but not what they used up, nor what was ours. */
static void le_settle(void) {
    unsigned n = 0;
    for (unsigned k = 0; k < LE_LEDGER; ++k) {
        const unsigned id = pd.guest.item[k].id, lent = pd.guest.item[k].lent, had = pd.guest.item[k].had;
        if (!id || !lent) continue;
        const unsigned now = rg_owned(id), left = now >= had + lent ? now - lent : min(now, had);
        if (left != now) lo_set(id, left);
        for (unsigned i = 0, worn = 0; i < RUSH_PLACES; ++i) {                    /* one of ours may have put it on */
            uint8_t *ch = mm_base + RUSH_ARMY + i * RUSH_SOLDIER + 0x40;
            if (!pw_soldier(i)) continue;
            for (unsigned g = 0; g < 11; ++g) {
                uint8_t *slot = ch + (g < 7 ? 0x54 + 2 * g : 0x104 + 2 * (g - 7));
                if (rv_u16(slot) != id || ++worn <= left) continue;
                memset(slot, 0, 2);
                ep_refresh_skill_stats(ch);
            }
        }
        ++n;
    }
    memset(pd.guest.item, 0, sizeof pd.guest.item);
    if (n) rush_log("Rush: the strangers took %u kinds of things along.", n);
}
/* They leave, the way the game dismisses somebody. again: the map is there; whatever came after the battle is over as well. */
static void le_farewell(int again) {
    unsigned gone = 0;
    for (unsigned k = 0; k < LE_SIX; ++k) {
        const unsigned place = pd.guest.place[k] - 1u;
        uint8_t *ch = place < RUSH_PLACES ? (uint8_t *)(uintptr_t)pw_soldier(place) : NULL;
        if (!ch || rv_u16(ch) != pd.guest.sheet[k]) continue;
        ((void (*)(void *))COOP_ENGINE(0x3494e0))(ch);
        ((void (*)(void *, void *))COOP_ENGINE(0x2cd710))(mm_base + RUSH_PLAY, ch);
        ((int (*)(void *, void *))COOP_ENGINE(0x31d7c0))(mm_base + RUSH_PARTY, ch);
        ++gone;
    }
    if (gone) rush_log("Rush: %u strangers left.", gone);
    if (pd.guest.lined) {
        le_untell();
        uint8_t *lines = le_lines();
        for (unsigned i = 0; i < 60; ++i) {
            const uint8_t *was = pd.guest.line + 4 * i;
            memcpy(lines + 4 * i, was, 4);
            if (was[2] < 128 && !pw_soldier(was[2])) lines[4 * i + 2] = 255;
        }
        memcpy(lines + 0xfa, &pd.guest.page, 4);
    }
    le_settle();
    if (!again) return;
    const uint8_t team = pd.guest.team;
    memset(&pd.guest, 0, sizeof pd.guest);
    pd.guest.team = team;
}
static int le_hire(void) {
    const RushTeam *t = rush_teams + le_team() - 1;
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256], traits[LE_SIX] = {0};
    unsigned shown, level, n = 0, items = 0;
    const uint8_t team = (uint8_t)le_team();
    le_farewell(1);
    pd.guest.team = team;
    if (!rush_read_army(unit, &shown, &level, jobs)) return 0;
    for (unsigned i = 1; i < 2000; ++i) le_owned[i] = (uint16_t)rg_owned(i);
    memcpy(pd.guest.line, le_lines(), sizeof pd.guest.line);
    memcpy(&pd.guest.page, le_lines() + 0xfa, 4);
    pd.guest.lined = 1;
    for (unsigned j = 0; j < 3; ++j) for (unsigned i = 0; i < 50; ++i) pd.guest.told[j][i] = (uint8_t)le_tale(j, i);
    for (unsigned k = 0, song = 0; k < LE_SIX; ++k) {
        const RushFoe *f = le_member(t->who[k]);
        const unsigned place = f ? rush_join_as(f, level, t->who[k] == RUSH_SINGER ? RUSH_SONG : t->who[k] == RUSH_PUMPKIN ? RUSH_PUNKIN + (RUSH_PUNKIN + song == RUSH_SONG ? ++song : song) : team == RUSH_SISTERS && t->who[k] < RUSH_ANY ? RUSH_SHAMAN << 8 | 1 : 1) : 0;
        if (t->who[k] == RUSH_PUMPKIN) ++song;
        if (!place) { rush_log("Rush: number %u of team %u cannot come.", k + 1, team); continue; }
        uint8_t *ch = mm_base + RUSH_ARMY + (place - 1) * RUSH_SOLDIER + 0x40;
        if (team == RUSH_UNDYING) ch[0x4e] |= LE_UNDEAD;
        pd.guest.place[k] = (uint8_t)place;
        pd.guest.sheet[k] = (uint16_t)rv_u16(ch);
        pd.guest.who[k] = (uint8_t)min(((unsigned (*)(void *))COOP_ENGINE(0x332370))(ch), 255u);
        pd.guest.trait[k] = traits[k] = pl_draw(2, traits, k);
        pf.lent[k][0] = traits[k];
        ++n;
    }
    for (unsigned i = 1; i < 2000 && items < LE_LEDGER; ++i) {
        const unsigned now = rg_owned(i);
        if (now > le_owned[i]) { pd.guest.item[items].id = (uint16_t)i; pd.guest.item[items].lent = (uint8_t)min(now - le_owned[i], 255u); pd.guest.item[items++].had = (uint8_t)min(le_owned[i], (uint16_t)255); }
    }
    if (n < LE_SIX) { le_farewell(1); return 0; }
    rush_log("Rush: %ls are here, at level %u, with %u kinds of things.", t->name, level, items);
    return 1;
}
/* The list of the line-up screen, 0x100 bytes for each soldier: +0xE0 who, +0xF1 the army place, +0xF2 bit 2 must come, bit 5 cannot come.
 * Nobody but the six is there. They stand in the line-up already, in the order the game itself fills it. */
static int (*le_next_list)(void);
static int le_list(void) {
    const int n = le_next_list();
    if (!rk_is(RX_STRANGERS)) return n;
    uint8_t *line = le_lines();
    int32_t page;
    memcpy(&page, line + 0xfa, 4);
    for (int i = 0; i < n && i < RUSH_PLACES; ++i) {
        uint8_t *e = mm_base + 0xf25d90 + 0x100 * i, *flag = e + 0xf2;
        const uint8_t *ch = rv_ptr(e + 0xe0);
        const int here = ch && mm_readable(ch, 0x130) && pw_ours(ch) && le_guest((const uint8_t *)ch) >= 0;
        *flag = (uint8_t)((*flag & ~0x24) | (here ? 0 : 0x20));
    }
    if (page < 0 || page > 4) return n;
    line += 48 * page;
    unsigned ours = 0, others = 0;
    for (unsigned i = 0; i < 12; ++i) if (line[4 * i + 2] < 128) { const uint8_t *ch = pw_soldier(line[4 * i + 2]); if (ch && le_guest(ch) >= 0) ++ours; else ++others; }
    if (ours && !others) return n;
    for (unsigned i = 0; i < 12; ++i) line[4 * i + 2] = 255;
    for (unsigned k = 0; k < LE_SIX; ++k) if (pd.guest.place[k]) { line[4 * k] = mm_base[0xc9edb0 + 4 * k]; line[4 * k + 1] = mm_base[0xc9edb2 + 4 * k]; line[4 * k + 2] = (uint8_t)(pd.guest.place[k] - 1); }
    return n;
}

/* ---- the three battles on offer ---- */
/* So many enemies at least: more of the same, as long as there are places. */
static void le_fill(RushCard *card, unsigned n) {
    const RushStart *s = rush_data.starts + card->start;
    for (unsigned k = 0; card->foes && card->foes < min(n, (unsigned)RUSH_FOES) && k < s->tiles; ++k) {
        int taken = 0;
        for (unsigned j = 0; j < card->foes; ++j) taken |= !memcmp(card->foe_tile[j], s->tile[k], 2);
        if (taken) continue;
        card->foe_row[card->foes] = card->foe_row[card->foes % 3];
        memcpy(card->foe_tile[card->foes++], s->tile[k], 2);
    }
}
static int le_changes(const RushDare *d) { return d->feat == RX_STRANGERS || d->feat == RX_SLEEPER || d->feat == RX_GATE; }
static void le_fit(const RushDare *d, RushCard *card, const RushCard *others, unsigned n_others) {
    if (d->feat == RX_STRANGERS) {                            /* six of them need six places */
        if (!(rush_data.starts[card->start].size % 3)) fd_move(d, card, others, n_others);
        card->bring = LE_SIX;
        le_fill(card, LE_SIX);
    } else if (d->feat == RX_SLEEPER) card->foes = min(card->foes, (uint16_t)(RUSH_FOES - 1));
    else if (d->feat == RX_GATE) card->foes = min(card->foes, (uint16_t)LE_GUARD);
}
#endif
