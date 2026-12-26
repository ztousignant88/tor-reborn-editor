/* The Chaos Gate on the screen of a run: keys, mouse, the ceremonies and what the line on top says. Where everything lies
 * is in rush_circle.h, the picture in rush_glow.h, what it does to the save in rush_gate.h, what a trait does in
 * rush_worn.h. A press only notes what is wanted; the next step of the game does it.
 * Game thread; everything in rush.ui is written under rush_lock. Included by rush_mode.h. */
#ifndef RUSH_ALTAR_H
#define RUSH_ALTAR_H
enum { GT_GUARD = 200 };
static struct { unsigned want, a, b, visits, stage, zone, row, asked, landed, turned, stuck, told, hand; } gt;      /* want: GA_ and the two numbers it needs; the rest: what was heard already */

/* What the page shows of the save. Under rush_lock, after the units. */
static void gt_publish(void) {
    RushGate *g = &rush.ui.gate;
    uint8_t worn[RUSH_UNITS][4] = {{0}};
    memcpy(g->loose, pd.loose, sizeof g->loose);
    g->loose_count = pd.loose_count;
    memcpy(g->altar, pd.altar, 3);
    g->sold = pd.altar_at ? pd.sold : 7;
    if (pd.forge_rank) memcpy(g->forge, pd.forge, 3);
    for (unsigned i = 0; i < rush.ui.units; ++i) {
        const uint8_t *ch = pw_soldier(rush.ui.unit[i].place);
        const int at = ch ? pw_find(pw_key(ch)) : -1;
        if (at >= 0) memcpy(worn[i], pd.worn[at].trait, 3);
    }
    if (g->who >= max(rush.ui.units, 1u)) g->who = 0;
    if (memcmp(worn, g->worn, sizeof worn)) { memcpy(g->worn, worn, sizeof worn); ++rush.ui.version; }
    const uint8_t *ch = g->who < rush.ui.units ? pw_soldier(rush.ui.unit[g->who].place) : NULL;
    for (unsigned k = 0; k < 3; ++k) g->note[k] = (uint8_t)(worn[g->who][k] ? pg_note(ch, worn[g->who][k], k) : 0);
    g->parting = g->who < rush.ui.units ? pg_parting(rush.ui.unit[g->who].place) : 0;
    g->fresh = pd.news || pd.forge_rank;
}
static void gt_forget(void) { memset(&rush.ui.gate, 0, sizeof rush.ui.gate); gt.want = 0; }
static int gt_mine(void) { return rush.ui.gate.open != 0; }
static void gt_who(unsigned who) {
    RushGate *g = &rush.ui.gate;
    if (who >= rush.ui.units || who == g->who) return;
    g->who = who;
    g->who_at = rush_ms();
    ++rush.ui.version;                                                    /* the frame in the row of the army */
    gt_publish();
}
static void gt_to(unsigned zone, unsigned row) {
    RushGate *g = &rush.ui.gate;
    if (zone == RZ_LOOSE) {
        if (!g->loose_count) zone = RZ_ALTAR, row = 0;
        else {
            row = min(row, g->loose_count - 1u);
            if (row < g->top) g->top = row;
            if (row >= g->top + GC_ROWS) g->top = row - GC_ROWS + 1;
        }
    }
    if (zone != g->zone || row != g->row) { g->asked = 0; gt.stuck = 0; }
    g->zone = zone; g->row = row;
    if (zone == RZ_ARMY) gt_who(row);
}
static void gt_line(void);
static void gt_open(void) {
    pg_deal(rush_run());
    pw_tidy();
    pd.news = 0;
    AcquireSRWLockExclusive(&rush_lock);
    RushGate *g = &rush.ui.gate;
    const unsigned who = g->who;
    memset(g, 0, sizeof *g);
    g->who = who;
    gt_publish();
    g->open = ++gt.visits;
    g->at = g->who_at = rush_ms();
    g->oberyth = pg_owned();
    g->zone = g->loose_count ? RZ_LOOSE : RZ_ALTAR;
    g->row = g->loose_count ? 0 : 1;
    if (pd.forge_rank) { g->forging = 1; g->forge_at = g->at + GC_RISE; g->over = 1; }
    ++rush.ui.version;
    gt.want = gt.stage = gt.asked = gt.landed = gt.turned = gt.stuck = gt.told = gt.hand = 0;
    gt.zone = g->zone; gt.row = g->row;
    gt_line();
    ReleaseSRWLockExclusive(&rush_lock);
}

/* ---- the line on top ---- */
static void gt_line(void) {
    RushGate *g = &rush.ui.gate;
    wchar_t s[192] = L" ", about[128] = L"";
    const RushUnit *u = rush.ui.unit + min(g->who, RUSH_UNITS - 1u);
    const uint8_t *worn = g->worn[min(g->who, RUSH_UNITS - 1u)];
    const unsigned full = worn[0] && worn[1] && worn[2];
    const RushTrait *t = NULL;
    if (gt.stuck) return;
    if (g->act == GA_LEAVE) {
        const RushTrait *new_ = rush_trait(g->act_of[g->act_third & 3]);
        if (new_ && (int64_t)(rush_ms() - g->act_at) >= LV_NEW) swprintf(s, 192, L"The light gives back a trait: %ls. %ls.", new_->name, new_->line);
        else swprintf(s, 192, L"%ls looks back once, and walks into the light.", g->leaver.name);
        if (wcscmp(s, g->line)) wcscpy(g->line, s);
        return;
    }
    if (g->held) t = rush_trait(g->loose[(g->held - 1u) % RZ_MOST]);
    else if (g->zone == RZ_LOOSE && g->row < g->loose_count) t = rush_trait(g->loose[g->row]);
    else if (g->zone == RZ_ALTAR && !(g->sold >> g->row & 1)) t = rush_trait(g->altar[g->row % 3]);
    else if (g->zone == RZ_WORN) t = rush_trait(worn[g->row % 3]);
    if (t) swprintf(about, 128, L"%ls: %ls.%ls%ls%ls", t->name, t->line, *t->needs ? L" " : L"", t->needs, *t->needs ? L"." : L"");
    const unsigned cost = t ? pg_price[t->rank & 3] : 0;
    if (g->forging) wcscpy(s, L"Three became one. Take one of these traits.");
    else if (g->held && t) {
        const unsigned note = pg_note(pw_soldier(u->place), t->number, 3);
        if (full) swprintf(s, 192, L"%ls has three traits already. Take one back first, or choose somebody else.", u->name);
        else swprintf(s, 192, L"Give %ls to %ls? %ls.%ls", t->name, u->name, t->line,
                      note == PG_SAME ? L" It does the same as another trait of this soldier: only the better one counts." : note == PG_WAITS ? pw_finisher(t->number) ? L" " : L" It waits until there is a weapon in each hand." : note == PG_BODY ? L" This one does not have the body for it." : *t->needs ? L" " : L"");
        if (!full && (note == PG_FINE || (note == PG_WAITS && pw_finisher(t->number))) && *t->needs) { wcsncat(s, t->needs, 190 - wcslen(s)); wcsncat(s, L".", 191 - wcslen(s)); }
    } else if (g->merging) {
        const int top = g->picked[0] && pg_rank(g->loose[(g->picked[0] - 1u) % RZ_MOST]) > 2;       /* nothing lies above Legendary: another one of that rank */
        if (g->merging < 4) swprintf(s, 192, top ? L"Three Legendary traits become another Legendary one, and you choose which. %u of 3 so far." :
                                     L"Three become one: pick three traits of the same rank. Then you choose one of three from the next rank. %u of 3 so far.", g->merging - 1);
        else wcscpy(s, !g->asked ? L"Three of one rank. The button below makes them one." : top ? L"Press once more. These three are gone for good, and another Legendary one is yours." :
                    L"Press once more. These three are gone for good, and one of the next rank is yours.");
    } else if (g->asked && g->zone == RZ_ALTAR && t) {
        swprintf(s, 192, L"%ls for %u Platinum Oberyth? Press once more. You have %u.", t->name, cost, g->oberyth);
    } else if (g->asked && g->zone == RZ_WORN && t) swprintf(s, 192, L"Take %ls back from %ls for %u Platinum Oberyth? Press once more. You have %u.", t->name, u->name, PG_BACK, g->oberyth);
    else if (g->zone == RZ_LEAVE) {
        static const wchar_t *const rank[4] = {L"", L"Minor", L"Intermediate", L"Legendary"};
        const unsigned n = pg_wears(worn), row = g->asked ? (g->asked - 1u) % 128 + 1 : 0;
        if (!g->parting) wcscpy(s, L"The last soldier stays.");
        else if (row == 2) swprintf(s, 192, L"There is no way back for %ls. Press one last time to say farewell.", u->name);
        else if (row) {
            swprintf(s, 192, n > 1 ? L"%ls leaves for good. The equipment and the traits stay here, and a new %ls trait comes out of the light. Press once more." :
                     n ? L"%ls leaves for good. The equipment and the trait stay here, and a new %ls trait comes out of the light. Press once more." :
                     L"%ls leaves for good. The equipment stays here, and a new %ls trait comes out of the light. Press once more.", u->name, rank[g->parting & 3]);
        }
        else swprintf(s, 192, L"Farewell: %ls walks into the light and never comes back. For it you get a new %ls trait.", u->name, rank[g->parting & 3]);
    }
    else if (t) wcscpy(s, about);
    else if (g->zone == RZ_ALTAR) wcscpy(s, L"This one is taken. Three new traits lie here after the next victory.");
    else if (g->zone == RZ_WORN) wcscpy(s, g->loose_count ? L"An empty place. Pick a trait at the left, then a soldier." : L"An empty place. Any trait fits.");
    else if (g->zone == RZ_MERGE) wcscpy(s, L"Three become one: three traits of the same rank for one of the next, Legendary ones for another Legendary one. You choose which.");
    else if (g->zone == RZ_ARMY) wcscpy(s, g->loose_count ? L"Every soldier has room for three traits. Any trait fits anybody, and giving is free." : L"No trait is loose. The altar sells them, and the Palace of the Dead pays with them.");
    if (wcscmp(s, g->line)) wcscpy(g->line, s);
}
static void gt_tell(const wchar_t *format, unsigned a, unsigned b) { gt.stuck = 0; swprintf(rush.ui.gate.line, 192, format, a, b); gt.stuck = 1; gt.told = 1; }

/* ---- keys, pad and mouse. Under rush_lock ---- */
static int gt_picked(unsigned row) { const RushGate *g = &rush.ui.gate; for (unsigned k = 0; k < 3; ++k) if (g->picked[k] == row + 1) return (int)k + 1; return 0; }
/* The cards after a merge: a press hurries them on, or takes the one under the cursor. */
static void gt_card_press(void) {
    RushGate *g = &rush.ui.gate;
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - g->forge_at);
    if (g->taken || t < 0) return;
    if (t < GM_READY) { if (t >= GM_CARD_FLY) g->forge_at = now - GM_READY; }
    else if (t >= GM_READY + GT_GUARD) { gt.want = GA_PICK; gt.a = g->over; }
}
static void gt_press(void) {
    RushGate *g = &rush.ui.gate;
    const uint64_t now = rush_ms();
    if (g->out || gt.want) return;
    if (g->forging) { gt_card_press(); return; }
    if ((int64_t)(now - g->at) < GC_RISE / 2) return;
    if (g->act == GA_LEAVE) {                                              /* a press goes on to the next part */
        const int64_t t = (int64_t)(now - g->act_at);
        if (t >= LV_LOOK && t < LV_ON) g->act_at = now - LV_ON;
        else if (gc_left(g) && t >= LV_NEW + 500 && t < LV_FLY) g->act_at = now - LV_FLY;
        return;
    }
    if (g->act) {                                                          /* the light may still shine when the next thing begins */
        if (g->act == GA_MERGE || (int64_t)(now - g->act_at) < gc_land(g) + 260) return;
        g->act = GA_NONE;
    }
    const uint8_t *worn = g->worn[min(g->who, RUSH_UNITS - 1u)];
    if (g->held) {
        const unsigned row = g->held - 1u;
        if (g->zone == RZ_LOOSE && g->row != row) { g->held = g->row + 1; return; }       /* another one instead */
        if (g->zone == RZ_LOOSE) { g->held = 0; return; }
        if (g->zone != RZ_ARMY && g->zone != RZ_WORN) return;
        if (worn[0] && worn[1] && worn[2]) { gt.told = 1; return; }
        gt.want = GA_GIVE; gt.a = row; gt.b = g->zone == RZ_WORN ? g->row : 3;
        return;
    }
    if (g->merging) {
        if (g->zone == RZ_LOOSE) {
            const unsigned rank = pg_rank(g->loose[g->row]), n = g->merging - 1u, first = n ? pg_rank(g->loose[g->picked[0] - 1u]) : 0;
            const int in = gt_picked(g->row);
            g->asked = 0;
            if (in) { memmove(g->picked + in - 1, g->picked + in, (size_t)(3 - in)); g->picked[2] = 0; --g->merging; }
            else if (n && rank != first) gt_tell(L"All three must be of the same rank.", 0, 0);
            else if (n < 3) { g->picked[n] = (uint8_t)(g->row + 1); ++g->merging; if (g->merging == 4) gt_to(RZ_MERGE, 0); }
        } else if (g->zone == RZ_MERGE) {
            if (g->merging < 4) gt_to(RZ_LOOSE, g->row);
            else if (!g->asked) { g->asked = 1 + RZ_MERGE * 128; g->asked_at = now; }
            else if (now - g->asked_at >= GT_GUARD) gt.want = GA_MERGE;
        }
        return;
    }
    const unsigned here = 1 + g->zone * 128 + g->row;
    if (g->zone == RZ_LOOSE && g->row < g->loose_count) {
        g->held = g->row + 1;
        if (!rush.ui.mouse) gt_to(RZ_ARMY, g->who);
    } else if (g->zone == RZ_ARMY) { gt_who(g->row); if (!rush.ui.mouse) gt_to(g->loose_count ? RZ_LOOSE : RZ_WORN, 0); }
    else if (g->zone == RZ_MERGE) {
        unsigned n[4] = {0};
        for (unsigned i = 0; i < g->loose_count; ++i) ++n[pg_rank(g->loose[i]) & 3];
        if (n[1] < 3 && n[2] < 3 && n[3] < 3) { gt_tell(L"For this you need three loose traits of the same rank.", 0, 0); return; }
        g->merging = 1;
        memset(g->picked, 0, sizeof g->picked);
        gt_to(RZ_LOOSE, g->top);
    } else if (g->zone == RZ_ALTAR && !(g->sold >> g->row & 1)) {
        const unsigned cost = pg_price[pg_rank(g->altar[g->row]) & 3];
        if (cost > g->oberyth) gt_tell(L"That costs %u Platinum Oberyth. You have %u. One of the three battles always pays some.", cost, g->oberyth);
        else if (g->asked != here) { g->asked = here; g->asked_at = now; }
        else if (now - g->asked_at >= GT_GUARD) { gt.want = GA_BUY; gt.a = g->row; }
    } else if (g->zone == RZ_WORN && worn[g->row]) {
        if (g->oberyth < PG_BACK) gt_tell(L"Taking a trait back costs %u Platinum Oberyth. You have %u.", PG_BACK, g->oberyth);
        else if (g->asked != here) { g->asked = here; g->asked_at = now; }
        else if (now - g->asked_at >= GT_GUARD) { gt.want = GA_BACK; gt.a = g->row; }
    } else if (g->zone == RZ_WORN) gt_to(RZ_LOOSE, 0);
    else if (g->zone == RZ_LEAVE) {                                        /* asked twice: nothing brings a soldier back */
        if (!g->parting) gt.told = 1;
        else if (g->loose_count + pg_wears(worn) + 1u > PD_LOOSE) gt_tell(L"There is no room for more traits. Give some to your soldiers first.", 0, 0);
        else if (g->asked != here && g->asked != here + 1) { g->asked = here; g->asked_at = now; }
        else if (now - g->asked_at < GT_GUARD) ;
        else if (g->asked == here) { g->asked = here + 1; g->asked_at = now; }
        else gt.want = GA_LEAVE;
    }
}
/* One step back; the last one leads to the main screen. */
static void gt_leave(void) {
    RushGate *g = &rush.ui.gate;
    if (g->forging || g->out || gt.want || gc_rite(g)) return;
    gt.stuck = 0;
    if (g->asked) g->asked = 0;
    else if (g->merging) { g->merging = 0; memset(g->picked, 0, sizeof g->picked); }
    else if (g->held) { const unsigned row = g->held - 1u; g->held = 0; if (!rush.ui.mouse) gt_to(RZ_LOOSE, row); }
    else { g->out = rush_ms(); return; }
    gt.told = 1;
}
static void gt_arrow(unsigned key) {
    RushGate *g = &rush.ui.gate;
    const unsigned units = max(rush.ui.units, 1u);
    if (g->zone == RZ_LOOSE) {
        if (key == VK_UP) gt_to(RZ_LOOSE, g->row ? g->row - 1 : 0);
        else if (key == VK_DOWN) { if (g->row + 1 < g->loose_count) gt_to(RZ_LOOSE, g->row + 1); else gt_to(RZ_MERGE, 0); }
        else if (key == VK_RIGHT && !g->merging) { if (g->held) gt_to(RZ_ARMY, g->who); else gt_to(RZ_ALTAR, 0); }
    } else if (g->zone == RZ_MERGE) {
        if (key == VK_UP && g->loose_count) gt_to(RZ_LOOSE, min(g->top + GC_ROWS, (unsigned)g->loose_count) - 1u);
        else if (key == VK_RIGHT && !g->merging) gt_to(RZ_ALTAR, 0);
        else if (key == VK_DOWN && !g->merging) gt_to(RZ_ARMY, g->who);
    } else if (g->zone == RZ_ALTAR) {
        if (key == VK_LEFT) { if (g->row) gt_to(RZ_ALTAR, g->row - 1); else if (g->loose_count) gt_to(RZ_LOOSE, g->top); else gt_to(RZ_MERGE, 0); }
        else if (key == VK_RIGHT) { if (g->row < 2) gt_to(RZ_ALTAR, g->row + 1); else gt_to(RZ_WORN, 0); }
        else if (key == VK_DOWN) gt_to(RZ_ARMY, g->who);
    } else if (g->zone == RZ_WORN) {
        if (key == VK_UP) gt_to(RZ_WORN, g->row ? g->row - 1 : 0);
        else if (key == VK_DOWN) { if (g->row < 2) gt_to(RZ_WORN, g->row + 1); else if (g->held) gt_to(RZ_ARMY, g->who); else gt_to(RZ_LEAVE, 0); }
        else if (key == VK_LEFT) { if (g->held) gt_to(RZ_ARMY, g->who); else gt_to(RZ_ALTAR, 2); }
    } else if (g->zone == RZ_LEAVE) {
        if (key == VK_UP) gt_to(RZ_WORN, 2);
        else if (key == VK_DOWN) gt_to(RZ_ARMY, g->who);
        else if (key == VK_LEFT) gt_to(RZ_ALTAR, 2);
    } else {
        if (key == VK_LEFT) gt_to(RZ_ARMY, (g->who + units - 1) % units);
        else if (key == VK_RIGHT) gt_to(RZ_ARMY, (g->who + 1) % units);
        else if (key == VK_UP && !g->held) {
            const unsigned at = g->who;
            if (at < 4) gt_to(RZ_MERGE, 0); else if (at < 8) gt_to(RZ_ALTAR, 1); else gt_to(RZ_LEAVE, 0);
        } else if (key == VK_UP) gt_to(RZ_WORN, 0);
    }
}
static void gt_key(unsigned key, int repeated) {
    RushGate *g = &rush.ui.gate;
    rush.ui.mouse = 0;
    if (g->out) return;
    if (key == VK_RETURN) { if (!repeated) gt_press(); }
    else if (key == VK_ESCAPE) { if (!repeated) gt_leave(); }
    else if (g->forging) { if (!g->taken && (key == VK_LEFT || key == VK_RIGHT)) g->over = (g->over + (key == VK_LEFT ? 2 : 1)) % 3; }
    else if (!gc_rite(g)) gt_arrow(key);
}
static void gt_hover(void) {
    RushGate *g = &rush.ui.gate;
    unsigned zone, row;
    if (g->out || gc_rite(g)) return;
    if (g->forging) { const int k = gc_card_hit(rush.mx, rush.my); if (k >= 0 && !g->taken) g->over = (unsigned)k; return; }
    if (!gc_hit(&rush.ui, rush.mx, rush.my, &zone, &row)) return;
    if (zone != g->zone || row != g->row) { g->asked = 0; gt.stuck = 0; }
    g->zone = zone; g->row = row;
    if (zone == RZ_ARMY && g->held) gt_who(row);                          /* whoever would get it stands in the circle */
}
static void gt_click(unsigned message) {
    RushGate *g = &rush.ui.gate;
    unsigned zone, row;
    rush.ui.mouse = 1;
    gt_hover();
    if (message == WM_RBUTTONDOWN) { gt_leave(); return; }
    if (!gt.want && gc_free(g) && px_hit(1, rush.mx, rush.my)) { gt.stuck = 0; g->asked = g->held = g->merging = 0; memset(g->picked, 0, sizeof g->picked); g->out = rush_ms(); return; }
    if (g->act == GA_LEAVE) gt_press();
    else if (g->forging) { if (gc_card_hit(rush.mx, rush.my) >= 0 || (int64_t)(rush_ms() - g->forge_at) < GM_READY) gt_press(); }
    else if (gc_hit(&rush.ui, rush.mx, rush.my, &zone, &row)) gt_press();
    else if (g->asked) gt_leave();
}
static void gt_wheel(int up) {
    RushGate *g = &rush.ui.gate;
    if (g->forging || gc_rite(g)) return;
    if (up && g->top) --g->top;
    else if (!up && g->top < gc_last_top(g)) ++g->top;
    else return;
    gt_hover();
}

/* ---- each step ---- */
static unsigned rush_read_army(RushUnit *unit, unsigned *shown, unsigned *top, uint8_t jobs[256]);
static int rush_outdated(unsigned army, unsigned level, const uint8_t jobs[256]);
static int rush_roll(void);
/* The soldier is in the light: now the army is one smaller. Three battles for this army, as after every change of it. */
static void gt_part(void) {
    RushGate *to = &rush.ui.gate;
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    const unsigned one = pg_leave(to->leaver.place), army = rush_read_army(unit, &shown, &level, jobs), focus = rush.ui.focus, selected = rush.ui.selected;
    if (one && army && rush_outdated(army, level, jobs)) rush_roll();
    AcquireSRWLockExclusive(&rush_lock);
    memset(rush.ui.unit, 0, sizeof rush.ui.unit);
    memcpy(rush.ui.unit, unit, shown * sizeof *unit);
    rush.ui.units = shown;
    rush.ui.focus = focus; rush.ui.selected = selected;
    gt_publish();
    if (one) { to->act_of[to->act_third & 3] = (uint8_t)one; to->top = gc_last_top(to); }
    else { to->act = GA_NONE; gt_tell(L"That did not work. Nothing was changed.", 0, 0); }
    if (to->who < shown) to->who_at = rush_ms();
    ++rush.ui.version;
    ReleaseSRWLockExclusive(&rush_lock);
}
/* Does what was wanted. Outside of rush_lock: the game's own functions are called. */
static void gt_do(const RushGate *g) {
    const unsigned what = gt.want, a = gt.a, place = g->who < rush.ui.units ? rush.ui.unit[g->who].place : RUSH_PLACES;
    uint8_t of[4] = {0}, rows[3] = {(uint8_t)(g->picked[0] - 1), (uint8_t)(g->picked[1] - 1), (uint8_t)(g->picked[2] - 1)};
    unsigned from = 0, slot = 0, third = 0;
    int done = 0;
    gt.want = 0;
    if (what == GA_GIVE) {
        of[0] = a < pd.loose_count ? pd.loose[a] : 0;
        from = a - min(g->top, a);
        done = pg_give(a, place, gt.b);
        slot = (unsigned)done - 1u;
        const int at = done ? pw_find(pw_key(pw_soldier(place))) : -1;
        third = at >= 0 && pd.worn[at].trait[0] && pd.worn[at].trait[1] && pd.worn[at].trait[2];
    } else if (what == GA_BACK) {
        of[0] = g->worn[g->who % RUSH_UNITS][a % 3];
        from = slot = a;
        done = pg_back(place, a);
    } else if (what == GA_BUY) {
        of[0] = g->altar[a % 3];
        from = a;
        third = pg_cost(a);
        done = pg_buy(a);
    } else if (what == GA_MERGE) {
        for (unsigned k = 0; k < 3; ++k) { of[k] = rows[k] < pd.loose_count ? pd.loose[rows[k]] : 0; from |= (rows[k] >= g->top && rows[k] < g->top + GC_ROWS ? rows[k] - g->top : GC_ROWS) << 8 * k; }
        done = pg_merge(rows);
    } else if (what == GA_PICK) done = pg_choose(a);
    else if (what == GA_LEAVE) {                                          /* nothing is changed before the soldier is in the light */
        const uint8_t *worn = g->worn[g->who % RUSH_UNITS];
        for (unsigned k = 0; k < 3; ++k) if (worn[k]) of[third++] = worn[k];
        done = pg_parting(place) != 0;
    }
    AcquireSRWLockExclusive(&rush_lock);
    RushGate *to = &rush.ui.gate;
    to->oberyth = pg_owned();
    if (done) {
        gt_publish();
        to->asked = to->held = to->merging = 0;
        memset(to->picked, 0, sizeof to->picked);
        if (what == GA_LEAVE) to->leaver = rush.ui.unit[to->who];
        if (what == GA_PICK) { to->taken = a + 1; to->taken_at = rush_ms(); }
        else { to->act = what; to->act_from = from; to->act_slot = slot; to->act_third = third; memcpy(to->act_of, of, 4); to->act_at = rush_ms(); }
        if (what == GA_BUY || what == GA_BACK || what == GA_PICK) to->top = gc_last_top(to);                /* it flies to the end of the list */
        to->top = min(to->top, gc_last_top(to));
        if (what == GA_GIVE && !rush.ui.mouse) gt_to(to->loose_count ? RZ_LOOSE : RZ_ARMY, to->loose_count ? min(a, to->loose_count - 1u) : to->who);
        if (to->zone == RZ_LOOSE && to->row >= to->loose_count) gt_to(RZ_LOOSE, to->loose_count ? to->loose_count - 1u : 0);
    } else gt_tell(L"That did not work. Nothing was changed.", 0, 0);
    ReleaseSRWLockExclusive(&rush_lock);
    gt.stage = 0;
    rush_sound(done ? 2 : 3);
}
/* 1: the Chaos Gate is open. */
static int gt_step(void) {
    AcquireSRWLockShared(&rush_lock);
    const RushGate g = rush.ui.gate;
    ReleaseSRWLockShared(&rush_lock);
    if (!g.open) return 0;
    const uint64_t now = rush_ms();
    if (g.out) {
        if (gt.stage < 9) { gt.stage = 9; rush_sound(3); }
        if (now - g.out < GC_CLOSE) return 1;
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.gate.open = 0;
        ++rush.ui.version;                                                /* no frame around anybody */
        gt_publish();
        ReleaseSRWLockExclusive(&rush_lock);
        rush.heard = rush.ui.focus;
        return 1;
    }
    if (gt.want) { gt_do(&g); return 1; }
    int done = 0, begins = 0;
    if (g.act == GA_LEAVE) {
        const int64_t t = (int64_t)(now - g.act_at);
        unsigned stage = 0;
        if (t >= LV_GONE && !gc_left(&g)) { gt_part(); gt.stage = 3; rush_sound(0x3c); return 1; }
        stage = t >= gc_lands(g.act_third) ? 6 : t >= LV_FLY ? 5 : t >= LV_NEW ? 4 : t >= LV_GONE ? 3 : t >= LV_LOOK + 200 ? 2 : t >= 300;
        if (stage > gt.stage) { gt.stage = stage; if (stage != 3) rush_sound(stage == 6 ? 9 : stage == 4 ? RS_BEAT : 1); }
        done = t >= gc_end(&g);
    } else if (g.act) {
        const int64_t t = (int64_t)(now - g.act_at);
        if (gt.stage < 1 && t >= gc_land(&g)) { gt.stage = 1; rush_sound(g.act == GA_GIVE ? RS_BEAT : g.act == GA_MERGE ? 0x3c : 9); }
        if (gt.stage < 2 && g.act == GA_GIVE && g.act_third && t >= GV_FLY + 700) { gt.stage = 2; rush_sound(9); }
        done = t >= gc_end(&g);
        begins = done && g.act == GA_MERGE;
    } else if (g.forging && g.taken) {
        const int64_t t = (int64_t)(now - g.taken_at);
        if (gt.stage < 1 && t >= GM_GO) { gt.stage = 1; rush_sound(9); }
        if (t >= GM_GO + GM_LAND) done = 2;
    } else if (g.forging) {
        const int64_t t = (int64_t)(now - g.forge_at);
        unsigned landed = 0, turned = 0;
        for (int k = 0; k < 3; ++k) { landed += t >= GM_CARD * k + GM_CARD_FLY * 3 / 4; turned += t >= GM_TURN_AT + GM_TURN_NEXT * k + GM_TURN / 2; }
        if (turned > gt.turned || landed > gt.landed) rush_sound(turned == 3 && turned > gt.turned ? RS_BEAT : 1);
        else if (t >= GM_READY && g.over != gt.row) rush_sound(1);
        gt.landed = landed; gt.turned = turned; gt.row = g.over;
    }
    if (gt.told) { rush_sound(3); gt.told = 0; }
    else if (g.asked && g.asked != gt.asked) rush_sound(2);
    else if (g.held && g.held != gt.hand && !g.act) rush_sound(2);
    else if (!g.forging && (g.zone != gt.zone || g.row != gt.row)) rush_sound(1);
    gt.hand = g.held;
    gt.asked = g.asked;
    if (!g.forging) { gt.zone = g.zone; gt.row = g.row; }
    AcquireSRWLockExclusive(&rush_lock);
    RushGate *to = &rush.ui.gate;
    if (done == 1 && to->act_at == g.act_at) {
        if (to->act == GA_LEAVE) { gt_to(RZ_LOOSE, to->loose_count ? to->loose_count - 1u : 0); gt.zone = to->zone; gt.row = to->row; }
        to->act = GA_NONE;
    }
    if (done == 2) {
        to->forging = to->taken = 0;
        memset(to->forge, 0, sizeof to->forge);
        gt_to(RZ_LOOSE, to->loose_count ? to->loose_count - 1u : 0);
        gt.zone = to->zone; gt.row = to->row;
    }
    if (begins) { to->forging = 1; to->forge_at = now; to->over = 1; to->taken = 0; gt.landed = gt.turned = 0; gt.row = 1; }
    gt_line();
    ReleaseSRWLockExclusive(&rush_lock);
    if (done || begins) gt.stage = 0;
    return 1;
}
#endif
