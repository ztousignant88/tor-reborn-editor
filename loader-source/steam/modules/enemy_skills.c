/* Fill vacant equipped skill records from the game's learnable-skill scan. */
#include "expanded_loadout_storage.h"

enum { ES_NATIVE_SKILL_COUNT = 800, ES_BITMAP_CAPACITY = 1024 };
static int enemy_loadouts_expanded;

static unsigned es_slot_limit(const uint8_t *character) {
    return enemy_loadouts_expanded && loadout_can_extend(character) ? LOADOUT_SLOTS : LOADOUT_STOCK;
}

typedef struct {
    const uint8_t *rows;
    uint32_t count;
    uint32_t stride;
} EsTable;

static EsTable es_table(unsigned pointer_rva, unsigned minimum_stride) {
    const uint8_t *table;
    memcpy(&table, mm_base + pointer_rva, sizeof table);
    EsTable result = {0};
    if (!mm_readable(table, 16) || memcmp(table, "xlce", 4))
        return result;
    uint32_t header;
    memcpy(&result.count, table + 4, 4);
    memcpy(&header, table + 8, 4);
    memcpy(&result.stride, table + 12, 4);
    if (header < 16 || header > 4096 || !result.count || result.count > 4096 ||
        result.stride < minimum_stride || result.stride > 512 ||
        !mm_readable(table + header, (size_t)result.count * result.stride))
        return (EsTable){0};
    result.rows = table + header;
    return result;
}

static uint16_t es_word(const uint8_t *at) {
    uint16_t value;
    memcpy(&value, at, sizeof value);
    return value;
}

static unsigned es_family(const EsTable *skills, unsigned id) {
    if (id >= skills->count)
        return id;
    const uint8_t *row = skills->rows + id * skills->stride;
    if (row[7])
        return 0x10000u + row[7];
    const unsigned group = es_word(row + 0x58);
    return group ? group : id;
}

static int es_is_recruitment(const EsTable *effects, const uint8_t *skill) {
    const unsigned effect = es_word(skill + 4);
    if (effect >= effects->count)
        return 0;
    const uint8_t *row = effects->rows + effect * effects->stride;
    // The native effect dispatcher uses operation 29 for recruitment.
    return row[0x2a] == 29 || row[0x44] == 29 || row[0x5e] == 29;
}

/* A battle waits until the figure has finished the movement of its action. The great
 * Dorgalua and a few others have no pictures for some of them (songs, most finishers),
 * and the battle would stand still. Bank as in 0x323E40; 0xD69DD0 holds the banks. */
static int es_figure_moves(unsigned sheet, unsigned job, unsigned motion) {
    const EsTable classes = es_table(0xd68338, 0x96), templates = es_table(0xd68340, 0x3d);
    if (!classes.rows || !templates.rows || sheet >= templates.count || job >= classes.count)
        return 1;
    const uint8_t *own = templates.rows + sheet * templates.stride;
    const unsigned set = es_word(own + 0x3a) ? own[0x3c] : classes.rows[job * classes.stride + 0x95];
    if (set >= 32)
        return 1;
    const uint8_t *bank;
    uint32_t slots, at[4];
    memcpy(&bank, mm_base + 0xd69dd0 + 8 * set, sizeof bank);
    if (!motion || !bank || !mm_readable(bank, 16) || memcmp(bank, "SAS3", 4))
        return 1;
    memcpy(&slots, bank + 12, 4);
    if (4 * motion + 4 > slots || !mm_readable(bank + 16 + 16 * motion, 16))
        return 0;
    memcpy(at, bank + 16 + 16 * motion, 16);
    return at[0] > 1 && at[1] > 1 && at[2] > 1 && at[3] > 1;
}

static int es_has_motion(const uint8_t *character, unsigned id) {
    const EsTable skills = es_table(0xd682f8, 102), effects = es_table(0xd68348, 180);
    if (!skills.rows || !effects.rows || id >= skills.count)
        return 1;
    const unsigned effect = es_word(skills.rows + id * skills.stride + 4);
    return !effect || effect >= effects.count ||
           es_figure_moves(es_word(character), character[0x49], effects.rows[effect * effects.stride + 0x83]);
}

static unsigned es_choose(uint32_t *seed, unsigned count) {
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed % count;
}

#include "enemy_career_rules.h"

static int rv_build_career(EcProfile *,const uint8_t *,unsigned,uint8_t *,unsigned);
static unsigned rv_skill_pick(const EcProfile *,const uint16_t *,unsigned,const uint8_t *);
static int rv_skill_clash(const uint8_t *,const uint8_t *,EsTable,EsTable);

/* Enemy Class Experience only. Score what this actor can use right now.
 * The scan still owns job, level and template eligibility. */
enum { ES_SUPPORT = 1, ES_ACTION = 2, ES_SPECIAL = 4, ES_AUTO = 5 };
typedef struct {
    unsigned melee, ranged, fusil, katana, two_hand_katana, dual, caster, tank;
    unsigned books, element, divine_heal, ninjutsu, items;
    unsigned types[6], augment, rampart, guard, impact, redirect;
} EsRole;

/* Indexed by skill ID. 0 uses defaults, 1 includes, 2 excludes. */
static uint8_t es_skill_rules[ES_BITMAP_CAPACITY];

static int es_rogue_ai_excluded(unsigned id) {
    return id == 228 || (id >= 243 && id <= 250) || id == 272 ||
           id == 274 || id == 327 || id == 346; /* Detect, Booby Trap, Disarm */
}

static void es_count(EsRole *r, const EsTable *skills, unsigned id) {
    if (!id || id >= skills->count) return;
    const uint8_t *row = skills->rows + id * skills->stride;
    if (row[7] && row[7] <= 21) return; /* Do not charge proficiency to the support budget. */
    if (row[2] < 6) r->types[row[2]]++;
    if (row[7] >= 31 && row[7] <= 38) r->augment++;
    if (id == 583 || id == 751) r->redirect++;
    switch (es_family(skills, id)) {
        case 80: r->rampart++; break;
        case 719: case 723: case 751: case 767: r->guard++; break;
        case 655: case 667: case 727: case 743: case 783: r->impact++; break;
    }
}

static void es_weapon(EsRole *r, unsigned kind) {
    if (!kind || kind > 21) return;
    if (kind == 20) r->fusil++;
    else if (kind >= 17) r->ranged++;
    else r->melee++;
    if (kind == 10 || kind == 11) r->katana++;
    if (kind == 11) r->two_hand_katana++;
}

static EsRole es_role(const uint8_t *ch, const uint8_t *job, const EsTable *skills,
                      const EsTable *effects, const uint16_t *slots, unsigned count) {
    EsRole r = {0};
    const EsTable gear = es_table(0xd68308, 152), goods = es_table(0xd68318, 6);
    r.caster = job[0x50] == 3 || job[0x50] == 4;
    r.tank = job[0x50] == 1;
    for (unsigned hand = 0; hand < 2; hand++) {
        unsigned id = es_word(ch + 0x54 + 2 * hand);
        if (id && id < gear.count) es_weapon(&r, gear.rows[id * gear.stride + 2]);
    }
    r.dual = r.melee == 2;
    const int fallback = !(r.melee || r.ranged || r.fusil);
    unsigned spells[9] = {0};
    for (unsigned i = 0; i < count; i++) {
        es_count(&r, skills, slots[i]);
        if (fallback && slots[i] && slots[i] < skills->count)
            es_weapon(&r, skills->rows[slots[i] * skills->stride + 7]);
        unsigned book = loadout_spellbook(ch, i);
        if (book < 1000 || book - 1000 >= goods.count) continue;
        const uint8_t *scroll = goods.rows + (book - 1000) * goods.stride;
        unsigned effect = es_word(scroll + 4);
        if (scroll[2] != 34 || !effect || effect >= effects->count) continue;
        const uint8_t *spell = effects->rows + effect * effects->stride;
        r.books++;
        if (spell[2] == 11) r.ninjutsu++;
        /* Heal and Putrify have a secondary damage process against the
         * opposite life state. Do not let them outvote offensive spells. */
        if (spell[0x2a] == 2) {
            if (spell[2] == 7) r.divine_heal++;
            continue;
        }
        for (unsigned k = 0x2a; k <= 0x5e; k += 0x1a) {

            unsigned element = spell[k + 19];
            if (spell[k] == 1 && element && element <= 8) {
                spells[element]++;
                break;
            }
        }
    }
    /* Match damaging spells first. Affinity breaks ties, never adds a
     * second element or an unrelated augment to a non-casting unit. */
    for (unsigned i = 1; i <= 8; i++)
        if (spells[i] && (spells[i] > spells[r.element] ||
            (spells[i] == spells[r.element] && i == ch[0x4d]))) r.element = i;
    for (unsigned i = 0; i < LOADOUT_STOCK; i++) {
        unsigned item = es_word(ch + LOADOUT_STOCK_ITEM_AT + 2 * i);
        if (item >= 1000 && item - 1000 < goods.count &&
            goods.rows[(item - 1000) * goods.stride + 2] == 32) r.items++;
    }
    return r;
}

/* The two breath tiers are independent IDs in the stock table. Count
 * them as one choice without changing how the game resolves either. */
static unsigned es_choice_family(const EsTable *skills, unsigned id, int career) {
    if (career) switch (id) {
        case 351: case 365: case 367: case 370: case 375: case 378:
        case 380: case 387: case 393: case 396: case 399: case 406:
            return es_family(skills, id - 1);
    }
    return es_family(skills, id);
}

static int es_score(const EsRole *r, const EsTable *skills, unsigned id,
                    unsigned requirement, int borrowed) {
    const uint8_t *row = skills->rows + id * skills->stride;
    const unsigned type = row[2], rank = row[7], family = es_family(skills, id);
    const unsigned supports = r->types[ES_SUPPORT];
    const int front = r->melee && !r->caster;
    const int ranged = r->ranged || r->fusil;
    int value = 0;
    if (type == ES_SUPPORT) {
        if ((rank >= 22 && rank <= 30) || (id >= 42 && id <= 55))
            return 0; /* Lore and resists are last resorts. */
        else if (rank >= 31 && rank <= 38) {
            if (r->augment || !r->element || rank != 30 + r->element) return -1;
            value = r->caster ? 264 : 190;
        } else {
            value = 98;
            switch (family) {
                case 91: if (!(front || ranged)) return -1; value = front ? 184 : 136; break;
                case 80: value = r->tank ? 179 : front ? 110 : 62; break;
                case 146: case 191:
                    value = front ? 151 : r->caster || ranged ? 110 : 143; break;
                case 151: case 218: value = r->caster ? 132 : 99; break;
                case 161: if (!r->books) return -1; value = r->caster ? 155 : 105; break;
                case 192: if (!r->dual) return -1; value = 183; break;
                case 787: value = front ? 140 : 64; break;
            }
        }
        /* Count authored passives too. A thin pool can still use another
         * passive once its practical active and automatic choices run out. */
        if (supports >= 2) value -= (supports == 2 ? 38 : 120);
    } else if (type == ES_ACTION || type == ES_AUTO || type == ES_SPECIAL) {
        if (r->redirect && (family == 583 || family == 751)) return -1;
        unsigned have = r->types[type];
        value = 146 + (!have ? 54 : have == 1 ? 8 : -16);
        /* Human cross-class pools often offer only Lobber and Sparagmos.
         * Let borrowed Specials compete on fit instead of rewarding an empty
         * category. Keep the normal first-pick bonus for native Specials. */
        if (type == ES_SPECIAL && borrowed) {
            value = have ? 49 : 139;
            if (family == 779) value -= 26; /* situational item utility */
            if (family == 368 && !front) value -= 25; /* short-range attack */
        } else if (type == ES_SPECIAL && !have) value += 19;
        if (type == ES_SPECIAL && have >= 3) value -= 15;
        switch (family) {
            case 421: if (!ranged) return -1; value += 10; break;
            case 699: if (r->caster && !ranged) value -= 85; break;
            case 595: case 651: if (!r->fusil) return -1; value += 22; break;
            case 659: case 691: if (!r->ranged) return -1; value += 22; break;
            case 559: if (!r->katana) return -1; value += 18; break;
            case 783: if (!r->two_hand_katana) return -1; value += 24; break;
            case 655: case 667: case 727: case 743: case 695: case 703:
                if (!front) return -1;
                value += type == ES_ACTION && r->impact >= 2 ? -76 : 15; break;
            case 719: case 723: case 751: case 767:
                value += r->guard ? -98 : front ? 15 : -34; break;
            case 547: case 715: case 499: case 583:
                value += front ? 19 : -36; break;
            case 551: value += r->ranged ? 18 : -82; break;
            case 451: value += r->books ? 35 : 0; break;
            case 571: if (!r->books && !ranged) return -1; value += 20; break;
            case 603: case 607: case 771: if (!r->books) return -1; value += 15; break;
            case 631: if (!r->ninjutsu) return -1; value += 16; break;
            case 639: if (!r->divine_heal) return -1; value += 30; break;
            case 643: if (!r->element) return -1; value += 25; break;
            case 735: if (!r->rampart) return -1; break;
            case 779: if (!r->items) return -1; value -= 5; break;
            case 273: case 290: return -1; /* Do not generate self-sacrifice. */
            case 262: case 266: case 267: case 274: case 292: case 294:
            case 299: case 315: case 327: case 329: case 330: case 338: case 346:
            case 427: case 431: case 435: case 555: case 599: case 675: case 687: case 707: case 711:
            case 759: case 763: value = borrowed ? 52 : 79; break;
        }
    } else return -1;
    return (value > 0 ? value : 1) + (int)(requirement > 50 ? 25 : requirement / 2) +
           (borrowed ? 11 : 0);
}

/* Draw from similarly useful options, then rescore after each slot.
 * A long list of generic passives cannot outvote one suitable skill. */
static unsigned es_pick(const EsRole *role, const EsTable *skills, const uint16_t *ids,
                        unsigned count, const uint8_t *required, const uint8_t *active,
                        uint32_t *seed) {
    int16_t scores[ES_BITMAP_CAPACITY];
    int highest = -1;
    for (unsigned j = 0; j < count; j++) {
        unsigned id = ids[j];
        scores[j] = (int16_t)es_score(role, skills, id, required[id], !ec_has(active, id));
        if (scores[j] > highest) highest = scores[j];
    }
    if (highest < 0) return count;
    unsigned total = 0;
    for (unsigned j = 0; j < count; j++) {
        int gap = highest - scores[j];
        /* Negative excludes an unusable skill. Zero is reserved for
         * fallback families, regardless of how many are learnable. */
        if (scores[j] < 0 || (!scores[j] && highest) || gap >= 76) scores[j] = 0;
        else {
            int weight = 76 - gap;
            scores[j] = (int16_t)(weight * weight);
            total += (unsigned)scores[j];
        }
    }
    unsigned roll = es_choose(seed, total);
    for (unsigned j = 0; j < count; j++) {
        if (roll < (unsigned)scores[j]) return j;
        roll -= (unsigned)scores[j];
    }
    return count;
}


/* A Rush run has rules of its own for this (rush_skills.h). */
static unsigned (*es_own_fill)(uint8_t *unit);

static unsigned es_fill_skills(uint8_t *unit) {
    if (es_own_fill && !ec_enabled) return es_own_fill(unit);
    uint8_t *character = unit + 0x138;
    const unsigned slot_limit = es_slot_limit(character);
    uint16_t slots[LOADOUT_SLOTS] = {0};
    unsigned vacancies[LOADOUT_SLOTS], blocked[LOADOUT_SLOTS];
    unsigned vacancy_count = 0, blocked_count = 0;
    for (unsigned slot = 0; slot < slot_limit; ++slot) {
        const uint8_t *record = loadout_skill_at(character, slot);
        slots[slot] = record ? es_word(record) : 0;
        if (!slots[slot])
            vacancies[vacancy_count++] = slot;
    }
    if ((!vacancy_count && !ec_enabled) || !character[0x4a])
        return 0;

    const EsTable skills = es_table(0xd682f8, 102);
    const EsTable classes = es_table(0xd68338, 0x54);
    const EsTable templates = es_table(0xd68340, 0x54);
    const EsTable effects = es_table(0xd68348, 180);
    if (!effects.rows)
        return 0;
    const uint16_t info[] = {character[0x49], character[0x4a], es_word(character)};
    if (skills.count < ES_NATIVE_SKILL_COUNT || info[0] >= classes.count ||
        info[2] >= templates.count)
        return 0;
    const unsigned column = 0x10u + classes.rows[info[0] * classes.stride + 0x53];
    if (column >= skills.stride)
        return 0;

    EcProfile *career = ec_enabled ? ec_prepare(unit, &classes, &templates, &skills) : NULL;
    if (ec_enabled && !career) return 0;
    /* Scan each class independently. A skill's level belongs to its own
     * class column. Never compare a borrowed tier to the active column. */
    const unsigned limit = skills.count < ES_BITMAP_CAPACITY ? skills.count : ES_BITMAP_CAPACITY;
    uint8_t learned[ES_BITMAP_CAPACITY / 8] = {0}, active[ES_BITMAP_CAPACITY / 8] = {0};
    uint8_t required[ES_BITMAP_CAPACITY] = {0}, origin[ES_BITMAP_CAPACITY] = {0};
    typedef unsigned (*LearnableSkills)(uint8_t *, const uint16_t *, uint32_t *);
    for (unsigned j = 0; j < (career ? career->count : 1u); j++) {
        uint16_t job[] = {career ? career->classes[j] : info[0],
                          career ? career->levels[j] : info[1], info[2]};
        const unsigned col = 0x10u + classes.rows[job[0] * classes.stride + 0x53];
        uint8_t bits[ES_BITMAP_CAPACITY / 8] = {0};
        uint32_t ranked[51] = {0};
        ((LearnableSkills)(mm_base + 0x43f2e0))(bits, job, ranked);
        if (!j) memcpy(active, bits, sizeof active);
        for (unsigned id = 1; id < limit; ++id) {
            if (!ec_has(bits, id)) continue;
            if (!ec_has(learned, id)) origin[id] = (uint8_t)j;
            learned[id / 8] |= (uint8_t)(1u << (id % 8));
            unsigned threshold = skills.rows[id * skills.stride + col];
            if (required[id] < threshold) required[id] = (uint8_t)threshold;
        }
    }

    for (unsigned slot = 0; slot < slot_limit; ++slot) {
        if (slots[slot])
            blocked[blocked_count++] = es_choice_family(&skills, slots[slot], career != NULL);
    }

    uint16_t candidates[ES_BITMAP_CAPACITY];
    unsigned candidate_count = 0;
    for (unsigned id = 1; id < limit; ++id) {
        if (!(learned[id / 8] & (1u << (id % 8))))
            continue;
        /* Rank types 1–21 are weapon proficiencies, including variants. */
        const uint8_t *skill = skills.rows + id * skills.stride;
        unsigned rule = career ? es_skill_rules[id] : 0;
        if (rule == 2 || (!rule && ((career && es_rogue_ai_excluded(id)) ||
                                    es_is_recruitment(&effects, skill))) ||
            !es_has_motion(character, id))
            continue;
        const unsigned rank_type = skill[7];
        if (rank_type >= 1 && rank_type <= 21)
            continue;
        if (rv_skill_clash(character, skill, skills, effects))
            continue;
        const unsigned family = es_choice_family(&skills, id, career != NULL);
        unsigned j = 0;
        while (j < blocked_count && blocked[j] != family)
            ++j;
        if (j != blocked_count)
            continue;
        for (j = 0; j < candidate_count; ++j)
            if (es_choice_family(&skills, candidates[j], career != NULL) == family)
                break;
        if (j == candidate_count)
            candidates[candidate_count++] = (uint16_t)id;
        /* Tier families are stored in ascending order. Unlock levels
         * from two different class columns do not establish tier order. */
        else if (career && !rank_type ? id > candidates[j] : required[id] > required[candidates[j]])
            candidates[j] = (uint16_t)id;
    }
    LARGE_INTEGER now = {0};
    if (!career) QueryPerformanceCounter(&now);
    uint32_t seed = (uint32_t)now.QuadPart ^ ((uint32_t)es_word(character + 2) << 16) ^ unit[0x2fc];
    if (career) seed = career->seed ^ (career->versus ? 0x85ebca6bu : ec_skill_seed);
    if (!seed)
        seed = 1;
    EsRole role = {0};
    if (career) role = es_role(character, classes.rows + info[0] * classes.stride,
                               &skills, &effects, slots, slot_limit);
    unsigned added = 0;
    for (; added < vacancy_count && candidate_count; ++added) {
        unsigned pick = career && !added ? rv_skill_pick(career,candidates,candidate_count,origin) : candidate_count;
        if (pick == candidate_count)
            pick = career ? es_pick(&role, &skills, candidates, candidate_count,
                                    required, active, &seed) : es_choose(&seed, candidate_count);
        if (pick == candidate_count) break;
        uint16_t id = candidates[pick];
        candidates[pick] = candidates[--candidate_count];
        uint8_t record[LOADOUT_SKILL_SIZE] = {0, 0, 1};
        memcpy(record, &id, sizeof id);
        if (!loadout_set_skill(character, vacancies[added], record))
            break;
        slots[vacancies[added]] = id;
        if (career) {
            const unsigned slot = vacancies[added];
            career->generated |= (uint8_t)(1u << slot);
            career->origin[slot] = origin[id];
            career->group[slot] = es_word(skills.rows + id * skills.stride + 0x58);
            es_count(&role, &skills, id);
        }
    }
    if (career) {
        memcpy(career->slots, slots, sizeof slots);
        ec_note(career, unit);
        return added;
    }
    static volatile LONG logged;
    if (added && InterlockedIncrement(&logged) <= 120) {
        char line[220];
        snprintf(line, sizeof line,
            "Enemy skills: unit %u class %u level %u, added %u, limit %u, slots [%u,%u,%u,%u,%u,%u,%u,%u].\r\n",
            unit[0x2fc], info[0], info[1], added, slot_limit,
            slots[0], slots[1], slots[2], slots[3], slots[4], slots[5], slots[6], slots[7]);
        mm_log(line);
    }
    return added;
}
