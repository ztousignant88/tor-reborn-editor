/* v2e (2026-12-12), test build. PSP random encounters for Steam 1.0.8,
 * driven by the PSP battle bank that Reborn still ships and loads.
 *
 * What Reborn kept (read from the 1.0.8 analysis exe and stock data):
 * - 0x2D0210 loads event_data (file 900/20) at startup and hands
 *   entry 10 (PGRS) to the screenplay context 0xD5C670 +8 and entries 11/12
 *   (INVK/TASK) to task state 0xD51CC8 ("bank C"). Training does the same
 *   with entries 15/16/17, context +0x10 and state 0xD51E18 ("bank D").
 * - Bank C has 22 group-3 rules "CurrentStrongpoint == place and
 *   flag (420 + place) == 1". Their rows start stages 211-228, which use
 *   the PSP formations Reborn converted (ENTRY_UNIT_559-610, random pool
 *   units, auto equipment and auto spell profile on).
 * - After a battle, 0x3571E0 still selects bank C when word 0xD525E2 is 1
 *   (byte 0xD525E3 is the training mode byte).
 * What is gone: the roll that raised the place flag, ran bank C and started
 * the row. Nothing calls 0x359E20 on 0xD51CC8.
 *
 * This module wraps the world-map step check 0x3E3360 at its only caller
 * 0x48C84A (0x48C800 runs it once per step, r8b 0 = departure, 1 = arrival;
 * results 1-4 stop the walk, 3 = battle). When an arrival started nothing
 * and the place is ticked, it checks the place's PSP random-battle flag
 * 420 + place. Reborn's story scene scripts still set that flag at the PSP
 * points (after the place's story battle; read from the user's saves), so a
 * place only rolls once the story opens it, as on the PSP. Then it runs
 * bank C group 3 (0x359E20), takes the first passing rule whose stage has
 * battle data and rolls that battle's chance, as the PSP does.
 * PSP rules (traced in the PSP EBOOT, REPORT section 17): the world-map step
 * check 0x07C228 runs the story bank, then bank C group 3; it rolls only the
 * first passing rule (no fallback, no random pick): roll = LCG % 101, battle
 * when PGRS row +0x13 (the chance) > 0 and roll <= chance. The PSP chances
 * are 15/20/25 per battle; Reborn set +0x13 to 0 in all 22 rows. With the
 * four restored stages, Vanessan Way (46) and Leupha Coast (49) offer stage
 * 488 / 486 instead of 226 / 228 once their late flags are on, as on the PSP.
 * The special rules 18 (488) and 21 (486) also test condition 0x46: the
 * world weather intensity 0xD5262D (0-5, one step per world-map move from
 * the seasonal weather table) >= 4 for the Templars and == 1 for the
 * Kraken. IgnoreWeather=1 (test only) passes that condition during the
 * module's own bank check by swapping the condition table entry
 * (0x694BD0 + 0x46 * 16, handler 0x46F060) and putting it back after.
 * Enemy skills (EnemySkills=1): Reborn never gave the random-battle rosters
 * skills (every other stock roster names its enemies' skills, +0x22). Auto
 * equipment picks weapons by the unit's weapon skills (0x333F40 mask of
 * skill ids 1-21), so those units got any weapon type and no proficiency.
 * The roster skill copy 0x448CC0 (called at 0x335E3D, before auto equipment
 * at 0x335E4F) is wrapped when the first random battle starts: after the
 * copy, an enemy (character +0x50 == 2) of a random-battle stage whose
 * roster row names no skills gets one skill set Reborn gives the same class
 * (party-scaled dungeons: Phorampa, Pirate's Graveyard, 487-543; story
 * battles for the Templars and classes 43/135), picked by how often Reborn
 * uses it. Ranks are capped by the copy's level argument as the native copy
 * does. The wrap chains whatever call is there (native or the expanded
 * loadout hook) and is installed once.
 * Enemy elements (EnemyElements=1): the 22 random rosters also give every
 * enemy element 0 (None, roster +0x98), while every other stock roster gives
 * each enemy one (user report, 2026-12-15). The unit build 0x3359E0 stores
 * the roster element at character +0x4D (0x335AF3-0x335B10; 9 asks the
 * template) before the roster skill copy, and nothing before the copy reads
 * it, so the same wrap gives an enemy of a random-battle stage whose element
 * is still 0 one picked by how often Reborn's own enemies of its class have
 * each element (re_element_spread). Auto equipment and auto spells, which
 * run after the copy, see the new element.
 * Bonus objectives (BonusObjectives=1): Reborn gave the random-battle stages
 * no bonus pools (stage +0x30..+0x39, five pool ids by chapter variant; all
 * 22 are 0). At the start, a stage whose five ids are all 0 gets pool 405
 * in each slot: Phorampa Wildwood's (stage 502), draw 1 of pairing 450,
 * "Obtain a buff card." -> Bronze Oberyth x30, reward rule 0 (given every
 * time). Pairing 450 is already shared by the 21 Bronze pools of Phorampa
 * C2a/C3a and the C1 party-scaled stages 293-299.
 * When [BuffCardSpawns] Disabled=1 (cards are off, so the card objective can't
 * be completed), the module adds a fallback in memory instead: condition 3
 * "Perform an attack with 100% accuracy." with the same reward 80, in the
 * highest pairing id (1-639) that no pool references and the last pool row
 * that is all zero and that no stage references. No stock pairing has
 * reward 80 with another condition. If the tables don't check out, the card
 * pool 405 is used.
 * The default objective (BonusCondition/BonusReward, default 2/80) and the
 * fallback (FallbackCondition/FallbackReward, default 3/80, used only when
 * cards are off and the default is condition 2) are settings. A pairing
 * whose reward is always given (reward rule 0) reuses the first stock pool
 * that draws only that pairing (2/80 -> pool 405); anything else gets its
 * own pairing and pool in memory as above, so a first-completion reward
 * keeps its own completion mark.
 * Restored stages keep what the editor set: a restored stage is one whose
 * roster (+0x28) is 0; the PSP row is written, then the row's own non-zero
 * bonus pools (+0x30..+0x39), unit counts (+0x11, +0x12) and a non-zero start
 * side (+0x0e; East = 0 reads as not set) are put back.
 * Restored stages (PspBattles=1): Reborn ships stages 250, 486, 488 and 489
 * with empty rows (their PGRS rows, rules and rosters are still there).
 * Before each check the module fills an empty row with the PSP row converted
 * to Reborn's 230-byte layout (the conversion reproduces stages 211-228
 * exactly; REPORT section 16). A row that already holds data is left alone.
 * The flag is never lowered. The v2-v2d test builds lowered it after each
 * hit; RepairFlags turns it back on when the place's completion flag 50 +
 * place is on (in every save read, the two matched at all 20 places except
 * where a test build had cleared it). FromStart=1 ignores the story flag:
 * it raises the flag for the bank check and restores the old value after. The start mirrors the
 * training menu (0x3E39A1-0x3E3A2A) with bank C in place of bank D:
 *   0x3556F0 (context[0] = context[+8], current bank pointers, 0x2D1900
 *   with the row's invocation, last scene 0xD52634 = 0, 0x2D19D0 with the
 *   stage), then mode word 0xD525E2 = 1 and the same campaign words the
 *   training path clears. It returns 4, which the caller turns into
 *   world-map state 10, the state the training menu uses (3 = state 4 waits
 *   for a scene script and crashed in test 1).
 *
 * Before the start it can write these bytes of that stage's loaded row:
 *   +2D = 255 and +D7 = LevelBonus (party-scaled level, as in training);
 *   +B4 and +B7 = 1, the level-sync cap every stock party-scaled stage uses
 *   (0x377FC0 reads +B4; +B7 always equals it);
 *   +2E = 0, the battle kind of every stock training and party-scaled
 *   stage. 0x377E80 passes +2E to 0x480D80 to pick the Battle Sync control
 *   state; 1 (story kind, which stages 211-228 carry) offers sync. +2E is
 *   otherwise read only for one menu message (0x4FB687: kind 3);
 *   +0E = the deploy side chosen from the place the party came from;
 *   +22 = Retreat: 1 allows the battle-menu Retreat, 0 refuses it with
 *   "You cannot retreat from this battle." (message 0x13B3). The game's own
 *   check is 0x377DD0 (stage +22 != 0), called by the menu command 9
 *   handler at 0x495FD7. Stock stages 211-228 all have 1; the PSP allowed
 *   Retreat in every non-story battle.
 * Stock stages 211-228 have +2D = 5 and +B4/+B7 = 5 (v2 test 2 synced the
 * party to level 5).
 *
 * menu-mods.ini:
 *   [RandomEncounters]
 *   Enabled=1
 *   PspChance=1        1 = each battle's PSP chance (15/20/25; a nonzero
 *                      PGRS +0x13 in the data wins); 0 = Chance for all
 *   Chance=25          with PspChance=0: chance per eligible arrival, 0-100,
 *                      rolled as on the PSP (roll 0-100 <= Chance; 0 = never)
 *   PspBattles=1       1 = restore stages 250/486/488/489 (Mount Weobry,
 *                      Leupha Coast, Vanessan Way, Neimrahava Wood)
 *   BonusObjectives=1  1 = random battles without their own bonus pools get
 *                      the default objective below
 *   BonusCondition=2   default objective: bonus condition id (battle data 69)
 *   BonusReward=80     default reward: bonus reward id (battle data 70);
 *                      2/80 = Phorampa's "Obtain a buff card." for Bronze
 *                      Oberyth x30, every time
 *   FallbackCondition=3, FallbackReward=80
 *                      used instead when [BuffCardSpawns] Disabled=1 and the
 *                      default condition is 2 (100% accuracy attack)
 *   BonusList=2:80     the default objectives, condition:reward, up to 10,
 *                      comma separated (missing: BonusCondition:BonusReward).
 *                      With buff cards off each condition-2 entry becomes
 *                      the fallback (dropped if the fallback is listed).
 *   BonusShown=1       objectives shown per battle, 1-3 (the game draws
 *                      that many from the list)
 *   SmartEncounters=0  1 = roll only at the last stop of a move (the place
 *                      the player clicked); 0 = every stop, as on the PSP
 *   EnemySkills=1      1 = enemies whose roster row has no skills get a
 *                      skill set from Reborn's enemies of the same class
 *   EnemyElements=1    1 = enemies whose roster gives no element (0) get
 *                      one by the spread of Reborn's enemies of that class
 *   IgnoreWeather=0    test only: 1 = the weather condition of the special
 *                      battles (Templars >= 4, Kraken == 1) always passes
 *   Places=0011...     one digit per place ID 0-63; 1 = eligible
 *   PartyLevel=1       1 = stage +2D 255 with LevelBonus; 0 = leave the stage
 *   LevelBonus=0       -10..10, stage +D7
 *   ApproachSide=0     1 = choose the deploy side from the approach direction.
 *                      Off by default (user, 2026-12-12): the PSP enemy layouts
 *                      fit only the stage's default side; other sides start
 *                      inside the enemy group.
 *   SideOrder=0123     place-table neighbour slot k -> deploy side digit k
 *   LogOnly=0          1 = roll and log only
 *   FromStart=0        1 = every ticked place from the start (ignore the
 *                      story's random-battle flag 420 + place)
 *   RepairFlags=1      turn flag 420 + place back on when completion flag
 *                      50 + place is on and it is off
 *   Retreat=1          1 = Retreat allowed in random battles (stage +22 = 1,
 *                      as on the PSP); 0 = no Retreat (stage +22 = 0)
 *   CrashLog=0         test builds: log faults with exe-relative addresses
 */
enum {
    RE_PLACES = 64, RE_SITE = 0x48c84a, RE_STEP = 0x3e3360, RE_TASKS = 0x359e20,
    RE_CONTEXT = 0xd5c670, RE_BANK_SCREEN = 0xd51c20, RE_BANK_STATE = 0xd51cc8,
    RE_CURRENT_SCREEN = 0xd51940, RE_CURRENT_STATE = 0xd51948,
    RE_MODE = 0xd525e2, RE_PLACE = 0xd5263c, RE_GATE = 0xd52089,
    RE_LAST_SCENE = 0xd52634, RE_LAST_INVOCATION = 0xd52636, RE_STEP_WORD = 0xd52638, RE_STEP_BYTE = 0xd52633,
    /* Battle data object 0xD68290 (loader 0x2D4A63): entry 17 (stages) at
     * +0x58, entry 45 (deploy origins, read by 0x2D3E30) at +0x60. */
    RE_STAGES = 0xd682e8, RE_DEPLOYMENT = 0xd682f0, RE_FLAG_BASE = 420, RE_DONE_BASE = 50,
    RE_FLAGS = 0xd520a0, RE_GET_FLAG = 0x2cdbd0, RE_SET_FLAG = 0x2cf2a0,
    RE_STAGE_WORD = 0xf2db08, RE_WEATHER = 0xd5262d, RE_SKILL_SITE = 0x335e3d,
    RE_WEATHER_SLOT = 0x695038, RE_WEATHER_HANDLER = 0x46f060, RE_BONUS_POOL = 405,
    RE_CONDITIONS = 0xd68470, RE_REWARDS = 0xd68478, RE_POOLS = 0xd68460, RE_PAIRS = 0xd68468,
    RE_CARD_CONDITION = 2, RE_PAIR_SLOTS = 640,
};

static unsigned re_chance, re_log_only, re_party_level, re_approach, re_from_start, re_repair, re_retreat;
static unsigned re_psp_chance, re_psp_battles, re_enemy_skills, re_enemy_elements, re_ignore_weather, re_bonus, re_cards_off;
static unsigned re_bonus_condition = 2, re_bonus_reward = 80, re_fallback_condition = 3,
                re_fallback_reward = 80, re_smart, re_bonus_swapped;
static uint8_t *re_skill_relay;
static void *re_skill_previous;
static int re_level_bonus;
static uint8_t re_places[RE_PLACES], re_side_order[4] = {0, 1, 2, 3};
static uint8_t re_from;
static uint32_t re_seed;
static volatile LONG re_logged;

typedef int (*ReStep)(void *, void *, unsigned);
typedef int (*ReTasks)(void *, int, int);
typedef void (*ReSetFlag)(void *, unsigned, unsigned);
typedef unsigned (*ReGetFlag)(void *, unsigned);

static unsigned re_u16(const uint8_t *p) {
    uint16_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

static unsigned re_u32(const uint8_t *p) {
    uint32_t value;
    memcpy(&value, p, sizeof value);
    return value;
}

static uint32_t re_next(void) {
    re_seed ^= re_seed << 13;
    re_seed ^= re_seed >> 17;
    re_seed ^= re_seed << 5;
    return re_seed;
}

static void re_log(const char *line) {
    if (InterlockedIncrement(&re_logged) <= 400)
        mm_log(line);
}

/* The place flag must be a defined 1-bit flag (flag rows 421-470). */
static int re_flag_defined(unsigned flag) {
    const uint8_t *table;
    memcpy(&table, mm_base + 0xd68150, sizeof table);
    if (!table || !mm_readable(table, 16))
        return 0;
    const unsigned count = re_u16(table + 4), start = re_u16(table + 8), stride = re_u16(table + 12);
    if (flag >= count || stride != 4 || !mm_readable(table + start + flag * 4, 4))
        return 0;
    return (re_u32(table + start + flag * 4) & 15) == 1;
}

static void re_set(unsigned flag, unsigned value) {
    ((ReSetFlag)(mm_base + RE_SET_FLAG))(mm_base + RE_FLAGS, flag, value);
}

/* 0x2CDBD0 is the global flag getter (the setter's twin; 1-bit flags give 0/1). */
static unsigned re_get(unsigned flag) {
    return ((ReGetFlag)(mm_base + RE_GET_FLAG))(mm_base + RE_FLAGS, flag);
}

/* One loaded battle-data table: "xlce", u32 count, u32 16, u32 row size. */
static uint8_t *re_row(unsigned pointer_rva, unsigned stride, unsigned index) {
    uint8_t *table;
    memcpy(&table, mm_base + pointer_rva, sizeof table);
    if (!mm_readable(table, 16) || memcmp(table, "xlce", 4) || re_u32(table + 8) != 16 ||
        re_u32(table + 12) != stride || index >= re_u32(table + 4))
        return NULL;
    uint8_t *row = table + 16 + stride * index;
    return mm_readable(row, stride) ? row : NULL;
}

/* Stages 250, 486, 488 and 489 (the extra rows for places 16, 34, 46, 49)
 * are empty in Reborn. Only start rows whose stage has a roster. */
static uint8_t *re_stage(unsigned stage) {
    uint8_t *row = re_row(RE_STAGES, 230, stage);
    return row && re_u16(row + 0x28) && row[0x12] ? row : NULL;
}

/* The PSP rows of those four stages, converted to Reborn's layout
 * (scratch four/convert.py): PSP +00..21 kept, +22 Retreat 1, +28 the
 * Reborn roster (FileTable 1001 ids 443, 182, 184, 185), treasure moved
 * from +50 to +54, and the constant bytes every converted row carries. */
static const struct {
    uint16_t stage;
    uint8_t row[230];
} re_psp_rows[] = {
    {250, {
     0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x08, 0x00, 0x08, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00, 0x1e, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00, 0xff, 0xbb, 0x01, 0x00, 0x00, 0x13, 0x05, 0x01, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x02, 0x00, 0x00, 0x00, 0x0b, 0x07, 0x00, 0x0a, 0x00, 0x00, 0x04, 0x05, 0x00, 0x0a, 0x00, 0x00,
     0x0c, 0x01, 0x00, 0x0a, 0x00, 0x00, 0x02, 0x05, 0x00, 0x0a, 0x00, 0x00, 0x0f, 0x0e, 0x00, 0x0a,
     0x00, 0x00, 0x01, 0x0c, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x05, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x10, 0x19, 0x0f, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1e, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {486, {
     0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00,
     0x0c, 0x00, 0x0c, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00, 0xff, 0xb6, 0x00, 0x00, 0x00, 0x19, 0x05, 0x01, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x02, 0x00, 0x00, 0x00, 0x07, 0x16, 0x00, 0x0a, 0x00, 0x00, 0x08, 0x09, 0x00, 0x0a, 0x00, 0x00,
     0x11, 0x01, 0x00, 0x0a, 0x00, 0x00, 0x11, 0x1e, 0x00, 0x0a, 0x00, 0x00, 0x01, 0x01, 0x01, 0x0a,
     0x00, 0x00, 0x03, 0x1b, 0x01, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x05, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x10, 0x19, 0x0f, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1e, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {488, {
     0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x0c, 0x00, 0x12, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00, 0xff, 0xb8, 0x00, 0x00, 0x00, 0x1a, 0x05, 0x01, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x02, 0x00, 0x00, 0x00, 0x09, 0x1a, 0x00, 0x01, 0x00, 0x00, 0x03, 0x14, 0x00, 0x01, 0x00, 0x00,
     0x0a, 0x06, 0x00, 0x01, 0x00, 0x00, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0x09, 0x11, 0x01, 0x02,
     0x00, 0x00, 0x0e, 0x07, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x05, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x10, 0x19, 0x0f, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1e, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {489, {
     0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00,
     0x0c, 0x00, 0x0d, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00, 0xff, 0xb9, 0x00, 0x00, 0x00, 0x1b, 0x05, 0x01, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x02, 0x00, 0x00, 0x00, 0x09, 0x04, 0x00, 0x07, 0x00, 0x00, 0x03, 0x07, 0x00, 0x07, 0x00, 0x00,
     0x06, 0x0e, 0x01, 0x07, 0x00, 0x00, 0x0a, 0x0b, 0x00, 0x07, 0x00, 0x00, 0x01, 0x01, 0x01, 0x07,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x05, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x10, 0x19, 0x0f, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1e, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
};

static void re_restore_rows(void) {
    for (unsigned i = 0; i < sizeof re_psp_rows / sizeof re_psp_rows[0]; ++i) {
        uint8_t *row = re_row(RE_STAGES, 230, re_psp_rows[i].stage);
        if (!row || re_u16(row + 0x28))
            continue;
        /* Keep what the editor set on the empty row: bonus pools, unit counts and
         * the start side (+14; 0 = East means not set, so East can't be kept). */
        uint8_t merged[230];
        memcpy(merged, re_psp_rows[i].row, sizeof merged);
        unsigned kept_pools = 0;
        for (unsigned k = 0; k < 10; ++k)
            kept_pools |= row[0x30 + k];
        if (kept_pools)
            memcpy(merged + 0x30, row + 0x30, 10);
        const unsigned kept_counts = row[0x11] || row[0x12];
        if (row[0x11])
            merged[0x11] = row[0x11];
        if (row[0x12])
            merged[0x12] = row[0x12];
        const unsigned kept_side = row[0x0e] != 0;
        if (kept_side)
            merged[0x0e] = row[0x0e];
        char line[200];
        if (mm_write(row, merged, sizeof merged))
            snprintf(line, sizeof line,
                     "Random encounters: restored stage %u from the PSP (%u enemies, roster %u)%s%s%s.\r\n",
                     re_psp_rows[i].stage, merged[0x12], re_u16(merged + 0x28),
                     kept_pools ? "; kept its bonus pools" : "", kept_counts ? "; kept its unit counts" : "",
                     kept_side ? "; kept its start side" : "");
        else
            snprintf(line, sizeof line, "Random encounters: could not write stage %u.\r\n", re_psp_rows[i].stage);
        re_log(line);
    }
}

/* PSP PGRS +0x13 by task 1-22 (Reborn has 0 in every row). */
static const uint8_t re_psp_chances[23] = {0, 25, 25, 20, 20, 20, 15, 20, 20, 20, 15, 15,
                                           20, 15, 20, 20, 15, 20, 20, 20, 20, 25, 25};

/* The PGRS row of a bank C task, or NULL. */
static uint8_t *re_task_row(unsigned task) {
    uint8_t *pgrs;
    memcpy(&pgrs, mm_base + RE_CONTEXT + 8, sizeof pgrs);
    if (!mm_readable(pgrs, 8) || memcmp(pgrs, "PGRS", 4))
        return NULL;
    const int16_t count = (int16_t)re_u16(pgrs + 6);
    if (count <= 0 || count > 64 || !mm_readable(pgrs, 8 + (size_t)count * 44))
        return NULL;
    for (int i = 0; i < count; ++i)
        if (re_u16(pgrs + 8 + i * 44 + 6) == task)
            return pgrs + 8 + i * 44;
    return NULL;
}

/* Neighbour bytes +4..+7 of the place-table row are the places reached with
 * each D-pad direction (place 2: 1, 42, 1, 42). The first slot holding the
 * place the party came from picks the side; a map without that origin keeps
 * the stage default. */
static unsigned re_side(const uint8_t *place, unsigned map, unsigned fallback) {
    if (!re_approach || !re_from)
        return fallback;
    unsigned slot = 4;
    for (unsigned k = 0; k < 4 && slot == 4; ++k)
        if (place[4 + k] == re_from)
            slot = k;
    if (slot == 4)
        return fallback;
    const unsigned side = re_side_order[slot];
    const uint8_t *origins = re_row(RE_DEPLOYMENT, 12, map);
    if (!origins || (origins[side * 2] == 0xff && origins[side * 2 + 1] == 0xff))
        return fallback;
    return side;
}

/* Battle-data tables in memory: struct 0xD68290, filled at 0x2D4B03 from the
 * pack's offset list (pack+8+4*entry). Stages (17) +0x58 = 0xD682E8; pools (67)
 * +0x1D0 = 0xD68460; pairings (68) +0x1D8; conditions (69) +0x1E0; rewards (70)
 * +0x1E8. 0x2ED0D0 reads stage +0x30[variant] and then the pool row from
 * 0xD68460. re_row checks each header (xlce, row size, count). */
static unsigned re_count(unsigned pointer_rva, unsigned stride) {
    const uint8_t *first = re_row(pointer_rva, stride, 0);
    return first ? re_u32(first - 16 + 4) : 0;
}

/* The random battles' default bonus objectives: up to ten (condition, reward)
 * entries, `shown` of them drawn per battle, and the pool that holds them. */
enum { RE_BONUS_MAX = 10, RE_BONUS_SHOWN_MAX = 3 };
typedef struct {
    unsigned count, shown, condition[RE_BONUS_MAX], reward[RE_BONUS_MAX], pair[RE_BONUS_MAX], pool, failed;
} ReBonus;
static ReBonus re_bonus_list;

static int re_bonus_live(const ReBonus *b) {
    const uint8_t *pool = b->pool ? re_row(RE_POOLS, 22, b->pool) : NULL;
    if (!pool || !b->count || pool[0] != b->shown)
        return 0;
    for (unsigned k = 0; k < RE_BONUS_MAX; ++k) {
        const unsigned id = re_u16(pool + 2 + k * 2);
        if (k >= b->count) {
            if (id)
                return 0;
            continue;
        }
        const uint8_t *pair = b->pair[k] ? re_row(RE_PAIRS, 2, b->pair[k]) : NULL;
        if (id != b->pair[k] || !pair || pair[0] != b->condition[k] || pair[1] != b->reward[k])
            return 0;
    }
    return 1;
}

/* The pool for the list; 0 if it can't be found or made. */
static unsigned re_bonus_pool(ReBonus *b) {
    static uint8_t used[RE_PAIR_SLOTS];
    char line[240];
    if (re_bonus_live(b))
        return b->pool;
    if (b->failed || !b->count)
        return 0;
    b->pool = 0;
    memset(b->pair, 0, sizeof b->pair);
    const unsigned pools = re_count(RE_POOLS, 22), pairs = re_count(RE_PAIRS, 2),
                   stages = re_count(RE_STAGES, 230);
    int ok = pools >= 2 && pairs >= 2 && stages >= 2 &&
             mm_readable(re_row(RE_POOLS, 22, 0), pools * 22) && mm_readable(re_row(RE_PAIRS, 2, 0), pairs * 2) &&
             mm_readable(re_row(RE_STAGES, 230, 0), stages * 230);
    unsigned bad = 0;
    for (unsigned k = 0; k < b->count && ok; ++k) {
        if (!b->condition[k] || !b->reward[k] || b->condition[k] > 255 || b->reward[k] > 255 ||
            !re_row(RE_CONDITIONS, 8, b->condition[k]) || !re_row(RE_REWARDS, 12, b->reward[k])) {
            ok = 0;
            bad = k;
        }
    }
    if (!ok) {
        b->failed = 1;
        snprintf(line, sizeof line,
                 "Random encounters: bonus condition %u / reward %u not found in the battle data.\r\n",
                 b->condition[bad], b->reward[bad]);
        re_log(line);
        return 0;
    }
    /* One objective whose reward is always given (rule 0) can share a stock
     * pool that draws only that pairing (2/80 -> pool 405). */
    if (b->count == 1 && b->shown == 1 && re_row(RE_REWARDS, 12, b->reward[0])[0] == 0) {
        for (unsigned p = 1; p < pools && !b->pool; ++p) {
            const uint8_t *row = re_row(RE_POOLS, 22, p);
            const unsigned id = re_u16(row + 2);
            unsigned single = row[0] == 1 && id && id < pairs;
            for (unsigned k = 1; k < 10 && single; ++k)
                single = re_u16(row + 2 + k * 2) == 0;
            const uint8_t *pair = single ? re_row(RE_PAIRS, 2, id) : NULL;
            if (pair && pair[0] == b->condition[0] && pair[1] == b->reward[0]) {
                b->pair[0] = id;
                b->pool = p;
            }
        }
        if (b->pool) {
            snprintf(line, sizeof line,
                     "Random encounters: bonus objective condition %u / reward %u uses stock pool %u (pairing %u).\r\n",
                     b->condition[0], b->reward[0], b->pool, b->pair[0]);
            re_log(line);
            return b->pool;
        }
    }
    memset(used, 0, sizeof used);
    for (unsigned p = 1; p < pools; ++p) {
        const uint8_t *row = re_row(RE_POOLS, 22, p);
        for (unsigned k = 0; k < 10; ++k) {
            const unsigned id = re_u16(row + 2 + k * 2);
            if (id < RE_PAIR_SLOTS)
                used[id] = 1;
        }
    }
    const unsigned top = (pairs < RE_PAIR_SLOTS ? pairs : RE_PAIR_SLOTS) - 1;
    uint8_t taken[RE_PAIR_SLOTS] = {0};
    for (unsigned k = 0; k < b->count; ++k) {
        /* An always-given reward reuses a stock pairing with the same bytes;
         * anything else gets its own unreferenced pairing (highest first), so
         * a first-completion reward keeps its own completion mark. */
        if (re_row(RE_REWARDS, 12, b->reward[k])[0] == 0) {
            for (unsigned id = 1; id <= top && !b->pair[k]; ++id) {
                const uint8_t *pair = used[id] ? re_row(RE_PAIRS, 2, id) : NULL;
                if (pair && pair[0] == b->condition[k] && pair[1] == b->reward[k])
                    b->pair[k] = id;
            }
        }
        for (unsigned id = top; id >= 1 && !b->pair[k]; --id)
            if (!used[id] && !taken[id])
                b->pair[k] = id;
        if (!b->pair[k])
            break;
        taken[b->pair[k]] = 1;
    }
    for (unsigned p = pools - 1; p >= 1 && b->pair[b->count - 1] && !b->pool; --p) {
        const uint8_t *row = re_row(RE_POOLS, 22, p);
        unsigned empty = 1;
        for (unsigned k = 0; k < 22; ++k)
            empty &= row[k] == 0;
        for (unsigned st = 1; st < stages && empty; ++st) {
            const uint8_t *stage = re_row(RE_STAGES, 230, st);
            for (unsigned i = 0; i < 5; ++i)
                if (re_u16(stage + 0x30 + i * 2) == p)
                    empty = 0;
        }
        if (empty)
            b->pool = p;
    }
    if (!b->pair[b->count - 1] || !b->pool) {
        b->failed = 1;
        b->pool = 0;
        re_log("Random encounters: no free bonus pairing or pool for the random-battle objectives.\r\n");
        return 0;
    }
    uint8_t pool[22] = {(uint8_t)b->shown};
    int written = 1;
    for (unsigned k = 0; k < b->count && written; ++k) {
        pool[2 + k * 2] = (uint8_t)(b->pair[k] & 0xff);
        pool[3 + k * 2] = (uint8_t)(b->pair[k] >> 8);
        const uint8_t *row = re_row(RE_PAIRS, 2, b->pair[k]);
        if (row[0] != b->condition[k] || row[1] != b->reward[k]) {
            const uint8_t pair[2] = {(uint8_t)b->condition[k], (uint8_t)b->reward[k]};
            written = mm_write(re_row(RE_PAIRS, 2, b->pair[k]), pair, sizeof pair);
        }
    }
    if (!written || !mm_write(re_row(RE_POOLS, 22, b->pool), pool, sizeof pool) || !re_bonus_live(b)) {
        b->failed = 1;
        b->pool = 0;
        re_log("Random encounters: could not write the random-battle bonus objectives.\r\n");
        return 0;
    }
    int n = snprintf(line, sizeof line, "Random encounters: bonus objectives added as pool %u (%u of %u shown), pairings",
                     b->pool, b->shown, b->count);
    for (unsigned k = 0; k < b->count && n > 0 && n < (int)sizeof line - 24; ++k)
        n += snprintf(line + n, sizeof line - n, " %u (%u/%u)", b->pair[k], b->condition[k], b->reward[k]);
    if (n > 0 && n < (int)sizeof line - 3)
        memcpy(line + n, ".\r\n", 4);
    re_log(line);
    return b->pool;
}

/* BonusList ("2:80,5:120") into the list, then the buff-cards-off swap. */
static void re_bonus_configure(const wchar_t *config) {
    ReBonus b = {0};
    wchar_t text[160] = {0};
    GetPrivateProfileStringW(L"RandomEncounters", L"BonusList", L"", text, 160, config);
    for (const wchar_t *c = text; *c && b.count < RE_BONUS_MAX;) {
        unsigned condition = 0, reward = 0;
        while (*c == L' ' || *c == L',') ++c;
        while (*c >= L'0' && *c <= L'9' && condition < 1000) condition = condition * 10 + (unsigned)(*c++ - L'0');
        if (*c != L':') break;
        ++c;
        while (*c >= L'0' && *c <= L'9' && reward < 1000) reward = reward * 10 + (unsigned)(*c++ - L'0');
        if (condition && reward) {
            b.condition[b.count] = condition;
            b.reward[b.count++] = reward;
        }
        while (*c && *c != L',') ++c;
    }
    if (!b.count) {
        b.condition[0] = re_bonus_condition;
        b.reward[0] = re_bonus_reward;
        b.count = 1;
    }
    b.shown = GetPrivateProfileIntW(L"RandomEncounters", L"BonusShown", 1, config);
    if (re_cards_off) {
        unsigned listed = 0, kept = 0;
        for (unsigned k = 0; k < b.count; ++k)
            listed |= b.condition[k] == re_fallback_condition && b.reward[k] == re_fallback_reward;
        for (unsigned k = 0; k < b.count; ++k) {
            unsigned condition = b.condition[k], reward = b.reward[k];
            if (condition == RE_CARD_CONDITION && condition != re_fallback_condition) {
                re_bonus_swapped = 1;
                if (listed)
                    continue;
                condition = re_fallback_condition;
                reward = re_fallback_reward;
                listed = 1;
            }
            b.condition[kept] = condition;
            b.reward[kept++] = reward;
        }
        b.count = kept;
    }
    if (b.shown < 1) b.shown = 1;
    if (b.shown > RE_BONUS_SHOWN_MAX) b.shown = RE_BONUS_SHOWN_MAX;
    if (b.shown > b.count) b.shown = b.count;
    re_bonus_list = b;
}

static void re_start(const uint8_t *row, uint8_t *stage, const uint8_t *place, unsigned *side_out) {
    uint8_t *context = mm_base + RE_CONTEXT;
    uint8_t *pgrs;
    memcpy(&pgrs, context + 8, sizeof pgrs);
    const unsigned stage_id = re_u16(row + 0x10);
    if (re_party_level) {
        const uint8_t level[1] = {255}, bonus[1] = {(uint8_t)(int8_t)re_level_bonus};
        const uint8_t no_sync[1] = {1};
        mm_write(stage + 0x2d, level, 1);
        mm_write(stage + 0xd7, bonus, 1);
        mm_write(stage + 0xb4, no_sync, 1);
        mm_write(stage + 0xb7, no_sync, 1);
    }
    const uint8_t no_sync_kind[1] = {0};
    mm_write(stage + 0x2e, no_sync_kind, 1);
    const uint8_t side[1] = {(uint8_t)re_side(place, re_u16(row + 2), stage[0x0e])};
    mm_write(stage + 0x0e, side, 1);
    const uint8_t retreat[1] = {(uint8_t)(re_retreat ? 1 : 0)};
    mm_write(stage + 0x22, retreat, 1);
    if (re_bonus) {
        unsigned used = 0;
        for (unsigned i = 0; i < 5; ++i)
            used |= re_u16(stage + 0x30 + i * 2);
        if (!used) {
            const unsigned listed = re_bonus_pool(&re_bonus_list);
            const unsigned id = listed ? listed : RE_BONUS_POOL;
            uint8_t pools[10];
            for (unsigned i = 0; i < 5; ++i) {
                pools[i * 2] = (uint8_t)(id & 0xff);
                pools[i * 2 + 1] = (uint8_t)(id >> 8);
            }
            mm_write(stage + 0x30, pools, sizeof pools);
            char line[160];
            snprintf(line, sizeof line, "Random encounters: stage %u bonus objective pool %u (%s%s).\r\n",
                     stage_id, id, listed ? "default list" : "stock card pool, the list could not be set up",
                     listed && re_bonus_swapped ? ", buff cards are off" : "");
            re_log(line);
        } else {
            char line[160];
            snprintf(line, sizeof line, "Random encounters: stage %u keeps its own bonus pools.\r\n", stage_id);
            re_log(line);
        }
    }

    /* 0x3556F0 with bank C. */
    void *screen = mm_base + RE_BANK_SCREEN, *state = mm_base + RE_BANK_STATE;
    memcpy(context, &pgrs, sizeof pgrs);
    memcpy(mm_base + RE_CURRENT_SCREEN, &screen, sizeof screen);
    memcpy(mm_base + RE_CURRENT_STATE, &state, sizeof state);
    ((void (*)(unsigned))(mm_base + 0x2d1900))(re_u16(row + 4));
    const uint16_t zero = 0, random_mode = 1;
    memcpy(mm_base + RE_LAST_SCENE, &zero, 2);
    ((void (*)(unsigned))(mm_base + 0x2d19d0))(stage_id);
    /* The rest of the training path, with mode word 1 (bank C) in place of
     * 0x100 (bank D). 0x3E3360 already stored the place bytes. */
    memcpy(mm_base + RE_MODE, &random_mode, 2);
    memcpy(mm_base + RE_LAST_INVOCATION, &zero, 2);
    memcpy(mm_base + RE_STEP_WORD, &zero, 2);
    mm_base[RE_STEP_BYTE] = 0;
    *side_out = side[0];
}

static int re_random_stage(unsigned stage) {
    return (stage >= 211 && stage <= 228) || stage == 250 || stage == 486 || stage == 488 || stage == 489;
}

/* Skill sets Reborn gives enemies of each class (scratch four/skill_sets.inc,
 * from the stock rosters): class, times used, then (id, rank) x 4. */
static const struct {
    uint8_t job, weight;
    uint16_t skill[4][2];
} re_skill_sets[] = {
    {1, 6, {{4, 38}, {743, 0}, {715, 0}, {46, 2}}},
    {1, 6, {{4, 40}, {743, 0}, {715, 0}, {46, 2}}},
    {1, 5, {{1, 38}, {194, 0}, {788, 0}, {0, 0}}},
    {1, 5, {{1, 40}, {194, 0}, {788, 0}, {0, 0}}},
    {1, 4, {{1, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {1, 2, {{4, 38}, {743, 0}, {788, 0}, {44, 2}}},
    {1, 2, {{1, 38}, {743, 0}, {194, 0}, {788, 0}}},
    {1, 2, {{4, 38}, {194, 0}, {788, 0}, {0, 0}}},
    {1, 2, {{3, 38}, {715, 0}, {788, 0}, {0, 0}}},
    {1, 2, {{4, 38}, {743, 0}, {715, 0}, {788, 0}}},
    {1, 2, {{4, 40}, {743, 0}, {715, 0}, {788, 0}}},
    {1, 2, {{4, 18}, {743, 0}, {787, 0}, {0, 0}}},
    {2, 17, {{18, 38}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 17, {{18, 40}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 16, {{18, 38}, {699, 0}, {551, 0}, {0, 0}}},
    {2, 16, {{18, 40}, {699, 0}, {551, 0}, {0, 0}}},
    {2, 16, {{18, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 11, {{19, 38}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 11, {{19, 40}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 6, {{19, 18}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 6, {{18, 1}, {0, 0}, {0, 0}, {0, 0}}},
    {2, 5, {{18, 38}, {699, 0}, {551, 0}, {48, 1}}},
    {2, 5, {{18, 18}, {699, 0}, {0, 0}, {0, 0}}},
    {2, 5, {{18, 40}, {699, 0}, {551, 0}, {48, 1}}},
    {3, 34, {{12, 38}, {0, 0}, {0, 0}, {0, 0}}},
    {3, 34, {{12, 40}, {0, 0}, {0, 0}, {0, 0}}},
    {3, 14, {{12, 1}, {0, 0}, {0, 0}, {0, 0}}},
    {3, 10, {{12, 38}, {452, 0}, {47, 2}, {0, 0}}},
    {3, 10, {{12, 18}, {451, 0}, {0, 0}, {0, 0}}},
    {3, 10, {{12, 24}, {452, 0}, {47, 2}, {0, 0}}},
    {3, 10, {{12, 40}, {453, 0}, {47, 2}, {0, 0}}},
    {3, 8, {{12, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {3, 6, {{12, 18}, {0, 0}, {0, 0}, {0, 0}}},
    {3, 6, {{12, 24}, {0, 0}, {0, 0}, {0, 0}}},
    {3, 5, {{12, 38}, {452, 0}, {0, 0}, {0, 0}}},
    {3, 5, {{12, 24}, {452, 0}, {0, 0}, {0, 0}}},
    {4, 6, {{12, 38}, {47, 2}, {0, 0}, {0, 0}}},
    {4, 6, {{12, 18}, {0, 0}, {0, 0}, {0, 0}}},
    {4, 6, {{12, 24}, {47, 2}, {0, 0}, {0, 0}}},
    {4, 6, {{12, 40}, {47, 2}, {0, 0}, {0, 0}}},
    {4, 3, {{12, 38}, {188, 0}, {0, 0}, {0, 0}}},
    {4, 3, {{12, 38}, {42, 2}, {44, 2}, {47, 2}}},
    {4, 3, {{12, 40}, {42, 2}, {44, 2}, {47, 2}}},
    {4, 3, {{12, 24}, {188, 0}, {0, 0}, {0, 0}}},
    {4, 3, {{12, 40}, {188, 0}, {0, 0}, {0, 0}}},
    {4, 2, {{12, 38}, {188, 0}, {42, 1}, {47, 1}}},
    {4, 2, {{12, 38}, {188, 0}, {47, 1}, {0, 0}}},
    {4, 2, {{12, 38}, {44, 2}, {47, 2}, {0, 0}}},
    {5, 6, {{7, 38}, {452, 0}, {0, 0}, {0, 0}}},
    {5, 6, {{7, 18}, {451, 0}, {0, 0}, {0, 0}}},
    {5, 6, {{7, 24}, {452, 0}, {0, 0}, {0, 0}}},
    {5, 6, {{7, 40}, {452, 0}, {0, 0}, {0, 0}}},
    {5, 3, {{7, 1}, {0, 0}, {0, 0}, {0, 0}}},
    {5, 2, {{7, 38}, {452, 0}, {43, 2}, {0, 0}}},
    {5, 2, {{7, 38}, {452, 0}, {44, 2}, {0, 0}}},
    {5, 2, {{7, 38}, {452, 1}, {44, 1}, {0, 0}}},
    {5, 2, {{7, 24}, {452, 0}, {43, 2}, {0, 0}}},
    {5, 2, {{7, 24}, {452, 0}, {44, 2}, {0, 0}}},
    {5, 2, {{7, 24}, {452, 1}, {44, 1}, {0, 0}}},
    {5, 2, {{7, 40}, {452, 0}, {43, 2}, {0, 0}}},
    {6, 17, {{3, 38}, {81, 0}, {788, 0}, {0, 0}}},
    {6, 17, {{3, 40}, {81, 0}, {788, 0}, {0, 0}}},
    {6, 7, {{5, 38}, {81, 0}, {788, 0}, {0, 0}}},
    {6, 7, {{3, 24}, {80, 0}, {787, 0}, {0, 0}}},
    {6, 7, {{5, 40}, {81, 0}, {788, 0}, {0, 0}}},
    {6, 7, {{3, 3}, {0, 0}, {0, 0}, {0, 0}}},
    {6, 5, {{8, 38}, {81, 0}, {788, 0}, {0, 0}}},
    {6, 5, {{8, 40}, {81, 0}, {788, 0}, {0, 0}}},
    {6, 3, {{3, 38}, {81, 0}, {338, 0}, {788, 0}}},
    {6, 3, {{5, 18}, {80, 0}, {787, 0}, {0, 0}}},
    {6, 3, {{3, 18}, {80, 0}, {787, 0}, {0, 0}}},
    {6, 3, {{3, 40}, {81, 0}, {338, 0}, {788, 0}}},
    {7, 12, {{4, 38}, {81, 0}, {788, 0}, {0, 0}}},
    {7, 12, {{4, 40}, {81, 0}, {788, 0}, {0, 0}}},
    {7, 7, {{5, 38}, {81, 0}, {788, 0}, {0, 0}}},
    {7, 7, {{5, 40}, {81, 0}, {788, 0}, {0, 0}}},
    {7, 4, {{4, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {7, 3, {{5, 3}, {0, 0}, {0, 0}, {0, 0}}},
    {7, 2, {{4, 38}, {667, 0}, {53, 1}, {788, 0}}},
    {7, 2, {{5, 38}, {667, 0}, {53, 1}, {788, 0}}},
    {7, 2, {{4, 38}, {667, 0}, {294, 0}, {53, 1}}},
    {7, 2, {{8, 18}, {80, 0}, {667, 0}, {0, 0}}},
    {7, 2, {{4, 24}, {667, 0}, {53, 1}, {787, 0}}},
    {7, 2, {{5, 24}, {667, 0}, {53, 1}, {787, 0}}},
    {8, 9, {{5, 38}, {695, 0}, {194, 0}, {790, 0}}},
    {8, 5, {{5, 40}, {695, 0}, {194, 0}, {790, 0}}},
    {8, 4, {{5, 24}, {695, 0}, {194, 0}, {787, 0}}},
    {8, 4, {{5, 40}, {695, 0}, {194, 0}, {788, 0}}},
    {8, 4, {{1, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {8, 3, {{1, 38}, {695, 0}, {194, 0}, {790, 0}}},
    {8, 3, {{1, 18}, {695, 0}, {194, 0}, {787, 0}}},
    {8, 3, {{5, 18}, {695, 0}, {194, 0}, {787, 0}}},
    {8, 3, {{1, 24}, {695, 0}, {194, 0}, {787, 0}}},
    {8, 3, {{1, 40}, {695, 0}, {194, 0}, {788, 0}}},
    {8, 3, {{8, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {8, 2, {{5, 38}, {695, 0}, {194, 1}, {790, 0}}},
    {12, 9, {{1, 38}, {390, 0}, {627, 0}, {349, 0}}},
    {12, 9, {{1, 40}, {390, 0}, {627, 0}, {349, 0}}},
    {12, 6, {{18, 38}, {360, 0}, {627, 0}, {0, 0}}},
    {12, 6, {{18, 40}, {360, 0}, {627, 0}, {0, 0}}},
    {12, 4, {{18, 18}, {627, 0}, {0, 0}, {0, 0}}},
    {12, 4, {{18, 24}, {627, 0}, {0, 0}, {0, 0}}},
    {12, 4, {{2, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {12, 3, {{1, 38}, {368, 0}, {627, 0}, {0, 0}}},
    {12, 3, {{1, 40}, {368, 0}, {627, 0}, {0, 0}}},
    {12, 2, {{17, 38}, {360, 0}, {627, 0}, {0, 0}}},
    {12, 2, {{17, 18}, {627, 0}, {0, 0}, {0, 0}}},
    {12, 2, {{17, 24}, {627, 0}, {0, 0}, {0, 0}}},
    {13, 1, {{20, 3}, {0, 0}, {0, 0}, {0, 0}}},
    {14, 3, {{14, 38}, {437, 0}, {45, 1}, {780, 0}}},
    {14, 3, {{18, 38}, {437, 0}, {45, 1}, {780, 0}}},
    {14, 3, {{14, 24}, {435, 0}, {45, 1}, {779, 0}}},
    {14, 3, {{18, 24}, {435, 0}, {45, 1}, {779, 0}}},
    {14, 3, {{14, 40}, {438, 0}, {45, 1}, {781, 0}}},
    {14, 3, {{18, 40}, {438, 0}, {45, 1}, {781, 0}}},
    {14, 2, {{14, 38}, {437, 1}, {44, 2}, {780, 0}}},
    {14, 2, {{14, 38}, {437, 0}, {780, 0}, {0, 0}}},
    {14, 2, {{14, 38}, {437, 0}, {52, 1}, {780, 1}}},
    {14, 2, {{14, 38}, {433, 0}, {437, 0}, {780, 0}}},
    {14, 2, {{14, 24}, {435, 1}, {44, 2}, {779, 0}}},
    {14, 2, {{14, 24}, {435, 0}, {779, 0}, {0, 0}}},
    {15, 17, {{15, 38}, {0, 0}, {0, 0}, {0, 0}}},
    {15, 17, {{15, 40}, {0, 0}, {0, 0}, {0, 0}}},
    {15, 6, {{15, 38}, {452, 0}, {47, 1}, {0, 0}}},
    {15, 6, {{15, 40}, {453, 0}, {47, 1}, {0, 0}}},
    {15, 4, {{15, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {15, 3, {{15, 3}, {0, 0}, {0, 0}, {0, 0}}},
    {15, 2, {{12, 38}, {452, 0}, {0, 0}, {0, 0}}},
    {15, 2, {{12, 24}, {452, 0}, {0, 0}, {0, 0}}},
    {15, 2, {{15, 24}, {452, 0}, {47, 1}, {0, 0}}},
    {15, 2, {{12, 40}, {453, 0}, {0, 0}, {0, 0}}},
    {15, 1, {{15, 38}, {452, 0}, {429, 0}, {47, 1}}},
    {15, 1, {{15, 40}, {453, 0}, {429, 0}, {47, 1}}},
    {19, 4, {{3, 38}, {81, 0}, {747, 0}, {788, 0}}},
    {19, 4, {{5, 38}, {81, 0}, {747, 0}, {788, 0}}},
    {19, 4, {{3, 40}, {81, 0}, {748, 0}, {788, 0}}},
    {19, 4, {{5, 40}, {81, 0}, {748, 0}, {788, 0}}},
    {19, 3, {{5, 38}, {81, 0}, {563, 0}, {788, 0}}},
    {19, 3, {{5, 40}, {81, 0}, {563, 0}, {788, 0}}},
    {19, 2, {{3, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {19, 2, {{5, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {19, 1, {{3, 38}, {563, 0}, {788, 0}, {81, 0}}},
    {19, 1, {{3, 40}, {563, 0}, {788, 0}, {81, 0}}},
    {20, 10, {{7, 38}, {194, 0}, {0, 0}, {0, 0}}},
    {20, 10, {{7, 40}, {194, 0}, {0, 0}, {0, 0}}},
    {20, 7, {{1, 38}, {194, 0}, {0, 0}, {0, 0}}},
    {20, 7, {{1, 40}, {194, 0}, {0, 0}, {0, 0}}},
    {20, 1, {{7, 38}, {194, 3}, {0, 0}, {0, 0}}},
    {20, 1, {{7, 38}, {0, 0}, {0, 0}, {0, 0}}},
    {20, 1, {{7, 40}, {194, 3}, {0, 0}, {0, 0}}},
    {20, 1, {{7, 40}, {0, 0}, {0, 0}, {0, 0}}},
    {20, 1, {{7, 2}, {0, 0}, {0, 0}, {0, 0}}},
    {21, 3, {{12, 38}, {591, 0}, {47, 3}, {0, 0}}},
    {21, 3, {{12, 40}, {591, 0}, {47, 3}, {0, 0}}},
    {21, 1, {{12, 38}, {47, 3}, {591, 0}, {0, 0}}},
    {21, 1, {{12, 40}, {47, 3}, {591, 0}, {0, 0}}},
    {22, 5, {{12, 38}, {390, 0}, {349, 0}, {0, 0}}},
    {22, 5, {{15, 38}, {389, 0}, {354, 0}, {0, 0}}},
    {22, 5, {{15, 40}, {389, 0}, {354, 0}, {0, 0}}},
    {22, 5, {{12, 40}, {390, 0}, {349, 0}, {0, 0}}},
    {22, 4, {{12, 38}, {389, 0}, {354, 0}, {0, 0}}},
    {22, 4, {{15, 38}, {389, 0}, {354, 0}, {47, 1}}},
    {22, 4, {{12, 18}, {389, 0}, {0, 0}, {0, 0}}},
    {22, 4, {{12, 18}, {390, 0}, {0, 0}, {0, 0}}},
    {22, 4, {{12, 24}, {389, 0}, {0, 0}, {0, 0}}},
    {22, 4, {{12, 24}, {390, 0}, {0, 0}, {0, 0}}},
    {22, 4, {{12, 40}, {389, 0}, {354, 0}, {0, 0}}},
    {22, 3, {{15, 40}, {389, 0}, {354, 0}, {47, 1}}},
    {27, 6, {{81, 0}, {380, 0}, {788, 0}, {45, 2}}},
    {27, 4, {{81, 0}, {380, 0}, {788, 0}, {44, 2}}},
    {27, 3, {{80, 0}, {379, 0}, {787, 0}, {0, 0}}},
    {27, 2, {{80, 0}, {379, 0}, {787, 0}, {45, 2}}},
    {27, 1, {{81, 0}, {380, 0}, {788, 0}, {512, 0}}},
    {27, 1, {{80, 0}, {379, 0}, {787, 0}, {44, 2}}},
    {27, 1, {{81, 0}, {380, 0}, {788, 0}, {514, 0}}},
    {27, 1, {{376, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {28, 6, {{81, 0}, {370, 0}, {788, 0}, {45, 2}}},
    {28, 4, {{81, 0}, {370, 0}, {788, 0}, {44, 2}}},
    {28, 3, {{80, 0}, {369, 0}, {787, 0}, {0, 0}}},
    {28, 2, {{80, 0}, {369, 0}, {787, 0}, {45, 2}}},
    {28, 1, {{81, 0}, {370, 0}, {788, 0}, {516, 0}}},
    {28, 1, {{80, 0}, {369, 0}, {787, 0}, {44, 2}}},
    {28, 1, {{81, 0}, {370, 0}, {788, 0}, {518, 0}}},
    {28, 1, {{376, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {29, 6, {{81, 0}, {365, 0}, {788, 0}, {45, 2}}},
    {29, 4, {{81, 0}, {365, 0}, {788, 0}, {44, 2}}},
    {29, 3, {{80, 0}, {364, 0}, {787, 0}, {0, 0}}},
    {29, 2, {{80, 0}, {364, 0}, {787, 0}, {45, 2}}},
    {29, 1, {{81, 0}, {365, 0}, {788, 0}, {520, 0}}},
    {29, 1, {{80, 0}, {364, 0}, {787, 0}, {44, 2}}},
    {29, 1, {{81, 0}, {365, 0}, {788, 0}, {522, 0}}},
    {29, 1, {{376, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {30, 6, {{81, 0}, {351, 0}, {788, 0}, {45, 2}}},
    {30, 4, {{81, 0}, {351, 0}, {788, 0}, {44, 2}}},
    {30, 4, {{351, 0}, {526, 0}, {679, 0}, {81, 0}}},
    {30, 3, {{80, 0}, {350, 0}, {787, 0}, {0, 0}}},
    {30, 2, {{81, 0}, {351, 0}, {525, 4}, {0, 0}}},
    {30, 2, {{81, 0}, {351, 0}, {526, 4}, {0, 0}}},
    {30, 2, {{80, 0}, {350, 0}, {787, 0}, {45, 2}}},
    {30, 1, {{81, 0}, {351, 0}, {788, 0}, {524, 0}}},
    {30, 1, {{81, 0}, {351, 0}, {525, 0}, {0, 0}}},
    {30, 1, {{81, 0}, {351, 0}, {526, 0}, {0, 0}}},
    {30, 1, {{80, 0}, {350, 0}, {787, 0}, {44, 2}}},
    {30, 1, {{81, 0}, {351, 0}, {788, 0}, {526, 0}}},
    {31, 6, {{81, 0}, {387, 0}, {788, 0}, {45, 2}}},
    {31, 4, {{81, 0}, {387, 0}, {788, 0}, {44, 2}}},
    {31, 3, {{80, 0}, {386, 0}, {787, 0}, {0, 0}}},
    {31, 2, {{80, 0}, {386, 0}, {787, 0}, {45, 2}}},
    {31, 1, {{81, 0}, {387, 0}, {788, 0}, {528, 0}}},
    {31, 1, {{80, 0}, {386, 0}, {787, 0}, {44, 2}}},
    {31, 1, {{81, 0}, {387, 0}, {788, 0}, {530, 0}}},
    {31, 1, {{376, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {32, 6, {{81, 0}, {393, 0}, {788, 0}, {45, 2}}},
    {32, 4, {{81, 0}, {393, 0}, {788, 0}, {44, 2}}},
    {32, 3, {{80, 0}, {392, 0}, {787, 0}, {0, 0}}},
    {32, 2, {{80, 0}, {392, 0}, {787, 0}, {45, 2}}},
    {32, 1, {{81, 0}, {393, 0}, {788, 0}, {532, 0}}},
    {32, 1, {{80, 0}, {392, 0}, {787, 0}, {44, 2}}},
    {32, 1, {{81, 0}, {393, 0}, {788, 0}, {534, 0}}},
    {32, 1, {{376, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {34, 1, {{80, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {34, 1, {{376, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {36, 2, {{80, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {37, 2, {{356, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {37, 1, {{80, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {38, 2, {{81, 38}, {788, 0}, {0, 0}, {0, 0}}},
    {38, 2, {{81, 0}, {788, 0}, {0, 0}, {0, 0}}},
    {38, 2, {{80, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {39, 6, {{81, 0}, {356, 0}, {788, 0}, {0, 0}}},
    {39, 1, {{81, 0}, {569, 0}, {788, 0}, {0, 0}}},
    {39, 1, {{81, 0}, {570, 0}, {788, 0}, {0, 0}}},
    {40, 12, {{381, 0}, {45, 2}, {788, 0}, {0, 0}}},
    {40, 8, {{381, 0}, {787, 0}, {0, 0}, {0, 0}}},
    {40, 6, {{381, 0}, {44, 2}, {788, 0}, {0, 0}}},
    {40, 6, {{381, 0}, {43, 2}, {788, 0}, {0, 0}}},
    {40, 3, {{672, 0}, {353, 0}, {381, 0}, {788, 0}}},
    {40, 3, {{672, 40}, {353, 0}, {381, 0}, {788, 0}}},
    {41, 8, {{381, 0}, {396, 0}, {788, 0}, {0, 0}}},
    {41, 4, {{381, 0}, {395, 0}, {787, 0}, {0, 0}}},
    {41, 2, {{381, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {42, 8, {{543, 0}, {348, 0}, {788, 0}, {0, 0}}},
    {42, 7, {{543, 0}, {348, 0}, {787, 0}, {0, 0}}},
    {42, 6, {{543, 0}, {348, 0}, {788, 0}, {44, 2}}},
    {42, 6, {{788, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {42, 6, {{787, 0}, {0, 0}, {0, 0}, {0, 0}}},
    {42, 3, {{543, 0}, {485, 0}, {391, 0}, {788, 0}}},
    {42, 3, {{543, 0}, {348, 0}, {485, 0}, {788, 0}}},
    {42, 3, {{543, 0}, {486, 0}, {391, 0}, {788, 0}}},
    {42, 3, {{543, 0}, {348, 0}, {486, 0}, {788, 0}}},
    {42, 3, {{543, 0}, {348, 0}, {787, 0}, {44, 2}}},
    {42, 2, {{543, 0}, {397, 0}, {485, 0}, {788, 0}}},
    {42, 2, {{543, 0}, {397, 0}, {486, 0}, {788, 0}}},
    {43, 8, {{352, 0}, {194, 0}, {473, 3}, {465, 2}}},
    {43, 8, {{352, 0}, {465, 0}, {788, 0}, {0, 0}}},
    {43, 5, {{672, 0}, {473, 3}, {358, 0}, {194, 0}}},
    {43, 3, {{672, 0}, {352, 0}, {358, 0}, {194, 0}}},
    {43, 3, {{672, 0}, {352, 0}, {358, 0}, {474, 3}}},
    {43, 3, {{474, 0}, {358, 0}, {45, 2}, {788, 0}}},
    {43, 2, {{471, 0}, {787, 0}, {0, 0}, {0, 0}}},
    {43, 2, {{471, 0}, {44, 2}, {45, 1}, {787, 0}}},
    {43, 2, {{352, 0}, {471, 0}, {788, 0}, {0, 0}}},
    {43, 2, {{48, 2}, {471, 0}, {352, 1}, {788, 0}}},
    {43, 2, {{194, 0}, {352, 0}, {358, 0}, {466, 3}}},
    {43, 2, {{672, 0}, {194, 0}, {358, 0}, {474, 3}}},
    {81, 4, {{4, 37}, {743, 0}, {788, 0}, {45, 3}}},
    {81, 3, {{1, 37}, {743, 0}, {788, 0}, {45, 3}}},
    {81, 3, {{1, 40}, {655, 0}, {715, 0}, {788, 0}}},
    {81, 2, {{1, 38}, {743, 0}, {788, 0}, {0, 0}}},
    {81, 1, {{1, 18}, {146, 0}, {743, 0}, {45, 1}}},
    {81, 1, {{4, 24}, {743, 0}, {715, 0}, {45, 1}}},
    {81, 1, {{4, 23}, {743, 0}, {43, 2}, {788, 0}}},
    {81, 1, {{1, 30}, {743, 0}, {788, 0}, {0, 0}}},
    {81, 1, {{4, 30}, {743, 0}, {788, 0}, {0, 0}}},
    {81, 1, {{4, 31}, {45, 2}, {743, 0}, {788, 0}}},
    {81, 1, {{1, 38}, {743, 0}, {715, 0}, {0, 0}}},
    {81, 1, {{4, 38}, {743, 0}, {715, 0}, {0, 0}}},
    {85, 6, {{3, 37}, {152, 0}, {0, 0}, {0, 0}}},
    {85, 4, {{7, 37}, {0, 0}, {0, 0}, {0, 0}}},
    {85, 4, {{7, 37}, {152, 0}, {0, 0}, {0, 0}}},
    {85, 2, {{7, 40}, {48, 5}, {643, 0}, {151, 0}}},
    {85, 1, {{7, 18}, {0, 0}, {0, 0}, {0, 0}}},
    {85, 1, {{7, 23}, {44, 2}, {0, 0}, {0, 0}}},
    {85, 1, {{7, 30}, {452, 0}, {0, 0}, {0, 0}}},
    {85, 1, {{3, 30}, {452, 0}, {0, 0}, {0, 0}}},
    {85, 1, {{3, 37}, {0, 0}, {0, 0}, {0, 0}}},
    {85, 1, {{7, 40}, {48, 5}, {0, 0}, {0, 0}}},
    {85, 1, {{7, 40}, {0, 0}, {0, 0}, {0, 0}}},
    {86, 6, {{3, 40}, {81, 0}, {338, 0}, {583, 0}}},
    {86, 4, {{3, 31}, {720, 0}, {81, 0}, {788, 0}}},
    {86, 4, {{3, 37}, {80, 0}, {43, 3}, {788, 3}}},
    {86, 4, {{3, 37}, {722, 0}, {81, 0}, {788, 0}}},
    {86, 4, {{3, 31}, {722, 0}, {338, 0}, {81, 0}}},
    {86, 2, {{3, 23}, {81, 0}, {338, 0}, {788, 0}}},
    {86, 2, {{3, 37}, {722, 0}, {583, 0}, {81, 0}}},
    {86, 2, {{3, 38}, {722, 0}, {338, 0}, {81, 0}}},
    {86, 1, {{3, 18}, {719, 0}, {45, 1}, {0, 0}}},
    {86, 1, {{3, 18}, {80, 0}, {719, 0}, {45, 1}}},
    {86, 1, {{3, 31}, {721, 0}, {81, 0}, {788, 0}}},
    {86, 1, {{3, 37}, {583, 0}, {81, 0}, {45, 3}}},
    {135, 38, {{3, 38}, {81, 0}, {788, 0}, {0, 0}}},
    {135, 3, {{3, 36}, {563, 0}, {747, 0}, {81, 0}}},
    {135, 3, {{5, 40}, {748, 0}, {81, 0}, {788, 5}}},
    {135, 2, {{3, 38}, {563, 0}, {747, 0}, {81, 0}}},
    {135, 2, {{8, 0}, {81, 0}, {506, 0}, {788, 0}}},
    {135, 1, {{3, 40}, {563, 0}, {81, 0}, {788, 0}}},
    {161, 12, {{543, 0}, {391, 0}, {788, 0}, {0, 0}}},
    {161, 6, {{543, 0}, {397, 0}, {485, 0}, {788, 0}}},
    {161, 6, {{543, 0}, {397, 0}, {486, 0}, {788, 0}}},
    {161, 4, {{543, 0}, {348, 0}, {485, 0}, {788, 0}}},
    {161, 2, {{543, 0}, {485, 0}, {391, 0}, {788, 0}}},
    {161, 2, {{543, 0}, {486, 0}, {391, 0}, {788, 0}}},
};

/* Element spread per class, from Reborn's own enemies (every unit file except
 * the 22 random rosters, stock data): generic soldiers (unit name 0) when a
 * class has at least 10, else every enemy of that class. Counts for Air,
 * Earth, Lightning, Water, Fire, Ice, Light, Dark (+0x98 values 1-8). */
static const struct { uint8_t job; uint16_t count[8]; } re_element_spread[] = {
    {1, {81, 72, 49, 38, 36, 81, 0, 8}},
    {2, {210, 146, 68, 89, 86, 194, 0, 16}},
    {3, {162, 107, 46, 55, 37, 107, 0, 16}},
    {4, {0, 1, 0, 0, 0, 0, 265, 0}},
    {5, {54, 47, 23, 23, 42, 33, 0, 0}},
    {6, {30, 46, 26, 40, 31, 50, 0, 11}},
    {7, {40, 84, 22, 34, 23, 49, 0, 9}},
    {8, {41, 45, 23, 34, 35, 40, 0, 0}},
    {9, {13, 24, 6, 8, 10, 10, 0, 0}},
    {10, {18, 23, 11, 14, 11, 5, 0, 0}},
    {11, {29, 34, 19, 23, 23, 5, 0, 0}},
    {12, {61, 66, 36, 32, 10, 44, 0, 0}},
    {13, {0, 3, 6, 1, 6, 16, 0, 0}},
    {14, {36, 15, 10, 23, 13, 26, 0, 0}},
    {15, {43, 64, 14, 32, 14, 61, 0, 9}},
    {16, {0, 0, 0, 0, 0, 0, 0, 18}},
    {17, {0, 0, 0, 0, 0, 1, 0, 15}},
    {18, {0, 0, 0, 0, 0, 0, 2, 0}},
    {19, {14, 34, 6, 29, 12, 32, 0, 0}},
    {20, {13, 38, 11, 40, 11, 47, 0, 0}},
    {21, {21, 23, 0, 26, 12, 26, 0, 0}},
    {22, {46, 45, 26, 23, 6, 34, 0, 0}},
    {27, {62, 0, 0, 0, 0, 0, 0, 0}},
    {28, {0, 65, 0, 2, 0, 0, 0, 0}},
    {29, {0, 1, 62, 0, 0, 0, 0, 0}},
    {30, {0, 0, 0, 77, 0, 0, 0, 0}},
    {31, {0, 0, 0, 0, 75, 0, 0, 0}},
    {32, {0, 0, 0, 0, 0, 53, 0, 0}},
    {33, {0, 0, 0, 0, 0, 0, 16, 0}},
    {34, {0, 0, 0, 0, 0, 0, 0, 38}},
    {35, {5, 12, 11, 8, 4, 12, 0, 0}},
    {36, {23, 5, 9, 4, 10, 9, 0, 0}},
    {37, {10, 11, 5, 5, 5, 5, 0, 0}},
    {38, {8, 11, 10, 6, 11, 7, 0, 0}},
    {39, {11, 9, 5, 8, 2, 6, 0, 0}},
    {40, {113, 1, 0, 0, 1, 0, 0, 1}},
    {41, {16, 7, 11, 13, 16, 12, 0, 1}},
    {42, {0, 0, 0, 109, 0, 3, 0, 0}},
    {43, {8, 9, 11, 9, 20, 3, 0, 0}},
    {56, {0, 0, 1, 0, 0, 0, 0, 0}},
    {57, {0, 0, 0, 0, 1, 0, 0, 0}},
    {58, {1, 0, 0, 0, 0, 0, 0, 0}},
    {59, {0, 1, 0, 0, 0, 1, 0, 0}},
    {61, {0, 0, 0, 1, 0, 0, 0, 0}},
    {64, {0, 0, 0, 0, 0, 4, 0, 0}},
    {65, {0, 0, 0, 0, 1, 0, 0, 0}},
    {66, {2, 0, 0, 0, 0, 0, 0, 0}},
    {67, {0, 3, 0, 0, 0, 0, 0, 0}},
    {68, {0, 0, 0, 3, 0, 0, 0, 0}},
    {69, {0, 0, 0, 0, 0, 0, 0, 4}},
    {71, {0, 0, 2, 0, 0, 0, 0, 0}},
    {72, {0, 0, 0, 0, 0, 0, 2, 0}},
    {73, {0, 0, 0, 0, 0, 0, 1, 0}},
    {75, {0, 0, 0, 0, 0, 0, 0, 3}},
    {76, {0, 0, 0, 0, 0, 0, 0, 1}},
    {77, {0, 0, 0, 0, 0, 0, 0, 1}},
    {78, {0, 0, 0, 0, 0, 0, 0, 1}},
    {81, {6, 2, 3, 5, 2, 4, 0, 0}},
    {82, {17, 17, 3, 9, 3, 4, 0, 0}},
    {83, {9, 5, 4, 4, 3, 6, 0, 0}},
    {84, {0, 0, 0, 0, 0, 0, 39, 0}},
    {85, {5, 3, 1, 5, 3, 6, 0, 0}},
    {86, {12, 12, 3, 4, 4, 6, 0, 0}},
    {87, {4, 7, 3, 4, 4, 5, 0, 0}},
    {88, {2, 4, 0, 2, 1, 0, 0, 0}},
    {89, {0, 5, 0, 2, 3, 4, 0, 0}},
    {90, {2, 1, 0, 7, 1, 3, 0, 0}},
    {91, {1, 8, 3, 2, 1, 1, 0, 0}},
    {92, {1, 4, 0, 4, 0, 0, 0, 0}},
    {93, {2, 10, 2, 4, 0, 3, 0, 0}},
    {94, {5, 3, 2, 2, 2, 0, 0, 0}},
    {95, {4, 5, 5, 1, 1, 1, 0, 0}},
    {96, {0, 0, 0, 0, 0, 0, 0, 4}},
    {97, {0, 1, 2, 1, 0, 1, 2, 0}},
    {102, {0, 0, 0, 0, 0, 0, 0, 1}},
    {103, {0, 0, 0, 0, 0, 0, 0, 1}},
    {111, {5, 10, 1, 7, 2, 12, 0, 0}},
    {112, {18, 6, 0, 3, 9, 14, 0, 0}},
    {113, {12, 10, 1, 6, 4, 4, 0, 0}},
    {114, {0, 0, 0, 0, 0, 0, 40, 0}},
    {115, {9, 6, 2, 5, 3, 7, 0, 0}},
    {116, {2, 12, 2, 9, 1, 9, 0, 0}},
    {117, {11, 11, 5, 8, 1, 6, 0, 0}},
    {118, {9, 9, 1, 5, 10, 6, 0, 0}},
    {119, {2, 7, 2, 2, 1, 3, 0, 0}},
    {120, {5, 9, 4, 3, 1, 11, 0, 0}},
    {121, {28, 14, 3, 6, 2, 15, 0, 0}},
    {122, {22, 6, 4, 3, 6, 1, 0, 0}},
    {123, {10, 7, 0, 3, 3, 7, 0, 0}},
    {124, {15, 5, 1, 2, 1, 0, 0, 0}},
    {125, {7, 13, 0, 1, 0, 3, 0, 0}},
    {126, {0, 0, 0, 0, 0, 0, 0, 31}},
    {129, {1, 2, 1, 2, 0, 1, 0, 0}},
    {130, {0, 0, 0, 0, 0, 0, 0, 11}},
    {131, {0, 0, 0, 0, 0, 0, 59, 0}},
    {132, {12, 12, 6, 7, 7, 9, 0, 0}},
    {133, {11, 25, 5, 15, 3, 20, 0, 0}},
    {134, {10, 17, 5, 5, 4, 24, 0, 0}},
    {135, {15, 9, 4, 8, 4, 9, 0, 0}},
    {136, {12, 29, 4, 11, 5, 34, 0, 0}},
    {137, {25, 23, 0, 5, 1, 46, 0, 0}},
    {138, {21, 16, 4, 0, 3, 28, 0, 0}},
    {139, {25, 8, 13, 4, 5, 12, 0, 0}},
    {140, {9, 14, 2, 5, 4, 3, 0, 0}},
    {151, {0, 0, 0, 0, 0, 0, 15, 0}},
    {152, {4, 0, 4, 0, 0, 0, 0, 34}},
    {153, {1, 2, 1, 18, 0, 21, 0, 0}},
    {154, {3, 1, 2, 2, 0, 3, 0, 0}},
    {155, {2, 1, 2, 1, 2, 0, 0, 0}},
    {156, {4, 22, 1, 8, 2, 16, 0, 0}},
    {157, {59, 0, 2, 0, 1, 0, 0, 0}},
    {158, {0, 0, 0, 0, 14, 0, 0, 0}},
    {159, {2, 0, 1, 1, 10, 1, 0, 0}},
    {160, {14, 12, 9, 7, 6, 7, 0, 0}},
    {161, {0, 0, 0, 41, 0, 1, 0, 0}},
    {162, {0, 1, 0, 31, 0, 1, 0, 0}},
    {163, {6, 6, 4, 7, 9, 3, 0, 0}},
    {164, {1, 3, 0, 0, 6, 1, 0, 0}},
    {165, {0, 0, 0, 0, 0, 2, 0, 0}},
    {166, {0, 0, 0, 0, 1, 0, 0, 0}},
    {167, {2, 0, 0, 0, 0, 0, 0, 0}},
    {168, {0, 2, 0, 0, 0, 0, 0, 0}},
    {169, {0, 0, 0, 2, 0, 0, 0, 0}},
    {170, {0, 0, 0, 0, 0, 0, 0, 2}},
    {172, {0, 0, 2, 0, 0, 0, 0, 0}},
    {173, {0, 0, 0, 0, 0, 0, 1, 0}},
    {174, {0, 0, 0, 0, 4, 0, 0, 0}},
    {175, {4, 0, 0, 0, 0, 0, 0, 0}},
    {234, {0, 0, 0, 0, 0, 1, 0, 0}},
    {235, {0, 0, 0, 0, 1, 0, 0, 0}},
    {236, {0, 1, 0, 0, 0, 0, 0, 0}},
    {237, {0, 0, 0, 1, 0, 0, 0, 0}},
    {238, {0, 0, 0, 0, 0, 1, 0, 0}},
    {239, {0, 0, 1, 0, 0, 0, 0, 0}},
    {240, {0, 0, 1, 0, 0, 0, 0, 0}},
    {241, {0, 0, 0, 0, 0, 0, 0, 1}},
    {242, {0, 0, 0, 0, 1, 0, 0, 0}},
    {243, {0, 0, 0, 0, 0, 0, 0, 1}},
    {244, {0, 0, 0, 0, 0, 0, 0, 1}},
    {245, {0, 0, 0, 0, 0, 0, 1, 0}},
    {246, {0, 0, 0, 0, 0, 0, 1, 0}},
    {247, {0, 0, 0, 0, 0, 0, 0, 1}},
    {248, {0, 0, 0, 0, 0, 0, 0, 1}},
    {249, {2, 0, 0, 0, 0, 0, 0, 0}},
    {250, {0, 2, 0, 0, 0, 0, 0, 0}},
    {251, {0, 0, 2, 0, 0, 0, 0, 0}},
    {252, {0, 0, 0, 2, 0, 0, 0, 0}},
    {253, {0, 0, 0, 0, 2, 0, 0, 0}},
    {254, {0, 0, 0, 0, 0, 2, 0, 0}},
};
/* Classes not in the table: every generic enemy. */
static const uint16_t re_element_overall[8] = {1630, 1462, 651, 1101, 720, 1352, 436, 222};

/* Character +0x4D element (1-8) for an enemy of class job, weighted by
 * re_element_spread; classes not listed use every generic enemy. */
static unsigned re_pick_element(unsigned job) {
    const uint16_t *count = re_element_overall;
    for (unsigned i = 0; i < sizeof re_element_spread / sizeof re_element_spread[0]; ++i)
        if (re_element_spread[i].job == job) {
            count = re_element_spread[i].count;
            break;
        }
    unsigned total = 0;
    for (unsigned e = 0; e < 8; ++e)
        total += count[e];
    if (!total) {
        count = re_element_overall;
        for (unsigned e = 0; e < 8; ++e)
            total += count[e];
    }
    unsigned roll = re_next() % total, element = 0;
    while (roll >= count[element]) {
        roll -= count[element];
        ++element;
    }
    return element + 1;
}

typedef void (*ReLoadSkills)(uint8_t *, const uint8_t *, int);

static void re_load_skills(uint8_t *skills, const uint8_t *entry, int level) {
    ((ReLoadSkills)re_skill_previous)(skills, entry, level);
    uint8_t *character = skills - 0xbe;
    if (re_u16(mm_base + RE_MODE) != 1 || character[0x50] != 2)
        return;
    const int no_element = re_enemy_elements && !character[0x4d];
    const int no_skills = re_enemy_skills && !re_u16(skills + 2);
    if (!no_element && !no_skills)
        return;
    if (!re_random_stage(re_u16(mm_base + RE_STAGE_WORD))) {
        static volatile LONG noted;
        if (InterlockedIncrement(&noted) == 1) {
            char line[120];
            snprintf(line, sizeof line, "Random encounters: enemy skills and elements skipped, current stage word %u.\r\n",
                     re_u16(mm_base + RE_STAGE_WORD));
            re_log(line);
        }
        return;
    }
    if (no_element) {
        const unsigned element = re_pick_element(character[0x49]);
        character[0x4d] = (uint8_t)element;
        static volatile LONG elements_logged;
        if (InterlockedIncrement(&elements_logged) <= 200) {
            char line[120];
            snprintf(line, sizeof line, "Random encounters: stage %u enemy class %u got element %u.\r\n",
                     re_u16(mm_base + RE_STAGE_WORD), character[0x49], element);
            re_log(line);
        }
    }
    if (!no_skills)
        return;
    for (unsigned i = 0; i < 4; ++i)
        if (re_u16(entry + 0x22 + i * 4))
            return;
    unsigned job = character[0x49], first = 0, count = 0, total = 0;
    for (int pass = 0; pass < 2 && !count; ++pass) {
        if (pass)
            job = entry[6];
        for (unsigned i = 0; i < sizeof re_skill_sets / sizeof re_skill_sets[0]; ++i)
            if (re_skill_sets[i].job == job) {
                if (!count)
                    first = i;
                ++count;
                total += re_skill_sets[i].weight;
            }
    }
    if (!count || !total)
        return;
    unsigned roll = re_next() % total, pick = first;
    while (roll >= re_skill_sets[pick].weight) {
        roll -= re_skill_sets[pick].weight;
        ++pick;
    }
    /* The native copy's record: id u16, rank (capped by level), 0, 0, 0. */
    for (unsigned k = 0; k < 4; ++k) {
        const uint16_t id = re_skill_sets[pick].skill[k][0];
        unsigned rank = re_skill_sets[pick].skill[k][1];
        if (!id)
            break;
        if (level > 0 && rank > (unsigned)level)
            rank = (unsigned)level;
        uint8_t *record = skills + 2 + k * 6;
        memcpy(record, &id, 2);
        record[2] = (uint8_t)rank;
        record[3] = 0;
    }
    static volatile LONG logged;
    if (InterlockedIncrement(&logged) <= 200) {
        char line[200];
        snprintf(line, sizeof line,
                 "Random encounters: stage %u enemy class %u got skills %u/%u/%u/%u (set %u of %u, level cap %d).\r\n",
                 re_u16(mm_base + RE_STAGE_WORD), job, re_skill_sets[pick].skill[0][0], re_skill_sets[pick].skill[1][0],
                 re_skill_sets[pick].skill[2][0], re_skill_sets[pick].skill[3][0], pick - first + 1, count, level);
        re_log(line);
    }
}

/* Wrap the roster skill copy once, at the first random battle, so the call
 * there (native or another module's hook) is already final. */
static void re_hook_skills(void) {
    static int done;
    if ((!re_enemy_skills && !re_enemy_elements) || !re_skill_relay || done)
        return;
    done = 1;
    uint8_t *site = mm_base + RE_SKILL_SITE;
    int32_t relative;
    memcpy(&relative, site + 1, sizeof relative);
    uint8_t *target = site + 5 + relative;
    if (site[0] != 0xe8 || !mm_readable(target, 16)) {
        re_log("Random encounters: the roster skill copy call differs; enemy skills and elements off.\r\n");
        return;
    }
    re_skill_previous = target;
    uint8_t patch[5] = {0xe8};
    const int32_t to_relay = (int32_t)((intptr_t)re_skill_relay - (intptr_t)(site + 5));
    memcpy(patch + 1, &to_relay, sizeof to_relay);
    char line[160];
    if (mm_write(site, patch, sizeof patch))
        snprintf(line, sizeof line, "Random encounters: enemy skill hook installed (wrapping %s).\r\n",
                 target == mm_base + 0x448cc0 ? "the native copy" : "another module's hook");
    else
        snprintf(line, sizeof line, "Random encounters: enemy skill hook could not be written.\r\n");
    re_log(line);
}

/* IgnoreWeather: condition 0x46 handler that always passes (as 0x46F060,
 * with result 1). */
static int re_weather_pass(uint8_t *state, const uint8_t *args, unsigned size) {
    (void)args;
    (void)size;
    const uint32_t pass = 1;
    memcpy(state + 0x1c, &pass, sizeof pass);
    return 2;
}

/* The party's planned route (Steam 1.0.8). Mover [0xECE930] + 0x4748 is the
 * party (0x317E50 reads its current node +0x333C, as 0x48C817 does to find
 * the arrival place). 0x439370 plans the move; the chosen route is at
 * +0x3310: +4 node count, +8 the nodes in order (0x439F7F steps through them;
 * the last is where the player clicked). */
enum { RE_MOVER = 0xece930 };
static int re_route(unsigned *node, unsigned *last, unsigned *step, unsigned *count) {
    const uint8_t *mover, *party, *route;
    memcpy(&mover, mm_base + RE_MOVER, sizeof mover);
    if (!mover || !mm_readable(mover + 0x4748, sizeof party))
        return 0;
    memcpy(&party, mover + 0x4748, sizeof party);
    if (!party || !mm_readable(party + 0x3310, 0x40))
        return 0;
    memcpy(&route, party + 0x3310, sizeof route);
    *node = re_u32(party + 0x333c);
    *step = party[0x3340];
    if (!route || !mm_readable(route, 8))
        return 0;
    const unsigned n = re_u32(route + 4);
    if (!n || n > 100 || !mm_readable(route + 8, n * 4))
        return 0;
    *count = n;
    *last = re_u32(route + 8 + (n - 1) * 4);
    return 1;
}

static int re_step(void *world, void *record, unsigned arriving) {
    arriving &= 0xff;
    if (!arriving) {
        /* Departure: the place byte still holds where the party stands. */
        re_from = mm_base[RE_PLACE];
        return ((ReStep)(mm_base + RE_STEP))(world, record, arriving);
    }
    const int result = ((ReStep)(mm_base + RE_STEP))(world, record, arriving);
    const uint8_t *place = NULL;
    if (record && mm_readable(record, sizeof place))
        memcpy(&place, record, sizeof place);
    if (result || !place || !mm_readable(place, 16) || !mm_base[RE_GATE])
        return result;
    const unsigned id = place[2];
    if (id >= RE_PLACES || !re_places[id])
        return result;
    char line[200];
    if (re_smart) {
        unsigned node = 0, last = 0, step = 0, count = 0;
        const int known = re_route(&node, &last, &step, &count);
        snprintf(line, sizeof line,
                 "Random encounters: place %u from %u, route node %u, step %u of %u, last stop %u: %s.\r\n",
                 id, re_from, node, step, count, last,
                 !known ? "route not readable, rolling as usual" : node == last ? "last stop, rolling" :
                 "passing through (Smart Encounters)");
        re_log(line);
        if (known && node != last)
            return result;
    }
    const unsigned flag = RE_FLAG_BASE + id, done = RE_DONE_BASE + id;
    if (!re_flag_defined(flag)) {
        snprintf(line, sizeof line, "Random encounters: place %u, flag %u is not a 1-bit flag.\r\n", id, flag);
        re_log(line);
        return result;
    }
    unsigned open = re_get(flag) != 0;
    if (!open && re_repair && re_flag_defined(done) && re_get(done)) {
        re_set(flag, 1);
        open = 1;
        snprintf(line, sizeof line,
                 "Random encounters: place %u, flag %u was off with completion flag %u on; turned it back on.\r\n",
                 id, flag, done);
        re_log(line);
    }
    if (!open && !re_from_start) {
        snprintf(line, sizeof line, "Random encounters: place %u from %u, not opened by the story yet (flag %u off).\r\n",
                 id, re_from, flag);
        re_log(line);
        return result;
    }
    if (re_psp_battles)
        re_restore_rows();
    uint8_t *state = mm_base + RE_BANK_STATE;
    const uint16_t zero = 0;
    memcpy(state + 0xa0, &zero, 2);
    /* Only FromStart reaches here with the flag off. Raise it for the bank
     * check and put the old value back; the story's value is never lowered. */
    if (!open)
        re_set(flag, 1);
    void *weather_handler = NULL;
    if (re_ignore_weather) {
        void *pass = (void *)re_weather_pass;
        memcpy(&weather_handler, mm_base + RE_WEATHER_SLOT, sizeof weather_handler);
        mm_write(mm_base + RE_WEATHER_SLOT, &pass, sizeof pass);
    }
    const int passing = ((ReTasks)(mm_base + RE_TASKS))(state, 3, -1);
    if (weather_handler)
        mm_write(mm_base + RE_WEATHER_SLOT, &weather_handler, sizeof weather_handler);
    if (!open)
        re_set(flag, 0);
    /* The PSP rolls the first passing rule only. Rules whose stage has no
     * battle data (the four empty stages with PspBattles=0) are skipped. */
    unsigned task = 0;
    uint8_t *row = NULL, *stage = NULL;
    for (int i = 0; i < passing && i < 32 && !stage; ++i) {
        task = re_u16(state + 0x60 + i * 2);
        row = re_task_row(task);
        stage = row ? re_stage(re_u16(row + 0x10)) : NULL;
    }
    if (!stage) {
        snprintf(line, sizeof line, "Random encounters: place %u from %u, %d bank rules passed, no stage to start.\r\n",
                 id, re_from, passing);
        re_log(line);
        return result;
    }
    const unsigned stage_id = re_u16(row + 0x10);
    unsigned chance = re_chance;
    if (re_psp_chance)
        chance = row[0x13] ? row[0x13] : task < sizeof re_psp_chances ? re_psp_chances[task] : 0;
    const unsigned roll = re_next() % 101;
    if (!chance || roll > chance || re_log_only) {
        snprintf(line, sizeof line, "Random encounters: place %u from %u, weather %u, stage %u (task %u), roll %u/%u, %s.\r\n",
                 id, re_from, mm_base[RE_WEATHER], stage_id, task, roll, chance,
                 !chance || roll > chance ? "no encounter" : "log only");
        re_log(line);
        return result;
    }
    unsigned side = 0;
    re_hook_skills();
    re_start(row, stage, place, &side);
    snprintf(line, sizeof line,
             "Random encounters: place %u from %u, weather %u, roll %u/%u, started stage %u (task %u, side %u).\r\n",
             id, re_from, mm_base[RE_WEATHER], roll, chance, stage_id, task, side);
    re_log(line);
    /* 4, not 3. The caller turns 3 into world-map state 4, which only
     * advances the event system: a story battle on arrival is started
     * by its scene script, and random-battle mode skips the scene
     * (0x2D1DC0), so test 1 crashed there. 4 gives state 10, the
     * state the training menu sets before it starts bank D; it starts
     * the stage directly (0x3E62D7 -> 0x378400). */
    return 4;
}

/* Test builds only (CrashLog=1): log the first faults with the exe-relative
 * address and the exe return addresses found on the stack. Logging only;
 * the exception continues to the game's own handling. */
static volatile LONG re_faults;
static uintptr_t re_loader_base;
static LONG CALLBACK re_fault(EXCEPTION_POINTERS *info) {
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    if ((code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION &&
         code != EXCEPTION_PRIV_INSTRUCTION && code != EXCEPTION_INT_DIVIDE_BY_ZERO &&
         code != EXCEPTION_STACK_OVERFLOW) || InterlockedIncrement(&re_faults) > 3)
        return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t at = (uintptr_t)info->ExceptionRecord->ExceptionAddress, exe = (uintptr_t)mm_base;
    const CONTEXT *c = info->ContextRecord;
    char line[512];
    int n = snprintf(line, sizeof line,
                     "Random encounters crash log: code %#lx at %s%#llx, data %#llx, rax %#llx rbx %#llx rcx %#llx rdx %#llx, stack",
                     (unsigned long)code,
                     at - exe < 0x2000000 ? "exe+" : at - re_loader_base < 0x200000 ? "loader+" : "",
                     (unsigned long long)(at - exe < 0x2000000 ? at - exe : at - re_loader_base < 0x200000 ? at - re_loader_base : at),
                     (unsigned long long)(info->ExceptionRecord->NumberParameters > 1 ? info->ExceptionRecord->ExceptionInformation[1] : 0),
                     (unsigned long long)c->Rax, (unsigned long long)c->Rbx, (unsigned long long)c->Rcx, (unsigned long long)c->Rdx);
    const uintptr_t *stack = (const uintptr_t *)c->Rsp;
    unsigned found = 0;
    for (unsigned i = 0; i < 96 && found < 10 && n > 0 && n < (int)sizeof line - 24; ++i) {
        if (!mm_readable(stack + i, sizeof *stack))
            break;
        const uintptr_t value = stack[i];
        if (value - exe >= 0x1000 && value - exe < 0x700000) {
            n += snprintf(line + n, sizeof line - n, " %#llx", (unsigned long long)(value - exe));
            ++found;
        }
    }
    if (n > 0 && n < (int)sizeof line - 3)
        memcpy(line + n, ".\r\n", 4);
    mm_log(line);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void mm_install_random_encounters(const wchar_t *config) {
    /* Rush checks this setting even when PSP Random Battles is off. */
    re_cards_off = GetPrivateProfileIntW(L"BuffCardSpawns", L"Disabled", 0, config) != 0;
    if (!GetPrivateProfileIntW(L"RandomEncounters", L"Enabled", 0, config))
        return;
    re_chance = GetPrivateProfileIntW(L"RandomEncounters", L"Chance", 25, config);
    re_psp_chance = GetPrivateProfileIntW(L"RandomEncounters", L"PspChance", 1, config) != 0;
    re_psp_battles = GetPrivateProfileIntW(L"RandomEncounters", L"PspBattles", 1, config) != 0;
    re_enemy_skills = GetPrivateProfileIntW(L"RandomEncounters", L"EnemySkills", 1, config) != 0;
    re_enemy_elements = GetPrivateProfileIntW(L"RandomEncounters", L"EnemyElements", 1, config) != 0;
    re_bonus = GetPrivateProfileIntW(L"RandomEncounters", L"BonusObjectives", 1, config) != 0;
    re_bonus_condition = GetPrivateProfileIntW(L"RandomEncounters", L"BonusCondition", 2, config);
    re_bonus_reward = GetPrivateProfileIntW(L"RandomEncounters", L"BonusReward", 80, config);
    re_fallback_condition = GetPrivateProfileIntW(L"RandomEncounters", L"FallbackCondition", 3, config);
    re_fallback_reward = GetPrivateProfileIntW(L"RandomEncounters", L"FallbackReward", 80, config);
    re_bonus_configure(config);
    re_smart = GetPrivateProfileIntW(L"RandomEncounters", L"SmartEncounters", 0, config) != 0;
    re_ignore_weather = GetPrivateProfileIntW(L"RandomEncounters", L"IgnoreWeather", 0, config) != 0;
    re_log_only = GetPrivateProfileIntW(L"RandomEncounters", L"LogOnly", 0, config) != 0;
    re_party_level = GetPrivateProfileIntW(L"RandomEncounters", L"PartyLevel", 1, config) != 0;
    /* GetPrivateProfileInt returns 0 for negative values. */
    wchar_t bonus[8] = {0};
    GetPrivateProfileStringW(L"RandomEncounters", L"LevelBonus", L"0", bonus, 8, config);
    const int negative = bonus[0] == L'-';
    re_level_bonus = 0;
    for (const wchar_t *c = bonus + negative; *c >= L'0' && *c <= L'9' && re_level_bonus < 100; ++c)
        re_level_bonus = re_level_bonus * 10 + (*c - L'0');
    if (negative)
        re_level_bonus = -re_level_bonus;
    re_approach = GetPrivateProfileIntW(L"RandomEncounters", L"ApproachSide", 0, config) != 0;
    re_from_start = GetPrivateProfileIntW(L"RandomEncounters", L"FromStart", 0, config) != 0;
    re_repair = GetPrivateProfileIntW(L"RandomEncounters", L"RepairFlags", 1, config) != 0;
    re_retreat = GetPrivateProfileIntW(L"RandomEncounters", L"Retreat", 1, config) != 0;
    wchar_t text[RE_PLACES + 1] = {0};
    GetPrivateProfileStringW(L"RandomEncounters", L"Places", L"", text, RE_PLACES + 1, config);
    for (unsigned i = 0; i < RE_PLACES && text[i]; ++i)
        re_places[i] = text[i] == L'1';
    wchar_t order[5] = {0};
    GetPrivateProfileStringW(L"RandomEncounters", L"SideOrder", L"0123", order, 5, config);
    for (unsigned k = 0; k < 4; ++k)
        if (order[k] >= L'0' && order[k] <= L'3')
            re_side_order[k] = (uint8_t)(order[k] - L'0');
    if (re_chance > 100 || re_level_bonus < -10 || re_level_bonus > 10) {
        mm_log("Random encounters: invalid Chance or LevelBonus. Disabled.\r\n");
        return;
    }
    static const uint8_t original[5] = {0xe8, 0x11, 0x6b, 0xf5, 0xff};
    uint8_t *site = mm_base + RE_SITE;
    if (memcmp(site, original, sizeof original)) {
        mm_log("Random encounters: native world-map step call differs. Disabled.\r\n");
        return;
    }
    uint8_t *relay = mm_near_page();
    if (!relay) {
        mm_log("Random encounters: could not allocate the step hook.\r\n");
        return;
    }
    mm_abs_jump(relay, (void *)re_step);
    if (re_enemy_skills || re_enemy_elements) {
        re_skill_relay = relay + 16;
        mm_abs_jump(re_skill_relay, (void *)re_load_skills);
    }
    FlushInstructionCache(GetCurrentProcess(), relay, 32);
    if (re_ignore_weather) {
        void *handler;
        memcpy(&handler, mm_base + RE_WEATHER_SLOT, sizeof handler);
        if (handler != (void *)(mm_base + RE_WEATHER_HANDLER)) {
            mm_log("Random encounters: weather condition handler differs; IgnoreWeather off.\r\n");
            re_ignore_weather = 0;
        }
    }
    uint8_t patch[5] = {0xe8};
    const int32_t relative = (int32_t)((intptr_t)relay - (intptr_t)(site + 5));
    memcpy(patch + 1, &relative, sizeof relative);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    re_seed = now.LowPart ^ (uint32_t)now.HighPart;
    if (!re_seed)
        re_seed = 0x9e3779b9u;
    if (!mm_write(site, patch, sizeof patch)) {
        mm_log("Random encounters: step hook could not be installed.\r\n");
        return;
    }
    if (GetPrivateProfileIntW(L"RandomEncounters", L"CrashLog", 0, config)) {
        HMODULE self = NULL;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)(void *)re_fault, &self);
        re_loader_base = (uintptr_t)self;
        AddVectoredExceptionHandler(1, re_fault);
        mm_log("Random encounters: crash log on.\r\n");
    }
    char line[512], chance[32]; /* the longest settings line is about 400 characters */
    char bonus_text[96] = "off";
    if (re_bonus && re_bonus_list.count == 1)
        snprintf(bonus_text, sizeof bonus_text, "condition %u / reward %u%s", re_bonus_list.condition[0],
                 re_bonus_list.reward[0], re_bonus_swapped ? " (buff cards off)" : "");
    else if (re_bonus)
        snprintf(bonus_text, sizeof bonus_text, "%u objectives, %u shown%s", re_bonus_list.count,
                 re_bonus_list.shown, re_bonus_swapped ? " (buff cards off)" : "");
    if (re_psp_chance)
        snprintf(chance, sizeof chance, "PSP per battle");
    else
        snprintf(chance, sizeof chance, "%u of 100 for all", re_chance);
    int length = snprintf(line, sizeof line,
             "Random encounters: PSP battle bank %s; places open %s; flag repair %s; retreat %s; "
             "PSP battles %s; enemy skills %s; enemy elements %s; bonus objectives %s; weather rule %s; chance %s; rolls %s.\r\n",
             re_log_only ? "logging rolls only" : "enabled",
             re_from_start ? "from the start" : "when the story opens them", re_repair ? "on" : "off",
             re_retreat ? "allowed" : "off", re_psp_battles ? "restored" : "off", re_enemy_skills ? "on" : "off",
             re_enemy_elements ? "on" : "off", bonus_text, re_ignore_weather ? "ignored (test)" : "on", chance,
             re_smart ? "at the last stop only (Smart Encounters)" : "at every stop");
    if (length < 0 || length >= (int)sizeof line) /* cut short: still end the line */
        memcpy(line + sizeof line - 6, "...\r\n", 6);
    mm_log(line);
}
