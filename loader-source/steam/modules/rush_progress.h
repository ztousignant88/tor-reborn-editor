/* The first page of the Warren Report, in a run. It stays the page the player knows; what means nothing in a run is changed:
 * the days of the campaign and the uses of the Chariot go, the play time comes down to where the campaign stood, and the three
 * lines under "Progress", which counted battles, items and events of the story in percent, tell of this run:
 *
 *   Bonus Objectives   how many were met, of how many in the battles won; beside it the last battles
 *   Items              how many different ones were found; beside it the game's own count for each kind
 *   Trials             how much of the challenges of the Palace was won, in percent; beside it the same for each rank. In percent, so that
 *                      nobody reads there how many there are (the user, 28 December 2026)
 *
 * The game makes the page anew every time the report opens (0x4C80A0, then 0x4C8300), so nothing has to be put back for the
 * story. Each line is written into one row that serves for all of them, and then copied (0x26A7C0): there our words go in. The
 * window beside them (0x4C8C90, whenever the cursor comes to a line) is filled by the game first and by us after it.
 * Part of rush_mode.h, game thread. */
#ifndef RUSH_PROGRESS_H
#define RUSH_PROGRESS_H
enum { WP_NODES = 0x110, WP_TIME = 0xe6546205, WP_CAMPAIGN = 0x7186bb8d, WP_TOPIC = 0x6400bca7, WP_VALUE = 0x8a0edd8b, WP_PERCENT = 0xfd09ed1d, WP_SLASH = 0x8099a175,
       WP_LINES = 3, WP_DOWN = 55, WP_RIGHT = 37, WP_GOALS = 10,
       WP_LIST = 0x238, WP_ROWS = 0x240, WP_TITLE = 0x248, WP_ICON = 0x250, WP_ITEM = 0x258, WP_MET = 0x260, WP_OF = 0x268, WP_SHOWN = 0x270 };
static struct {
    uint8_t *page;                                           /* the page that is being made, in a run */
    struct { uint8_t *node; float x, y; } moved[2];          /* where we have put these parts */
    unsigned met, of, orb; int judged;                       /* the bonus objectives of the battle that was just won */
    char row[PF_LAST][112], value[WP_LINES][32], share[RD_RANKS][8], help[160];
} wp;
static void *wp_next_page, *wp_next_line, *wp_next_window, *wp_next_judge;

/* ---- the record ---- */
/* The game has gone through the objectives of a battle that is over (0x34F2E0): 32 bytes each, +0x18 is 1 for one that was met; +0x140: how many. */
static void wp_judge(uint8_t *goals, uint8_t *result, void *units) {
    ((void (*)(uint8_t *, uint8_t *, void *))wp_next_judge)(goals, result, units);
    if (!rush_run()) return;
    wp.of = min(goals[0x140], WP_GOALS + 0u);
    wp.met = wp.orb = 0;
    for (unsigned i = 0; i < wp.of; ++i) {
        if (goals[0x20 * i + 0x18] != 1) continue;
        ++wp.met;
        if (i < RUSH_GOALS && pd.loan[0].orb && rush.battle.prize[i] < rush_data.n_prizes) {
            const RushPrize *p = rush_data.prizes + rush.battle.prize[i];
            if (p->pool == RP_ORB) wp.orb = p->item;
        }
    }
    wp.judged = 1;
}
static void wp_begin(void) { wp.judged = 0; wp.orb = 0; }
static unsigned wp_earned_orb(void) { return wp.judged ? wp.orb : 0; }
/* Back on the map from a battle that had begun. */
static void wp_fought(int victory) {
    PdFought *f = &pd.fought;
    const unsigned map = rush.battle.map;
    memmove(f->last + 1, f->last, sizeof f->last - sizeof *f->last);
    f->last[0].site = map < rush_data.n_maps ? (uint16_t)rr_site_of(rush_data.maps[map].id) : 0;
    f->last[0].met = victory && wp.judged ? (uint8_t)wp.met : 0;
    f->last[0].of = !victory ? PF_LEFT : wp.judged ? (uint8_t)wp.of : 0;
    f->count = (uint8_t)min(f->count + 1u, PF_LAST + 0u);
    if (victory && wp.judged) { f->met = (uint16_t)min(f->met + wp.met, 9999u); f->of = (uint16_t)min(f->of + wp.of, 9999u); }
    if (victory) rush_log("Rush: %u of %u bonus objectives were met, %u of %u in this run.", f->last[0].met, f->last[0].of, f->met, f->of);
    wp.judged = 0;
}

/* ---- the game's own ways with a part of a page ---- */
static uint8_t *wp_node(uint8_t *page, unsigned part) { return ((uint8_t *(*)(uint8_t *, unsigned))COOP_ENGINE(0x266360))(page + WP_NODES, part); }
static void wp_text(uint8_t *node, const char *text) { if (node) ((void (*)(void *, const char *, uint8_t, uint8_t))COOP_ENGINE(0x2634f0))(node, text, 1, 1); }
static void wp_figure(uint8_t *node, const char *text) { if (node) ((void (*)(void *, const char *))COOP_ENGINE(0x269160))(node, text); }
static void wp_number(uint8_t *node, unsigned value) { if (node) ((void (*)(void *, unsigned))COOP_ENGINE(0x268a30))(node, value); }
static void wp_show(uint8_t *node, int on) { if (node) ((void (*)(void *, int, int))(*(void ***)node)[1])(node, on, 1); }
/* Moved from where it stands by the game's own word, and only once. */
static void wp_move(unsigned which, uint8_t *node, float right, float down) {
    if (!node) return;
    float at[2];
    memcpy(at, node + 0x28, sizeof at);
    if (wp.moved[which].node == node && wp.moved[which].x == at[0] && wp.moved[which].y == at[1]) return;
    wp.moved[which].node = node;
    wp.moved[which].x = at[0] + right;
    wp.moved[which].y = at[1] + down;
    ((void (*)(void *, float, float))COOP_ENGINE(0x269330))(node, wp.moved[which].x, wp.moved[which].y);
}

/* ---- the page ---- */
static unsigned wp_items(unsigned kind, unsigned *of) {      /* kind 0: all six */
    unsigned found = 0;
    *of = 0;
    for (unsigned k = kind ? kind : 1; k <= (kind ? kind : 6); ++k) {
        uint32_t n[2] = {0};
        ((void (*)(void *, uint32_t *, unsigned))COOP_ENGINE(0x442e10))(mm_base + 0xeee3e4, n, k);
        found += n[0]; *of += n[1];
    }
    return found;
}
static unsigned wp_trials(unsigned rank, unsigned *of) {     /* rank RD_RANKS: all */
    unsigned won = 0;
    *of = 0;
    for (unsigned i = 0; i < RD_DARES; ++i) if (rank == RD_RANKS || rush_dares[i].rank == rank) { ++*of; won += pd_has(pd.beaten, rush_dares[i].number) != 0; }
    return won;
}
/* Something won is never 0, and only everything is 100. */
static unsigned wp_share(unsigned rank) {
    unsigned of;
    const unsigned won = wp_trials(rank, &of);
    return !won ? 0 : won >= of ? 100 : max(1u, min(99u, (won * 100 + of / 2) / of));
}
static void wp_line(uint8_t *page, unsigned line) {
    static const char *const name[WP_LINES] = {"Bonus Objectives", NULL, "Trials"};      /* Items: the game's own word */
    unsigned n, of = 0;
    if (line == 0) { n = pd.fought.met; of = pd.fought.of; }
    else if (line == 1) { unsigned all; n = wp_items(0, &all); }
    else n = wp_share(RD_RANKS);
    if (line == 2) snprintf(wp.value[line], sizeof wp.value[line], "%u%%", n);
    else snprintf(wp.value[line], sizeof wp.value[line], !of ? "%u" : n > 99 || of > 999 ? "%u/%u" : "%u / %u", n, of);      /* room for the figures: 200 units, and "100 / 150" is 207 */
    if (name[line]) wp_text(wp_node(page, WP_TOPIC), name[line]);
    wp_figure(wp_node(page, WP_VALUE), wp.value[line]);
}
static uintptr_t wp_row(void *list, unsigned line, unsigned way) {
    if (wp.page && line < WP_LINES) {
        if (!line) {                                         /* no percent; the figures stand on that word, and end where those above them do */
            uint8_t *percent = wp_node(wp.page, WP_PERCENT);
            wp_text(percent, " ");
            wp_move(1, percent, WP_RIGHT, 0);
        }
        wp_line(wp.page, line);
    }
    return ((uintptr_t (*)(void *, unsigned, unsigned))wp_next_line)(list, line, way);
}
static uintptr_t wp_open(uint8_t *page) {
    wp.page = rush_run() ? page : NULL;
    const uintptr_t back = ((uintptr_t (*)(uint8_t *))wp_next_page)(page);
    if (wp.page) {
        wp_show(wp_node(page, WP_CAMPAIGN), 0);
        wp_move(0, wp_node(page, WP_TIME), 0, WP_DOWN);
    }
    wp.page = NULL;
    return back;
}

/* ---- the window beside it ---- */
/* share: these words stand where the second figure stands, alone. The game's number and its words go into the same part, with the same letters
 * (0x268A30, 0x269160; both styles are Amery, which has the percent sign), and a number that comes after them is always written. */
static void wp_entry(uint8_t *w, unsigned row, const char *text, const char *icon, int figures, unsigned n, unsigned of, const char *share) {
    if (icon) ((uintptr_t (*)(void *, const char *))COOP_ENGINE(0x264730))(rv_ptr(w + WP_ICON), icon);
    wp_show(rv_ptr(w + WP_ICON), icon != NULL);
    wp_text(rv_ptr(w + WP_ITEM), text);
    wp_show(rv_ptr(w + WP_ITEM), 1);
    wp_number(rv_ptr(w + WP_MET), n);
    if (share) wp_figure(rv_ptr(w + WP_OF), share); else wp_number(rv_ptr(w + WP_OF), of);
    wp_show(rv_ptr(w + WP_MET), figures);
    wp_show(wp_node(w, WP_SLASH), figures);
    wp_show(rv_ptr(w + WP_OF), figures || share);
    ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x26a7c0))(rv_ptr(w + WP_LIST), row, 0xffffffffu);
}
static void wp_rows(uint8_t *w, unsigned n) { ((void (*)(void *, unsigned))COOP_ENGINE(0x280320))(rv_ptr(w + WP_ROWS), n); }
static void wp_battles(uint8_t *w) {
    const PdFought *f = &pd.fought;
    const unsigned n = min(f->count, PF_LAST + 0u);
    wp_rows(w, n ? n : 1);
    if (!n) wp_entry(w, 0, rush.battles ? "None recorded yet" : "No battles yet", NULL, 0, 0, 0, NULL);
    for (unsigned i = 0; i < n; ++i) {
        const int left = f->last[i].of == PF_LEFT;
        snprintf(wp.row[i], sizeof wp.row[i], left ? "%s (Retreat)" : "%s", rr_place(f->last[i].site));
        wp_entry(w, i, wp.row[i], left ? NULL : "complete_icon009", !left && f->last[i].of, f->last[i].met, left ? 0 : f->last[i].of, NULL);
    }
}
static void wp_ranks(uint8_t *w) {
    static const char *const name[RD_RANKS] = {"Dares", "Ordeals", "Nightmares"};
    wp_rows(w, RD_RANKS);
    for (unsigned i = 0; i < RD_RANKS; ++i) { snprintf(wp.share[i], sizeof wp.share[i], "%u%%", wp_share(i)); wp_entry(w, i, name[i], NULL, 0, 0, 0, wp.share[i]); }
}
static void wp_window(uint8_t *w, unsigned line) {
    const int fresh = re_u32(w + WP_SHOWN) != line;
    ((void (*)(uint8_t *, unsigned))wp_next_window)(w, line);
    if (!rush_run() || line >= WP_LINES) return;
    static const char *const title[WP_LINES] = {"Last Battles", NULL, "Trials"},
                      *const help[WP_LINES] = {"The last battles of this run, and how many of their bonus objectives were met.", "The different items found in this run.",
                                               "The challenges of the Palace of the Dead won in this run."};
    if (title[line]) wp_text(rv_ptr(w + WP_TITLE), title[line]);
    if (fresh && line != 1) {
        if (line) wp_ranks(w); else wp_battles(w);
        wp_show(rv_ptr(w + WP_MET), 1);                      /* the game never looks whether they are there */
        wp_show(wp_node(w, WP_SLASH), 1);
        wp_show(rv_ptr(w + WP_OF), 1);
    }
    ((uintptr_t (*)(void *, unsigned, const char *, int, uint8_t))COOP_ENGINE(0x2ea9e0))(w, 0, help[line], -1, 1);
}
#endif
