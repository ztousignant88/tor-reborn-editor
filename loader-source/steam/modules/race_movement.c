/* Integrated mods > Miscellaneous: race movement.
 *
 * A unit's move type is one value. 0x3306b3 stores the base (the sheet's override,
 * else the class's move type) at unit+0x4b, then lets equipment replace it through
 * the game's priority (Teleport > Fly > Float > the walking types). The standing-height
 * function (0x3418c0) lifts a unit one step above its tile only when that value is
 * Float, so a ghost, faerie or gremlin (and their Wraith, Duinshee and Incubus forms)
 * that flies or teleports stands on the ground.
 *
 * Hover: the height function's move-type query (0x341bd9) goes through
 * mm_race_hover_move_type. It keeps the game's answer, including statuses such as
 * Leaden, and only turns Fly or Teleport into Float for this height when the unit's
 * own move type is Float. Movement still uses Fly or Teleport.
 *
 * Race defaults: the equipment check right after the base is stored (0x3306dc) goes
 * through mm_race_move_base, which replaces the base for the chosen races:
 *   - Float -> Fly (gremlins, faeries) or Teleport (ghosts), keeping the hover;
 *   - a walking type (none, Slow, Agile) -> Agile 3/4 (lizardmen, lamias, orcs,
 *     skeletons).
 * Each race includes its upgraded class. Equipment then applies as usual. */
enum { MM_MOVE_AGILE_3_4 = 2, MM_MOVE_SLOW = 3, MM_MOVE_TELEPORT = 4, MM_MOVE_FLY = 5, MM_MOVE_FLOAT = 6 };

static const struct {
    const wchar_t *section;
    unsigned race, upgraded_class, from, to;   /* from: MM_MOVE_FLOAT, or 0 for the walking types */
} mm_race_moves[] = {
    {L"GremlinFly", 9, 139, MM_MOVE_FLOAT, MM_MOVE_FLY},           /* Gremlin, Incubus */
    {L"FaerieFly", 8, 138, MM_MOVE_FLOAT, MM_MOVE_FLY},            /* Faerie, Duinshee */
    {L"GhostTeleport", 7, 137, MM_MOVE_FLOAT, MM_MOVE_TELEPORT},   /* Ghost, Wraith */
    {L"LizardmanAgile", 3, 133, 0, MM_MOVE_AGILE_3_4},             /* Lizardman, Blood Gavial */
    {L"LamiaAgile", 4, 134, 0, MM_MOVE_AGILE_3_4},                 /* Lamia, Gorgon */
    {L"OrcAgile", 5, 135, 0, MM_MOVE_AGILE_3_4},                   /* Orc, Uruk */
    {L"SkeletonAgile", 6, 136, 0, MM_MOVE_AGILE_3_4},              /* Skeleton, Wight */
};
enum { MM_RACE_MOVES = sizeof mm_race_moves / sizeof mm_race_moves[0] };
static int mm_race_move_on[MM_RACE_MOVES];
static int mm_race_keep_hover;
static int rv_windbound(const unsigned char *unit);

/* Apply at the base movement step so equipment and temporary restrictions
 * still go through Reborn's priority checks. Also used after construction. */
static void mm_float_walker(unsigned char *unit) {
    if (unit[0x4b] <= MM_MOVE_SLOW) unit[0x4b] = MM_MOVE_FLOAT;
}

static const unsigned char *mm_race_row(unsigned global, unsigned id, size_t size) {
    const unsigned char *table;
    memcpy(&table, mm_base + global, sizeof table);
    if (!mm_readable(table, 16)) return NULL;
    uint32_t count, offset, stride;
    memcpy(&count, table + 4, sizeof count);
    memcpy(&offset, table + 8, sizeof offset);
    memcpy(&stride, table + 12, sizeof stride);
    if (id >= count || stride < size) return NULL;
    const unsigned char *row = table + offset + (size_t)id * stride;
    return mm_readable(row, size) ? row : NULL;
}

static const unsigned char *mm_race_sheet(const unsigned char *unit) {
    uint16_t ident;
    memcpy(&ident, unit, sizeof ident);
    return mm_race_row(0xd68340, ident, 0x3a);   /* character sheets */
}

static unsigned char mm_race_hover_move_type(const unsigned char *unit, unsigned char raw) {
    typedef unsigned char (*MoveType)(const unsigned char *, unsigned char);
    const unsigned char type = ((MoveType)(mm_base + 0x332d20))(unit, raw);
    if ((type != MM_MOVE_FLY && type != MM_MOVE_TELEPORT) || !mm_readable(unit, 0x51)) return type;
    if (rv_windbound(unit)) return MM_MOVE_FLOAT;
    if (!mm_race_keep_hover) return type;
    const unsigned char *sheet = mm_race_sheet(unit);
    unsigned own = sheet ? sheet[0x30] : 0;
    if (!own) {
        const unsigned char *klass = mm_race_row(0xd68338, unit[0x49], 0x4f);   /* classes */
        own = klass ? klass[0x4e] : 0;
    }
    return own == MM_MOVE_FLOAT ? MM_MOVE_FLOAT : type;
}

static unsigned char mm_race_move_base(unsigned char *equipment, unsigned kind) {
    typedef unsigned char (*Grants)(unsigned char *, unsigned);
    unsigned char *unit = equipment - 0x54;
    /* The race default becomes the unit's base move type. Equipment then applies
       through the game's own priority, so a Teleport item still upgrades a flying
       gremlin, and a ghost keeps Teleport with a Fly item. */
    if (mm_readable(unit, 0x51)) {
        const unsigned base = unit[0x4b];
        const unsigned char *sheet = mm_race_sheet(unit);
        const unsigned race = sheet ? sheet[0x39] : 0, klass = unit[0x49];
        for (unsigned i = 0; i < MM_RACE_MOVES; ++i) {
            if (!mm_race_move_on[i] || (race != mm_race_moves[i].race && klass != mm_race_moves[i].upgraded_class))
                continue;
            const int matches = mm_race_moves[i].from ? base == mm_race_moves[i].from : base <= MM_MOVE_SLOW;
            if (matches)
                unit[0x4b] = (unsigned char)mm_race_moves[i].to;
            break;
        }
        if (rv_windbound(unit)) mm_float_walker(unit);
    }
    return ((Grants)(mm_base + 0x3a1d30))(equipment, kind);
}

static int mm_race_patch_call(unsigned site_rva, const unsigned char original[5], void *target, const char *what) {
    unsigned char *site = mm_base + site_rva;
    if (memcmp(site, original, 5)) {
        char line[96];
        snprintf(line, sizeof line, "Race movement: unsupported %s patch site.\r\n", what);
        mm_log(line);
        return 0;
    }
    unsigned char *relay = mm_near_page();
    if (!relay) {
        mm_log("Race movement: relay allocation failed.\r\n");
        return 0;
    }
    mm_abs_jump(relay, target);
    FlushInstructionCache(GetCurrentProcess(), relay, 14);
    unsigned char patch[5] = {0xe8};
    int32_t offset = (int32_t)((intptr_t)relay - (intptr_t)(site + 5));
    memcpy(patch + 1, &offset, sizeof offset);
    if (!mm_write(site, patch, sizeof patch)) {
        mm_write(site, original, 5);
        mm_log("Race movement: installation failed.\r\n");
        return 0;
    }
    return 1;
}

static void mm_install_race_movement(const wchar_t *config) {
    const int hover_option = GetPrivateProfileIntW(L"FloatHoverFix", L"Enabled", 0, config) != 0;
    int floaters = 0, any = 0;
    char line[256];
    int at = snprintf(line, sizeof line, "Race movement:");
    for (unsigned i = 0; i < MM_RACE_MOVES; ++i) {
        mm_race_move_on[i] = GetPrivateProfileIntW(mm_race_moves[i].section, L"Enabled", 0, config) != 0;
        if (!mm_race_move_on[i])
            continue;
        any = 1;
        floaters |= mm_race_moves[i].from == MM_MOVE_FLOAT;
        at += snprintf(line + at, sizeof line - at, " %ls", mm_race_moves[i].section);
    }
    /* Flying and teleporting floaters rely on the hover, so they install it too. */
    const int rivals = GetPrivateProfileIntW(L"Rivals", L"Enabled", 0, config) &&
                       !GetPrivateProfileIntW(L"VersusPilot", L"Enabled", 0, config);
    mm_race_keep_hover = hover_option || floaters;
    const int hover = mm_race_keep_hover || rivals;
    any |= rivals;
    if (rivals) at += snprintf(line + at, sizeof line - at, " Windbound");
    if (!hover && !any)
        return;
    static const unsigned char height_call[] = {0xe8, 0x42, 0x11, 0xff, 0xff};   /* 0x341bd9 -> 0x332d20 */
    static const unsigned char base_call[] = {0xe8, 0x4f, 0x16, 0x07, 0x00};     /* 0x3306dc -> 0x3a1d30 */
    if (hover && !mm_race_patch_call(0x341bd9, height_call, (void *)mm_race_hover_move_type, "hover"))
        return;
    if (any && !mm_race_patch_call(0x3306dc, base_call, (void *)mm_race_move_base, "move type"))
        return;
    snprintf(line + at, sizeof line - at, "%s.\r\n", hover ? " (hover kept with Fly and Teleport)" : "");
    mm_log(line);
}
