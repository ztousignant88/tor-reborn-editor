/* Challenges of the Palace that change more than what a side can do: who the enemies are, where the battle is fought, what
 * happens to the prize meanwhile. The three battles on offer are changed on their cards, so the player sees it; no dice
 * of the run are used up, so after a load the same three lie there. Part of rush_hall.h; game thread. */
#ifndef RUSH_FIELD_H
#define RUSH_FIELD_H
enum { FD_PIECES = 8, FD_NEAR = 3, FD_ORBS = 4, FD_SONGS = 7, FD_SONG = 1407, FD_SONG_EFFECT = 257, FD_SING = 62, FD_ORB = 1088, FD_ORB_KINDS = 9,
       FD_MARK_SINGER = 1460, FD_QUICK = 23, FD_LIST = 256, FD_FUSILIER = 13, FD_FUSILS = 26 };
static const struct { uint8_t feat, n, job[10]; } fd_army[] = {
    {RX_GOLEMS, 4, {36, 37, 38, 39}}, {RX_BEASTS, 4, {40, 41, 42, 43}}, {RX_DRAGONS, 9, {27, 28, 29, 30, 31, 32, 33, 34, 35}},
    {RX_TEMPLARS, 9, {81, 82, 83, 84, 85, 86, 87, 88, 89}},
    /* These carry weapons, breathe, throw or swim: soldiers who can. */
    {RX_SMITH, 10, {1, 2, 5, 6, 7, 8, 10, 12, 19, 20}}, {RX_BREATH, 10, {1, 3, 4, 5, 6, 7, 8, 12, 14, 19}}, {RX_LOBBER, 8, {1, 2, 4, 5, 6, 8, 12, 14}}, {RX_DROWNED, 6, {1, 2, 5, 6, 7, 8}},
    {RX_PAIRED, 9, {1, 5, 6, 7, 8, 9, 10, 11, 12}}, {RX_ARCHERS, 2, {2, 13}}};
static int fd_one_kind(const RushDare *d) { return d->feat >= RX_PUMPKINS && d->feat <= RX_TEMPLARS; }
static int fd_enlists(const RushDare *d) { for (unsigned a = 0; a < sizeof fd_army / sizeof *fd_army; ++a) if (fd_army[a].feat == d->feat) return 1; return d->feat == RX_PUMPKINS; }
static int fd_moves(const RushDare *d) { return d->feat == RX_STEEP || d->feat == RX_RING || d->feat == RX_CLIFFS || d->feat == RX_CHASM || d->feat == RX_DROWNED || d->feat == RX_STORM; }
/* Does it change the battles on offer? */
static int fd_changes(const RushDare *d) {
    return d && (fd_enlists(d) || fd_moves(d) || d->feat == RX_GENERAL || d->feat == RX_KIN || d->feat == RX_SHADOW || d->feat == RX_CHAMPION || d->feat == RX_MIRROR || d->feat == RX_GONE || le_changes(d));
}
/* Nobody else walks into these: rivals would break the rule or the prize. */
static int fd_alone(const RushDare *d) { return d->rank == RD_NIGHTMARE || d->feat == RX_STRANGERS || d->feat == RX_SLEEPER || fd_enlists(d) || d->feat == RX_RING || d->feat == RX_KIN || d->feat == RX_CHASM || d->feat == RX_ONE_EACH; }
static unsigned fd_soldiers(void) { unsigned n = 0; for (unsigned i = 0; i < RUSH_PLACES; ++i) n += mm_base[RUSH_ARMY + i * RUSH_SOLDIER] != 0; return n; }
static unsigned fd_rivals(void) { unsigned n = 0; for (unsigned i = 0; rr.on && rv_live && i < RV_CAST; ++i) n += rv_cast.cast[i].id != 0; return n; }
/* An army of something, a general or a ring needs more than one or two of them. */
static int fd_possible(const RushDare *d) {
    if ((d->feat == RX_GRUDGE || d->feat == RX_GRUDGES || d->feat == RX_GONE) && !op.set[OP_RIVALS]) return 0;
    if (d->feat == RX_GRUDGE) return fd_rivals() >= 1 && rush.won >= RUSH_CALM;
    if (d->feat == RX_GRUDGES) return fd_rivals() >= 2 && rush.won >= RUSH_CALM && fd_soldiers() >= 4;
    if (d->feat == RX_GONE) return rr.on && fd_rivals() + fk_dead() >= 3 && rush.won >= RUSH_CALM && fd_soldiers() >= 4;
    if (d->feat == RX_CHASM && !(lt_ready && lift_enabled)) return 0;            /* the player's own choice (rush_options.h) */
    if (d->feat == RX_CARDS && re_cards_off) return 0;
    if (!le_possible(d)) return 0;
    /* Damage that jumps to a friend, a guard for each other: nothing without a second enemy. Four soldiers never meet one alone (pe_slots). */
    static const uint8_t bands[] = {20, 44, 51, 57, 74};
    if (memchr(bands, d->number, sizeof bands)) return fd_soldiers() >= 4;
    static const uint8_t many[] = {RX_GENERAL, RX_RING, RX_BELL, RX_CHASM, RX_KIN, RX_CHAMPION, RX_BARELY, RX_MIRROR, RX_SHADOW, RX_HEIRS, RX_LEGENDS, RX_HUNTER, RX_UNDEAD};
    return !(fd_enlists(d) || memchr(many, d->feat, sizeof many)) || fd_soldiers() >= 3;
}

/* ---- the battles on offer ---- */
static unsigned fd_pumpkin(int sings) {
    unsigned n = 0, pick = 0xffff;
    for (unsigned i = 0; i < rush_data.n_pool; ++i)
        if (rush_data.pool[i].kind == 3 && (rush_data.pool[i].job == FD_SING) == (sings != 0) && !rush_random(++n)) pick = rush_data.n_foes + i;
    return pick;
}
static unsigned fd_soldier(const RushDare *d, unsigned level, const uint8_t kind[4], unsigned kinds, unsigned i) {
    if (d->feat == RX_PUMPKINS) return fd_pumpkin(!(i & 1));
    const unsigned row = rush_foe_row(kind[i < kinds ? i : rush_random(kinds)], level), later = rush_foe_later(row, level);
    if (d->feat == RX_ARCHERS && later < rush_data.n_foes && !strchr("\2\15\160\173", rush_data.foes[later].job)) return row;      /* their better classes, but only those that shoot */
    return later;
}
static void fd_enlist(const RushDare *d, RushCard *card, unsigned level) {
    uint8_t kind[4] = {0};
    unsigned kinds = 0, a = 0;
    while (a < sizeof fd_army / sizeof *fd_army && fd_army[a].feat != d->feat) ++a;
    for (unsigned attempt = 0; a < sizeof fd_army / sizeof *fd_army && kinds < 4 && attempt < 40; ++attempt) {
        const uint8_t job = fd_army[a].job[rush_random(fd_army[a].n)];
        if (job == FD_FUSILIER && level < FD_FUSILS) continue;                 /* there are no guns to be had yet: they would come with a sword */
        if (!memchr(kind, job, kinds) && rush_foe_row(job, level) != 0xffff) kind[kinds++] = job;
    }
    if (!kinds && d->feat != RX_PUMPKINS) return;
    /* Giants are worth more than one soldier each, but there are never fewer of them than of ours. */
    if ((d->feat == RX_GOLEMS || d->feat == RX_DRAGONS) && card->foes > card->bring) card->foes = max(card->bring, (uint16_t)((card->foes * 3u + 2) / 4));
    for (unsigned i = 0; i < card->foes; ++i) {
        if (ps_on() && ps_boss(card->foe_row[i])) continue;                       /* the bosses of these battles lead them */
        const unsigned row = fd_soldier(d, level, kind, kinds, i);
        if (row != 0xffff && rush_foe(row)) card->foe_row[i] = (uint16_t)row;
    }
}
/* Another battlefield: steep, but everybody can be reached with steps of one; one with places on all sides of us, with water, a chasm, cliffs, or
 * under the sky. */
static int fd_start_fits(const RushDare *d, const RushMap *m, const RushStart *s, unsigned size, unsigned bring) {
    if (s->size == size && d->feat != RX_STRANGERS && !((s->afar | s->close) >> bring & 1)) return 0;
    switch (d->feat) {
    case RX_RING: return s->size == size + 3;
    case RX_STRANGERS: return s->size == 1;
    case RX_DROWNED: return s->size == size + 6;
    case RX_CLIFFS: return s->size == size && s->pad & RUSH_BRINK;
    case RX_CHASM: return s->size == size && s->pad & RUSH_CHASM;
    case RX_STORM: return s->size == size && m->open & RUSH_OPEN;
    default: return s->size == size && s->pad & RUSH_LOW;
    }
}
static void fd_move(const RushDare *d, RushCard *card, const RushCard *others, unsigned n_others) {
    const unsigned size = rush_data.starts[card->start].size % 3;
    uint16_t map[FD_LIST];
    unsigned n = 0;
    for (unsigned i = 0; i < rush_data.n_maps && n < FD_LIST; ++i) {
        const RushMap *m = rush_data.maps + i;
        int fits = 0;
        for (unsigned k = 0; k < m->starts && !fits; ++k) fits = fd_start_fits(d, m, rush_data.starts + m->first + k, size, card->bring);
        for (unsigned k = 0; k < n_others; ++k) fits &= others[k].map != i && wcscmp(rush_data.maps[others[k].map].name, m->name);
        if (fits) map[n++] = (uint16_t)i;
    }
    if (!n) return;
    if (d->feat == RX_STEEP) {                                /* the steepest of them, a dozen or so */
        for (unsigned i = 0; i < n; ++i) for (unsigned j = i + 1; j < n; ++j) if (rush_data.maps[map[j]].pad > rush_data.maps[map[i]].pad) { const uint16_t t = map[i]; map[i] = map[j]; map[j] = t; }
        n = min(n, 14u);
    }
    card->map = map[rush_random(n)];
    const RushMap *m = rush_data.maps + card->map;
    unsigned starts = 0;
    for (unsigned k = 0; k < m->starts; ++k) if (fd_start_fits(d, m, rush_data.starts + m->first + k, size, card->bring) && !rush_random(++starts)) card->start = (uint16_t)(m->first + k);
    const RushStart *s = rush_data.starts + card->start;
    card->foes = (uint16_t)min((unsigned)card->foes, (unsigned)s->tiles);
    for (unsigned i = 0; i < card->foes; ++i) { card->foe_tile[i][0] = s->tile[i][0]; card->foe_tile[i][1] = s->tile[i][1]; }
    card->how = TR_CLUMP;      /* a ring's tiles go round, so any number is spread */
}
/* The general is the first on the enemies' list, in the better class of one of them, and stands as far back as there is a place. */
static void fd_general(RushCard *card, unsigned level) {
    const RushStart *s = rush_data.starts + card->start;
    unsigned who = 0, far_ = 0, best = 0;
    while (who < card->foes && !(card->foe_row[who] < rush_data.n_foes && rush_data.foes[card->foe_row[who]].later && rush_data.foes[card->foe_row[who]].job < 27)) ++who;
    const unsigned job = who < card->foes ? rush_data.foes[card->foe_row[who]].later : 0, row = job ? rush_foe_row(job, level) : 0xffff;
    if (who == card->foes) who = 0;
    const uint16_t first = card->foe_row[0];
    card->foe_row[0] = row != 0xffff ? (uint16_t)row : card->foe_row[who];
    if (who) card->foe_row[who] = first;
    for (unsigned i = 0; i < card->foes; ++i) {
        const unsigned d = (unsigned)abs(card->foe_tile[i][0] - s->x) + (unsigned)abs(card->foe_tile[i][1] - s->y);
        if (d > best) { best = d; far_ = i; }
    }
    uint8_t t[2];
    memcpy(t, card->foe_tile[0], 2); memcpy(card->foe_tile[0], card->foe_tile[far_], 2); memcpy(card->foe_tile[far_], t, 2);
}
/* Exactly three against one: a battle that had fewer gets somebody more of the same. */
static void fd_three(RushCard *card) {
    const RushStart *s = rush_data.starts + card->start;
    pe_grow(card, 3);
    for (unsigned k = 0; card->foes && card->foes < 3 && k < s->tiles; ++k) {
        int taken = 0;
        for (unsigned j = 0; j < card->foes; ++j) taken |= !memcmp(card->foe_tile[j], s->tile[k], 2);
        if (taken) continue;
        card->foe_row[card->foes] = card->foe_row[0];
        memcpy(card->foe_tile[card->foes++], s->tile[k], 2);
    }
}
static void ev_drop(RushCard *card);
static int ev_reseat(RushCard *card, unsigned attempt);
/* Try the original layout and nearby flanks first. If they cannot
 * accommodate the party, try other legal starts on this same map. */
static void fd_seats(RushCard *card) {
    const unsigned need = min(fd_rivals(), (unsigned)RV_PARTY);
    if (!need || card->map >= rush_data.n_maps || card->start >= rush_data.n_starts) return;
    if (!rush_data.rival_spots) return;
    const unsigned width = rv_rules.secondCompanion ? 3u : 2u;
    const unsigned target = 3 * need + width - 1;
    unsigned best = rr_space(card, NULL, 0, need, width);
    if (best >= target) return;
    const RushMap *map = rush_data.maps + card->map;
    const RushCard original = *card;
    for (unsigned pass = 0; pass <= map->starts && best < target; ++pass) {
        const unsigned at = pass ? map->first + pass - 1u : original.start;
        const RushStart *start = rush_data.starts + at;
        if ((pass && at == original.start) || !((start->afar | start->close) >> card->bring & 1) ||
            !rush_data.rival_spots[at].n[RA_OPEN]) continue;
        for (unsigned t = 0; t < (pass ? 12u : 16u) && best < target; ++t) {
            RushCard trial = original;
            trial.start = (uint16_t)at;
            if (!ev_reseat(&trial, t)) continue;
            unsigned room = rr_space(&trial, NULL, 0, need, width);
            if (room > best) { *card = trial; best = room; }
        }
    }
}
/* Lays the sworn challenge over the three battles. */
static void fd_fit(RushCard *card, unsigned level) {
    const RushDare *d = rush_dare(pd.sworn);
    const RushRecord *run = rush_run();
    if (!run || !fd_changes(d)) return;
    const uint32_t keep = rush.seed;
    rush.seed = (run->seed ^ d->number * 0x5bd1e995u) * 0x9e3779b9u;
    if (!rush.seed) rush.seed = d->number;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        if (d->feat == RX_GONE) { fd_seats(card + i); continue; }
        ev_drop(card + i);                                   /* a challenge that says who is there comes first */
        if (fd_moves(d) && !(d->feat == RX_STORM && rush_data.maps[card[i].map].open & RUSH_OPEN)) fd_move(d, card + i, card, d->feat == RX_STORM ? RUSH_CARDS : i);     /* in a storm the others may stay where they are */
        if (fd_enlists(d)) fd_enlist(d, card + i, level);
        if (d->feat == RX_STEEP || fd_enlists(d) || (d->feat == RX_STORM && card[i].how == TR_CLUMP)) pe_again(card + i, d->feat == RX_STEEP);
        if (d->feat == RX_GENERAL) fd_general(card + i, level);
        else if (d->feat == RX_KIN || d->feat == RX_SHADOW) fk_twins(card + i, d->feat == RX_SHADOW);
        else if (d->feat == RX_CHAMPION) { card[i].bring = 1; card[i].foes = min(card[i].foes, (uint16_t)3); fd_three(card + i); }
        else if (d->feat == RX_MIRROR) fk_mirror(card + i);
        else if (le_changes(d)) le_fit(d, card + i, card, RUSH_CARDS);          /* the later ones may stay where they are: not onto them either */
        if (d->feat != RX_KIN && d->feat != RX_SHADOW && d->feat != RX_MIRROR) pe_once(card + i, level);
        rush_log("Rush: battle card %u under challenge %u: map %u, start %u, %u enemies, the first of class %u.", i + 1, d->number, rush_data.maps[card[i].map].id, card[i].start, card[i].foes,
                 rush_foe(card[i].foe_row[0]) ? rush_foe(card[i].foe_row[0])->job : 0);
    }
    rush.seed = keep;
}

/* ---- on the way into the battle ---- */
/* Protect bosses, reserves and the third side. Keep the first soldier
 * unless a plain battle needs that last ordinary row for a fallen rival.
 * Grave order is independent of the row, including any skipped boss. */
static unsigned fd_grave(const RushCard *card, unsigned i) {
    if (i >= card->foes || (!i && card->what != EV_NONE) || rush_leads(card,i) ||
        ((card->what == EV_WAVES || card->what == EV_THREE) && i >= ev_half(card))) return 0;
    unsigned ordinal = 0;
    for (unsigned k = 1; k <= (i ? i : card->foes-1u); ++k) {
        const RushFoe *f = rush_foe(card->foe_row[k]);
        if (rush_leads(card,k) || !f || f->job == RUSH_OGRE) {
            if (k == i) return 0;
        } else ++ordinal;
    }
    if (!i) {
        const RushFoe *front = rush_foe(card->foe_row[0]);
        if (!front || front->job == RUSH_OGRE || front->least) return 0;
        ++ordinal;
    }
    return ordinal;
}
/* Recheck after the player chooses deployment slots, before any rows are
 * dressed. The same grave, name and trait handling serves both passes. */
static void fd_reunion(const uint8_t (*party)[2], unsigned come) {
    if (!pf.on || pf.on->feat != RX_GONE) return;
    const unsigned room = party ? rr_heads(&rush.battle, party, come) : rr_room();
    const unsigned live = min(fd_rivals(), room);
    const unsigned want = min(RV_PARTY - live, fk_dead());
    pf.raise = 0;
    for (unsigned i = 1; i < rush.battle.foes && pf.raise < want; ++i)
        if (fd_grave(&rush.battle, i)) ++pf.raise;
    if (pf.raise < want && fd_grave(&rush.battle,0)) ++pf.raise;
    if (!rr.on) return;
    rv_rules.extras = RV_PARTY - pf.raise;
    rv_rules.returnChance = rv_rules.extras ? 100 : 0;
    rv_rules.doubleChance = rv_rules.extras > 1 ? 100 : 0;
    rv_rules.thirdChance = rv_rules.extras > 2 ? 100 : 0;
}
static unsigned fd_orb_of(const RushCard *card, unsigned i) { return FD_ORB + (card->map * 5u + card->start + i % FD_ORBS * 2u) % FD_ORB_KINDS; }
/* One enemy's row, after it was dressed. */
static void fd_dress(uint8_t *row, uint8_t *pair, unsigned i, const RushCard *card, unsigned level) {
    const RushDare *d = pf.on;
    if (!d || i >= RUSH_FOES || row[6] == RUSH_OGRE) return;                      /* the ogre stays as he is, see rush_dress */
    if (d->feat == RX_SMITH) pf.arms[i] = (uint16_t)fk_forge(row, level);
    else if (d->feat == RX_PAIRED) fk_pair(row, level);
    else if (d->feat == RX_BREATH) fk_skills(row, (const uint16_t[]){FK_BREATH}, 1);
    else if (d->feat == RX_DROWNED) { row[0x1e] = 1; fk_skills(row, (const uint16_t[]){fk_water[i % FK_WATER], fk_water[(i + 1) % FK_WATER]}, 2); }      /* dead long since, and at home in the water */
    else if (d->feat == RX_LOBBER) {
        uint16_t bag[4];
        fk_skills(row, (const uint16_t[]){(uint16_t)rv_lobber_rank(level)}, 1);
        if (fk_bag(bag, i, level, row[0x98])) { memset(row + RD_BAG, 0, 16); for (unsigned k = 0; k < 4; ++k) memcpy(row + RD_BAG + 4 * k, bag + k, 2); }
    } else if (d->feat == RX_SHADOW && i & 1) { fk_double(row, pair); fk_shade(row, pair); strcpy(pf.called[i], "Shadow"); }
    else if (d->feat == RX_UNDEAD) row[0x1e] = 1;
    else if (d->feat == RX_DEAD) le_raise(row, pair, i, level, i);
    else if (d->feat == RX_GONE && pf.raise) {
        const unsigned grave = fd_grave(card, i);
        if (grave && grave <= pf.raise) fk_raise(row, pair, i, level, grave);
    }
    if (d->feat == RX_ORBS || d->feat == RX_ONE_EACH) {
        const uint16_t orb = (uint16_t)fd_orb_of(card, i);
        memset(row + RD_BAG, 0, 16);
        memcpy(row + RD_BAG, &orb, 2);
    } else if (d->feat == RX_PUMPKINS && row[6] == FD_SING) {                    /* three of the seven songs, others for everybody */
        for (unsigned k = 0; k < 4; ++k) { const uint16_t song = k < 3 ? (uint16_t)(FD_SONG_EFFECT + (i / 2 * 3 + k) % FD_SONGS) : 0; memcpy(row + RD_ARCANA + 2 * k, &song, 2); }
        row[0x1b] = 0;                                                         /* do not pick, take these */
    }
}
static int fd_copies(void) { return pf.on && pf.on->feat == RX_MIRROR; }
/* Restart Battle keeps the card. Reset only its clock, without dealing traits or lending equipment again. */
static void fd_countdown(const RushDare *d, int restart) {
    const unsigned start = d->feat == RX_MELT ? FD_PIECES : d->feat == RX_GATE ? LE_ROUNDS : d->feat == RX_SLEEPER ? LE_NIGHT : 0;
    if (restart && !start) return;
    pf.pieces = start;
    pf.turns = pf.last = 0;
    if (restart) {
        AcquireSRWLockExclusive(&rush_lock);
        if (rush.ui.hall.tell == d->number) rush.ui.hall.tell = 0;
        ReleaseSRWLockExclusive(&rush_lock);
    }
}
static void fd_begin(const RushDare *d) {
    fd_countdown(d, 0);
    pf.orbs = pf.came_n = pf.general = 0;
    pf.near_ = 0;
    memset(pf.orb, 0, sizeof pf.orb);
    memset(pf.came, 0, sizeof pf.came);
    memset(&pf.lends, 0, offsetof(__typeof__(pf), changed) - offsetof(__typeof__(pf), lends));
    if (d->feat == RX_TRADE) { pf.lends = 1; pf.side[0][0] = pd.trade[0]; pf.side[1][0] = pd.trade[1]; }
    if (d->feat == RX_HEIRS || d->feat == RX_LEGENDS) { pf.lends = 1; pl_deal(d->feat == RX_LEGENDS ? 3 : 0, rush.battle.foes); }
    if (d->feat == RX_MIRROR || d->feat == RX_GONE || d->feat == RX_DEAD || d->feat == RX_STRANGERS) pf.lends = 1;
    if (d->feat == RX_GONE) fd_reunion(NULL, 0);
    if (d->feat == RX_ONE_EACH) lo_lend(&rush.battle);
    if (!rr.on) return;
    if (d->feat == RX_GRUDGE || d->feat == RX_GRUDGES) {
        rv_rules.story = rv_rules.scaled = rv_rules.random = rv_rules.returnChance = rv_rules.companion = 100;
        rv_rules.rest = rv_rules.gap = rv_rules.thirdChance = rv_solo = 0;
        rv_rules.extras = d->feat == RX_GRUDGE ? 1 : 2;
        rv_rules.doubleChance = d->feat == RX_GRUDGE ? 0 : 100;
    } else if (d->feat == RX_GONE) {
        rv_rules.story = rv_rules.scaled = rv_rules.random = rv_rules.companion = 100;
        rv_rules.rest = rv_rules.gap = rv_solo = 0;
    } else if (fd_alone(d)) rv_rules.extras = rv_rules.returnChance = 0;
}

/* ---- while it is fought ---- */
static int fd_enemy(const uint8_t *u) { return u[0x10] && rv_u16(u + 0x148) && u[VS_CHARACTER + 0x50] == 2 && u[VS_CHARACTER + 8] == 2; }
static unsigned fd_bag_orb(const uint8_t *u) {
    for (unsigned k = 0; k < 4; ++k) { const unsigned id = rv_u16(u + VS_CHARACTER + 0x104 + 2 * k); if (id >= FD_ORB && id < FD_ORB + FD_ORB_KINDS) return id; }
    return 0;
}
/* When a few words may show: the banner of the challenge would lie over them, so they wait until it is gone. */
static uint64_t fd_when(void) {
    const uint64_t now = rush_ms(), free_ = rush.ui.hall.banner_at + PB_END;
    return rush.ui.hall.banner && now < free_ ? free_ : now;
}
/* A few words in the corner: the prize has changed. */
static void fd_tell(unsigned left) {
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.hall.tell = pf.on->number;
    rush.ui.hall.tell_left = left;
    rush.ui.hall.tell_line[0] = 0;
    rush.ui.hall.tell_at = fd_when();
    ReleaseSRWLockExclusive(&rush_lock);
}
static void fd_turn(uint8_t *pool, const RushDare *d, int first) {
    const unsigned n = min(battle_capacity_unit_count(), 256u);
    if (d->feat == RX_GENERAL) {
        /* The general is the first of the enemies' list. Whoever stands close when a turn begins is under command. */
        const uint8_t *g = NULL;
        uint64_t near_ = 0;
        for (unsigned i = 0; i < n && !g; ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; if (u[VS_UNIT_SLOT] == i && fd_enemy(u) && !u[VS_CHARACTER + 9]) g = u; }
        if (pf.general && !g) rush_log("Rush: the general has fallen.");
        pf.general = g != NULL;
        for (unsigned i = 0; g && i < n; ++i) {
            const uint8_t *u = pool + i * VS_UNIT_STRIDE;
            if (u[VS_UNIT_SLOT] == i && fd_enemy(u) && u[VS_CHARACTER + 9] < 64 && rv_distance(rv_u32(u + 0x14), rv_u32(g + 0x14)) <= FD_NEAR) near_ |= 1ull << u[VS_CHARACTER + 9];
        }
        pf.near_ = near_;
        for (unsigned i = 0; g && i < n; ++i) { uint8_t *u = pool + i * VS_UNIT_STRIDE; if (u[VS_UNIT_SLOT] == i && fd_enemy(u) && pd_dare(u + VS_CHARACTER)) rv_apply_mark(u, FD_QUICK); }
    } else if (d->feat == RX_ORBS || d->feat == RX_ONE_EACH) {
        unsigned thrown = 0;
        for (unsigned i = 0; i < n; ++i) {
            const uint8_t *u = pool + i * VS_UNIT_STRIDE;
            if (u[VS_UNIT_SLOT] != i || !fd_enemy(u)) continue;
            const unsigned id = fd_bag_orb(u);
            if (first && id && !pf.orb[i]) { pf.orb[i] = (uint16_t)id; ++pf.orbs; }
            else if (pf.orb[i] && !id) { pf.orb[i] = 0; --pf.orbs; ++thrown; }
        }
        if (thrown && !first && d->feat == RX_ORBS) { rush_log("Rush: an orb was thrown, %u are left.", pf.orbs); fd_tell(pf.orbs); }
    } else if ((d->feat == RX_GRUDGE || d->feat == RX_GRUDGES || d->feat == RX_GONE) && rv_live && rv_pending.arrived && !rv_pending.settled) {
        for (unsigned i = 0; i < rv_pending.count; ++i) {
            const uint32_t id = rv_pending.members[i].who.id;
            unsigned k = 0;
            while (k < pf.came_n && pf.came[k] != id) ++k;
            if (id && k == pf.came_n && pf.came_n < RV_PARTY) pf.came[pf.came_n++] = id;
        }
    }
}
/* The unit whose turn it is. The prize melts with every round of ours: one turn for each of us who stands. */
static void fd_picked(const uint8_t *battle, const uint8_t *u) {
    const unsigned feat = pf.on ? pf.on->feat : RX_NONE;
    if ((feat != RX_MELT && feat != RX_GATE && (feat != RX_SLEEPER || pf.dragon != 1)) || !u || u[VS_CHARACTER + 0x50] != 1 || pf.pieces <= (feat == RX_MELT)) return;
    const unsigned turn = (u[VS_UNIT_SLOT] + 1u) << 8 | u[0x1df];                /* asked twice about the same turn it counts once */
    if (turn == pf.last) return;
    pf.last = turn;
    const uint8_t *pool = rv_units((uint8_t *)(uintptr_t)battle);
    unsigned ours = 0;
    for (unsigned i = 0; pool && i < min(battle_capacity_unit_count(), 256u); ++i) {
        const uint8_t *o = pool + i * VS_UNIT_STRIDE;
        ours += o[VS_UNIT_SLOT] == i && o[0x10] && rv_u16(o + 0x148) && o[VS_CHARACTER + 0x50] == 1;
    }
    if (++pf.turns < max(ours, 1u)) return;
    pf.turns = 0;
    --pf.pieces;
    rush_log(feat == RX_MELT ? "Rush: the prize melts, %u pieces are left." : "Rush: %u rounds are left.", pf.pieces);
    if (feat != RX_SLEEPER || (pf.pieces && pf.pieces < 4)) fd_tell(pf.pieces);
}
/* How many units show that the challenge is really in place; for one that no unit shows: 1. */
static unsigned fd_holds(const uint8_t *pool, const RushDare *d, unsigned holds) {
    unsigned kin = 0;
    if (fd_one_kind(d)) {
        for (unsigned i = 0; i < min(battle_capacity_unit_count(), 256u); ++i) {
            const uint8_t *u = pool + i * VS_UNIT_STRIDE;
            if (u[VS_UNIT_SLOT] != i || !fd_enemy(u) || u[VS_CHARACTER + 9] >= rush.battle.foes) continue;
            const RushFoe *f = rush_foe(rush.battle.foe_row[u[VS_CHARACTER + 9]]);
            kin += f && f->job == u[VS_CHARACTER + 0x49];
        }
        return d->skill[0] ? min(kin, holds) : kin;
    }
    if (d->feat == RX_GENERAL) return pf.general ? holds : 0;
    if (d->feat == RX_ORBS) return pf.orbs;
    if (d->feat == RX_GRUDGE || d->feat == RX_GRUDGES) return rr.on && rv_live && !rv_pending.settled ? rv_pending.count : 0;
    return holds;
}

/* ---- the prize ---- */
static const RvPerson *fd_person(const RvPerson *cast, uint32_t id) { for (unsigned i = 0; i < RV_CAST; ++i) if (cast[i].id == id) return cast + i; return NULL; }
static int fd_escaped(uint32_t id) {
    const RvPerson *p = fd_person(rv_cast.cast, id);
    return p && (!p->last_fate || p->last_fate == RV_WITHDREW || p->last_fate == RV_SHIFTED || p->last_fate == RV_FLED || p->last_fate == RV_PLUMED || p->last_fate == RV_VANISHED);
}
static void fd_goods(unsigned id, unsigned count) {
    for (unsigned k = 0; count && k < PD_GOODS; ++k)
        if (!pd.goods[k].item || pd.goods[k].item == id) { pd.goods[k].item = (uint16_t)id; pd.goods[k].count = (uint8_t)min(pd.goods[k].count + count, 99u); return; }
}
/* Up to three traits of the rivals who were felled in this battle. 0: they all got away. -1: nobody ever came, or had none we know. */
static int fd_spoils(uint8_t pick[3]) {
    uint8_t all[RV_PARTY * RV_SLOTS];
    unsigned n = 0, fell = 0;
    for (unsigned k = 0; k < pf.came_n; ++k) {
        if (fd_escaped(pf.came[k])) continue;
        ++fell;
        const RvPerson *p = fd_person(pf.cast, pf.came[k]);
        for (unsigned i = 0; p && i < rv_count(p); ++i) if (rush_trait(p->earned[i]) && !memchr(all, p->earned[i], n)) all[n++] = p->earned[i];
    }
    if (pf.came_n && !fell) return 0;
    if (!n) return -1;
    for (unsigned k = 0; k < 3 && n; ++k) { const unsigned at = pd_roll(n); pick[k] = all[at]; all[at] = all[--n]; }
    return 1;
}
#endif
