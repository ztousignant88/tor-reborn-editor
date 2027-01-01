/* What else there may be in a battle. Seven of ten have nothing of it, and nobody says so beforehand; only a leader shows on the card.
 *   Reinforcements   as many as of ours stand there, the others come when the first one falls or the second round is over
 *   Three armies     half as many again as of ours, and the second half belongs to the game's third side, which is at war with everybody
 *   A giant asleep   a dragon of the third side in the middle, which leaves everybody alone until it is hurt
 *   Help             one of the people of the roll, on the third side as in the story's rescues: at war with the enemies only. If they
 *                    live, they are one of the three rewards
 *   The fallen       soldiers this run has lost stand among the undead
 *   A leader         somebody with a name from the story, with the soldiers of that battle. When they fall, the battle is won
 * All of it is the game's own: rows of the enemies' list and bytes of the battle's record. A challenge of the Palace that changes who is
 * there comes first. Part of rush_hall.h; game thread. */
#ifndef RUSH_EVENT_H
#define RUSH_EVENT_H
enum { EV_FEW = 6, EV_LEADERS = 4, EV_LEAD_LUCK = 17, EV_IDLE = 16, EV_JOINS = 4 };      /* two halves of three; so many victories before the first leader; one in six choices has one: three in 25 battles, for never two in a row */
static int rush_was_met(unsigned number);
static struct {
    unsigned shown, came, turns, first, here;                /* a turn was seen; the others were called; turns, units at the beginning, enemies seen */
    unsigned due, idle;                                      /* so many are still on their way; turns without an enemy */
    unsigned who, saved, by, fallen;                         /* the stranger: hero + 1; whoever may join now, by their number (rush_comer), and which of the enemies that was; who of the enemies was one of ours, a bit each */
} ev;
static uint32_t ev_led[RUSH_CARDS];                          /* who leads on the three cards: a number for all of them together */
static const char *const ev_words[EV_KINDS] = {"nothing else", "reinforcements", "three armies", "a giant asleep", "somebody needs help", "the fallen", "a leader"};
static int ev_is(unsigned what) { return rush.phase && rush.battle.what == what; }
/* Those of the first army; of reinforcements those who are there from the start: no fewer than we are, and two at least are still to come. */
static unsigned ev_half(const RushCard *card) {
    const unsigned h = (card->foes + 1u) / 2;
    return card->what == EV_WAVES && card->foes > 2 ? max(h, min((unsigned)card->bring, card->foes - 2u)) : h;
}

static int ev_leads(const RushCard *c) { return c->what == EV_LEADER && c->foe_row[0] >= rush_data.n_foes + rush_data.n_roll && c->foe_row[0] < RUSH_OWN; }

/* ---- which battles have something of it ---- */
static unsigned ev_role(const RushCard *c, unsigned i) { const RushFoe *f = rush_foe(c->foe_row[i]); return tr_role(f ? f->job : 1); }
/* Reinforcements: those who are near stand there, the others come later. Not a formation, half of one would look odd. */
static int ev_waves(RushCard *card) {
    if (card->foes < EV_FEW || pe_grow(card, card->bring + 2u) < card->bring + 2u) return 0;
    if (card->how != TR_SCATTER) pe_again(card, 0);
    if (card->how != TR_SCATTER || !tr_field(card, 1)) return 0;
    for (unsigned i = 1; i < card->foes; ++i)
        for (unsigned k = i; k; --k) {
            uint8_t at[2];
            uint8_t *a = card->foe_tile[k - 1], *b = card->foe_tile[k];
            const uint16_t row = card->foe_row[k];
            if (tr.d[gd_at(a[0], a[1])] <= tr.d[gd_at(b[0], b[1])]) break;
            memcpy(at, a, 2); memcpy(a, b, 2); memcpy(b, at, 2);
            card->foe_row[k] = card->foe_row[k - 1]; card->foe_row[k - 1] = row;
        }
    card->how = TR_LAYOUT + TL_WAVES;
    return 1;
}
/* Three armies: two camps, the second one other people. */
static int ev_camps(RushCard *card);
static int ev_three(RushCard *card, unsigned level) {
    if (card->foes < EV_FEW || pe_grow(card, (card->bring * 3u + 1) / 2) < card->bring + 2u) return 0;
    const unsigned n = card->foes, h = ev_half(card);
    PeCrowd other;
    PePerson guest[RUSH_FOES];
    if (!tr_field(card, 1) || !pe_find(&other, rush_data.n_maps, level)) return 0;
    pe_draw(&other, guest, n - h);
    pe_mix(guest, n - h, &other, level);
    for (unsigned i = h; i < n; ++i) {
        const unsigned row = pe_row(guest[i - h], level);
        if (row == 0xffff) return 0;
        card->foe_row[i] = (uint16_t)row;
    }
    return ev_camps(card);
}
static int ev_camps(RushCard *card) {
    static const uint8_t rank[] = {0, 2, 3, 4, 0, 1};
    const unsigned n = card->foes, h = ev_half(card);
    uint8_t role[RUSH_FOES], who[2][RUSH_FOES];
    unsigned count[2] = {0};
    for (unsigned i = 0; i < n; ++i) role[i] = (uint8_t)ev_role(card, i);
    for (unsigned r = 0; r < 5; ++r) for (unsigned i = 0; i < n; ++i) if (rank[role[i]] == r) who[i >= h][count[i >= h]++] = (uint8_t)i;
    for (unsigned t = 0; t < 14; ++t) {
        uint16_t mid[2];
        const int wide = t >= 8;
        unsigned apart = 99;
        tr.n_used = 0;
        if (!tr_centres(mid, 2, wide ? 8 : 9, wide ? 20 : 16, wide ? 7 : 9, wide ? .3f : .6f) || !tr_squad(mid[0], role, who[0], h, 0, 1, 5, card->foe_tile) ||
            !tr_squad(mid[1], role, who[1], n - h, 0, 1, 5, card->foe_tile) || !tr_sound(card)) continue;
        for (unsigned i = 0; i < h; ++i) for (unsigned k = h; k < n; ++k) apart = min(apart, fk_far(card->foe_tile[i], card->foe_tile[k]));
        if (apart < 3) continue;
        card->how = TR_LAYOUT + TL_THREE;
        return 1;
    }
    return 0;
}
static int ev_giant(RushCard *card, unsigned level) {
    uint8_t at[2];
    return card->foes >= 3 && card->foes < RUSH_FOES && le_middle(card, at) && rush_foe(le_dragon(card, level));
}
static unsigned ev_stranger(const RushCard *card);
static int ev_help(RushCard *card) {
    uint8_t at[2];
    return card->foes >= 3 && card->foes < RUSH_FOES && le_middle(card, at) && ev_stranger(card) < rush_data.n_heroes;
}
static int ev_undead(const uint8_t *row) { const unsigned folk = pe_folk(re_u16(row + 2)); return row[0x1e] || folk == 5 || folk == 6; }
static int ev_fallen(const RushCard *card) {
    unsigned undead = 0;
    for (unsigned i = 0; i < card->foes; ++i) { const RushFoe *f = rush_foe(card->foe_row[i]); undead += f && ev_undead(f->row); }
    return undead && le_dead();
}
static int ev_left_out(unsigned k) {                         /* leader k belongs to this run, as they are or as the roll has them */
    return rush_crewed(k) || (rush_data.yields[k].hero && rush_was_met(rush_data.pool[rush_data.yields[k].hero - 1].number));
}
/* Whoever fits now: not one who is here or was here already. */
static int ev_fits(unsigned k, unsigned level) {
    const RushFoe *f = rush_data.leads + k;
    const unsigned sheet = re_u16(f->row + 2);
    if (f->pad || !f->actor || rush.won < f->low || level < ps_least(k) || ev_left_out(k)) return 0;
    if (pe_upgraded(f->job) && level < RUSH_LATER && rush.won < RUSH_LATE) return 0;                 /* like everybody of these classes */
    for (unsigned i = 0; i < rush_data.n_pool; ++i) if (rush_data.pool[i].sheet == sheet && rush_was_met(rush_data.pool[i].number)) return 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) { const uint8_t *s = mm_base + RUSH_ARMY + i * RUSH_SOLDIER; if (s[0] && re_u16(s + 0x40) == sheet) return 0; }
    return 1;
}
/* One of the shuffled deck. */
static unsigned ev_choose(unsigned level) {
    PeDeck *d = pe_deck();
    for (unsigned again = 0; again < 2; ++again) {
        unsigned n = 0, pick = ~0u;
        for (unsigned k = 0; k < rush_data.n_leads; ++k) {
            if (!(d->led[k >> 3] >> (k & 7) & 1) && ev_fits(k, level) && !rush_random(++n)) pick = k;
        }
        if (n) return pick;
        memset(d->led, 0, sizeof d->led);                    /* everybody was there once */
    }
    return ~0u;
}
/* Somebody with a name, far back, and their own soldiers around them; who has none in the story leads the people of this place. */
static int ev_led_by(RushCard *card, unsigned level, unsigned k) {
    const unsigned n = max((unsigned)card->foes, min(card->bring + 1u, (unsigned)RUSH_FOES));
    PeCrowd crowd;
    PePerson who[RUSH_FOES];
    uint8_t role[RUSH_FOES];
    if (n < 3 || k >= rush_data.n_leads || !tr_field(card, 1)) return 0;
    pe_army(&crowd, rush_data.lead_armies + k, level);
    if (crowd.n < 2 && !pe_find(&crowd, card->map, level) && !pe_find(&crowd, rush_data.n_maps, level)) return 0;
    card->foes = (uint16_t)n;
    who[0] = (PePerson){rush_data.leads[k].job, 0};
    pe_draw(&crowd, who + 1, n - 1);
    for (unsigned i = 0; i < n; ++i) role[i] = (uint8_t)tr_role(who[i].job);
    card->how = 0;
    for (unsigned t = 0; t < 6 && !card->how; ++t) if (tr_layout(TL_COURT, rush_data.starts + card->start, role, n, card->foe_tile) && tr_sound(card)) card->how = TR_LAYOUT + TL_COURT;
    if (!card->how) {                                        /* no such seat on this map: spread out, and the farthest place is theirs */
        unsigned back = 0;
        uint8_t at[2];
        if (!pe_scatter(card, who)) return 0;
        for (unsigned i = 1; i < n; ++i) if (tr.d[gd_at(card->foe_tile[i][0], card->foe_tile[i][1])] > tr.d[gd_at(card->foe_tile[back][0], card->foe_tile[back][1])]) back = i;
        memcpy(at, card->foe_tile[0], 2); memcpy(card->foe_tile[0], card->foe_tile[back], 2); memcpy(card->foe_tile[back], at, 2);
    }
    card->foe_row[0] = (uint16_t)(rush_data.n_foes + rush_data.n_roll + k);
    for (unsigned i = 1; i < n; ++i) {
        const unsigned row = pe_row(who[i], level);
        if (row == 0xffff) return 0;
        card->foe_row[i] = (uint16_t)row;
    }
    return 1;
}
static int ev_lead(RushCard *card, unsigned level) { return max((unsigned)card->foes, min(card->bring + 1u, (unsigned)RUSH_FOES)) >= 3 && ev_led_by(card, level, ev_choose(level)); }
#include "rush_push.h"
/* What there is besides, for these two dice. */
static void ev_roll(RushCard *c, unsigned d, unsigned old, unsigned level) {
    if (d < 120) c->what = ev_waves(c) ? EV_WAVES : EV_NONE;
    else if (d < 190) c->what = ev_three(c, level) ? EV_THREE : EV_NONE;
    else if (d < 230) c->what = ev_giant(c, level) ? EV_GIANT : EV_NONE;
    else if (d < 260) c->what = ev_help(c) ? EV_HELP : EV_NONE;
    else if (!old && ev_fallen(c)) c->what = EV_FALLEN;
}
/* From victory 76 on: how strong they are is given, who they are is not. */
static void ev_push(RushCard *card, unsigned level) {
    uint8_t percent[RUSH_CARDS] = {94, 100, (uint8_t)(rush_random(10) < 7 ? 106 : 111)};
    const int lead = !pe_deck()->calm && rush_random(100) < EV_LEAD_LUCK;
    for (unsigned i = RUSH_CARDS; i > 1; --i) { const unsigned j = rush_random(i); const uint8_t t = percent[i - 1]; percent[i - 1] = percent[j]; percent[j] = t; }
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        RushCard c = card[i];
        const unsigned d = rush_random(1000), old = rush_random(8);
        ev_roll(&c, d, old, level);
        if (!c.what) c = card[i];
        ps_gather(level, card, i);
        if (ps_army(&c, level, percent[i], lead && percent[i] == 100)) card[i] = c;
        rush_log("Rush: battle card %u: %s, strength %u of %u for %u of ours (%u%%), %u enemies, with a name:%s.", i + 1, ev_words[card[i].what], ps_strength(card + i), ps_line(rush.won + 1) * card[i].bring / 12, card[i].bring,
                 ps_share(card + i, rush.won), card[i].foes, ps_names(card + i));
    }
}
/* After the three battles were rolled, with the run's own dice: the same ones after a load. Nothing in the first three battles, one thing a battle at most. */
static void ev_plan(RushCard *card, unsigned level) {
    if (!rush_run() || rush.won < PE_CALM) return;
    if (ps_on()) { ev_push(card, level); return; }
    const unsigned luck = rush_random(100), at = rush_random(RUSH_CARDS);
    const int lead = rush.won >= EV_LEADERS && !pe_deck()->calm && luck < EV_LEAD_LUCK;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        RushCard c = card[i];
        const unsigned d = rush_random(1000), old = rush_random(8);
        if (lead && i == at && ev_lead(&c, level)) c.what = EV_LEADER;
        else { c = card[i]; ev_roll(&c, d, old, level); }
        if (!c.what) continue;
        card[i] = c;
        rush_log("Rush: battle card %u: %s.", i + 1, ev_words[c.what]);
        if (c.what == EV_LEADER) rush_log("Rush: sheet %u leads them, class %u.", re_u16(rush_foe(c.foe_row[0])->row + 2), rush_foe(c.foe_row[0])->job);
    }
}
/* These three go away: a victory, or new ones were asked for. */
static void ev_seen(const RushCard *card) {
    PeDeck *d = pe_deck();
    if (!rush_run() || !card->foes) return;
    d->calm = 0;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        for (unsigned j = 0; ev_leads(card + i) && j < card[i].foes; ++j) {
            const unsigned k = rush_leads(card + i, j) ? ps_lead(card[i].foe_row[j]) : ~0u;
            if (k >= PE_LEADERS) continue;
            d->led[k >> 3] |= (uint8_t)(1u << (k & 7));
            d->calm = 1;
        }
    }
}
static void ev_drop(RushCard *card) {
    if (ev_leads(card) && !ps_on()) card->foe_row[0] = card->foe_row[1 % card->foes];       /* later they fight like the others: no challenge makes an easy battle of it */
    card->what = EV_NONE;
}
/* Re-seat a reunion without rolling another event or changing who fights
 * for which side. Waves still start nearest the player. */
static int ev_reseat(RushCard *card, unsigned attempt) {
    if (card->what == EV_THREE) return tr_field(card, 1) && ev_camps(card);
    card->how = 0;
    if (attempt < 8) pe_again(card, 0);
    if (card->how != TR_SCATTER) {
        /* The usual spread planner can place compact groups on a map
         * that has too few open tiles for the scatter planner. */
        PePerson who[RUSH_FOES];
        if (!tr_field(card,1)) return 0;
        for (unsigned i = 0; i < card->foes; ++i) {
            const RushFoe *f = rush_foe(card->foe_row[i]);
            who[i] = (PePerson){f ? f->job : 1, 0};
        }
        if (!pe_spread(card,who,NULL,0,TL_COUNT)) return 0;
    }
    if (card->what == EV_WAVES) {
        for (unsigned i = 1; i < card->foes; ++i)
            for (unsigned j = i; j; --j) {
                uint8_t *a = card->foe_tile[j-1], *b = card->foe_tile[j], tmp[2];
                if (tr.d[gd_at(a[0],a[1])] <= tr.d[gd_at(b[0],b[1])]) break;
                memcpy(tmp,a,2); memcpy(a,b,2); memcpy(b,tmp,2);
            }
        card->how = TR_LAYOUT + TL_WAVES;
    }
    if (card->what == EV_GIANT || card->what == EV_HELP) return ev_spot(card) >= 0;
    return 1;
}
/* The tile of somebody who belongs to neither side, where no rival may stand. */
static int ev_spot(const RushCard *card) {
    uint8_t at[2];
    if (card->what != EV_GIANT && card->what != EV_HELP && !rk_is(RX_SLEEPER)) return -1;
    return le_middle(card, at) ? at[0] + 32 * at[1] : -1;
}

/* ---- who needs help ---- */
/* Somebody of the roll who has not been in this run: the same one after a load, for the run's dice are left alone. No beasts, no one of
 * the highest tier. ~0: nobody. */
static int rush_may_come(unsigned i, const EsTable *jobs, const EsTable *sheets);
static void rush_own_skills(uint8_t *row, const RushWho *who);
static unsigned ev_stranger(const RushCard *card) {
    const EsTable jobs = es_table(0xd68338, 0x90), sheets = es_table(0xd68340, 0x39);
    uint32_t dice = ((rush_run() ? rush_run()->seed : 1) ^ card->map * 0x9e3779b9u ^ card->start * 0x85ebca6bu) | 1;
    unsigned pick = ~0u;
#define EV_DICE(n) (dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5, dice % (n))
    EV_DICE(7u); EV_DICE(7u);
    const unsigned luck = EV_DICE(10u);
    for (unsigned tier = luck < 4 ? 1 : luck < 8 ? 2 : 3; tier && pick == ~0u; --tier) {
        unsigned n = 0;
        for (unsigned i = 0; i < rush_data.n_pool; ++i) {
            const RushWho *w = rush_data.pool + i;
            if (w->tier != tier || w->kind == 3 || tr_role(w->job) == TR_BEAST || !rush_may_come(i, &jobs, &sheets)) continue;
            ++n;
            if (!EV_DICE(n)) pick = i;
        }
    }
#undef EV_DICE
    return pick;
}
static const char *ev_name(unsigned number) {                /* the game's own name with this number */
    const uint8_t *t = rv_ptr(mm_base + 0xd68290 + 0x148);
    if (number < 2 || !t || !mm_readable(t, 16) || number >= re_u32(t + 4)) return NULL;
    const char *name = ((const char *(*)(void *, unsigned))COOP_ENGINE(0x2d4750))(mm_base + 0xd68290, number);
    return name && mm_readable(name, 1) ? name : NULL;
}
static const wchar_t *ev_called(const RushFoe *f) {          /* the name of somebody with one, or the class */
    static wchar_t name[32];
    const RushWho *w = f ? rush_who(f) : NULL;
    const char *own = w ? ev_name(w->name) : NULL;
    name[0] = 0;
    if (!w) return name;
    if (own) rl_plain(name, 32, own);
    if (!name[0] && w->job < rush_data.n_classes) wcsncpy(name, rush_data.names[w->job].one, 31);
    name[31] = 0;
    return name;
}

/* ---- the battle's record and the enemies' list ---- */
/* The places of those who are not there yet are the ways they come in. The game takes a free one of the six. */
static void ev_doors(uint8_t *row, const RushCard *card) {
    const RushStart *st = rush_data.starts + card->start;
    uint8_t party[12][2];
    const unsigned h = ev_half(card), n = card->foes - h;
    for (unsigned i = 0; i < 12; ++i) ry_place(st, i, party[i]);
    for (unsigned k = 0; n && k < 6; ++k) {
        const uint8_t *t = card->foe_tile[h + (n > 6 ? k * n / 6 : k % n)];
        row[0x3c + 3 * k] = t[0]; row[0x3d + 3 * k] = t[1];
        row[0x3e + 3 * k] = (uint8_t)ry_toward(t[0], t[1], (const uint8_t (*)[2])party, min(12u, (unsigned)card->bring), st->face);
    }
}
static void ev_prepare(uint8_t *row, const RushCard *card) {
    const unsigned h = ev_half(card);
    memset(&ev, 0, sizeof ev);
    switch (card->what) {
    case EV_WAVES: row[0x12] = (uint8_t)h; row[0x14] = (uint8_t)(card->foes - h); row[0xd4] = 0; row[0xd5] = 1; ev_doors(row, card); break;
    case EV_THREE: row[0x12] = (uint8_t)h; row[0x13] = (uint8_t)(card->foes - h); row[0x15] = 0; row[0x1b] = 0; row[0xe3] = 1; break;       /* +0xE3: the third side has to be beaten too */
    case EV_GIANT: row[0x13] = 1; row[0x15] = 0; row[0x1b] = 4; break;
    case EV_HELP: ev.who = ev_stranger(card) + 1; if (ev.who) { row[0x13] = 1; row[0x15] = 0; row[0x1b] = 2; } break;
    case EV_LEADER: row[0x04] = 3; break;                    /* the game's own words: somebody is to be defeated */
    }
}
/* One more, of the third side, in the middle between the armies. */
static unsigned ev_third(uint8_t *rows, uint8_t *pairs, const RushCard *card, unsigned n, unsigned room, unsigned level) {
    uint8_t at[2], *r = rows + 196 * n;
    const RushFoe *f = card->what == EV_HELP ? ev.who && ev.who <= rush_data.n_heroes ? rush_data.heroes + ev.who - 1 : NULL : rush_foe(le_dragon(card, level));
    if (!f || !f->actor || n >= room || n >= 32 || !le_middle(card, at)) { ev.who = 0; return n; }
    memcpy(r, f->row, 196);
    if (card->what == EV_HELP) {
        const RushWho *w = rush_data.pool + ev.who - 1;
        if (w->weapon && level < 12) rd_put_skill(r, w->weapon);
        r[8] = (uint8_t)level;
        rush_dress(r, level, 0);
        rush_own_skills(r, w);
        rd_spells(r);
    } else rush_dress(r, level, f->gear ? f->gear : 1);
    r[8] = r[9] = r[0x11] = r[0x12] = 0;
    r[0x0a] = at[0]; r[0x0b] = at[1]; r[0x0d] = 1; r[0x10] = 3;
    r[0x0c] = (uint8_t)ry_toward(at[0], at[1], (const uint8_t (*)[2])card->foe_tile, card->foes, 0);
    memcpy(pairs + 8 * n, &f->actor, 8);
    rush_log("Rush: %ls of class %u at %u,%u, on the third side.", card->what == EV_HELP ? L"somebody who needs help," : L"a giant asleep,", f->job, at[0], at[1]);
    return n + 1;
}
/* The rows of the card are written and dressed: what is different about them. Returns how many there are. */
static unsigned ev_rows(uint8_t *rows, uint8_t *pairs, const RushCard *card, unsigned level, unsigned room) {
    const unsigned n = card->foes, h = ev_half(card);
    for (unsigned i = 0; i < n; ++i) rows[196 * i + 0x12] = (uint8_t)rush_leads(card, i);
    switch (card->what) {
    case EV_WAVES: for (unsigned i = h; i < n; ++i) { uint8_t *r = rows + 196 * i; r[0x0d] = 2; r[0x0e] = 20; r[0x1a] = 0; } break;             /* what the game draws reinforcements from */
    case EV_THREE: for (unsigned i = h; i < n; ++i) rows[196 * i + 0x10] = 3; break;
    case EV_GIANT: case EV_HELP: return ev_third(rows, pairs, card, n, room, level);
    case EV_FALLEN: {
        const unsigned dead = pf.on ? 0 : min(le_dead(), 3u);                    /* a challenge may lend traits of its own */
        unsigned k = 0;
        for (unsigned i = 0; i < n && k < dead; ++i) {
            if (!ev_undead(rows + 196 * i)) continue;
            le_raise(rows + 196 * i, pairs + 8 * i, i, level, k++);
            ev.fallen |= 1u << i;
        }
        if (!dead) break;
        pf.lends = 1;
        rush_log("Rush: %u soldiers this run has lost stand among them.", k);
        break;
    }
    }
    return n;
}

/* ---- in the battle ---- */
/* Reinforcements who are not there yet: the game has not made them, or they wait for their turn at the edge (state 1; it places one a
 * turn, on a free one of the six ways in). It does not count them when it looks who is left. */
static unsigned ev_coming(uint8_t *battle, const uint8_t *pool) {
    const uint8_t *stage = le_stage(), *bank = rv_ptr(battle + 0x1b68), *side = bank ? ((const uint8_t *(*)(const uint8_t *, unsigned))(mm_base + 0x39e4c0))(bank, 2) : NULL;
    unsigned n = stage && side && stage[0x14] > side[0x11] ? stage[0x14] - side[0x11] : 0;
    for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; n += u[0x10] && u[VS_UNIT_SLOT] == i && u[0x188] == 2 && u[VS_CHARACTER + 0x0a] == 1; }
    return n;
}
static void ev_turn(uint8_t *battle) {
    const RushCard *card = &rush.battle;
    uint8_t *pool = battle && rush.phase && card->what ? rv_units(battle) : NULL;
    unsigned here = 0, all = 0;
    if (!pool) return;
    const int first = !ev.shown;
    ev.shown = 1;
    ++ev.turns;
    for (unsigned i = 0; i < rk_units(); ++i) {
        const uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (!rk_stands(u, i)) continue;
        ++all;
        if (fd_enemy(u) && !u[VS_CHARACTER + 0x0a] && u[VS_CHARACTER + 9] < RUSH_FOES) here |= 1u << u[VS_CHARACTER + 9];
        if (first && ev.fallen) pw_arrive((uint8_t *)(uintptr_t)u, pl_lent(u + VS_CHARACTER), &pf.lent_all, &pf.lent_there);
    }
    if (first) ev.first = all;
    switch (card->what) {
    case EV_WAVES:
        ev.due = ev.came < 2 ? ev_coming(battle, pool) : 0;
        ev.idle = here ? 0 : ev.idle + 1;
        if (ev.due && ev.idle > EV_IDLE) {                   /* there is no way in for them: nobody waits for that */
            ev.came = 2; ev.due = 0;
            le_order(0x14, 0);
            rush_log("Rush: the others cannot come.");
        }
        if (ev.came || first || (!(ev.here & ~here) && ev.turns <= 2 * ev.first)) break;
        ev.came = 1;
        le_order(0x12, card->foes);                          /* so many may stand there now: the game fills up from the list */
        rush_log("Rush: the others are coming, after %u turns.", ev.turns);
        rk_say(0, L"More of them are coming!", NULL, NULL);
        break;
    case EV_THREE: if (first) rk_say(0, L"Two armies, and no love between them.", NULL, NULL); break;
    case EV_GIANT: le_doze(pool, first, 1); break;
    case EV_LEADER: if (first && ps_leaders(card) > 1) rk_say(0, ps_leaders(card) == 2 ? L"Two leaders. Both of them have to fall." : L"Three leaders. All of them have to fall.", NULL, NULL); break;
    case EV_FALLEN: if (first && ev.fallen) rk_say(0, L"Some of these faces you know.", NULL, NULL); break;
    case EV_HELP:
        if (!first || !ev.who) break;
        rk_say(0, L"Somebody needs help: %ls. Keep them alive!", ev_called(rush_data.heroes + ev.who - 1), NULL);
        break;
    }
    ev.here |= here;
}
/* What is still to be beaten, after the game's own count: nobody any more when all who lead have fallen, and not nobody while others are on their way. */
static unsigned ev_left(const uint8_t *pool, unsigned mask, unsigned n) {
    if (!(mask & 4) || !rush.phase || !ev.shown) return n;
    if (rush.battle.what == EV_WAVES && ev.due) return max(n, 1u);
    if (rush.battle.what != EV_LEADER || !n) return n;
    for (unsigned i = 0; i < rush.battle.foes; ++i) if (rush_leads(&rush.battle, i) && !(ev.here >> i & 1)) return n;
    for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; if (rk_stands(u, i) && fd_enemy(u) && rush_leads(&rush.battle, u[VS_CHARACTER + 9])) return n; }
    return 0;
}
/* The battle is won, everybody still stands where they are. */
static void ev_won(void) {
    const uint8_t *pool = rv_primary(), *u = pool && ev_is(EV_HELP) && ev.who ? le_third((uint8_t *)(uintptr_t)pool) : NULL;
    ev.saved = u && rv_u16(u + 0x148) ? rush_ticket(ev.who - 1) : 0;
    if (ev_is(EV_HELP) && ev.who) rush_log("Rush: the one who needed help %s.", ev.saved ? "lives" : "has fallen");
    if (ev_leads(&rush.battle)) ev.saved = rush_yield(rush.battle.foe_row[ev.by = 0] - rush_data.n_foes - rush_data.n_roll);
    else if (ps_on() && !ev_is(EV_HELP) && !rush_spin(EV_JOINS))                 /* several of them were there: one of those who can join, now and then */
        for (unsigned i = 0, n = 0; i < rush.battle.foes; ++i) {
            const unsigned k = ps_lead(rush.battle.foe_row[i]), is = k == ~0u ? 0 : rush_yield(k);
            if (is && !rush_spin(++n)) { ev.saved = is; ev.by = i; }
        }
}
/* They are one of the three rewards, in the place of a unit nobody knows yet: whoever was helped, and a leader who was beaten
 * (the user, 25 December 2026), unless that one was talked over during the battle. */
static void ev_thanks(RushRecord *run, unsigned army) {
    const unsigned who = ev.saved;
    unsigned k = 0;
    const RushFoe *f = rush_comer(who);
    const int led = !ev_is(EV_HELP) && ps_lead(rush.battle.foe_row[ev.by]) != ~0u;
    ev.saved = 0;
    if (!f) return;
    for (unsigned i = 0; led && i < RUSH_PLACES; ++i) {
        const uint8_t *s = mm_base + RUSH_ARMY + i * RUSH_SOLDIER;
        if (s[0] && (re_u16(s + 0x40) == re_u16(f->row + 2) || re_u16(s + 0x40) == re_u16(rush_foe(rush.battle.foe_row[ev.by])->row + 2))) return;
    }
    if (army + run->due >= RUSH_UNITS) { rush_log("Rush: there is no place for the one who %s.", led ? "led them" : "was helped"); return; }
    while (k < RUSH_GIFTS && run->gift[k].kind != RG_UNIT) ++k;
    if (k == RUSH_GIFTS) k = rush_spin(RUSH_GIFTS);
    run->gift[k] = (RushGift){RG_UNIT, rush_who(f)->tier, {(uint16_t)who}, {(uint8_t)led}};
    rush_log("Rush: reward %u is the one who %s (number %u, sheet %u).", k + 1, led ? "led them" : "was helped", who, re_u16(f->row + 2));
}

/* ---- "Vanquish Falfaday!" ---- */
/* When somebody has to be defeated, the banner of the first round is picture 0x3E4 + the number of the battle. Ours has none, and what
 * the game shows for a picture that is missing is the word EMPTY, large and red (Falfaday, 25 December 2026). Most of the leaders have a
 * banner in the battle they come from (tools/banners.py); the others get the game's "Vanquish the enemy leader!". */
enum { EV_BANNER = 0x3e4, EV_ANY_LEADER = 1025 };
static const uint16_t ev_banners[][2] = {                    /* sheet, banner */
    {4, 1}, {41, 18}, {44, 100}, {45, 42}, {47, 13}, {49, 14}, {51, 1}, {54, 105}, {55, 146}, {56, 45}, {57, 57}, {58, 103}, {59, 141}, {60, 119},
    {61, 50}, {62, 50}, {63, 52}, {65, 9}, {66, 235}, {67, 49}, {70, 18}, {71, 41}, {72, 3}, {73, 158}, {74, 37}, {75, 170}, {76, 22}, {77, 117},
    {78, 96}, {79, 156}, {80, 145}, {82, 65}, {83, 4}, {84, 64}, {85, 38}, {86, 20}, {87, 58}, {88, 81}, {89, 32}, {90, 84}, {91, 118}, {92, 16},
    {93, 164}, {94, 51}, {95, 108}, {97, 21}, {98, 44}, {99, 34}, {100, 72}, {101, 157}, {102, 102}, {103, 2}, {104, 115}, {105, 110}, {106, 79}, {107, 114},
    {108, 247}, {109, 59}, {111, 86}, {112, 6}, {113, 55}, {114, 168}, {116, 143}, {117, 56}, {118, 87}, {119, 40}, {120, 5}, {121, 116}, {123, 7}, {124, 99},
    {125, 8}, {126, 155}, {127, 15}, {130, 85}, {131, 48}, {132, 101}, {139, 141}, {140, 109}, {141, 151}, {142, 167}, {143, 150}, {144, 199}, {147, 153}, {148, 33},
    {149, 160}, {150, 174}, {151, 209}, {152, 210}, {250, 112}, {504, 232}
};
static unsigned ev_banner(unsigned picture) {
    if (picture != EV_BANNER + RUSH_STAGE) return picture;
    const RushFoe *f = rush.battle.what == EV_LEADER ? rush_foe(rush.battle.foe_row[0]) : NULL;
    for (unsigned i = 0; f && ps_leaders(&rush.battle) < 2 && i < sizeof ev_banners / sizeof *ev_banners; ++i) if (rv_u16(f->row + 2) == ev_banners[i][0]) return EV_BANNER + ev_banners[i][1];
    return EV_BANNER + EV_ANY_LEADER;
}
static void *rush_next_banner;
static unsigned rush_banner(unsigned picture, unsigned variant) { return ((unsigned (*)(unsigned, unsigned))rush_next_banner)(ev_banner(picture), variant); }

/* ---- "FIGHT!" ---- */
/* The name of the place, shown when the formation is done, has arrived from the disk: in our battles FIGHT! takes its place before the game makes a
 * picture of it (rush_live.h). Same size, same format; if anything about it is unusual, the game's stays. */
static void *rush_next_place;
static int ev_fight(uint8_t *btx) {
    enum { ROW = FG_W * 4 };
    if (!rush.phase || re_u16(mm_base + RUSH_STAGE_NOW) != RUSH_STAGE || rush_live != 1 || !rush_data.fight) return 0;
    if (!btx || !mm_readable(btx, 80 + FG_W * FG_H) || re_u32(btx) != 0x00787462 || re_u32(btx + 8) != (FG_W | FG_H << 16) || btx[16] != 13 || re_u32(btx + 24) != 80) return 0;
    uint8_t *to = btx + 80;
    for (unsigned i = 0; i < FG_W * FG_H; i += 16) { memset(to + i, 0, 16); to[i] = 64; }        /* nothing: mode 6, every end and every step 0 */
    for (unsigned j = 0; j < FG_ROWS; ++j) memcpy(to + (FG_TOP + j) * ROW + FG_LEFT * 16, rush_data.fight + j * FG_COLS * 16, FG_COLS * 16);
    return 1;
}
static uintptr_t rush_place(uint8_t *texture, uint8_t *btx, uintptr_t zero) {
    if (ev_fight(btx)) rush_log("Rush: FIGHT! instead of the name of the place.");
    return ((uintptr_t (*)(uint8_t *, uint8_t *, uintptr_t))rush_next_place)(texture, btx, zero);
}

/* ---- the leader on the card ---- */
static void ev_title(const RushFoe *f, wchar_t to[24]) {
    const uint8_t *r = f->row;
    const char *name = ev_name(rv_u16(r));
    to[0] = 0;
    if (name) rl_plain(to, 24, name);
    if (!to[0]) { wcsncpy(to, r[6] < rush_data.n_classes && rush_data.names[r[6]].one[0] ? rush_data.names[r[6]].one : L"?", 23); to[23] = 0; }
}
/* The name, the game's own, for the three cards. Under rush_lock, with every step. */
static void ev_faces(void) {
    const uint8_t left = (uint8_t)pe_rolls();
    if (left != rush.ui.rolls) { rush.ui.rolls = left; ++rush.ui.version; }
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        const RushCard *c = rush.ui.card + i;
        for (unsigned k = 0; k < RUSH_GOALS; ++k) {
            const uint8_t coins = (uint8_t)(c->foes && c->prize[k] < rush_data.n_prizes ? rush_coins(c, rush.won, rush_data.prizes + c->prize[k]) : 0);
            if (coins != rush.ui.coins[i][k]) { rush.ui.coins[i][k] = coins; ++rush.ui.version; }
        }
        const RushFoe *f = ev_leads(c) ? rush_foe(c->foe_row[0]) : NULL;
        uint32_t is = 0;
        for (unsigned j = 0; f && j < c->foes; ++j) if (rush_leads(c, j)) is = is * 0x10001u + c->foe_row[j] + 1u;
        if (is == ev_led[i] && !rush.ui.lead[i][0] == !is) continue;
        ev_led[i] = is;
        rush.ui.lead[i][0] = rush.ui.led[i][0][0] = rush.ui.led[i][1][0] = 0;
        ++rush.ui.version;
        if (!f) continue;
        ev_title(f, rush.ui.lead[i]);
        for (unsigned j = 1, n = 0; j < c->foes && n < 2; ++j) if (rush_leads(c, j)) ev_title(rush_foe(c->foe_row[j]), rush.ui.led[i][n++]);
    }
}
#endif
