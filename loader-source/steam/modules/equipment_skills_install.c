/* Equipment skills ([EquipmentSkills] Enabled=1): items grant Support, Automatic and
 * Passive skills (see equipment_second_skill.c for the rules).
 *
 * The passive-stat relays (0x389B5D, 0x38AD27, 0x38BA1E) and the Automatic list call
 * (0x44C404) share handlers with the eight-slot runtime. So does the direct
 * skill checks (0x333785, 0x334636) for Rivals. Without expansion install just those six.
 * The nine calls of the family tier check 0x331750 are wrapped here in both cases.
 * Installed after the eight-slot runtime so its byte checks see the stock code. */

static const uint32_t ssk_shared_sites[] = {0x44c404, 0x389b5d, 0x38ad27, 0x38ba1e, 0x333785, 0x334636};
static const uint32_t ssk_tier_sites[] = {0x33dfff, 0x34164b, 0x341807, 0x341a77, 0x446a2b,
                                          0x446b8b, 0x44f667, 0x44f965, 0x456fac};

static int ssk_install_shared_jumps(void) {
    enum {
        COUNT = sizeof(ssk_shared_sites) / sizeof(*ssk_shared_sites),
        TABLE = sizeof(loadout_menu_jumps) / sizeof(*loadout_menu_jumps),
        RELAY_SIZE = 64,
    };
    const LoadoutJump *jumps[COUNT];
    uint8_t before[COUNT][12];
    for (unsigned k = 0; k < COUNT; ++k) {
        jumps[k] = NULL;
        for (unsigned i = 0; i < TABLE; ++i)
            if (loadout_menu_jumps[i].site == ssk_shared_sites[k]) jumps[k] = &loadout_menu_jumps[i];
        if (!jumps[k]) return 0;
        const uint8_t *site = mm_base + jumps[k]->site;
        if (jumps[k]->native) loadout_native_branch(before[k], 0xe8, site, mm_base + jumps[k]->native);
        else memcpy(before[k], jumps[k]->expected, jumps[k]->size);
        if (memcmp(site, before[k], jumps[k]->size)) return 0;
    }
    uint8_t *relays = mm_near_alloc(COUNT * RELAY_SIZE);
    if (!relays) return 0;
    /* Same relay layout as loadout_install_menu_hooks. */
    for (unsigned k = 0; k < COUNT; ++k) {
        const LoadoutJump *jump = jumps[k];
        uint8_t *code = relays + k * RELAY_SIZE;
        memcpy(code, jump->enter, jump->enter_size);
        code += jump->enter_size;
        if (!jump->resume) {
            mm_abs_jump(code, jump->target);
            continue;
        }
        static const uint8_t indirect_call[] = {0xff, 0x15, 0, 0, 0, 0};
        memcpy(code, indirect_call, sizeof(indirect_call));
        const int32_t offset = RELAY_SIZE - sizeof(jump->target) - jump->enter_size - sizeof(indirect_call);
        memcpy(code + 2, &offset, sizeof(offset));
        memcpy(relays + (k + 1) * RELAY_SIZE - sizeof(jump->target), &jump->target, sizeof(jump->target));
        code += sizeof(indirect_call);
        memcpy(code, jump->leave, jump->leave_size);
        mm_abs_jump(code + jump->leave_size, mm_base + jump->resume);
    }
    FlushInstructionCache(GetCurrentProcess(), relays, COUNT * RELAY_SIZE);
    unsigned done = 0;
    while (done < COUNT) {
        const LoadoutJump *jump = jumps[done];
        uint8_t *site = mm_base + jump->site;
        uint8_t patch[12];
        memset(patch, 0x90, sizeof(patch));
        loadout_native_branch(patch, jump->resume ? 0xe9 : 0xe8, site, relays + done * RELAY_SIZE);
        if (!mm_write(site, patch, jump->size)) break;
        ++done;
    }
    if (done == COUNT) return 1;
    int restored = 1;
    while (done--)
        if (!mm_write(mm_base + jumps[done]->site, before[done], jumps[done]->size)) restored = 0;
    if (restored) VirtualFree(relays, 0, MEM_RELEASE);
    return 0;
}

static int ssk_install_tier_sites(void) {
    enum { COUNT = sizeof(ssk_tier_sites) / sizeof(*ssk_tier_sites) };
    uint8_t before[COUNT][5];
    for (unsigned i = 0; i < COUNT; ++i) {
        if (!ssk_call_site(ssk_tier_sites[i], 0x331750)) return 0;
        memcpy(before[i], mm_base + ssk_tier_sites[i], 5);
    }
    uint8_t *relay = mm_near_page();
    if (!relay) return 0;
    mm_abs_jump(relay, (void *)ssk_family_tier);
    FlushInstructionCache(GetCurrentProcess(), relay, 16);
    unsigned done = 0;
    while (done < COUNT && ssk_call_patch(ssk_tier_sites[done], relay)) ++done;
    if (done == COUNT) return 1;
    while (done--) mm_write(mm_base + ssk_tier_sites[done], before[done], 5);
    return 0;
}

/* 0x3C0975: call 0x3C19A0 -> jmp relay: mov r9, rsi (the actor); call ssk_class_check;
 * jmp 0x3C097A. Same stack as the original call. */
static int ssk_install_class_check(void) {
    enum { SITE = 0x3c0975, RESUME = 0x3c097a, SLOT = 32 };
    if (!ssk_call_site(SITE, 0x3c19a0)) return 0;
    uint8_t *relay = mm_near_page();
    if (!relay) return 0;
    static const uint8_t enter[] = {0x49, 0x89, 0xf1, 0xff, 0x15, 0, 0, 0, 0};
    memcpy(relay, enter, sizeof(enter));
    const int32_t slot = SLOT - (int32_t)sizeof(enter);
    memcpy(relay + 5, &slot, sizeof(slot));
    mm_abs_jump(relay + sizeof(enter), mm_base + RESUME);
    void *target = (void *)ssk_class_check;
    memcpy(relay + SLOT, &target, sizeof(target));
    FlushInstructionCache(GetCurrentProcess(), relay, SLOT + sizeof(target));
    uint8_t patch[5] = {0xe9};
    const int32_t rel = (int32_t)(relay - (mm_base + SITE + 5));
    memcpy(patch + 1, &rel, sizeof(rel));
    if (mm_write(mm_base + SITE, patch, sizeof(patch))) return 1;
    VirtualFree(relay, 0, MEM_RELEASE);
    return 0;
}

static void mm_install_equipment_skills(void) {
    if (!ssk_loadout_active && !ssk_install_shared_jumps()) {
        mm_log("Equipment skills: unsupported stat or Automatic skill code; disabled.\r\n");
        return;
    }
    ssk_item_skills = 1;
    if (ssk_install_tier_sites())
        mm_log("Equipment skills: equipment grants Support, Automatic and Passive skills.\r\n");
    else
        mm_log("Equipment skills: stats and Automatic skills enabled; family tiers (Rampart Aura and similar) unchanged.\r\n");
    if (ssk_install_class_check())
        mm_log("Equipment skills: granted Automatic skills fire whatever the unit's class.\r\n");
    else
        mm_log("Equipment skills: unsupported usability check; granted Automatic skills need a class that learns them.\r\n");
}
