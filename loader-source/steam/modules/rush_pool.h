/* Who comes out of the roll: 717 units in four tiers, 69 of them people with a name.
 * Also what the game's own lists must say while a run is played, so that former
 * bosses can fight, learn and change class like anybody else. All of it is in memory
 * only, put back when Rush is left; the list itself is in rush-mode.dat (numbers).
 * Game thread only. Part of rush_run.h. */
#ifndef RUSH_POOL_H
#define RUSH_POOL_H
/* ---- the game's lists during a run ---- */
enum { RR_SKILL,                              /* level at which a skill list has a skill: column list, row skill */
       RR_CLASS, RR_SPELL,                    /* a byte of a class; level at which a spell list has a spell */
       RR_LESS,                               /* the eight main stats of a character, each so much lower */
       RR_LIKE,                               /* skill list `column` begins as a copy of `value` */
       RR_SHEET,                              /* a byte of a character: +0x38, which classes are open */
       RR_SET, RR_MAY,                        /* set `column` may be whatever set `row` may be; and also class `row` */
       RR_GEAR };                             /* gear list `column` also holds what list `value` holds, of kind `row` (0: everything) */
enum { RR_TABLES = 5, RR_ROOM = 6000 };
_Static_assert(RR_SHEET == RUSH_SHEETS, "rush_live.h knows this one too");
static struct {
    const uint8_t *table[RR_TABLES];
    struct { uint8_t *at, table, old, now; } was[RR_ROOM];
    unsigned n;
    int on, full, told, quiet;
    uint16_t icons[256];                      /* of the Special Class Change mod, while a run has its own */
    uint8_t crew[20];                         /* the leaders who had joined when the lists were made */
} rush_lists;
static const struct { unsigned at, wide; } rr_where[RR_TABLES] = {{0xd682f8, 0x50}, {0xd68338, 0xa5}, {0xd68350, 32}, {0xd68340, 0x39}, {0xd68308, 0x61}};
static const uint8_t rr_table[] = {0, 1, 2, 3, 0, 3, 1, 1, 4};

static void rr_put(unsigned table, const uint8_t *at, unsigned value) {
    if (*at == (uint8_t)value) return;
    if (rush_lists.n >= RR_ROOM) { rush_lists.full = 1; return; }
    uint8_t *to = (uint8_t *)at;
    rush_lists.was[rush_lists.n].at = to;
    rush_lists.was[rush_lists.n].table = (uint8_t)table;
    rush_lists.was[rush_lists.n].old = *to;
    rush_lists.was[rush_lists.n++].now = (uint8_t)value;
    *to = (uint8_t)value;
}
/* Puts back what is still as we left it. A table the game has read anew is not ours any more. */
static void rr_undo(void) {
    while (rush_lists.n) {
        const unsigned i = --rush_lists.n, t = rush_lists.was[i].table;
        if (rv_ptr(mm_base + rr_where[t].at) == rush_lists.table[t] && *rush_lists.was[i].at == rush_lists.was[i].now) *rush_lists.was[i].at = rush_lists.was[i].old;
    }
    if (rush_lists.quiet) {
        memcpy(mpm_icons, rush_lists.icons, sizeof mpm_icons);
        mpg_checked_classes = NULL;
        rush_lists.quiet = 0;
    }
    rush_lists.on = rush_lists.full = 0;
}
static int rr_writable(const uint8_t *p) {
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT && (m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) && !(m.Protect & PAGE_GUARD);
}
/* ---- who was met in this run ---- */
/* 32 bytes of the save that nothing in the game or in this loader uses: one bit for everybody with a name, one for each of
 * the eleven names of the pumpkinheads, one for each leader who joined after a battle. Older runs have zeros. */
enum { RUSH_MET = 0xd524c0, RUSH_MET_ROOM = 32 };
typedef struct { uint8_t met[RUSH_NAMED / 8]; uint16_t punkin; uint8_t crew[20]; } RushMet;
_Static_assert(sizeof(RushMet) <= RUSH_MET_ROOM, "people met");
static RushMet *rush_met(void) { return (RushMet *)(mm_base + RUSH_MET); }
static int rush_crewed(unsigned k) { return k < 160 && rush_met()->crew[k >> 3] >> (k & 7) & 1; }
/* 1: the lists are those of a run. Cheap when nothing is to do, so it is asked wherever a unit is made or read. */
static int rush_rules(int on) {
    if (rush_lists.on && on) {
        int same = !memcmp(rush_lists.crew, rush_met()->crew, sizeof rush_lists.crew);
        for (unsigned t = 0; t < RR_TABLES; ++t) same &= rv_ptr(mm_base + rr_where[t].at) == rush_lists.table[t];
        for (unsigned i = 0; same && i < rush_lists.n; ++i) same = *rush_lists.was[i].at == rush_lists.was[i].now;
        if (same) return 1;
    }
    if (rush_lists.on) {
        rr_undo();
        if (!on) rush_log("Rush: the game's lists are as they were.");
    }
    if (!on) return 0;
    /* The Special Class Change mod compares these lists with its own once, and must see them untouched. */
    if (mpg_installed) {
        const unsigned char *a, *b;
        mpg_live_tables(&a, &b);
        mpg_checked_valid = 0;                /* in a run the game's own lists count, with our changes, and our figures beside the classes */
        memcpy(rush_lists.icons, mpm_icons, sizeof mpm_icons);
        memset(mpm_icons, 0xff, sizeof mpm_icons);
        rush_lists.quiet = 1;
    }
    EsTable t[RR_TABLES];
    for (unsigned i = 0; i < RR_TABLES; ++i) {
        t[i] = es_table(rr_where[i].at, rr_where[i].wide);
        rush_lists.table[i] = rv_ptr(mm_base + rr_where[i].at);
        if (!t[i].rows || !rr_writable(t[i].rows) || !rr_writable(t[i].rows + (size_t)t[i].count * t[i].stride - 1)) { if (!rush_lists.told++) rush_log("Rush: list %u of the game cannot be changed.", i); return 0; }
    }
    for (unsigned i = 0; i < rush_data.n_rules; ++i) {
        const RushRule *r = rush_data.rules + i;
        if (r->table > RR_GEAR) continue;
        const unsigned k = rr_table[r->table];
        const uint8_t *row = t[k].rows + (size_t)r->row * t[k].stride;
        if (r->table != RR_LIKE && r->table != RR_SET && r->table != RR_GEAR && r->row >= t[k].count) continue;
        switch (r->table) {
        case RR_SKILL: case RR_CLASS: case RR_SPELL: case RR_SHEET: if (r->column < t[k].stride) rr_put(k, row + r->column, r->value); break;
        case RR_LESS: for (unsigned s = 0; s < 16; s += 2) rr_put(k, row + r->column + s, row[r->column + s] > r->value ? row[r->column + s] - r->value : 1u); break;
        case RR_LIKE: for (unsigned s = 0; s < t[k].count; ++s) rr_put(k, t[k].rows + (size_t)s * t[k].stride + r->column, t[k].rows[(size_t)s * t[k].stride + r->value]); break;
        case RR_GEAR:
            for (unsigned i = 1; i < t[k].count && r->column < 64 && r->value < 64; ++i) {
                const uint8_t *a = t[k].rows + (size_t)i * t[k].stride, *who = a + 0x58;
                if ((!r->row || a[2] == r->row) && who[r->value >> 3] >> (r->value & 7) & 1) rr_put(k, who + (r->column >> 3), who[r->column >> 3] | 1u << (r->column & 7));
            }
            break;
        case RR_SET: case RR_MAY:
            for (unsigned c = 0; c < t[k].count; ++c) {
                const uint8_t *may = t[k].rows + (size_t)c * t[k].stride + 0x88;
                if (r->table == RR_MAY ? c == r->row : may[r->row >> 3] >> (r->row & 7) & 1) rr_put(k, may + (r->column >> 3), may[r->column >> 3] | 1u << (r->column & 7));
            }
        }
    }
    /* Of a skill with several forms the game always takes the best one the class has the level for, whatever was learnt. The classes of a few
     * people have no levels there, and that is the last form from the start (Leonar's Phalanx IV at level 1, 26 December 2026). */
    for (unsigned i = 0; i < rush_data.n_late; ++i) {
        const RushLate *l = rush_data.late + i;
        const unsigned skills = rr_table[RR_SKILL], classes = rr_table[RR_CLASS];
        for (unsigned k = 0; k < rush_data.n_pool; ++k) {
            const RushWho *w = rush_data.pool + k;
            if (w->sheet != l->sheet || w->job >= t[classes].count || l->skill >= t[skills].count) continue;
            const unsigned at = 0x10 + t[classes].rows[(size_t)w->job * t[classes].stride + 0x53];
            if (at < 0x58) rr_put(skills, t[skills].rows + (size_t)l->skill * t[skills].stride + at, l->level);
            break;
        }
    }
    /* A leader fights with the stats the story gives them, and has those of the best recruits once they are ours. */
    memcpy(rush_lists.crew, rush_met()->crew, sizeof rush_lists.crew);
    for (unsigned i = 0; i < rush_data.n_leads; ++i) {
        const unsigned less = rush_data.yields[i].less, sheet = rush_data.crew_who[i].sheet;
        if (!less || !sheet || sheet >= t[3].count || !rush_crewed(i)) continue;
        for (unsigned s = 0; s < 16; s += 2) { const uint8_t *at = t[3].rows + (size_t)sheet * t[3].stride + 0x1e + s; rr_put(3, at, *at > less ? *at - less : 1u); }
    }
    rush_lists.on = 1;
    if (rush_lists.full) rush_log("Rush: too many changes for the game's lists.");
    rush_log("Rush: %u entries of the game's lists are those of a run.", rush_lists.n);
    return 1;
}

static int rush_was_met(unsigned number) { return number && rush_met()->met[(number - 1) >> 3] >> ((number - 1) & 7) & 1; }
static void rush_meet(unsigned number) { if (number) rush_met()->met[(number - 1) >> 3] |= (uint8_t)(1u << ((number - 1) & 7)); }
static const RushWho *rush_who(const RushFoe *f) {
    if (rush_data.crew && f >= rush_data.crew && f < rush_data.crew + rush_data.n_leads) return rush_data.crew_who + (f - rush_data.crew);
    return f >= rush_data.heroes && f < rush_data.heroes + rush_data.n_heroes ? rush_data.pool + (f - rush_data.heroes) : NULL;
}
/* Somebody who joins for sure, by the number a reward card has for them: 1 and up the roll's list, behind it the leaders, and behind
 * these the upgraded classes. They came later (option Upgraded Generics), so a number in an older save still means the same. */
static const RushFoe *rush_comer(unsigned number) {
    if (!number--) return NULL;
    if (number < rush_data.n_roll) return rush_data.heroes + number;
    number -= rush_data.n_roll;
    if (number < rush_data.n_leads) return rush_data.crew && rush_data.crew[number].actor && !rush_crewed(number) ? rush_data.crew + number : NULL;
    number += rush_data.n_roll - rush_data.n_leads;
    return number < rush_data.n_heroes && rush_data.heroes[number].actor ? rush_data.heroes + number : NULL;
}
/* The number of somebody from the pool, by their place in it. */
static unsigned rush_ticket(unsigned hero) {
    if (hero >= rush_data.n_heroes) return 0;
    return 1 + hero + (hero < rush_data.n_roll ? 0 : rush_data.n_leads);
}
/* The number of leader k, 0 if they do not join or belong to this run already. */
static unsigned rush_yield(unsigned k) {
    if (k >= rush_data.n_leads || !rush_data.leads[k].actor || rush_data.leads[k].pad || rush_data.leads[k].least) return 0;
    const RushYield *y = rush_data.yields + k;
    if (y->hero) return rush_data.heroes[y->hero - 1].actor && !rush_was_met(rush_data.pool[y->hero - 1].number) ? y->hero : 0;
    return rush_comer(1 + rush_data.n_roll + k) ? 1 + rush_data.n_roll + k : 0;
}
/* A run from before this list: whoever is in the army has been met. Two of them share sheet 3, so the class decides first. */
static void rush_meet_army(void) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER, *ch = soldier + 0x40;
        if (!soldier[0]) continue;
        const unsigned sheet = re_u16(ch);
        int known = 0, sure = 0;
        for (unsigned k = 0; k < rush_data.n_pool; ++k) {
            const RushWho *w = rush_data.pool + k;
            if (!w->number || w->sheet != sheet) continue;
            known |= rush_was_met(w->number);
            sure |= w->job == ch[0x49];
        }
        for (unsigned k = 0; k < rush_data.n_pool && !known; ++k) {
            const RushWho *w = rush_data.pool + k;
            if (w->number && w->sheet == sheet && (!sure || w->job == ch[0x49])) rush_meet(w->number);
        }
    }
}
/* One of the pumpkinheads' names that has not been in this run; when all have, they begin again. */
static unsigned rush_punkin(int song) {
    uint16_t *used = &rush_met()->punkin;
    unsigned n = 0, pick = 0;
    for (unsigned way = 0; way < 2 && !n; ++way) {
        if (way) *used = 0;
        for (unsigned i = 0; i < RUSH_PUNKINS; ++i)
            if (!(*used >> i & 1) && (song < 0 || song == (RUSH_PUNKIN + i == RUSH_SONG)) && !rush_spin(++n)) pick = RUSH_PUNKIN + i;
    }
    return pick;
}

/* ---- the roll ---- */
static unsigned rush_tier(void) { const unsigned d = rush_spin(100); return d < 10 ? 4 : d < 25 ? 3 : d < 50 ? 2 : 1; }
/* Nobody with a name comes twice. An ordinary soldier has a class that the game's own list opens to this race,
 * also when a mod has changed that list; big beasts, Templars and the people of the Palace have no such list. */
static int op_counts(unsigned row);
static int rush_may_come(unsigned i, const EsTable *jobs, const EsTable *sheets) {
    const RushWho *w = rush_data.pool + i;
    if (!rush_data.heroes[i].actor || rush_was_met(w->number) || (w->more && !op_counts(OP_MORE))) return 0;
    if (w->number || w->job >= 64) return 1;
    if (!jobs->rows || !sheets->rows || w->job >= jobs->count || w->sheet >= sheets->count) return 0;
    const unsigned set = sheets->rows[w->sheet * sheets->stride + 0x38];
    uint64_t may;
    memcpy(&may, jobs->rows + w->job * jobs->stride + 0x88, 8);
    return !set || (set < 64 && may >> set & 1);
}
/* Anybody of the list, to look at. */
static const RushFoe *rush_anybody(void) { return rush_data.heroes + rush_spin(op_counts(OP_MORE) ? rush_data.n_heroes : rush_data.n_roll); }
static const RushFoe *rush_pick(unsigned tier, int named) {
    const EsTable jobs = es_table(0xd68338, 0x90), sheets = es_table(0xd68340, 0x39);
    uint8_t share[32] = {0}, seen[256] = {0};
    unsigned n = 0, group = 0, job = 0, sum = 0, pick = rush_data.n_pool;
#define RUSH_EACH(i) for (unsigned i = 0; i < rush_data.n_pool; ++i) if (rush_data.pool[i].tier == tier && !rush_data.pool[i].number == !named && rush_may_come(i, &jobs, &sheets))
    if (named) RUSH_EACH(i) { if (!rush_spin(++n)) pick = i; }
    if (named) return n ? rush_data.heroes + pick : NULL;
    RUSH_EACH(i) share[rush_data.pool[i].group] = rush_data.pool[i].share;
    for (unsigned g = 0; g < 32; ++g) sum += share[g];
    if (!sum) return NULL;
    for (unsigned at = rush_spin(sum); at >= share[group]; ) at -= share[group++];
    int song = -1;
    RUSH_EACH(i) if (rush_data.pool[i].group == group && rush_data.pool[i].kind == 3) { song = rush_punkin(-1) == RUSH_SONG; break; }
    for (unsigned way = 0; way < 2 && !job; ++way, song = -1)
        RUSH_EACH(i) {
            const RushWho *w = rush_data.pool + i;
            if (w->group != group || seen[w->job] || (song >= 0 && song != (w->job == 62))) continue;
            seen[w->job] = 1;
            if (!rush_spin(++n)) job = w->job;
        }
    n = 0;
    RUSH_EACH(i) if (rush_data.pool[i].group == group && rush_data.pool[i].job == job && !rush_spin(++n)) pick = i;
#undef RUSH_EACH
    return n ? rush_data.heroes + pick : NULL;
}
/* Somebody of this tier; tier 0 rolls it. In the two middle tiers every other one has a name. If a tier is empty, the one below it. */
static const RushFoe *rush_recruit(unsigned tier) {
    for (tier = tier ? tier : rush_tier(); tier; --tier) {
        const int named = tier == 4 || (tier > 1 && rush_spin(2));
        const RushFoe *f = rush_pick(tier, named);
        if (!f) f = rush_pick(tier, !named);
        if (f) return f;
    }
    return NULL;
}
static int rush_tier_left(unsigned tier) { return rush_pick(tier, 1) || rush_pick(tier, 0); }

/* ---- skills of one's own ---- */
static int rush_knows(const uint8_t *soldier, unsigned skill) { return soldier[CL_BITS + (skill >> 3)] >> (skill & 7) & 1; }
static void rush_teach(uint8_t *soldier, unsigned skill) {
    if (!skill || skill >= CL_BITS_BYTES * 8 || rush_knows(soldier, skill)) return;
    const EsTable skills = cl_skills();
    soldier[CL_BITS + (skill >> 3)] |= (uint8_t)(1u << (skill & 7));
    cl_set_up_rank(&skills, soldier, skill);
}
/* Three people have a skill whose better forms no class list can teach. */
static void rush_teach_late(uint8_t *soldier) {
    for (unsigned i = 0; i < rush_data.n_late; ++i) {
        const RushLate *l = rush_data.late + i;
        if (l->sheet == re_u16(soldier + 0x40) && soldier[0x8a] >= l->level && !rush_knows(soldier, l->skill)) {
            rush_teach(soldier, l->skill);
            rush_log("Rush: sheet %u learned skill %u at level %u.", l->sheet, l->skill, soldier[0x8a]);
        }
    }
}
/* The class levels feature builds the list of learned skills anew on loading and on a class change, from what
 * classes teach. What somebody of a run brought along is not among that, so it is kept here. */
static void rush_keep_own(const uint8_t *unit, const uint8_t *before, uint8_t *bits) {
    if (!rush_saves) return;
    rush_rules(1);
    const unsigned sheet = re_u16(unit + CL_TEMPLATE);
#define RUSH_KEEP(s) if ((s) && (s) < CL_BITS_BYTES * 8 && cl_knows(before, s)) bits[(s) >> 3] |= (uint8_t)(1u << ((s) & 7))
    for (unsigned i = 0; i < rush_data.n_pool; ++i)
        if (rush_data.pool[i].number && rush_data.pool[i].sheet == sheet) for (unsigned k = 0; k < 4; ++k) RUSH_KEEP(rush_data.pool[i].skill[k]);
    for (unsigned i = 0; i < rush_data.n_late; ++i) if (rush_data.late[i].sheet == sheet) RUSH_KEEP(rush_data.late[i].skill);
#undef RUSH_KEEP
}
/* The skills of one's own go into the free places of the row; what is there when the game makes the unit, it knows. The later ones
 * this level allows too, a better form in the place of the one before it. */
static void rush_own_skills(uint8_t *row, const RushWho *who) {
    const unsigned n = 4 + rush_data.n_late;
    for (unsigned k = 0; k < n; ++k) {
        const RushLate *l = k < 4 ? NULL : rush_data.late + k - 4;
        const unsigned skill = l ? l->skill : who->skill[k];
        unsigned at = 4;
        if (!skill || rd_is_weapon(skill) || (l && (l->sheet != who->sheet || row[8] < l->level))) continue;
        for (unsigned i = 4; i--;) if (!re_u16(row + RD_SKILL + 4 * i)) at = i;
        for (unsigned i = 0; l && i < 4; ++i) if (re_u16(row + RD_SKILL + 4 * i) == skill - 1) at = i;
        if (at < 4) memcpy(row + RD_SKILL + 4 * at, (uint8_t[4]){(uint8_t)skill, (uint8_t)(skill >> 8), 1, 0}, 4);
    }
}
#endif
