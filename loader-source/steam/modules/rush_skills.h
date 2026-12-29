/* What the enemies of a run have learnt. A soldier of the story brings the skill of the weapon and, later on, the same two or three
 * others as everybody of the class. Here they bring the weapon skill and draw the rest from what their class has unlocked at the level
 * they fight at, by the game's own list (0x43F2E0), always the highest rank of a skill: one skill up to level 2, two up to level 5, then
 * every slot. Three things decide between them:
 *   what is of use to them   Enemy Class Experience's marks (es_score): the weapon in the hands, spells, front or back. A resistance
 *                            only when there is nothing else. Everybody has seven of those at level 5, and a blind pick drew mostly them
 *   the way they fight       one of six, drawn for each of them: the skills that belong to it come first
 *   their comrades           what others of the same class have in this battle already comes later
 * Weapon skills are not touched: they decide what is in the hands (rush_dress.h). People with a name keep what they bring and fill the free
 * slots; copies of our own soldiers stay as they are; a rival learns by who they are, so they are the same when they come back.
 *
 * Part of rush_mode.h, game thread. */
#ifndef RUSH_SKILLS_H
#define RUSH_SKILLS_H
enum { WY_FIERCE, WY_STEADY, WY_SWIFT, WY_LEADING, WY_CRUEL, WY_LEARNED, WY_WAYS,
       WY_OWN = 46, WY_TWICE = 34, WY_DICE = 78, WY_SEEN = 128, WY_LOG = 24 };
static const char *const wy_name[WY_WAYS] = {"fierce", "steady", "swift", "leading", "cruel", "learned"};
/* Families of skills: the first of the tiers. */
static const uint16_t wy_skill[WY_WAYS][34] = {
    {743, 655, 667, 727, 783, 559, 695, 703, 699, 651, 691, 659, 595, 787, 547, 675, 707, 192, 368, 355, 356, 388, 404},      /* one hard blow */
    {719, 723, 751, 583, 547, 563, 591, 80, 146, 191, 421, 683, 567, 747, 767, 735, 229, 338},                                /* stands and holds */
    {671, 627, 739, 607, 563, 699, 619, 459, 547},                                                                             /* early and everywhere */
    {551, 715, 739, 443, 447, 575, 583, 587, 623, 615, 439, 427, 431, 435, 555, 599, 687, 711, 755, 779, 384, 389, 787},      /* good for those beside them */
    {499, 507, 463, 467, 471, 475, 479, 483, 487, 491, 495, 503, 455, 775, 703, 667, 277, 511, 515, 519, 523, 527, 531, 535, 539, 361, 371, 372, 381, 390, 400, 349, 354, 360},
    {451, 771, 603, 607, 643, 639, 631, 571, 161, 218, 151, 579, 611, 635, 293, 679, 647, 663}};
static struct { uint32_t family; uint8_t job; } wy_seen[WY_SEEN];
static unsigned wy_count, wy_log;

static int wy_weapon(const EsTable *skills, unsigned id) { const unsigned kind = id < skills->count ? skills->rows[id * skills->stride + 7] : 0; return kind && kind <= 21; }
static int wy_belongs(unsigned way, unsigned family) { for (unsigned i = 0; i < 34 && wy_skill[way][i]; ++i) if (wy_skill[way][i] == family) return 1; return 0; }
/* The same for the same soldier and skill, whatever else there is to choose from. */
static unsigned wy_dice(uint32_t who, unsigned family, unsigned n) {
    uint32_t x = (who ^ family * 0x9e3779b9u) * 0x85ebca6bu;
    x ^= x >> 15; x *= 0xc2b2ae35u; x ^= x >> 13;
    return x % n;
}
/* Where an objective asks for a push into a pit or off a ledge, nobody draws the skill against it. */
static int rush_pushing(void) {
    for (unsigned k = 0; k < RUSH_GOALS; ++k) {
        const unsigned c = rush.battle.goal[k] < rush_data.n_goals ? rush_data.goals[rush.battle.goal[k]].condition : 0;
        if (c == RUSH_PIT || c == RUSH_LEDGE) return 1;
    }
    return 0;
}
/* -1: of no use to them. 0: only when there is nothing else. */
static int wy_mark(const EsRole *role, const EsTable *skills, unsigned id, unsigned need) {
    return id == 385 || (id == RUSH_STEADFAST && rush_pushing()) || es_rogue_ai_excluded(id) ? -1 : es_score(role, skills, id, need, 0);       /* a bomb that takes its thrower along; traps */
}
static void wy_battle(void) { wy_count = wy_log = 0; }
/* A soldier without a name: what the class can learn is drawn anew, a skill the class does not have stays. */
static void wy_open(uint8_t *row) {
    const EsTable skills = es_table(0xd682f8, 102), jobs = es_table(0xd68338, 0x54);
    if (!ep_plain_skills || !skills.rows || !jobs.rows || row[6] >= jobs.count) return;
    const unsigned column = 0x10u + jobs.rows[row[6] * jobs.stride + 0x53];
    for (unsigned i = 0; i < 4 && column < skills.stride; ++i) {
        uint8_t *s = row + RD_SKILL + 4 * i;
        const unsigned id = re_u16(s), need = id && id < skills.count ? skills.rows[id * skills.stride + column] : 0;
        if (need && need <= 50 && !wy_weapon(&skills, id)) memset(s, 0, 4);
    }
}
static unsigned wy_most(unsigned level) { return level < 3 ? 1 : level < 6 ? 2 : LOADOUT_SLOTS; }
static unsigned wy_learn(uint8_t *unit) {
    uint8_t *ch = unit + VS_CHARACTER;
    const EsTable skills = es_table(0xd682f8, 102), jobs = es_table(0xd68338, 0x54), sheets = es_table(0xd68340, 0x54), effects = es_table(0xd68348, 180);
    const uint16_t info[] = {ch[0x49], ch[0x4a], es_word(ch)};
    if (!info[1] || skills.count < ES_NATIVE_SKILL_COUNT || skills.count > ES_BITMAP_CAPACITY || !effects.rows || info[0] >= jobs.count || info[2] >= sheets.count) return 0;
    if (rush.phase && ch[0x50] == 2 && ch[8] == 2 && ch[9] < rush.battle.foes && rush.battle.foe_row[ch[9]] >= RUSH_OWN) return 0;       /* one of ours, copied */
    const unsigned column = 0x10u + jobs.rows[info[0] * jobs.stride + 0x53], limit = es_slot_limit(ch);
    if (column >= skills.stride) return 0;
    uint16_t slot[LOADOUT_SLOTS] = {0}, pool[ES_BITMAP_CAPACITY];
    unsigned have = 0, n = 0, added = 0;
    for (unsigned i = 0; i < limit; ++i) {
        const uint8_t *r = loadout_skill_at(ch, i);
        slot[i] = r ? es_word(r) : 0;
        have += slot[i] && slot[i] < skills.count && !wy_weapon(&skills, slot[i]);
    }
    uint8_t learnt[ES_BITMAP_CAPACITY / 8] = {0};
    uint32_t ranked[51] = {0};
    ((unsigned (*)(uint8_t *, const uint16_t *, uint32_t *))(mm_base + 0x43f2e0))(learnt, info, ranked);
    for (unsigned id = 1; id < skills.count; ++id) {
        const uint8_t *row = skills.rows + id * skills.stride;
        if (!(learnt[id >> 3] >> (id & 7) & 1) || wy_weapon(&skills, id) || es_is_recruitment(&effects, row) || !es_has_motion(ch, id) || rv_skill_clash(ch, row, skills, effects)) continue;
        const unsigned family = es_choice_family(&skills, id, 1);
        unsigned k = 0;
        while (k < limit && !(slot[k] && es_choice_family(&skills, slot[k], 1) == family)) ++k;
        if (k < limit) continue;
        for (k = 0; k < n && es_choice_family(&skills, pool[k], 1) != family; ++k);
        if (k == n) pool[n++] = (uint16_t)id;
        else if (row[column] >= skills.rows[pool[k] * skills.stride + column]) pool[k] = (uint16_t)id;
    }
    EsRole role = es_role(ch, jobs.rows + info[0] * jobs.stride, &skills, &effects, slot, limit);
    LARGE_INTEGER now;
    uint32_t who = 0;
    QueryPerformanceCounter(&now);
    const RvPerson *rival = rv_trainee(ch);
    const int known = rival && rival->id;
    if (known) who = rival->id * 2246822519u;
    else who = ((uint32_t)now.QuadPart ^ (uint32_t)rush_spin(0x7fffffff)) + unit[0x2fc] * 2654435761u;
    /* The way: one for which there is something to learn, now or later. */
    uint8_t can[WY_WAYS] = {0};
    unsigned ways = 0, way = WY_WAYS;
    for (unsigned w = 0; w < WY_WAYS; ++w) {
        for (unsigned id = 1; id < skills.count && !can[w]; ++id) {
            const unsigned need = skills.rows[id * skills.stride + column];
            can[w] = need && need <= 50 && wy_belongs(w, es_choice_family(&skills, id, 1)) && wy_mark(&role, &skills, id, need) > 60;
        }
        ways += can[w];
    }
    for (unsigned w = 0, at = ways ? wy_dice(who, 7919, ways) : 0; w < WY_WAYS && ways; ++w) if (can[w] && !at--) { way = w; break; }
    for (unsigned i = 0; i < limit && n && have < wy_most(info[1]); ++i) {
        if (slot[i]) continue;
        int best = -1;
        unsigned pick = n;
        for (unsigned k = 0; k < n; ++k) {
            const unsigned id = pool[k], family = es_choice_family(&skills, id, 1);
            int mark = wy_mark(&role, &skills, id, skills.rows[id * skills.stride + column]);
            if (mark < 0) continue;
            const int dice = (int)wy_dice(who, family, WY_DICE);
            if (mark) {
                unsigned twice = 0;
                for (unsigned s = 0; s < wy_count && !known; ++s) twice += wy_seen[s].job == info[0] && wy_seen[s].family == family;
                mark += 200 + dice + (way < WY_WAYS && wy_belongs(way, family) ? WY_OWN : 0) - WY_TWICE * (int)min(twice, 3u);
            } else mark = dice;                                                /* a resistance */
            if (mark > best) { best = mark; pick = k; }
        }
        if (pick == n) break;
        const unsigned id = pool[pick], family = es_choice_family(&skills, id, 1);
        uint8_t record[LOADOUT_SKILL_SIZE] = {(uint8_t)id, (uint8_t)(id >> 8), 1};
        pool[pick] = pool[--n];
        if (!loadout_set_skill(ch, i, record)) break;
        slot[i] = (uint16_t)id;
        es_count(&role, &skills, id);
        if (!known && wy_count < WY_SEEN) { wy_seen[wy_count].job = (uint8_t)info[0]; wy_seen[wy_count++].family = family; }
        ++have; ++added;
    }
    if (wy_log++ < WY_LOG)
        rush_log("Rush: enemy %u, class %u, level %u, %s%s: skills %u, %u, %u, %u (%u learnt here).", unit[0x2fc], info[0], info[1], way < WY_WAYS ? wy_name[way] : "plain", known ? ", a rival" : "",
                 slot[0], slot[1], slot[2], slot[3], added);
    return added;
}
#endif
