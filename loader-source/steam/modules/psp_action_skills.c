/* Experimental Steam runtime for restored PSP action skills. */
enum { PAS_ATLAS_BYTES = 16480 };
static _Alignas(16) unsigned char pas_atlases[2][PAS_ATLAS_BYTES];

static int pas_read_atlases(const wchar_t *config) {
    wchar_t path[32768];
    wcscpy(path, config);
    wchar_t *name = wcsrchr(path, L'\\');
    if (!name || (size_t)(name - path) + 30 >= sizeof path / sizeof *path) return 0;
    wcscpy(name + 1, L"psp-action-obstacles.bin");
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER length;
    DWORD count = 0;
    const int loaded = GetFileSizeEx(file, &length) && length.QuadPart == sizeof pas_atlases &&
        ReadFile(file, pas_atlases, sizeof pas_atlases, &count, NULL) && count == sizeof pas_atlases;
    CloseHandle(file);
    return loaded && !memcmp(pas_atlases[0], "btx\0", 4) && !memcmp(pas_atlases[1], "btx\0", 4);
}
enum {
    PAS_APPLY = 0x44e640,
    PAS_DISPATCH = 0x450978,
    PAS_SQUASH_DISPATCH = 0x450988,
    PAS_SQUASH_NATIVE = 0x4503a9,
    PAS_DISPATCH_CONTINUE = 0x44f5d6,
    PAS_DISPATCH_DEFAULT = 0x44f24e,
    PAS_SPAWN = 0x3b8fb0,
    PAS_REGISTER_TILE = 0x3bf520,
    PAS_FIND_TILE_OBJECT = 0x361c40,
    PAS_FIND_ACTOR = 0x361c30,
    PAS_MAP_WIDTH = 0x2dc3a0,
    PAS_MAP_HEIGHT = 0x2dc3b0,
    PAS_MAP_FLOOR = 0x2dc3e0,
    PAS_MAP_LAYER = 0x2dc430,
    PAS_TEXTURE_BANK = 0xd69ea8,
    PAS_LOAD_TEXTURE = 0x26f4b0,
    PAS_DAMAGE_CALL = 0x451ccd,
    PAS_DAMAGE = 0x388bb0,
    PAS_IS_MELEE = 0x3c1190,
    PAS_HAS_STATE = 0x354660,
    PAS_TOAST_OPEN = 0x2fc6d0,
    PAS_OBJECT_DAMAGE = 0x3b9660,
    PAS_MAP_OBJECT_VTABLE = 0x688ce0,
    PAS_RECOVER_MP = 0x342d60,
    PAS_ACTION_RANGE = 0x3cfdf0,
    PAS_ACTION_RANGE_CALL = 0x365548,
    PAS_TARGET_STATUS = 0x478940,
    PAS_NO_VALID_TARGET = 3547,
    PAS_GLUTTONY_EFFECT = 563,
    PAS_SQUASH_EFFECT = 602,
    PAS_EYES_RESULT = 0x2b,
    PAS_PUMPKIN = 38,
    PAS_BARRICADE = 37,
    PAS_GLUTTONY = 0x80,
    PAS_SQUASH = 0x81,
    PAS_OBJECT_RESULT = 4,
    PAS_SNEAK_STATE = 26
};

typedef void (*PasApply)(const unsigned char *, unsigned char *, void **, const unsigned char *);
typedef int (*PasDamage)(const unsigned char *, const unsigned char *, unsigned,
                         const unsigned char *, uintptr_t, uintptr_t);
typedef void (*PasLoadTexture)(void *, const void *, const void *, int, const void *, unsigned);
typedef int (*PasMapSize)(void);
typedef int (*PasMapField)(int, int);
typedef unsigned char *(*PasFind)(void *, int);
typedef void *(*PasSpawn)(void *, uint32_t, int, unsigned char, unsigned char, unsigned char, unsigned char);
typedef void (*PasRegister)(void *, uint32_t, void *);
typedef void (*PasActionRange)(unsigned char *, const unsigned char *, uint32_t, void *);
typedef int (*PasTargetStatus)(const unsigned char *);
typedef struct {
    char *text;
    uint32_t duration;
    uint16_t style;
    uint8_t zero, flag, replace;
} PasToast;
static PasApply pas_original_apply;
static PasTargetStatus pas_original_target_status;
static unsigned pas_gluttony_mp = 30;
static unsigned pas_sneak_attack_bonus = 50;

static uint16_t pas_u16(const void *p) {
    uint16_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

static uint32_t pas_u32(const void *p) {
    uint32_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

static void *pas_pointer(const void *p) {
    void *value;
    memcpy(&value, p, sizeof value);
    return value;
}

static int pas_distance(int x, int y, int from_x, int from_y) {
    const int dx = x - from_x, dy = y - from_y;
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
}

static void pas_toast(char *text) {
    static PasToast toast = {NULL, 180, 0x100, 0, 1, 0};
    toast.text = text;
    ((void (*)(const PasToast *, int))(mm_base + PAS_TOAST_OPEN))(&toast, 0);
}

static int pas_rear_attack(const unsigned char *attacker, const unsigned char *target) {
    const int dx = (int16_t)pas_u16(attacker + 0x14) - (int16_t)pas_u16(target + 0x14);
    const int dy = (int16_t)pas_u16(attacker + 0x16) - (int16_t)pas_u16(target + 0x16);
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    switch (target[0x30]) {
    case 0: return dx < -ay;
    case 1: return dy < -ax;
    case 2: return dx > ay;
    case 3: return dy > ax;
    default: return 0;
    }
}

static int pas_damage(const unsigned char *attacker, const unsigned char *target,
                      unsigned profile, const unsigned char *attack, uintptr_t a5, uintptr_t a6) {
    const int damage = ((PasDamage)(mm_base + PAS_DAMAGE))(attacker, target, profile, attack, a5, a6);
    if (damage <= 0 || !attacker || !target || !attack || attack[0x10] != 2 ||
        !((unsigned char (*)(const unsigned char *, int))(mm_base + PAS_HAS_STATE))(
            attacker + 0x25e, PAS_SNEAK_STATE) || !pas_rear_attack(attacker, target)) return damage;
    if (pas_u16(attack + 0x12) &&
        !((unsigned char (*)(const unsigned char *))(mm_base + PAS_IS_MELEE))(attack + 0x10)) return damage;
    /* Round up the extra damage, as the original 50% restoration did. */
    const int64_t boosted = (int64_t)damage + ((int64_t)damage * pas_sneak_attack_bonus + 99) / 100;
    return (int)(boosted > INT32_MAX ? INT32_MAX : boosted);
}

static int pas_ensure_atlas(unsigned char object_id, int draw) {
    unsigned char *bank = pas_pointer(mm_base + PAS_TEXTURE_BANK);
    if (!bank) return 0;
    unsigned char *entry = bank + object_id * 0x68;
    if (!mm_readable(entry, 0x68)) return 0;
    if (pas_pointer(entry + 0x30)) return 1;
    if (!draw) return 0;
    const void *btx = pas_atlases[object_id == PAS_PUMPKIN];
    ((PasLoadTexture)(mm_base + PAS_LOAD_TEXTURE))(entry, btx, NULL, -1, NULL, 0);
    return pas_pointer(entry + 0x30) != NULL;
}

/* Command IDs index the object registry. Extra soldiers may be registered
 * after map objects, so an ID is not a slot. Check membership before touching
 * a record as a unit. The registry count follows its pointer array. */
static unsigned char *pas_actor(unsigned char *battle, int id) {
    if (!battle || id < 0) return NULL;
    const unsigned slots = battle_capacity_unit_count();
    const unsigned limit = 0xf8 + slots - 30;
    const unsigned char *objects = pas_pointer(battle + 0x1b40);
    unsigned char *pool = pas_pointer(battle + 0x1b48);
    if (!objects || !pool) return NULL;
    const unsigned count = pas_u32(objects + limit * sizeof(void *));
    if (count > limit || (unsigned)id >= count) return NULL;
    unsigned char *actor = pas_pointer(objects + (unsigned)id * sizeof(void *));
    const uintptr_t offset = (uintptr_t)actor - (uintptr_t)pool;
    if (!actor || offset >= slots * 0x7d0u || offset % 0x7d0u ||
        actor[0x2fc] != offset / 0x7d0u || !actor[0x10]) return NULL;
    return actor;
}

static void pas_place(const unsigned char *action, void **context,
                      unsigned char object_id, int draw) {
    unsigned char *battle = context[0];
    if (!battle) return;
    const int actor_id = (int16_t)pas_u16(action);
    const uint32_t target = pas_u32(action + 0x0a);
    const int x = (int16_t)target, y = (int16_t)(target >> 16);
    if (x < 0 || y < 0 || x >= ((PasMapSize)(mm_base + PAS_MAP_WIDTH))() ||
        y >= ((PasMapSize)(mm_base + PAS_MAP_HEIGHT))()) return;
    unsigned char *actor = pas_actor(battle, actor_id);
    if (!actor) return;
    const int from_x = (int16_t)pas_u16(actor + 0x14);
    const int from_y = (int16_t)pas_u16(actor + 0x16);
    if (pas_distance(x, y, from_x, from_y) != 1 ||
        ((PasFind)(mm_base + PAS_FIND_TILE_OBJECT))(battle, (int)target)) return;
    const PasMapField floor_at = (PasMapField)(mm_base + PAS_MAP_FLOOR);
    const int floor = floor_at(x, y);
    if (floor < 0 || floor > 255 || from_x < 0 || from_y < 0 ||
        from_x >= ((PasMapSize)(mm_base + PAS_MAP_WIDTH))() ||
        from_y >= ((PasMapSize)(mm_base + PAS_MAP_HEIGHT))()) return;
    const int floor_delta = floor - floor_at(from_x, from_y);
    if (floor_delta < -2 || floor_delta > 2) return;

    if (!pas_ensure_atlas(object_id, draw)) {
        if (draw) mm_log("PSP action skills: native texture load failed.\r\n");
        return;
    }
    void *pool = pas_pointer(battle + 0x1b58);
    void *grid = pas_pointer(battle + 0x1b70);
    if (!pool || !grid) return;
    const int layer = ((PasMapField)(mm_base + PAS_MAP_LAYER))(x, y);
    void *object = ((PasSpawn)(mm_base + PAS_SPAWN))(pool, target, layer, 0, object_id, 1,
                                                    (unsigned char)draw);
    if (!object) {
        if (draw) mm_log("PSP action skills: obstacle pool is full.\r\n");
        return;
    }
    ((PasRegister)(mm_base + PAS_REGISTER_TILE))(grid, target, object);
    if (draw) {
        char message[120];
        snprintf(message, sizeof message, "PSP action skills: placed %s at %d,%d.\r\n",
                 object_id == PAS_PUMPKIN ? "Jack-o'-Lantern" : "Barricade", x, y);
        mm_log(message);
    }
}

static int pas_removable_obstacle(const unsigned char *object, unsigned char command) {
    return object && pas_pointer(object) == mm_base + PAS_MAP_OBJECT_VTABLE &&
        object[0x10] && object[0x143] == 0 && !object[0x151] && object[0x147] &&
        (object[0x146] == PAS_PUMPKIN ||
         (command == PAS_SQUASH && object[0x146] == PAS_BARRICADE));
}

static unsigned char pas_obstacle_command(const unsigned char *selection) {
    /* The battle action stores its resolved effect number at +6. */
    if (!selection || selection[0] < 2 || selection[0] > 5) return 0;
    switch (pas_u16(selection + 6)) {
        case PAS_GLUTTONY_EFFECT: return PAS_GLUTTONY;
        case PAS_SQUASH_EFFECT: return PAS_SQUASH;
        default: return 0;
    }
}

static int pas_removable_obstacle_at(void *battle, uint32_t tile, unsigned char command) {
    return battle && pas_removable_obstacle(
        ((PasFind)(mm_base + PAS_FIND_TILE_OBJECT))(battle, (int)tile), command);
}

static void pas_action_range(unsigned char *range, const unsigned char *selection,
                             uint32_t origin, void *actor) {
    ((PasActionRange)(mm_base + PAS_ACTION_RANGE))(range, selection, origin, actor);
    const unsigned char command = pas_obstacle_command(selection);
    if (!command) return;
    void *battle = pas_pointer(range);
    const uint32_t count = pas_u32(range + 0xc);
    if (count > 1024) return;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t tile = pas_u32(range + 0x10 + i * 4);
        if (pas_removable_obstacle_at(battle, tile, command)) {
            memcpy(range + 0x10 + kept * 4, &tile, sizeof tile);
            kept++;
        }
    }
    memcpy(range + 0xc, &kept, sizeof kept);
}

static int pas_target_status(const unsigned char *request) {
    const int status = pas_original_target_status(request);
    if (status) return status;
    const unsigned char command = pas_obstacle_command(pas_pointer(request + 8));
    if (!command) return status;
    /* Use the native localized warning after the game has checked range. */
    return pas_removable_obstacle_at(pas_pointer(request), pas_u32(request + 0x24), command)
        ? 0 : PAS_NO_VALID_TARGET;
}

static void pas_remove_obstacle(const unsigned char *action, void **context,
                                unsigned char command, int draw) {
    unsigned char *battle = context[0];
    const int actor_id = (int16_t)pas_u16(action);
    unsigned char *actor = pas_actor(battle, actor_id);
    if (!actor) return;
    void *grid = pas_pointer(battle + 0x1b70);
    if (!grid) return;
    const uint32_t target = pas_u32(action + 0x0a);
    const int x = (int16_t)target, y = (int16_t)(target >> 16);
    if (x < 0 || y < 0 || x >= ((PasMapSize)(mm_base + PAS_MAP_WIDTH))() ||
        y >= ((PasMapSize)(mm_base + PAS_MAP_HEIGHT))()) return;
    const int distance = pas_distance(x, y, (int16_t)pas_u16(actor + 0x14),
                                     (int16_t)pas_u16(actor + 0x16));
    if (distance < 1 || distance > 3) return;
    unsigned char *object = ((PasFind)(mm_base + PAS_FIND_TILE_OBJECT))(battle, (int)target);
    const int is_gluttony = command == PAS_GLUTTONY;
    if (!pas_removable_obstacle(object, command)) {
        if (draw) {
            static char pumpkin_needed[] = "Gluttony requires a Jack-o'-Lantern.";
            static char obstacle_needed[] = "Squash requires a barricade or Jack-o'-Lantern.";
            pas_toast(is_gluttony ? pumpkin_needed : obstacle_needed);
        }
        return;
    }

    const unsigned char kind = object[0x146];
    if (!((unsigned char (*)(void *, int, unsigned char))(mm_base + PAS_OBJECT_DAMAGE))(
            object, object[0x147], (unsigned char)draw)) return;
    ((PasRegister)(mm_base + PAS_REGISTER_TILE))(grid, target, NULL);
    int mp = 0;
    if (is_gluttony) {
        mp = ((int (*)(void *, int, int))(mm_base + PAS_RECOVER_MP))(actor, pas_gluttony_mp, draw);
    }
    if (draw) {
        char line[128];
        snprintf(line, sizeof line, "PSP action skills: %s removed %s at %d,%d (MP restored %d).\r\n",
                 is_gluttony ? "Gluttony" : "Squash",
                 kind == PAS_PUMPKIN ? "Jack-o'-Lantern" : "Barricade", x, y, mp);
        mm_log(line);
    }
}

#include "psp_resource_skills.c"
static int pas_resources_enabled;
static int pas_obstacles_enabled;

static void pas_apply(const unsigned char *action, unsigned char *result,
                      void **context, const unsigned char *flags) {
    const unsigned char kind = result[0x14];
    if (pas_resources_enabled && (result[0x10] & PAS_OBJECT_RESULT) &&
        kind >= PRS_DRAIN_POWER && kind <= PRS_MP_INFUSION) {
        const unsigned char saved_flags = result[0x10];
        result[0x10] &= (unsigned char)~PAS_OBJECT_RESULT;
        pas_original_apply(action, result, context, flags);
        result[0x10] = saved_flags;
        prs_apply(action, context, kind, flags[0] != 0);
        return;
    }
    const int placing = kind == PAS_PUMPKIN || kind == PAS_BARRICADE;
    const int removing = kind == PAS_SQUASH || kind == PAS_GLUTTONY;
    if ((result[0x10] & PAS_OBJECT_RESULT) && (placing || removing)) {
        const unsigned char saved_flags = result[0x10];
        result[0x10] &= (unsigned char)~PAS_OBJECT_RESULT;
        pas_original_apply(action, result, context, flags);
        result[0x10] = saved_flags;
        if (placing) pas_place(action, context, kind, flags[0] != 0);
        else pas_remove_obstacle(action, context, kind, flags[0] != 0);
        return;
    }
    pas_original_apply(action, result, context, flags);
    if (pas_obstacles_enabled && flags[0] && context[0] && (result[0x21] == PAS_EYES_RESULT ||
                                  result[0x59] == PAS_EYES_RESULT)) {
        /* The original display was cut. Steam still maintains the first
           battle counter through the stock enemy-defeat reward path. */
        static char text[80];
        const unsigned exp = pas_u32((unsigned char *)context[0] + 0x18);
        snprintf(text, sizeof text, "Battle EXP from defeats: %u", exp);
        pas_toast(text);
    }
}

static unsigned char *pas_relay_above_image(void) {
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    const uintptr_t start = (uintptr_t)mm_base, step = info.dwAllocationGranularity;
    for (uintptr_t delta = step; delta < 0x10000000; delta += step) {
        unsigned char *page = VirtualAlloc((void *)(start + delta), 4096,
            MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (page) return page;
    }
    return NULL;
}

static void pas_make_dispatch(unsigned char *code, unsigned char kind) {
    /* Keep the normal no-op case's register reloads and emit the native
       placement-result bit with a distinct action marker. */
    const unsigned char stub[] = {
        0x48,0x8b,0x5c,0x24,0x50, 0x48,0x8b,0x7c,0x24,0x58,
        0x41,0xc6,0x47,0x14,kind, 0x41,0x83,0x4f,0x10,PAS_OBJECT_RESULT
    };
    memcpy(code, stub, sizeof stub);
    mm_abs_jump(code + sizeof stub, mm_base + PAS_DISPATCH_CONTINUE);
}

static int pas_install(int obstacles, int resources) {
    static const unsigned char apply_bytes[] = {
        0x48,0x8b,0xc4,0x56,0x41,0x54,0x48,0x83,0xec,0x58,0x48,0x89,0x58,0x10
    };
    static const unsigned char spawn_bytes[] = {
        0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec
    };
    static const unsigned char register_bytes[] = {
        0x8b,0xc2,0xc1,0xe8,0x10,0x44,0x0f,0xbf,0xc8,0x0f,0xbf,0xc2
    };
    static const unsigned char toast_bytes[] = {
        0x40,0x57,0x48,0x83,0xec,0x60,0x48,0xc7,0x44,0x24,0x30,0xfe,0xff,0xff
    };
    static const unsigned char damage_call[] = {0xe8,0xde,0x6e,0xf3,0xff};
    static const unsigned char range_call[] = {0xe8,0xa3,0xa8,0x06,0x00};
    static const unsigned char target_status_bytes[] = {
        0x40,0x53,0x56,0x57,0x48,0x83,0xec,0x70,0x48,0x8b,0x01,0x48,0x8b,0xf1
    };
    static const unsigned char load_texture[] = {0x48,0x8b,0xc4,0x57,0x48,0x81,0xec,0x70,1,0,0};
    static const unsigned char destroy_bytes[] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
    static const unsigned char recover_bytes[] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10};
    const uint32_t original_dispatch[] = {PAS_DISPATCH_DEFAULT, PAS_DISPATCH_DEFAULT, PAS_DISPATCH_DEFAULT};
    const uint32_t original_squash = PAS_SQUASH_NATIVE;
    static const uint32_t original_resource_dispatch[] = {
        PAS_DISPATCH_DEFAULT, PAS_DISPATCH_DEFAULT, PAS_DISPATCH_DEFAULT
    };
    static const unsigned char resource_resume[] = {0x80,0x7b,0x1e,0x00,0x0f,0x85};
    static const unsigned char battle_number_bytes[] = {0x48,0x8b,0xc4,0x48,0x89,0x58,0x08,0x57,0x48,0x83,0xec,0x70};
    if (memcmp(mm_base + PAS_APPLY, apply_bytes, sizeof apply_bytes) ||
        memcmp(mm_base + PAS_SPAWN, spawn_bytes, sizeof spawn_bytes) ||
        memcmp(mm_base + PAS_REGISTER_TILE, register_bytes, sizeof register_bytes) ||
        memcmp(mm_base + PAS_TOAST_OPEN, toast_bytes, sizeof toast_bytes) ||
        memcmp(mm_base + PAS_DAMAGE_CALL, damage_call, sizeof damage_call) ||
        memcmp(mm_base + PAS_ACTION_RANGE_CALL, range_call, sizeof range_call) ||
        memcmp(mm_base + PAS_TARGET_STATUS, target_status_bytes, sizeof target_status_bytes) ||
        memcmp(mm_base + PAS_LOAD_TEXTURE, load_texture, sizeof load_texture) ||
        memcmp(mm_base + PAS_OBJECT_DAMAGE, destroy_bytes, sizeof destroy_bytes) ||
        memcmp(mm_base + PAS_RECOVER_MP, recover_bytes, sizeof recover_bytes) ||
        memcmp(mm_base + PAS_SQUASH_DISPATCH, &original_squash, sizeof original_squash) ||
        memcmp(mm_base + PAS_DISPATCH, original_dispatch, sizeof original_dispatch) ||
        (resources && (memcmp(mm_base + PRS_DISPATCH, original_resource_dispatch,
                              sizeof original_resource_dispatch) ||
                       memcmp(mm_base + PRS_RESOLVED, resource_resume, sizeof resource_resume) ||
                       memcmp(mm_base + PRS_BATTLE_NUMBER, battle_number_bytes, sizeof battle_number_bytes)))) return 0;
    unsigned char *page = pas_relay_above_image();
    if (!page) return 0;
    memcpy(page, apply_bytes, sizeof apply_bytes);
    mm_abs_jump(page + sizeof apply_bytes, mm_base + PAS_APPLY + sizeof apply_bytes);
    pas_original_apply = (PasApply)page;
    pas_make_dispatch(page + 64, PAS_PUMPKIN);
    pas_make_dispatch(page + 128, PAS_BARRICADE);
    mm_abs_jump(page + 192, pas_damage);
    pas_make_dispatch(page + 256, PAS_GLUTTONY);
    pas_make_dispatch(page + 320, PAS_SQUASH);
    mm_abs_jump(page + 384, pas_action_range);
    memcpy(page + 448, target_status_bytes, sizeof target_status_bytes);
    mm_abs_jump(page + 448 + sizeof target_status_bytes,
                mm_base + PAS_TARGET_STATUS + sizeof target_status_bytes);
    pas_original_target_status = (PasTargetStatus)(page + 448);
    if (resources) {
        prs_make_dispatch(page + 512, PRS_DRAIN_POWER);
        prs_make_dispatch(page + 576, PRS_HP_INFUSION);
        prs_make_dispatch(page + 640, PRS_MP_INFUSION);
    }
    DWORD protection;
    if (!VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &protection)) return 0;
    FlushInstructionCache(GetCurrentProcess(), page, 704);
    unsigned char apply_jump[14];
    mm_abs_jump(apply_jump, pas_apply);
    if (!mm_write(mm_base + PAS_APPLY, apply_jump, sizeof apply_jump)) {
        mm_write(mm_base + PAS_APPLY, apply_bytes, sizeof apply_bytes);
        return 0;
    }
    const uint32_t handlers[] = {
        (uint32_t)(page + 256 - mm_base), (uint32_t)(page + 64 - mm_base), (uint32_t)(page + 128 - mm_base)
    };
    const uint32_t squash_handler = (uint32_t)(page + 320 - mm_base);
    const uint32_t resource_handlers[] = {
        (uint32_t)(page + 512 - mm_base), (uint32_t)(page + 576 - mm_base),
        (uint32_t)(page + 640 - mm_base)
    };
    if ((obstacles && (!mm_write(mm_base + PAS_DISPATCH, handlers, sizeof handlers) ||
                       !mm_write(mm_base + PAS_SQUASH_DISPATCH, &squash_handler, sizeof squash_handler))) ||
        (resources && !mm_write(mm_base + PRS_DISPATCH, resource_handlers, sizeof resource_handlers))) {
        mm_write(mm_base + PAS_DISPATCH, original_dispatch, sizeof original_dispatch);
        mm_write(mm_base + PAS_SQUASH_DISPATCH, &original_squash, sizeof original_squash);
        if (resources) mm_write(mm_base + PRS_DISPATCH, original_resource_dispatch, sizeof original_resource_dispatch);
        mm_write(mm_base + PAS_APPLY, apply_bytes, sizeof apply_bytes);
        return 0;
    }
    unsigned char damage_patch[5] = {0xe8};
    const int32_t relative = (int32_t)((page + 192 - mm_base) - PAS_DAMAGE_CALL - 5);
    memcpy(damage_patch + 1, &relative, sizeof relative);
    unsigned char range_patch[5] = {0xe8}, target_status_jump[14];
    const int32_t range_relative = (int32_t)((page + 384 - mm_base) - PAS_ACTION_RANGE_CALL - 5);
    memcpy(range_patch + 1, &range_relative, sizeof range_relative);
    mm_abs_jump(target_status_jump, pas_target_status);
    if (obstacles && (!mm_write(mm_base + PAS_DAMAGE_CALL, damage_patch, sizeof damage_patch) ||
        !mm_write(mm_base + PAS_ACTION_RANGE_CALL, range_patch, sizeof range_patch) ||
        !mm_write(mm_base + PAS_TARGET_STATUS, target_status_jump, sizeof target_status_jump))) {
        mm_write(mm_base + PAS_DAMAGE_CALL, damage_call, sizeof damage_call);
        mm_write(mm_base + PAS_ACTION_RANGE_CALL, range_call, sizeof range_call);
        mm_write(mm_base + PAS_TARGET_STATUS, target_status_bytes, sizeof target_status_bytes);
        mm_write(mm_base + PAS_DISPATCH, original_dispatch, sizeof original_dispatch);
        mm_write(mm_base + PAS_SQUASH_DISPATCH, &original_squash, sizeof original_squash);
        if (resources) mm_write(mm_base + PRS_DISPATCH, original_resource_dispatch, sizeof original_resource_dispatch);
        mm_write(mm_base + PAS_APPLY, apply_bytes, sizeof apply_bytes);
        return 0;
    }
    pas_obstacles_enabled = obstacles;
    pas_resources_enabled = resources;
    return 1;
}
