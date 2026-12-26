/* Set base ranks in the enemy's equipped skill records. Native consumers
 * continue to apply their ordinary weapon, class and equipment rules. */
enum EpRankMode { EP_RANK_OFF, EP_RANK_FIXED, EP_RANK_LEVEL };
enum { EP_RANK_CAP = 40 };
static enum EpRankMode ep_rank_mode;
static int ep_finishers_enabled;
static int ep_skills_enabled, ep_plain_skills;
static int ep_spells_enabled;
static unsigned ep_item_pool;
/* A Rush run has switches of its own for the skills and the finishers
 * (rush_options.h). finish: after Enemy Levels has scaled a unit, its slots
 * are filled then. careers: the skills are wanted for Enemy Class Experience. */
static struct { int ready, skills_known, careers, skills, finishers, finish; enum EpRankMode ranks; } ep_story;
static int ep_finish;

/* Optional spread for "Match enemy level": each equipped weapon rank is the
 * level minus 0..spread (at least 1). The game itself has no spread: stock
 * rosters list high ranks that the roster copy caps at the unit's level. */
static unsigned ep_weapon_spread;

/* PSP Loremaster (skills 22-30) and Elemental Augment (31-38) ranks on
 * enemies: the enemy skill fill writes rank 1. With [PSPActionValues]
 * LoreEnemyLevel / AugmentEnemyLevel = 1 they become the battle level minus
 * 0..spread, at least 1 and at most the family's trained cap. Ranks above 1
 * that the roster gave a unit (set by hand in its unit file) are kept; the
 * game already caps those at the unit's level. */
enum { EP_RANKED_FIRST = 22, EP_AUGMENT_FIRST = 31, EP_RANKED_LAST = 38, EP_RANKED_UNITS = 128 };
static struct { unsigned on, spread, cap; } ep_ranked[2];
static struct { const uint8_t *character; uint8_t authored; } ep_ranked_units[EP_RANKED_UNITS];
static unsigned ep_ranked_cursor;
static uint32_t ep_seed = 0x2545f491u;

static unsigned ep_roll(unsigned spread) {
    if (!spread) return 0;
    ep_seed = ep_seed * 1103515245u + 12345u;
    return (ep_seed >> 16) % (spread + 1);
}

static uint8_t ep_level_rank(unsigned level, unsigned spread, unsigned cap) {
    const unsigned below = ep_roll(spread);
    unsigned rank = level > below ? level - below : 1;
    if (rank > cap) rank = cap;
    return (uint8_t)(rank ? rank : 1);
}

static int ep_ranked_family(uint16_t id) {
    if (id < EP_RANKED_FIRST || id > EP_RANKED_LAST) return -1;
    const int family = id < EP_AUGMENT_FIRST ? 0 : 1;
    return ep_ranked[family].on ? family : -1;
}

/* At spawn, before the skill fill: remember which slots already hold a
 * ranked skill above rank 1 (from the unit file). Spawning reuses unit
 * slots, so each spawn replaces that slot's entry. */
static void ep_note_ranked(const uint8_t *character) {
    if (!ep_ranked[0].on && !ep_ranked[1].on) return;
    uint8_t authored = 0;
    for (unsigned slot = 0; slot < LOADOUT_SLOTS; ++slot) {
        const uint8_t *record = loadout_skill_at(character, slot);
        if (record && ep_ranked_family(loadout_word(record)) >= 0 && record[2] > 1)
            authored |= (uint8_t)(1u << slot);
    }
    unsigned free_slot = EP_RANKED_UNITS;
    for (unsigned i = 0; i < EP_RANKED_UNITS; ++i) {
        if (ep_ranked_units[i].character == character) { ep_ranked_units[i].authored = authored; return; }
        if (!ep_ranked_units[i].character && free_slot == EP_RANKED_UNITS) free_slot = i;
    }
    if (free_slot == EP_RANKED_UNITS) free_slot = ep_ranked_cursor++ % EP_RANKED_UNITS;
    ep_ranked_units[free_slot].character = character;
    ep_ranked_units[free_slot].authored = authored;
}

static void ep_scale_ranked(uint8_t *character, unsigned level) {
    if ((!ep_ranked[0].on && !ep_ranked[1].on) || !level) return;
    unsigned unit = EP_RANKED_UNITS;
    for (unsigned i = 0; i < EP_RANKED_UNITS && unit == EP_RANKED_UNITS; ++i)
        if (ep_ranked_units[i].character == character) unit = i;
    /* Only spawned enemies have an entry; the roster build before spawning
     * is left alone. */
    if (unit == EP_RANKED_UNITS) return;
    unsigned changed = 0;
    uint8_t ranks[LOADOUT_SLOTS] = {0};
    for (unsigned slot = 0; slot < LOADOUT_SLOTS; ++slot) {
        const uint8_t *record = loadout_skill_at(character, slot);
        const int family = record ? ep_ranked_family(loadout_word(record)) : -1;
        if (family < 0 || (ep_ranked_units[unit].authored >> slot & 1)) continue;
        uint8_t copy[LOADOUT_SKILL_SIZE];
        memcpy(copy, record, sizeof copy);
        copy[2] = ep_level_rank(level, ep_ranked[family].spread, ep_ranked[family].cap);
        copy[4] = copy[5] = 0;
        if (loadout_set_skill(character, slot, copy)) ranks[slot] = copy[2], ++changed;
    }
    static volatile LONG logged;
    if (changed && InterlockedIncrement(&logged) <= 120) {
        char line[160];
        snprintf(line, sizeof line,
            "Enemy ranks: class %u, level %u, Loremaster/Augment ranks [%u,%u,%u,%u,%u,%u,%u,%u].\r\n",
            character[0x49], level, ranks[0], ranks[1], ranks[2], ranks[3], ranks[4], ranks[5], ranks[6], ranks[7]);
        mm_log(line);
    }
}

static void ep_set_ranks(uint8_t *character) {
    if (character[0x50] != 2)
        return;
    const uint8_t level = character[0x4a]; /* Effective battle level. */
    ep_scale_ranked(character, level);
    if (ep_rank_mode == EP_RANK_OFF)
        return;
    if (ep_rank_mode == EP_RANK_LEVEL && !level)
        return;
    const uint8_t rank = ep_rank_mode == EP_RANK_LEVEL && level < EP_RANK_CAP ? level : EP_RANK_CAP;
    const unsigned spread = ep_rank_mode == EP_RANK_LEVEL ? ep_weapon_spread : 0;

    const uint8_t *skill_table;
    memcpy(&skill_table, mm_base + 0xd682f8, sizeof skill_table);
    if (!mm_readable(skill_table, 16) || memcmp(skill_table, "xlce", 4))
        return;

    uint32_t count, header_size, row_size;
    memcpy(&count, skill_table + 4, 4);
    memcpy(&header_size, skill_table + 8, 4);
    memcpy(&row_size, skill_table + 12, 4);
    if (header_size < 16 || row_size < 8)
        return;

    unsigned changed = 0;
    for (unsigned slot = 0; slot < 4; ++slot) {
        uint8_t *skill = character + 0xc0 + slot * 6;
        uint16_t id;
        memcpy(&id, skill, sizeof id);
        if (!id || id >= count)
            continue;
        const uint8_t *row = skill_table + header_size + (size_t)id * row_size;
        if (!mm_readable(row, 8))
            continue;
        /* The skill's rank type identifies its weapon family. This also
         * recognizes proficiency variants that share that rank type. */
        const unsigned weapon_family = row[7];
        if (weapon_family < 1 || weapon_family > 21 || (!spread && skill[2] == rank))
            continue;
        skill[2] = spread ? ep_level_rank(level, spread, EP_RANK_CAP) : rank;
        skill[4] = skill[5] = 0;
        ++changed;
    }
    static volatile LONG logged;
    if (changed && InterlockedIncrement(&logged) <= 120) {
        char line[120];
        snprintf(line, sizeof line,
            "Enemy proficiency: class %u, level %u, set %u equipped weapon ranks to %u.\r\n",
            character[0x49], level, changed, rank);
        mm_log(line);
    }
}

static uint16_t ep_before_finishers(uint8_t *character) {
    ep_set_ranks(character);
    return ((uint16_t (*)(uint8_t *))(mm_base + 0x331b40))(character);
}

/* Deployment already computed these stats from the original slots. The
 * same native refresh handles passives granted by the new loadout. */
static void ep_refresh_skill_stats(uint8_t *character) {
    const unsigned hp = el_u16(character + 0x10);
    const int full_hp = hp && hp == el_u16(character + 0x12e);
    ((void (*)(void *))(mm_base + 0x330650))(character);
    if (full_hp)
        el_put16(character + 0x10, el_u16(character + 0x12e));
}

static void ep_apply_loadout(uint8_t *unit, int fill_slots) {
    uint8_t *character = unit + 0x138;
    /* Let Class Experience see the final spellbooks when matching Augment. */
    if (ec_enabled && ep_spells_enabled && fill_slots)
        esp_fill_spells(unit);
    const unsigned skills_added = (ep_plain_skills || ec_enabled) && fill_slots ? es_fill_skills(unit) : 0;
    if (skills_added)
        ep_refresh_skill_stats(character);
    if (!ec_enabled && ep_spells_enabled && fill_slots)
        esp_fill_spells(unit);
    ep_set_ranks(character);
    // In level mode, use the final rank before adding optional finishers.
    if (ep_finishers_enabled && (fill_slots || ep_rank_mode != EP_RANK_LEVEL))
        ef_add_finishers(character);
}

static void ep_finish_loadout(uint8_t *unit, int fill_slots) {
    if (ep_finish) ep_apply_loadout(unit, fill_slots);
}
/* run 0: what the project has set. A run gives its enemies their ranks itself,
 * in their rows (rush_dress.h), so nothing changes them here. */
static void ep_switch(int run, int skills, int finishers) {
    if (!ep_story.ready) return;
    ep_plain_skills = run ? skills && ep_story.skills_known : ep_story.skills;
    ep_skills_enabled = ep_plain_skills || ep_story.careers;
    ep_finishers_enabled = run ? finishers != 0 : ep_story.finishers;
    ep_rank_mode = run ? EP_RANK_OFF : ep_story.ranks;
    ep_finish = ep_story.finish || (run && (ep_plain_skills || ep_finishers_enabled));
}

static uint8_t *ep_spawn(void *units, const uint8_t *character, uint32_t position,
                         uint32_t flags, int index, uint32_t mode, uint8_t id) {
    typedef uint8_t *(*Spawn)(void *, const uint8_t *, uint32_t, uint32_t,
                              int, uint32_t, uint8_t);
    uint8_t *unit = ((Spawn)(mm_base + 0x376d90))(units, character, position,
                                               flags, index, mode, id);
    if (ec_enabled) ec_bind_entry(character, unit);
    if (unit && ec_enabled && vs_is_training()) {
        ec_versus(unit, character);
        return unit;
    }
    if (unit && unit[0x188] == 2) {
        ep_note_ranked(unit + 0x138);
        if (ep_item_pool)
            ei_fill_items(unit, ep_item_pool);
        if (el_enabled && el_locked && (ep_skills_enabled || ep_spells_enabled || ep_rank_mode == EP_RANK_LEVEL))
            el_adjust(unit, el_target);
        ep_apply_loadout(unit, !el_enabled || el_locked);
    } else if (unit && unit[0x188] == 3 && es_own_fill && !ec_enabled) {
        /* The third side of a battle of a Rush run fights as well as the enemies. */
        ep_apply_loadout(unit, 1);
    }
    return unit;
}

static void mm_install_enemy_loadouts(const wchar_t *config) {
    enum EpRankMode rank_mode = EP_RANK_OFF;
    if (GetPrivateProfileIntW(L"EnemyProficiency", L"ScaleToLevel", 0, config))
        rank_mode = EP_RANK_LEVEL;
    else if (GetPrivateProfileIntW(L"EnemyProficiency", L"Enabled", 0, config))
        rank_mode = EP_RANK_FIXED;
    const int finishers_enabled = GetPrivateProfileIntW(L"EnemyFinishers", L"Enabled", 0, config) != 0;
    const int plain = GetPrivateProfileIntW(L"EnemySkills", L"Enabled", 0, config) != 0;
    const int careers = GetPrivateProfileIntW(L"EnemyClasses", L"Enabled", 0, config) &&
        GetPrivateProfileIntW(L"ClassLevels", L"Enabled", 0, config);
    const int skills_enabled = plain || careers;
    const int spells_enabled = GetPrivateProfileIntW(L"EnemySpells", L"Enabled", 0, config) != 0;
    unsigned item_pool = GetPrivateProfileIntW(L"EnemyItems", L"Pool", 0, config);
    const unsigned weapon_spread = GetPrivateProfileIntW(L"EnemyProficiency", L"Spread", 0, config);
    int ranked = 0;
    if (GetPrivateProfileIntW(L"PSPRankedSkills", L"Enabled", 0, config)) {
        static const wchar_t *const keys[2][4] = {
            {L"Loremaster", L"LoreEnemyLevel", L"LoreEnemySpread", L"LoreCap"},
            {L"Augment", L"AugmentEnemyLevel", L"AugmentEnemySpread", L"AugmentCap"}};
        for (unsigned f = 0; f < 2; ++f) {
            const unsigned restored = GetPrivateProfileIntW(L"PSPRankedSkills", keys[f][0], 1, config) != 0;
            const unsigned on = GetPrivateProfileIntW(L"PSPActionValues", keys[f][1], 0, config) == 1;
            const unsigned spread = GetPrivateProfileIntW(L"PSPActionValues", keys[f][2], 2, config);
            const unsigned cap = GetPrivateProfileIntW(L"PSPActionValues", keys[f][3], 40, config);
            if (restored && on) {
                ep_ranked[f].on = 1;
                ep_ranked[f].spread = spread <= 10 ? spread : 2;
                ep_ranked[f].cap = cap >= 1 && cap <= 40 ? cap : 40;
                ranked = 1;
            }
        }
    }
    static const uint8_t item_setter[] = {0x48,0x63,0xc2,0x66,0x44,0x89,0x04,0x41,0x44,0x88,0x4c,0x08,0x08,0xc6,0x44,0x08,0x0c,0x00,0xc3};
    if (item_pool && (item_pool > EI_ALL || memcmp(mm_base + 0x3bc7e0, item_setter, sizeof item_setter))) {
        mm_log("Enemy items: invalid pool or native item setter differs.\r\n");
        item_pool = 0;
    }
    if (rank_mode == EP_RANK_OFF && !finishers_enabled && !skills_enabled && !spells_enabled && !item_pool && !ranked && !mm_for_rush) {
        ep_ranked[0].on = ep_ranked[1].on = 0;
        return;
    }
    static const uint8_t scan_entry[] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
    if (skills_enabled && memcmp(mm_base + 0x43f2e0, scan_entry, sizeof scan_entry)) {
        mm_log("Enemy skills: native skill-learning scan differs.\r\n");
        return;
    }
    static const uint8_t refresh_entry[] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c};
    if (skills_enabled && memcmp(mm_base + 0x330650, refresh_entry, sizeof refresh_entry)) {
        mm_log("Enemy skills: native stat refresh differs.\r\n");
        return;
    }
    ep_story.skills_known = !memcmp(mm_base + 0x43f2e0, scan_entry, sizeof scan_entry) &&
                            !memcmp(mm_base + 0x330650, refresh_entry, sizeof refresh_entry);
    const struct {
        unsigned address;
        uint8_t original[5];
        void *callback;
    } sites[] = {
        {0x335e6c, {0xe8,0xcf,0xbc,0xff,0xff}, (void *)ep_before_finishers},
        {0x37511a, {0xe8,0x71,0x1c,0x00,0x00}, (void *)ep_spawn},
    };
    const unsigned first = rank_mode == EP_RANK_OFF ? 1 : 0;
    const unsigned count = sizeof sites / sizeof sites[0];
    for (unsigned i = first; i < count; ++i) {
        if (memcmp(mm_base + sites[i].address, sites[i].original, 5)) {
            mm_log("Enemy proficiency: native character or deployment call differs.\r\n");
            ep_ranked[0].on = ep_ranked[1].on = 0;
            return;
        }
    }
    uint8_t *relay = mm_near_page();
    if (!relay) {
        mm_log("Enemy proficiency: relay allocation failed.\r\n");
        ep_ranked[0].on = ep_ranked[1].on = 0;
        return;
    }
    for (unsigned i = first; i < count; ++i)
        mm_abs_jump(relay + i * 16, sites[i].callback);
    FlushInstructionCache(GetCurrentProcess(), relay, count * 16);
    for (unsigned i = first; i < count; ++i) {
        uint8_t *site = mm_base + sites[i].address;
        uint8_t patch[5] = {0xe8};
        int32_t displacement = (int32_t)((intptr_t)(relay + i * 16) - (intptr_t)(site + 5));
        memcpy(patch + 1, &displacement, sizeof displacement);
        if (!mm_write(site, patch, sizeof patch)) {
            for (unsigned j = first; j <= i; ++j)
                mm_write(mm_base + sites[j].address, sites[j].original, 5);
            mm_log("Enemy proficiency: installation failed.\r\n");
            ep_ranked[0].on = ep_ranked[1].on = 0;
            return;
        }
    }
    ep_rank_mode = rank_mode;
    ep_finishers_enabled = finishers_enabled;
    ep_skills_enabled = skills_enabled;
    ep_plain_skills = plain;
    ep_spells_enabled = spells_enabled;
    ep_item_pool = item_pool;
    ep_weapon_spread = rank_mode == EP_RANK_LEVEL && weapon_spread <= 10 ? weapon_spread : 0;
    ep_seed ^= (uint32_t)GetTickCount() * 2654435761u;
    if (item_pool)
        mm_log("Enemy items: filling vacant enemy slots from the configured pool.\r\n");
    ep_story.careers = careers;
    ep_story.skills = plain;
    ep_story.finishers = finishers_enabled;
    ep_story.ranks = rank_mode;
    ep_story.finish = ep_finish = skills_enabled || spells_enabled || (finishers_enabled && rank_mode == EP_RANK_LEVEL);
    ep_story.ready = 1;
    if (ep_finish || mm_for_rush)
        el_finish_loadout = ep_finish_loadout;
    if (rank_mode == EP_RANK_LEVEL || ranked)
        el_refresh_ranks = ep_set_ranks;
    if (skills_enabled)
        mm_log("Enemy skills: filling vacant enemy slots from class and level.\r\n");
    if (spells_enabled)
        mm_log("Enemy spells: filling vacant enemy slots from class spell-set thresholds.\r\n");
    if (rank_mode == EP_RANK_FIXED)
        mm_log("Enemy proficiency: rank 40 enabled for equipped enemy weapon skills.\r\n");
    if (rank_mode == EP_RANK_LEVEL) {
        char line[140];
        snprintf(line, sizeof line,
            "Enemy proficiency: equipped enemy weapon ranks follow battle level, up to 40 (spread %u).\r\n",
            ep_weapon_spread);
        mm_log(line);
    }
    if (ranked) {
        char line[200];
        snprintf(line, sizeof line,
            "Enemy ranks: Loremaster %s (spread %u, cap %u), Augment %s (spread %u, cap %u) follow battle level.\r\n",
            ep_ranked[0].on ? "on" : "off", ep_ranked[0].spread, ep_ranked[0].cap,
            ep_ranked[1].on ? "on" : "off", ep_ranked[1].spread, ep_ranked[1].cap);
        mm_log(line);
    }
    if (finishers_enabled)
        mm_log("Enemy finishers: automatic assignment enabled for deployed enemies.\r\n");
}
