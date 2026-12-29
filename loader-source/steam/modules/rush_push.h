/* Armies built to a strength (rush_scale.h): from victory 76 on. The three battles are rolled as ever, with their maps, people and formations; then
 * leaders and bosses take the places of soldiers until the army weighs what this victory asks for. The three differ a little: one is somewhat
 * easier, one as usual, one harder, and that one pays better.
 *   One boss       leads the army from the court layout, with the aura; the battle is won when that one falls
 *   Two or three   lead together, each with the aura, far back; the battle is won when all of them have fallen ("its ok to have multi leaders maps", the user)
 *   More           are enemies like the others, without the glow (the user: "its a lot when theres a screenful of auras"), and everybody has to
 *                  be beaten: "beating the leader ... makes the battle a blitzkrieg against the bosses while making them average enemies cause you to have to clear the map"
 * With the run's own dice, so the same three lie there after a load. Part of rush_event.h; game thread. */
#ifndef RUSH_PUSH_H
#define RUSH_PUSH_H
enum { PS_TRIES = 700, PS_OGRE_LUCK = 12, PS_LEADERS = 3 };
static unsigned ps_leaders(const RushCard *c) { unsigned n = 0; for (unsigned i = 0; i < c->foes; ++i) n += (unsigned)rush_leads(c, i); return n; }
/* So many bosses are still something special in an army of this size: up to three, and one in five. */
static unsigned ps_special(const RushCard *c) { return min((unsigned)PS_LEADERS, (c->foes + 4u) / 5); }
typedef struct { uint8_t n, fresh, who[RUSH_LEADERS]; } PsList;                /* fresh: so many of them are on no other card and led nobody lately */
static PsList ps_list[PS_RANKS];
/* Everybody who may be there now. */
static void ps_gather(unsigned level, const RushCard *others, unsigned n_others) {
    static uint8_t fits[RUSH_LEADERS];
    const PeDeck *d = pe_deck();
    memset(ps_list, 0, sizeof ps_list);
    for (unsigned k = 0; k < rush_data.n_leads; ++k) {
        fits[k] = (uint8_t)ev_fits(k, level);
        if (fits[k] && d->led[k >> 3] >> (k & 7) & 1) fits[k] = 2;
        for (unsigned i = 0; fits[k] && i < n_others; ++i) for (unsigned j = 0; j < others[i].foes; ++j) if (ps_lead(others[i].foe_row[j]) == k) fits[k] = 2;
    }
    for (unsigned pass = 1; pass <= 2; ++pass)
        for (unsigned k = 0; k < rush_data.n_leads; ++k) {
            PsList *l = ps_list + ps_rank(k);
            if (fits[k] != pass) continue;
            l->who[l->n++] = (uint8_t)k;
            if (pass == 1) l->fresh = l->n;
        }
}
/* The most of each kind in an army against twelve of ours at this victory. New kinds come one at a time. */
static unsigned ps_most(unsigned rank, unsigned bring) {
    const unsigned v = rush.won + 1;
    unsigned n = 0;
    switch (rank) {
    case PS_NAMED: n = 1 + (v - PS_FROM) / 6; break;
    case PS_BOSS: n = min(1 + (v - PS_FROM) / 25, 6u); break;
    case PS_HIGH: n = v < 90 ? 0 : min(1 + (v - 90) / 22, 8u); break;
    case PS_GENERAL: n = v < PS_PUSH ? 0 : min(1 + (v - PS_PUSH) / 11, 12u); break;
    case PS_OGRE: return v >= PS_PUSH + 14;
    }
    return min((n * bring + 11) / 12, (unsigned)RUSH_FOES);
}
/* A place for somebody who fights like this one: in the row of those who do the same, if there is one left. */
static int ps_place(const RushCard *card, unsigned k, uint32_t taken) {
    const unsigned role = tr_role(rush_data.leads[k].job);
    int pick = -1;
    for (unsigned again = 0; again < 2 && pick < 0; ++again)
        for (unsigned i = 0, n = 0; i < card->foes; ++i) {
            const unsigned r = ev_role(card, i);
            if (!(taken >> i & 1) && (again || r == role || (role == TR_FRONT && r == TR_MASTER)) && !rush_random(++n)) pick = (int)i;
        }
    return pick;
}
/* Leaders and bosses in the places of soldiers, until everybody together weighs this much. first: the places before it stay as they are; most: how many
 * of a kind. Returns the bosses in it, those who were there before too. */
static unsigned ps_fill(RushCard *card, unsigned weight, unsigned first, const uint8_t most[PS_RANKS]) {
    RushCard best = *card;
    unsigned off = (unsigned)abs((int)ps_strength(card) - (int)weight), bosses = 0;
    for (unsigned t = 0; t < PS_TRIES && off * 1000 > weight * (t < PS_TRIES / 2 ? 12u : 25u); ++t) {
        RushCard c = *card;
        uint32_t taken = (1u << first) - 1;
        uint8_t here[RUSH_FOES];
        unsigned n = 0, room = card->foes - first;
        for (unsigned i = 0; i < first; ++i) { const unsigned k = ps_lead(c.foe_row[i]); if (k != ~0u) here[n++] = (uint8_t)k; }
        for (unsigned rank = PS_OGRE; rank >= PS_NAMED && room; --rank) {
            PsList l = ps_list[rank];
            unsigned want = min(min((unsigned)most[rank], (unsigned)l.n), room);
            want = rank == PS_OGRE ? want && rush_random(100) < PS_OGRE_LUCK : rush_random(want + 1);
            for (unsigned got = 0; got < want && l.n;) {
                const unsigned at = rush_random(l.fresh ? l.fresh : l.n), k = l.who[at];
                int twice = 0;
                if (l.fresh) { l.who[at] = l.who[--l.fresh]; l.who[l.fresh] = l.who[--l.n]; } else l.who[at] = l.who[--l.n];
                for (unsigned i = 0; i < n; ++i) twice |= ps_same(here[i], k);
                const int place = twice ? -1 : ps_place(&c, k, taken);
                if (place < 0) continue;
                taken |= 1u << place;
                c.foe_row[place] = (uint16_t)(rush_data.n_foes + rush_data.n_roll + k);
                here[n++] = (uint8_t)k;
                ++got; --room;
            }
        }
        const unsigned now = (unsigned)abs((int)ps_strength(&c) - (int)weight);
        if (now < off) { best = c; off = now; }
    }
    *card = best;
    for (unsigned i = 0; i < card->foes; ++i) bosses += (unsigned)ps_boss(card->foe_row[i]);
    return bosses;
}
/* Too strong before anybody with a name is there: too many beasts. People of the same folk stand in for them, at last fewer. */
static void ps_ease(RushCard *card, unsigned weight, unsigned level) {
    for (unsigned t = 0; t < 40 && ps_strength(card) * 1000 > weight * 1012; ++t) {
        PeCrowd other;
        unsigned n = 0, pick = 0, which;
        for (unsigned i = 0; i < card->foes; ++i) if (ev_role(card, i) == TR_BEAST && !rush_random(++n)) pick = i;
        if (n) {
            if (!pe_find(&other, t < 12 ? card->map : rush_data.n_maps, level) || !pe_for(&other, TR_FRONT, 0, NULL, &which)) continue;
            const unsigned row = pe_row(other.who[which], level);
            if (row != 0xffff && ps_weight(row) < ps_weight(card->foe_row[pick])) card->foe_row[pick] = (uint16_t)row;
        } else if (card->what == EV_NONE && card->foes > max((unsigned)card->bring, 1u)) --card->foes;
        else break;
    }
}
static void ps_swap(RushCard *c, unsigned a, unsigned b, int who) {        /* who: they change their numbers, and stay where they are */
    uint8_t t[2];
    const uint16_t row = c->foe_row[a];
    memcpy(t, c->foe_tile[a], 2); memcpy(c->foe_tile[a], c->foe_tile[b], 2); memcpy(c->foe_tile[b], t, 2);
    if (who) { c->foe_row[a] = c->foe_row[b]; c->foe_row[b] = row; }
}
/* Those who lead take the farthest places there are. The first enemy on the list is one of them: that one's portrait is on the card. */
static void ps_seat(RushCard *c) {
    uint32_t done = 0;
    const int ground = tr_field(c, 1);
    c->what = EV_LEADER;
    for (unsigned i = 0; i < c->foes; ++i) if (ps_boss(c->foe_row[i])) { if (i) ps_swap(c, i, 0, 1); break; }
    for (unsigned i = 0; ground && i < c->foes; ++i) {
        unsigned back = i;
        if (!rush_leads(c, i)) continue;
        for (unsigned j = 0; j < c->foes; ++j) if (!rush_leads(c, j) && !(done >> j & 1) && tr.d[gd_at(c->foe_tile[j][0], c->foe_tile[j][1])] > tr.d[gd_at(c->foe_tile[back][0], c->foe_tile[back][1])]) back = j;
        if (back != i) ps_swap(c, i, back, 0);
        done |= 1u << i;
    }
}
/* One of the three. percent: of what this victory asks for. lead: somebody without an aura may lead it, as before. */
static int ps_army(RushCard *card, unsigned level, unsigned percent, int lead) {
    const unsigned weight = ps_line(rush.won + 1) * max((unsigned)card->bring, 1u) * percent / 1200;
    uint8_t most[PS_RANKS] = {0};
    if (!card->foes) return 0;
    for (unsigned r = PS_NAMED; r < PS_RANKS; ++r) most[r] = (uint8_t)ps_most(r, card->bring);
    ps_ease(card, weight, level);
    RushCard c = *card;
    const unsigned bosses = ps_fill(&c, weight, 0, most);
    if (c.what == EV_NONE && (bosses == 1 || (!bosses && lead && ps_list[PS_NAMED].n))) {
        RushCard with = *card;
        unsigned k = bosses ? 0 : ps_list[PS_NAMED].who[rush_random(ps_list[PS_NAMED].fresh ? ps_list[PS_NAMED].fresh : ps_list[PS_NAMED].n)], at = 0;
        if (bosses) { while (!ps_boss(c.foe_row[at])) ++at; k = ps_lead(c.foe_row[at]); }
        if (ev_led_by(&with, level, k)) {                    /* their own soldiers around them, and others with a name if that is not enough */
            most[PS_BOSS] = most[PS_HIGH] = most[PS_GENERAL] = most[PS_OGRE] = 0;
            ps_fill(&with, weight, 1, most);
            c = with;
            c.what = EV_LEADER;
        } else if (bosses) ps_seat(&c);                      /* there is no such seat on this map */
    } else if (c.what == EV_NONE && bosses && bosses <= ps_special(&c)) ps_seat(&c);
    *card = c;
    return 1;
}
static const char *ps_names(const RushCard *c) {
    static char s[160];
    size_t at = 0;
    s[0] = 0;
    for (unsigned i = 0; i < c->foes; ++i) { const unsigned k = ps_lead(c->foe_row[i]); if (k != ~0u && at < sizeof s - 12) at += (size_t)snprintf(s + at, sizeof s - at, " %u", re_u16(rush_data.leads[k].row + 2)); }
    return s;
}
/* The glow of a boss is made here, for each unit when it is put into a battle, also into one that was loaded. The one who leads has it. */
static void *rush_next_aura;
static void rush_aura(uint8_t *unit, unsigned colour) {
    const uint8_t *ch = unit + VS_CHARACTER;
    if (rush.phase && ch[0x50] == 2 && !(ch[8] == 2 && rush_leads(&rush.battle, ch[9]))) { ((void (*)(void *))COOP_ENGINE(0x33e690))(unit); return; }
    ((void (*)(void *, unsigned))rush_next_aura)(unit, colour);
}
#endif
