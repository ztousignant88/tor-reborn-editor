static int loadout_collect_special_skills(uint16_t *out, const uint8_t *unit) {
    return loadout_collect_skills(out, unit, (LoadoutSkillCollector)(mm_base + 0x3c0880));
}

/* The three stock passive-stat calculators (0x3898b0, 0x38aaf0, 0x38b7c0; the
 * only slot loops that match skills this way) find a skill in row 0 of their
 * battle-data table (entry 19, 20 or 21: skill id * 100 per column) and add the
 * same column of the value row times the slot's multiplier. The relays pass both
 * rows as the native code holds them, plus layout = column offset | count << 16.
 * Matching against the value row instead let values like 5000 read as skill 50
 * (Resist Shackle) and add 5000 * multiplier to the stat. */
static int loadout_passive_keys_valid(const uint8_t *keys, unsigned bytes) {
    static const uint32_t tables[] = {0xd683a0, 0xd683a8, 0xd683b0};
    for (unsigned t = 0; t < sizeof(tables) / sizeof(*tables); ++t) {
        const uint8_t *table;
        memcpy(&table, mm_base + tables[t], sizeof(table));
        if (!table) continue;
        int32_t start, stride;
        memcpy(&start, table + 8, sizeof(start));
        memcpy(&stride, table + 12, sizeof(stride));
        const uint8_t *row0 = table + start;
        if (keys >= row0 && keys + bytes <= row0 + stride) return 1;
    }
    return 0;
}

static int loadout_extra_passive_bonus(const void *actor, const uint8_t *key_row, const uint8_t *value_row,
                                       uint32_t layout) {
    const unsigned column = layout & 0xffff, count = layout >> 16;
    if (!key_row || !value_row || !count || count > 16) return 0;
    const uint8_t *keys = key_row + column, *values = value_row + column;
    if (!loadout_passive_keys_valid(keys, count * 2)) return 0;
    typedef struct { const uint8_t *unit; uint8_t blocked; } UnitView;
    typedef UnitView *(*GetUnit)(const void *, UnitView *);
    typedef uint16_t (*GetSkill)(const uint8_t *, unsigned);
    typedef int (*GetMultiplier)(const uint8_t *, unsigned);
    UnitView storage;
    const UnitView *view = ((GetUnit)(mm_base + 0x3418c0))(actor, &storage);
    if (view->blocked) return 0;
    /* Equipment skills ([EquipmentSkills]) share this relay; it may run without the
     * eight-slot runtime, so the extra bank only counts while that runtime is active. */
    const int items = ssk_item_passive_bonus(view->unit, keys, values, count);
    if (!ssk_loadout_active || !loadout_has_extension(view->unit)) return items;

    const GetSkill skill_at = (GetSkill)(mm_base + 0x333690);
    const GetMultiplier multiplier_at = (GetMultiplier)(mm_base + 0x333850);
    uint8_t copy[LOADOUT_CORE_PREFIX];
    loadout_copy_extra_skills(copy, view->unit);
    int sum = 0;
    for (unsigned i = 0; i < LOADOUT_STOCK; ++i) {
        const uint16_t id = skill_at(copy, i);
        if (!id) continue;
        for (unsigned col = 0; col < count; ++col) {
            int16_t key, value;
            memcpy(&key, keys + 2 * col, sizeof(key));
            if (key / 100 != id) continue;
            memcpy(&value, values + 2 * col, sizeof(value));
            sum += value * multiplier_at(copy, i);
            break;
        }
    }
    return sum + items;
}

static void loadout_collect_automatic(void *actions, const uint8_t *unit) {
    typedef void (*Collect)(void *, const uint8_t *);
    const Collect collect = (Collect)(mm_base + 0x44c790);
    collect(actions, unit);
    if (ssk_loadout_active && loadout_has_extension(unit)) {
        /* The stock builder also consults the status queue at unit+0x11a.
         * It bounds the shared result at 14 entries and skips duplicate IDs. */
        uint8_t copy[0x126];
        memcpy(copy, unit, sizeof(copy));
        memcpy(copy + LOADOUT_SKILL_AT, unit + LOADOUT_FIRST_EXTRA, LOADOUT_STOCK * LOADOUT_SKILL_SIZE);
        memcpy(copy + LOADOUT_SPELL_AT, unit + LOADOUT_EXTRA_SPELL_AT, 2 * LOADOUT_STOCK);
        collect(actions, copy);
    }
    /* Equipment skills ([EquipmentSkills]) share this hook. */
    ssk_item_automatic(actions, unit);
}

/* Victory (0x440E10 -> 0x3322E0 -> 0x448100) lists the unit's weapon-skill
 * ranks in a 4-entry stack buffer while scanning all ten records at +0xc0.
 * Extra skills, extra spellbook IDs and the signature then overflow it (stack
 * cookie fast-fail at exe+0x55035C). Rebuild the list from real skill slots. */
static uint32_t loadout_victory_weapon_ranks(const uint8_t *unit, void *out) {
    typedef struct { const uint32_t *entries; uint32_t count; } Span;
    typedef uint32_t (*Apply)(void *, uint16_t, Span *);
    const uint8_t *table;
    memcpy(&table, mm_base + 0xd682f8, sizeof(table));
    if (!table) return 0;
    int32_t rows, start, stride;
    memcpy(&rows, table + 4, 4);
    memcpy(&start, table + 8, 4);
    memcpy(&stride, table + 12, 4);
    uint32_t entries[LOADOUT_SLOTS];
    uint32_t count = 0;
    for (unsigned slot = 0; slot < LOADOUT_SLOTS; ++slot) {
        const uint8_t *record = loadout_skill_at(unit, slot);
        if (!record) break;
        const uint16_t id = loadout_word(record);
        if (!id || id >= (uint32_t)rows) continue;
        const uint8_t row = table[start + (int64_t)id * stride + 6];
        if (row) entries[count++] = (uint32_t)row | (uint32_t)record[2] << 16;
    }
    if (!count) return 0;
    Span span = {entries, count};
    return ((Apply)(mm_base + 0x3bfff0))(out, unit[0x49], &span);
}

static void loadout_restrict_spellbooks(uint8_t *books, unsigned class_id) {
    typedef void (*Restrict)(uint8_t *, unsigned);
    const Restrict restrict_books = (Restrict)(mm_base + 0x43fb50);
    restrict_books(books, class_id);
    uint8_t *unit = books - LOADOUT_SPELL_AT;
    if (loadout_has_extension(unit)) restrict_books(unit + LOADOUT_EXTRA_SPELL_AT, class_id);
}

static uint16_t loadout_raw_skill(const uint8_t *status, unsigned slot) {
    const uint8_t *record = loadout_skill_at(status - (LOADOUT_SKILL_AT - 2), slot);
    return record ? loadout_word(record) : 0;
}

static void loadout_clear_skill_record(uint8_t *status, unsigned slot) {
    uint8_t *unit = status - (LOADOUT_SKILL_AT - 2);
    if (slot >= LOADOUT_STOCK && !loadout_has_extension(unit)) return;
    const uint8_t empty[LOADOUT_SKILL_SIZE] = {0};
    loadout_set_skill(unit, slot, empty);
}

enum { LOADOUT_SKILL_HEADER = LOADOUT_SKILL_AT - 2 };

static uint8_t loadout_has_skill_family(const uint8_t *status, uint16_t id) {
    typedef uint8_t (*Check)(const uint8_t *, uint16_t);
    const Check check = (Check)(mm_base + 0x4488e0);
    if (check(status, id)) return 1;
    const uint8_t *unit = status - LOADOUT_SKILL_HEADER;
    /* Membership checks only inspect record IDs, so no header is read. */
    return loadout_has_extension(unit) && check(status + LOADOUT_STOCK * LOADOUT_SKILL_SIZE, id);
}

static uint8_t loadout_has_active_skill(const uint8_t *status) {
    typedef uint8_t (*Check)(const uint8_t *);
    const Check check = (Check)(mm_base + 0x448890);
    if (check(status)) return 1;
    const uint8_t *unit = status - LOADOUT_SKILL_HEADER;
    return loadout_has_extension(unit) && check(status + LOADOUT_STOCK * LOADOUT_SKILL_SIZE);
}

static uint8_t loadout_has_book(const uint8_t *books, uint16_t book) {
    typedef uint8_t (*Check)(const uint8_t *, uint16_t);
    const Check check = (Check)(mm_base + 0x43f9f0);
    if (check(books, book)) return 1;
    const uint8_t *unit = books - LOADOUT_SPELL_AT;
    return loadout_has_extension(unit) && check(unit + LOADOUT_EXTRA_SPELL_AT, book);
}

static uint8_t *loadout_skill_details(const uint8_t *status, uint8_t *result, uint16_t id,
                                     const void *identity, int roster_slot, const void *learned) {
    typedef uint8_t *(*Get)(const uint8_t *, uint8_t *, uint16_t, const void *, int, const void *);
    const Get get = (Get)(mm_base + 0x448200);
    get(status, result, id, identity, roster_slot, learned);
    const uint8_t *unit = status - LOADOUT_SKILL_HEADER;
    if (result[0] || !loadout_has_extension(unit)) return result;
    uint8_t extra[2 + LOADOUT_STOCK * LOADOUT_SKILL_SIZE];
    memcpy(extra, status, 2);
    memcpy(extra + 2, unit + LOADOUT_FIRST_EXTRA, sizeof(extra) - 2);
    return get(extra, result, id, identity, roster_slot, learned);
}

/* The rank check at 333730 and the has-skill check at 3345E0 (steps, climbing,
 * wading, walking on water) read status from a full character. Other
 * callers of 448200 can have temporary four-record banks and must not
 * see battle-only traits. Preserve equipment and extended-slot results. */
static void rv_direct_skill(const uint8_t *unit, uint16_t id, uint8_t *result);
static uint8_t *loadout_battle_skill_details(const uint8_t *status, uint8_t *result, uint16_t id,
                                            const void *identity, int roster_slot, const void *learned) {
    typedef uint8_t *(*Get)(const uint8_t *, uint8_t *, uint16_t, const void *, int, const void *);
    Get get = ssk_loadout_active ? loadout_skill_details : (Get)(mm_base + 0x448200);
    uint8_t *out = get(status, result, id, identity, roster_slot, learned);
    if (out && !out[2]) rv_direct_skill(status - LOADOUT_SKILL_HEADER, id, out);
    return out;
}

static int8_t loadout_find_skill_slot(const uint8_t *status, uint16_t id,
                                     const void *identity, int roster_slot, const void *learned) {
    typedef int8_t (*Find)(const uint8_t *, uint16_t, const void *, int, const void *);
    const Find find = (Find)(mm_base + 0x448690);
    const int8_t stock = find(status, id, identity, roster_slot, learned);
    const uint8_t *unit = status - LOADOUT_SKILL_HEADER;
    if (stock >= 0 || !loadout_has_extension(unit)) return stock;

    uint8_t extra[2 + LOADOUT_STOCK * LOADOUT_SKILL_SIZE];
    memcpy(extra, status, 2);
    memcpy(extra + 2, unit + LOADOUT_FIRST_EXTRA, sizeof(extra) - 2);
    const int8_t found = find(extra, id, identity, roster_slot, learned);
    return found < 0 ? found : (int8_t)(found + LOADOUT_STOCK);
}

static unsigned loadout_rank_at(const uint8_t *status, unsigned slot) {
    typedef unsigned (*Get)(const uint8_t *, unsigned);
    const Get get = (Get)(mm_base + 0x448760);
    if (slot < LOADOUT_STOCK) return get(status, slot);
    if (slot >= LOADOUT_SLOTS || !loadout_has_extension(status - LOADOUT_SKILL_HEADER)) return 0;
    /* The native getter only reads the indexed record. Both banks are
     * contiguous, and the XP writer already accepts a slot index above 3. */
    return get(status + LOADOUT_STOCK * LOADOUT_SKILL_SIZE, slot - LOADOUT_STOCK);
}

static void loadout_save_weapon_ranks(void *rank_bank, const uint8_t *status) {
    typedef void (*Save)(void *, const uint8_t *);
    const Save save = (Save)(mm_base + 0x43f450);
    save(rank_bank, status);
    const uint8_t *unit = status - LOADOUT_SKILL_HEADER;
    if (loadout_has_extension(unit)) {
        save(rank_bank, status + LOADOUT_STOCK * LOADOUT_SKILL_SIZE);
    }
}

static void loadout_recheck_weapon_skills(uint8_t *status, const void *equipment) {
    typedef void (*Recheck)(uint8_t *, const void *);
    const Recheck recheck = (Recheck)(mm_base + 0x448b30);
    recheck(status, equipment);
    if (loadout_has_extension(status - LOADOUT_SKILL_HEADER)) {
        recheck(status + LOADOUT_STOCK * LOADOUT_SKILL_SIZE, equipment);
    }
}

typedef struct {
    uint8_t levels, count;
    uint16_t finishers[4];
} LoadoutSkillRewards;

static LoadoutSkillRewards *loadout_weapon_skill_rewards(
    uint8_t *status, LoadoutSkillRewards *result, const void *identity, int roster_slot, const void *learned) {
    typedef LoadoutSkillRewards *(*Update)(uint8_t *, LoadoutSkillRewards *, const void *, int, const void *);
    const Update update = (Update)(mm_base + 0x447750);
    update(status, result, identity, roster_slot, learned);
    uint8_t *unit = status - LOADOUT_SKILL_HEADER;
    if (!loadout_has_extension(unit)) return result;

    uint8_t extra[2 + LOADOUT_STOCK * LOADOUT_SKILL_SIZE];
    memcpy(extra, status, 2);
    memcpy(extra + 2, unit + LOADOUT_FIRST_EXTRA, sizeof(extra) - 2);
    LoadoutSkillRewards earned = {0};
    update(extra, &earned, identity, roster_slot, learned);
    memcpy(unit + LOADOUT_FIRST_EXTRA, extra + 2, sizeof(extra) - 2);
    result->levels += earned.levels;
    for (unsigned i = 0; i < earned.count && result->count < 4; ++i) {
        result->finishers[result->count++] = earned.finishers[i];
    }
    return result;
}

static void loadout_swap_skill_records(uint8_t *left, uint8_t *right) {
    typedef void (*Swap)(uint8_t *, uint8_t *);
    ((Swap)(mm_base + 0x447bb0))(left, right);
    uint8_t *left_unit = left - LOADOUT_SKILL_HEADER;
    uint8_t *right_unit = right - LOADOUT_SKILL_HEADER;
    if (!(loadout_has_extension(left_unit) || loadout_has_extension(right_unit)) ||
        !loadout_can_extend(left_unit) || !loadout_can_extend(right_unit)) return;
    uint8_t saved[LOADOUT_STOCK * LOADOUT_SKILL_SIZE];
    memcpy(saved, left_unit + LOADOUT_FIRST_EXTRA, sizeof(saved));
    for (unsigned i = 0; i < LOADOUT_STOCK; ++i) {
        loadout_set_skill(left_unit, LOADOUT_STOCK + i, right_unit + LOADOUT_FIRST_EXTRA + i * LOADOUT_SKILL_SIZE);
        loadout_set_skill(right_unit, LOADOUT_STOCK + i, saved + i * LOADOUT_SKILL_SIZE);
    }
}

typedef struct {
    uint16_t type, effect, target, secondary;
    uint32_t availability;
} LoadoutAIAction;

static int loadout_ai_spells(const void *context, LoadoutAIAction *out, int capacity) {
    typedef int (*Native)(const void *, LoadoutAIAction *, int);
    typedef uint8_t (*CanUse)(const uint8_t *, uint16_t);
    typedef void (*BuildAction)(LoadoutAIAction *, uint16_t);
    typedef uint32_t (*Availability)(const LoadoutAIAction *, const uint8_t *, const void *, uint8_t, uint8_t);
    int count = ((Native)(mm_base + 0x3c24a0))(context, out, capacity);
    if (count < 0 || count >= capacity) return count;

    const uint8_t *actor;
    memcpy(&actor, context, sizeof(actor));
    const uint8_t *unit = actor + 0x138;
    if (!loadout_has_extension(unit)) return count;

    const void *battle;
    memcpy(&battle, actor + 0x728, sizeof(battle));
    uint16_t effects[LOADOUT_STOCK];
    int extra = ((LoadoutSpellCollector)(mm_base + 0x43f910))(unit + LOADOUT_EXTRA_SPELL_AT, effects);
    for (int i = 0; i < extra && count < capacity; ++i) {
        const uint16_t effect = effects[i];
        int existing = 0;
        while (existing < count && out[existing].effect != effect) ++existing;
        if (existing < count || !((CanUse)(mm_base + 0x4466e0))(actor + 0x1d8, effect)) continue;

        LoadoutAIAction action = {0};
        ((BuildAction)(mm_base + 0x3c1520))(&action, effect);
        const uint32_t availability = ((Availability)(mm_base + 0x3c0a80))(&action, actor, battle, 1, 1);
        if (availability != 0 && availability != 7) continue;
        action.availability = availability;
        out[count++] = action;
    }
    return count;
}
