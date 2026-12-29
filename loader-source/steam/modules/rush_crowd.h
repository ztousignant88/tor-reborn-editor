/* Which battles lie on the table: where, how large, against whom. The army decides the size; every place of the story has its own
 * people (rush-mode.dat: who stood there in the game's own battles), sometimes with visitors, sometimes others altogether; and what
 * was there lately stays away: maps for seventy battles, also in the next run, places for eight. Part of rush_mode.h; game thread. */
#ifndef RUSH_CROWD_H
#define RUSH_CROWD_H
#include "rush_troop.h"
#include "rush_scale.h"
/* In the save (rush_hall.h). Newest first; everything is a number + 1, 0: nothing yet. */
enum { PE_MAPS = 70, PE_SITES = 8, PE_PLANS = 6, PE_FRONTS = 3, PE_KINDS = 2, PE_LEADERS = 160 };
typedef struct { uint16_t map[PE_MAPS]; uint8_t site[PE_SITES], plan[PE_PLANS], front[PE_FRONTS], kind[PE_KINDS], calm, led[PE_LEADERS / 8]; uint16_t ally, rolled; } PeDeck;          /* calm: a leader was among the last three; ally: hero + 1 who joins next, because they were helped;
    rolled: 4 * (victories + 1) + how often other battles were asked for since then */
_Static_assert(sizeof(PeDeck) == 184, "what was there lately, in the save");
static PeDeck *pe_deck(void);
enum { PE_PALACE = 0, PE_VETERANS = 7, PE_CALM = 3 };       /* the Palace's many floors may follow each other; after so many victories all ordinary classes come; so many battles are gentle */
enum { PE_LOCALS = 60, PE_VISITORS = 25, PE_FORMATION = 58 };              /* in a hundred */
typedef struct { uint8_t job, folk; } PePerson;
typedef struct { PePerson who[64]; unsigned n; } PeCrowd;

/* ---- the classes ---- */
static struct { const RushFoe *of; uint8_t low[256], base[256]; } pe;     /* the first level a class is met at in the story; the ordinary class of an upgraded one */
static unsigned pe_folk(unsigned sheet) { return sheet < 167 || sheet > 210 ? 0 : sheet < 183 ? (sheet - 167) / 4 + 1 : sheet < 191 ? 5 : sheet < 199 ? 6 : (sheet - 199) / 4 + 7; }       /* folk() in tools/make_data.py */
static int pe_upgraded(unsigned job) { return (job >= 111 && job < 127) || (job >= 129 && job < 141) || (job >= 151 && job < 165); }
static void pe_know(void) {
    if (pe.of == rush_data.foes) return;
    memset(pe.low, 255, sizeof pe.low);
    memset(pe.base, 0, sizeof pe.base);
    for (unsigned i = 0; i < rush_data.n_foes; ++i) {
        const RushFoe *f = rush_data.foes + i;
        pe.low[f->job] = min(pe.low[f->job], f->low);
        if (f->later) pe.base[f->later] = f->job;
    }
    pe.of = rush_data.foes;
}
/* What this class comes as now, 0: not yet. The first battles are against ordinary people; giants, beasts and the later classes follow. */
static unsigned pe_now(unsigned job, unsigned level) {
    if (pe_upgraded(job) && level < RUSH_LATER && rush.won < RUSH_LATE) job = pe.base[job];
    if (!job || pe.low[job] == 255 || (job == 13 && level < 26)) return 0;                 /* 26: before that there are no guns to be had */
    if (pe_upgraded(job)) return job;
    if (rush.won < PE_CALM) return pe.low[job] <= 5 && job < 27 ? job : 0;
    return pe.low[job] <= level + 2 || rush.won >= PE_VETERANS ? job : 0;
}
/* A soldier of the story of this class and this folk; if the story has none of them, any of the class. */
static unsigned pe_row(PePerson p, unsigned level) {
    static const uint8_t back[] = {5, 12, 50};
    for (unsigned b = 0; b < sizeof back; ++b) {
        unsigned n = 0, pick = 0xffff;
        for (unsigned i = 0; i < rush_data.n_foes; ++i) {
            const RushFoe *f = rush_data.foes + i;
            if (f->job == p.job && f->gear <= level + 2 && f->gear + back[b] >= level && pe_folk(re_u16(f->row + 2)) == p.folk && !rush_random(++n)) pick = i;
        }
        if (n) return rush_foe_later(pick, level);
    }
    unsigned n = 0, pick = 0xffff, first = 255;
    for (unsigned i = 0; i < rush_data.n_foes && p.folk; ++i) {                             /* only later in the story: its first ones */
        const RushFoe *f = rush_data.foes + i;
        if (f->job != p.job || pe_folk(re_u16(f->row + 2)) != p.folk || f->gear > first) continue;
        if (f->gear < first) { first = f->gear; n = 0; }
        if (!rush_random(++n)) pick = i;
    }
    return rush_foe_later(n ? pick : rush_foe_row(p.job, level), level);
}

/* ---- the people ---- */
static void pe_army(PeCrowd *c, const RushArmy *a, unsigned level) {
    c->n = 0;
    for (unsigned k = 0; k < a->kinds; ++k) {
        const unsigned job = pe_now(a->who[k][0], level);
        for (unsigned i = 0; job && i < min(a->who[k][2], 8) && c->n < 64; ++i) c->who[c->n++] = (PePerson){(uint8_t)job, a->who[k][1]};
    }
}
static unsigned pe_kinds(const PeCrowd *c) {
    unsigned n = 0;
    for (unsigned i = 0; i < c->n; ++i) { unsigned k = 0; while (k < i && memcmp(c->who + k, c->who + i, sizeof *c->who)) ++k; n += k == i; }
    return n;
}
/* One of the armies of this map, or of any (map: n_maps). Two kinds of people at least. */
static int pe_find(PeCrowd *c, unsigned map, unsigned level) {
    for (unsigned t = 0; t < 12; ++t) {
        unsigned n = 0, pick = 0;
        if (map < rush_data.n_maps) { for (unsigned i = 0; i < rush_data.n_armies; ++i) if (rush_data.armies[i].map == map && !rush_random(++n)) pick = i; }
        else if (rush_data.n_armies) { n = 1; pick = rush_random(rush_data.n_armies); }
        if (!n) return 0;
        pe_army(c, rush_data.armies + pick, level);
        if (pe_kinds(c) >= 2) return 1;
    }
    return 0;
}
/* So many of them. Somebody who is there once is not there twice, as long as there are others. */
static void pe_draw(const PeCrowd *c, PePerson *out, unsigned n) {
    PeCrowd left = {.n = 0};
    for (unsigned i = 0; i < n; ++i) {
        if (!left.n) left = *c;
        const unsigned j = rush_random(left.n);
        out[i] = left.who[j];
        left.who[j] = left.who[--left.n];
    }
}
/* One of this crowd for a place in a formation. The first one fits, the next ones will do. */
static int pe_for(const PeCrowd *c, unsigned role, int beasts, const uint8_t *used, unsigned *which) {
    static const uint8_t would[5][4] = {{TR_FRONT, TR_MASTER, 255, 255}, {TR_SHOT, TR_MASTER, TR_CAST, 255}, {TR_CAST, TR_SHOT, TR_HEAL, 255}, {TR_HEAL, TR_CAST, 255, 255}, {TR_BEAST, 255, 255, 255}};
    const uint8_t *w = would[role == TR_FRONT && beasts ? 4 : role];
    for (unsigned k = 0; k < 4 && w[k] != 255; ++k)
        for (unsigned again = 0; again < 2; ++again) {
            unsigned n = 0;
            for (unsigned i = 0; i < c->n; ++i) if (tr_role(c->who[i].job) == w[k] && (again || !used || !used[i]) && !rush_random(++n)) *which = i;
            if (n) return 1;
        }
    return 0;
}
/* The people for a formation, in its order. Whom the place does not have comes from somewhere else. */
static int pe_cast(const RushForm *f, const PeCrowd *home, unsigned level, PePerson *out) {
    uint8_t used[64] = {0};
    PeCrowd other;
    unsigned at = 0, j = 0;
    for (unsigned r = 0; r < 4; ++r)
        for (unsigned i = 0; i < f->role[r]; ++i) {
            const int beasts = f->kind == 5;                 /* a pack */
            if (pe_for(home, r, beasts, used, &j)) { used[j] = 1; out[at++] = home->who[j]; continue; }
            if (r == TR_FRONT) return 0;
            int found = 0;
            for (unsigned t = 0; t < 24 && !found; ++t) if (pe_find(&other, rush_data.n_maps, level) && pe_for(&other, r, 0, NULL, &j)) { out[at++] = other.who[j]; found = 1; }
            if (!found) return 0;
        }
    return 1;
}
/* No battle against seven clerics: a third and one of a class at most, and one healer for every six. The others are swapped for people of
 * this crowd, or of another, who do the same work. */
static unsigned pe_over(const PePerson *who, unsigned i, unsigned n) {
    unsigned same = 0, heal = 0;
    for (unsigned k = 0; k < n; ++k) if (k != i) { same += who[k].job == who[i].job; heal += tr_role(who[k].job) == TR_HEAL; }
    return same > n / 3 || (tr_role(who[i].job) == TR_HEAL && heal > n / 6);
}
static void pe_mix(PePerson *who, unsigned n, const PeCrowd *home, unsigned level) {
    PeCrowd other;
    if (n < 4) return;
    for (unsigned i = 0; i < n; ++i) {
        const PePerson was = who[i];
        const unsigned role = tr_role(was.job);
        for (unsigned t = 0; t < 40 && pe_over(who, i, n); ++t) {
            const PeCrowd *from = home;
            if (t >= 12) { if (!pe_find(&other, rush_data.n_maps, level)) continue; from = &other; }
            const PePerson p = from->who[rush_random(from->n)];
            const unsigned r = tr_role(p.job);
            who[i] = r == role || (role == TR_HEAL && r == TR_CAST) || (role == TR_FRONT && r == TR_MASTER) || t >= 32 ? p : was;
        }
        if (pe_over(who, i, n)) who[i] = was;
    }
}

/* ---- how they stand ---- */
static int pe_lately(const uint8_t *list, unsigned n, unsigned number) { return memchr(list, (int)(number + 1), n) != NULL; }
static int pe_shown(const RushCard *others, unsigned n, unsigned how) { for (unsigned i = 0; i < n; ++i) if (others[i].how == how) return 1; return 0; }
/* A formation for this map, its number of people and its crowd. 0: there is no ground for one. */
static int pe_form(RushCard *card, const PeCrowd *crowd, unsigned level, PePerson *who, const RushCard *others, unsigned n_others) {
    static unsigned first[17], count[17];
    static const RushForm *of;
    const unsigned n = card->foes;
    unsigned beasts = 0, fronts = 0;
    if (of != rush_data.forms) {                             /* they lie in rows of one size */
        memset(count, 0, sizeof count);
        for (unsigned i = 0; i < rush_data.n_forms; ++i) if (!count[rush_data.forms[i].n]++) first[rush_data.forms[i].n] = i;
        of = rush_data.forms;
    }
    if (n < 3 || n > 16 || !count[n]) return 0;
    for (unsigned i = 0; i < crowd->n; ++i) { const unsigned r = tr_role(crowd->who[i].job); beasts += r == TR_BEAST; fronts += r == TR_FRONT || r == TR_MASTER; }
    if (!beasts && !fronts) return 0;
    const int pack = rush_random(beasts + fronts) < beasts;
    for (unsigned t = 0, looked = 0; t < 240 && looked < 8; ++t) {
        const RushForm *f = rush_data.forms + first[n] + rush_random(count[n]);
        if (f->n != n || (f->kind == 5) != pack) { if (n > 4 || pack || f->n != n) continue; }
        if (pe_lately(pe_deck()->front, PE_FRONTS, f->front) || pe_shown(others, n_others, TR_FORM + f->front)) continue;
        ++looked;
        if (!tr_form(f, (int)rush_random(2), card->foe_tile)) continue;
        if (!pe_cast(f, crowd, level, who)) continue;
        card->how = (uint8_t)(TR_FORM + f->front);
        return 1;
    }
    return 0;
}
static int pe_spread(RushCard *card, const PePerson *who, const RushCard *others, unsigned n_others, unsigned want) {
    uint8_t role[RUSH_FOES], plan[TL_COUNT];
    unsigned n = 0;
    for (unsigned i = 0; i < card->foes; ++i) role[i] = (uint8_t)tr_role(who[i].job);
    for (unsigned k = 0; k < TL_COUNT; ++k)
        if (want < TL_COUNT ? k == want : k != TL_COURT && k != TL_WAVES && k != TL_THREE && !pe_lately(pe_deck()->plan, PE_PLANS, k) && !pe_shown(others, n_others, TR_LAYOUT + k)) plan[n++] = (uint8_t)k;
    for (unsigned t = 0; t < 9 && n; ++t) {
        const unsigned i = rush_random(n), k = plan[i];
        if (tr_layout(k, rush_data.starts + card->start, role, card->foes, card->foe_tile) && tr_sound(card)) { card->how = (uint8_t)(TR_LAYOUT + k); return 1; }
        if (want >= TL_COUNT && t % 2) plan[i] = plan[--n];
    }
    return 0;
}
static int pe_scatter(RushCard *card, const PePerson *who) {
    uint8_t role[RUSH_FOES];
    for (unsigned i = 0; i < card->foes; ++i) role[i] = (uint8_t)tr_role(who[i].job);
    for (unsigned t = 0; t < 4; ++t) if (tr_scatter(role, card->foes, card->foe_tile) && tr_sound(card)) { card->how = TR_SCATTER; return 1; }
    return 0;
}
/* Close together on the places of the data file: where no ground can be read, and where nothing else fits. */
static void pe_clump(RushCard *card) {
    const RushStart *st = rush_data.starts + card->start;
    uint8_t slot[RUSH_FOES];
    card->foes = (uint8_t)min((unsigned)card->foes, (unsigned)st->tiles);
    for (unsigned i = 0; i < card->foes; ++i) slot[i] = (uint8_t)i;
    for (unsigned i = card->foes; i > 1; --i) { const unsigned j = rush_random(i); const uint8_t t = slot[i - 1]; slot[i - 1] = slot[j]; slot[j] = t; }
    for (unsigned i = 0; i < card->foes; ++i) memcpy(card->foe_tile[i], st->tile[slot[i]], 2);
    card->how = TR_CLUMP;
}

/* ---- how many ---- */
/* Places for our soldiers on the three cards: one for the whole army, the others about as large or clearly smaller. */
static void pe_slots(unsigned army, uint8_t out[RUSH_CARDS]) {
    const unsigned a = min(army, 12u), lo = max(1u, a / 2);
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        if (!i || a < 3) out[i] = (uint8_t)a;
        else if (rush_random(2)) out[i] = (uint8_t)(lo + rush_random(max(lo, (3 * a + 2) / 4) - lo + 1));
        else out[i] = (uint8_t)max(lo, a - rush_random(a >= 6 ? 3 : 2));
    }
    for (unsigned i = RUSH_CARDS; i > 1; --i) { const unsigned j = rush_random(i); const uint8_t t = out[i - 1]; out[i - 1] = out[j]; out[j] = t; }
}
/* So many against them: never fewer than of ours (user, 25 December 2026). At first as many, then more and more often a few more: three meet
 * three, or four; from the twentieth battle on twelve meet fourteen to sixteen. */
enum { PE_MORE = 4 };
static unsigned pe_foes(unsigned bring) {
    if (ps_on()) return ps_number(bring);
    if (bring < 2) return 1 + !rush_random(3);
    const unsigned lo = min(rush.won, 30u), hi = min(15 + rush.won * 3 / 2, 60u), part = lo + rush_random(hi - lo + 1);
    return min(bring + min((bring * part + 50) / 100, (unsigned)PE_MORE), (unsigned)RUSH_FOES);
}

/* ---- where ---- */
static unsigned pe_site(unsigned map) { return rush_data.maps[map].open >> 8; }
static int pe_met(unsigned map) {
    const PeDeck *d = pe_deck();
    for (unsigned i = 0; i < PE_MAPS; ++i) if (d->map[i] == rush_data.maps[map].id + 1u) return 1;
    return 0;
}
static int pe_starts(const RushMap *m, unsigned bring) {
    for (unsigned k = 0; k < m->starts; ++k) { const RushStart *s = rush_data.starts + m->first + k; if ((s->afar | s->close) >> bring & 1) return 1; }
    return 0;
}
/* A map for so many of ours: first a kind of landscape, the common ones not as often as they are many, then one of its maps. The rules
 * give way one after the other when nothing is left. */
static unsigned pe_map(unsigned bring, const RushCard *others, unsigned n_others) {
    static uint16_t list[256];
    const PeDeck *d = pe_deck();
    int corridor = 0;
    for (unsigned i = 0; i < n_others; ++i) corridor |= rush_data.maps[others[i].map].open & RUSH_CORRIDOR;
    for (unsigned loose = 0; loose < 5; ++loose) {
        unsigned count[32] = {0}, n = 0;
        float all = 0;
        for (unsigned i = 0; i < rush_data.n_maps && n < 256; ++i) {
            const RushMap *m = rush_data.maps + i;
            int fits = pe_starts(m, bring);
            if (fits && loose < 4) fits = !pe_met(i);
            if (fits && loose < 3 && pe_site(i) != PE_PALACE) fits = !pe_lately(d->site, PE_SITES, pe_site(i));
            if (fits && loose < 2 && corridor) fits = !(m->open & RUSH_CORRIDOR);
            if (fits && loose < 1) fits = !pe_lately(d->kind, PE_KINDS, m->place);
            for (unsigned k = 0; k < n_others && fits; ++k)
                fits = others[k].map != i && pe_site(others[k].map) != pe_site(i) && !(loose < 1 && rush_data.maps[others[k].map].place == m->place);
            if (fits) { list[n++] = (uint16_t)i; ++count[m->place & 31]; }
        }
        for (unsigned k = 0; k < 32; ++k) all += sqrtf((float)count[k]);
        if (!n) continue;
        float at = tr_dice() * all;
        unsigned kind = 0;
        while (kind < 31 && (!count[kind] || at >= sqrtf((float)count[kind]))) { at -= sqrtf((float)count[kind]); ++kind; }
        unsigned pick = list[rush_random(n)], seen = 0;
        for (unsigned i = 0; i < n; ++i) if ((rush_data.maps[list[i]].place & 31) == kind && !rush_random(++seen)) pick = list[i];
        return pick;
    }
    return 0xffff;
}
static int pe_start(RushCard *card) {
    const RushMap *m = rush_data.maps + card->map;
    unsigned all = 0;
    for (unsigned k = 0; k < m->starts; ++k) {               /* the usual distance twice as often as close by */
        const RushStart *s = rush_data.starts + m->first + k;
        const unsigned share = s->afar >> card->bring & 1 ? 2 : s->close >> card->bring & 1;
        if (share && rush_random(all += share) < share) card->start = (uint16_t)(m->first + k);
    }
    return all != 0;
}
static unsigned pe_grow(RushCard *card, unsigned n);
/* The enemies of this card on ground of this map: who and how. */
static int pe_people(RushCard *card, unsigned level, const RushCard *others, unsigned n_others) {
    /* The first two units meet one or two; if there are more of them than of ours, weak ones. */
    static const uint8_t plain[] = {1, 2, 3, 5, 6, 8, 12, 19, 22}, weak[] = {1, 2, 3, 4, 12, 22};
    const int ground = tr_field(card, 1), more = card->foes > card->bring;
    PeCrowd crowd, guests;
    PePerson who[RUSH_FOES];
    const unsigned dice = rush_random(100), all = card->foes, n = card->foes = (uint8_t)min(all, ps_on() ? 16u : all);      /* the formations are for sixteen at most: the others come beside them */
    if (!pe_find(&crowd, dice < PE_LOCALS + PE_VISITORS ? card->map : rush_data.n_maps, level) && !pe_find(&crowd, rush_data.n_maps, level)) return 0;
    if (card->bring < 3) {
        const uint8_t *list = more ? weak : plain;
        const unsigned size = more ? sizeof weak : sizeof plain;
        unsigned k = 0;
        for (unsigned i = 0; i < crowd.n; ++i) if (memchr(list, crowd.who[i].job, size)) crowd.who[k++] = crowd.who[i];
        crowd.n = k;
        for (unsigned t = 0; crowd.n < 3 && t < 40; ++t) { const uint8_t job = list[rush_random(size)]; if (rush_foe_row(job, level) != 0xffff) crowd.who[crowd.n++] = (PePerson){job, 0}; }
        if (!crowd.n) return 0;
    }
    int stands = 0;
    if (ground && n >= 3 && rush_random(100) < ps_formed(PE_FORMATION)) stands = pe_form(card, &crowd, level, who, others, n_others);
    if (!stands) pe_draw(&crowd, who, n);
    /* Visitors: one kind that does not belong here, a quarter of them. In a formation they take places they are good for. */
    if (card->bring > 2 && dice >= PE_LOCALS && dice < PE_LOCALS + PE_VISITORS && pe_find(&guests, rush_data.n_maps, level)) {
        const PePerson g = guests.who[rush_random(guests.n)];
        unsigned left = max(1u, n / 4);
        for (unsigned i = 0; i < n && left; ++i) if (!stands || tr_role(who[i].job) == tr_role(g.job)) { who[i] = g; --left; }
    }
    if (card->bring > 2) pe_mix(who, n, &crowd, level);
    if (!stands && ground && n >= 4 && rush_random(2)) stands = pe_spread(card, who, others, n_others, TL_COUNT);
    if (!stands && ground) stands = pe_scatter(card, who);
    if (!stands) pe_clump(card);
    for (unsigned i = 0; i < card->foes; ++i) {
        const unsigned row = pe_row(who[i], level);
        if (row == 0xffff) return 0;
        card->foe_row[i] = (uint16_t)row;
    }
    if (all > card->foes) pe_grow(card, all);
    return 1;
}
/* A challenge has changed who they are or where: the same people find their places anew. low: with steps of one only. */
static void pe_again(RushCard *card, int low) {
    PePerson who[RUSH_FOES];
    if (!tr_field(card, !low)) return;
    for (unsigned i = 0; i < card->foes; ++i) { const RushFoe *f = rush_foe(card->foe_row[i]); who[i] = (PePerson){f ? f->job : 1, 0}; }
    RushCard trial = *card;
    if (pe_scatter(&trial, who)) *card = trial;
}

/* A challenge that needs more of them takes the same ones again. Whoever has a name is there only once: a soldier who belongs to the place stands in. */
static void pe_once(RushCard *card, unsigned level) {
    for (unsigned i = 1; i < card->foes; ++i) {
        const unsigned who = ps_lead(card->foe_row[i]);
        int twice = 0;
        for (unsigned j = 0; who != ~0u && j < i; ++j) { const unsigned k = ps_lead(card->foe_row[j]); twice |= k != ~0u && ps_same(who, k); }
        for (unsigned t = 0; twice && t < 60; ++t) {
            PeCrowd c;
            unsigned which;
            if (!pe_find(&c, t < 20 ? card->map : rush_data.n_maps, level) || !pe_for(&c, TR_FRONT, 0, NULL, &which)) continue;
            const unsigned row = pe_row(c.who[which], level);
            if (row != 0xffff) { card->foe_row[i] = (uint16_t)row; twice = 0; }
        }
    }
}

/* The free tile nearest to somebody, for one more or for a partner; tr_field() was called for this card. n: how many stand there already. */
static int pe_beside(const RushCard *card, unsigned n, const uint8_t by[2]) {
    int best = -1;
    unsigned least = 99;
    const int from = gd_at(by[0], by[1]);
    for (unsigned c = 0; c < GD_CELLS && from >= 0; ++c) {
        if (tr.d[c] == 255 || tr.mine[c] || tr.gap[c] < min(tr.nearest, 4u)) continue;
        const unsigned cost = 2 * gd_man(c, (unsigned)from) + (gd.z[from] == GD_NONE ? 0 : (unsigned)abs(gd.z[c] - gd.z[from]));
        if (!cost || cost >= least) continue;
        unsigned i = 0;
        while (i < n && gd_at(card->foe_tile[i][0], card->foe_tile[i][1]) != (int)c) ++i;
        if (i < n) continue;
        least = cost; best = (int)c;
    }
    return best;
}
static void pe_put(uint8_t at[2], int c) { at[0] = (uint8_t)(c & 31); at[1] = (uint8_t)(c >> 5); }
/* A challenge wants more enemies than the card has: each of the new ones beside one who is there. Returns how many there are now. */
static unsigned pe_grow(RushCard *card, unsigned n) {
    const unsigned had = card->foes;
    n = min(n, (unsigned)RUSH_FOES);
    if (!had || !tr_field(card, 1)) return had;
    for (; card->foes < n; ++card->foes) {
        const int c = pe_beside(card, card->foes, card->foe_tile[card->foes % had]);
        if (c < 0) break;
        pe_put(card->foe_tile[card->foes], c);
        unsigned like = card->foes % had;                    /* one more soldier of the same kind; nobody with a name twice */
        for (unsigned i = 0; i < had && ps_lead(card->foe_row[like]) != ~0u; ++i) like = (like + 1) % had;
        card->foe_row[card->foes] = card->foe_row[like];
    }
    return card->foes;
}

static const char *pe_how(const RushCard *c) {
    static char s[32];
    if (c->how >= TR_FORM) snprintf(s, sizeof s, "in formation %u", c->how - TR_FORM);
    else return c->how >= TR_LAYOUT && c->how < TR_LAYOUT + TL_COUNT ? tr_named[c->how - TR_LAYOUT] : c->how == TR_SCATTER ? "scattered" : "in one group";
    return s;
}

/* ---- what was there lately ---- */
#define PE_PUSH(list, value) do { memmove((list) + 1, (list), sizeof (list) - sizeof *(list)); (list)[0] = (value); } while (0)
static void pe_push(PeDeck *d, const RushCard *c) {
    const RushMap *m = rush_data.maps + c->map;
    PE_PUSH(d->map, (uint16_t)(m->id + 1));
    PE_PUSH(d->site, (uint8_t)(pe_site(c->map) + 1));
    PE_PUSH(d->kind, (uint8_t)(m->place + 1));
    if (c->how >= TR_FORM) PE_PUSH(d->front, (uint8_t)(c->how - TR_FORM + 1));
    else if (c->how >= TR_LAYOUT) PE_PUSH(d->plan, (uint8_t)(c->how - TR_LAYOUT + 1));
}
/* The maps of the last battles go into the next run too, by a small file of their own beside the game. It is only read when a run
 * begins: from then on the run's own save has them, so the same three battles lie there after a load. */
static const wchar_t *pe_file(void) {
    static wchar_t path[MAX_PATH * 2 + 16];
    if (path[0]) return path;
    if (!rush_home[0]) return NULL;
    swprintf(path, sizeof path / sizeof *path, L"%lsrush-maps.ini", rush_home);
    return path;
}
static void pe_remember(const RushCard *c) {
    PeDeck d = *pe_deck();
    wchar_t line[PE_MAPS * 7 + 8];
    size_t at = 0;
    if (!pe_file() || c->map >= rush_data.n_maps) return;
    if (d.map[0] != rush_data.maps[c->map].id + 1u) PE_PUSH(d.map, (uint16_t)(rush_data.maps[c->map].id + 1));
    for (unsigned i = 0; i < PE_MAPS && d.map[i]; ++i) at += (size_t)swprintf(line + at, 8, i ? L" %u" : L"%u", d.map[i] - 1u);
    if (!at || !WritePrivateProfileStringW(L"RushMaps", L"Last", line, pe_file())) rush_log("Rush: the list of the last maps could not be saved.");
}
/* Other battles for the asking: three times after each victory, or without end if the options say so (user, 25 December 2026). */
static int op_endless(void);
static unsigned pe_since(void) { return min(rush.won + 1u, 0x3fffu); }
static unsigned pe_rolls(void) {
    if (op_endless()) return RUSH_ENDLESS;
    const unsigned n = pe_deck()->rolled;
    return n >> 2 == pe_since() ? RUSH_ROLLS - min(n & 3, RUSH_ROLLS) : RUSH_ROLLS;
}
static void pe_spend(void) { if (pe_rolls() && !op_endless()) pe_deck()->rolled = (uint16_t)(pe_since() << 2 | (RUSH_ROLLS - pe_rolls() + 1)); }
static void pe_begin(void) {
    static wchar_t line[PE_MAPS * 7 + 8];
    PeDeck *d = pe_deck();
    unsigned n = 0;
    memset(d, 0, sizeof *d);
    if (!pe_file()) return;
    GetPrivateProfileStringW(L"RushMaps", L"Last", L"", line, sizeof line / sizeof *line, pe_file());
    for (const wchar_t *s = line; *s && n < PE_MAPS;) {
        wchar_t *end;
        const unsigned long id = wcstoul(s, &end, 10);
        if (end == s) break;
        if (id < 1000) d->map[n++] = (uint16_t)(id + 1);
        s = end;
    }
    if (n) rush_log("Rush: the last %u maps of earlier runs stay away for now.", n);
}
#undef PE_PUSH
#endif
