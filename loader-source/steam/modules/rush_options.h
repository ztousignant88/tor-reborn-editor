/* The options of Rush: a page of its own that stands in for the game's Options in the two Rush menus of the title. During
 * a run the game's own are where they always were. They count for every run, casual or iron, but for the last two, and are
 * kept in rush-options.ini beside the game.
 *
 * The story keeps what the project has set: the switches are thrown when the save files change over (rush_name_saves).
 * Throw is the loader's Lift and Throw, AI Plus the core of its AI mod, the repair of the AI's scores for conditions
 * (ai_status.c), and bow shots beyond the usual range down a slope are Hard Mode's (archer_range.c). What skills the enemies have
 * is no option: they learn them (rush_skills.h), their weapon skill goes with their level (rush_dress.h), and they have the
 * finishers that come with it, by the game's own rule (enemy_finishers.c). All of them are put in place whenever Rush is on (mm_for_rush) and rest in the story if the project does not use them.
 * Upgraded Generics lets the upgraded classes into the roll: the dark humans, the upgraded beast people, all large monsters
 * (rush_may_come). "Palace: always a Nightmare" is the first rule of the Palace, one card of each kind in every hand (pd_hand; the user wanted it back as
 * an option on 26 December 2026). Legendary start is Rush's own too: the first roll of a new run comes from the highest tier (rush_begin). So are unlimited
 * battle rolls: other battles as often as one likes (pe_rolls). Both are for casual runs only. Random Music gives every new run a song of its own (ms_begin).
 *
 * Part of rush_mode.h, game thread. The page is drawn by rush_optpage.h. */
#ifndef RUSH_OPTIONS_H
#define RUSH_OPTIONS_H
static struct {
    uint8_t set[OP_SETS];                                    /* what counts */
    int lift, ai, archers;                                   /* the story's own */
    unsigned pages, over;
    int changes;                                             /* upgraded soldiers may change class. Only by hand, UpgradedClassChange=1 in rush-options.ini (rush_marks.h) */
    unsigned act, refused;                                   /* under rush_lock: Back was chosen; something that cannot be changed */
    wchar_t file[MAX_PATH * 4];
} op = {.set = {[OP_RIVALS] = 1, [OP_AI] = 1}, .ai = 256};
static const struct { const wchar_t *key; int usual; } op_ini[OP_SETS] = {      /* the user's choice, 26 December 2026: rivals, often, and AI Plus; the rest is off until the player asks for it */
    {L"Rivals", 1}, {L"RivalsEverywhere", 0}, {L"Throw", 0}, {L"AIPlus", 1}, {L"DownhillArchers", 0}, {L"UpgradedGenerics", 0}, {L"RandomMusic", 0}, {L"PalaceNightmare", 0}, {L"LegendaryStart", 0}, {L"UnlimitedRolls", 0}};
static int op_counts(unsigned row) { return op.set[row] && (!op_casual(row) || rush_saves != 2); }
static int op_endless(void) { return op_counts(OP_ROLLS); }
static int op_mythical(void) { return 0; }
static void rush_sound(unsigned id);
static void rr_follow(void);

/* The story has its own, a run what is set here. */
static void op_apply(void) {
    lift_enabled = rush_saves ? lt_ready && op.set[OP_THROW] : op.lift;
    ais_first_ai = !rush_saves ? op.ai : ais_ready && op.set[OP_AI] ? 0 : 256;
    ais_quiet = rush_saves != 0;
    ar_enabled = rush_saves ? ar_ready && op.set[OP_ARCHERS] : op.archers;
    es_own_fill = rush_saves ? wy_learn : NULL;
    ep_switch(rush_saves != 0, 1, 1);
}
static int op_rivals_ready(void);
static void op_can(uint8_t can[OP_SETS]) {
    const uint8_t is[OP_SETS] = {op_rivals_ready() != 0, op_rivals_ready() != 0, lt_ready != 0, ais_ready != 0, ar_ready != 0, rush_data.n_more > rush_data.n_roll, 1, 1, 1, 1};
    memcpy(can, is, sizeof is);
}
static void op_log(void) {
    static const char *const name[OP_SETS] = {"rivals", "everywhere", "throw", "AI Plus", "downhill archers", "upgraded generics", "random music", "always a Nightmare", "legendary start", "unlimited battle rolls"};
    uint8_t can[OP_SETS];
    op_can(can);
    char line[420];
    unsigned n = 0;
    line[0] = 0;
    for (unsigned i = 0; i < OP_SETS; ++i) n += (unsigned)snprintf(line + n, sizeof line - n, "%s %s %s%s", i ? "," : "", name[i], op.set[i] ? "on" : "off", can[i] ? "" : " (not available)");
    rush_log("Rush: options:%s.", line);
}
/* A battle begins. Whoever has sworn to win over a chasm needs the throw, whatever is set. */
static void op_battle(int chasm) {
    op_apply();
    wy_battle();
    if (!ep_story.ready || !ep_story.skills_known) rush_log("Rush: the enemies cannot learn skills, this part of the loader is not in place.");
    if (chasm && lt_ready && rush_saves) lift_enabled = 1;
    InterlockedExchange(&ais_thinks, 0);
    InterlockedExchange(&ais_mended, 0);
}
static void op_battle_over(void) {
    if (ais_thinks) rush_log("Rush: AI Plus went over %ld decisions and put %ld scores for conditions right.", (long)ais_thinks, (long)ais_mended);
    InterlockedExchange(&ais_thinks, 0);
    op_apply();
}
/* Once, when every module but the rivals is in place (rush_rivals_ready says the rest). */
static void op_ready(const wchar_t *file) {
    op.lift = lift_enabled;
    op.ai = ais_first_ai;
    op.archers = ar_enabled;
    wcsncpy(op.file, file, MAX_PATH * 4 - 1);
    for (unsigned i = 0; i < OP_SETS; ++i) op.set[i] = GetPrivateProfileIntW(L"RushOptions", op_ini[i].key, op_ini[i].usual, op.file) != 0;
    op.changes = GetPrivateProfileIntW(L"RushOptions", L"UpgradedClassChange", 0, op.file) != 0;
    if (op.changes) rush_log("Rush: upgraded soldiers can change class (UpgradedClassChange in rush-options.ini).");
}
static void op_store(unsigned i) {
    if (!op.file[0] || !WritePrivateProfileStringW(L"RushOptions", op_ini[i].key, op.set[i] ? L"1" : L"0", op.file)) rush_log("Rush: the options could not be saved. They count until the game is closed.");
}

/* ---- the page ---- */
static int op_mine(void) { return rush.ui.opt.open && !rush.ui.opt.out; }
/* Nobody comes: then it does not matter how often. And an iron run has neither of the two for casual ones. */
static int op_usable(const RushOptions *o, unsigned row) { return !(o->iron && op_casual(row)) && (row != OP_WHERE || (o->set[OP_RIVALS] && o->can[OP_RIVALS])); }
/* One of the game's own words by its name. */
static void op_word(const char *name, const wchar_t *otherwise, wchar_t *out) {
    void *bank = rv_ptr(mm_base + 0xce4998);
    const char *text = bank ? ((const char *(*)(void *, const char *, unsigned))COOP_ENGINE(0x2b95d0))(bank, name, 0) : NULL;
    out[0] = 0;
    if (text && mm_readable(text, 1) && strcmp(text, name)) rl_plain(out, 24, text);
    if (!out[0]) wcscpy(out, otherwise);
}
static void op_open(int iron) {
    RushOptions o = {.iron = iron != 0};
    memcpy(o.set, op.set, sizeof o.set);
    op_can(o.can);
    op_word("CHOICE_LC_CHOICE_NAME_TCS_OPT0340_01_NAME", L"ON", o.word[OPW_ON]);
    op_word("CHOICE_LC_CHOICE_NAME_TCS_OPT0340_02_NAME", L"OFF", o.word[OPW_OFF]);
    op_word("COMMAND_LC_COMMAND_NAME_CMN_BACK_NAME", L"Back", o.word[OPW_BACK]);
    o.at = rush_ms();
    o.open = ++op.pages;
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.opt = o;
    op.act = op.refused = op.over = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    rush.pad_held = ~0u;
    GetCursorPos(&rush.pointer);
}
/* Under rush_lock. to: 1 the word at the left, 0 the one at the right, -1 the other one. */
static void op_turn(unsigned row, int to) {
    RushOptions *o = &rush.ui.opt;
    if (row >= OP_SETS || !op_usable(o, row)) return;
    if (!o->can[row]) { op.refused = 1; return; }
    o->set[row] = to < 0 ? !o->set[row] : to != 0;
}
static void op_press(unsigned row) { if (row < OP_SETS) op_turn(row, -1); else op.act = OP_BACK; }
/* The press that opened the page can come again as a message of Windows. */
static int op_early(void) { return rush_ms() - rush.ui.opt.at < 180; }
static int op_key(unsigned key, int repeated) {
    RushOptions *o = &rush.ui.opt;
    if (op_early() && (key == VK_LEFT || key == VK_RIGHT || key == VK_RETURN || key == VK_ESCAPE)) return 1;
    if (key == VK_UP || key == VK_DOWN) {
        rush.ui.mouse = 0;
        do o->over = (uint8_t)((o->over + (key == VK_UP ? OP_ROWS - 1 : 1)) % OP_ROWS); while (!op_usable(o, o->over));
    } else if (key == VK_LEFT || key == VK_RIGHT) { rush.ui.mouse = 0; if (!repeated) op_turn(o->over, key == VK_LEFT); }
    else if (key == VK_RETURN) { rush.ui.mouse = 0; if (!repeated) op_press(o->over); }
    else if (key == VK_ESCAPE) { if (!repeated) op.act = OP_BACK; }
    else return key != VK_F3 && key != VK_F4 && key != VK_F5 && key != VK_SHIFT && key != VK_CONTROL && key != VK_MENU;
    return 1;
}
static void op_hover(void) {
    const int row = op_hit(rush.mx, rush.my);
    if (row >= 0 && op_usable(&rush.ui.opt, (unsigned)row)) rush.ui.opt.over = (uint8_t)row;
}
static void op_click(unsigned message) {
    const int row = op_hit(rush.mx, rush.my), side = op_side(rush.mx);
    rush.ui.mouse = 1;
    if (op_early()) return;
    if (message == WM_RBUTTONDOWN) { op.act = OP_BACK; return; }
    if (row < 0) return;
    op_hover();
    if (row < OP_SETS && side >= 0) op_turn((unsigned)row, side); else op_press((unsigned)row);
}
/* Gone at once: another screen comes. */
static void op_shut(void) {
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.opt.open = 0;
    op.act = 0;
    ReleaseSRWLockExclusive(&rush_lock);
}
/* Every frame of the title menu while the page is there. */
static void op_step(void) {
    const uint64_t now = rush_ms();
    AcquireSRWLockExclusive(&rush_lock);
    RushOptions *o = &rush.ui.opt;
    uint8_t set[OP_SETS];
    memcpy(set, o->set, sizeof set);
    const unsigned act = o->out ? 0 : op.act, over = o->over, refused = op.refused;
    op.act = op.refused = 0;
    if (o->out && now - o->out >= OP_CLOSE) o->open = 0;
    else if (act) o->out = now;
    ReleaseSRWLockExclusive(&rush_lock);
    int changed = 0;
    for (unsigned i = 0; i < OP_SETS; ++i) {
        if (set[i] == op.set[i]) continue;
        op.set[i] = set[i];
        op_store(i);
        changed = 1;
    }
    if (changed) {
        op_apply();
        rr_follow();
        op_log();
    }
    if (act) rush_sound(3);
    else if (changed) rush_sound(2);
    else if (refused) rush_sound(3);
    else if (over != op.over) rush_sound(1);
    op.over = over;
}
#endif
