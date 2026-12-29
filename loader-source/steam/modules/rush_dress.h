/* What a unit of a run carries: weapon and weapon skill that belong together,
 * and for enemies the skills and bag the story gives at that level. Works on the
 * 196 byte rows from which the game builds a unit; the game still picks the gear.
 * Included by rush_mode.h. */
#ifndef RUSH_DRESS_H
#define RUSH_DRESS_H
enum { RD_SKILL = 0x22, RD_GEAR = 0x4a, RD_BAG = 0x66, RD_ARCANA = 0x86, RD_WEAPONS = 20 };       /* weapon skill n goes with weapon kind n */

static int rd_is_weapon(unsigned n) { return n && n <= RD_WEAPONS; }
static uint32_t rd_skills(const uint8_t *row) {
    uint32_t have = 0;
    for (unsigned i = 0; i < 4; ++i) if (rd_is_weapon(re_u16(row + RD_SKILL + 4 * i))) have |= 1u << re_u16(row + RD_SKILL + 4 * i);
    return have;
}
/* Has the figure the movements for this weapon? Rodrick's class can learn the bow, but his figure cannot shoot, and the battle would wait for it. */
static int rd_swings(unsigned sheet, unsigned job, const uint8_t *weapon) {
    const EsTable ways = es_table(0xd68310, 9);
    if (!ways.rows || weapon[0x66] >= ways.count) return 1;
    for (unsigned i = 0; i < 9; ++i) if (!es_figure_moves(sheet, job, ways.rows[weapon[0x66] * ways.stride + i])) return 0;
    return 1;
}
/* The kinds of weapon in the hands of the unit the game makes of this row. */
static uint32_t rd_hands(const uint8_t *row, unsigned level) {
    _Alignas(16) uint8_t ch[0x800], copy[196];
    const EsTable arms = es_table(0xd68308, 0x88);
    uint32_t kinds = 0;
    memset(ch, 0, sizeof ch);
    memcpy(copy, row, 196);
    copy[8] = (uint8_t)level; copy[9] = 0;
    ((void (*)(void *, const void *, void *))COOP_ENGINE(0x335450))(ch, copy, mm_base + RUSH_PARTY + 0x4ea60);
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned id = re_u16(ch + 0x54 + 2 * i);
        if (id && id < arms.count && rd_is_weapon(arms.rows[id * arms.stride + 2])) {
            if (!rd_swings(re_u16(row + 2), row[6], arms.rows + id * arms.stride)) return 0;
            kinds |= 1u << arms.rows[id * arms.stride + 2];
        }
    }
    return kinds;
}
/* The weapon skills this class can learn, from the game's own skill table. */
static uint32_t rd_learns(unsigned job) {
    const EsTable skills = es_table(0xd682f8, 0x66), jobs = es_table(0xd68338, 0x61);
    uint32_t can = 0;
    if (!skills.rows || !jobs.rows || job >= jobs.count || skills.count <= RD_WEAPONS) return 0;
    const unsigned column = 0x10u + jobs.rows[job * jobs.stride + 0x53];
    if (column >= skills.stride) return 0;
    for (unsigned s = 1; s <= RD_WEAPONS; ++s) {
        const uint8_t level = skills.rows[s * skills.stride + column];
        if (level && level <= 50) can |= 1u << s;
    }
    return can;
}
/* The first weapon of one of these kinds that this class can hold. */
static unsigned rd_first_weapon(unsigned sheet, unsigned job, uint32_t kinds) {
    const EsTable arms = es_table(0xd68308, 0x88), jobs = es_table(0xd68338, 0x61);
    unsigned best = 0, low = 256;
    if (!arms.rows || !jobs.rows || job >= jobs.count) return 0;
    const unsigned bit = jobs.rows[job * jobs.stride + 0x60];
    for (unsigned i = 1; i < arms.count && i < 385 && bit < 64; ++i) {
        const uint8_t *a = arms.rows + i * arms.stride;
        uint64_t who;
        memcpy(&who, a + 0x58, 8);
        if (!rd_is_weapon(a[2]) || !(kinds >> a[2] & 1) || !(who >> bit & 1) || a[0x0e] || a[0x50] || a[0x60] >= low || !rd_swings(sheet, job, a)) continue;
        best = i; low = a[0x60];
    }
    return best;
}
/* The rank of a weapon skill. Enemies (user, 25 December 2026): their level, or one or two less; 40 is the highest there is. Somebody who joins
 * brings what the story gives: 1 up to level 9, then one behind the level, close to 40 from 28 on. */
static unsigned rd_foe_rank(unsigned level) { const unsigned less = rush_spin(3); return min(level > less ? level - less : 1u, 40u); }
static unsigned rd_rank(unsigned level) {
    if (level < 10) return 1;
    const unsigned rank = level < 28 ? level - 1 : min(40u, 36 + (level - 28) / 4);
    return rank - rush_spin(3);
}
static void rd_put_skill(uint8_t *row, unsigned skill) {
    unsigned at = 4;
    for (unsigned i = 0; i < 4; ++i) {
        uint8_t *s = row + RD_SKILL + 4 * i;
        if (!rd_is_weapon(re_u16(s))) continue;
        memset(s, 0, 4);
        if (at == 4) at = i;
    }
    for (unsigned i = 0; i < 4 && at == 4; ++i) if (!re_u16(row + RD_SKILL + 4 * i)) at = i;
    if (at == 4) at = 3;
    memcpy(row + RD_SKILL + 4 * at, (uint8_t[4]){(uint8_t)skill, 0, 1, 0}, 4);
}
/* The story's random encounters leave the element open: one that somebody of this class has elsewhere. */
static unsigned rd_element(unsigned job) {
    unsigned n = 0, pick = 1 + rush_spin(6);
    for (unsigned i = 0; i < rush_data.n_foes; ++i)
        if (rush_data.foes[i].job == job && rush_data.foes[i].row[0x98] && rush_data.foes[i].row[0x98] <= 8 && !rush_spin(++n)) pick = rush_data.foes[i].row[0x98];
    return pick;
}
/* The game picks a caster's first spells by class, and knows none for the four Sorcerers of the Palace:
 * they take what it picks for a Warlock like them. */
enum { RD_WARLOCK = 15, RD_SORCERER = 97 };
static void rd_spells_like(uint8_t *row, unsigned job) {
    _Alignas(16) uint8_t ch[0x800], copy[196];
    memset(ch, 0, sizeof ch);
    memcpy(copy, row, 196);
    copy[6] = (uint8_t)job;
    ((void (*)(void *, const void *, void *))COOP_ENGINE(0x335450))(ch, copy, mm_base + RUSH_PARTY + 0x4ea60);
    const EsTable goods = es_table(0xd68318, 0x35);
    for (unsigned i = 0, at = 0; i < 4 && goods.rows; ++i) {                    /* a row names the spell, a unit the item it comes from */
        const unsigned item = re_u16(ch + 0xfc + 2 * i);
        if (item > 1000 && item - 1000 < goods.count) memcpy(row + RD_ARCANA + 2 * at++, goods.rows + (item - 1000) * goods.stride + 4, 2);
    }
    if (re_u16(row + RD_ARCANA)) row[0x1b] = 0;                 /* do not pick, take these */
}
/* Harvest Dance, which heals, from the first level on for whoever has the war dances. The game waits until level 13, and gives it to all of
 * them from there. like: the class whose dances they are. */
static void rd_dance(uint8_t *row, unsigned like) {
    enum { HARVEST = 250 };
    const EsTable jobs = es_table(0xd68338, 0x61), lists = es_table(0xd68350, 1);
    const unsigned list = jobs.rows && like < jobs.count ? jobs.rows[like * jobs.stride + 0x51] : 0;
    if (!list || !lists.rows || list >= lists.stride || HARVEST >= lists.count) return;                     /* list 0: nobody's */
    const unsigned need = lists.rows[HARVEST * lists.stride + list];
    if (!need || need > 50 || need <= row[8]) return;
    if (row[0x1b]) memset(row + RD_ARCANA, 0, 8);
    for (unsigned i = 0; i < 4; ++i) if (!re_u16(row + RD_ARCANA + 2 * i)) { row[RD_ARCANA + 2 * i] = HARVEST; row[0x1b] = 0; return; }
}
/* The first spells of who joins (the user, 28 December 2026). Whoever sings brings the first four songs of the class; the game
 * knows only Ardent Conga for them at first, and one more every seven levels. A level only counts for what the game picks by itself: every
 * one of the four can be sung at once. */
enum { RD_SONGSTRESS = 62 };                                    /* the pumpkinheads too */
static void rd_spells(uint8_t *row) {
    static const uint16_t song[4] = {257, 258, 259, 260};       /* Ardent Conga, Weakening Joropo, Taunting Mambo, Stirring Folclore */
    if (row[6] == RD_SORCERER) rd_spells_like(row, RD_WARLOCK);
    else if (row[6] == RD_SONGSTRESS) { memcpy(row + RD_ARCANA, song, 8); row[0x1b] = 0; }
    else rd_dance(row, row[6]);
}
/* The first spell of its kind: Heal for Heal III. By number: the first and how many. */
static unsigned rd_spell_kind(unsigned spell) {
    static const uint8_t kind[][2] = {{109, 4}, {113, 4}, {117, 2}, {119, 2}, {121, 2}, {140, 4}, {144, 3}, {147, 2}, {149, 4}, {153, 4}, {157, 2}, {159, 2}, {181, 2}, {183, 2}, {185, 2}, {187, 2}, {189, 2}, {191, 2}, {193, 2}, {195, 2}, {215, 3}, {223, 2}};
    if (spell && spell < 109) {                                 /* the six elements, eighteen numbers each */
        const unsigned at = (spell - 1) % 18;
        return spell - at + (at < 4 ? 0 : at < 8 ? 4 : at < 10 ? 8 : at < 12 ? 10 : at);
    }
    for (unsigned i = 0; i < sizeof kind / sizeof *kind; ++i) if (spell >= kind[i][0] && spell < kind[i][0] + kind[i][1]) return kind[i][0];
    return spell;
}
/* A boss who joins brings spells like anybody who can cast, up to four. The game knows none for a class that only one person has: the ones it
 * picks for the class of their sprite, or, with a list of their own, the newest of each kind. What they cast in the story is not taken over. */
static const struct { uint16_t sheet; uint8_t spell[4]; } rd_signature[] = {{432, {36, 174, 173, 170}}};         /* Aym: the Petrifog of his own battles, Charm, Sleep, Paralytic Wave (user) */
static void rd_boss_spells(uint8_t *row, unsigned like) {
    const EsTable jobs = es_table(0xd68338, 0x61), lists = es_table(0xd68350, 1), goods = es_table(0xd68318, 0x35), effects = es_table(0xd68348, 180);
    enum { FIRST_BOOK = 150, SPELLS = 264 };
    memset(row + RD_ARCANA, 0, 8);
    row[0x1b] = 1;
    if (!jobs.rows || !lists.rows || !goods.rows || !effects.rows || row[6] >= jobs.count || like >= jobs.count || like == row[6]) return;
    const unsigned list = jobs.rows[row[6] * jobs.stride + 0x51];
    if (list >= lists.stride) return;
    if (list == jobs.rows[like * jobs.stride + 0x51]) { rd_spells_like(row, like); rd_dance(row, like); return; }
    unsigned have[4] = {0};
    for (unsigned i = 0; i < sizeof rd_signature / sizeof *rd_signature; ++i) {
        if (rd_signature[i].sheet != re_u16(row + 2)) continue;
        for (unsigned n = 0; n < 4; ++n) { const unsigned s = rd_signature[i].spell[n]; if (lists.rows[s * lists.stride + list] <= row[8]) { row[RD_ARCANA + 2 * n] = (uint8_t)s; row[0x1b] = 0; } }
        return;
    }
    for (unsigned n = 0; n < 4; ++n) {
        unsigned best = 0, high = 0;
        for (unsigned s = 1; s <= SPELLS && s < lists.count && s < effects.count && FIRST_BOOK + s < goods.count; ++s) {
            const unsigned need = lists.rows[s * lists.stride + list], kind = rd_spell_kind(s);
            if (need <= high || need > row[8] || need > 50 || kind == have[0] || kind == have[1] || kind == have[2] || re_u16(goods.rows + (FIRST_BOOK + s) * goods.stride + 4) != s ||
                !es_figure_moves(re_u16(row + 2), row[6], effects.rows[s * effects.stride + 0x83])) continue;
            best = s; high = need;
        }
        if (!best) break;
        have[n] = rd_spell_kind(best);
        memcpy(row + RD_ARCANA + 2 * n, (uint8_t[2]){(uint8_t)best, (uint8_t)(best >> 8)}, 2);
        row[0x1b] = 0;
    }
}
/* The weapon kinds of a class in the order in which they are tried: drawn as often as the story's soldiers of
 * this class use them, then the others the class can learn. */
static unsigned rd_order(unsigned job, uint32_t can, uint8_t order[RD_WEAPONS]) {
    unsigned used[RD_WEAPONS + 1] = {0}, n = 0;
    for (unsigned i = 0; i < rush_data.n_foes; ++i) {
        if (rush_data.foes[i].job != job) continue;
        const uint32_t has = rd_skills(rush_data.foes[i].row) & can;
        for (unsigned s = 1; s <= RD_WEAPONS; ++s) used[s] += has >> s & 1;
    }
    while (can) {
        unsigned all = 0, left = 0, pick = 0;
        for (unsigned s = 1; s <= RD_WEAPONS; ++s) if (can >> s & 1) { all += used[s]; ++left; }
        unsigned at = rush_spin(all ? all : left);
        for (unsigned s = 1; s <= RD_WEAPONS && !pick; ++s) {
            if (!(can >> s & 1)) continue;
            const unsigned share = all ? used[s] : 1;
            if (at < share) pick = s; else at -= share;
        }
        order[n++] = (uint8_t)pick;
        can &= ~(1u << pick);
    }
    return n;
}
/* The weapon skill decides the weapon: the game's own loadout looks at the skill first, and with none it takes
 * anything the class can hold. The soldiers of the story's first battles have none, so they get one here. It also
 * takes any other weapon when there is none of that kind at this level yet (books begin at 29, katana at 14).
 * Then another weapon skill of the class takes its place; if there is none, its first weapon. */
static void rd_arm(uint8_t *row, unsigned level) {
    const unsigned job = row[6];
    const uint32_t can = rd_learns(job);
    const EsTable arms = es_table(0xd68308, 0x88);
    if (!can || !arms.rows) return;                           /* beasts and dragons */
    if (!rd_skills(row)) {                                    /* the story gave it a weapon, but not the skill */
        const unsigned id = re_u16(row + RD_GEAR), kind = id && id < arms.count ? arms.rows[id * arms.stride + 2] : 0;
        if (rd_is_weapon(kind) && can >> kind & 1) rd_put_skill(row, kind);
    }
    const uint32_t had = rd_skills(row);
    if (had & rd_hands(row, level)) return;
    uint8_t order[RD_WEAPONS], keep[196];
    const unsigned n = rd_order(job, can, order);
    int found = 0;
    memcpy(keep, row, 196);
    memset(row + RD_GEAR, 0, 8);                               /* a story weapon that does not fit goes too */
    for (unsigned i = 0; i < n && !found; ++i) { rd_put_skill(row, order[i]); found = (rd_hands(row, level) >> order[i] & 1) != 0; }
    if (found) return;
    const unsigned id = rd_first_weapon(re_u16(row + 2), job, had & can ? had & can : can);
    if (id) { rd_put_skill(row, arms.rows[id * arms.stride + 2]); row[RD_GEAR] = (uint8_t)id; row[RD_GEAR + 1] = (uint8_t)(id >> 8); }
    else memcpy(row, keep, 196);                              /* no weapon fits: the great beasts of the temples stay as they are */
}
static void rd_ranks(uint8_t *row, unsigned level, int joins) {
    const unsigned rank = joins ? rd_rank(level) : rd_foe_rank(level);
    for (unsigned i = 0; i < 4; ++i) if (rd_is_weapon(re_u16(row + RD_SKILL + 4 * i))) { row[RD_SKILL + 4 * i + 2] = (uint8_t)rank; row[RD_SKILL + 4 * i + 3] = 0; }
}
/* from: the story level this row was taken at, 0 for somebody who joins. */
static void rush_dress(uint8_t *row, unsigned level, unsigned from) {
    const unsigned job = row[6];
    if (job == RUSH_OGRE) return;                             /* fights with his fists and his own four skills: he has no pictures for a weapon, and the game would wait for them for ever */
    level = level < 1 ? 1 : level > 50 ? 50 : level;
    if (!row[0x98] || row[0x98] > 8) row[0x98] = (uint8_t)rd_element(job);       /* 9: decided by the questions that begin a story (seven people) */
    if (!from || from > level + 2)                            /* somebody who joins, or a class the story does not have so early: */
        for (unsigned i = 0; i < 4 && level < 10; ++i) if (!rd_is_weapon(re_u16(row + RD_SKILL + 4 * i))) memset(row + RD_SKILL + 4 * i, 0, 4);
    if (from > level + 2) {                                   /* without what comes later */
        memset(row + RD_GEAR, 0, 28);
        memset(row + RD_BAG, 0, 16);
        memset(row + RD_ARCANA, 0, 8);
    }
    rd_arm(row, level);
    rd_ranks(row, level, !from);
}
#endif
