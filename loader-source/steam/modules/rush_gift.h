/* After a victory the player picks one of three rewards. This file decides what
 * is on offer and hands it over. Game thread only. Part of rush_run.h.
 *
 * Gear and spells go by steps above what a unit has now. For gear the steps are
 * what the game's own automatic loadout would put on this unit at each level,
 * and every piece's own +1 is a step of its own: Short Sword, Short Sword +1,
 * Gladius, Gladius +1 ... Spells have a tier for what they can do (rush_wares.h);
 * when a class learns one is the game's own matter and stays as it is. */
#include "rush_wares.h"
enum { RG_SLOTS = 6, RG_STEPS = 48, RG_CORE = 0x7a0 };       /* hands, head, body, arms, legs */
typedef struct { uint16_t step[RG_SLOTS][RG_STEPS]; uint8_t n[RG_SLOTS], now[RG_SLOTS]; } RgLadder;     /* now: 1 + the step the level alone gives */

static const uint8_t *rg_arm(unsigned id) {
    const EsTable arms = es_table(0xd68308, 0x92);
    return arms.rows && id && id < arms.count && id < 1000 ? arms.rows + id * arms.stride : NULL;
}
static const uint8_t *rg_good(unsigned id) {
    const EsTable goods = es_table(0xd68318, 0x35);
    return goods.rows && id > 1000 && id - 1000 < goods.count ? goods.rows + (id - 1000) * goods.stride : NULL;
}
static unsigned rg_owned(unsigned id) {
    return ((unsigned (*)(const void *, unsigned))COOP_ENGINE(0x39c8c0))(mm_base + RUSH_PARTY, id) & 0xffff;
}
static void rg_give(unsigned id, unsigned count) {
    uint8_t *(*add)(void *, void *, uint16_t) = (void *)COOP_ENGINE(0x39d910);
    uint8_t result[2] = {1};
    while (count-- && result[0]) { result[0] = result[1] = 0; add(mm_base + RUSH_PARTY, result, (uint16_t)id); }
}
/* The +1 of a piece is the next row: same kind, and one the automatic loadout never takes by itself. */
static unsigned rg_better(unsigned id) {
    const uint8_t *a = rg_arm(id), *b = rg_arm(id + 1);
    if (!a || !b || a[0x0e] || !b[0x0e] || a[2] != b[2] || a[0x50] || b[0x50] || b[0x60] < a[0x60] || b[0x60] > a[0x60] + 3) return 0;
    return id + 1;
}
static void rg_climb(RgLadder *l, unsigned slot, unsigned id) {
    for (unsigned i = 0; i < l->n[slot]; ++i) if (l->step[slot][i] == id) return;
    if (l->n[slot] < RG_STEPS) l->step[slot][l->n[slot]++] = (uint16_t)id;
}
static int rg_trained(const uint8_t *ch, unsigned kind) {
    unsigned any = 0;
    for (unsigned i = 0; i < 4; ++i) { const unsigned s = re_u16(ch + 0xc0 + 6 * i); if (s == kind) return 1; any |= rd_is_weapon(s); }
    return !any;
}
static void rg_ladder(const uint8_t *ch, RgLadder *l) {
    static _Alignas(16) uint8_t copy[RG_CORE];
    memset(l, 0, sizeof *l);
    for (unsigned level = 1; level <= 50; ++level) {
        memcpy(copy, ch, RG_CORE);
        memset(copy + 0x54, 0, 14);
        copy[0x4a] = (uint8_t)level;
        copy[0x115] = 0;
        ((void (*)(void *, const void *))COOP_ENGINE(0x4444d0))(copy, NULL);
        for (unsigned slot = 0; slot < RG_SLOTS; ++slot) {
            const unsigned id = re_u16(copy + 0x54 + 2 * slot);
            const uint8_t *row = rg_arm(id);
            if (!row || !row[2] || row[2] >= 29) continue;                /* accessories, bare hands */
            if (rd_is_weapon(row[2]) && !rg_trained(ch, row[2])) continue;       /* a stopgap: the class has nothing for its weapon skill yet */
            rg_climb(l, slot, id);
            if (level <= ch[0x4a]) for (unsigned i = 0; i < l->n[slot]; ++i) if (l->step[slot][i] == id) l->now[slot] = (uint8_t)(i + 1);
            const unsigned plus = rg_better(id);                         /* a few classes can hold a piece but not its +1 (Caldia and clerics) */
            if (plus && (((unsigned (*)(unsigned, unsigned))COOP_ENGINE(0x336050))(plus, ch[0x49]) & 0xff)) rg_climb(l, slot, plus);
        }
    }
}
static unsigned rg_in_use(unsigned id) {
    unsigned n = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER, *ch = soldier + 0x40;
        if (!soldier[0]) continue;
        for (unsigned k = 0; k < 7; ++k) n += re_u16(ch + 0x54 + 2 * k) == id;
        for (unsigned k = 0; k < 4; ++k) n += re_u16(ch + 0xfc + 2 * k) == id;           /* spells ready for battle */
    }
    return n;
}
/* The army in any order. */
static unsigned rg_shuffle(uint8_t order[RUSH_PLACES]) {
    unsigned n = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) if (mm_base[RUSH_ARMY + i * RUSH_SOLDIER]) order[n++] = (uint8_t)i;
    for (unsigned i = n; i > 1; --i) { const unsigned j = rush_spin(i); const uint8_t t = order[i - 1]; order[i - 1] = order[j]; order[j] = t; }
    return n;
}
/* One of Deneb's great pieces: a legendary, or one from just below. */
static int rg_fine(unsigned id) {
    for (unsigned l = WA_GOLD_ARMS; l <= WA_GENERALS; ++l) for (unsigned i = 0; i < wa_gear[l].n; ++i) if (wa_gear[l].item[i] == id) return 1;
    return 0;
}
/* A piece `tier` steps above what one of the units wears, or above what its level gives if it wears less. Nothing on these steps is better than
 * a piece of Deneb's, so that place is left alone (28 December 2026: The Headsman, attack 110, came for the owner of her Gaia Blade, 115). A
 * weapon is as likely as any other piece (it was twice as likely; the user: "i get the weapon for my character too often"). */
static int rg_gear(RushGift *g, unsigned tier) {
    uint8_t order[RUSH_PLACES];
    const unsigned army = rg_shuffle(order);
    for (unsigned u = 0; u < army && u < RUSH_UNITS; ++u) {
        const uint8_t *ch = mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40;
        RgLadder l;
        unsigned n = 0;
        rg_ladder(ch, &l);
        for (unsigned slot = 0; slot < RG_SLOTS; ++slot) {
            const unsigned worn = re_u16(ch + 0x54 + 2 * slot);
            unsigned now = l.now[slot];
            for (unsigned i = 0; worn && i < l.n[slot]; ++i) if (l.step[slot][i] == worn && i + 1 > now) now = i + 1;
            if (!now || now - 1 + tier >= l.n[slot] || rg_fine(worn)) continue;
            const unsigned id = l.step[slot][now - 1 + tier];
            if (rg_owned(id) > rg_in_use(id)) continue;                  /* one lies in the bag already */
            if (!rush_spin(++n)) *g = (RushGift){RG_GEAR, (uint8_t)tier, {(uint16_t)id, (uint16_t)worn}, {1, (uint8_t)(order[u] + 1), (uint8_t)slot}};
        }
        if (n) return 1;
    }
    return 0;
}
/* The level at which a class learns what a scroll teaches; 0: never. */
static unsigned rg_spell_level(unsigned job, const uint8_t *book, const EsTable *jobs, const EsTable *fx, const EsTable *sets) {
    const unsigned effect = re_u16(book + 4);
    if (book[2] != 0x22 || book[0x0d] || !effect || effect >= fx->count || job >= jobs->count) return 0;
    const uint8_t *e = fx->rows + effect * fx->stride;
    const unsigned column = jobs->rows[job * jobs->stride + 0x51], group = re_u16(e + 0x90);
    if (group >= sets->count || column >= sets->stride || !e[2] || e[2] > 13 || (e[0x7c] && e[0x7c] != job)) return 0;
    const unsigned need = sets->rows[group * sets->stride + column];
    return need > 50 ? 0 : need;
}
/* Does the first town sell this now? */
static int rg_sold(const RushRecord *run, unsigned id) {
    for (unsigned i = 0; i < rush_data.n_shelf; ++i) if (rush_data.shelf[i][0] == id && rush_data.shelf[i][1] <= rush_stock(run)) return 1;
    return 0;
}
/* Only used within the bonus objective classmark draw. */
static unsigned rush_mark_weight(unsigned id) {
    const RushRecord *run = rush_run();
    return run && !rg_sold(run, id) ? 2u : 1u;
}
/* Can this soldier have the spell for the next battle: ready, in the bag, or in that shop? */
static int rg_at_hand(const uint8_t *ch, unsigned id) {
    const RushRecord *run = rush_run();
    for (unsigned k = 0; k < 4; ++k) if (re_u16(ch + 0xfc + 2 * k) == id) return 1;
    return rg_owned(id) || (run && rg_sold(run, id));
}
/* A spell of this tier that somebody can cast, nobody has and no shop sells yet. */
static int rg_spell(const RushRecord *run, RushGift *g, unsigned tier) {
    const EsTable jobs = es_table(0xd68338, 0x52), fx = es_table(0xd68348, 0x92), sets = es_table(0xd68350, 1), goods = es_table(0xd68318, 0x35);
    uint8_t order[RUSH_PLACES];
    const unsigned army = rg_shuffle(order), most = min(goods.count, mfx_spellbook_capacity_active ? 1000u : 732u);
    if (!jobs.rows || !fx.rows || !sets.rows || !goods.rows) return 0;
    for (unsigned u = 0; u < army && tier && tier <= WA_TIERS; ++u) {
        const uint8_t *ch = mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40;
        unsigned n = 0;
        for (unsigned i = 0; i < wa_spell[tier].n; ++i) {
            const unsigned id = wa_spell[tier].item[i], row = id - 1000;
            const unsigned level = row < most ? rg_spell_level(ch[0x49], goods.rows + row * goods.stride, &jobs, &fx, &sets) : 0;
            if (level && !rg_owned(id) && !rg_sold(run, id) && !rush_spin(++n)) *g = (RushGift){RG_SPELL, (uint8_t)tier, {(uint16_t)id}, {1, (uint8_t)(order[u] + 1), (uint8_t)level}};
        }
        if (n) return 1;
    }
    return 0;
}
/* A pack: one thing worth having and two that always come in handy, all from what the game itself calls
 * consumables (kind 0x20). About as much worth as the money of its tier. */
typedef struct { uint16_t first, last; uint8_t count[3]; } RgGoods;       /* any of these items; how many at each tier, 0: not there */
static const RgGoods rg_prime[] = {
    {1042, 1042, {1, 2, 3}},                  /* Hallowing Stone */
    {1097, 1097, {1, 2, 3}},                  /* Elixir */
    {1028, 1028, {2, 3, 5}},                  /* Fruit of the Seraph */
    {1054, 1057, {0, 0, 1}},                  /* a meal: raises two abilities for good */
    {1088, 1096, {0, 0, 1}},                  /* an orb */
};
static const RgGoods rg_handy[] = {
    {1002, 1002, {5, 0, 0}}, {1005, 1005, {3, 5, 0}}, {1009, 1009, {2, 3, 5}}, {1011, 1011, {0, 2, 4}},       /* healing */
    {1017, 1017, {3, 5, 0}}, {1021, 1021, {1, 3, 5}}, {1023, 1023, {0, 2, 4}},                                /* MP */
    {1024, 1024, {4, 6, 0}}, {1026, 1026, {1, 2, 3}},                                                         /* HP and MP */
    {1041, 1041, {1, 2, 2}},                  /* Blessing Stone */
    {1076, 1083, {2, 3, 5}},                  /* a shot of some element */
};
static int rg_goods(RushGift *g, unsigned at, const RgGoods *list, unsigned n, unsigned tier) {
    for (unsigned attempt = 0; attempt < 40; ++attempt) {
        const RgGoods *e = list + rush_spin(n);
        const unsigned id = e->first + rush_spin(e->last - e->first + 1u);
        const uint8_t *row = rg_good(id);
        int twice = !e->count[tier - 1] || !row || row[2] != 0x20;
        for (unsigned k = 0; k < at; ++k) twice |= g->item[k] >= e->first && g->item[k] <= e->last;
        if (twice) continue;
        g->item[at] = (uint16_t)id;
        g->count[at] = e->count[tier - 1];
        return 1;
    }
    return 0;
}
static int rg_shelf(RushGift *g, unsigned level) {
    unsigned gear = 0, n = 0;
    *g = (RushGift){RG_SHOP, 0, {0}, {(uint8_t)level}};
    /* Any four pieces of equipment that are new there; consumables where there are fewer. */
    for (unsigned way = 0; way < 2; ++way, gear = n)
        for (unsigned i = 0; i < rush_data.n_shelf && gear < 4; ++i) {
            const unsigned id = rush_data.shelf[i][0];
            const uint8_t *row = id < 1000 ? rg_arm(id) : rg_good(id);
            if (rush_data.shelf[i][1] != level || !row || !row[2] || (way ? id < 1000 || row[2] != 0x20 : id >= 1000)) continue;       /* some rows of the list are for things that do not exist */
            const unsigned at = n < 4 ? n : gear + rush_spin(n + 1 - gear);
            ++n;
            if (at < 4) g->item[at] = (uint16_t)id;
        }
    return n != 0;
}
static unsigned rg_tier(void) { const unsigned d = rush_spin(10); return d < 6 ? 1 : d < 9 ? 2 : 3; }
/* A reward of this kind and tier; where the army has no use for one, a lower tier down to `least`. who: the tier of a unit. */
static int rg_make(const RushRecord *run, RushGift *g, unsigned kind, unsigned tier, unsigned least, unsigned who) {
    memset(g, 0, sizeof *g);
    switch (kind) {
    case RG_PACK:
        if (!rg_goods(g, 0, rg_prime, sizeof rg_prime / sizeof *rg_prime, tier) || !rg_goods(g, 1, rg_handy, sizeof rg_handy / sizeof *rg_handy, tier) ||
            !rg_goods(g, 2, rg_handy, sizeof rg_handy / sizeof *rg_handy, tier)) return 0;
        g->kind = RG_PACK; g->tier = (uint8_t)tier;
        return 1;
    case RG_GEAR: for (; tier >= least; --tier) if (rg_gear(g, tier)) return 1; return 0;
    case RG_SPELL: for (; tier >= least; --tier) if (rg_spell(run, g, tier)) return 1; return 0;
    case RG_GOTH: *g = (RushGift){RG_GOTH, (uint8_t)tier, {(uint16_t)(5000 * tier)}, {0}}; return 1;
    case RG_SHOP: return rg_shelf(g, rush_stock(run) + 1);
    case RG_UNIT:
        while (who > least && !rush_tier_left(who)) --who;
        if (least > 1 && !rush_tier_left(who)) return 0;
        g->kind = RG_UNIT; g->tier = (uint8_t)who;
        return 1;
    }
    return 0;
}
static int rg_fill(const RushRecord *run, RushGift *g, unsigned kind) {
    enum { GREAT = 8 };                       /* so many victories before a great spell is among them */
    unsigned tier = rg_tier();
    if (kind == RG_SPELL && tier == 3 && run->won < GREAT) tier = 2;
    return rg_make(run, g, kind, tier, 1, kind != RG_UNIT ? 0 : op_mythical() ? 1 : rush_card_tier());
}
/* Three different kinds, each as good as its luck. A unit is among them more often while the army is
 * smaller than usual, and always while there is only one (for the trial of the Mythical units: always). */
static void rush_draw_gifts(RushRecord *run, unsigned army) {
    uint8_t often[RG_KINDS] = {0, 3, 3, 3, 3, 2, 2};
    if (rush_stock(run) >= RUSH_SHELVES) often[RG_SHOP] = 0;
    const unsigned have = army + run->due, usual = rush_places(run->won), sure = have < 2 || (op_mythical() && have < RUSH_UNITS) ? rush_spin(RUSH_GIFTS) : RUSH_GIFTS;
    if (have < usual) often[RG_UNIT] = (uint8_t)(often[RG_UNIT] + min(usual - have, 3u));
    if (have >= RUSH_UNITS || sure < RUSH_GIFTS) often[RG_UNIT] = 0;
    for (unsigned k = 0; k < RUSH_GIFTS; ++k) {
        for (unsigned attempt = 0;; ++attempt) {
            if (k == sure && rg_fill(run, run->gift + k, RG_UNIT)) break;
            unsigned sum = 0, kind = 0;
            for (unsigned i = 0; i < RG_KINDS; ++i) sum += often[i];
            if (!sum) {                       /* nothing else is left: another pack or purse */
                int twice = !rg_fill(run, run->gift + k, attempt & 1 ? RG_GOTH : RG_PACK);
                for (unsigned i = 0; i < k; ++i) twice |= !memcmp(run->gift + i, run->gift + k, sizeof *run->gift);
                if (!twice) break;            /* three purses always exist, so this ends */
                continue;
            }
            unsigned at = rush_spin(sum);
            while (at >= often[kind]) at -= often[kind++];
            often[kind] = 0;
            if (rg_fill(run, run->gift + k, kind)) break;
        }
        const RushGift *g = run->gift + k;
        rush_log("Rush: reward %u: kind %u, tier %u, %u x%u, %u x%u, %u x%u.", k + 1, g->kind, g->tier, g->item[0], g->count[0], g->item[1], g->count[1], g->item[2], g->count[2]);
    }
    run->choosing = 1;
}
/* Is what the save says a choice this version can show? */
static int rg_sound(const RushRecord *run) {
    for (unsigned k = 0; k < RUSH_GIFTS; ++k) {
        const RushGift *g = run->gift + k;
        const int tiers = g->kind == RG_SHOP ? !g->tier : g->kind == RG_UNIT ? g->tier <= 4 : g->tier >= 1 && g->tier <= 3;       /* a unit of tier 0: anybody, from before the tiers */
        if (g->kind < RG_PACK || g->kind > RG_UNIT || !tiers) return 0;
        if ((g->kind == RG_GEAR && !rg_arm(g->item[0])) || ((g->kind == RG_SPELL || g->kind == RG_PACK) && !rg_good(g->item[0]))) return 0;
        if (g->kind == RG_UNIT && g->item[0] && !rush_comer(g->item[0])) return 0;
        if ((g->kind == RG_GEAR || g->kind == RG_SPELL) && (!g->count[1] || g->count[1] > RUSH_PLACES)) return 0;
    }
    return 1;
}
/* The game's own way of adding money, or of taking it. */
static void rg_money(int goth) { ((void (*)(void *, int))COOP_ENGINE(0x31ba50))(mm_base + RUSH_PARTY, goth); }
static void rg_hand_over(RushRecord *run, const RushGift *g) {
    switch (g->kind) {
    case RG_PACK: for (unsigned i = 0; i < 4; ++i) if (g->item[i]) rg_give(g->item[i], g->count[i]); break;
    case RG_GEAR: case RG_SPELL: rg_give(g->item[0], 1); break;
    case RG_GOTH: rg_money(g->item[0]); break;
    case RG_SHOP: ++run->shelves; rush_limits(run); break;
    case RG_UNIT: ++run->due; run->tier = g->tier; pe_deck()->ally = g->item[0]; break;           /* item: who for sure (rush_comer) */
    }
}
/* The player's choice. */
static void rush_take(RushRecord *run, unsigned k) {
    const RushGift g = run->gift[k];
    run->choosing = 0;
    memset(run->gift, 0, sizeof run->gift);
    rg_hand_over(run, &g);
    rush_log("Rush: reward %u taken (kind %u, tier %u).", k + 1, g.kind, g.tier);
}

/* ---- what the screen shows of it ---- */
static RushThing rg_thing(unsigned id) {
    RushThing t = {0};
    const uint8_t *arm = rg_arm(id), *good = arm ? NULL : rg_good(id);
    if (arm) { t.icon = (uint16_t)re_u16(arm + 0x70); t.tone = arm[0x73]; t.plate = arm[0x74]; t.attack = arm[0x19]; t.defence = arm[0x1a]; }
    else if (good && good[2] == 0x22) {
        /* The scrolls and shells of the item list are what the PSP game showed. Here an arcana has the picture of its spell. */
        const EsTable fx = es_table(0xd68348, 0xad);
        const unsigned effect = re_u16(good + 4);
        const char *picture = fx.rows && effect && effect < fx.count ? ((const char *(*)(unsigned))COOP_ENGINE(0x2bde80))(effect) : NULL;
        if (picture && !strncmp(picture, "icon_spell_", 11)) t.icon = (uint16_t)atoi(picture + 11);
        t.tone = t.plate = RUSH_ARCANA;
    } else if (good) { t.icon = (uint16_t)re_u16(good + 0x16); t.tone = good[0x18]; t.plate = good[0x19]; }
    else return t;
    const char *name = ((const char *(*)(unsigned, unsigned, unsigned))COOP_ENGINE(0x336a00))(id, 0, 0);
    if (name && mm_readable(name, 1)) rl_plain(t.name, 40, name);
    return t;
}
static void rg_show(const RushGift *g, RushOffer *o) {
    memset(o, 0, sizeof *o);
    o->kind = g->kind; o->tier = g->tier;
    switch (g->kind) {
    case RG_PACK: case RG_SHOP:
        for (unsigned i = 0; i < 4; ++i) if (g->item[i]) { o->count[o->things] = g->kind == RG_PACK ? g->count[i] : 0; o->thing[o->things++] = rg_thing(g->item[i]); }
        o->after = g->count[0]; o->before = o->after - 1u;
        break;
    case RG_GEAR: case RG_SPELL: {
        const char *help = ((const char *(*)(unsigned))COOP_ENGINE(0x336750))(g->item[0]);
        if (help && mm_readable(help, 1)) rl_plain(o->help, 256, help);
        o->thing[o->things++] = rg_thing(g->item[0]);
        const EsTable fx = es_table(0xd68348, 0x92);
        const uint8_t *book = rg_good(g->item[0]);
        if (g->kind == RG_SPELL && book && fx.rows && re_u16(book + 4) < fx.count) o->element = fx.rows[re_u16(book + 4) * fx.stride + 0x3d];
        break;
    }
    case RG_UNIT: if (g->item[0]) { o->things = 1; o->count[0] = g->count[0]; wcsncpy(o->thing[0].name, ev_called(rush_comer(g->item[0])), 39); } break;       /* count: a leader who was beaten */
    case RG_GOTH: o->goth = g->item[0]; o->before = re_u32(mm_base + RUSH_GOTH); o->after = min(99999999u, o->before + o->goth); break;
    }
}
static void rg_present(const RushRecord *run, RushOffer *out) { for (unsigned k = 0; k < RUSH_GIFTS; ++k) rg_show(run->gift + k, out + k); }
