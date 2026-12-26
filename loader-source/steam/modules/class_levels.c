/* Steam 1.0.8. Class levels: each class earns battle XP and Class EXP Charms,
 * while the character level still sets stats.
 *
 * The class level is the game's own per-class level array (unit object
 * +0x59C + class id; saved at unit +0x575). The game already grants a class's
 * skills up to that level in every class (the Bodysnatch mechanism), so earned
 * skills carry over to other classes.
 *
 * Class XP lives in unused rank-table rows (unit object +0x27C, 8 bytes per
 * row, u32 at +4; rows 22-38 belong to the ranked PSP skills). Row 40 holds a
 * marker. Rows 41-99 hold one class each: class id in the top byte, XP in the
 * low 24 bits. Rank bytes are never written.
 *
 * XP belongs to the 105 army slots. Optional enemy careers seed it on joining.
 * Unmarked units are set up once (from save load or unit creation):
 * the current class starts at the character level, and existing kept levels
 * (Bodysnatch) count as class levels.
 *
 * Option ActiveClassAtCharacterLevel: the current class also unlocks its
 * skills up to the character level (vanilla behaviour) without raising its
 * class level, so only earned class levels carry over to other classes.
 *
 * The learned-skill set (+0x1FC) only ever grows in the game, so skills from
 * before class levels and the active class's character-level skills used to
 * follow a unit into every class. It is rebuilt from class levels on save load
 * and on every skill refresh (class change); see cl_rebuild. */
enum {
    CL_ARMY_UNITS = 0xEEE658, CL_STRIDE = 0x7E0, CL_COUNT = 105,
    CL_CLASS = 0x89, CL_LEVEL = 0x154, CL_TEMPLATE = 0x40, CL_BITS = 0x1FC,
    CL_RANKS = 0x27C, CL_KEPT = 0x59C,
    CL_MARK_ROW = 40, CL_FIRST_ROW = 41, CL_LAST_ROW = 99,
    CL_XP_MASK = 0xFFFFFF,
};
#define CL_MARK 0x4C564C43u /* "CLVL" */

typedef uint32_t (*ClAddXp)(uint8_t *, void *, uint32_t, uint32_t, void *);
typedef uint32_t (*ClLearn)(uint8_t *, const void *, void *);
typedef void (*ClRankInit)(uint8_t *, uint16_t);
typedef uint32_t (*ClXpFor)(void *, uint32_t);
typedef uint8_t (*ClLevelFor)(void *, uint32_t);
typedef void (*ClLoadKept)(uint8_t *, uint32_t, void *);
typedef void (*ClClearKept)(uint8_t *);
typedef uint64_t (*ClRefresh)(uint8_t *, const void *);

static unsigned cl_rate = 15, cl_catch_up_rate = 15;
static int cl_active_at_character_level; /* option: active class also unlocks up to the character level */
static ClAddXp cl_add_xp;
static ClLearn cl_learn;
static ClLoadKept cl_load_kept;
static ClClearKept cl_clear_kept;
static ClRefresh cl_refresh;

static void *cl_table(void) { return mm_base + 0xD68290; }
static uint32_t cl_xp_for(unsigned level) { return ((ClXpFor)(mm_base + 0x2D41C0))(cl_table(), level); }
static unsigned cl_level_for(uint32_t xp) { return ((ClLevelFor)(mm_base + 0x2D5380))(cl_table(), xp); }

static int cl_in_army(const uint8_t *unit) {
    const uint8_t *first = mm_base + CL_ARMY_UNITS;
    if (unit < first || unit >= first + CL_COUNT * CL_STRIDE) return 0;
    return (size_t)(unit - first) % CL_STRIDE == 0;
}

static uint32_t *cl_row(uint8_t *unit, unsigned row) { return (uint32_t *)(unit + CL_RANKS + row * 8 + 4); }
static int cl_marked(uint8_t *unit) { return *cl_row(unit, CL_MARK_ROW) == CL_MARK; }

static uint32_t *cl_slot(uint8_t *unit, unsigned cls, int create) {
    uint32_t *free_slot = NULL;
    for (unsigned row = CL_FIRST_ROW; row <= CL_LAST_ROW; row++) {
        uint32_t *slot = cl_row(unit, row);
        if (*slot && (*slot >> 24) == cls) return slot;
        if (!*slot && !free_slot) free_slot = slot;
    }
    if (create && free_slot) *free_slot = (uint32_t)cls << 24;
    return create ? free_slot : NULL;
}

static void cl_set_xp(uint32_t *slot, unsigned cls, uint32_t xp) {
    if (xp > CL_XP_MASK) xp = CL_XP_MASK;
    *slot = ((uint32_t)cls << 24) | xp;
}

static void cl_init(uint8_t *unit) {
    if (!unit || cl_marked(unit)) return;
    uint8_t *kept = unit + CL_KEPT;
    unsigned cls = unit[CL_CLASS], level = unit[CL_LEVEL];
    if (cls && level && kept[cls] < level) kept[cls] = (uint8_t)level;
    for (unsigned c = 1; c < 256; c++) {
        if (!kept[c]) continue;
        uint32_t *slot = cl_slot(unit, c, 1);
        if (!slot) break;
        uint32_t xp = cl_xp_for(kept[c]);
        if ((*slot & CL_XP_MASK) < xp) cl_set_xp(slot, c, xp);
    }
    *cl_row(unit, CL_MARK_ROW) = CL_MARK;
}

/* Learn routine 0x43F2E0(bits, {class, level, template}, list): sets the bit of
 * each skill the class learns at or below the level and lists the new ones that
 * have a rank row (skill +7), at most 100. Rank set-up 0x43F260 resets that row to
 * rank 1, so a row that already holds a rank is never set up again: a skill that
 * was dropped and is earned again keeps its old rank. */
struct ClLearned { uint16_t skills[100]; uint32_t count; };
_Static_assert(sizeof(uint16_t[100]) == 0xC8, "learned list layout: count at +0xC8");
/* Skill rank rows (skill +7) are 1-38 in the game data: weapons 1-21 (a weapon
 * and its "II" form share a row), 22-24 the monster lores, 38 Augment Darkness.
 * Rows from CL_MARK_ROW up hold class XP, so they are never treated as ranks. */
enum { CL_BITS_BYTES = 0x80, CL_WEAPON_ROWS = 21 };

static EsTable cl_skills(void) { return es_table(0xd682f8, 0x66); }
static unsigned cl_rank_row(const EsTable *skills, unsigned skill) {
    unsigned row = skills->rows && skill < skills->count ? skills->rows[(size_t)skills->stride * skill + 7] : 0;
    return row < CL_MARK_ROW ? row : 0;
}
static int cl_rank_kept(const EsTable *skills, const uint8_t *unit, unsigned skill) {
    unsigned row = cl_rank_row(skills, skill);
    return row && unit[CL_RANKS + row * 8] != 0;
}
static void cl_set_up_rank(const EsTable *skills, uint8_t *unit, unsigned skill) {
    if (cl_rank_row(skills, skill) && !cl_rank_kept(skills, unit, skill))
        ((ClRankInit)(mm_base + 0x43F260))(unit + CL_RANKS, (uint16_t)skill);
}
/* Leave rows that already hold a rank out of a caller's set-up list. The game
 * never teaches a skill whose row already holds a rank by class level, so this
 * only matters for a dropped skill that is earned again. */
static void cl_keep_ranks(const uint8_t *unit, struct ClLearned *list) {
    if (!list) return;
    EsTable skills = cl_skills();
    uint32_t count = list->count < 100 ? list->count : 100, kept = 0;
    for (uint32_t i = 0; i < count; i++)
        if (!cl_rank_kept(&skills, unit, list->skills[i])) list->skills[kept++] = list->skills[i];
    list->count = kept;
}

/* Unlock a class's skills up to its class level, as a level-up would. */
static void cl_unlock(uint8_t *unit, unsigned cls, unsigned level) {
    struct ClLearned learned;
    uint16_t info[3] = {(uint16_t)cls, (uint16_t)level, 0};
    memset(&learned, 0, sizeof learned);
    memcpy(&info[2], unit + CL_TEMPLATE, 2);
    cl_learn(unit + CL_BITS, info, &learned);
    EsTable skills = cl_skills();
    for (uint32_t i = 0; i < learned.count && i < 100; i++)
        cl_set_up_rank(&skills, unit, learned.skills[i]);
}

/* Keep the class ceiling tied to this particular unit, including in a
 * battle which raises the character level. Never bank overflow from a new
 * award. Old saves may already have more XP: preserve it in their XP row. */
enum { CL_CHARM_FIRST = 1727, CL_CHARM_COUNT = 5, CL_MAX = 50 };
typedef uint8_t (*ClUseItem)(uint8_t *, void *, uint16_t, uint32_t, void *);
typedef uint32_t (*ClCheckItem)(uint8_t *, uint16_t);
typedef uint32_t (*ClGetCap)(void *);
typedef uint32_t (*ClDistribute)(void *, void *, const uint32_t *, uint32_t);
static unsigned cl_union(void) {
    return ((ClGetCap)(mm_base + 0x2cde30))(mm_base + 0xd520a0) & 255u;
}
static unsigned cl_ceiling(const uint8_t *unit, unsigned cap) {
    unsigned top = unit[CL_LEVEL];
    cap &= 255u;
    if (cap && cap < top) top = cap;
    return top < CL_MAX ? top : CL_MAX;
}
static unsigned cl_index(const uint8_t *unit) {
    return (unsigned)((unit - (mm_base + CL_ARMY_UNITS)) / CL_STRIDE);
}

struct ClGain {
    unsigned cls, start, end, top, learned, first_skill;
    uint32_t xp, added;
    int full;
};
static struct ClGain cl_results[CL_COUNT];

static uint32_t cl_current_xp(uint8_t *unit, unsigned cls) {
    uint32_t *slot = cl_slot(unit, cls, 0);
    uint32_t floor = cl_xp_for(unit[CL_KEPT + cls]);
    return slot && (*slot & CL_XP_MASK) > floor ? *slot & CL_XP_MASK : floor;
}

/* The old prototype let a saved class get ahead of the character. Limit
 * the live kept-level array, retaining that progress in the existing XP
 * rows. Previously learned skills and unrepresented Bodysnatch rows stay. */
static void cl_sync_saved(uint8_t *unit) {
    unsigned top = cl_ceiling(unit, 0);
    if (!top || !cl_marked(unit)) return;
    for (unsigned row = CL_FIRST_ROW; row <= CL_LAST_ROW; ++row) {
        uint32_t value = *cl_row(unit, row);
        unsigned cls = value >> 24;
        if (!cls) continue;
        uint8_t *kept = unit + CL_KEPT + cls;
        unsigned level = cl_level_for(value & CL_XP_MASK);
        if (level > top) level = top;
        if (*kept > top || level > *kept) *kept = (uint8_t)level;
    }
}

/* Called with a roster unit or the menu's private full-size unit copy.
 * Checking eligibility never creates a row or changes skills. */
static struct ClGain cl_gain(uint8_t *unit, uint64_t amount, unsigned cap, int commit) {
    struct ClGain gain = {0};
    unsigned cls = unit[CL_CLASS];
    if (!cls || !cl_marked(unit)) return gain;
    gain.cls = cls;
    gain.top = cl_ceiling(unit, cap);
    gain.xp = cl_current_xp(unit, cls);
    gain.start = cl_level_for(gain.xp);
    if (gain.start > gain.top) gain.start = gain.top;
    gain.end = gain.start;
    uint32_t limit = cl_xp_for(gain.top);
    if (gain.xp >= limit || !amount) return gain;
    uint32_t *slot = cl_slot(unit, cls, commit);
    if (!slot && !commit) {
        for (unsigned row = CL_FIRST_ROW; row <= CL_LAST_ROW; ++row)
            if (!*cl_row(unit, row)) { slot = cl_row(unit, row); break; }
    }
    if (!slot) { gain.full = 1; return gain; }
    gain.added = amount < limit - gain.xp ? (uint32_t)amount : limit - gain.xp;
    gain.xp += gain.added;
    gain.end = cl_level_for(gain.xp);
    if (gain.end > gain.top) gain.end = gain.top;
    if (!commit) return gain;
    cl_set_xp(slot, cls, gain.xp);
    if (gain.end > unit[CL_KEPT + cls]) {
        uint8_t before[100];
        memcpy(before, unit + CL_BITS, sizeof before);
        unit[CL_KEPT + cls] = (uint8_t)gain.end;
        cl_unlock(unit, cls, gain.end);
        for (unsigned skill = 1; skill < 800; ++skill) {
            unsigned byte = skill / 8, mask = 1u << (skill % 8);
            if ((unit[CL_BITS + byte] & ~before[byte]) & mask) {
                if (!gain.learned) gain.first_skill = skill;
                ++gain.learned;
            }
        }
    }
    return gain;
}

static void cl_record(const char *source, const uint8_t *unit, const struct ClGain *gain) {
    char note[196];
    snprintf(note, sizeof note, "Class XP %s: roster %u class %u +%u, total %u, LV %u->%u, ceiling %u, character %u, learned %u%s.\r\n",
             source, cl_index(unit), gain->cls, gain->added, gain->xp, gain->start,
             gain->end, gain->top, unit[CL_LEVEL], gain->learned, gain->full ? ", storage full" : "");
    mm_log(note);
}

/* The stock planner filters out characters already at Union Level before
 * assigning weighted character EXP. Its input is the eligible participants
 * list (375F70), excluding guests/withdrawals and invalid roster indices.
 * Keep only their roster ids and the original per-unit amount computed at
 * 458550. Never change stock shares, excess rewards or the participant list. */
struct ClParticipant { uint8_t battle, roster, level, leader; };
struct ClParty { const struct ClParticipant *rows; uint32_t count; };
typedef void (*ClPlanShares)(const uint8_t *, uint32_t *, const struct ClParty *, uint32_t, uint32_t);
static struct {
    const uint32_t *owner;
    uint32_t base;
    uint8_t capped[CL_COUNT];
} cl_pending;

static void cl_plan_shares(const uint8_t *ctx, uint32_t *shares, const struct ClParty *party,
                           uint32_t bonus, uint32_t carry) {
    memset(&cl_pending, 0, sizeof cl_pending);
    ((ClPlanShares)(mm_base + 0x4584b0))(ctx, shares, party, bonus, carry);
    unsigned cap = ctx[0x10];
    uint32_t base = shares[0x1b0 / sizeof(uint32_t)];
    if (!cap || !base || !party || !party->rows || party->count > CL_COUNT) return;
    cl_pending.owner = shares;
    cl_pending.base = base;
    for (unsigned i = 0; i < party->count; ++i) {
        const struct ClParticipant *row = &party->rows[i];
        if (row->roster < CL_COUNT && row->level >= cap && row->level < 128)
            cl_pending.capped[row->roster] = 1;
    }
}

static void cl_battle_gain(uint8_t *unit, uint32_t amount, uint32_t cap, int catch_up) {
    const unsigned rate = catch_up ? cl_catch_up_rate : cl_rate;
    struct ClGain gain = cl_gain(unit, (uint64_t)amount * rate / 100, cap, 1);
    cl_results[cl_index(unit)] = gain;
    if (gain.full || gain.end > gain.start || (catch_up && gain.added))
        cl_record(catch_up ? "catch-up" : "battle", unit, &gain);
}

static uint32_t cl_distribute(void *army, void *results, const uint32_t *shares, uint32_t cap) {
    memset(cl_results, 0, sizeof cl_results);
    uint32_t overflow = ((ClDistribute)(mm_base + 0x31c0b0))(army, results, shares, cap);
    /* Positive shares already went through cl_award. Fill in only skipped,
     * eligible roster members, even if everyone has reached Union Level. */
    if (shares && cl_pending.owner == shares && cap && cl_catch_up_rate) {
        for (unsigned i = 0; i < CL_COUNT; ++i) {
            if (!cl_pending.capped[i] || shares[i] || cl_results[i].cls) continue;
            uint8_t *unit = mm_base + CL_ARMY_UNITS + i * CL_STRIDE;
            if (!unit[CL_CLASS] || unit[CL_LEVEL] < (cap & 255u) || !cl_marked(unit)) continue;
            cl_battle_gain(unit, cl_pending.base, cap, 1);
        }
    }
    memset(&cl_pending, 0, sizeof cl_pending);
    return overflow;
}

static uint32_t cl_award(uint8_t *unit, void *results, uint32_t amount, uint32_t cap, void *extra) {
    if (!cl_in_army(unit) || !amount) return cl_add_xp(unit, results, amount, cap, extra);
    cl_init(unit);
    unsigned old = unit[CL_LEVEL];
    uint32_t result = cl_add_xp(unit, results, amount, cap, extra);
    if (unit[CL_LEVEL] != old) cl_sync_saved(unit);
    cl_battle_gain(unit, amount, cap, 0);
    return result;
}


static int cl_is_charm(uint16_t item) {
    return item >= CL_CHARM_FIRST && item < CL_CHARM_FIRST + CL_CHARM_COUNT;
}

/* Follow the effective commodity's grant, including integrated edits. */
static unsigned cl_charm_amount(uint16_t item) {
    const EsTable items = es_table(0xd68318, 56);
    unsigned index = item - 1000;
    if (index >= items.count || items.stride != 56) return 0;
    const uint8_t *row = items.rows + 56 * index;
    return row[2] == 38 && row[44] == 2 ? es_word(row + 46) : 0;
}

static uint32_t cl_charm_check(uint8_t *screen, uint16_t item) {
    uint32_t reason = ((ClCheckItem)(mm_base + 0x52ee20))(screen, item);
    /* Retain all non-level restrictions, including unavailable targets. */
    if (!cl_is_charm(item) || (reason && reason != 0x13ef)) return reason;
    const uint8_t *character = *(uint8_t **)(screen + 0x318);
    if (!character || character[0x51] >= CL_COUNT) return 0x13ef;
    uint8_t *unit = mm_base + CL_ARMY_UNITS + character[0x51] * CL_STRIDE;
    return cl_gain(unit, cl_charm_amount(item), cl_union(), 0).added ? 0 : 0x13ef;
}

/* The hover and animation paths use private unit copies. Only compare
 * this address to a current header argument, never follow a saved pointer. */
static uint8_t *cl_item_preview;
static struct ClGain cl_hover_gain;
struct ClCommit { uint8_t *unit; struct ClGain gain; };
static struct ClCommit *cl_capture;
static uint8_t cl_item(uint8_t *unit, void *events, uint16_t item, uint32_t cap, void *extra) {
    int real = cl_in_army(unit);
    cl_item_preview = NULL;
    if (!cl_is_charm(item)) {
        uint8_t old = unit[CL_LEVEL];
        uint8_t used = ((ClUseItem)(mm_base + 0x43fef0))(unit, events, item, cap, extra);
        if (real && used && old != unit[CL_LEVEL]) cl_sync_saved(unit);
        return used;
    }
    /* A hovered item and the use animation run on two different copies.
     * Only the army call carries the live growth context and consumes stock. */
    if (events) memset((uint8_t *)events + 0x960, 0, sizeof(uint32_t));
    if ((!real && extra) || (real && !extra) || !cl_marked(unit)) return 0;
    struct ClGain gain = cl_gain(unit, cl_charm_amount(item), cap, 1);
    if (!real && !events && gain.added) {
        cl_item_preview = unit + CL_TEMPLATE;
        cl_hover_gain = gain;
    }
    if (real && gain.added && cl_capture) {
        cl_capture->unit = unit;
        cl_capture->gain = gain;
    }
    if (real) cl_record("charm", unit, &gain);
    return gain.added != 0;
}


/* The level a class teaches skills at: its earned level, capped at the
 * character level. The caller passes the character level; with the option on,
 * the active class unlocks up to it while it stays the active class. */
static unsigned cl_skill_level(const uint8_t *unit, unsigned cls, unsigned asked) {
    unsigned level = unit[CL_KEPT + cls];
    if (level > unit[CL_LEVEL]) level = unit[CL_LEVEL];
    if (cl_active_at_character_level && cls == unit[CL_CLASS] && asked > level) level = asked;
    return level;
}
static int cl_set_up(uint8_t *unit) { return unit && cl_in_army(unit) && cl_marked(unit); }

/* Level-up: use the class level, not the character level, for roster units
 * that have been set up. */
static uint32_t cl_learn_hook(uint8_t *bits, const uint8_t *info, void *out, uint8_t *unit) {
    if (cl_set_up(unit)) {
        uint16_t copy[3];
        memcpy(copy, info, sizeof copy);
        if (copy[0] < 256) copy[1] = (uint16_t)cl_skill_level(unit, copy[0], copy[1]);
        uint32_t learned = cl_learn(bits, copy, out);
        cl_keep_ranks(unit, out);
        return learned;
    }
    return cl_learn(bits, info, out);
}

static int cl_knows(const uint8_t *bits, unsigned skill) { return bits[skill >> 3] >> (skill & 7) & 1; }
static unsigned cl_known(const uint8_t *bits) {
    unsigned count = 0;
    for (unsigned i = 0; i < CL_BITS_BYTES; i++)
        for (unsigned b = bits[i]; b; b &= b - 1) ++count;
    return count;
}

static void (*cl_keep_own)(const uint8_t *unit, const uint8_t *before, uint8_t *bits);     /* skills no class teaches: Rush mode's own characters */

/* Learned skills (user, 14 December 2026: Lord may use skills from other
 * classes, but Denam "shouldn't have the skills in other classes unless he
 * levels those classes"; skills learned before class levels are dropped, weapon
 * skills stay). The set becomes: weapon skills (rank rows 1-21) it already
 * knew, every class's skills up to its earned level, and the class in `info`
 * up to info's level. Lord still uses any skill learned in any class through
 * its own skill column. Skills known before are set quietly; the others go
 * through the game's routine into `out`, which the caller uses for rank set-up
 * and its "learned" count. With `ranks`, newly earned skills of the other
 * classes get their rank rows set up here. */
static uint32_t cl_rebuild(uint8_t *unit, uint8_t *bits, const uint16_t *info, struct ClLearned *out, int ranks) {
    uint8_t before[CL_BITS_BYTES], target[CL_BITS_BYTES];
    struct ClLearned scratch;
    uint16_t template_id;
    EsTable skills = cl_skills(), classes = es_table(0xd68338, 0x54);
    if (!skills.rows || !classes.rows) return cl_learn(bits, info, out);
    memcpy(&template_id, unit + CL_TEMPLATE, 2);
    memcpy(before, bits, sizeof before);
    memset(bits, 0, CL_BITS_BYTES);
    for (unsigned skill = 1; skill < CL_BITS_BYTES * 8; skill++) {
        unsigned row = cl_rank_row(&skills, skill);
        if (cl_knows(before, skill) && row && row <= CL_WEAPON_ROWS) bits[skill >> 3] |= (uint8_t)(1u << (skill & 7));
    }
    if (cl_keep_own) cl_keep_own(unit, before, bits);
    for (unsigned cls = 1; cls < 256 && cls < classes.count; cls++) {
        unsigned level = unit[CL_KEPT + cls];
        if (!level) continue;
        if (level > unit[CL_LEVEL]) level = unit[CL_LEVEL];
        uint16_t earned[3] = {(uint16_t)cls, (uint16_t)level, template_id};
        memset(&scratch, 0, sizeof scratch);
        cl_learn(bits, earned, &scratch);
    }
    if (ranks)
        for (unsigned skill = 1; skill < CL_BITS_BYTES * 8; skill++)
            if (cl_knows(bits, skill) && !cl_knows(before, skill)) cl_set_up_rank(&skills, unit, skill);
    memcpy(target, bits, sizeof target);
    memset(&scratch, 0, sizeof scratch);
    cl_learn(target, info, &scratch);
    for (unsigned i = 0; i < CL_BITS_BYTES; i++) bits[i] |= target[i] & before[i];
    uint32_t learned = cl_learn(bits, info, out);
    cl_keep_ranks(unit, out);
    return learned;
}

static void cl_log_rebuild(const char *when, const uint8_t *unit, unsigned was, const uint8_t *before, const uint8_t *bits) {
    unsigned dropped = 0, added = 0;
    for (unsigned skill = 0; skill < CL_BITS_BYTES * 8; skill++) {
        dropped += cl_knows(before, skill) && !cl_knows(bits, skill);
        added += !cl_knows(before, skill) && cl_knows(bits, skill);
    }
    if (!dropped && !added) return;
    char line[200];
    snprintf(line, sizeof line, "Class levels: learned skills rebuilt %s: roster %u class %u level %u, %u -> %u (%u dropped, %u added).\r\n",
             when, cl_index(unit), unit[CL_CLASS], unit[CL_LEVEL], was, cl_known(bits), dropped, added);
    mm_log(line);
}

/* Refresh (class change): rebuild the unit's own set for the class being set up. */
static uint32_t cl_refresh_hook(uint8_t *bits, const uint8_t *info, void *out, uint8_t *unit) {
    if (!cl_set_up(unit) || bits != unit + CL_BITS) return cl_learn_hook(bits, info, out, unit);
    uint16_t copy[3];
    memcpy(copy, info, sizeof copy);
    if (copy[0] >= 256) return cl_learn_hook(bits, info, out, unit);
    copy[1] = (uint16_t)cl_skill_level(unit, copy[0], copy[1]);
    uint8_t before[CL_BITS_BYTES];
    memcpy(before, bits, sizeof before);
    uint32_t learned = cl_rebuild(unit, bits, copy, out, 1);
    cl_log_rebuild("on class change", unit, cl_known(before), before, bits);
    return learned;
}

/* Lord preview (0x4405E0, used by the menu that lists which classes can use a
 * skill; only Lord takes this path): "owns it now" OR "owns it after learning
 * the other class". After a class change the set is rebuilt, so for another
 * class the answer comes only from a rebuilt copy, where that class learns as
 * the active class would (character level with the option on). */
static uint32_t cl_preview_hook(uint8_t *bits, const uint8_t *info, void *out, uint8_t *unit) {
    if (!cl_set_up(unit)) return cl_learn(bits, info, out);
    uint16_t copy[3];
    memcpy(copy, info, sizeof copy);
    if (copy[0] >= 256) return cl_learn_hook(bits, info, out, unit);
    unsigned earned = cl_skill_level(unit, copy[0], copy[1]);
    if (!cl_active_at_character_level || copy[1] < earned) copy[1] = (uint16_t)earned;
    return cl_rebuild(unit, bits, copy, out, 0);
}
typedef uint8_t (*ClKnows)(const uint8_t *, uint16_t);
static uint8_t cl_preview_owns(const uint8_t *bits, uint16_t skill, void *unused, const uint8_t *target) {
    (void)unused;
    uint8_t *unit = (uint8_t *)bits - CL_BITS;
    if (target && cl_set_up(unit) && target[0x49] != unit[CL_CLASS]) return 0;
    return ((ClKnows)(mm_base + 0x43F2B0))(bits, skill);
}

/* Save load: the bits and rank table load before the kept levels, so rebuild
 * here for the active class, then set up the ranks a refresh would. */
static void cl_rebuild_loaded(uint8_t *unit) {
    unsigned cls = unit[CL_CLASS];
    if (!cl_set_up(unit) || !cls) return;
    uint8_t *bits = unit + CL_BITS, before[CL_BITS_BYTES];
    uint16_t info[3] = {(uint16_t)cls, (uint16_t)cl_skill_level(unit, cls, unit[CL_LEVEL]), 0};
    struct ClLearned list;
    memcpy(&info[2], unit + CL_TEMPLATE, 2);
    memcpy(before, bits, sizeof before);
    memset(&list, 0, sizeof list);
    cl_rebuild(unit, bits, info, &list, 1);
    EsTable skills = cl_skills();
    for (uint32_t i = 0; i < list.count && i < 100; i++) cl_set_up_rank(&skills, unit, list.skills[i]);
    cl_log_rebuild("on load", unit, cl_known(before), before, bits);
}

static void cl_after_load(uint8_t *kept, uint32_t version, void *stream) {
    cl_load_kept(kept, version, stream);
    cl_init(kept - CL_KEPT);
    cl_sync_saved(kept - CL_KEPT);
    cl_rebuild_loaded(kept - CL_KEPT);
}
static void cl_after_old_load(uint8_t *kept) {
    cl_clear_kept(kept);
    cl_init(kept - CL_KEPT);
    cl_sync_saved(kept - CL_KEPT);
    cl_rebuild_loaded(kept - CL_KEPT);
}
static uint32_t cl_after_create_xp(uint8_t *unit, void *results, uint32_t amount, uint32_t cap, void *extra) {
    uint32_t result = cl_add_xp(unit, results, amount, cap, extra);
    cl_init(unit);
    return result;
}
static uint64_t cl_after_create(uint8_t *unit, const void *info) {
    uint64_t result = cl_refresh(unit, info);
    cl_init(unit);
    return result;
}

/* Unit Details header: the layout adds a copied LV group and EXP bar next to the
 * class name (tools/menu_mods/compiler/class_level_layout.py). The game finds
 * pieces by CRC32 of the decimal layout id, confirmed by the runtime piece list. */
enum {
    CL_ID_LV = 0x10A49691u, CL_ID_EXP = 0x81186949u, CL_ID_EXP_MAX = 0xF1729DC6u,
    CL_ID_BACK = 0xCAF2B36Fu, CL_ID_FRONT = 0xAA353A8Au,
    CL_ID_BACK_1 = 0x5A4DAEFEu, CL_ID_FRONT_1 = 0x2D4A9E68u,
    CL_ID_BACK_2 = 0x443B5BA6u, CL_ID_FRONT_2 = 0x333C6B30u,
    CL_TOTAL_XP = 0x7DC, CL_ID_CLASS_NAME = 0x8000B2F1u,
    CL_ID_EXP_NUM = 0x43569FBFu, /* cl_grp_exp_num (node 1416): value, slash, max */
    CL_ID_EXP_GROUP = 0xB32E0BCBu, /* cl_grp_exp (node 1400): caption, numbers and bar */
};
typedef uint64_t (*ClSetNumber)(void *, int);
typedef void (*ClSetGauge)(void *, int);
typedef void *(*ClFind)(void *, uint32_t);
typedef void (*ClSetLabel)(void *, const void *, uint8_t, uint8_t);
typedef const void *(*ClClassName)(const uint8_t *);
static uint8_t *cl_header_preview;

static void cl_progress(uint32_t xp, unsigned *level, unsigned *cur, unsigned *max, int *pct) {
    unsigned lv = cl_level_for(xp);
    uint32_t base = cl_xp_for(lv), next = lv < 50 ? cl_xp_for(lv + 1) : base;
    *level = lv;
    if (next > base && xp >= base) {
        *cur = xp - base; *max = next - base;
        *pct = (int)((uint64_t)*cur * 100 / *max);
    } else {
        *cur = 0; *max = 0; *pct = 100;
    }
}

/* The results list snapshots its template once per unit at 47BBAC.
 * Bind before that copy. The later character EXP animation only refreshes
 * its own four widgets. Never add a character level-up event for a class. */
enum {
    CL_RESULT_BACK = 0x37716161u, CL_RESULT_FRONT = 0xae7830dbu,
    CL_RESULT_CLASS = 0x3ec72d4au, CL_RESULT_AMOUNT = 0x5e00a4afu,
    CL_RESULT_LEARNED = 0x29079439u,
};
typedef void (*ClResultFill)(uint8_t *, int);
typedef const char *(*ClSkillName)(void *, uint16_t);
struct ClLine { char title[160], amount[32], note[128]; };
static struct ClLine cl_lines[CL_COUNT];

/* The native list snapshots the shared template. Bind changes to the correct
 * list row immediately, using the same copy operation as character EXP. */
struct ClResultMotion {
    struct ClGain gain;
    unsigned share, ticks, shown_level;
    int pct, stock_done, boundary;
    char name[128], title[160];
};
static struct ClResultMotion cl_motion[CL_COUNT];

static void cl_publish_piece(uint8_t *screen, int index, void *piece) {
    typedef unsigned (*Id)(void *);
    typedef void (*Copy)(void *, unsigned, int, int);
    unsigned id = ((Id)(mm_base + 0x266070))(piece);
    ((Copy)(mm_base + 0x26a810))(*(void **)(screen + 0x258), id, index, -1);
}

static void cl_format_line(struct ClLine *line, const struct ClGain *gain,
                           const char *name, const char *skill) {
    if (!name || !*name) name = "Class";
    if (gain->end > gain->start)
        snprintf(line->title, sizeof line->title, "%s Lv. %u > %u", name, gain->start, gain->end);
    else snprintf(line->title, sizeof line->title, "%s Lv. %u", name, gain->end);
    snprintf(line->amount, sizeof line->amount, "+%u EXP", gain->added);
    if (gain->learned == 1 && skill && *skill)
        snprintf(line->note, sizeof line->note, "+ %s", skill);
    else if (gain->learned)
        snprintf(line->note, sizeof line->note, "%u new skill%s", gain->learned, gain->learned == 1 ? "" : "s");
    else if (gain->full) strcpy(line->note, "No space");
    else if (gain->end > gain->start) strcpy(line->note, "Class Lv. Up");
    else if (gain->end >= gain->top) strcpy(line->note, "MAX");
    else line->note[0] = 0;
}

static int cl_widget_kind(void *widget, unsigned kind) {
    if (!widget) return 0;
    void *node = *(void **)((uint8_t *)widget + 8);
    if (!node) return 0;
    typedef unsigned (*ClNodeKind)(void *);
    ClNodeKind get_kind = *(ClNodeKind *)(*(uint8_t **)node + 0x148);
    return get_kind(node) == kind;
}

static void cl_result_fill(uint8_t *screen, int index) {
    ((ClResultFill)(mm_base + 0x47f900))(screen, index);
    if ((unsigned)index >= CL_COUNT) return;
    uint8_t *rows = *(uint8_t **)(screen + 0x2d0);
    const uint8_t *record = *(uint8_t **)(rows + 0x150 * index + 0x38);
    unsigned roster = record ? *(const uint32_t *)(record + 8) : CL_COUNT;
    struct ClLine *line = cl_lines + index;
    memset(line, 0, sizeof *line);
    struct ClResultMotion *motion = &cl_motion[index];
    memset(motion, 0, sizeof *motion);
    int pct = 0;
    if (roster < CL_COUNT) {
        uint8_t *unit = mm_base + CL_ARMY_UNITS + CL_STRIDE * roster;
        struct ClGain gain = cl_results[roster];
        if (!gain.cls || gain.cls != unit[CL_CLASS]) gain = cl_gain(unit, 0, cl_union(), 0);
        if (gain.cls && gain.top) {
            unsigned level, cur, max;
            cl_progress(gain.xp, &level, &cur, &max, &pct);
            if (gain.end >= gain.top) pct = 100;
            const char *name = ((ClClassName)(mm_base + 0x347430))(unit + CL_TEMPLATE);
            const char *skill = gain.learned == 1 ?
                ((ClSkillName)(mm_base + 0x2d45d0))(cl_table(), (uint16_t)gain.first_skill) : NULL;
            cl_format_line(line, &gain, name, skill);
            if (gain.added) {
                motion->gain = gain;
                motion->share = *(uint32_t *)(record + 0x10);
                snprintf(motion->name, sizeof motion->name, "%s", name && *name ? name : "Class");
                cl_progress(gain.xp - gain.added, &level, &cur, &max, &pct);
                motion->shown_level = level;
                snprintf(motion->title, sizeof motion->title, "%s Lv. %u", motion->name, level);
            }
            motion->pct = pct;
        }
    }
    void *pieces = screen + 0x110;
    ClFind find = (ClFind)(mm_base + 0x266360);
    ClSetLabel text = (ClSetLabel)(mm_base + 0x2634f0);
    ClSetGauge gauge = (ClSetGauge)(mm_base + 0x263280);
    void *title = find(pieces, CL_RESULT_CLASS), *amount = find(pieces, CL_RESULT_AMOUNT);
    void *learned = find(pieces, CL_RESULT_LEARNED), *back = find(pieces, CL_RESULT_BACK);
    void *front = find(pieces, CL_RESULT_FRONT);
    /* 266360 returns the same dummy widget for every missing node. */
    void *missing = mm_base + 0xc98880;
    if (title == missing || amount == missing || learned == missing || back == missing || front == missing ||
        !cl_widget_kind(title, 2) || !cl_widget_kind(amount, 2) || !cl_widget_kind(learned, 2) ||
        !cl_widget_kind(back, 7) || !cl_widget_kind(front, 7)) {
        motion->gain.added = 0;
        if (!index) mm_log("Class XP: missing results layout. Check menu_layout.dat.\r\n");
        return;
    }
    text(title, motion->gain.added ? motion->title : line->title, 1, 1);
    text(amount, line->amount, 1, 1);
    text(learned, motion->gain.added && motion->gain.end > motion->gain.start ? "" : line->note, 1, 1);
    gauge(back, pct);
    gauge(front, pct);
    if (roster < CL_COUNT) {
        char note[192];
        snprintf(note, sizeof note, "Class XP result: cell %u roster %u Lv. %u->%u +%u (%d%%), %u new skills.\r\n",
                 (unsigned)index, roster, cl_results[roster].start, cl_results[roster].end,
                 cl_results[roster].added, pct, cl_results[roster].learned);
        mm_log(note);
    }
}


static void cl_draw_result_motion(uint8_t *screen, int index, uint32_t earned, int finish) {
    struct ClResultMotion *m = &cl_motion[index];
    unsigned level, cur, max;
    int pct;
    cl_progress(m->gain.xp - m->gain.added + earned, &level, &cur, &max, &pct);
    /* Show the completed level for one update before wrapping the meter. */
    int hold = !finish && level > m->shown_level && !m->boundary;
    if (hold) {
        level = m->shown_level;
        pct = 100;
        m->boundary = 1;
    } else if (m->boundary && !finish) {
        m->boundary = 0;
        if (level > m->shown_level + 1) {
            level = m->shown_level + 1;
            pct = 0;
        }
    }
    if (level >= m->gain.top) pct = 100;
    void *pieces = screen + 0x110;
    ClFind find = (ClFind)(mm_base + 0x266360);
    ClSetGauge gauge = (ClSetGauge)(mm_base + 0x263280);
    ClSetLabel label = (ClSetLabel)(mm_base + 0x2634f0);
    const int done = earned == m->gain.added && level == m->gain.end && !hold;
    if (m->pct != pct) {
        void *back = find(pieces, CL_RESULT_BACK), *front = find(pieces, CL_RESULT_FRONT);
        gauge(back, pct); cl_publish_piece(screen, index, back);
        gauge(front, pct); cl_publish_piece(screen, index, front);
        m->pct = pct;
    }
    if (level != m->shown_level || done) {
        void *title = find(pieces, CL_RESULT_CLASS);
        snprintf(m->title, sizeof m->title, "%s Lv. %u", m->name, level);
        label(title, done ? cl_lines[index].title : m->title, 1, 1);
        cl_publish_piece(screen, index, title);
        m->shown_level = level;
    }
    if (done) {
        void *note = find(pieces, CL_RESULT_LEARNED);
        label(note, cl_lines[index].note, 1, 1);
        cl_publish_piece(screen, index, note);
        m->gain.added = 0;
    }
}

/* Native row animation state 4. For a capped character the character EXP
 * counter never moves. Use UI ticks for that row and honor the native skip. */
static uint8_t cl_result_tick(uint8_t *screen, int index, void *events) {
    typedef uint8_t (*Tick)(uint8_t *, int, void *);
    Tick tick = (Tick)(mm_base + 0x480bf0);
    if ((unsigned)index >= CL_COUNT || !cl_motion[index].gain.added)
        return tick(screen, index, events);
    struct ClResultMotion *m = &cl_motion[index];
    uint8_t *row = *(uint8_t **)(screen + 0x2d0) + index * 0x150;
    uint8_t done = m->stock_done || tick(screen, index, events);
    m->stock_done = done;
    unsigned elapsed = ++m->ticks;
    unsigned remaining = *(uint32_t *)(row + 4);
    unsigned total = m->gain.added;
    unsigned earned = total;
    if (m->share && remaining && remaining <= m->share)
        earned = (uint64_t)total * (m->share - remaining) / m->share;
    /* Give even a catch-up-only award enough frames to show its rollover. */
    if (elapsed < 36) {
        unsigned timed = (uint64_t)total * elapsed / 36;
        if (earned > timed) earned = timed;
    }
    cl_draw_result_motion(screen, index, earned, 0);
    return done && !m->gain.added;
}

static void cl_result_finish(uint8_t *screen, int index) {
    ((ClResultFill)(mm_base + 0x47f900))(screen, index);
    if ((unsigned)index < CL_COUNT && cl_motion[index].gain.added)
        cl_draw_result_motion(screen, index, cl_motion[index].gain.added, 1);
}

/* These controls are the cloned Unit Details pieces, including the two
 * blue layers that normally belong to the character's charm preview. */
enum {
    CL_LV_GROUP = 0x89adc72bu, CL_LV_BLUE = 0xfeaaf7bdu, CL_LV_EFFECT = 0x60ce621eu,
    CL_LV_DIFF = 0xf9c733a4u, CL_LV_PLUS = 0x69782e35u, CL_LV_DELTA = 0x1e7f1ea3u,
    CL_BAR_ADD = 0xc344ff44u, CL_BAR_FLASH = 0xdd320a1cu,
    CL_EXP_DIFF = 0x3451af29u, CL_EXP_PLUS = 0xa4eeb2b8u, CL_EXP_DELTA = 0xd3e9822eu,
    CL_EXP_BLUE = 0xf61f59dfu, CL_EXP_EFFECT = 0x6f160865u, CL_SKILLS = 0x760d3924u
};

static void cl_visible(void *widget, int show) {
    if (!widget || widget == mm_base + 0xc98880) return;
    typedef void (*Visible)(void *, uint8_t, uint8_t);
    (*(Visible **)widget)[1](widget, show != 0, 1);
}

/* The item-info controller supplies the selected skill and the same character
 * record it uses for class/gender display. Read the live class skill columns. */
static unsigned cl_skill_source(const EsTable *classes, const uint8_t *skill,
                                unsigned active, const uint8_t *kept, unsigned ceiling,
                                unsigned *required) {
    unsigned best = 0;
    *required = 0;
    for (unsigned cls = 1; cls < classes->count && cls < 256; ++cls) {
        unsigned group = classes->rows[cls * classes->stride + 0x53];
        if (group >= 64) continue;
        unsigned level = skill[0x10 + group];
        if (!level || level > CL_MAX) continue;
        if (cls == active) { *required = level; return cls; }
        if (kept && level <= ceiling && level <= kept[cls] && (!best || level < *required)) {
            best = cls;
            *required = level;
        }
    }
    return best;
}

static EcProfile *ec_match(const uint8_t *src, int include_versus);

static unsigned cl_battle_skill_source(const EsTable *classes, const uint8_t *skill, unsigned id,
                                       const EcProfile *profile, unsigned *required) {
    /* Generated slots remember the exact job that supplied them, even if
     * another job in this profile can learn the same skill. */
    for (unsigned i = 0; i < LOADOUT_SLOTS; ++i) {
        unsigned origin = profile->origin[i];
        if (!(profile->generated & (1u << i)) || profile->slots[i] != id ||
            origin >= profile->count) continue;
        unsigned cls = profile->classes[origin];
        if (cls >= classes->count) continue;
        unsigned group = classes->rows[cls * classes->stride + 0x53];
        unsigned level = group < 64 ? skill[0x10 + group] : 0;
        if (level && level <= profile->levels[origin]) {
            *required = level;
            return cls;
        }
    }
    uint8_t levels[256] = {0};
    for (unsigned j = 0; j < profile->count; ++j)
        levels[profile->classes[j]] = profile->levels[j];
    return cl_skill_source(classes, skill, profile->classes[0], levels, CL_MAX, required);
}

static void cl_skill_card(uint8_t *card, int page) {
    ((void (*)(uint8_t *, int))(mm_base + 0x3f3da0))(card, page);
    /* Card instances prefix their widget IDs. For equal-length decimal IDs
     * the CRC32 difference is independent of this shared prefix. */
    void *category = *(void **)(card + 0xa48);
    if (!category || category == mm_base + 0xc98880) return;
    typedef uint32_t (*WidgetId)(void *);
    uint32_t category_key = ((WidgetId)(mm_base + 0x266070))(category);
    uint32_t caption_key = category_key ^ 0x122a4b4du; /* 1295 -> 1737 */
    void *label = ((ClFind)(mm_base + 0x266360))(card + 0x110, caption_key);
    if (!label || label == mm_base + 0xc98880 || !cl_widget_kind(label, 2)) return;
    uint8_t *ch = *(uint8_t **)(card + 0xa68);
    unsigned id = *(uint32_t *)(card + 0xa94);
    if (page != 1 || card[0xaa4] != 4 || !mm_readable(ch, 0x52)) {
        cl_visible(label, 0);
        return;
    }
    EsTable classes = es_table(0xd68338, 0x54), skills = es_table(0xd682f8, 0x50);
    if (!id || id >= skills.count || !classes.rows) { cl_visible(label, 0); return; }
    unsigned active = ch[0x49], required;
    const uint8_t *unit = NULL;
    const EcProfile *profile = NULL;
    if (ec_enabled && (ch[0x50] == 2 || ch[0x51] >= CL_COUNT) && mm_readable(ch, LOADOUT_SPELL_AT))
        profile = ec_match(ch, 1);
    if (!profile && ch[0x51] < CL_COUNT) {
        const uint8_t *candidate = mm_base + CL_ARMY_UNITS + ch[0x51] * CL_STRIDE;
        if (candidate[0] && candidate[CL_CLASS] == active &&
            es_word(candidate + CL_TEMPLATE) == es_word(ch) && cl_marked((uint8_t *)candidate))
            unit = candidate;
    }
    const uint8_t *skill = skills.rows + id * skills.stride;
    unsigned cls = profile ? cl_battle_skill_source(&classes, skill, id, profile, &required)
                           : cl_skill_source(&classes, skill, active, unit ? unit + CL_KEPT : NULL,
                                             unit ? cl_ceiling(unit, cl_union()) : 0, &required);
    if (!cls) { cl_visible(label, 0); return; }
    const char *name = "Class";
    if (cls != active) {
        typedef unsigned (*Sex)(const uint8_t *);
        typedef const char *(*JobName)(void *, unsigned, unsigned);
        name = ((JobName)(mm_base + 0x2d3a40))(cl_table(), cls, ((Sex)(mm_base + 0x333440))(ch));
        if (!name || !*name) { cl_visible(label, 0); return; }
    }
    static char caption[160];
    snprintf(caption, sizeof caption, "%s Lv. %u", name, required);
    ((ClSetLabel)(mm_base + 0x2634f0))(label, caption, 1, 1);
    cl_visible(label, 1);
}

/* Use the original sign placement routine: it measures the number of
 * digits, then moves the plus sign against the left edge of that number. */
static void cl_delta(void *pieces, unsigned group, unsigned plus, unsigned digits,
                     unsigned amount) {
    ClFind find = (ClFind)(mm_base + 0x266360);
    void *box = find(pieces, group);
    cl_visible(box, amount != 0);
    if (!amount) return;
    void *sign = find(pieces, plus), *number = find(pieces, digits);
    if (!sign || !number || sign == mm_base + 0xc98880 || number == mm_base + 0xc98880) return;
    cl_visible(sign, 1);
    cl_visible(number, 1);
    void *fields[] = {box, sign, number, mm_base + 0xf3d174};
    typedef void (*SetDelta)(void **, int);
    ((SetDelta)(mm_base + 0x54bb80))(fields, (int)amount);
}

static void cl_charm_skills(void *pieces, const struct ClGain *gain) {
    void *label = ((ClFind)(mm_base + 0x266360))(pieces, CL_SKILLS);
    if (!label || label == mm_base + 0xc98880 || !cl_widget_kind(label, 2)) return;
    cl_visible(label, gain && gain->learned);
    if (!gain || !gain->learned) return;
    static struct ClLine line;
    const char *skill = gain->learned == 1 ?
        ((ClSkillName)(mm_base + 0x2d45d0))(cl_table(), (uint16_t)gain->first_skill) : NULL;
    cl_format_line(&line, gain, NULL, skill);
    ((ClSetLabel)(mm_base + 0x2634f0))(label, line.note, 1, 1);
}

static void cl_fill_header(uint8_t *screen, uint8_t *character, uint8_t *preview, int shown_level) {
    if (!screen || !character) return;
    ClFind find = (ClFind)(mm_base + 0x266360);
    ClSetNumber number = (ClSetNumber)(mm_base + 0x268A30);
    ClSetGauge gauge = (ClSetGauge)(mm_base + 0x263280);
    void *pieces = screen + 0x110;
    uint8_t *unit = character - CL_TEMPLATE;
    unsigned level, cur, max;
    int pct, capped = 0;
    const struct ClGain *hover = NULL;
    if (cl_item_preview && (preview == cl_item_preview || character == cl_item_preview)) {
        uint8_t *copy = (preview == cl_item_preview ? preview : character) - CL_TEMPLATE;
        if (cl_marked(copy) && copy[CL_CLASS] == cl_hover_gain.cls &&
            cl_current_xp(copy, cl_hover_gain.cls) == cl_hover_gain.xp) {
            unit = copy;
            hover = &cl_hover_gain;
        }
    }
    if (cl_in_army(unit) || hover) {
        unsigned cls = (preview ? preview : character)[CL_CLASS - CL_TEMPLATE];
        uint32_t xp = hover ? hover->xp : cl_marked(unit) ? cl_current_xp(unit, cls)
                    : cls == unit[CL_CLASS] ? cl_xp_for(unit[CL_LEVEL]) : 0;
        unsigned top = hover ? hover->top : cl_ceiling(unit, cl_union());
        cl_progress(xp, &level, &cur, &max, &pct);
        if (top && level >= top) {
            level = top;
            max = top > 1 ? cl_xp_for(top) - cl_xp_for(top - 1) : 0;
            cur = max;
            pct = 100;
            capped = !hover;
        }
    } else {
        /* Guests and others: Class levels does not apply; mirror the character row. */
        cl_progress(*(uint32_t *)(unit + CL_TOTAL_XP), &level, &cur, &max, &pct);
        level = (unsigned)shown_level;
        unsigned cap = cl_union();
        capped = !max || (cap && level >= cap);
        if (capped) pct = 100;
    }
    unsigned levels = hover ? hover->end - hover->start : 0;
    int gold = pct, blue = 0;
    if (hover) {
        unsigned old_level, old_cur, old_max;
        cl_progress(hover->xp - hover->added, &old_level, &old_cur, &old_max, &gold);
        /* Like the character gauge, fill through the next threshold on
         * level-up. The blue numbers show the resulting level and remainder. */
        blue = levels ? 100 : pct;
    }
    cl_visible(find(pieces, CL_ID_LV), !levels);
    cl_visible(find(pieces, CL_LV_GROUP), levels != 0);
    cl_visible(find(pieces, CL_LV_BLUE), levels != 0);
    cl_visible(find(pieces, CL_LV_EFFECT), 0);
    cl_delta(pieces, CL_LV_DIFF, CL_LV_PLUS, CL_LV_DELTA, levels);
    /* The game hides the character's whole EXP group (grp_exp) when the unit
     * has no army roster record: enemies, for example. It looks the unit up
     * with 31E4A0 and hides grp_exp on a miss (52AD85 -> 52BF90 -> 52C39B).
     * Do the same for the class row. The widgets persist while paging between
     * units, so show it again for roster units. */
    typedef void *(*ClRoster)(void *, const uint8_t *);
    int roster = hover || ((ClRoster)(mm_base + 0x31E4A0))(mm_base + 0xED3960, character) != NULL;
    cl_visible(find(pieces, CL_ID_EXP_GROUP), roster);
    /* At the cap the game hides the character row's numbers (value, slash and
     * max, group grp_exp_num) and fills the bar (52C364). Do the same here. */
    cl_visible(find(pieces, CL_ID_EXP_NUM), !capped);
    cl_visible(find(pieces, CL_ID_EXP), !hover);
    cl_visible(find(pieces, CL_EXP_BLUE), hover != NULL);
    cl_visible(find(pieces, CL_EXP_EFFECT), 0);
    cl_delta(pieces, CL_EXP_DIFF, CL_EXP_PLUS, CL_EXP_DELTA, hover ? hover->added : 0);
    number(find(pieces, levels ? CL_LV_BLUE : CL_ID_LV), (int)level);
    number(find(pieces, hover ? CL_EXP_BLUE : CL_ID_EXP), (int)cur);
    number(find(pieces, CL_ID_EXP_MAX), (int)max);
    cl_visible(find(pieces, CL_BAR_ADD), hover != NULL);
    cl_visible(find(pieces, CL_BAR_FLASH), 0);
    cl_visible(find(pieces, CL_ID_BACK_1), hover != NULL);
    cl_visible(find(pieces, CL_ID_FRONT_1), hover != NULL);
    gauge(find(pieces, CL_ID_BACK), gold);
    gauge(find(pieces, CL_ID_FRONT), gold);
    gauge(find(pieces, CL_ID_BACK_1), blue);
    gauge(find(pieces, CL_ID_FRONT_1), blue);
    gauge(find(pieces, CL_ID_BACK_2), 0);
    gauge(find(pieces, CL_ID_FRONT_2), 0);
    cl_charm_skills(pieces, hover);
    const void *name = ((ClClassName)(mm_base + 0x347430))(preview ? preview : character);
    if (name) ((ClSetLabel)(mm_base + 0x2634F0))(find(pieces, CL_ID_CLASS_NAME), name, 1, 1);
}

/* Return whether the committed item raised the active class level. */
static int cl_confirm(uint8_t *menu, uint8_t *anim) {
    typedef void (*Commit)(uint8_t *);
    typedef void (*Popup)(uint8_t *, const uint32_t *);
    struct ClCommit capture = {0};
    struct ClCommit *prior = cl_capture;
    cl_capture = &capture;
    ((Commit)(mm_base + 0x5302b0))(menu);
    cl_capture = prior;
    if (!capture.unit || !anim || *(uint8_t **)(anim + 0x10) != menu) return 0;
    uint8_t *screen = *(uint8_t **)(anim + 0x18);
    if (!screen) return 0;
    const struct ClGain *gain = &capture.gain;
    cl_fill_header(screen, capture.unit + CL_TEMPLATE, NULL, capture.unit[CL_LEVEL]);
    if (gain->end == gain->start) return 0;
    cl_charm_skills(screen + 0x110, gain);
    /* The native charm popup consumes a read-only list of presentation
     * flags. Keep this one-entry list local: no character growth events,
     * stat bonuses or finishing moves are sent to the gameplay code. */
    uint32_t effects[0x960 / 4 + 1] = {0};
    effects[1] = gain->learned != 0;
    effects[0x960 / 4] = 1;
    ((Popup)(mm_base + 0x535f10))(anim, effects);
    mm_log(gain->learned ? "Class XP charm popup: level and skills.\r\n" :
                           "Class XP charm popup: level only.\r\n");
    return 1;
}

/* Charm controller. Stock modes 1 and 2 simulate a character level on a
 * private copy, animate the yellow EXP bar, then consume the selected item.
 * For a class charm use the common setup (mode 0) and the same sprite and
 * return-to-menu routines. Never start character EXP or stat animation. */
typedef void (*ClStartCharm)(uint8_t *, uint64_t, uint32_t);
typedef void (*ClController)(uint8_t *);
typedef void (*ClMotion)(uint8_t *, uint32_t);
typedef uint8_t (*ClMotionDone)(uint8_t *);
enum { CL_MOTION_RISE = 0x73, CL_MOTION_LAND = 0x74 };
static struct {
    uint8_t *controller;
    unsigned motion, ticks, pos, goal, step, delay, elapsed;
    struct ClGain gain;
} cl_sequence;

/* The original EXP effect (52CB30) measures progress in percentages of a
 * level. Use its lead-in, duration, speed limits, counter sound and skip
 * inputs, but update only the green row. One item may cover several bars. */
static unsigned cl_timing(unsigned rva) {
    return *(const uint16_t *)(mm_base + rva);
}

static unsigned cl_fraction(uint32_t xp, unsigned level) {
    if (level >= CL_MAX) return 0;
    uint32_t base = cl_xp_for(level), next = cl_xp_for(level+1);
    return next > base && xp > base ? (unsigned)((uint64_t)(xp-base)*10000/(next-base)) : 0;
}

static void cl_prepare_fill(uint8_t *anim, uint16_t item) {
    struct ClGain *g = &cl_sequence.gain;
    *g = cl_gain(anim + 0x3c, cl_charm_amount(item), cl_union(), 0);
    if (!g->added) return;
    cl_sequence.pos = cl_fraction(g->xp - g->added, g->start);
    cl_sequence.goal = (g->end - g->start)*10000 + cl_fraction(g->xp, g->end);
    unsigned duration = cl_timing(0xecafa6);
    unsigned step = (cl_sequence.goal - cl_sequence.pos) / (duration ? duration : 1);
    unsigned low = cl_timing(0xecafaa), high = cl_timing(0xecafa8);
    if (step < low) step = low;
    if (high && step > high) step = high;
    cl_sequence.step = step ? step : 100;
    cl_sequence.delay = cl_timing(0xecaf9a);
}

static int cl_fill_tick(uint8_t *screen) {
    const struct ClGain *g = &cl_sequence.gain;
    if (!g->added || cl_sequence.pos >= cl_sequence.goal) return 1;
    if (cl_sequence.elapsed++ && ((mm_base[0xce1a34] & 3) ||
            (mm_base[0xce1a24] & 0xc0) || (mm_base[0xce1a48] & 3))) return 1;
    if (cl_sequence.elapsed <= cl_sequence.delay) return 0;
    if (cl_sequence.elapsed > 360) return 1;
    unsigned pos = cl_sequence.pos + cl_sequence.step;
    if (pos >= cl_sequence.goal) return 1;
    cl_sequence.pos = pos;
    unsigned level = g->start + pos/10000;
    unsigned base = cl_xp_for(level), span = cl_xp_for(level+1) - base;
    unsigned cur = (unsigned)((uint64_t)span * (pos%10000) / 10000);
    unsigned remaining = g->xp > base+cur ? g->xp - base-cur : 0;
    if (remaining > g->added) remaining = g->added;
    void *pieces = screen + 0x110;
    ClFind find = (ClFind)(mm_base + 0x266360);
    ClSetNumber number = (ClSetNumber)(mm_base + 0x268A30);
    ClSetGauge gauge = (ClSetGauge)(mm_base + 0x263280);
    cl_visible(find(pieces, CL_LV_GROUP), 0);
    cl_visible(find(pieces, CL_ID_LV), 1);
    cl_visible(find(pieces, CL_EXP_BLUE), 0);
    cl_visible(find(pieces, CL_ID_EXP), 1);
    cl_visible(find(pieces, CL_SKILLS), 0);
    number(find(pieces, CL_ID_LV), (int)level);
    number(find(pieces, CL_ID_EXP), (int)cur);
    number(find(pieces, CL_ID_EXP_MAX), (int)span);
    cl_delta(pieces, CL_EXP_DIFF, CL_EXP_PLUS, CL_EXP_DELTA, remaining);
    int filled = (int)(pos%10000)/100;
    int target = level < g->end ? 100 : (int)(cl_sequence.goal%10000)/100;
    gauge(find(pieces, CL_ID_BACK), filled);
    gauge(find(pieces, CL_ID_FRONT), filled);
    gauge(find(pieces, CL_ID_BACK_1), target);
    gauge(find(pieces, CL_ID_FRONT_1), target);
    /* The normal Unit Details update owns and stops the sound handle. */
    typedef uint32_t (*ClSound)(uint32_t, uint32_t, float, uint8_t);
    uint32_t *sound = (uint32_t *)(screen + 0x7a8);
    if (!*sound) *sound = ((ClSound)(mm_base + 0x288830))(0x1d, 0, 1.0f, 1);
    sound[1] = cl_timing(0xecafa0);
    return 0;
}


static void cl_charm_start(uint8_t *anim, uint64_t effect, uint32_t item) {
    ClStartCharm start = (ClStartCharm)(mm_base + 0x536030);
    memset(&cl_sequence, 0, sizeof cl_sequence);
    if (!cl_is_charm((uint16_t)item) || (uint32_t)effect != 2) {
        start(anim, effect, item);
        return;
    }
    start(anim, 0, item);
    cl_sequence.controller = anim;
    cl_prepare_fill(anim, (uint16_t)item);
}

static void cl_charm_tick(uint8_t *anim) {
    if (cl_sequence.controller != anim) {
        ((ClController)(mm_base + 0x536270))(anim);
        return;
    }
    uint8_t *screen = *(uint8_t **)(anim + 0x18);
    ClMotion play = (ClMotion)(mm_base + 0x529740);
    if (!cl_sequence.motion) {
        if (screen && !cl_fill_tick(screen)) return;
        /* The parent menu has now finished accepting the confirmation.
         * Consume through the game exactly once, even with fast-forward. */
        int up = cl_confirm(*(uint8_t **)(anim + 0x10), anim);
        if (up && screen && *(void **)(screen + 0x780)) {
            cl_sequence.motion = CL_MOTION_RISE;
            play(screen, CL_MOTION_RISE);
            return;
        }
    } else if (screen && *(void **)(screen + 0x780)) {
        /* Wait for each clip just as the stock charm controller does.
         * Bound the wait for modded sprites lacking the end flag. */
        if (++cl_sequence.ticks < 90 && !((ClMotionDone)(mm_base + 0x52b6d0))(screen)) return;
        if (cl_sequence.motion == CL_MOTION_RISE) {
            cl_sequence.motion = CL_MOTION_LAND;
            cl_sequence.ticks = 0;
            play(screen, CL_MOTION_LAND);
            return;
        }
    }
    if (cl_sequence.motion) mm_log("Class XP charm: sprite sequence complete.\r\n");
    memset(&cl_sequence, 0, sizeof cl_sequence);
    /* Rebuild the menu, restore idle, clear both callbacks and unlock input. */
    ((ClController)(mm_base + 0x535920))(anim);
}


/* Replaces the header's "set LV number" call (0x52BCE3). The stub passes the
 * screen (rbx) and the unit (r12); the preview unit (r14, Class Change) goes
 * through a global. */
static uint64_t cl_header_lv(void *widget, int value, uint8_t *screen, uint8_t *character) {
    uint64_t result = ((ClSetNumber)(mm_base + 0x268A30))(widget, value);
    uint8_t *preview = cl_header_preview;
    cl_header_preview = NULL;
    cl_fill_header(screen, character, preview, value);
    return result;
}

static void cl_install_header(void) {
    unsigned char *site = mm_base + 0x52BCE3;
    int32_t rel;
    memcpy(&rel, site + 1, 4);
    if (site[0] != 0xE8 || 0x52BCE3 + 5 + rel != 0x268A30) {
        mm_log("Class levels: unit header code changed; class row not filled.\r\n");
        return;
    }
    unsigned char *stub = mm_near_page();
    if (!stub) return;
    unsigned char *p = stub;
    uint64_t global = (uint64_t)(uintptr_t)&cl_header_preview;
    *p++ = 0x48; *p++ = 0xB8; memcpy(p, &global, 8); p += 8;    /* mov rax, &cl_header_preview */
    *p++ = 0x4C; *p++ = 0x89; *p++ = 0x30;                       /* mov [rax], r14 */
    *p++ = 0x49; *p++ = 0x89; *p++ = 0xD8;                       /* mov r8, rbx */
    *p++ = 0x4D; *p++ = 0x89; *p++ = 0xE1;                       /* mov r9, r12 */
    mm_abs_jump(p, (void *)cl_header_lv);
    FlushInstructionCache(GetCurrentProcess(), stub, 64);
    unsigned char patch[5] = {0xE8};
    rel = (int32_t)(stub - (site + 5));
    memcpy(patch + 1, &rel, 4);
    if (!mm_write(site, patch, 5)) mm_log("Class levels: unit header patch failed.\r\n");
}

static int mm_install_class_levels(const wchar_t *config) {
    if (!GetPrivateProfileIntW(L"ClassLevels", L"Enabled", 0, config)) return 0;
    int rate = (int)GetPrivateProfileIntW(L"ClassLevels", L"XpRate", 15, config);
    cl_rate = rate < 0 ? 0 : rate > 1000 ? 1000 : (unsigned)rate;
    int catch_up = (int)GetPrivateProfileIntW(L"ClassLevels", L"CatchUpRate", (int)cl_rate, config);
    cl_catch_up_rate = catch_up < 0 || catch_up > 1000 ? cl_rate : (unsigned)catch_up;
    cl_active_at_character_level = GetPrivateProfileIntW(L"ClassLevels", L"ActiveClassAtCharacterLevel", 1, config) != 0;
    static const struct { unsigned site, target; unsigned char reg; void *hook; } sites[] = {
        {0x3f0ac1, 0x3f3da0, 0, (void *)cl_skill_card},
        {0x3f0ba0, 0x3f3da0, 0, (void *)cl_skill_card},
        {0x3f0f16, 0x3f3da0, 0, (void *)cl_skill_card},
        {0x3f2d10, 0x3f3da0, 0, (void *)cl_skill_card},
        {0x3f30a8, 0x3f3da0, 0, (void *)cl_skill_card},
        {0x37220c, 0x4584b0, 0, (void *)cl_plan_shares},   /* eligible units before the level filter */
        {0x372374, 0x31c0b0, 0, (void *)cl_distribute},    /* clear prior battle */
        {0x47bb97, 0x47f900, 0, (void *)cl_result_fill},   /* before list snapshot */
        {0x47ff4a, 0x480bf0, 0, (void *)cl_result_tick},
        {0x47ff6e, 0x480bf0, 0, (void *)cl_result_tick},
        {0x480086, 0x47f900, 0, (void *)cl_result_finish},
        {0x52fa1f, 0x52ee20, 0, (void *)cl_charm_check},   /* Charm menu restrictions */
        {0x52ff9d, 0x43fef0, 0, (void *)cl_item},          /* hovered private copy */
        {0x5361a7, 0x43fef0, 0, (void *)cl_item},          /* animation private copy */
        {0x320418, 0x43fef0, 0, (void *)cl_item},          /* confirmed army use */
        {0x5307eb, 0x536030, 0, (void *)cl_charm_start},   /* Charm controller tail jump */
        {0x4e6391, 0x536270, 0, (void *)cl_charm_tick},    /* active Charm controller update */
        {0x31c105, 0x43fe50, 0, (void *)cl_award},          /* battle XP share */
        {0x441a88, 0x43f2e0, 1, (void *)cl_learn_hook},      /* level-up: unit in r13 */
        {0x44141f, 0x43f2e0, 2, (void *)cl_refresh_hook},    /* refresh: unit in rbp */
        {0x44070f, 0x43f2e0, 3, (void *)cl_preview_hook},    /* preview: unit in rdi */
        {0x440658, 0x43f2b0, 4, (void *)cl_preview_owns},    /* preview "owns now": class record in rbx */
        {0x44022d, 0x43df70, 0, (void *)cl_after_load},      /* load kept levels */
        {0x440234, 0x43e8b0, 0, (void *)cl_after_old_load},  /* old save: cleared */
        {0x31bfa2, 0x43fe50, 0, (void *)cl_after_create_xp}, /* new unit above level 1 */
        {0x31bfb1, 0x4413e0, 0, (void *)cl_after_create},    /* new level-1 unit */
    };
    /* mov r9, r13 / rbp / rdi for skill learning, rbx for the preview class record */
    static const unsigned char movs[][3] = {
        {0x4d,0x89,0xe9},{0x49,0x89,0xe9},{0x49,0x89,0xf9},{0x49,0x89,0xd9}
    };
    const unsigned count = sizeof sites / sizeof sites[0];
    for (unsigned i = 0; i < count; i++) {
        const unsigned char *at = mm_base + sites[i].site;
        int32_t rel;
        memcpy(&rel, at + 1, 4);
        unsigned opcode = (sites[i].site == 0x5307eb || sites[i].site == 0x3f30a8) ? 0xE9 : 0xE8;
        if (at[0] != opcode || sites[i].site + 5 + rel != sites[i].target) {
            mm_log("Class levels: unsupported code at a hook site; disabled.\r\n");
            return 0;
        }
    }
    unsigned char *relay = mm_near_page();
    if (!relay) { mm_log("Class levels: no relay page; disabled.\r\n"); return 0; }
    cl_add_xp = (ClAddXp)(mm_base + 0x43fe50);
    cl_learn = (ClLearn)(mm_base + 0x43f2e0);
    cl_load_kept = (ClLoadKept)(mm_base + 0x43df70);
    cl_clear_kept = (ClClearKept)(mm_base + 0x43e8b0);
    cl_refresh = (ClRefresh)(mm_base + 0x4413e0);
    unsigned char original[sizeof sites / sizeof sites[0]][5];
    for (unsigned i = 0; i < count; i++) {
        unsigned char *stub = relay + i * 32, *p = stub;
        if (sites[i].reg) {
            memcpy(p, movs[sites[i].reg - 1], 3);
            p += 3;
        }
        mm_abs_jump(p, sites[i].hook);
        memcpy(original[i], mm_base + sites[i].site, 5);
    }
    FlushInstructionCache(GetCurrentProcess(), relay, count * 32);
    for (unsigned i = 0; i < count; i++) {
        unsigned char patch[5] = {original[i][0]};
        int32_t rel = (int32_t)((relay + i * 32) - (mm_base + sites[i].site + 5));
        memcpy(patch + 1, &rel, 4);
        if (!mm_write(mm_base + sites[i].site, patch, 5)) {
            for (unsigned j = 0; j <= i; j++) mm_write(mm_base + sites[j].site, original[j], 5);
            mm_log("Class levels: patch failed; hooks rolled back.\r\n");
            return 0;
        }
    }
    cl_install_header();
    char line[256];
    snprintf(line, sizeof line, "Class levels enabled (charms 1727-1731, class-only charm motion, capped class XP, results, XP rate %u%%, catch-up %u%%, active at character level: %s, learned skills follow class levels).\r\n",
             cl_rate, cl_catch_up_rate, cl_active_at_character_level ? "on" : "off");
    mm_log(line);
    return 1;
}
