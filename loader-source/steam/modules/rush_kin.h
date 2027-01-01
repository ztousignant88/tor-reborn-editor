/* Who stands on the other side when a challenge of the Palace has an army of its own: what is changed on the rows of the
 * enemies' list before the game makes units of them (weapons, skills, bags, looks), copies of the player's own soldiers,
 * rivals out of their graves, and the traits that the Palace lends for one battle.
 * Everything is found in the player's game: its tables, its own loadout, the looks of its people.
 * Included by rush_hall.h before rush_field.h; game thread, except for pl_lent(), which only reads. */
#ifndef RUSH_KIN_H
#define RUSH_KIN_H
enum { FK_WATER = 4, FK_BREATH = 386, FK_NAME = 32 };
static const uint16_t fk_water[FK_WATER] = {348, 391, 397, 401};                 /* the attacks of an octopus */

/* ---- rows ---- */
/* The unit the game makes of this row. */
static void fk_build(uint8_t *ch, const uint8_t *row, unsigned level) {
    _Alignas(16) uint8_t copy[196];
    memset(ch, 0, 0x800);
    memcpy(copy, row, 196);
    copy[8] = (uint8_t)level; copy[9] = 0;
    ((void (*)(void *, const void *, void *))COOP_ENGINE(0x335450))(ch, copy, mm_base + RUSH_PARTY + 0x4ea60);
}
/* Skills to use in battle: into empty places first, then over others that are not a weapon's. */
static unsigned fk_skills(uint8_t *row, const uint16_t *id, unsigned n) {
    unsigned done = 0, mine = 0;
    for (unsigned k = 0; k < n; ++k) {
        unsigned at = 4;
        if (!id[k] || !ssk_skill_row(ssk_skills(), id[k])) continue;
        for (unsigned i = 4; i--;) if (!re_u16(row + RD_SKILL + 4 * i)) at = i;
        for (unsigned i = 4; at == 4 && i--;) if (!(mine >> i & 1) && !rd_is_weapon(re_u16(row + RD_SKILL + 4 * i))) at = i;
        if (at == 4) break;
        memcpy(row + RD_SKILL + 4 * at, (uint8_t[4]){(uint8_t)id[k], (uint8_t)(id[k] >> 8), 1, 0}, 4);
        mine |= 1u << at;
        ++done;
    }
    return done;
}
static void fk_hands(uint8_t *row, unsigned main_, unsigned off_) {
    const uint16_t a = (uint16_t)main_, b = (uint16_t)off_;
    memcpy(row + RD_GEAR, &a, 2); memcpy(row + RD_GEAR + 4, &b, 2);
}
/* The best forged weapon of the kind this soldier would carry anyway. Returns it, or the weapon there was. */
static unsigned fk_forge(uint8_t *row, unsigned level) {
    _Alignas(16) uint8_t ch[0x800];
    const EsTable gear = es_table(0xd68308, 152);
    fk_build(ch, row, level);
    const int hand = gear.rows ? rv_weapon_hand(ch, gear) : -1;
    if (hand < 0) return 0;
    unsigned id[2] = {rv_u16(ch + 0x54), rv_u16(ch + 0x56)};
    const unsigned better = rv_forged_weapon(ch, gear, (unsigned)hand);
    if (!better) return id[hand];
    id[hand] = better;
    fk_hands(row, id[0], id[1]);
    return better;
}
/* The same one-handed weapon in both hands, and the skill for it. */
static int fk_pair(uint8_t *row, unsigned level) {
    static const RvPerson nobody;
    _Alignas(16) uint8_t ch[0x800];
    const EsTable gear = es_table(0xd68308, 152);
    if (!gear.rows) return 0;
    fk_build(ch, row, level);
    const unsigned id = rv_duel_pair(ch, &nobody, gear);
    const uint8_t *arm = id ? rv_weapon_row(gear, id) : NULL;
    if (!arm) return 0;
    if (rd_learns(row[6]) >> arm[2] & 1) { rd_put_skill(row, arm[2]); rd_ranks(row, level, 0); }
    fk_hands(row, id, id);
    return 1;
}
/* A bag full of things to throw, by level and element. */
static int fk_bag(uint16_t bag[4], unsigned who, unsigned level, unsigned element) {
    static RvPerson hand;
    hand.id = who * 13 + 5;
    hand.name[0] = (char)('A' + who % 26);
    return rv_load_bag(bag, &hand, level, element);
}
/* The armies and their colours, in the game's own table. */
static unsigned fk_colours(void) { const EsTable t = es_table(0xd68370, 4); return t.rows ? t.count : 0; }
/* The picture pair the game would load for this row. */
static void fk_look(const uint8_t *row, uint8_t *pair) {
    uint16_t actor = 0, sprite = 0;
    if (row[0x17] >= fk_colours()) return;
    vs_team_art(row, row[0x17], &actor, &sprite);
    const uint32_t both[2] = {actor, sprite};
    if (actor && sprite) memcpy(pair, both, 8);
}
/* The dark twin of a soldier, if the game has one of this body; otherwise the same body in the colours of another army. */
static int fk_shade(const uint8_t *row, uint8_t *pair) {
    static RvPerson twin;
    memcpy(twin.row, row, RV_ROW);
    uint32_t sprite = rv_shadow_sprite(&twin);
    const uint32_t was = rv_u32(pair + 4);
    for (unsigned k = 0; !sprite && k < fk_colours(); ++k) {
        uint16_t actor = 0, other = 0;
        vs_team_art(row, k, &actor, &other);
        if (actor && actor == rv_u16(pair) && other && other != 0xffff && other != was) sprite = other;
    }
    if (sprite) memcpy(pair + 4, &sprite, 4);
    return sprite != 0;
}
/* The one before it once more, in the place of this one. */
static void fk_double(uint8_t *row, uint8_t *pair) {
    uint8_t keep[4] = {row[0x0a], row[0x0b], row[0x0c], row[0x0d]};
    memcpy(row, row - 196, 196);
    memcpy(row + 0x0a, keep, 4);
    memcpy(pair, pair - 8, 8);
}

/* ---- the player's own soldiers, on the other side ---- */
/* Phalanx, for Leonar as an enemy too: the form his level allows, as in the army. In the story he has the fourth from the start (the user). */
static void fk_phalanx(uint8_t *row, unsigned level) {
    for (unsigned s = 0; s < 4 && re_u16(row + 2) == RUSH_LEONAR; ++s) {
        uint16_t skill = 0;
        if (re_u16(row + RD_SKILL + 4 * s) != RUSH_PHALANX_IV) continue;
        for (unsigned i = 0; i < rush_data.n_late; ++i) if (rush_data.late[i].sheet == RUSH_LEONAR && level >= rush_data.late[i].level) skill = max(skill, rush_data.late[i].skill);
        if (skill) memcpy(row + RD_SKILL + 4 * s, &skill, 2);
        else memset(row + RD_SKILL + 4 * s, 0, 4);
    }
}
/* The first soldier of the story in this class: for everything in a row that has nothing to do with who it is. */
static const RushFoe *fk_like(unsigned job) {
    for (unsigned i = 0; i < rush_data.n_foes; ++i) if (rush_data.foes[i].job == job) return rush_data.foes + i;
    return rush_data.foes;
}
static void fk_copy(RushFoe *f, const uint8_t *ch) {
    const EsTable goods = es_table(0xd68318, 0x35);
    uint8_t *row = f->row;
    *f = *fk_like(ch[0x49]);
    f->job = ch[0x49]; f->gear = max(ch[0x4a], (uint8_t)1); f->later = 0; f->low = 1;
    memcpy(row + 2, ch, 2);
    row[6] = ch[0x49];
    row[0x98] = ch[0x4d];
    row[0x1b] = row[0x1c] = row[0x1e] = 0;                     /* not picked by the game, nothing left behind, alive */
    memset(row + RD_SKILL, 0, 16); memset(row + RD_GEAR, 0, 28); memset(row + RD_BAG, 0, 16); memset(row + RD_ARCANA, 0, 8);
    for (unsigned i = 0; i < 4; ++i) { const uint8_t *s = loadout_skill_at(ch, i); if (s && rv_u16(s)) { memcpy(row + RD_SKILL + 4 * i, s, 2); row[RD_SKILL + 4 * i + 2] = s[2]; } }
    for (unsigned i = 0; i < 7; ++i) memcpy(row + RD_GEAR + 4 * i, ch + 0x54 + 2 * i, 2);
    for (unsigned i = 0; i < 4; ++i) memcpy(row + RD_BAG + 4 * i, ch + 0x104 + 2 * i, 2);
    for (unsigned i = 0, at = 0; i < 4 && goods.rows; ++i) {
        const unsigned item = rv_u16(ch + 0xfc + 2 * i);       /* a unit names the item a spell comes from, a row the spell */
        if (item > 1000 && item - 1000 < goods.count) memcpy(row + RD_ARCANA + 2 * at++, goods.rows + (item - 1000) * goods.stride + 4, 2);
    }
}
static void fk_called(unsigned i, const uint8_t *ch) {
    const char *name = ((const char *(*)(const void *))COOP_ENGINE(0x332e10))(ch);
    if (i < RUSH_FOES && name && mm_readable(name, 1)) for (unsigned k = 0; k + 1 < FK_NAME && name[k]; ++k) pf.called[i][k] = name[k];
}
/* The army's strongest, as many as this battle takes: what the card shows before anybody knows who will be sent. */
static unsigned fk_army(unsigned most) {
    unsigned n = 0;
    uint8_t place[RUSH_UNITS];
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *ch = pw_soldier(i);
        unsigned at = n;
        if (!ch) continue;
        while (at && pw_soldier(place[at - 1])[0x4a] < ch[0x4a]) --at;
        if (at >= RUSH_UNITS) continue;
        n = min(n + 1, (unsigned)RUSH_UNITS);
        memmove(place + at + 1, place + at, n - 1 - at);
        place[at] = (uint8_t)i;
    }
    for (unsigned k = 0; k < n; ++k) { fk_copy(rush_data.own + k, pw_soldier(place[k])); fk_look(rush_data.own[k].row, (uint8_t *)&rush_data.own[k].actor); }
    rush_data.n_own = n;
    return min(n, most);
}
static void fk_mirror(RushCard *card) {
    const unsigned n = fk_army(min((unsigned)card->bring, (unsigned)rush_data.starts[card->start].tiles));
    if (!n) return;
    card->foes = (uint8_t)min(n, pe_grow(card, n));
    for (unsigned k = 0; k < card->foes; ++k) card->foe_row[k] = (uint16_t)(RUSH_OWN + k);
}
/* The line-up of the battle that is loading: twelve places of 0x3C0 bytes from +0x0C on, the soldier at +0x284. Whoever was sent stands there now. */
static void fk_sent(const uint8_t *scene, RushCard *card) {
    unsigned n = 0;
    for (unsigned i = 0; i < RUSH_UNITS && n < card->foes; ++i) {
        const uint8_t *ch = scene + 0x284 + 0x3c0 * i, *home = scene[0x7c + 0x3c0 * i] ? pw_soldier(ch[0x51]) : NULL;
        if (!home || rv_u16(home) != rv_u16(ch)) continue;
        const uint8_t *worn = pw_worn(home);
        fk_copy(rush_data.own + n, home);
        fk_look(rush_data.own[n].row, (uint8_t *)&rush_data.own[n].actor);
        if (worn) memcpy(pf.lent[n], worn, PW_PLACES);
        fk_called(n, home);
        card->foe_row[n] = (uint16_t)(RUSH_OWN + n);
        ++n;
    }
    if (n) { rush_data.n_own = max(rush_data.n_own, n); card->foes = (uint16_t)n; }
    rush_log(n ? "Rush: %u of ours stand on the other side too." : "Rush: nobody knows who was sent. The army's strongest stand on the other side.", n);
}

/* ---- rivals from the grave ---- */
static unsigned fk_dead(void) { unsigned n = 0; for (unsigned i = 0; i < pd.graves; ++i) n += pd.grave[i].what == PD_RIVAL; return n; }
/* The strongest of them first. */
static void fk_raise(uint8_t *row, uint8_t *pair, unsigned i, unsigned level, unsigned grave) {
    const PdGrave *g = NULL;
    for (unsigned k = 0, at = 0; k < pd.graves && !g; ++k) {
        const PdGrave *one = pd.grave + pd.graves - 1 - k;                          /* the last one who fell comes first */
        if (one->what == PD_RIVAL && ++at == grave) g = one;
    }
    if (!g || i >= RUSH_FOES) return;
    const RushFoe *f = fk_like(g->job);
    uint8_t keep[4] = {row[0x0a], row[0x0b], row[0x0c], row[0x0d]};
    memcpy(row, f->row, 196);
    row[0x10] = 2;
    memcpy(row + 2, &g->sheet, 2);
    row[6] = g->job;
    rush_dress(row, level, f->gear ? f->gear : 1);
    memcpy(row + 0x0a, keep, 4);
    row[8] = row[9] = row[0x11] = 0;
    row[0x1e] = 1;
    memcpy(pair, &f->actor, 8);
    fk_look(row, pair);
    memcpy(pf.lent[i], g->trait, PL_MOST);
    for (unsigned k = 0; k < PL_MOST; ++k) if (!rv_trait(pf.lent[i][k]) || !rush_trait(pf.lent[i][k])) pf.lent[i][k] = 0;
    memcpy(pf.called[i], g->name, FK_NAME);
    pf.called[i][FK_NAME - 1] = 0;
}

/* ---- places side by side ---- */
static unsigned fk_far(const uint8_t *a, const uint8_t *b) { return (unsigned)abs(a[0] - b[0]) + (unsigned)abs(a[1] - b[1]); }
static void fk_trade(uint8_t *a, uint8_t *b) { uint8_t t[2]; memcpy(t, a, 2); memcpy(a, b, 2); memcpy(b, t, 2); }
static unsigned fk_apart(uint8_t (*at)[2], unsigned pair) { const unsigned far_ = fk_far(at[pair], at[pair + 1]); return far_ * far_; }
/* The first and the second, the third and the fourth, ... stand as close to each other as the places allow: first everybody
 * takes the nearest one, then the pairs change partners as long as that brings them closer, then a place that is still free. */
static void fk_beside(RushCard *card) {
    uint8_t (*at)[2] = card->foe_tile;
    const unsigned n = card->foes & ~1u;
    for (unsigned i = 0; i < n; i += 2)
        for (unsigned j = i + 2; j < n; ++j) if (fk_far(at[i], at[j]) < fk_far(at[i], at[i + 1])) fk_trade(at[i + 1], at[j]);
    for (unsigned turn = 0, better = 1; better && turn < 40; ++turn) {
        better = 0;
        for (unsigned i = 0; i < n; i += 2)
            for (unsigned j = i + 2; j < n; j += 2)
                for (unsigned k = 0; k < 2; ++k) {
                    const unsigned before = fk_apart(at, i) + fk_apart(at, j);
                    fk_trade(at[i + 1], at[j + k]);
                    if (fk_apart(at, i) + fk_apart(at, j) < before) better = 1; else fk_trade(at[i + 1], at[j + k]);
                }
    }
    if (!tr_field(card, 1)) return;
    for (unsigned i = 0; i < n; i += 2) {
        const int c = fk_far(at[i], at[i + 1]) > 1 ? pe_beside(card, card->foes, at[i]) : -1;
        uint8_t to[2];
        if (c < 0) continue;
        pe_put(to, c);
        if (fk_far(at[i], to) < fk_far(at[i], at[i + 1])) memcpy(at[i + 1], to, 2);
    }
}
static void fk_twins(RushCard *card, int same) {
    unsigned n = (card->foes + 1u) / 2 * 2;
    if (n < 2) n = 2;
    if (n > RUSH_FOES) n = RUSH_FOES & ~1u;
    if (card->foes < n) n = pe_grow(card, n) & ~1u;                   /* one more than there were */
    if (n < 2) return;
    card->foes = (uint8_t)n;
    for (unsigned i = 1; same && i < n; i += 2) card->foe_row[i] = card->foe_row[i - 1];
    fk_beside(card);
}

/* ---- traits for one battle ---- */
/* What the Palace lends to this unit, up to eight, on top of what a soldier wears. */
static const uint8_t *pl_lent(const uint8_t *ch) {
    const RushDare *d = pf.on;
    if (!pf.lends || !ch || (ch[0x49] == RUSH_OGRE && ch[0x50] != 1) || pw_ours(ch)) return NULL;             /* the enemy's ogre stays as he is, see rush_dress; one of ours is a soldier like the others */
    if (!d && !ev_is(EV_FALLEN)) return NULL;
    if (d && d->feat == RX_STRANGERS) { const int k = le_guest(ch); return k >= 0 && pf.lent[k][0] ? pf.lent[k] : NULL; }
    if (d && d->feat == RX_TRADE) return ch[0x50] == 1 || ch[0x50] == 2 ? pf.side[ch[0x50] - 1] : NULL;
    return ch[0x50] == 2 && ch[8] == 2 && ch[9] < RUSH_FOES && pf.lent[ch[9]][0] ? pf.lent[ch[9]] : NULL;
}
/* A trait that does something for any enemy: by its skills alone, whatever weapon they hold. */
static int pl_fits(const RushTrait *t) { return t->number < RD_OWN_FIRST && !t->needs[0] && !rv_pair_trait(t->number) && rv_trait(t->number); }
static uint8_t pl_draw(unsigned rank, const uint8_t *not_, unsigned n_not) {
    unsigned n = 0;
    uint8_t pick = 0;
    for (unsigned i = 0; i < RD_TRAITS; ++i) {
        const RushTrait *t = rush_traits + i;
        if ((!rank || t->rank == rank) && !memchr(not_, t->number, n_not) && pl_fits(t) && !pd_roll(++n)) pick = t->number;
    }
    return pick;
}
/* One for everybody. There are fewer Legendary ones than places: then they come round again. */
static void pl_deal(unsigned rank, unsigned foes) {
    uint8_t out[RUSH_FOES];
    unsigned n = 0;
    for (unsigned i = 0; i < min(foes, (unsigned)RUSH_FOES); ++i) {
        uint8_t one = pl_draw(rank, out, n);
        if (!one) { n = 0; one = pl_draw(rank, out, 0); }
        if (one) out[n++] = pf.lent[i][0] = one;
    }
    memcpy(pf.dealt, pf.lent, sizeof pf.dealt);
}
#endif
