/* Resource conversions and temporary status transfer. Included by psp_action_skills.c. */
enum {
    PRS_DISPATCH = 0x450890,
    PRS_RESOLVED = 0x450772,
    PRS_TAG = 0x5350,
    PRS_DRAIN_POWER = 0x82,
    PRS_HP_INFUSION = 0x83,
    PRS_MP_INFUSION = 0x84,
    PRS_STATUS_TABLE = 0xd68368,
    PRS_APPLY_STATUS = 0x392d10,
    PRS_CLEAR_STATUS = 0x3430a0,
    PRS_HEAL_HP = 0x3420d0,
    PRS_COST_HP = 0x334140,
    PRS_LOSE_MP = 0x342d00,
    PRS_BATTLE_NUMBER = 0x2e9e90,
    PRS_HP_LOSS_NUMBER = 1,
    PRS_CURRENT_HP = 0x148,
    PRS_CURRENT_MP = 0x14a,
    PRS_MAX_HP = 0x266,
    PRS_MAX_MP = 0x268
};

typedef int (*PrsMpChange)(void *, int, int);
typedef unsigned char (*PrsAddStatus)(void *, unsigned, int, void *, void *);
typedef unsigned char (*PrsClearStatus)(void *, unsigned);
typedef void (*PrsBattleNumber)(void *, int, int, int, uint8_t, uint16_t);
static unsigned prs_hp_per_mp = 3, prs_hp_cost_percent = 25, prs_mp_gain_percent = 25;

static unsigned psp_action_value(const wchar_t *path, const wchar_t *key, unsigned fallback,
                                 unsigned minimum, unsigned maximum) {
    const unsigned value = GetPrivateProfileIntW(L"PSPActionValues", key, fallback, path);
    return value >= minimum && value <= maximum ? value : fallback;
}

static void psp_read_action_values(const wchar_t *path) {
    prs_hp_per_mp = psp_action_value(path, L"HpPerMp", 3, 1, 100);
    prs_hp_cost_percent = psp_action_value(path, L"MpInfusionHpCost", 25, 0, 99);
    prs_mp_gain_percent = psp_action_value(path, L"MpInfusionMpGain", 25, 1, 100);
    pas_gluttony_mp = psp_action_value(path, L"GluttonyMp", 30, 1, 9999);
    pas_sneak_attack_bonus = psp_action_value(path, L"SneakAttackBonus", 50, 0, 500);
}

static int prs_has_status(const unsigned char *state, unsigned id) {
    return (state[id / 8] & (1u << (id % 8))) != 0;
}

static unsigned prs_status_time(const unsigned char *state, const unsigned char *row) {
    if (row[0] == 1 && row[1] < 20) return state[0xc + row[1]];
    if (row[0] == 2 && row[1] < 5) return pas_u16(state + 0x20 + row[1] * 2);
    return 0;
}

static unsigned prs_transfer_buffs(unsigned char *caster, unsigned char *target, void *status_context) {
    const unsigned char *table = pas_pointer(mm_base + PRS_STATUS_TABLE);
    if (!table || pas_u32(table + 4) < 89 || pas_u32(table + 12) != 126) return 0;
    const unsigned char *rows = table + pas_u32(table + 8);
    unsigned char *source = target + 0x1a8, *dest = caster + 0x1a8;
    unsigned transferred = 0;
    for (unsigned id = 23; id < 89; id++) {
        const unsigned char *row = rows + id * 126;
        if (!row[10] || row[11] || !prs_has_status(source, id)) continue;
        unsigned duration = prs_status_time(source, row);
        const unsigned permanent = row[0] == 1 ? UINT8_MAX : UINT16_MAX;
        if (!duration || duration == permanent) continue;
        /* Statuses that share a clock also share its remaining duration.
           Preserve any longer timer already running on the caster. */
        for (unsigned other = 1; other < 89; other++) {
            const unsigned char *existing = rows + other * 126;
            if (existing[0] == row[0] && existing[1] == row[1] && prs_has_status(dest, other)) {
                const unsigned remaining = prs_status_time(dest, existing);
                if (remaining > duration) duration = remaining;
                break;
            }
        }
        if (duration != permanent &&
            ((PrsAddStatus)(mm_base + PRS_APPLY_STATUS))(dest, id, duration, caster, status_context)) {
            ((PrsClearStatus)(mm_base + PRS_CLEAR_STATUS))(target, id);
            transferred++;
        }
    }
    return transferred;
}

static unsigned char *prs_unit(void *battle, int id) {
    if (id < 0) return NULL;
    unsigned char *unit = ((PasFind)(mm_base + PAS_FIND_ACTOR))(battle, id);
    void *vtable = unit ? pas_pointer(unit) : NULL;
    return vtable && ((unsigned char (*)(void *))pas_pointer((unsigned char *)vtable + 0x20))(unit) &&
        unit[0x10] && pas_u16(unit + PRS_CURRENT_HP) ? unit : NULL;
}

static void prs_apply(const unsigned char *action, void **context, unsigned kind, int draw) {
    void *battle = context[0];
    if (!battle) return;
    unsigned char *actor = prs_unit(battle, (int16_t)pas_u16(action));
    if (!actor) return;
    if (kind == PRS_DRAIN_POWER) {
        unsigned char *target = prs_unit(battle, (int16_t)pas_u16(action + 2));
        if (!target || target == actor || target[0x188] == actor[0x188]) return;
        const unsigned count = prs_transfer_buffs(actor, target, context[1]);
        if (draw) {
            static char success[] = "Beneficial statuses stolen.";
            static char failure[] = "No transferable beneficial statuses.";
            pas_toast(count ? success : failure);
        }
        return;
    }
    if (kind == PRS_HP_INFUSION) {
        const unsigned mp = pas_u16(actor + PRS_CURRENT_MP);
        if (!mp) return;
        const int spent = ((PrsMpChange)(mm_base + PRS_LOSE_MP))(actor, mp, draw);
        ((int (*)(void *, int, int, void *))(mm_base + PRS_HEAL_HP))(actor, spent * prs_hp_per_mp, draw, actor);
        return;
    }
    const unsigned cost = pas_u16(actor + PRS_MAX_HP) * prs_hp_cost_percent / 100;
    const unsigned mp = pas_u16(actor + PRS_MAX_MP) * prs_mp_gain_percent / 100;
    if (!mp || pas_u16(actor + PRS_CURRENT_HP) <= cost ||
        pas_u16(actor + PRS_CURRENT_MP) >= pas_u16(actor + PRS_MAX_MP)) {
        if (draw) {
            static char failure[] = "MP Infusion requires enough HP and room to restore MP.";
            pas_toast(failure);
        }
        return;
    }
    /* HP spent is a resource cost. Display the native HP-loss number
       without running the attack damage path or its reactions. */
    const int spent = ((int (*)(void *, int))(mm_base + PRS_COST_HP))(actor + 0x138, cost);
    if (draw && spent > 0)
        ((PrsBattleNumber)(mm_base + PRS_BATTLE_NUMBER))(actor, PRS_HP_LOSS_NUMBER, spent, 1, 0, 0);
    ((PrsMpChange)(mm_base + PAS_RECOVER_MP))(actor, mp, draw);
}

static void prs_make_dispatch(unsigned char *code, unsigned char kind) {
    /* RDX is the operation record. Only tag records opting into this runtime. */
    const unsigned char guard[] = {0x66,0x81,0x7a,0x02,PRS_TAG & 255,PRS_TAG >> 8,0x74,14};
    memcpy(code, guard, sizeof guard);
    mm_abs_jump(code + sizeof guard, mm_base + PAS_DISPATCH_DEFAULT);
    /* These operations commit through prs_apply. The stock empty-operation
       path would zero the computed chance and set the Miss flag. Preserve
       the hit roll and supply the native forecast override used when there
       is no stock damage or status entry to show. */
    const unsigned char resolved[] = {
        0x48,0x8b,0x5c,0x24,0x50,                    /* mov rbx,[rsp+0x50] */
        0x48,0x8b,0x7c,0x24,0x58,                    /* mov rdi,[rsp+0x58] */
        0x41,0x8a,0x47,0x02,                         /* mov al,[r15+2] */
        0x88,0x43,0x0f,                              /* mov [rbx+0xf],al */
        0x41,0xc6,0x47,0x14,kind,                    /* Custom apply marker */
        0x41,0x83,0x4f,0x10,PAS_OBJECT_RESULT
    };
    unsigned char *start = code + sizeof guard + 14;
    memcpy(start, resolved, sizeof resolved);
    mm_abs_jump(start + sizeof resolved, mm_base + PRS_RESOLVED);
}
