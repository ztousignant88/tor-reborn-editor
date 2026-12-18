/* Steam 1.0.8. Included after Class Levels, the loadout filler, and the
 * class-group permissions. The battle copy never owns player XP rows.
 * Hold the actual generated history until an accepted recruit is created. */
_Static_assert(EC_CAPACITY == CL_LAST_ROW - CL_FIRST_ROW + 1, "saved XP row capacity");
static EcProfile ec_profiles[EC_BATTLERS];
static unsigned ec_stage, ec_chapter, ec_scaled, ec_training_tier;

/* Stock event_data.dat, training progression bank 15: each of its 15
 * world-map entries has a distinct stage, even when a rematch shares its map. */
static int ec_training_stage(unsigned stage) {
    return stage >= 540 && stage <= 554;
}

static unsigned ec_stage_rating(void) {
    return ec_training_stage(ec_stage) ? ec_training_tier : ec_rating_for(ec_chapter, ec_scaled);
}

/* The battle editor tags the two alignment bytes immediately before the
 * skill records and story drops. Zero means inherit. Bind the exact input
 * to its spawned actor, including random pools and delayed skill fills. */
enum { EC_INHERIT = 11 };
static _Thread_local const uint8_t *ec_pending_character;
static _Thread_local unsigned ec_pending_rating;
static struct { const uint8_t *unit; unsigned rating; uint32_t versus_seed; } ec_overrides[EC_BATTLERS];

static unsigned ec_entry_rating(const uint8_t *row) {
    if (row[0x10] != 2) return EC_INHERIT;
    unsigned unit = row[0xb1], battle = row[0x21];
    if (unit >= 0xd0 && unit <= 0xda) return unit - 0xd0;
    if (battle >= 0xc0 && battle <= 0xca) return battle - 0xc0;
    return EC_INHERIT;
}

static void ec_bind_entry(const uint8_t *character, const uint8_t *unit) {
    unsigned rating = character == ec_pending_character ? ec_pending_rating : EC_INHERIT;
    ec_pending_character = NULL;
    if (!unit || unit[0x2fc] >= EC_BATTLERS) return;
    unsigned slot = unit[0x2fc];
    ec_overrides[slot].versus_seed = 0;
    ec_overrides[slot].unit = unit;
    ec_overrides[slot].rating = rating;
}

static unsigned ec_effective_rating(const uint8_t *unit, unsigned index) {
    if (ec_overrides[index].unit == unit && ec_overrides[index].rating <= 10)
        return ec_overrides[index].rating;
    return ec_stage_rating();
}

static void *ec_battle(void *scene, uint32_t *level) {
    typedef void *(*BaseLevel)(void *, uint32_t *);
    void *result = ((BaseLevel)(mm_base + 0x2ee4d0))(scene, level);
    memset(ec_profiles, 0, sizeof ec_profiles);
    /* A fresh fight rolls different equipment-compatible skills. Keep
     * class history, rating and the game's RNG independent of this draw. */
    LARGE_INTEGER now = {0};
    QueryPerformanceCounter(&now);
    ec_skill_seed = now.LowPart ^ (uint32_t)now.HighPart;
    memset(ec_overrides, 0, sizeof ec_overrides);
    ec_pending_character = NULL;
    ec_stage = ec_chapter = ec_scaled = 0;
    /* 2EF94E resolves the active descriptor's stage ID, then 2EE4FE uses
     * stage +2D == FF to calculate level from the party and bonus +D7.
     * Special encounter selection (+DA) is independent of scaling. */
    const EsTable stages = es_table(0xd682e8, 230);
    const uint8_t *row;
    uint32_t stage;
    memcpy(&row, (uint8_t *)scene + 0x1da78, sizeof row);
    memcpy(&stage, (uint8_t *)scene + 0x1d80c, sizeof stage);
    if (!stage || stage >= stages.count || stages.stride != 230 ||
        row != stages.rows + stage * stages.stride || vs_is_training()) return result;
    ec_stage = stage;
    /* Same route-to-chapter normalization as the enemy team size calculation. */
    ec_chapter = ((unsigned (*)(void *))(mm_base + 0x2cd990))(mm_base + 0xd520a0);
    ec_scaled = row[0x2d] == 255;
    char line[160];
    snprintf(line, sizeof line, "Enemy classes: stage %u, chapter %u, %s, rating %u.\r\n",
             ec_stage, ec_chapter, ec_training_stage(stage) ? "training" : ec_scaled ? "scaled" : "fixed", ec_stage_rating());
    mm_log(line);
    return result;
}

/* Indexed by class ID. Never change the current class or grant permission.
 * The Templar parallels use their ordinary counterparts' rating thresholds. */
static uint8_t ec_minimum[256];
static int ec_rogue;
static int ec_load_pool(const wchar_t *config) {
    wchar_t text[257];
    if (GetPrivateProfileStringW(L"EnemyClasses", L"MinimumRatings", L"", text, 257, config) != 255)
        return 0;
    for (unsigned c = 1; c < 256; ++c) {
        wchar_t ch = text[c - 1];
        if (ch == L'A') ec_minimum[c] = 10;
        else if (ch >= L'0' && ch <= L'9') ec_minimum[c] = (uint8_t)(ch - L'0');
        else return 0;
    }
    wchar_t rules[ES_BITMAP_CAPACITY + 1];
    DWORD length = GetPrivateProfileStringW(L"EnemyClasses", L"SkillRules", L"", rules,
                                            ES_BITMAP_CAPACITY + 1, config);
    if (length && length != ES_BITMAP_CAPACITY - 1) return 0;
    for (unsigned i = 0; i < length; i++) {
        if (rules[i] < L'0' || rules[i] > L'2') return 0;
        es_skill_rules[i + 1] = (uint8_t)(rules[i] - L'0');
    }
    ec_rogue = GetPrivateProfileIntW(L"RougesReborn", L"Enabled", 0, config) != 0;
    return 1;
}

static int ec_eligible(unsigned rating, unsigned current, unsigned c, unsigned tid,
                       const uint8_t *klass, const uint8_t *templ) {
    if (current == c || !klass[0x55]) return 0;
    unsigned rule = c >= 81 && c <= 96 ? c - 80 : c;
    if (!ec_minimum[rule] || rating < ec_minimum[rule] || (rule == 12 && !ec_rogue)) return 0;
    /* Templars have their own parallels of the human jobs. Rogue's
     * Templar alias (92) has no working class mark or normal skill list. */
    if (current >= 81 && current <= 96) return c >= 81 && c <= 96 && c != 92;
    if ((c >= 81 && c <= 96) || (c >= 80 && !(mpg_installed && mpg_mark_only(c)))) return 0;
    if (mpg_installed && mpg_extended_menu && c == MP_RETIRED_GIANT_CLASS) return 0;
    int allowed = 0;
    if (mpg_installed && mp_permissions_allows(&mpg_view, tid, c, &allowed)) return allowed;
    unsigned group = templ[0x38];
    return group < 64 && (klass[0x88 + group / 8] & (1u << (group % 8)));
}

static EcProfile *ec_prepare(uint8_t *unit, const EsTable *classes,
                             const EsTable *templates, const EsTable *skills) {
    const unsigned index = unit[0x2fc];
    const uint8_t *ch = unit + 0x138;
    unsigned cls = ch[0x49], tid = es_word(ch), level = ch[0x4a];
    if (index >= EC_BATTLERS) return NULL;
    uint32_t versus = ec_overrides[index].unit == unit ? ec_overrides[index].versus_seed : 0;
    if (!versus && (!ec_stage || !ec_chapter || ec_chapter > 5 || ch[0x50] != 2)) return NULL;
    if (!cls || !level || classes->stride < 0x90 ||
        tid >= templates->count || cls >= classes->count) return NULL;
    EcProfile *p = &ec_profiles[index];
    memset(p, 0, sizeof *p);
    p->source = ch;
    p->template_id = (uint16_t)tid;
    p->name_id = es_word(ch + 2);
    p->seed = 0x9e3779b9u ^ (ec_stage * 0x85ebca6bu) ^ (tid << 16) ^ (cls << 8) ^ index;
    if (versus) { p->versus = 1; p->seed = versus; }
    if (!p->seed) p->seed = 1;
    const uint8_t *tpl = templates->rows + tid * templates->stride;
    unsigned rating = ec_effective_rating(unit, index);
    uint8_t pool[256];
    unsigned n = 0;
    for (unsigned c = 1; c < classes->count && c < 256; c++) {
        const uint8_t *row = classes->rows + c * classes->stride;
        if (0x10u + row[0x53] < skills->stride && ec_eligible(rating, cls, c, tid, row, tpl))
            pool[n++] = (uint8_t)c;
    }
    if (rating == 10 && n >= EC_CAPACITY) {
        mm_log("Enemy classes: custom group exceeds 59 saved classes. Limiting history to 59.\r\n");
    }
    if (versus || !rv_build_career(p, ch, rating, pool, n))
        ec_assign(p, cls, level, rating, pool, n);
    return p;
}

/* Only generated tournament rows carry E0..EA in the unused rating byte.
 * Keep saved armies, the spectator and ordinary training outside the picker.
 * Preserve gear, proficiency ranks, spellbooks and finishers. A fighter's
 * class history and skill draw stay stable if it changes sides next round. */
static void ec_versus(uint8_t *unit, const uint8_t *source) {
    unsigned index = unit[0x2fc];
    if (index >= EC_BATTLERS || !vs_team_size || !vs_roster_loaded) return;
    uint8_t *ch = unit + 0x138;
    int fighter = vs_fighter_index(ch);
    if (fighter < 0 && source) fighter = vs_fighter_index(source);
    if (fighter < 0) return;
    const uint8_t *row = vs_match + VS_HEADER + fighter * VS_ROSTER_ROW;
    if (row[0xb1] < 0xe0 || row[0xb1] > 0xea || row[6] != ch[0x49] ||
        es_word(row + 2) != es_word(ch) || row[0x10] != ch[0x50]) return;
    const EsTable skills = es_table(0xd682f8, 102);
    if (skills.count < ES_NATIVE_SKILL_COUNT) return;
    uint32_t seed = vs_crc32(row + 0x22, 0x94 - 0x22) ^
                    (0x9e3779b9u * (1 + (unsigned)fighter % vs_team_size));
    ec_overrides[index].unit = unit;
    ec_overrides[index].rating = row[0xb1] - 0xe0;
    ec_overrides[index].versus_seed = seed ? seed : 1;
    uint8_t saved[LOADOUT_SPELL_AT - LOADOUT_SKILL_AT];
    memcpy(saved, ch + LOADOUT_SKILL_AT, sizeof saved);
    for (unsigned i = 0; i < es_slot_limit(ch); ++i) {
        const uint8_t *r = loadout_skill_at(ch, i);
        unsigned id = r ? es_word(r) : 0;
        if (!id || id >= skills.count) continue;
        unsigned rank = skills.rows[id * skills.stride + 7];
        if (!rank || rank > 21) {
            uint8_t empty[LOADOUT_SKILL_SIZE] = {0};
            loadout_set_skill(ch, i, empty);
        }
    }
    if (es_fill_skills(unit)) ep_refresh_skill_stats(ch);
    else memcpy(ch + LOADOUT_SKILL_AT, saved, sizeof saved);
}

static void ec_note(EcProfile *p, const uint8_t *unit) {
    char line[720];
    int len = snprintf(line, sizeof line, "Enemy classes: actor %u template %u rating %u jobs",
                       unit[0x2fc], p->template_id, p->rating);
    for (unsigned i = 0; i < p->count && len > 0 && (size_t)len < sizeof line - 110; i++)
        len += snprintf(line + len, sizeof line - len, " %u/%u", p->classes[i], p->levels[i]);
    if (len <= 0 || (size_t)len >= sizeof line) return;
    snprintf(line + len, sizeof line - len, " skills [%u,%u,%u,%u,%u,%u,%u,%u] generated %02x.\r\n",
        p->slots[0],p->slots[1],p->slots[2],p->slots[3],p->slots[4],p->slots[5],p->slots[6],p->slots[7],p->generated);
    mm_log(line);
}

/* The join list can refer to the battle character or to a copy. Never
 * match on name alone. Require an exact class, template and complete
 * equipped skill list for copies. Ambiguous copies inherit nothing. */
static EcProfile *ec_match(const uint8_t *src, int include_versus) {
    if (!src || !ec_enabled) return NULL;
    EcProfile *match = NULL;
    unsigned matches = 0;
    for (unsigned n = 0; n < EC_BATTLERS; n++) {
        EcProfile *p = &ec_profiles[n];
        if (!p->count || (!include_versus && p->versus) || p->template_id != es_word(src) || p->classes[0] != src[0x49]) continue;
        if (src == p->source) return p;
        if (es_word(src + 2) != p->name_id) continue;
        unsigned i = 0;
        for (; i < LOADOUT_SLOTS; i++) {
            const uint8_t *r = loadout_skill_at(src, i);
            if ((r ? es_word(r) : 0) != p->slots[i]) break;
        }
        if (i == LOADOUT_SLOTS) { match = p; matches++; }
    }
    return matches == 1 ? match : NULL;
}

static void ec_inherit(uint8_t *unit, EcProfile *p) {
    if (!unit || !cl_in_army(unit) || !cl_marked(unit)) return;
    if (!p || p->template_id != es_word(unit + CL_TEMPLATE) || p->classes[0] != unit[CL_CLASS]) {
        mm_log("Enemy classes: no unique battle profile for new unit. Kept normal progression.\r\n");
        return;
    }
    unsigned cap = cl_ceiling(unit, cl_union());
    if (!cap) return;
    uint8_t *ch = unit + CL_TEMPLATE;
    unsigned kept = 0, removed = 0, equipped = 0;
    uint8_t learned[ES_BITMAP_CAPACITY / 8] = {0};
    for (unsigned i = 0; i < p->count; i++) {
        unsigned cls = p->classes[i], lv = p->levels[i] < cap ? p->levels[i] : cap;
        uint32_t *slot = cl_slot(unit, cls, 1);
        if (!slot) continue;
        /* The native constructor starts the active class at character
         * level. Keep any higher legitimate active level up to the cap. */
        if (unit[CL_KEPT + cls] > lv)
            lv = unit[CL_KEPT + cls] < cap ? unit[CL_KEPT + cls] : cap;
        unit[CL_KEPT + cls] = (uint8_t)lv;
        cl_set_xp(slot, cls, cl_xp_for(lv));
        cl_unlock(unit, cls, lv);
        uint16_t info[] = {(uint16_t)cls, (uint16_t)lv, p->template_id};
        struct ClLearned result = {0};
        cl_learn(learned, info, &result);
        kept++;
    }
    /* Only slots we filled can be repaired or pruned. Leave authored
     * skills, spells, gear, other learned bits and existing ranks alone. */
    for (unsigned i = 0; i < es_slot_limit(ch); i++) {
        if (!(p->generated & (1u << i))) continue;
        uint16_t skill = p->slots[i];
        const uint8_t *r = loadout_skill_at(ch, i);
        unsigned old = r ? es_word(r) : 0;
        if (old && old != skill) continue;
        uint8_t record[LOADOUT_SKILL_SIZE] = {0};
        if (ec_has(learned, skill)) {
            if (!old) {
                memcpy(record, &skill, sizeof skill);
                record[2] = 1;
                if (!loadout_set_skill(ch, i, record)) continue;
            }
            equipped++;
        } else if (old && loadout_set_skill(ch, i, record)) removed++;
    }
    ep_refresh_skill_stats(ch);
    char line[200];
    snprintf(line, sizeof line, "Enemy classes: recruited template %u into slot %u, ceiling %u, classes %u, generated skills kept %u, removed %u.\r\n",
             p->template_id, cl_index(unit), cap, kept, equipped, removed);
    mm_log(line);
    memset(p, 0, sizeof *p);
}

/* The NPC tier resolver only considers the current job and a single
 * secondary job. Use the job that actually earned a generated tier. The
 * original resolver still decides the tier, template and effective level.
 * Roster units (including accepted recruits) use their own learned skills. */
typedef void *(*EcTier)(const uint8_t *, void *, unsigned, const uint16_t *, int, const void *);
static EcTier ec_native_tier;

static int ec_same_bank(const EcProfile *p, unsigned first, const uint8_t *status) {
    for (unsigned j = 0; j < LOADOUT_STOCK; ++j)
        if (es_word(status + 2 + j * LOADOUT_SKILL_SIZE) != p->slots[first + j]) return 0;
    return 1;
}

static int ec_tier_job(const uint8_t *status, unsigned id, const uint16_t *identity,
                       const void *learned, uint16_t *job) {
    int found = 0;
    for (unsigned n = 0; n < EC_BATTLERS; n++) {
        const EcProfile *p = ec_profiles + n;
        if (!p->generated || p->template_id != identity[2] || p->classes[0] != identity[0]) continue;
        const int direct = learned == p->source + 0x1a || status == p->source + LOADOUT_SKILL_AT - 2;
        for (unsigned i = 0; i < LOADOUT_SLOTS; ++i) {
            unsigned origin = p->origin[i];
            if (!origin || origin >= p->count || !(p->generated & (1u << i)) ||
                !p->group[i] || (p->slots[i] != id && p->group[i] != id)) continue;
            /* Expanded slots are sometimes presented as a temporary
             * four-record bank with a copied character prefix. */
            if (!direct && !ec_same_bank(p, i - i % LOADOUT_STOCK, status)) continue;
            unsigned level = p->levels[origin] < identity[1] ? p->levels[origin] : identity[1];
            if (direct || !found) {
                job[0] = p->classes[origin];
                job[1] = (uint16_t)level;
                job[2] = identity[2];
            }
            if (direct) return 1;
            /* Identical copies are safe when their earning jobs agree.
             * Defer conflicting matches to the game's normal lookup. */
            if (!found) found = 1;
            else if (job[0] != p->classes[origin] || job[1] != level) found = 2;
        }
    }
    return found == 1;
}

static void *ec_tier(const uint8_t *status, void *out, unsigned id, const uint16_t *identity,
                     int roster, const void *learned) {
    uint16_t job[3];
    if (ec_enabled && roster < 0 && (uint16_t)id && status && identity &&
        ec_tier_job(status, (uint16_t)id, identity, learned, job)) identity = job;
    return ec_native_tier(status, out, id, identity, roster, learned);
}


/* The regular post-battle acceptance and the live-actor join take distinct
 * paths. A declined join never calls the constructor. Shop hires and other
 * unit constructors are left untouched. */
static uint8_t *ec_accept(void *army, const uint8_t *src, const void *name, unsigned flags) {
    typedef uint8_t *(*Create)(void *, const uint8_t *, const void *, unsigned);
    EcProfile *p = ec_match(src, 0);
    uint8_t *unit = ((Create)(mm_base + 0x31bd40))(army, src, name, flags);
    ec_inherit(unit, p);
    return unit;
}
static uint8_t *ec_actor(void *army, uint8_t *src) {
    typedef uint8_t *(*Join)(void *, uint8_t *);
    EcProfile *p = ec_match(src, 0);
    uint8_t *unit = ((Join)(mm_base + 0x31bb00))(army, src);
    ec_inherit(unit, p);
    return unit;
}

/* Both deployment paths construct a temporary character and pass that
 * same pointer to ep_spawn. Do not infer row numbers from actor slots. */
static uintptr_t ec_build_entry(uint8_t *character, const uint8_t *row, void *a, void *b, uintptr_t c) {
    typedef uintptr_t (*Build)(uint8_t *, const uint8_t *, void *, void *, uintptr_t);
    uintptr_t result = ((Build)(mm_base + 0x335430))(character, row, a, b, c);
    ec_pending_rating = ec_entry_rating(row);
    ec_pending_character = character;
    return result;
}

static void ec_install(const wchar_t *config) {
    if (!GetPrivateProfileIntW(L"EnemyClasses", L"Enabled", 0, config) || !ep_skills_enabled) return;
    ec_training_tier = GetPrivateProfileIntW(L"EnemyClasses", L"TrainingTier", 2, config);
    if (ec_training_tier > 10) ec_training_tier = 2;
    if (!ec_load_pool(config)) {
        mm_log("Enemy classes: invalid class availability settings. Reapply the project.\r\n");
        return;
    }
    for (unsigned i = 0; i < 5; i++) {
        wchar_t fixed[] = L"Fixed1", scaled[] = L"Scaled1";
        fixed[5] += (wchar_t)i;
        scaled[6] += (wchar_t)i;
        ec_ratings[i][0] = GetPrivateProfileIntW(L"EnemyClasses", fixed, 11, config);
        ec_ratings[i][1] = GetPrivateProfileIntW(L"EnemyClasses", scaled, 11, config);
        if (ec_ratings[i][0] > 10 || ec_ratings[i][1] > 10) {
            mm_log("Enemy classes: missing or invalid chapter ratings. Disabled.\r\n");
            return;
        }
    }
    for (unsigned i = 1; i < 10; i++) {
        wchar_t jobs[] = L"ExtraJobs0", pct[] = L"JobLevelPct0";
        jobs[9] += (wchar_t)i;
        pct[11] += (wchar_t)i;
        unsigned n = GetPrivateProfileIntW(L"EnemyClasses", jobs, ec_extras[i], config);
        unsigned ratio = GetPrivateProfileIntW(L"EnemyClasses", pct, ec_percent[i], config);
        if (n >= EC_CAPACITY || !ratio || ratio > 100) {
            mm_log("Enemy classes: invalid rating settings. Disabled.\r\n");
            return;
        }
        ec_extras[i] = (uint8_t)n;
        ec_percent[i] = (uint8_t)ratio;
    }
    static const struct { unsigned site, target; void *hook; } sites[] = {
        {0x2f0158, 0x335430, (void *)ec_build_entry},
        {0x2f0b2e, 0x335430, (void *)ec_build_entry},
        {0x2d29b9, 0x2ee4d0, (void *)ec_battle},
        {0x460e1d, 0x31bd40, (void *)ec_accept},
        {0x3771b1, 0x31bb00, (void *)ec_actor},
    };
    enum { count = sizeof sites / sizeof sites[0] };
    uint8_t original[count][5];
    for (unsigned i = 0; i < count; i++) {
        int32_t offset;
        memcpy(original[i], mm_base + sites[i].site, 5);
        memcpy(&offset, original[i] + 1, 4);
        if (original[i][0] != 0xe8 || sites[i].site + 5 + offset != sites[i].target) {
            mm_log("Enemy classes: unsupported deployment or recruitment site. Disabled.\r\n");
            return;
        }
    }
    if (memcmp(mm_base + 0x2cd990, "\x0f\xb6\x81\x9a\x05\x00\x00\x83\xf8\x09", 10)) return;
    /* All menu, battle and PSP skill consumers share this entry. The
     * first seven bytes are four whole register pushes, no relative data. */
    static const uint8_t tier_entry[] = {0x40,0x55,0x56,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x68};
    uint8_t *tier = mm_base + 0x448e90;
    if (memcmp(tier, tier_entry, sizeof tier_entry)) {
        mm_log("Enemy classes: unsupported NPC tier lookup. Disabled.\r\n");
        return;
    }
    uint8_t *relay = mm_near_page();
    if (!relay) return;
    for (unsigned i = 0; i < count; i++) mm_abs_jump(relay + i * 16, sites[i].hook);
    uint8_t *entry = relay + count * 16, *resume = entry + 16;
    mm_abs_jump(entry, (void *)ec_tier);
    memcpy(resume, tier_entry, 7);
    mm_abs_jump(resume + 7, tier + 7);
    ec_native_tier = (EcTier)(void *)resume;
    FlushInstructionCache(GetCurrentProcess(), relay, 16 * count + 16 + 7 + 14);
    for (unsigned i = 0; i < count; i++) {
        uint8_t patch[5] = {0xe8};
        int32_t offset = (int32_t)((relay + i * 16) - (mm_base + sites[i].site + 5));
        memcpy(patch + 1, &offset, 4);
        if (!mm_write(mm_base + sites[i].site, patch, 5)) {
            for (unsigned j = 0; j <= i; j++) mm_write(mm_base + sites[j].site, original[j], 5);
            mm_log("Enemy classes: installation failed. Rolled back.\r\n");
            return;
        }
    }
    uint8_t jump[7] = {0xe9,0,0,0,0,0x90,0x90};
    int32_t offset = (int32_t)(entry - (tier + 5));
    memcpy(jump + 1, &offset, 4);
    if (!mm_write(tier, jump, sizeof jump)) {
        mm_write(tier, tier_entry, sizeof jump);
        for (unsigned i = 0; i < count; i++) mm_write(mm_base + sites[i].site, original[i], 5);
        mm_log("Enemy classes: unable to install tier lookup. Rolled back.\r\n");
        return;
    }
    ec_enabled = 1;
    mm_log("Enemy classes: chapter ratings and recruitment enabled.\r\n");
}
