/* Equipment second granted skill (armament byte 0x47) on the item card.
 *
 * The item tab of pt_item_info (0x3F5BC0, Battle Ability part at 0x3F604D) shows the
 * second slot instead of Battle Ability and sets its icon with 0x2BE350, the skill-list
 * row filler. That routine looks up child pieces (icon, learn_badge, ...) the card's icon
 * does not have and calls through them without a null check, so any value crashes the
 * page. This module:
 *  - makes the tab always draw Battle Ability the normal way (jump at 0x3F60C1);
 *  - after the tab is drawn (call 0x3F5BC0 at 0x3F4476), fills the second spot of the
 *    Battle Ability row (pieces 1790-1792 added by second_skill_layout.py) with the second
 *    skill, or the first spot when the item has no Battle Ability.
 * The copied name keeps the original help row; 0x263340 tags it with the skill number,
 * as the game does for the first spot, so F1 shows that skill's help.
 * The small status icon row (Counterattack I-IV, Parry I-IV: skill +0x60) is built by
 * 0x332050, which reads only Battle Ability. The module wraps its first step (call
 * 0x3A1810 at 0x33206C, the 7 equipped items) and adds the second-slot skills of those
 * items and of 0x331AB0's item before the game sorts the list.
 * The second slot is widened to 16 bits (bytes 0x47-0x48; 0x48 is zero in every stock row)
 * by changing the game's twelve byte reads of +0x47 to word reads.
 * Equipment skills ([EquipmentSkills], separate switch): items also grant Support,
 * Automatic and Passive skills that have no rank category, through the passive-stat
 * tables, the Automatic list and the family tier check (0x331750). Within a tier group
 * (same family or exclusion group) only the highest skill number counts.
 * Research: MonsterTactics docs/research/equipment_second_skill_2026-12-14. */

#include "expanded_loadout_storage.h"

static int ssk_wide;          /* second slot read as 16 bits */
static int ssk_item_skills;   /* [EquipmentSkills] installed */
static int ssk_loadout_active; /* set by the eight-slot runtime once its hooks are in */

#define SSK_SKIP_SITE 0x3F60C1u   /* je 0x3F61B5: skip the second-slot branch */
#define SSK_TAB_SITE 0x3F4476u    /* call 0x3F5BC0: item tab */
#define SSK_TAB 0x3F5BC0u
#define SSK_KEYS 0x68F5B0u        /* widget keys, two per entry: [entry + 4 * instance] */
#define SSK_BOX 0x470u            /* grp_info_07_other_03_item (1356) */
#define SSK_NAME 0x478u           /* txt_info_07_other_03_item (1357) */
#define SSK_ICON 0x480u           /* icon_info_07_other_03_item (1672) */
/* Keys are CRC32("<screen node>_<part node>"). For equal-length ids the XOR between two
 * part nodes does not depend on the screen node (1063 Unit Details, 1568 shop). */
#define SSK_BOX_COPY 0x42DF42E5u  /* 1356 -> 1790 */
#define SSK_NAME_COPY 0x42DF42E5u /* 1357 -> 1791 */
#define SSK_ICON_COPY 0x9F4147B9u /* 1672 -> 1792 */

#define SSK_STATUS_SITE 0x33206Cu  /* call 0x3A1810: Battle Ability status icons of the 7 items */
#define SSK_STATUS 0x3A1810u
#define SSK_STATUS_EXTRA 0x331AB0u /* the item 0x332050 reads after the 7 */
#define SSK_STATUS_LIMIT 13        /* 14 six-byte entries (count at +0x54); the game adds a movement icon later */

typedef void *(*SskFind)(void *, uint32_t);
typedef void *(*SskSkillName)(void *, unsigned);
typedef void (*SskSetText)(void *, void *, unsigned char, unsigned char);
typedef void (*SskSetIndex)(void *, unsigned);
typedef const char *(*SskIconName)(unsigned);
typedef void (*SskSetImage)(void *, const char *);
typedef void (*SskTab)(uint8_t *, void *);

static unsigned ssk_second(const uint8_t *gear) {
    return ssk_wide ? es_word(gear + 0x47) : gear[0x47];
}

static int ssk_widget(void *widget) {
    return widget && widget != (void *)(mm_base + 0xc98880) && mm_readable(widget, 0x48);
}

static void ssk_visible(void *widget, int show) {
    if (!ssk_widget(widget)) return;
    void **vtable = *(void ***)widget;
    if (!mm_readable(vtable, 16)) return;
    ((void (*)(void *, unsigned char, unsigned char))vtable[1])(widget, (unsigned char)(show != 0), 1);
}

/* The Battle Ability icon route (0x3F6297): skill +0x60, then +0x64 as a status icon,
 * then the plain skill icon. */
static const char *ssk_icon_name(unsigned skill) {
    EsTable skills = es_table(0xd682f8, 0x66);
    if (!skills.rows || skill >= skills.count) return NULL;
    const uint8_t *row = skills.rows + (size_t)skill * skills.stride;
    unsigned special = row[0x60] ? row[0x60] : row[0x64];
    if (special) return ((SskIconName)(mm_base + 0x2BE0E0))(special);
    return ((SskIconName)(mm_base + 0x2BE050))(skill);
}

static int ssk_fill(void *box, void *name, void *icon, unsigned skill) {
    if (!ssk_widget(box) || !ssk_widget(name) || !ssk_widget(icon)) return 0;
    EsTable skills = es_table(0xd682f8, 0x66);
    if (!skills.rows || !skill || skill >= skills.count) return 0;
    const char *picture = ssk_icon_name(skill);
    void *text = ((SskSkillName)(mm_base + 0x2D45D0))(mm_base + 0xD68290, skill);
    if (!picture || !text) return 0;
    ssk_visible(box, 1);
    ssk_visible(name, 1);
    ((SskSetText)(mm_base + 0x2634F0))(name, text, 1, 1);
    ((SskSetIndex)(mm_base + 0x263340))(name, skill);
    ((SskSetImage)(mm_base + 0x2698B0))(icon, picture);
    ssk_visible(icon, 1);
    return 1;
}

static void ssk_item_tab(uint8_t *card, void *page) {
    ((SskTab)(mm_base + SSK_TAB))(card, page);
    if (!mm_readable(card, 0xa90)) return;
    int instance;
    memcpy(&instance, card + 0x230, sizeof instance);
    if (instance < 0 || instance > 1) return;
    uint32_t box_key, name_key, icon_key;
    memcpy(&box_key, mm_base + SSK_KEYS + SSK_BOX + 4 * instance, 4);
    memcpy(&name_key, mm_base + SSK_KEYS + SSK_NAME + 4 * instance, 4);
    memcpy(&icon_key, mm_base + SSK_KEYS + SSK_ICON + 4 * instance, 4);
    SskFind find = (SskFind)(mm_base + 0x266360);
    void *pieces = card + 0x110;
    void *box2 = find(pieces, box_key ^ SSK_BOX_COPY);
    const uint8_t *item = *(const uint8_t **)(card + 0xa88);
    unsigned second = 0, ability = 0;
    if (mm_readable(item, 0x8a)) {
        second = ssk_second(item);
        ability = es_word(item + 0x88);
    }
    int shown = 0;
    if (second && ability) {
        shown = ssk_fill(box2, find(pieces, name_key ^ SSK_NAME_COPY), find(pieces, icon_key ^ SSK_ICON_COPY), second);
    } else if (second) {
        /* Only the second slot: use the first spot so the row has no gap. */
        ssk_fill(find(pieces, box_key), find(pieces, name_key), find(pieces, icon_key), second);
    }
    if (!shown) ssk_visible(box2, 0);
}

typedef void (*SskStatus)(uint8_t *, uint8_t *);
typedef uint16_t (*SskExtraItem)(uint8_t *);
typedef void *(*SskGearManager)(void);
typedef const uint8_t *(*SskGearRow)(void *, uint16_t);

/* Same entry and duplicate rule as the game's Battle Ability pass (0x3A1840):
 * {icon +0x60, +0x61, skill u16, 0, 0}, skipped when an entry has the same first two bytes. */
static void ssk_status_add(uint8_t *list, unsigned item, EsTable skills) {
    if (!item) return; /* same ids as the game's pass; 0x2E6AB0 maps them to rows */
    void *manager = ((SskGearManager)(mm_base + 0x2e6f20))();
    const uint8_t *gear = manager ? ((SskGearRow)(mm_base + 0x2e6ab0))(manager, (uint16_t)item) : NULL;
    if (!mm_readable(gear, 0x49)) return;
    unsigned skill = ssk_second(gear);
    if (!skill || skill >= skills.count) return;
    const uint8_t *row = skills.rows + (size_t)skill * skills.stride;
    uint8_t icon = row[0x60], kind = row[0x61];
    int count = (int8_t)list[0x54];
    if (!icon || count < 0 || count >= SSK_STATUS_LIMIT) return;
    for (int i = 0; i < count; i++)
        if (list[6 * i] == icon && list[6 * i + 1] == kind) return;
    uint8_t *entry = list + 6 * count;
    entry[0] = icon;
    entry[1] = kind;
    entry[2] = (uint8_t)skill;
    entry[3] = (uint8_t)(skill >> 8);
    entry[4] = 0;
    entry[5] = 0;
    list[0x54] = (uint8_t)(count + 1);
}

static void ssk_status_list(uint8_t *items, uint8_t *list) {
    ((SskStatus)(mm_base + SSK_STATUS))(items, list);
    if (!mm_readable(items, 14) || !mm_readable(list, 0x55)) return;
    EsTable skills = es_table(0xd682f8, 0x66);
    if (!skills.rows) return;
    for (int i = 0; i < 7; i++) ssk_status_add(list, es_word(items + 2 * i), skills);
    ssk_status_add(list, ((SskExtraItem)(mm_base + SSK_STATUS_EXTRA))(items - 0x54), skills);
}

/* Byte reads of armament +0x47 -> word reads (same lengths). The four item-list readers
 * also test and pass the value: test al,al -> test eax,eax; movzx ecx,al -> movzx ecx,ax. */
static const struct { uint32_t site; uint8_t size, before[6], after[6]; } ssk_widen[] = {
    {0x3337D2, 4, {0x0f,0xb6,0x48,0x47}, {0x0f,0xb7,0x48,0x47}},           /* has-skill */
    {0x33380B, 4, {0x0f,0xb6,0x50,0x47}, {0x0f,0xb7,0x50,0x47}},
    {0x334682, 4, {0x0f,0xb6,0x48,0x47}, {0x0f,0xb7,0x48,0x47}},           /* has-skill (2) */
    {0x3346BB, 4, {0x0f,0xb6,0x48,0x47}, {0x0f,0xb7,0x48,0x47}},
    {0x46D58F, 6, {0x0f,0xb6,0x40,0x47,0x84,0xc0}, {0x0f,0xb7,0x40,0x47,0x85,0xc0}},
    {0x46D597, 3, {0x0f,0xb6,0xc8}, {0x0f,0xb7,0xc8}},
    {0x46D59F, 4, {0x0f,0xb6,0x55,0x47}, {0x0f,0xb7,0x55,0x47}},
    {0x4CD7FC, 6, {0x0f,0xb6,0x40,0x47,0x84,0xc0}, {0x0f,0xb7,0x40,0x47,0x85,0xc0}},
    {0x4CD804, 3, {0x0f,0xb6,0xc8}, {0x0f,0xb7,0xc8}},
    {0x4CD80C, 4, {0x0f,0xb6,0x56,0x47}, {0x0f,0xb7,0x56,0x47}},
    {0x5159C4, 6, {0x0f,0xb6,0x40,0x47,0x84,0xc0}, {0x0f,0xb7,0x40,0x47,0x85,0xc0}},
    {0x5159CC, 3, {0x0f,0xb6,0xc8}, {0x0f,0xb7,0xc8}},
    {0x5159D4, 4, {0x0f,0xb6,0x55,0x47}, {0x0f,0xb7,0x55,0x47}},
    {0x5165B7, 6, {0x0f,0xb6,0x48,0x47,0x84,0xc9}, {0x0f,0xb7,0x48,0x47,0x85,0xc9}},
    {0x5165BF, 3, {0x0f,0xb6,0xd1}, {0x0f,0xb7,0xd1}},
    {0x5165CE, 4, {0x0f,0xb6,0x4e,0x47}, {0x0f,0xb7,0x4e,0x47}},
};

static int ssk_install_widen(void) {
    enum { COUNT = sizeof(ssk_widen) / sizeof(*ssk_widen) };
    for (unsigned i = 0; i < COUNT; ++i)
        if (memcmp(mm_base + ssk_widen[i].site, ssk_widen[i].before, ssk_widen[i].size)) return 0;
    unsigned done = 0;
    while (done < COUNT && mm_write(mm_base + ssk_widen[done].site, ssk_widen[done].after, ssk_widen[done].size)) ++done;
    if (done == COUNT) return 1;
    while (done--) mm_write(mm_base + ssk_widen[done].site, ssk_widen[done].before, ssk_widen[done].size);
    return 0;
}

/* ---- Equipment skills ---------------------------------------------------------------- */

/* Local scratch only. Allow two grants on eight items plus three per
 * earned trait. The engine's 14-entry automatic action list stays fixed. */
enum { SSK_ITEM_SKILLS = 16+3*6, SSK_UNIT_PREFIX = 0x118, SSK_AUTO_LIMIT = 14 };

typedef uint16_t (*SskSlotSkill)(const uint8_t *, unsigned);     /* 0x333690 */
typedef int (*SskSlotMultiplier)(const uint8_t *, unsigned);     /* 0x333850 */
typedef uint16_t (*SskFamilyTier)(const uint8_t *, uint16_t);    /* 0x331750 */
typedef int16_t (*SskStatusLevel)(const uint8_t *, unsigned);    /* 0x393D30 */

/* The skill table, checked once per table address: the stat, tier and Automatic hooks
 * run often (AI damage previews), and es_table queries the memory map each time. */
static EsTable ssk_skills(void) {
    static const uint8_t *seen;
    static EsTable cached;
    const uint8_t *table;
    memcpy(&table, mm_base + 0xd682f8, sizeof table);
    if (!table) return (EsTable){0};
    if (table != seen) {
        cached = es_table(0xd682f8, 0x66);
        seen = cached.rows ? table : NULL;
    }
    return cached;
}

static const uint8_t *ssk_skill_row(EsTable skills, unsigned skill) {
    return skill && skill < skills.count ? skills.rows + (size_t)skill * skills.stride : NULL;
}

/* Support, Automatic or Passive, and no rank category (weapon and lore ranks stay out). */
static int ssk_grantable(const uint8_t *row) {
    return row && (row[2] == 1 || row[2] == 5 || row[2] == 6) && row[7] == 0;
}

/* Tiers of one skill share a family (+0x58, Rampart Aura V has none) or an equip
 * exclusion group (+0x0D). */
static int ssk_same_group(const uint8_t *a, const uint8_t *b) {
    const uint16_t fa = es_word(a + 0x58), fb = es_word(b + 0x58);
    return (fa && fa == fb) || (a[0x0d] && a[0x0d] == b[0x0d]);
}

/* Grantable skills on the unit's equipment (the 7 items at +0x54 and 0x331AB0's item,
 * both slots), one per tier group: the highest number. */
static int rv_active(const uint8_t *);
static int rv_extra_skills(const uint8_t *, uint16_t *, int, EsTable);
static int ssk_unit_item_skills(const uint8_t *unit, uint16_t out[SSK_ITEM_SKILLS], EsTable skills) {
    if (!unit) return 0;
    if (!ssk_item_skills) return rv_extra_skills(unit, out, 0, skills);
    void *manager = ((SskGearManager)(mm_base + 0x2e6f20))();
    if (!manager) return 0;
    int n = 0;
    for (int i = 0; i < 8; ++i) {
        const unsigned item = i < 7 ? es_word(unit + 0x54 + 2 * i)
                                    : ((SskExtraItem)(mm_base + SSK_STATUS_EXTRA))((uint8_t *)unit);
        if (!item) continue;
        const uint8_t *gear = ((SskGearRow)(mm_base + 0x2e6ab0))(manager, (uint16_t)item);
        if (!gear) continue;
        const unsigned granted[2] = {es_word(gear + 0x88), ssk_second(gear)};
        for (int k = 0; k < 2; ++k) {
            const unsigned id = granted[k];
            const uint8_t *row = ssk_skill_row(skills, id);
            if (!ssk_grantable(row)) continue;
            int merged = 0;
            for (int j = 0; j < n && !merged; ++j) {
                if (out[j] == id) merged = 1;
                else if (ssk_same_group(row, ssk_skill_row(skills, out[j]))) {
                    if (id > out[j]) out[j] = (uint16_t)id;
                    merged = 1;
                }
            }
            if (!merged && n < SSK_ITEM_SKILLS) out[n++] = (uint16_t)id;
        }
    }
    return rv_extra_skills(unit, out, n, skills);
}

typedef struct { uint16_t id; int multiplier; } SskLearned;

/* The unit's usable slot skills as the stat calculators see them: the stock four, then
 * the extra bank when the eight-slot runtime is active. */
static int ssk_learned(const uint8_t *unit, SskLearned out[8]) {
    const SskSlotSkill skill_at = (SskSlotSkill)(mm_base + 0x333690);
    const SskSlotMultiplier multiplier_at = (SskSlotMultiplier)(mm_base + 0x333850);
    int n = 0;
    for (unsigned i = 0; i < LOADOUT_STOCK; ++i) {
        const uint16_t id = skill_at(unit, i);
        if (id) out[n++] = (SskLearned){id, multiplier_at(unit, i)};
    }
    if (ssk_loadout_active && loadout_has_extension(unit)) {
        uint8_t copy[SSK_UNIT_PREFIX];
        memcpy(copy, unit, sizeof(copy));
        memcpy(copy + LOADOUT_SKILL_AT, unit + LOADOUT_FIRST_EXTRA, LOADOUT_STOCK * LOADOUT_SKILL_SIZE);
        for (unsigned i = 0; i < LOADOUT_STOCK; ++i) {
            const uint16_t id = skill_at(copy, i);
            if (id) out[n++] = (SskLearned){id, multiplier_at(copy, i)};
        }
    }
    return n;
}

static int ssk_key_value(const uint8_t *keys, const uint8_t *values, unsigned count, unsigned skill, int *value) {
    for (unsigned col = 0; col < count; ++col) {
        int16_t key, v;
        memcpy(&key, keys + 2 * col, sizeof(key));
        if (key / 100 != (int)skill) continue;
        memcpy(&v, values + 2 * col, sizeof(v));
        *value = v;
        return 1;
    }
    return 0;
}

/* Added to the native passive-stat sum (0x3898B0, 0x38AAF0, 0x38B7C0). Unranked skills
 * count x1, as a learned one does. When the item's tier is higher than a learned skill
 * of the same group, the learned contribution is taken back out. */
static int ssk_item_passive_bonus(const uint8_t *unit, const uint8_t *keys, const uint8_t *values, unsigned count) {
    if (!unit || (!ssk_item_skills && !rv_active(unit))) return 0;
    const EsTable skills = ssk_skills();
    if (!skills.rows) return 0;
    uint16_t items[SSK_ITEM_SKILLS];
    const int n = ssk_unit_item_skills(unit, items, skills);
    if (!n) return 0;
    SskLearned learned[8];
    const int m = ssk_learned(unit, learned);
    int sum = 0;
    for (int i = 0; i < n; ++i) {
        const uint8_t *row = ssk_skill_row(skills, items[i]);
        int covered = 0, replace = -1;
        for (int j = 0; j < m; ++j) {
            const uint8_t *own = ssk_skill_row(skills, learned[j].id);
            if (!own || (learned[j].id != items[i] && !ssk_same_group(row, own))) continue;
            if (learned[j].id >= items[i]) covered = 1;
            else replace = j;
        }
        if (covered) continue;
        int value;
        if (ssk_key_value(keys, values, count, items[i], &value)) sum += value;
        if (replace >= 0 && ssk_key_value(keys, values, count, learned[replace].id, &value))
            sum -= value * learned[replace].multiplier;
    }
    return sum;
}

/* After the native Automatic list (0x44C790): {4, 0, skill, chance} entries, count at
 * +0x54, at most 14. Same gate and chance formula as the native skill pass. */
static void ssk_item_automatic(uint8_t *actions, const uint8_t *unit) {
    if (!actions || !unit || (!ssk_item_skills && !rv_active(unit))) return;
    /* The native list skips units with these state bits (0x44C7A9-0x44C7E3). */
    if ((unit[0x70] & 0x35) || (unit[0x71] & 0x48)) return;
    const EsTable skills = ssk_skills();
    if (!skills.rows) return;
    uint16_t items[SSK_ITEM_SKILLS];
    const int n = ssk_unit_item_skills(unit, items, skills);
    if (!n) return;
    /* Game rules row 0xD0 (0x44C95B), read the way the native list reads it. */
    const uint8_t *rules;
    memcpy(&rules, mm_base + 0xd68400, sizeof rules);
    uint32_t rule_count;
    int32_t rule_start, rule_stride;
    if (!rules) return;
    memcpy(&rule_count, rules + 4, sizeof rule_count);
    memcpy(&rule_start, rules + 8, sizeof rule_start);
    memcpy(&rule_stride, rules + 12, sizeof rule_stride);
    if (rule_count <= 0xd0) return;
    int16_t base;
    memcpy(&base, rules + rule_start + (ptrdiff_t)rule_stride * 0xd0, sizeof(base));
    for (int i = 0; i < n; ++i) {
        const uint8_t *row = ssk_skill_row(skills, items[i]);
        if (row[2] != 5) continue;
        int32_t count;
        memcpy(&count, actions + 0x54, sizeof(count));
        if (count < 0 || count > SSK_AUTO_LIMIT) return;
        int slot = -1, skip = 0;
        for (int e = 0; e < count && !skip; ++e) {
            const uint8_t *entry = actions + 6 * e;
            if (entry[0] != 4) continue;
            const uint16_t have = es_word(entry + 2);
            const uint8_t *own = ssk_skill_row(skills, have);
            if (have == items[i]) skip = 1;
            else if (own && ssk_same_group(row, own)) {
                if (have > items[i]) skip = 1;
                else slot = e;
            }
        }
        if (skip) continue;
        if (slot < 0) {
            if (count >= SSK_AUTO_LIMIT) continue;
            slot = count++;
            memcpy(actions + 0x54, &count, sizeof(count));
        }
        const int16_t level = ((SskStatusLevel)(mm_base + 0x393d30))(unit + 0x11a, 0xe);
        const uint16_t chance = (uint16_t)(base * level + row[0x0f]);
        uint8_t *entry = actions + 6 * slot;
        entry[0] = 4;
        entry[1] = 0;
        memcpy(entry + 2, &items[i], 2);
        memcpy(entry + 4, &chance, 2);
    }
}

/* Position of a skill among the tiers of its group (1 for Rampart Aura I, 5 for V). */
static unsigned ssk_tier(EsTable skills, unsigned skill, const uint8_t *row) {
    unsigned tier = 1;
    for (unsigned id = 1; id < skill; ++id) {
        const uint8_t *other = ssk_skill_row(skills, id);
        if (other && ssk_same_group(row, other)) ++tier;
    }
    return tier;
}

/* 0x331750(unit, skill): the tier the unit has in the skill's family (Rampart Aura,
 * Sanctuary, Constitution, Insight, Pincer Attack, ...). Items raise it to their tier. */
static uint16_t ssk_family_tier(const uint8_t *unit, uint16_t skill) {
    uint16_t tier = ((SskFamilyTier)(mm_base + 0x331750))(unit, skill);
    if (!unit || (!ssk_item_skills && !rv_active(unit))) return tier;
    const EsTable skills = ssk_skills();
    const uint8_t *want = ssk_skill_row(skills, skill);
    if (!want) return tier;
    uint16_t items[SSK_ITEM_SKILLS];
    const int n = ssk_unit_item_skills(unit, items, skills);
    for (int i = 0; i < n; ++i) {
        const uint8_t *row = ssk_skill_row(skills, items[i]);
        if (items[i] != skill && !ssk_same_group(row, want)) continue;
        const unsigned t = ssk_tier(skills, items[i], row);
        if (t > tier) tier = (uint16_t)t;
    }
    return tier;
}

/* 0x3C19A0(action, class, sub) is the class skill-list test in the usability check
 * 0x3C0900 (first call at 0x3C0975). Automatic skills rolled from the list must pass it,
 * so a granted skill the unit's class can't learn never fired (Berserk on a Magebane
 * Band, round 5). Skills the unit's equipment grants pass; everything else is unchanged. */
typedef int (*SskClassAllows)(const uint8_t *, unsigned, unsigned);

static int ssk_class_check(const uint8_t *action, unsigned klass, unsigned sub, const uint8_t *actor) {
    const int result = ((SskClassAllows)(mm_base + 0x3c19a0))(action, klass, sub);
    if (!result || !action || !actor || action[0] != 4 ||
        (!ssk_item_skills && !rv_active(actor + 0x138))) return result;
    const EsTable skills = ssk_skills();
    if (!skills.rows) return result;
    uint16_t items[SSK_ITEM_SKILLS];
    const int n = ssk_unit_item_skills(actor + 0x138, items, skills);
    const uint16_t skill = es_word(action + 2);
    for (int i = 0; i < n; ++i)
        if (items[i] == skill) return 0;
    return result;
}

static int ssk_call_site(unsigned site, unsigned target) {
    unsigned char *call = mm_base + site;
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    return call[0] == 0xE8 && site + 5 + rel == target;
}

static int ssk_call_patch(unsigned site, unsigned char *relay) {
    unsigned char patch[5] = {0xE8};
    int32_t rel = (int32_t)(relay - (mm_base + site + 5));
    memcpy(patch + 1, &rel, 4);
    return mm_write(mm_base + site, patch, 5);
}

static int mm_install_equipment_second_skill(void) {
    unsigned char *skip = mm_base + SSK_SKIP_SITE, *call = mm_base + SSK_TAB_SITE;
    static const unsigned char original_skip[] = {0x0f, 0x84, 0xee, 0x00, 0x00, 0x00};
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    if (memcmp(skip, original_skip, sizeof original_skip) || call[0] != 0xE8 ||
        SSK_TAB_SITE + 5 + rel != SSK_TAB) {
        mm_log("Equipment second skill: unsupported item card code; disabled.\r\n");
        return 0;
    }
    unsigned char *relay = mm_near_page();
    if (!relay) { mm_log("Equipment second skill: no relay page; disabled.\r\n"); return 0; }
    mm_abs_jump(relay, (void *)ssk_item_tab);
    mm_abs_jump(relay + 32, (void *)ssk_status_list);
    FlushInstructionCache(GetCurrentProcess(), relay, 64);
    unsigned char original_call[5];
    memcpy(original_call, call, 5);
    unsigned char call_patch[5] = {0xE8};
    rel = (int32_t)(relay - (call + 5));
    memcpy(call_patch + 1, &rel, 4);
    /* jmp 0x3F61B5 (rel from 0x3F60C6) + nop: always take the Battle Ability branch. */
    static const unsigned char skip_patch[] = {0xe9, 0xef, 0x00, 0x00, 0x00, 0x90};
    if (!mm_write(call, call_patch, 5)) {
        mm_log("Equipment second skill: patch failed; disabled.\r\n");
        return 0;
    }
    if (!mm_write(skip, skip_patch, sizeof skip_patch)) {
        mm_write(call, original_call, 5);
        mm_log("Equipment second skill: patch failed; disabled.\r\n");
        return 0;
    }
    mm_log("Equipment second skill: item card shows both granted skills.\r\n");
    if (ssk_install_widen()) {
        ssk_wide = 1;
        mm_log("Equipment second skill: second slot holds any skill number.\r\n");
    } else
        mm_log("Equipment second skill: unsupported slot readers; second slot stays 0-255.\r\n");
    if (!ssk_call_site(SSK_STATUS_SITE, SSK_STATUS))
        mm_log("Equipment second skill: unsupported status icon code; status icons unchanged.\r\n");
    else if (!ssk_call_patch(SSK_STATUS_SITE, relay + 32))
        mm_log("Equipment second skill: status icon patch failed; status icons unchanged.\r\n");
    else
        mm_log("Equipment second skill: status icons include the second slot.\r\n");
    return 1;
}
