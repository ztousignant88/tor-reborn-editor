/* Quick save out of a battle. The game has it: "Return to Title (Quick Save)" in the menu of a battle writes one save of its own
 * (slot 101), and Continue on the title takes it up again and erases it once it was read. What the game keeps in it are the units and
 * whose turn it is. When it goes on it sets the battle up from the lists on the disc again, and those know nothing of a run: its
 * battle stands in borrowed tables (rush_prepare), the enemies are rolled, and the rule of the Palace lives in the loader only.
 *
 * So a save out of a battle gets a second block of ours behind the one of the Palace: the card, the battle's record as it is now, the
 * enemies' list as it was written, the companions of the rivals, everything the rule has counted, the soldiers it keeps, and those units
 * the game's own history has no room for (battle_capacity). When such a save is read, the same is put in place before the game begins to
 * build: then the battle it finds is the one that was left.
 *
 * Behind the soldiers may stand what the rivals carry (rush_loot.h), with a mark of its own. A save of an older loader has none; then
 * it is made anew.
 *
 * The turn that was saved is chosen once more. It was counted already, so ours stays silent that one time.
 * A save without the block, or of a loader that keeps other things, leads to the main screen as before.
 * Part of rush_mode.h; game thread, only qs_save runs wherever the game writes. */
#ifndef RUSH_QUICK_H
#define RUSH_QUICK_H
enum { QS_LOOT = 0x314c5152, QS_TAG = 0x31535152, QS_FOOT = 0x46535152, QS_VERSION = 1, QS_ROWS = 32, QS_SLOT = 0x65, QS_UNITS = 16 << 10, QS_HISTORY = 0xf2d2a0, QS_RESUMED = 0xd52081 };
typedef struct {
    uint32_t print, seed, dice, won, dare, count, node, units, donors, kept;               /* units, donors, kept: bytes behind this record, in this order */
    RushCard card;
    uint8_t stage[230], loot[24], reward[RUSH_GOALS][12], rows[QS_ROWS][RV_ROW], pairs[QS_ROWS][8];
    __typeof__(pf) pf; __typeof__(ev) ev; __typeof__(pw) pw; __typeof__(dg) dg;
    RvRules rules;                                           /* a challenge sets some of them for its battle */
} QsBattle;
typedef struct { uint32_t place; uint8_t soldier[RUSH_SOLDIER]; } QsSoldier;
static struct {
    unsigned count;                                          /* the enemies' list of the battle that is fought: 0 if it is not ours */
    uint8_t rows[QS_ROWS][RV_ROW], pairs[QS_ROWS][8];
    uint8_t *block; uint32_t bytes;                          /* out of the save that was read last */
    int list, turn, picked;                                  /* once more the same list; the turn that was counted already */
} qs;
static uint32_t qs_print(void) {
    const uint32_t n[] = {QS_VERSION, sizeof(QsBattle), sizeof pf, sizeof ev, sizeof pw, sizeof dg, sizeof(QsSoldier), rush_data.n_rival_donors, RD_DARES, battle_capacity_unit_count()};
    return ir_hash(ir_print(), n, sizeof n);
}
static int qs_pending(void) { return qs.block != NULL; }
static void qs_drop(void) { free(qs.block); qs.block = NULL; qs.bytes = 0; }
static void qs_forget(void) { qs.count = 0; qs.list = qs.turn = qs.picked = 0; }

/* ---- the save ---- */
/* Which node of the game's history the battle stands at: the last one, or the one before the way back that is still open. */
static unsigned qs_node(void) {
    const uint8_t *all = rv_ptr(mm_base + QS_HISTORY), *node = all && mm_readable(all, 0x18) ? rv_ptr(all + 8) : NULL, *record = node && mm_readable(node, 0x38) ? rv_ptr(node + 0x30) : NULL;
    const unsigned at = record && mm_readable(record, 10) ? rv_u16(record + 8) : 0;
    return at <= 50 ? at : 0;
}
static int qs_worth(void) { return rush_saves && rush_run() && rush.phase && !rush.victory && rush_saved.live && qs.count; }
static size_t qs_save(uint8_t *base, size_t length, size_t capacity) {
    static QsBattle b;
    if (!qs_worth() || length < 80 || length > capacity) return length;
    const uint32_t donors = rr.on && rr.donors ? rush_data.n_rival_donors * RV_ROW : 0;
    unsigned kept = 0;
    for (unsigned i = 0; i < RUSH_PLACES && le_keep.on; ++i) kept += le_keep.soldier[i][0] != 0;
    const size_t most = 16 + 4 + sizeof b + QS_UNITS + donors + kept * sizeof(QsSoldier) + 4 + sizeof lb + 4;
    uint8_t *end = base + length - 16, foot[16];
    if (capacity - length < most || rv_u32(end) != 0xffff || rv_u32(end + 8) != 0xdeadbeef) { rush_log("Rush: quick save: there is no room for the battle. It will go on with the main screen."); return length; }
    memset(&b, 0, sizeof b);
    b.print = qs_print();
    b.seed = rush_run()->seed; b.dice = rush.seed; b.won = rush_run()->won;
    b.dare = pf.on ? pf.on->number : 0;
    b.count = qs.count;
    b.card = rush.battle;
    memcpy(b.stage, rush_saved.stage, sizeof b.stage);
    if (rush_saved.loot) memcpy(b.loot, rush_saved.loot, sizeof b.loot);
    for (unsigned k = 0; k < RUSH_GOALS; ++k) memcpy(b.reward[k], rush_saved.reward[k], sizeof b.reward[k]);
    memcpy(b.rows, qs.rows, sizeof b.rows);
    memcpy(b.pairs, qs.pairs, sizeof b.pairs);
    b.pf = pf; b.pf.on = NULL; b.pf.word = NULL;
    b.ev = ev; b.pw = pw; b.dg = dg;
    b.rules = rv_rules;
    memcpy(foot, end, 16);
    uint8_t *to = end + 20 + sizeof b;
    b.node = qs_node();
    b.units = b.node ? battle_capacity_export_units(b.node, to, QS_UNITS) : 0;
    to += b.units;
    b.donors = donors;
    if (donors) memcpy(to, rr.donors, donors);
    to += donors;
    b.kept = kept * sizeof(QsSoldier);
    for (uint32_t i = 0; i < RUSH_PLACES && le_keep.on; ++i) if (le_keep.soldier[i][0]) { memcpy(to, &i, 4); memcpy(to + 4, le_keep.soldier[i], RUSH_SOLDIER); to += sizeof(QsSoldier); }
    if (rr.on && lb.made) { const uint32_t mark = QS_LOOT; memcpy(to, &mark, 4); memcpy(to + 4, &lb, sizeof lb); to += 4 + sizeof lb; }
    while ((to - end) & 3) *to++ = 0;
    memcpy(end + 20, &b, sizeof b);
    const uint32_t bytes = (uint32_t)(to - end - 16), head[4] = {QS_TAG, bytes + 4, QS_FOOT, 0}, sum = rv_sum(end + 20, bytes - 4);
    memcpy(end, head, 16);
    memcpy(end + 16, &sum, 4);
    memcpy(to, head + 2, 4);
    memcpy(to + 4, foot, 16);
    rush_log("Rush: quick save: the battle is in it (%u enemies, turn %u of the history, challenge %u, %u bytes).", b.count, b.node, b.dare, bytes);
    return (size_t)(to + 20 - base);
}
static size_t qs_append(uint8_t *base, size_t length, size_t capacity, int suspended) {
    length = pd_save(base, length, capacity);
    return suspended ? qs_save(base, length, capacity) : length;
}
/* A save is read: is a battle of ours in it? */
static void qs_load(const uint8_t *data, size_t size) {
    qs_drop();
    if (!rush_saves || !data || size < 80) return;
    for (size_t at = 64; at + 16 <= size;) {
        const uint32_t tag = rv_u32(data + at), bytes = rv_u32(data + at + 4);
        if (tag == 0xffff || bytes < 4 || bytes > size - at - 16) return;
        if (tag == QS_TAG) {
            const uint8_t *in = data + at + 16;
            if (bytes < 8 + sizeof(QsBattle) || rv_u32(in) != rv_sum(in + 4, bytes - 8)) { rush_log("Rush: the battle in this save is damaged."); return; }
            qs.block = malloc(bytes - 8);
            if (!qs.block) return;
            qs.bytes = bytes - 8;
            memcpy(qs.block, in + 4, qs.bytes);
            return;
        }
        at = (at + 16 + bytes + 3) & ~(size_t)3;
    }
}

/* ---- the battle again ---- */
static int qs_fits(const QsBattle *b) {
    const RushRecord *run = rush_run();
    return b->print == qs_print() && b->seed == run->seed && b->won == run->won && ir_sound(&b->card) && b->count && b->count <= QS_ROWS && b->units <= QS_UNITS && b->kept <= RUSH_PLACES * sizeof(QsSoldier) &&
           b->kept % sizeof(QsSoldier) == 0 && (!b->donors || b->donors == rush_data.n_rival_donors * RV_ROW) && (size_t)b->units + b->donors + b->kept <= qs.bytes - sizeof *b && (!b->dare || rush_dare(b->dare));
}
/* A save out of a battle has been read, and the game asks which scene comes next. 1: the battle is in place again. */
static int qs_resume(void) {
    static QsBattle b;
    RushRecord *run = rush_run();
    if (!run || !qs.block || re_u16(mm_base + RUSH_STAGE_NOW) != RUSH_STAGE) { qs_drop(); return 0; }
    memcpy(&b, qs.block, sizeof b);
    if (!qs_fits(&b)) { rush_log("Rush: the battle in this save was written by another version."); qs_drop(); return 0; }
    run->fight = 0;                                          /* it was not left, it goes on */
    rush_sync(run);
    run->fight = 1;
    rush.battle = b.card;
    const PdHall hall = pd;                                  /* setting the tables up rolls the dice of the hall */
    const int ok = rush_prepare(&rush.battle, b.stage[0x2a]);
    pd = hall;
    rush.seed = b.dice;
    if (!ok) { rush.loaded = 1; qs_drop(); return 0; }
    memcpy(b.stage + 0x30, rush_saved.stage + 0x30, 10);     /* the pool of the bonus objectives has the number it has now */
    int wrote = mm_write(rush_saved.stage, b.stage, sizeof b.stage);
    for (unsigned k = 0; k < RUSH_GOALS; ++k) wrote &= mm_write(rush_saved.reward[k], b.reward[k], sizeof b.reward[k]);
    if (rush_saved.loot) wrote &= mm_write(rush_saved.loot, b.dg.on ? b.loot : rush_saved.loot_row, sizeof b.loot);
    if (!wrote) { rush_restore(); rush.loaded = 1; qs_drop(); return 0; }
    rush.phase = 1;
    rush.calm = rush.victory = rush.left = 0;
    rush_rivals(&rush.battle);
    const uint8_t *from = qs.block + sizeof b;
    if (!battle_capacity_import_units(b.node, from, b.units) && b.units) rush_log("Rush: quick save: the units beyond the game's thirty could not be handed back.");
    from += b.units;
    if (b.donors && rr.donors) memcpy(rr.donors, from, b.donors);
    from += b.donors;
    const int pain = pf.pain;                                /* what this installation has */
    pf = b.pf; ev = b.ev; pw = b.pw; dg = b.dg;
    pf.pain = pain;
    if (rr.on) rv_rules = b.rules;
    pf.on = b.dare ? rush_dare(b.dare) : NULL;
    memset(&le_keep, 0, sizeof le_keep);
    for (unsigned i = 0; i < b.kept / sizeof(QsSoldier); ++i, from += sizeof(QsSoldier)) {
        const unsigned place = rv_u32(from);
        if (place < RUSH_PLACES) memcpy(le_keep.soldier[place], from + 4, RUSH_SOLDIER);
    }
    if (rr.on && (size_t)(qs.block + qs.bytes - from) >= 4 + sizeof lb && rv_u32(from) == QS_LOOT) memcpy(&lb, from + 4, sizeof lb);
    le_keep.on = b.kept != 0;
    le_keep.seed = run->seed;
    le_keep.won = run->won;
    qs.count = b.count;
    memcpy(qs.rows, b.rows, sizeof qs.rows);
    memcpy(qs.pairs, b.pairs, sizeof qs.pairs);
    qs.list = qs.turn = 1;
    qs.picked = 0;
    op_battle(pf.on && pf.on->feat == RX_CHASM);
    if (ir_on()) {
        RushUnit unit[RUSH_UNITS];
        uint8_t jobs[256];
        unsigned shown, level;
        rush_read_army(unit, &shown, &level, jobs);
        ir_muster(unit, shown);
    }
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.hall.team = le_team();
    ReleaseSRWLockExclusive(&rush_lock);
    qs_drop();
    rush_log("Rush: battle %u goes on where it was left, under challenge %u.", rush.won + 1, b.dare);
    return 1;
}
/* The enemies' list has been read from the disc. 1: the one of the battle that goes on is written over it. */
static int qs_again(uint8_t *scene, uint8_t *pairs) {
    uint8_t *rows = rv_ptr(scene + 0x1da68);
    int32_t count;
    if (!qs.list) return 0;
    qs.list = 0;
    memcpy(&count, scene + 0x1da70, 4);
    if (count < (int32_t)qs.count || count > 64 || !mm_readable(rows, (size_t)RV_ROW * (unsigned)count) || !mm_readable(pairs, 8u * (unsigned)count)) { rush_log("Rush: quick save: the enemy list is not usable (%d rows).", (int)count); return 0; }
    memcpy(rows, qs.rows, (size_t)RV_ROW * qs.count);
    memcpy(pairs, qs.pairs, 8u * qs.count);
    count = (int32_t)qs.count;
    memcpy(scene + 0x1da70, &count, 4);
    rush_log("Rush: quick save: the same %u enemies are back.", qs.count);
    return 1;
}
static void qs_note(const uint8_t *rows, const uint8_t *pairs, unsigned count) {
    qs.count = count <= QS_ROWS ? count : 0;
    memcpy(qs.rows, rows, (size_t)RV_ROW * qs.count);
    memcpy(qs.pairs, pairs, 8u * qs.count);
}
/* The first turn after it. 1: it was counted before the save. */
static int qs_turn(uint8_t *battle) {
    if (!qs.turn || !battle) return 0;
    qs.turn = 0;
    qs.picked = 1;
    if (rk_is(RX_BLOOD)) le_bleed();
    if (pf.on && pf.shown) {                                 /* the rule once more, for whoever has been away for a while */
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.hall.banner = pf.on->number;
        rush.ui.hall.banner_at = rush_ms();
        ReleaseSRWLockExclusive(&rush_lock);
    }
    return 1;
}
static int qs_picked(void) { const int was = qs.picked; qs.picked = 0; return was; }
/* On the title: is it a battle that Continue goes on with? */
static int qs_front(SlNote *n) {                            /* what Continue loads in a casual run. 0: nothing, or nothing is known of it */
    const uint8_t *list = ir_list(), *line = list ? list + QS_SLOT * IR_LINE : NULL;
    if (!line || re_u32(line) != 2) return 0;
    const SlFront f = sl_find(line + 8);
    *n = f.note;
    return f.mark == SL_MARK;
}
static int qs_waits(void) { SlNote n; return qs_front(&n) && n.flags & SL_BATTLE; }
#endif
