/* Included after effect_runtime.c. Preserve the native icon fallbacks. */
typedef const char *(*CustomIconName)(unsigned);
static CustomIconName ci_native[4];
static uint16_t ci_stock_skills[65536], ci_stock_effects[65536];

static int ci_read_choices(const wchar_t *config, const wchar_t *section, uint16_t *icons, unsigned bank) {
    static wchar_t entries[32768];
    DWORD length = GetPrivateProfileSectionW(section, entries, 32768, config);
    if (!length || length >= 32766) return 0;
    int present = 0;
    for (const wchar_t *line = entries; *line; line += wcslen(line) + 1) {
        wchar_t *separator, *end;
        if (*line < L'0' || *line > L'9') continue;
        unsigned long id = wcstoul(line, &separator, 10);
        if (*separator != L'=' || !id || id >= 65536 ||
            separator[1] < L'0' || separator[1] > L'9') continue;
        unsigned long icon = wcstoul(separator + 1, &end, 10);
        if (*end || icon >= 2000) continue;
        icons[id] = (uint16_t)((bank << 12) | (icon + 1));
        present = 1;
    }
    return present;
}

static const unsigned char *ci_row(const unsigned char *table, unsigned id, unsigned stride) {
    if (!table || id >= book_u32(table + 4) || book_u32(table + 12) != stride) return NULL;
    return table + book_u32(table + 8) + (size_t)id * stride;
}

static unsigned ci_word(const unsigned char *data) {
    return data[0] | ((unsigned)data[1] << 8);
}

static const char *ci_lookup(unsigned bank, unsigned id) {
    unsigned effect = id;
    if (bank == 2) {
        const unsigned char *skills = sb_table(CI_SKILLS);
        unsigned stride = skills ? book_u32(skills + 12) : 0;
        const unsigned char *skill = stride == 102 || stride == 166 ? ci_row(skills, id, stride) : NULL;
        if (skill && skill[2] && id < 65536 && ci_stock_skills[id])
            return ci_native[1](ci_stock_skills[id] - 1);
        effect = skill && skill[2] ? ci_word(skill + 4) : 0;
    }
    const unsigned char *row = effect ? ci_row(sb_table(CI_EFFECTS), effect, 180) : NULL;
    if (row && row[2]) {
        unsigned choice = effect < 65536 ? ci_stock_effects[effect] : 0;
        if ((choice >> 12) == bank)
            return ci_native[bank - 1]((choice & 0xfff) - 1);
        if (row[0xac] == bank) {
            unsigned icon = ci_word(row + 0xaa);
            if (icon >= 2000 && icon <= 9999)
                return ((CustomIconName)(mm_base + CI_EFFECT_ICON))(effect);
        }
    }
    return ci_native[bank - 1](id);
}

static const char *ci_spell(unsigned id) { return ci_lookup(1, id); }
static const char *ci_skill(unsigned id) { return ci_lookup(2, id); }
static const char *ci_finisher(unsigned id) { return ci_lookup(3, id); }

static const char *ci_effect(unsigned id) {
    const unsigned char *row = ci_row(sb_table(CI_EFFECTS), id, 180);
    unsigned choice = id < 65536 ? ci_stock_effects[id] : 0;
    if (row && row[2] && choice)
        return ci_native[(choice >> 12) - 1]((choice & 0xfff) - 1);
    return ci_native[3](id);
}

static int ci_install(int effect_choices) {
    static const unsigned sites[][2] = {CI_NATIVE_SITES, {CI_EFFECT_ICON, CI_EFFECTS}};
    static const CustomIconName dispatch[] = {ci_spell, ci_skill, ci_finisher, ci_effect};
    const unsigned count = effect_choices ? 4 : 3;
    unsigned char before[4][11], after[4][11];
    for (unsigned i = 0; i < count; ++i) {
        const unsigned site = sites[i][0], pattern = sites[i][1];
        const int32_t offset = (int32_t)(pattern - (site + 11));
        unsigned char prologue[] = {0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x15};
        if (i == 3) {
            prologue[4] = 0x4c;
            prologue[6] = 0x05;
        }
        memcpy(before[i], prologue, sizeof(prologue));
        memcpy(before[i] + sizeof(prologue), &offset, sizeof(offset));
        if (memcmp(mm_base + site, before[i], sizeof(before[i]))) return 0;
    }
    unsigned char *page = mm_near_page();
    if (!page) return 0;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned site = sites[i][0];
        unsigned char *relay = page + i * 48, *native = relay + 16;
        const intptr_t offset = (mm_base + sites[i][1]) - (native + 11);
        memset(after[i], 0x90, sizeof(after[i]));
        if (offset < INT32_MIN || offset > INT32_MAX || !sb_branch(after[i], site, relay)) {
            VirtualFree(page, 0, MEM_RELEASE);
            return 0;
        }
        after[i][0] = 0xe9;
        const int32_t relative = (int32_t)offset;
        mm_abs_jump(relay, (void *)dispatch[i]);
        memcpy(native, before[i], sizeof(before[i]));
        memcpy(native + 7, &relative, sizeof(relative));
        mm_abs_jump(native + 11, mm_base + site + 11);
        ci_native[i] = (CustomIconName)native;
    }
    FlushInstructionCache(GetCurrentProcess(), page, count * 48);
    for (unsigned i = 0; i < count; ++i) {
        if (mm_write(mm_base + sites[i][0], after[i], sizeof(after[i]))) continue;
        int restored = 1;
        for (unsigned j = 0; j <= i; ++j)
            if (!mm_write(mm_base + sites[j][0], before[j], sizeof(before[j]))) restored = 0;
        if (restored) VirtualFree(page, 0, MEM_RELEASE);
        return 0;
    }
    return 1;
}

static void mm_install_custom_icons(const wchar_t *config) {
    int skills = ci_read_choices(config, L"StockSkillIconSkill", ci_stock_skills, 0);
    int actions = ci_read_choices(config, L"StockSkillIconEffect", ci_stock_effects, 2);
    actions |= ci_read_choices(config, L"StockSkillIconSpell", ci_stock_effects, 1);
    actions |= ci_read_choices(config, L"StockSkillIconFinisher", ci_stock_effects, 3);
    if (skills || actions || GetPrivateProfileIntW(L"CustomIcons", L"Enabled", 0, config))
        mm_log(ci_install(actions) ? "Ability icons installed.\r\n" : "Ability icons could not be installed.\r\n");
}
