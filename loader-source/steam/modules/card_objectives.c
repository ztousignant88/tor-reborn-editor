/* Card objective fallback (Menu controls > Disable battlefield card spawns >
 * Replace buff card objectives).
 *
 * With [BuffCardSpawns] Disabled=1 and ReplaceObjectives=1, every bonus
 * objective pairing (battle data entry 68, 2-byte rows: condition, reward)
 * whose condition is 2 "Obtain a buff card." gets the first condition listed in
 * Replacements= (default 3,9) that no pool showing that pairing already lists.
 * Only the condition byte changes: the reward and the pairing id (the save's
 * completion bit) stay, so progress carries over, and turning the option off
 * brings the card objectives back. Game files are not changed.
 *
 * The game fills its battle-data object 0xD68290 in one place: the call at
 * 0x2C23E4 (to 0x2D4A30, rcx = 0xD68290). That call is wrapped so the swap runs
 * right after every load. If the data is already loaded when the loader
 * starts, the swap runs at once as well.
 *
 * Tables (pointers in that object; each "xlce", u32 count, u32 16, u32 row size):
 *   stages (17)     0xD682E8, 230 bytes, five u16 pool ids at +0x30;
 *   pools (67)      0xD68460, 22 bytes: shown, 0, ten u16 pairing ids;
 *   pairings (68)   0xD68468, 2 bytes: condition, reward;
 *   conditions (69) 0xD68470 (only its count is used).
 * Only pools that a stage uses are looked at. A pairing's replacement is chosen
 * once for all its pools, so a condition is skipped when any of them lists it.
 */
enum {
    CO_SITE = 0x2c23e4, CO_LOAD = 0x2d4a30,
    CO_STAGES = 0xd682e8, CO_POOLS = 0xd68460, CO_PAIRS = 0xd68468, CO_CONDITIONS = 0xd68470,
    CO_CARD = 2, CO_MAX = 4, CO_POOL_SLOTS = 10,
};

static unsigned co_list[CO_MAX], co_count;
static void (*co_previous)(void *);

static unsigned co_u32(const uint8_t *p) {
    uint32_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

static unsigned co_u16(const uint8_t *p) {
    uint16_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

/* The rows of one loaded table, or NULL unless the header and every row check out.
 * stride 0 accepts any row size. */
static uint8_t *co_table(unsigned pointer_rva, unsigned stride, unsigned *count) {
    uint8_t *table;
    memcpy(&table, mm_base + pointer_rva, sizeof table);
    if (!mm_readable(table, 16) || memcmp(table, "xlce", 4) || co_u32(table + 8) != 16 ||
        (stride && co_u32(table + 12) != stride))
        return NULL;
    *count = co_u32(table + 4);
    if (!*count || !mm_readable(table + 16, (size_t)co_u32(table + 12) * *count))
        return NULL;
    return table + 16;
}

static void co_apply(const char *when) {
    unsigned stage_count, pool_count, pair_count, condition_count;
    const uint8_t *stages = co_table(CO_STAGES, 230, &stage_count);
    const uint8_t *pools = co_table(CO_POOLS, 22, &pool_count);
    uint8_t *pairs = co_table(CO_PAIRS, 2, &pair_count);
    const uint8_t *conditions = co_table(CO_CONDITIONS, 0, &condition_count);
    char line[400];
    if (!stages || !pools || !pairs || !conditions) {
        snprintf(line, sizeof line, "Card objectives: the battle data could not be read %s; card objectives unchanged.\r\n", when);
        mm_log(line);
        return;
    }
    uint8_t *used = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, pool_count);
    if (!used) {
        mm_log("Card objectives: out of memory; card objectives unchanged.\r\n");
        return;
    }
    for (unsigned stage = 0; stage < stage_count; ++stage)
        for (unsigned variant = 0; variant < 5; ++variant) {
            const unsigned pool = co_u16(stages + (size_t)stage * 230 + 0x30 + 2 * variant);
            if (pool && pool < pool_count)
                used[pool] = 1;
        }
    unsigned replaced[CO_MAX] = {0}, kept = 0, failed = 0, cards = 0;
    for (unsigned pair = 1; pair < pair_count; ++pair) {
        if (pairs[2 * pair] != CO_CARD)
            continue;
        ++cards;
        unsigned listed = 0; /* bit k: co_list[k] already shown beside this pairing */
        for (unsigned k = 0; k < co_count; ++k)
            if (co_list[k] >= condition_count)
                listed |= 1u << k;
        for (unsigned pool = 1; pool < pool_count; ++pool) {
            if (!used[pool])
                continue;
            const uint8_t *row = pools + (size_t)pool * 22 + 2;
            int holds = 0;
            for (unsigned slot = 0; slot < CO_POOL_SLOTS; ++slot)
                holds |= co_u16(row + 2 * slot) == pair;
            if (!holds)
                continue;
            for (unsigned slot = 0; slot < CO_POOL_SLOTS; ++slot) {
                const unsigned other = co_u16(row + 2 * slot);
                if (!other || other == pair || other >= pair_count)
                    continue;
                for (unsigned k = 0; k < co_count; ++k)
                    if (pairs[2 * other] == co_list[k])
                        listed |= 1u << k;
            }
        }
        unsigned pick = 0;
        while (pick < co_count && (listed >> pick & 1))
            ++pick;
        if (pick == co_count) {
            ++kept;
            continue;
        }
        const uint8_t condition = (uint8_t)co_list[pick];
        if (mm_write(pairs + 2 * pair, &condition, 1))
            ++replaced[pick];
        else
            ++failed;
    }
    HeapFree(GetProcessHeap(), 0, used);
    int at = snprintf(line, sizeof line, "Card objectives %s: %u buff card objectives", when, cards);
    for (unsigned k = 0; k < co_count && at > 0 && at < (int)sizeof line; ++k)
        at += snprintf(line + at, sizeof line - at, "%s %u became objective %u", k ? "," : ";", replaced[k], co_list[k]);
    if (at > 0 && at < (int)sizeof line && kept)
        at += snprintf(line + at, sizeof line - at, "; %u kept (every replacement already shown there)", kept);
    else if (at > 0 && at < (int)sizeof line && cards)
        at += snprintf(line + at, sizeof line - at, "; none kept");
    if (at > 0 && at < (int)sizeof line && failed)
        at += snprintf(line + at, sizeof line - at, "; %u could not be written", failed);
    if (at > 0 && at < (int)sizeof line)
        at += snprintf(line + at, sizeof line - at, ".\r\n");
    if (at < 0 || at >= (int)sizeof line) /* cut short: still end the line */
        memcpy(line + sizeof line - 6, "...\r\n", 6);
    mm_log(line);
}

static void co_load_hook(void *data) {
    co_previous(data);
    co_apply("after the game loaded its battle data");
}

static void mm_install_card_objectives(const wchar_t *config) {
    if (!GetPrivateProfileIntW(L"BuffCardSpawns", L"ReplaceObjectives", 0, config))
        return;
    wchar_t text[64];
    GetPrivateProfileStringW(L"BuffCardSpawns", L"Replacements", L"3,9", text, 64, config);
    co_count = 0;
    for (const wchar_t *p = text; *p && co_count < CO_MAX;) {
        if (*p < L'0' || *p > L'9') {
            ++p;
            continue;
        }
        unsigned id = 0;
        while (*p >= L'0' && *p <= L'9' && id < 1000)
            id = id * 10 + (unsigned)(*p++ - L'0');
        int repeated = 0;
        for (unsigned k = 0; k < co_count; ++k)
            repeated |= co_list[k] == id;
        if (id && id <= 255 && id != CO_CARD && !repeated)
            co_list[co_count++] = id;
    }
    if (!co_count) {
        mm_log("Card objectives: no replacement objectives listed; card objectives unchanged.\r\n");
        return;
    }
    uint8_t *site = mm_base + CO_SITE;
    int32_t relative;
    memcpy(&relative, site + 1, sizeof relative);
    uint8_t *target = site + 5 + relative;
    if (site[0] != 0xe8 || !mm_readable(target, 16)) {
        mm_log("Card objectives: the battle data load call differs; card objectives unchanged.\r\n");
        return;
    }
    uint8_t *relay = mm_near_page();
    if (!relay) {
        mm_log("Card objectives: no relay available; card objectives unchanged.\r\n");
        return;
    }
    co_previous = (void (*)(void *))target;
    mm_abs_jump(relay, (void *)co_load_hook);
    FlushInstructionCache(GetCurrentProcess(), relay, 14);
    uint8_t patch[5] = {0xe8};
    const int32_t to_relay = (int32_t)(relay - (site + 5));
    memcpy(patch + 1, &to_relay, sizeof to_relay);
    if (!mm_write(site, patch, sizeof patch)) {
        mm_log("Card objectives: the battle data load hook could not be written; card objectives unchanged.\r\n");
        return;
    }
    char line[200];
    int at = snprintf(line, sizeof line, "Card objectives: buff card objectives are replaced with objective");
    for (unsigned k = 0; k < co_count && at > 0 && at < (int)sizeof line; ++k)
        at += snprintf(line + at, sizeof line - at, "%s %u", k ? (k + 1 == co_count ? " or" : ",") : "", co_list[k]);
    if (at > 0 && at < (int)sizeof line)
        snprintf(line + at, sizeof line - at, " (wrapping %s).\r\n",
                 target == mm_base + CO_LOAD ? "the native battle data load" : "another module's hook");
    mm_log(line);
    unsigned loaded;
    if (co_table(CO_PAIRS, 2, &loaded))
        co_apply("at start");
}
