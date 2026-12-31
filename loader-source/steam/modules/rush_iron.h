/* Iron Mode: one run that keeps itself and is never taken back. Its saves are the files IRON-*, away from all others
 * (rush_title.h). On the title menu it is gone on with; there is no list to pick an older hour from.
 *
 * It is saved whenever something has changed on the main screen, by turns in slot 1 and 2, and right before a battle
 * with the mark that one is being fought. Slot 0 is what the game writes by itself when the map comes up. Every save has
 * a number one higher than all before it, and the highest one counts. A save out of the middle of a battle does not, except
 * the game's own quick save (slot 101, rush_quick.h): Continue takes the battle up where it was left, and the game erases that
 * save as soon as it is read. Whoever leaves the game after that without another one has left the battle.
 *
 * The three battles are kept in the save too (pd.iron) and stay until one of them is won. There is no Retreat in these battles, only the way back out of the party formation;
 * one that was left by closing the game is counted. A lost one ends the run: farewell, and back to the title.
 * Part of rush_mode.h, game thread. */
#ifndef RUSH_IRON_H
#define RUSH_IRON_H
enum { IR_GAP = 1200, IR_WAIT = 8000, IR_LINE = 0x48 };
static struct {
    volatile LONG serial; uint32_t mark[2];                  /* the highest number so far; the numbers of slot 1 and 2 */
    uint32_t bad[SL_FILES];                                  /* saves that could not be read, by their numbers */
    IrNote note; int slot, alive, none;                      /* what the title menu found; -1: nothing. none: no run goes on, as far as the list or the last save says */
    unsigned load; uint64_t time;                            /* Continue was chosen: slot + 1, and the hour the list has for it */
    unsigned panels, ends, gone; uint32_t panel;             /* panel: the number of the save it tells of, + 1 */
    SlNote casual;                                           /* the save the same panel tells of in the menu of a casual run */
    uint32_t sum; uint64_t wrote, since;                     /* of what was saved last, and when; since when something waits for a save */
    unsigned wish, tell, then, stage;                        /* save soon; and say so; what comes once it is written: IR_*; 1 to be written, 2 on its way */
    RushUnit unit[RUSH_UNITS]; unsigned units, lost;         /* who was there when the battle began; it was lost */
    uint32_t fell; unsigned buried; wchar_t before[256];     /* who is not there any more; who had fallen until then */
} ir = {.slot = -1};

/* Under rush_lock. */
static void ir_forget(void) {
    ir.load = ir.wish = ir.tell = ir.then = ir.stage = ir.units = ir.lost = ir.buried = 0;
    ir.fell = ir.sum = 0;
    ir.before[0] = 0;
    memset(&rush.ui.iron, 0, sizeof rush.ui.iron);
}

/* ---- the save ---- */
static uint32_t ir_hash(uint32_t h, const void *data, size_t n) {
    for (const uint8_t *p = data; n--; ++p) h = (h ^ *p) * 16777619u;
    return h;
}
static uint32_t ir_sum(void) {
    uint32_t h = ir_hash(2166136261u, mm_base + RUSH_RECORD, sizeof(RushRecord));
    h = ir_hash(h, &pd, sizeof pd);
    return ir_hash(h, mm_base + RUSH_GOTH, 4) | 1;
}
static unsigned ir_graves(void) { unsigned n = 0; for (unsigned i = 0; i < pd.graves; ++i) n += pd.grave[i].what == PD_SOLDIER; return n; }
/* What stands in front of a save. 0: nothing to say. */
static int ir_sign(IrNote *n, const RushUnit *unit, unsigned shown, unsigned army) {
    memset(n, 0, sizeof *n);
    if (pd.iron.over && ir.units) { unit = ir.unit; shown = army = ir.units; }          /* the army that was beaten */
    if (!army && !pd.iron.over) return 0;
    ir.none = pd.iron.over != 0;
    n->mark = IR_MARK;
    n->serial = (uint32_t)InterlockedIncrement(&ir.serial);
    n->won = (uint16_t)min(rush.won, 65535u);
    n->battles = (uint16_t)min(rush.battles, 65535u);
    n->units = (uint8_t)min(army, (unsigned)RUSH_UNITS);
    n->left = pd.iron.left;
    n->fallen = (uint8_t)min(ir.units && pd.iron.over ? ir.buried + (unsigned)__builtin_popcount(ir.fell) : ir_graves(), 255u);
    n->flags = (uint8_t)((pd.iron.over ? IR_OVER : 0) | (rush.phase ? IR_BATTLE : 0) | (qs_worth() ? IR_QUICK : 0));
    if (!shown) return 1;
    n->level = unit[0].level; n->job = unit[0].job; n->her = unit[0].sex != 0;
    for (unsigned i = 0; i < shown && i < RUSH_UNITS; ++i) n->look[i] = (RushLook){unit[i].actor, unit[i].family, unit[i].palette};
    sl_name(n->name, sizeof n->name, unit[0].name);
    return 1;
}
static void ir_seen(const IrNote *n) {                     /* on the thread that reads the files */
    for (LONG now = ir.serial; (uint32_t)now < n->serial;) { const LONG was = InterlockedCompareExchange(&ir.serial, (LONG)n->serial, now); if (was == now) break; now = was; }
}
/* The game's own saver, without a picture and without its window. It also notes the slot as the one the player used last: that is put back. */
static int ir_write(void) {
    uint8_t *game = rv_ptr(mm_base + 0xce4e30);
    uint8_t last[4];
    if (!rush_saver_idle() || !game || !mm_readable(game + 0x282, 4)) return 0;
    const unsigned k = ir.mark[0] > ir.mark[1];              /* the older one of the two */
    memcpy(last, game + 0x282, 4);
    ir.sum = ir_sum();
    ir.wish = 0;
    ir.wrote = rush_ms();
    ((void (*)(unsigned, const void *, unsigned, const void *, unsigned))COOP_ENGINE(0x32b7b0))(k + 1, NULL, 0, NULL, 0);
    memcpy(game + 0x282, last, 4);
    ir.mark[k] = (uint32_t)ir.serial;
    return 1;
}

/* ---- the three battles ---- */
static uint32_t ir_print(void) {
    static uint32_t print;
    static const void *of;
    if (of != rush_data.starts) {
        /* The appended spell and orb rows leave all 93 old prize indices intact.
         * Preserve both the Iron hand and Quick Save fingerprints for this extension. */
        const unsigned prizes = rush_data.n_prizes == RP_ORIGINAL + RP_BOOKS + RP_ORB_COUNT &&
            rush_data.prizes[RP_ORIGINAL].pool == RP_BOOK && rush_data.prizes[RP_ORIGINAL + RP_BOOKS].pool == RP_ORB
            ? RP_ORIGINAL : rush_data.n_prizes;
        const unsigned n[7] = {rush_data.n_maps, rush_data.n_starts, rush_data.n_foes, rush_data.n_goals, prizes, rush_data.n_roll, rush_data.n_leads};
        print = ir_hash(ir_hash(2166136261u, n, sizeof n), rush_data.starts, rush_data.n_starts * sizeof *rush_data.starts);
        of = rush_data.starts;
    }
    return print;
}
/* They have just been rolled. */
static void ir_keep(unsigned army, unsigned level) {
    if (!ir_on()) return;
    rush_keep_seed();                                        /* an ordinary run rolls its three again after a load; here they are in the save, and the dice go on from here */
    pd.iron.at = (uint16_t)(rush.won + 1);
    pd.iron.army = (uint16_t)army;
    pd.iron.level = (uint16_t)level;
    pd.iron.print = ir_print();
    pd.iron.held = 0;
    memcpy(pd.iron.card, rush.ui.card, sizeof pd.iron.card);
    for (unsigned i = 0; i < RUSH_CARDS; ++i) pd.iron.bring[i] = (uint8_t)pd.iron.card[i].bring;
}
static int ir_sound(const RushCard *c) {
    if (c->map >= rush_data.n_maps || c->start >= rush_data.n_starts || !c->bring || c->bring > RUSH_UNITS || !c->foes || c->foes > RUSH_FOES) return 0;
    const RushMap *m = rush_data.maps + c->map;
    if (c->start < m->first || c->start >= m->first + m->starts) return 0;
    for (unsigned i = 0; i < c->foes; ++i) if (c->foe_row[i] < RUSH_OWN ? !rush_foe(c->foe_row[i]) : c->foe_row[i] >= RUSH_OWN + RUSH_UNITS) return 0;
    for (unsigned k = 0; k < RUSH_GOALS; ++k) if (c->goal[k] >= rush_data.n_goals || c->prize[k] >= rush_data.n_prizes) return 0;
    return 1;
}
/* Out of the save again. 0: there are none for the next victory yet. 1: they may still change with the party. 2: they stay, and only what is not possible any more is adapted. */
static int ir_restore(unsigned army, const uint8_t jobs[256]) {
    if (!ir_on() || pd.iron.at != rush.won + 1 || pd.iron.print != ir_print()) return 0;
    RushCard card[RUSH_CARDS];
    memcpy(card, pd.iron.card, sizeof card);
    for (unsigned i = 0; i < RUSH_CARDS; ++i) if (!ir_sound(card + i)) { rush_log("Rush: battle card %u of this iron run is not usable any more. Three new ones.", i + 1); pd.iron.at = 0; return 0; }
    for (unsigned i = 0; i < RUSH_CARDS && pd.iron.held; ++i) {
        card[i].bring = (uint16_t)max(1u, min(army, (unsigned)max(pd.iron.bring[i], 1)));
        for (unsigned k = 0; k < RUSH_GOALS; ++k) if (!rush_goal_may(card + i, k, card[i].goal[k], jobs)) rush_other_goal(card + i, i, k, jobs);
    }
    for (unsigned i = 0; i < RUSH_CARDS; ++i) if (card[i].foe_row[0] >= RUSH_OWN) fk_mirror(card + i);           /* copies of the army as it is now */
    AcquireSRWLockExclusive(&rush_lock);
    if (memcmp(rush.ui.card, card, sizeof card)) { memcpy(rush.ui.card, card, sizeof card); ++rush.ui.version; }
    ReleaseSRWLockExclusive(&rush_lock);
    rush.rolled_army = pd.iron.army;
    rush.rolled_level = pd.iron.level;
    return 1 + (pd.iron.held != 0);
}

/* ---- on the main screen ---- */
static void ir_fled(RushRecord *run) {
    if (!ir_on() || pd.iron.over) return;
    pd.iron.left = (uint8_t)min(pd.iron.left + 1u, 255u);
    ++rush.battles;
    run->battles = (uint16_t)min(rush.battles, 0xffffu);
    rush.note = L"The last battle was not fought to its end. It counts as a retreat.";
    rush_log("Rush: iron run: a battle was left in the middle. %u so far.", pd.iron.left);
}
/* A battle begins: who is there. */
static void ir_muster(const RushUnit *unit, unsigned shown) {
    ir.lost = 0;
    ir.units = min(shown, (unsigned)RUSH_UNITS);
    ir.fell = 0;
    memcpy(ir.unit, unit, ir.units * sizeof *unit);
    ir.buried = ir_graves();
    ir.before[0] = 0;
    unsigned at = 0, more = 0;
    for (unsigned i = 0; i < pd.graves; ++i) {
        wchar_t name[32] = L"";
        if (pd.grave[i].what != PD_SOLDIER || !MultiByteToWideChar(CP_UTF8, 0, pd.grave[i].name, -1, name, 32)) continue;
        if (at + wcslen(name) > 100) { ++more; continue; }
        at += (unsigned)swprintf(ir.before + at, 256 - at, at ? L", %ls" : L"Fell on the way: %ls", name);
    }
    if (more) swprintf(ir.before + at, 256 - at, L" and %u more", more);
}
/* The game would show Game Over now. An iron run says goodbye in its own way: back to the map as after a lost training, and there it ends. */
static void *ir_next_defeat[2];
static void ir_defeat(unsigned which) {
    if (!ir_on() || !rush.phase) { ((void (*)(void))ir_next_defeat[which])(); return; }
    const uint8_t *pool = rv_primary();
    for (unsigned i = 0; pool && i < rk_units(); ++i) {
        const uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (!u[0x10] || u[VS_UNIT_SLOT] != i || u[0x188] != 1 || rv_u16(u + 0x148)) continue;       /* ours, and down */
        for (unsigned k = 0; k < ir.units; ++k) if (ir.unit[k].place == u[VS_CHARACTER + 0x51]) ir.fell |= 1u << k;
    }
    ir.lost = 1;
    rush_log("Rush: iron run: the battle is lost.");
    rush_next_result[which ^ 1](1);
}
/* Load in the menu of a battle. The list does not come up, and the menu goes on as after closing it. */
static void *ir_next_list;
static void ir_battle_load(void *store, unsigned kind, unsigned a, unsigned b) {
    if (!ir_on()) { ((void (*)(void *, unsigned, unsigned, unsigned))ir_next_list)(store, kind, a, b); return; }
    RushPalace *h = &rush.ui.hall;
    rush_sound(3);
    AcquireSRWLockExclusive(&rush_lock);
    h->tell = ~0u;                                           /* no challenge: only the words */
    ++h->tells;
    memset(&h->tell_thing, 0, sizeof h->tell_thing);
    wcscpy(h->tell_line, L"Iron Mode: earlier saves cannot be loaded.");
    h->tell_at = rush_ms();
    ReleaseSRWLockExclusive(&rush_lock);
}
static void ir_defeat_0(void) { ir_defeat(0); }
static void ir_defeat_1(void) { ir_defeat(1); }
/* A battle is over, with the first step of the map that comes up: before the game saves there. */
static void ir_back(RushRecord *run, int victory, unsigned army) {
    if (!ir_on()) return;
    if (ir.lost || !army) {
        pd.iron.over = 1;
        run->choosing = run->show = run->due = 0;
        for (unsigned k = 0; k < ir.units; ++k) {
            const uint8_t *ch = pw_soldier(ir.unit[k].place);
            if (!ch || re_u16(ch + 4) != ir.unit[k].face) ir.fell |= 1u << k;
        }
        rush_log("Rush: iron run: it ends here, with %u victories in %u battles.", rush.won, rush.battles);
    } else if (!victory) pd.iron.left = (uint8_t)min(pd.iron.left + 1u, 255u);
    ir.lost = 0;
}
static int ir_over(void) { return ir_on() && pd.iron.over; }
static void ir_say(const wchar_t *text) {
    AcquireSRWLockExclusive(&rush_lock);
    rush_say(text);
    ReleaseSRWLockExclusive(&rush_lock);
}
/* Under rush_lock, whenever the main screen comes up. */
static void ir_publish(void) {
    rush.ui.iron.on = ir_on();
    rush.ui.iron.left = ir_on() ? pd.iron.left : 0;
}
static void ir_wish(int tell) { if (ir_on()) { ir.wish = 1; ir.tell |= (unsigned)tell; } }
/* First the save, then the battle or the way to the title. */
static void ir_then(unsigned what) {
    ir.then = what;
    ir.stage = 1;
    ir.since = rush_ms();
    if (what == IR_FIGHT) rush_run()->fight = 1;             /* whoever goes on with this save has left the battle */
}
/* To the title, as after the map's own "return to the title" (command 273) and Yes, only that nobody is asked. What that
 * question does once it is answered (0x3153f0): the screen goes dark. Then comes the step of the map that closes it. It has to be
 * IR_DOOR: the step also says which scene is next. With 2, the step after "End the game?", there is none, and the screen
 * stayed black (25 December 2026). */
enum { IR_DOOR = 0xb };
static void ir_leave(uint8_t *ui) {
    rush_log("Rush: iron run: back to the title.");
    rush_hide();
    rush_give_back(ui);
    ((void (*)(void *, unsigned))COOP_ENGINE(0x279840))(ui, 0);                   /* the map takes no more keys */
    ((void (*)(unsigned, unsigned, unsigned))COOP_ENGINE(0x3773f0))(1, 12, 1);
    ui[0x1067] = IR_DOOR; ui[0x1068] = 0;
    rush_cover(RUSH_GOING);
    rush_next_tick(ui);
}
static void rush_go(uint8_t *ui);
/* Every step of the main screen while nothing lies over it and nobody waits to be seen. 1: a save has to be finished first. */
static int ir_rest(uint8_t *ui) {
    if (!ir_on()) return 0;
    const uint64_t now = rush_ms();
    if (!ir.then) {
        pd.iron.held = 1;                                    /* the player has seen these three: from now on they stay */
        if (memcmp(pd.iron.card, rush.ui.card, sizeof pd.iron.card)) memcpy(pd.iron.card, rush.ui.card, sizeof pd.iron.card);      /* a challenge has changed them */
        if (ir_sum() != ir.sum) ir.wish = 1;
        if (ir.wish && (now - ir.wrote >= IR_GAP || ir.tell) && ir_write() && !ir.tell) return 0;
        if (ir.tell && !ir.wish && rush_saver_idle()) { ir.tell = 0; ir_say(L"The run is saved."); }
        return 0;
    }
    if (rush_aside()) { ir.since = now; return 1; }          /* the game shows that a save failed */
    if (ir.stage == 1 && ir_write()) ir.stage = 2;
    else if ((ir.stage == 2 && rush_saver_idle()) || now - ir.since > IR_WAIT) {
        const unsigned what = ir.then;
        if (ir.stage == 1 || !rush_saver_idle()) rush_log("Rush: iron run: the game's saver is busy. On without waiting for it.");
        ir.then = ir.stage = 0;
        if (what == IR_TITLE) { ir_leave(ui); return 1; }
        rush_go(ui);
        if (rush.phase) return 1;
        /* This battle cannot be fought here. The run must not end with that. */
        rush_run()->fight = 0;
        pd.iron.at = 0;
        rush_roll();
        ir_say(L"This battle could not start. Here are three others. Check menu-mods.log.");
    }
    return 1;
}

/* ---- the farewell ---- */
static void ir_tell(RushIron *r) {
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    if (!ir.units) {                                         /* read from a save: those who are left */
        rush_read_army(unit, &shown, &level, jobs);
        ir_muster(unit, shown);
    }
    r->on = 1;
    r->won = rush.won; r->battles = rush.battles; r->left = pd.iron.left;
    r->fallen = ir.buried + (unsigned)__builtin_popcount(ir.fell);
    r->units = ir.units;
    r->fell = ir.fell;
    wcscpy(r->lost, ir.before);
    for (unsigned i = 0; i < ir.units; ++i) { wcscpy(r->names[i], ir.unit[i].name); r->look[i] = (RushLook){ir.unit[i].actor, ir.unit[i].family, ir.unit[i].palette}; }
    if (ir.units) { wcscpy(r->name, ir.unit[0].name); r->level = ir.unit[0].level; r->job = ir.unit[0].job; r->her = ir.unit[0].sex != 0; }
}
/* In place of the main screen: with the first step of the map (ui is none then), and once it rests. */
static void ir_farewell(uint8_t *ui) {
    RushIron r = {0};
    ir_tell(&r);
    AcquireSRWLockExclusive(&rush_lock);
    if (!rush.ui.iron.end) {
        r.end = ++ir.ends;
        r.end_at = rush_ms() + 260;
        rush.ui.iron = r;
        rush.ui.units = 0;
        rush.ui.mouse = rush.ui.reel = rush.ui.choice = rush.ui.taken = rush.ui.stall = rush.ui.stand.open = 0;
        rush.ui.hall.open = rush.ui.hall.won = rush.ui.gate.open = 0;
        rush_say(L"");
        rush.act = 0;
    }
    if (!rush.ui.open) { rush.ui.open = 1; rush.opened = GetTickCount64(); }
    rx.early = ui == NULL;
    rx.keys = 0;
    if (ui) { rush.held = ui; rush.release = 0; rush.back = rush.away = 0; }
    ReleaseSRWLockExclusive(&rush_lock);
    rush.pad_held = ~0u;
    if (ui) { ir.wish = 1; ir.wrote = 0; GetCursorPos(&rush.pointer); }
}
/* A press, under rush_lock: first everything is there at once, then it is over. */
static void ir_press(void) {
    RushIron *r = &rush.ui.iron;
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - r->end_at);
    if (r->end_out || t < 700) return;
    if (t < IE_READY) r->end_at = now - IE_READY;
    else if (t >= IE_READY + 250) r->end_out = now;
}
static int ir_step_end(uint8_t *ui) {
    if (!rush.ui.iron.end) return 0;
    if (ir.wish && ir_write()) rush_log("Rush: iron run: its end is saved.");
    if (!rush.ui.iron.end_out) return 1;
    if (ir.gone != rush.ui.iron.end) { ir.gone = rush.ui.iron.end; rush_sound(3); }
    if (rush_ms() - rush.ui.iron.end_out >= IE_CLOSE && (rush_saver_idle() || rush_ms() - rush.ui.iron.end_out > IR_WAIT)) ir_leave(ui);
    return 1;
}

/* ---- the title menu ---- */
static uint8_t *ir_list(void) {
    uint8_t *store = rv_ptr(mm_base + 0xece610), *list = store && mm_readable(store, 0x40) ? rv_ptr(store + 0x28) : NULL;
    return list && mm_readable(list, SL_FILES * IR_LINE) ? list : NULL;
}
/* Out of a battle and of no use for going on. */
static int ir_fights(unsigned slot, const IrNote *n) { return (n->flags & (IR_BATTLE | IR_OVER)) == IR_BATTLE && !(slot == 0x65 && n->flags & IR_QUICK); }
/* The battle itself goes on. */
static int ir_quick(void) { return ir.alive && ir.slot == 0x65 && ir.note.flags & IR_QUICK; }
/* The list of files has been read: which one goes on? 1: there is a run. */
static int ir_look(void) {
    const uint8_t *list = ir_list();
    ir.slot = -1;
    ir.alive = 0;
    ir.mark[0] = ir.mark[1] = 0;
    memset(&ir.note, 0, sizeof ir.note);
    for (unsigned i = 0; list && i < SL_FILES; ++i) {
        const uint8_t *line = list + i * IR_LINE;
        const SlFront front = sl_find(line + 8);
        const IrNote *n = &front.iron;
        if (re_u32(line) != 2 || n->mark != IR_MARK || n->serial == ir.bad[i]) continue;
        if (i == 1 || i == 2) ir.mark[i - 1] = n->serial;
        const int fight = ir_fights(i, n), was = ir.slot >= 0 && ir_fights((unsigned)ir.slot, &ir.note);
        if (ir.slot >= 0 && (fight != was ? fight : n->serial < ir.note.serial)) continue;
        ir.slot = (int)i;
        ir.note = *n;
    }
    ir.alive = ir.slot >= 0 && !(ir.note.flags & IR_OVER);
    ir.none = list && !ir.alive;
    if (ir.slot >= 0) rush_log("Rush: iron run: slot %d has the last hour (save %u): %u victories in %u battles%s.", ir.slot, ir.note.serial, ir.note.won, ir.note.battles, ir.alive ? "" : ", and it has ended");
    return ir.alive;
}
static int ir_alive(void) { return ir.alive; }
/* For the row in the Rush menu, which leads to the iron one: is there surely nothing to go on with? The list holds the
 * saves of the Rush menu at that moment, so all we can ask is whether there are files, and what the list said before. */
static int ir_none(void) {
    enum { ROOM = 400 };
    uint8_t *files = rv_ptr(mm_base + 0xf6c770);              /* +0x68: the folder of the saves, a text of the game's */
    if (ir.none) return 1;
    if (!files || !mm_readable(files, 0x90)) return 0;
    uint64_t length, room;
    memcpy(&length, files + 0x78, 8);
    memcpy(&room, files + 0x80, 8);
    const uint8_t *text = room >= 8 ? rv_ptr(files + 0x68) : files + 0x68;
    if (!length || length > ROOM - 16 || !text || !mm_readable(text, 2 * (size_t)length)) return 0;
    wchar_t path[ROOM];
    memcpy(path, text, 2 * (size_t)length);
    wcscpy(path + length, L"IRON-*.SAV");
    WIN32_FIND_DATAW found;
    const HANDLE look = FindFirstFileW(path, &found);
    if (look == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    FindClose(look);
    return 0;
}
/* Continue. The game would take the suspended game only (r8b); with 0 it takes the newest of all, by the clock.
 * So ours gets the latest hour there is, and the one before it comes back if it cannot be read. */
static void *ir_next_load;
static uintptr_t ir_resume(void *loader, unsigned fade, unsigned only) {
    uint8_t *list = rush_saves == 2 && ir.alive ? ir_list() : NULL;
    if (list) {
        static const uint64_t last = 0x7fffffffffffffffull;
        uint8_t *line = list + (unsigned)ir.slot * IR_LINE;
        memcpy(&ir.time, line + 0x10, 8);
        ir.load = (unsigned)ir.slot + 1;
        only = ir_quick() != 0;                              /* the suspended battle is what the game would take by itself, and erase */
        if (!only) memcpy(line + 0x10, &last, 8);
        rush_log("Rush: iron run: on with slot %d%s.", ir.slot, only ? ", in the middle of its battle" : "");
    }
    return ((uintptr_t (*)(void *, unsigned, unsigned))ir_next_load)(loader, fade, only);
}
static int ir_missed(void) {
    uint8_t *list = ir.load ? ir_list() : NULL;
    if (!list) return 0;
    const unsigned i = ir.load - 1;
    memcpy(list + i * IR_LINE + 0x10, &ir.time, 8);
    ir.bad[i] = ir.note.serial;
    ir.load = 0;
    rush_log("Rush: iron run: slot %u could not be read.", i);
    return 1;
}
/* A new run would be the end of the one there is. */
static void ir_ask(void) {
    static wchar_t title[32], answer[2][32];
    rush_ask_text(0x2050, 0, title, 32);
    rush_ask_text(0x1771, 0, answer[0], 32);
    rush_ask_text(0x1772, 0, answer[1], 32);
    AcquireSRWLockExclusive(&rush_lock);
    wcscpy(rush.ui.question, L"An iron run is still under way.\nBegin a new one? The old one is lost then.");
    memcpy(rush.ui.title, title, sizeof title);
    memcpy(rush.ui.answer, answer, sizeof answer);
    rush.ui.no = 1;
    rush.ui.ask = ++rx.asked;
    rush.ui.ask_at = rush_ms();
    rush.ui.mouse = 0;
    rx.over = 1;
    rx.chosen = 0;
    rx.mine = 1;
    ReleaseSRWLockExclusive(&rush_lock);
    rush.pad_held = ~0u;
    GetCursorPos(&rush.pointer);
}
/* Every frame while it is up. 1 yes, 2 no. */
static unsigned ir_answer(void) {
    rush_poll_mouse();
    rush_poll_pad(GetTickCount64());
    AcquireSRWLockExclusive(&rush_lock);
    const unsigned chosen = rx.chosen, over = rush.ui.no;
    if (chosen) { rush.ui.ask = 0; rx.mine = 0; ++rush.ui.version; }
    ReleaseSRWLockExclusive(&rush_lock);
    if (chosen == 2) rush_sound(3);
    else if (!chosen && over != rx.over) rush_sound(1);
    rx.over = over;
    return chosen;
}
/* The panel beside the menu, every frame of it. shown: 1 beside the casual menu, 2 beside that of Iron Mode. In a casual run it tells of
 * the one save that Continue loads there, the game's quick save (rush_quick.h), and stays away when there is none. */
static void ir_panel(int shown) {
    RushIron *r = &rush.ui.iron;
    const uint64_t now = rush_ms();
    SlNote c = {0};
    if (shown == 1 && !qs_front(&c)) shown = 0;
    if (r->panel && !r->panel_out && shown && !r->casual != (shown == 2)) shown = 0;                 /* the other one goes first */
    if (!shown) {
        if (r->panel && !r->panel_out) { AcquireSRWLockExclusive(&rush_lock); r->panel_out = now; ReleaseSRWLockExclusive(&rush_lock); }
        return;
    }
    if (r->panel && !r->panel_out && (shown == 1 ? !memcmp(&c, &ir.casual, sizeof c) : ir.panel == ir.note.serial + 1u)) return;
    if (r->panel && r->panel_out && !r->casual != (shown == 2) && now - r->panel_out < IT_OUT) return;
    RushIron p = {0};
    const IrNote *n = &ir.note;
    p.panel = ++ir.panels;
    p.panel_at = r->panel && !r->panel_out ? r->panel_at : now;
    if (shown == 1) {
        const int army = c.flags & SL_ARMY;                                                          /* not in a save from before it was written */
        p.casual = army ? 1 : 2;
        p.lives = 1;
        p.won = c.won; p.level = c.level; p.job = c.job; p.her = c.her;
        p.battles = army ? c.army.battles : c.units; p.fallen = army ? c.army.fallen : 0; p.left = army && p.battles > p.won ? p.battles - p.won : 0;
        p.units = army ? min(c.units, RUSH_UNITS + 0u) : 0;
        if (army) memcpy(p.look, c.army.look, sizeof p.look);
        if (!MultiByteToWideChar(CP_UTF8, 0, c.name, -1, p.name, 32)) p.name[0] = 0;
        p.name[31] = 0;
        ir.casual = c;
        AcquireSRWLockExclusive(&rush_lock);
        *r = p;
        ReleaseSRWLockExclusive(&rush_lock);
        return;
    }
    p.lives = ir.alive;
    p.ended = ir.slot >= 0 && !ir.alive;
    p.won = n->won; p.battles = n->battles; p.left = n->left; p.fallen = n->fallen; p.level = n->level; p.job = n->job; p.her = n->her;
    p.units = ir.alive ? min(n->units, RUSH_UNITS + 0u) : 0;
    if (ir.alive) memcpy(p.look, n->look, sizeof p.look);
    if (!MultiByteToWideChar(CP_UTF8, 0, n->name, -1, p.name, 32)) p.name[0] = 0;
    p.name[31] = 0;
    ir.panel = n->serial + 1u;
    AcquireSRWLockExclusive(&rush_lock);
    *r = p;
    ReleaseSRWLockExclusive(&rush_lock);
}
#endif
