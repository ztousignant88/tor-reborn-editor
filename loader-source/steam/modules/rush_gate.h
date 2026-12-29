/* The Chaos Gate under the Hanging Gardens: where traits are bought, given to soldiers, taken back and joined. What happens
 * to the save and to the bag; the place on the screen is rush_altar.h, what a trait does is rush_worn.h.
 *
 * Three traits lie on the altar, three new ones after every victory. They cost Platinum Oberyth, which is taken out of the
 * bag the way the game itself takes a used class mark. A rival who is gone for good leaves a trait on the next altar; it
 * costs what every other one does (the user, 25 December 2026: nothing at the gate is free).
 * Part of rush_run.h, after rush_gift.h; game thread. */
#ifndef RUSH_GATE_H
#define RUSH_GATE_H
_Static_assert(RZ_MOST == PD_LOOSE && PW_PLACES == 3, "traits on the screen and in the save");
enum { PG_ALTAR = 3, PG_LEFT = 2 };                                          /* so many traits of rivals at once */
static const uint8_t pg_price[4] = {0, 2, 4, 8}, pg_chance[4] = {0, 60, 30, 10};
static unsigned pg_rank(unsigned trait) { const RushTrait *t = rush_trait(trait); return t ? t->rank : 0; }
static unsigned pg_owned(void) { return rg_owned(PG_OBERYTH); }
static int pg_pay(unsigned n) {
    const unsigned have = pg_owned();
    if (have < n) return 0;
    if (n) ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x31fbd0))(mm_base + RUSH_PARTY, PG_OBERYTH, have - n);
    return pg_owned() == have - n;
}
static int pg_loose(unsigned trait) { for (unsigned i = 0; i < pd.loose_count; ++i) if (pd.loose[i] == trait) return 1; return 0; }
/* One of this rank that is not among `not_`, and if there is a choice none that lies around already or was there last time. */
static uint8_t pg_draw(unsigned rank, const uint8_t *not_, unsigned n_not, const uint8_t last[3]) {
    uint8_t pick = 0;
    unsigned n = 0;
    for (int strict = 1; strict >= 0 && !n; --strict)
        for (unsigned i = 0; i < RD_ALL; ++i) {
            const uint8_t id = rush_traits[i].number;
            if (rush_traits[i].rank != rank || !pw_offered(i) || memchr(not_, id, n_not) || (strict && (pg_loose(id) || (last && memchr(last, id, 3))))) continue;
            if (!pd_roll(++n)) pick = id;
        }
    return pick;
}
static void pg_deal(const RushRecord *run) {
    if (!run || pd.altar_at == run->won + 1u) return;
    uint8_t last[3], left[sizeof pd.spoil], now[PG_ALTAR] = {0};
    unsigned n = 0, k = 0;
    memcpy(last, pd.altar, 3);
    /* First what rivals left behind. */
    for (unsigned i = 0; i < sizeof pd.spoil; ++i) if (rush_trait(pd.spoil[i])) left[n++] = pd.spoil[i];
    memset(pd.spoil, 0, sizeof pd.spoil);
    pd.was_free = pd.sold = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (k < PG_LEFT && !memchr(now, left[i], k)) now[k++] = left[i];
        else for (unsigned j = 0; j < sizeof pd.spoil; ++j) if (!pd.spoil[j]) { pd.spoil[j] = left[i]; break; }
    }
    const unsigned rivals = k;
    if (k) pd.news = 1;
    for (; k < PG_ALTAR; ++k) {
        const unsigned r = pd_roll(100);
        now[k] = pg_draw(r < pg_chance[1] ? 1 : r < pg_chance[1] + pg_chance[2] ? 2 : 3, now, k, last);
    }
    memcpy(pd.altar, now, sizeof pd.altar);
    pd.altar_at = (uint16_t)(run->won + 1u);
    rush_log("Rush: on the altar of the Chaos Gate: traits %u, %u, %u (left by rivals: %u).", now[0], now[1], now[2], rivals);
}
static unsigned pg_cost(unsigned k) { return k >= PG_ALTAR ? 0 : pg_price[pg_rank(pd.altar[k]) & 3]; }
static int pg_buy(unsigned k) {
    if (k >= PG_ALTAR || pd.sold >> k & 1 || !rush_trait(pd.altar[k]) || pd.loose_count >= PD_LOOSE || !pg_pay(pg_cost(k))) return 0;
    pd.sold |= (uint8_t)(1u << k);
    pw_drop(pd.altar[k]);
    rush_log("Rush: the trait %u is taken from the altar for %u Platinum Oberyth.", pd.altar[k], pg_cost(k));
    return 1;
}
static void pg_drop_row(unsigned row) {
    if (row >= pd.loose_count) return;
    memmove(pd.loose + row, pd.loose + row + 1, pd.loose_count - row - 1u);
    pd.loose[--pd.loose_count] = 0;
}
/* A loose trait to a soldier. slot: this place, or 3: the first empty one. Returns the place + 1. */
static int pg_give(unsigned row, unsigned place, unsigned slot) {
    const uint8_t *ch = pw_soldier(place);
    if (row >= pd.loose_count || !ch) return 0;
    const uint32_t who = pw_key(ch);
    int at = pw_find(who);
    for (unsigned i = 0; at < 0 && i < RUSH_UNITS; ++i) if (!pd.worn[i].who) { pd.worn[i].who = who; at = (int)i; }
    if (at < 0) return 0;
    uint8_t *worn = pd.worn[at].trait;
    if (slot >= PW_PLACES || worn[slot]) for (slot = 0; slot < PW_PLACES && worn[slot]; ++slot) ;
    if (slot >= PW_PLACES) return 0;
    worn[slot] = pd.loose[row];
    rush_log("Rush: the trait %u goes to the soldier in army place %u.", worn[slot], place);
    pg_drop_row(row);
    pw_refresh(place);
    return (int)slot + 1;
}
static int pg_back(unsigned place, unsigned slot) {
    const uint8_t *ch = pw_soldier(place);
    const int at = ch ? pw_find(pw_key(ch)) : -1;
    if (at < 0 || slot >= PW_PLACES || !pd.worn[at].trait[slot] || pd.loose_count >= PD_LOOSE || !pg_pay(PG_BACK)) return 0;
    pw_drop(pd.worn[at].trait[slot]);
    rush_log("Rush: the trait %u comes back from the soldier in army place %u.", pd.worn[at].trait[slot], place);
    pd.worn[at].trait[slot] = 0;
    if (pw_empty(pd.worn[at].trait)) memset(pd.worn + at, 0, sizeof *pd.worn);
    pw_refresh(place);
    return 1;
}
/* Three loose ones of one rank are gone, three of the next to choose from; three Legendary ones become another Legendary one.
 * The choice is in the save until it is made. */
static int pg_merge(const uint8_t row[3]) {
    if (pd.forge_rank || row[0] >= pd.loose_count || row[1] >= pd.loose_count || row[2] >= pd.loose_count || row[0] == row[1] || row[0] == row[2] || row[1] == row[2]) return 0;
    const unsigned rank = pg_rank(pd.loose[row[0]]);
    if (!rank || pg_rank(pd.loose[row[1]]) != rank || pg_rank(pd.loose[row[2]]) != rank) return 0;
    const uint8_t was[3] = {pd.loose[row[0]], pd.loose[row[1]], pd.loose[row[2]]};
    const unsigned next = min(rank + 1u, 3u);
    uint8_t now[3] = {0}, out[6] = {was[0], was[1], was[2]};
    for (unsigned k = 0; k < 3; ++k) out[3 + k] = now[k] = pg_draw(next, out, 3 + k, NULL);
    uint8_t order[3] = {row[0], row[1], row[2]};
    for (unsigned i = 0; i < 2; ++i) for (unsigned j = i + 1; j < 3; ++j) if (order[j] > order[i]) { const uint8_t t = order[i]; order[i] = order[j]; order[j] = t; }
    for (unsigned k = 0; k < 3; ++k) pg_drop_row(order[k]);
    memcpy(pd.forge, now, 3);
    pd.forge_rank = (uint8_t)next;
    rush_log("Rush: the traits %u, %u and %u become one of %u, %u, %u.", was[0], was[1], was[2], now[0], now[1], now[2]);
    return 1;
}
static int pg_choose(unsigned k) {
    if (!pd.forge_rank || k >= 3 || pd.loose_count >= PD_LOOSE) return 0;
    pw_drop(pd.forge[k]);
    rush_log("Rush: the trait %u is chosen.", pd.forge[k]);
    pd.forge_rank = 0;
    memset(pd.forge, 0, sizeof pd.forge);
    return 1;
}
/* ---- farewell ---- */
/* How rare a soldier is, 1 to 5, by the pool everybody comes from: somebody with a name by the sheet, the others by their class. */
static unsigned pg_tier(const uint8_t *ch) {
    const unsigned sheet = rv_u16(ch);
    unsigned named = 0, class_ = 0;
    for (unsigned i = 0; i < rush_data.n_pool; ++i) {
        const RushWho *w = rush_data.pool + i;
        if (w->number && w->sheet == sheet && (!named || w->job == ch[0x49])) named = w->tier;
        if (!w->number && w->job == ch[0x49] && (!class_ || w->sheet == sheet)) class_ = w->tier;
    }
    return named ? named : class_ ? class_ : 1;
}
static unsigned pg_army(void) { unsigned n = 0; for (unsigned i = 0; i < RUSH_PLACES; ++i) n += pw_soldier(i) != NULL; return n; }
/* The rank of the trait that a farewell to this soldier leaves; 0: this one cannot go. */
static unsigned pg_parting(unsigned place) {
    const uint8_t *ch = pw_soldier(place);
    if (!ch || pg_army() < 2) return 0;
    const unsigned tier = pg_tier(ch);
    return tier > 3 ? 3 : tier > 2 ? 2 : 1;
}
static unsigned pg_wears(const uint8_t *worn) { return worn ? (unsigned)(worn[0] != 0) + (worn[1] != 0) + (worn[2] != 0) : 0; }
/* The soldier leaves for good, the way the game dismisses somebody: the equipment stays, for the bag counts what is worn too.
 * The traits come loose, and one more. Returns the new one. */
static unsigned pg_leave(unsigned place) {
    uint8_t *soldier = mm_base + RUSH_ARMY + place * RUSH_SOLDIER, *ch = soldier + 0x40;
    const unsigned rank = pg_parting(place);
    if (!rank) return 0;
    const int at = pw_find(pw_key(ch));
    uint8_t worn[3] = {0};
    if (at >= 0) memcpy(worn, pd.worn[at].trait, 3);
    if (pd.loose_count + pg_wears(worn) + 1u > PD_LOOSE) return 0;
    const uint8_t one = pg_draw(rank, worn, 3, NULL);
    const uint32_t who = pw_key(ch);
    if (!one) return 0;
    ((void (*)(void *))COOP_ENGINE(0x3494e0))(ch);
    ((void (*)(void *, void *))COOP_ENGINE(0x2cd710))(mm_base + RUSH_PLAY, ch);
    ((int (*)(void *, void *))COOP_ENGINE(0x31d7c0))(mm_base + RUSH_PARTY, ch);
    if (soldier[0]) return 0;
    pb_leave(who);
    const unsigned n = pw_strip(at, 1);
    pw_drop(one);
    if (pd.farewells < 255) ++pd.farewells;
    rush_log("Rush: farewell to the soldier in army place %u. %u traits come loose, and the trait %u is new.", place, n, one);
    return one;
}
/* What to say about a trait on this soldier. slot: where it is worn, or 3: it is still in the hand. */
static unsigned pg_note(const uint8_t *ch, unsigned trait, unsigned slot) {
    const RvTrait *t = pw_trait(trait);
    const uint8_t *worn = ch ? pw_worn(ch) : NULL;
    const EsTable skills = ssk_skills();
    if (!t || !ch) return PG_FINE;
    if (pw_waits(ch, trait)) return PG_WAITS;
    if (pw_finisher(trait) && !pw_moves(ch, pw_finisher(trait))) return PG_BODY;
    if (!t->skills[0]) return PG_FINE;
    if (t->skills[0] == 186 && rv_lava_walker(ch)) return PG_BODY;
    /* Is every skill of it there through another trait already, as good or better? Of two that are the same the first counts. */
    for (unsigned k = 0; k < 3 && t->skills[k]; ++k) {
        const uint8_t *row = ssk_skill_row(skills, t->skills[k]);
        int there = 0;
        for (unsigned i = 0; worn && i < PW_PLACES; ++i) {
            const RvTrait *o = i != slot && worn[i] ? pw_trait(worn[i]) : NULL;
            for (unsigned j = 0; o && !pw_waits(ch, o->id) && j < 3 && o->skills[j]; ++j) {
                const uint8_t *other = ssk_skill_row(skills, o->skills[j]);
                if (o->skills[j] == t->skills[k] ? i < slot : row && other && ssk_same_group(row, other) && o->skills[j] > t->skills[k]) there = 1;
            }
        }
        if (!there) return PG_FINE;
    }
    return PG_SAME;
}
#endif
