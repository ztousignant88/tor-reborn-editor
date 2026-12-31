/* What the rivals of a run carry (output/rush-mode/rivals-plan.md, version 7).
 *
 * A rival and each companion have four stacks of their own in a battle: Oberyth, two supplies that suit them, and a third that is one
 * roll: a book (rivals only, from shop level 4), something scarce, or another supply. Who runs leaves one stack with every move, on
 * the tile it began on. Who vanishes by magic leaves two. Who falls leaves the rest, and so does a rival whom a Shift Stone saves
 * from a lethal blow. A rival who dies leaves their gear too. What nobody dropped leaves the map with them.
 *
 * The stacks are made once, before the first turn, from the seed of the encounter, and never rolled again; a save out of the battle
 * keeps them (rush_quick.h). When it is that somebody ran, vanished or fell, the rivals' own files say (RvLoot).
 *
 * Bags are the game's. What lies on the field it keeps in a list of 450 things (battle+0x1b90), each with the number of the unit that
 * had it, and a bag is a picture (battle+0x1b50) with that number: whoever picks it up gets everything of the number. A trail needs
 * several, so each bag gets a number no unit has. Both lists are in the game's own saves.
 *
 * Part of rush_mode.h, game thread. */
#ifndef RUSH_LOOT_H
#define RUSH_LOOT_H
enum { LB_STACKS = 4, LB_FIRST = 100, LB_THINGS = 450, LB_BAGS = 30, LB_LATE = 0x80, LB_BOOK = 1549, LB_LAST_BOOK = 1600, LB_LOW = 1400 };
typedef struct { uint16_t id; uint8_t count, spare; } LbStack;
typedef struct {
    uint16_t made;                                           /* a bit for each who has theirs */
    uint8_t gone[RV_CARRIERS];                               /* how many of the four are spent */
    uint8_t spare;
    LbStack stack[RV_CARRIERS][LB_STACKS];                   /* in the order they are dropped */
} LbState;
static LbState lb;
#include "rush_loot_receipt.h"

/* ---- what suits whom ---- */
typedef struct { uint16_t id; uint8_t weight, from; } LbFind;    /* from: the shop level; weight with LB_LATE: seldom before level 13, never before 10 */
typedef struct { LbFind find[40]; unsigned n; } LbList;
#define LB_GEMS(w) {1488, w, 1}, {1489, w, 1}, {1490, w, 1}, {1491, w, 1}, {1492, w, 1}
#define LB_WYRM(w) {1534, w, 1}, {1535, w, 1}, {1536, w, 1}, {1537, w, 1}, {1538, w, 1}, {1539, w, 1}
static const LbFind lb_knight[] = {{1536, 6, 1}, {1476, 4 | LB_LATE, 1}, {1545, 3 | LB_LATE, 1}},
    lb_warrior[] = {{1532, 4, 1}, {1533, 4, 1}, {1540, 3, 1}},
    lb_archer[] = {{1531, 4, 1}, {1542, 4, 1}, {1547, 3 | LB_LATE, 1}, {1548, 3 | LB_LATE, 1}},
    lb_ninja[] = {{1538, 5, 1}, {1533, 5, 1}, {1493, 1, 1}, {1494, 1, 1}, {1495, 1, 1}, {1496, 1, 1}, {1497, 1, 1}, {1498, 1, 1}},
    lb_spear[] = {{1541, 8, 1}, {1495, 1, 1}, {1498, 1, 1}}, lb_sword[] = {{1541, 1, 1}, {1495, 4, 1}, {1498, 4, 1}}, lb_rune[] = {{1541, 4, 1}, {1495, 4, 1}, {1498, 4, 1}},
    lb_song[] = {{1542, 4, 1}, {1494, 4, 1}, {1541, 3, 1}},
    lb_rogue[] = {{1532, 4, 1}, {1533, 4, 1}, {1499, 3, 1}},
    lb_vartan[] = {{1542, 4, 1}, {1493, 4, 1}, {1495, 4, 1}},
    lb_wizard[] = {{1543, 5, 1}, LB_GEMS(2), {1478, 5, 1}, {1541, 1, 1}, {1542, 1, 1}},
    lb_cleric[] = {{1541, 4, 1}, {1542, 4, 1}, {1499, 4, 1}},
    lb_dead[] = {{1544, 5, 1}, {1500, 4, 1}},
    lb_wyrm[] = {LB_WYRM(3)}, lb_dragon[] = {LB_WYRM(3), {1478, 3, 1}},
    lb_tamer[] = {{1531, 4, 1}, {1532, 4, 1}, {1533, 4, 1}, {1540, 3, 1}},
    lb_gryphon[] = {{1541, 3, 1}, {1542, 4, 1}, {1505, 4, 1}},
    lb_golem[] = {{1478, 6, 1}, {1476, 4 | LB_LATE, 1}},
    lb_octopus[] = {{1543, 4, 1}, {1505, 4, 1}, {1507, 4, 1}}, lb_cyclops[] = {{1544, 4, 1}, {1505, 4, 1}, {1507, 4, 1}},
    lb_pumpkin[] = {{1414, 5, 1}, LB_GEMS(1), {1542, 4, 1}},
    /* ordinary ones of their own */
    lb_own_rune[] = {{1480, 4, 1}, {1483, 4, 7}, {1503, 4, 7}},
    lb_own_song[] = {{1505, 4, 1}, {1502, 4, 4}, {1503, 4, 7}, {1483, 4, 7}},
    lb_own_rogue[] = {{1507, 4, 1}, {1481, 4, 4}, {1482, 4, 4}, {1516, 4, 4}},
    lb_own_vartan[] = {{1501, 4, 1}, {1480, 4, 1}, {1483, 4, 7}, {1503, 4, 7}},
    lb_cheap[] = {{1463, 1, 1}, {1511, 1, 1}, {1512, 1, 1}};
/* What the shops sell when they are at a level is what soldiers carry then. */
static const uint16_t lb_shop[5][6] = {{1479, 1480, 1507, 1501, 1525}, {1481, 1482, 1480, 1502, 1526}, {1483, 1482, 1481, 1503, 1507},
                                       {1483, 1484, 1486, 1528, 1524}, {1485, 1483, 1487, 1504, 1523, 1529}};
static const uint8_t lb_shop_from[5] = {1, 4, 7, 10, 13};
typedef struct { const LbFind *scarce, *own; uint8_t scarce_n, own_n, monster; } LbFamily;      /* monster: 1: what they are made of comes first; 2: metal */
static LbFamily lb_family(unsigned job, unsigned body, int dead, uint32_t worn) {
#define LB_IS(a) (LbFamily){.scarce = lb_##a, .scarce_n = RH_LEN(lb_##a)}
#define LB_OWN(a, b) (LbFamily){.scarce = lb_##a, .scarce_n = RH_LEN(lb_##a), .own = lb_own_##b, .own_n = RH_LEN(lb_own_##b)}
    LbFamily f;
    if (job >= BE_FIRST && job < BE_FIRST + BE_MANY) job = be_ordinary[job - BE_FIRST];
    job = rv_base_job(job);
    body = rv_base_body(body);
    if (job >= 81 && job <= 96) job -= 80;                   /* the Templar version of a class */
    if (dead || (body >= 183 && body <= 198)) return LB_IS(dead);
    if (job >= 27 && job <= 35) { f = LB_IS(dragon); f.monster = 1; return f; }
    if (job >= 36 && job <= 39) { f = LB_IS(golem); f.monster = 2; return f; }
    if (job == 40 || job == 41) { f = LB_IS(gryphon); f.monster = 1; return f; }
    if (job == 42) { f = LB_IS(octopus); f.monster = 1; return f; }
    if (job == 43) { f = LB_IS(cyclops); f.monster = 1; return f; }
    const int spear = worn >> 7 & 1, sword = worn >> 3 & 1;
    if (job == 5) return spear && !sword ? LB_OWN(spear, rune) : sword && !spear ? LB_OWN(sword, rune) : LB_OWN(rune, rune);
    if (job == 62) return LB_OWN(song, song);
    if (job == 12) return LB_OWN(rogue, rogue);
    if (job == 58) return LB_OWN(vartan, vartan);
    if (body >= 199 && body <= 210) return LB_IS(pumpkin);
    if (body >= 171 && body <= 174) return LB_IS(wyrm);
    switch (job) {
    case 1: case 8: return LB_IS(warrior);
    case 2: case 13: return LB_IS(archer);
    case 9: case 11: return LB_IS(ninja);
    case 3: case 15: case 21: return LB_IS(wizard);
    case 4: case 18: return LB_IS(cleric);
    case 16: case 17: return LB_IS(dead);
    case 10: return LB_IS(wyrm);
    case 14: return LB_IS(tamer);
    case 22: case 23: case 26: return LB_IS(pumpkin);
    default: return LB_IS(knight);                           /* 6, 7, and Hoplites and Juggernauts */
    }
#undef LB_IS
#undef LB_OWN
}

/* ---- the recipes ---- */
/* Which supplies the recipes for these kinds of gear take, and which those the player has the book for. The recipe is five numbers: the
 * book and what goes in. */
typedef struct { uint8_t fits[LB_LAST_BOOK + 1 - LB_LOW], known[LB_LAST_BOOK + 1 - LB_LOW]; uint32_t kinds[LB_LAST_BOOK + 1 - LB_BOOK]; uint8_t owned[LB_LAST_BOOK + 1 - LB_BOOK]; } LbBooks;
static void lb_recipe(LbBooks *b, const uint8_t *in, int fits, unsigned kind) {
    const unsigned book = rv_u16(in);
    if (book < LB_BOOK || book > LB_LAST_BOOK) return;
    if (kind < 32) b->kinds[book - LB_BOOK] |= 1u << kind;
    for (unsigned k = 1; k < 5; ++k) {
        const unsigned id = rv_u16(in + 2 * k);
        if (id < LB_LOW || id > LB_LAST_BOOK) continue;
        b->fits[id - LB_LOW] |= (uint8_t)fits;
        b->known[id - LB_LOW] |= b->owned[book - LB_BOOK];
    }
}
static void lb_read_books(LbBooks *b, uint32_t worn) {
    const EsTable gear = es_table(0xd68308, 152), goods = es_table(0xd68318, 0x35);
    memset(b, 0, sizeof *b);
    for (unsigned k = 0; k <= LB_LAST_BOOK - LB_BOOK; ++k) b->owned[k] = rg_owned(LB_BOOK + k) != 0;
    for (unsigned i = 1; gear.rows && i < gear.count; ++i) {
        const uint8_t *r = gear.rows + (size_t)i * gear.stride;
        if (r[2] && r[2] < 32) lb_recipe(b, r + 0x78, worn >> r[2] & 1, r[2]);
    }
    for (unsigned i = 1; goods.rows && i < goods.count; ++i) lb_recipe(b, goods.rows + (size_t)i * goods.stride + 0x1e, 0, 32);
}

/* ---- the four stacks ---- */
static int lb_taken(const LbStack *s, unsigned n, unsigned id) { for (unsigned i = 0; i < n; ++i) if (s[i].id == id) return 1; return 0; }
static void lb_add(LbList *l, const LbFind *f, unsigned n, unsigned shop, const LbStack *s, unsigned have) {
    for (unsigned i = 0; i < n && l->n < RH_LEN(l->find); ++i) {
        unsigned weight = f[i].weight & 0x7f;
        if (f[i].weight & LB_LATE) weight = shop >= 13 ? weight : shop >= 10 ? 1 : 0;
        if (!weight || shop < f[i].from || lb_taken(s, have, f[i].id) || !rg_good(f[i].id)) continue;
        l->find[l->n++] = (LbFind){f[i].id, (uint8_t)weight, 1};
    }
}
static void lb_stock(LbList *l, unsigned shop, int metal, const LbStack *s, unsigned have) {
    unsigned at = 0;
    while (at + 1 < RH_LEN(lb_shop_from) && shop >= lb_shop_from[at + 1]) ++at;
    for (unsigned k = 0; k < 6; ++k) if (lb_shop[at][k] && (!metal || lb_shop[at][k] <= 1487)) lb_add(l, &(LbFind){lb_shop[at][k], 4, 1}, 1, shop, s, have);
    if (metal) lb_add(l, &(LbFind){1468, 1, 1}, 1, shop, s, have);
    else lb_add(l, lb_cheap, RH_LEN(lb_cheap), shop, s, have);
}
static unsigned lb_draw(LbList *l, const LbBooks *b, uint32_t *seed) {
    unsigned all = 0;
    for (unsigned i = 0; i < l->n; ++i) {
        LbFind *f = l->find + i;
        const unsigned at = f->id - LB_LOW;
        if (f->weight >= 3) f->weight = (uint8_t)(f->weight + 3 * b->fits[at] + 2 * b->known[at]);
        all += f->weight;
    }
    if (!all) return 0;
    unsigned roll = rv_next(seed) % all;
    for (unsigned i = 0; i < l->n; ++i) { if (roll < l->find[i].weight) return l->find[i].id; roll -= l->find[i].weight; }
    return 0;
}
/* A supply the shops know, or what a monster is made of. */
static unsigned lb_plain(const LbFamily *f, const LbBooks *b, unsigned shop, const LbStack *s, unsigned have, uint32_t *seed) {
    LbList l = {.n = 0};
    if (f->monster == 1) lb_add(&l, f->scarce, f->scarce_n, shop, s, have);
    else if (f->own) {
        unsigned fit = 0;
        for (unsigned i = 0; i < f->own_n; ++i) fit += f->own[i].from <= shop;
        lb_add(&l, f->own, f->own_n, shop, s, have);
        if (fit < 2 || !l.n) lb_stock(&l, shop, 0, s, have);
    }
    if (!l.n) lb_stock(&l, shop, f->monster == 2, s, have);
    return lb_draw(&l, b, seed);
}
static unsigned lb_scarce(const LbFamily *f, const LbBooks *b, unsigned shop, const LbStack *s, unsigned have, uint32_t *seed) {
    LbList l = {.n = 0};
    lb_add(&l, f->scarce, f->scarce_n, shop, s, have);
    return lb_draw(&l, b, seed);
}
/* The books no ordinary shop sells: from which shop level, and the one that has to come first. */
typedef struct { uint16_t id; uint8_t from; uint16_t first; } LbBook;
static const LbBook lb_books[38] = {
    {1595, 4, 0}, {1599, 4, 0}, {1567, 4, 0}, {1572, 4, 0}, {1577, 7, 0}, {1568, 7, 0}, {1569, 7, 1568}, {1592, 7, 0}, {1553, 12, 0}, {1561, 12, 0}, {1583, 12, 0}, {1584, 12, 0}, {1551, 12, 0},
    {1573, 12, 0}, {1575, 12, 0}, {1564, 12, 0}, {1557, 12, 0}, {1552, 14, 1551}, {1554, 14, 1553}, {1555, 14, 1553}, {1556, 14, 1553}, {1558, 14, 1557}, {1559, 14, 1557}, {1560, 14, 1557},
    {1562, 14, 1561}, {1563, 14, 1561}, {1565, 14, 1564}, {1566, 14, 1564}, {1574, 14, 1573}, {1576, 14, 1575}, {1578, 14, 1577}, {1585, 14, 1584}, {1586, 14, 1583},
    {1587, 14, 1583}, {1588, 14, 1583}, {1589, 14, 1583}, {1593, 14, 1592}, {1600, 14, 0}};
static uint32_t lb_kinds(const uint8_t *ch) {               /* the kinds of gear somebody wears */
    const EsTable gear = es_table(0xd68308, 152);
    uint32_t kinds = 0;
    for (unsigned k = 0; gear.rows && k < 7; ++k) {
        const unsigned id = rv_u16(ch + 0x54 + 2 * k);
        const uint8_t *r = id && id < gear.count ? gear.rows + (size_t)id * gear.stride : NULL;
        if (r && r[2] < 32) kinds |= 1u << r[2];
    }
    return kinds;
}
static unsigned lb_book(const LbBooks *b, unsigned shop, uint32_t worn, unsigned job, uint32_t *seed) {
    uint32_t army = 0;
    unsigned weight[RH_LEN(lb_books)] = {0}, all = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) if (mm_base[RUSH_ARMY + i * RUSH_SOLDIER]) army |= lb_kinds(mm_base + RUSH_ARMY + i * RUSH_SOLDIER + 0x40);
    army &= 0x1fffff; worn &= 0x7fffffff;                    /* of the army only the weapons count */
    job = rv_base_job(job);
    for (unsigned i = 0; i < RH_LEN(lb_books); ++i) {
        const LbBook *k = lb_books + i;
        if (shop < k->from || b->owned[k->id - LB_BOOK] || (k->first && !b->owned[k->first - LB_BOOK]) || !rg_good(k->id)) continue;
        int twice = 0;
        for (unsigned w = 0; w < RV_CARRIERS; ++w) if (lb.made >> w & 1) twice |= lb_taken(lb.stack[w], LB_STACKS, k->id);
        if (twice) continue;
        const uint32_t makes = b->kinds[k->id - LB_BOOK];
        weight[i] = 2 + 6 * ((makes & worn) != 0) + 3 * ((makes & army) != 0);
        if (k->id == 1595) weight[i] = job == 3 || job == 4 || job == 15 || job == 16 || job == 21 ? 10 : 6;
        all += weight[i];
    }
    if (!all) return 0;
    unsigned roll = rv_next(seed) % all;
    for (unsigned i = 0; i < RH_LEN(lb_books); ++i) { if (roll < weight[i]) return lb_books[i].id; roll -= weight[i]; }
    return 0;
}
static unsigned lb_coin(unsigned won) { return won < 15 ? 1146 : won < 35 ? 1147 : 1148; }
/* roll: the one for the third slot, 1 to 100 */
static void lb_fill(LbStack *s, unsigned who, const uint8_t *ch, int dead, unsigned shop, unsigned won, unsigned roll, uint32_t seed) {
    static LbBooks b;
    const uint32_t worn = lb_kinds(ch);
    const unsigned job = ch[0x49];
    const LbFamily f = lb_family(job, rv_u16(ch), dead, worn);
    const int rival = who < RV_PARTY;
    lb_read_books(&b, worn);
    memset(s, 0, LB_STACKS * sizeof *s);
    s[0] = (LbStack){(uint16_t)lb_coin(won), (uint8_t)(1 + rv_next(&seed) % (rival ? 6 : 3)), 0};
    unsigned n = 1;
    for (; n < 3; ++n) {
        const unsigned many = 1 + rv_next(&seed) % 3;
        s[n] = (LbStack){(uint16_t)lb_plain(&f, &b, shop, s, n, &seed), (uint8_t)many, 0};
    }
    unsigned id = 0, many = 1 + rv_next(&seed) % 3;
    if (rival && shop >= 4 && roll <= 10 && (id = lb_book(&b, shop, worn, job, &seed)) != 0) many = 1;
    if (!id && (roll <= 10 ? rival && shop >= 4 : roll <= 35)) id = lb_scarce(&f, &b, shop, s, n, &seed);
    if (!id) id = lb_plain(&f, &b, shop, s, n, &seed);
    s[n] = (LbStack){(uint16_t)id, (uint8_t)many, 0};
    for (unsigned i = LB_STACKS; i > 1; --i) { const unsigned j = rv_next(&seed) % i; const LbStack t = s[i - 1]; s[i - 1] = s[j]; s[j] = t; }
    unsigned full = 0;                                       /* a place that stayed empty goes last, or a move would drop nothing */
    for (unsigned i = 0; i < LB_STACKS; ++i) if (s[i].id) { const LbStack t = s[i]; s[i] = s[full]; s[full++] = t; }
}
static void lb_make(unsigned who, const uint8_t *ch) {
    const RushRecord *run = rush_run();
    if (who >= RV_CARRIERS || lb.made >> who & 1 || !run) return;
    const unsigned at = who % RV_PARTY;
    const RvPerson *p = &rv_pending.members[at].who;
    uint32_t seed = rv_cast.seed ^ rv_pending.signature ^ (p->id * 0x9e3779b9u) ^ ((who + 1) * 0x85ebca6bu) ^ 0x4c6f6f74u;
    rv_next(&seed);
    const unsigned roll = 1 + rv_next(&seed) % 100;
    const uint8_t *row = who < RV_PARTY ? p->row : rv_companions[who - RV_PARTY];
    const int dead = (who < RV_PARTY && rv_form(p)) || row[30];
    lb_fill(lb.stack[who], who, ch, dead, rush_stock(run), run->won, roll, seed);
    lb.gone[who] = 0;
    lb.made |= (uint16_t)(1u << who);
    const LbStack *s = lb.stack[who];
    rush_log("Rush: %s %u of class %u carries %u x%u, %u x%u, %u x%u, %u x%u.", who < RV_PARTY ? "rival" : "companion", at, ch[0x49], s[0].id, s[0].count, s[1].id, s[1].count, s[2].id, s[2].count, s[3].id, s[3].count);
}
/* Before a turn: whoever is new on the field gets theirs. */
static void lb_turn(uint8_t *battle) {
    uint8_t *pool = rr.on && battle && rv_loot && rv_pending.arrived && !rv_pending.settled ? rv_units(battle) : NULL;
    for (unsigned i = 0; pool && i < battle_capacity_unit_count(); ++i) {
        const uint8_t *u = pool + i * VS_UNIT_STRIDE;
        const unsigned who = u[0x10] && rv_u16(u + 0x148) ? rv_carrier(u) : RV_CARRIERS;
        if (who < RV_CARRIERS) lb_make(who, u + VS_CHARACTER);
    }
}

/* ---- bags ---- */
static unsigned lb_left(unsigned who) {
    unsigned n = 0;
    if (who < RV_CARRIERS && lb.made >> who & 1) for (unsigned i = lb.gone[who]; i < LB_STACKS; ++i) n += lb.stack[who][i].id != 0;
    return n;
}
/* A number no unit has, nothing on the field and no picture; 0 if there is no room for one more bag. The game takes the oldest bag
 * away when it needs a thirty-first. At capacity 0x361010 can still merge with the first active picture
 * on this tile if it is a bag (0x3ae990). The second bank of thirty belongs to cards. */
static unsigned lb_number(const uint8_t *things, const uint8_t *pictures, uint32_t tile, unsigned *count) {
    uint8_t used[256] = {0};
    unsigned bags = 0, room = 0;
    const uint8_t *first = NULL;
    for (unsigned i = 0; i < LB_THINGS; ++i) if (rv_u16(things + 8 * i)) used[things[8 * i + 2]] = used[things[8 * i + 3]] = 1; else ++room;
    for (unsigned i = 0; i < 60; ++i) {
        const uint8_t *p = pictures + 0x160 * i;
        if (!p[0x10]) continue;
        used[p[0x124]] = 1;
        bags += i < LB_BAGS;
        if (!first && rv_u32(p + 0x14) == tile) first = p;
    }
    if (!room || (bags >= LB_BAGS && (!first || first[0x122] != 1))) return 0;
    if (*count > room) *count = room;
    for (unsigned k = LB_FIRST; k < 250; ++k) if (!used[k]) return k;
    return 0;
}
/* The next n stacks of somebody in one bag. */
static unsigned lb_lay(uint8_t *battle, unsigned who, uint32_t tile, unsigned n) {
    static uint8_t owner[VS_UNIT_STRIDE];                    /* the game asks it for its number and for nothing else (0x340ee0) */
    uint8_t *things = rv_ptr(battle + 0x1b90), *pictures = rv_ptr(battle + 0x1b50);
    n = min(n, lb_left(who));
    const unsigned owed = n;
    if (!n || (tile & 0xffe0ffe0u) || !mm_readable(things, 8 * LB_THINGS) || !mm_readable(pictures, 60 * 0x160)) return 0;
    const unsigned number = lb_number(things, pictures, tile, &n);
    if (!number) return lb_direct(battle, who, owed);
    owner[0x6e8] = (uint8_t)number;
    unsigned laid = 0;
    for (unsigned k = 0; k < n; ++k) {
        const LbStack *s = lb.stack[who] + lb.gone[who];
        if (!lb_insert(things, k, s, number)) break;
        ++lb.gone[who];
        ++laid;
    }
    if (laid) {
        ((void (*)(uint8_t *, uint32_t, const uint8_t *))(mm_base + 0x361010))(battle, tile, owner);
        /* A new bag waits unseen (picture+0x125) for the one who falls on it (0x3ae0a0), or for the end of the next deed, when the game
         * shows them all but those under somebody's feet (0x36be90). Nobody falls here: show it now, by the same rule. */
        const uint8_t *pool = rv_units(battle);
        int under = 0;
        for (unsigned i = 0; pool && i < battle_capacity_unit_count(); ++i) {
            const uint8_t *u = pool + i * VS_UNIT_STRIDE;
            under |= u[0x10] && !u[0x142] && rv_u32(u + 0x14) == tile;
        }
        if (!under) ((void *(*)(uint8_t *, uint32_t))(mm_base + 0x3ae0a0))(pictures, tile);
    }
    if (laid) rush_log("Rush: a bag with %u of the stacks of %s %u at %u,%u, number %u. %u left.", laid, who < RV_PARTY ? "rival" : "companion", who % RV_PARTY, tile & 31, tile >> 16, number, lb_left(who));
    /* Only the missing suffix qualifies. No item already accepted by a bag is credited again. */
    return laid + lb_direct(battle, who, owed - laid);
}
static int lb_ours(unsigned who) { return rr.on && rush.phase && rush_run() && who < RV_CARRIERS && lb.made >> who & 1; }
static void lb_ran(uint8_t *battle, unsigned who, uint32_t from) { if (lb_ours(who)) lb_lay(battle, who, from, 1); }
static void lb_vanished(uint8_t *battle, unsigned who, uint32_t at, int saved) {
    if (!lb_ours(who)) return;
    if (who < RV_PARTY) {
        const unsigned left = lb_left(who), due = saved ? left : min(2u, left);
        if (due && lb_lay(battle, who, at, due) != due) {
            rush_log("Rush: rival %u drop refused outside bag capacity handling, inventory or item unavailable.", who);
            return;
        }
    }
    lb.gone[who] = LB_STACKS;
}
/* Somebody falls, and the game rolls for what they leave: the rest of the stacks is what the row gives for certain. The game asks this
 * three times for one blow, and for blows that never land: it works everything out first, puts the field back, and does it again. Only
 * what it does last stays. So nothing is spent here; whoever has really fallen is never asked for more. */
/* A rival who dies leaves all they wear as well (the user, 30 December 2026), as a soldier of ours does (0x39fc40). Not what nobody can
 * lose, and not the claws and the lent weapons that are no goods. Their companions leave gear as any other enemy does: now and then. */
static unsigned lb_worn(const uint8_t *ch, uint8_t *row) {
    const EsTable gear = es_table(0xd68308, 152);
    unsigned n = 0;
    for (unsigned k = 0; gear.rows && k < 7; ++k) {
        const uint16_t id = (uint16_t)rv_u16(ch + 0x54 + 2 * k);
        uint8_t *place = row + 0x4a + 4 * k;
        if (!id || id >= gear.count || id == 385 || id == 386 || id == 394 || (id >= 610 && id <= 685) || gear.rows[(size_t)id * gear.stride + 81]) continue;
        memcpy(place, &id, 2);
        place[2] = 255;
        ++n;
    }
    return n;
}
static void lb_fell(unsigned who, const uint8_t *ch, uint8_t *row) {
    if (!lb_ours(who)) return;
    const unsigned worn = who < RV_PARTY ? lb_worn(ch, row) : 0;
    unsigned n = 0;
    for (unsigned i = lb.gone[who]; i < LB_STACKS; ++i) {
        const LbStack *s = lb.stack[who] + i;
        uint8_t *place = row + 0x76 + 4 * n;
        if (!s->id) continue;
        memcpy(place, &s->id, 2);
        place[2] = s->count;
        place[3] = 255;
        ++n;
    }
    rush_log("Rush: what %s %u leaves if this blow lands: %u stacks and %u pieces of gear.", who < RV_PARTY ? "rival" : "companion", who % RV_PARTY, n, worn);
}
static const RvLoot lb_rivals = {lb_ran, lb_vanished, lb_fell, lb_receipt};
#endif
