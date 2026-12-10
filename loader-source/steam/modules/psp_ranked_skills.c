/* Steam 1.0.8. The HP formula's B sum and the two recovery sums are in
 * hundredths. Keep the original sums, elemental modifiers and final rounding. */
enum { RANKED_FIRST = 22, RANKED_LAST = 38 };
typedef struct { int attack, defense, cap, gear_extra; } RankedFamily;
static RankedFamily ranked_lore, ranked_augment;
static unsigned ranked_recruitment;
__attribute__((used)) static uint64_t ranked_enabled_mask;

int psp_ranked_enabled(unsigned skill) {
    return skill >= RANKED_FIRST && skill <= RANKED_LAST && ((ranked_enabled_mask >> skill) & 1);
}

static const RankedFamily *ranked_settings(unsigned skill) {
    return skill < 31 ? &ranked_lore : &ranked_augment;
}

static const uint8_t *ranked_slot(const uint8_t *character, unsigned skill, int *index) {
    typedef int8_t (*Slot)(const uint8_t *, uint16_t);
    int slot = ((Slot)(mm_base + 0x3338f0))(character, (uint16_t)skill);
    if (slot < 0 || slot >= 8) return NULL;
    const uint8_t *record = character + 0xc0 + slot*6;
    if (loadout_word(record) != skill) return NULL;
    if (index) *index = slot;
    return record;
}

static unsigned ranked_family(const uint8_t *battle_unit) {
    if (!battle_unit) return 0;
    typedef uint8_t (*Tribe)(const uint8_t *);
    return ((Tribe)(mm_base + 0x333b20))(battle_unit + 0x138);
}

static unsigned ranked_element(const uint8_t *context) {
    uint32_t element;
    memcpy(&element, context + 0x20, sizeof element);
    return element <= 8 ? element : 0;
}

/* Use the same unavailable-unit guard as the stock weapon term. Rank lookup
 * also sees equipment bonuses and the second bank when Expanded Loadout is on. */
static const uint8_t *ranked_character(const uint8_t *unit) {
    struct CharacterView { const uint8_t *character; uint8_t unavailable; } view;
    typedef void *(*Resolve)(const uint8_t *, struct CharacterView *);
    if (!unit) return NULL;
    ((Resolve)(mm_base + 0x3418c0))(unit, &view);
    return view.unavailable ? NULL : view.character;
}

static unsigned ranked_get(const uint8_t *character, unsigned id) {
    if (!character || !psp_ranked_enabled(id)) return 0;
    typedef int (*Rank)(const uint8_t *, uint16_t);
    int rank = ((Rank)(mm_base + 0x333730))(character, (uint16_t)id);
    const RankedFamily *family = ranked_settings(id);
    if (rank > family->cap) {
        const uint8_t *record = ranked_slot(character, id, NULL);
        /* On an older save the trained rank may exceed the project's new cap.
         * Only equipment can contribute above it. Keep the saved rank intact. */
        if (record && record[2] > family->cap && rank > family->cap + record[3])
            rank = family->cap + record[3];
        if (rank > family->cap + family->gear_extra) rank = family->cap + family->gear_extra;
    }
    return rank > 0 ? (unsigned)rank : 0;
}

static int ranked_bonus(const uint8_t *holder, const uint8_t *opponent, unsigned element,
                        int lore_weight, int augment_weight) {
    const uint8_t *character = ranked_character(holder);
    if (!character) return 0;
    unsigned tribe = ranked_family(opponent);
    int lore = (tribe >= 1 && tribe <= 9) ? (int)ranked_get(character, 21 + tribe) : 0;
    int augment = element ? (int)ranked_get(character, 30 + element) : 0;
    return lore * lore_weight + augment * augment_weight;
}

typedef int (*RankedHpSum)(void *, const uint8_t *, const uint8_t *, const uint8_t *,
                            const uint8_t *, const uint8_t *, uint16_t, uint8_t);
#define RANKED_HP_ARGS const uint8_t *ctx, const uint8_t *holder, const uint8_t *attacker, \
    const uint8_t *target, const uint8_t *row, const uint8_t *keys, uint16_t weapon, uint8_t category
static int ranked_hp(RANKED_HP_ARGS, int defense) {
    int value = ((RankedHpSum)(mm_base + 0x3893b0))(NULL, holder, attacker, target, row, keys, weapon, category);
    const uint8_t *table;
    memcpy(&table, mm_base + 0xd683a0, sizeof table);
    uint32_t stride;
    memcpy(&stride, table + 12, 4);
    if (!stride || row < keys) return value;
    size_t index = (size_t)(row - keys) / stride;
    if (index == 29 || index == 30 || index == 39) return value;
    int lore = defense ? ranked_lore.defense : ranked_lore.attack;
    int augment = defense ? ranked_augment.defense : ranked_augment.attack;
    if (index == 40) { lore = 0; augment = ranked_augment.defense ? ranked_augment.defense + 1 : 0; }
    return value + ranked_bonus(holder, defense ? attacker : target, ranked_element(ctx), 100*lore, 100*augment);
}
__attribute__((used)) static int ranked_attack(RANKED_HP_ARGS) {
    return ranked_hp(ctx, holder, attacker, target, row, keys, weapon, category, 0);
}
__attribute__((used)) static int ranked_defense(RANKED_HP_ARGS) {
    return ranked_hp(ctx, holder, attacker, target, row, keys, weapon, category, 1);
}
/* 3893b0 overwrites RCX before its first read. R13 still contains the resolved
 * action descriptor at both calls. The native stack arguments stay in place. */
__attribute__((naked)) static void ranked_attack_bridge(void) { __asm__("mov %r13,%rcx\n jmp ranked_attack"); }
__attribute__((naked)) static void ranked_defense_bridge(void) { __asm__("mov %r13,%rcx\n jmp ranked_defense"); }

typedef int (*RankedStatSum)(void *, const uint8_t *, const uint8_t *);
static int ranked_minor(uintptr_t native, const uint8_t *other, const uint8_t *unit,
                        const uint8_t *row, const uint8_t *context) {
    int value = ((RankedStatSum)(mm_base + native))(NULL, unit, row);
    unsigned tribe = ranked_family(other), element = ranked_element(context);
    int16_t lore = 0, augment = 0;
    if (tribe >= 1 && tribe <= 9) memcpy(&lore, row + 0x40 + 2*(tribe-1), 2);
    if (element) memcpy(&augment, row + 0x30 + 2*(element-1), 2);
    return value + ranked_bonus(unit, other, element, lore, augment);
}
__attribute__((used)) static int ranked_heal(const uint8_t *other, const uint8_t *unit,
                                             const uint8_t *row, const uint8_t *context) {
    return ranked_minor(0x38a790, other, unit, row, context);
}
__attribute__((used)) static int ranked_mp(const uint8_t *other, const uint8_t *unit,
                                           const uint8_t *row, const uint8_t *context) {
    return ranked_minor(0x38b460, other, unit, row, context);
}
/* Both native stat sums discard their first argument. The MP action
 * descriptor is the fifth argument of the enclosing function. */
__attribute__((naked)) static void ranked_heal_bridge(void) { __asm__("mov %rsi,%rcx\n mov %r14,%r9\n jmp ranked_heal"); }
__attribute__((naked)) static void ranked_mp_bridge(void) { __asm__("mov %rsi,%rcx\n mov 0x98(%rsp),%r9\n jmp ranked_mp"); }

__attribute__((used)) static unsigned ranked_loyalty(const uint8_t *caster, const uint8_t *target) {
    unsigned loyalty = target[0x17d], family = ranked_family(target);
    if (family < 1 || family > 9) return loyalty;
    unsigned discount = ranked_recruitment * ranked_get(ranked_character(caster), 21 + family);
    return loyalty > discount ? loyalty - discount : 0;
}
__attribute__((naked)) static void ranked_recruit_bridge(void) {
    __asm__("push %rdx\n sub $0x40,%rsp\n movups %xmm3,0x20(%rsp)\n movups %xmm5,0x30(%rsp)\n"
            "mov %rbx,%rcx\n mov %rdi,%rdx\n call ranked_loyalty\n"
            "movups 0x20(%rsp),%xmm3\n movups 0x30(%rsp),%xmm5\n add $0x40,%rsp\n pop %rdx\n ret");
}

/* Put matching equipped slots into the game's per-action XP mask. The
 * result consumer awards XP only on commit. Repeated targets sharing a race
 * set the same bit. Stock weapon, parry and resist bits survive. */
static void ranked_mark(uint16_t *mask, const uint8_t *character, unsigned skill) {
    if (!psp_ranked_enabled(skill)) return;
    int slot;
    const uint8_t *record = ranked_slot(character, skill, &slot);
    if (record && record[2] < ranked_settings(skill)->cap) *mask |= (uint16_t)(1u << slot);
}
static void ranked_action_mask(uint16_t *parry_mask, const uint8_t *actor, const uint8_t *target,
                               const uint8_t *command) {
    typedef void (*Parry)(uint16_t *, const uint8_t *, const uint8_t *, const uint8_t *);
    ((Parry)(mm_base + 0x38bd30))(parry_mask, actor, target, command);
    const uint8_t *character = ranked_character(actor);
    if (!character || !target) return;
    unsigned tribe = ranked_family(target), element = ranked_element(command - 0x10);
    if (tribe >= 1 && tribe <= 9) ranked_mark(parry_mask + 1, character, 21 + tribe);
    if (element) ranked_mark(parry_mask + 1, character, 30 + element);
}

static uint8_t ranked_menu(uint16_t id) {
    if (psp_ranked_enabled(id)) return 1;
    return ((uint8_t (*)(uint16_t))(mm_base + 0x4474f0))(id);
}

/* Several abilities pick the strongest weapon school or list the available
 * weapon schools. Those selectors also use the rank-bank key. Hide our two
 * nonweapon families only in the copy passed to those selectors. */
static void ranked_weapon_candidates(uint8_t out[26], const uint8_t *slots) {
    memcpy(out, slots, 26);
    for (int i=0; i<4; ++i) {
        uint8_t *slot=out+2+6*i;
        uint16_t id=loadout_word(slot);
        if (psp_ranked_enabled(id)) memset(slot,0,6);
    }
}
static unsigned ranked_best_weapon(const uint8_t *slots) {
    uint8_t weapons[26];
    ranked_weapon_candidates(weapons,slots);
    return ((unsigned (*)(const uint8_t *))(mm_base+0x4483c0))(weapons);
}
static void *ranked_weapon_list(const uint8_t *slots, void *result) {
    uint8_t weapons[26];
    ranked_weapon_candidates(weapons,slots);
    return ((void *(*)(const uint8_t *,void *))(mm_base+0x4487b0))(weapons,result);
}
static void ranked_award(void *action, uint8_t *actor, unsigned slot, unsigned xp, uint8_t announce) {
    typedef void (*Award)(void *,uint8_t *,unsigned,unsigned,uint8_t);
    uint8_t *record=actor+0x1f8+6*slot;
    const unsigned id=loadout_word(record), rank=record[2], before=loadout_word(record+4);
    if (psp_ranked_enabled(id) && rank >= (unsigned)ranked_settings(id)->cap) return;
    ((Award)(mm_base+0x44b4b0))(action,actor,slot,xp,announce);
    if (psp_ranked_enabled(id)) {
        static LONG logged;
        if (InterlockedIncrement(&logged)<=24) {
            char line[120];
            snprintf(line,sizeof line,"PSP ranked skill %u: rank %u -> %u, XP %u -> %u.\r\n",
                     id,rank,(unsigned)record[2],before,(unsigned)loadout_word(record+4));
            mm_log(line);
        }
    }
}

/* 448320 also serves Expanded Loadout. It writes a three-byte weapon mask
 * using skill-row byte 7 as the index. Keep nonweapon ranks out of that mask. */
__attribute__((used)) static void *ranked_mask_continue, *ranked_mask_next, *ranked_init_continue;
__attribute__((naked)) static void ranked_finisher_mask(void) {
    __asm__("movzbl 7(%rdx,%rax),%edx\n cmp $21,%edx\n ja 1f\n jmp *ranked_mask_continue(%rip)\n"
            "1: jmp *ranked_mask_next(%rip)");
}
/* Learning the same skill in another class must retain the existing bank. */
__attribute__((naked)) static void ranked_init_bank(void) {
    __asm__("cmp $38,%edx\n ja 1f\n btq %rdx,ranked_enabled_mask(%rip)\n jnc 1f\n cmpb $0,(%r10,%rdx,8)\n jne 2f\n"
            "1: mov 0x18(%rsp),%rax\n jmp *ranked_init_continue(%rip)\n2: ret");
}
static int ranked_option(const wchar_t *config, const wchar_t *key, int fallback, int low, int high) {
    int value = (int)GetPrivateProfileIntW(L"PSPActionValues", key, fallback, config);
    return value >= low && value <= high ? value : fallback;
}

static int ranked_lore_equipment, ranked_augment_equipment;

static void ranked_configure(const wchar_t *config) {
    /* The original combined loader wrote Enabled alone. */
    int lore = GetPrivateProfileIntW(L"PSPRankedSkills", L"Loremaster", 1, config);
    int augment = GetPrivateProfileIntW(L"PSPRankedSkills", L"Augment", 1, config);
    ranked_enabled_mask = (lore ? UINT64_C(0x1ff) << 22 : 0) | (augment ? UINT64_C(0xff) << 31 : 0);
    ranked_lore = (RankedFamily){
        ranked_option(config,L"LoreAttack",5,0,100), ranked_option(config,L"LoreDefense",4,0,100),
        ranked_option(config,L"LoreCap",40,1,40), ranked_option(config,L"LoreGearExtra",4,0,50)};
    ranked_augment = (RankedFamily){
        ranked_option(config,L"AugmentAttack",4,0,100), ranked_option(config,L"AugmentDefense",3,0,100),
        ranked_option(config,L"AugmentCap",40,1,40), ranked_option(config,L"AugmentGearExtra",4,0,50)};
    ranked_recruitment = (unsigned)ranked_option(config,L"LoreRecruitment",5,0,100);
}

/* Ten PSP items became Reborn proficiency relics. Keep
 * their native +30 field intact. Use the resolved item row for relic copies,
 * whose equipped IDs point to individual inventory records. */
static uint8_t ranked_equipment_sum(const uint16_t *equipment, uint16_t skill) {
    typedef uint8_t (*StockSum)(const uint16_t *,uint16_t);
    typedef void *(*Manager)(void);
    typedef const uint8_t *(*Item)(void *,uint16_t);
    static const struct { uint16_t name; uint8_t native, psp; } relics[] = {
        {24,1,36}, {49,2,35}, {110,4,34}, {137,5,36}, {165,7,33},
        {188,8,33}, {219,10,38}, {243,11,25}, {270,12,38}, {338,18,37}
    };
    unsigned sum=((StockSum)(mm_base+0x3a1430))(equipment,skill);
    if (!psp_ranked_enabled(skill) || !(skill < 31 ? ranked_lore_equipment : ranked_augment_equipment))
        return (uint8_t)sum;
    void *manager=((Manager)(mm_base+0x2e6f20))();
    for (unsigned slot=0;slot<7;slot++) {
        if (!equipment[slot]) continue;
        const uint8_t *row=((Item)(mm_base+0x2e6ab0))(manager,equipment[slot]);
        if (!row || row[0x4e]!=30) continue;
        for (unsigned i=0;i<sizeof relics/sizeof relics[0];i++) {
            if (relics[i].psp==skill && loadout_word(row+0x86)==relics[i].name &&
                loadout_word(row+0x4c)==relics[i].native) { sum++; break; }
        }
    }
    return (uint8_t)(sum>255 ? 255 : sum);
}

static int ranked_install(const wchar_t *config) {
    struct Site { uint32_t at, native; void *replacement; uint8_t size, original[8]; };
    struct Site sites[] = {
        {0x448b5c,0x3a1430,ranked_equipment_sum,5,{0}},
        {0x3f7adc,0x3a1430,ranked_equipment_sum,5,{0}},
        {0x388ca9,0x3893b0,ranked_attack_bridge,5,{0}},
        {0x388e41,0x3893b0,ranked_defense_bridge,5,{0}},
        {0x38a49c,0x38a790,ranked_heal_bridge,5,{0}},
        {0x38b1ec,0x38b460,ranked_mp_bridge,5,{0}},
        {0x44eeee,0x38bd30,ranked_action_mask,5,{0}},
        {0x44b9c5,0x44b4b0,ranked_award,5,{0}},
        {0x45152f,0x4483c0,ranked_best_weapon,5,{0}},
        {0x451560,0x4487b0,ranked_weapon_list,5,{0}},
        {0x4515b4,0x4487b0,ranked_weapon_list,5,{0}},
        {0x451b5a,0,ranked_recruit_bridge,7,{0x0f,0xb6,0x87,0x7d,0x01,0,0}},
        {0x448382,0,ranked_finisher_mask,5,{0x0f,0xb6,0x54,0x02,0x07}},
        {0x43f299,0,ranked_init_bank,5,{0x48,0x8b,0x44,0x24,0x18}},
        {0x47fba7,0x4474f0,ranked_menu,5,{0}},
        {0x5261b8,0x4474f0,ranked_menu,5,{0}},
        {0x51d8d6,0x4474f0,ranked_menu,5,{0}},
    };
    size_t count = sizeof sites/sizeof *sites;
    int pilot = GetPrivateProfileIntW(L"PSPEquipmentRankTest", L"Enabled", 0, config);
    int lore_gear = GetPrivateProfileIntW(L"PSPEquipmentRanks", L"Loremaster", pilot, config);
    int augment_gear = GetPrivateProfileIntW(L"PSPEquipmentRanks", L"Augment", pilot, config);
    size_t first = (lore_gear || augment_gear) ? 0 : 2;
    /* The Proficiency II UI shim handles the last two calls itself. */
    if (GetPrivateProfileIntW(L"Proficiencies",L"Enabled",0,config)) count -= 2;
    for (size_t i=first; i<count; ++i) {
        if (sites[i].native) {
            int32_t rel = (int32_t)(sites[i].native - sites[i].at - 5);
            sites[i].original[0]=0xe8; memcpy(sites[i].original+1,&rel,4);
        }
        if (memcmp(mm_base+sites[i].at,sites[i].original,sites[i].size)) return 0;
    }
    uint8_t *page = mm_near_page();
    if (!page) return 0;
    ranked_mask_continue = mm_base + 0x448387;
    ranked_mask_next = mm_base + 0x44839c;
    ranked_init_continue = mm_base + 0x43f29e;
    for (size_t i=first; i<count; ++i) mm_abs_jump(page+16*i,sites[i].replacement);
    FlushInstructionCache(GetCurrentProcess(),page,16*count);
    for (size_t i=first; i<count; ++i) {
        uint8_t patch[8]; memset(patch,0x90,sizeof patch);
        patch[0]=(sites[i].at==0x448382 || sites[i].at==0x43f299) ? 0xe9 : 0xe8;
        int32_t rel=(int32_t)((intptr_t)(page+16*i)-(intptr_t)(mm_base+sites[i].at+5));
        memcpy(patch+1,&rel,4);
        if (!mm_write(mm_base+sites[i].at,patch,sites[i].size)) {
            while (i>first) { --i; mm_write(mm_base+sites[i].at,sites[i].original,sites[i].size); }
            return 0;
        }
    }
    ranked_lore_equipment = lore_gear;
    ranked_augment_equipment = augment_gear;
    ranked_configure(config);
    return 1;
}
