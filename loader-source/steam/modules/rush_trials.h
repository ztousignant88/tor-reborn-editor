/* The trials of a run, in the place of the titles of the Warren Report. The user, 27 December 2026: "Make titles a collection of the
 * Challenges ... have them populate in as the player is doing them this is per run. Rename Titles to Ordeals or something that
 * fits". An Ordeal is already the middle one of the Palace's three ranks (Dare, Ordeal, Nightmare), so all of them together are
 * called trials here; the word stands in TRIALS_NAME, and as a picture in rush_word.h.
 *
 * The page is the game's own. It keeps its list in the report's root: +0x6405 which entries are shown, a byte each, +0x6494 how many,
 * +0x6498 the title that is worn or -1, +0x6488 the entries (100 of them), 32 bytes each: +0 2 for "has it", +8 name, +0x10 the
 * line of help, +0x18 its number. The game makes all of that anew each time the page opens (0x48b060); in a run we write ours over
 * it right afterwards. Nothing of a title is set in the save, and pressing one does nothing.
 *   A challenge comes in when it is sworn, with an empty mark, and gets the game's medal when it is won. Both are in the save of the
 * run already (rush_hall.h), so this keeps nothing of its own, and whatever is added to rush_dare.h appears here by itself.
 *   The button of the report's own menu gets another name and line of help the way the rivals get theirs (rival_report.h): copies of two lists of
 * the game with one row more. The story has its titles as ever. */
#ifndef RUSH_TRIALS_H
#define RUSH_TRIALS_H
#define TRIALS_NAME "Trials"
enum { TR_SHOWN = 0x6405, TR_ENTRIES = 0x6488, TR_MOST = 0x6490, TR_COUNT = 0x6494, TR_WORN = 0x6498, TR_ROW = 32, TR_ROOM = 100, TR_HEAD = 0x71,
       TR_KIND = 6, TR_COMMAND = 264, TR_WORDS = 7000 };
static const char tr_label[] = TRIALS_NAME, tr_hint[] = "Look back on the trials of the Palace of the Dead in this run.", tr_nothing[] = "Swear a challenge in the Palace of the Dead, and it will appear here.";
static struct { CoopTexture art; char name[TR_ROOM][64], help[TR_ROOM][256]; int won; } ts;
/* The challenges of this run: the one that is sworn first, then those that were won, by rank. */
static unsigned tr_list(const RushDare *list[TR_ROOM]) {
    unsigned n = 0;
    const RushDare *now = rush_dare(pd.sworn);
    if (now) list[n++] = now;
    for (unsigned rank = 0; rank < RD_RANKS; ++rank)
        for (unsigned i = 0; i < RD_DARES && n < TR_ROOM; ++i) {
            const RushDare *d = rush_dares + i;
            if (d != now && d->rank == rank && pd_has(pd.beaten, d->number)) list[n++] = d;
        }
    return n;
}
static void (*tr_next_build)(uint8_t *);
static void tr_build(uint8_t *root) {
    tr_next_build(root);
    if (!rush_run() || !mm_readable(root + TR_SHOWN, TR_WORN + 2 - TR_SHOWN)) return;
    uint8_t *entry = rv_ptr(root + TR_ENTRIES);
    if (re_u32(root + TR_MOST) != TR_ROOM || !entry || !mm_readable(entry, TR_ROOM * TR_ROW)) { rush_log("Rush: the page of the titles is not the one we know."); return; }
    static const char *const rank[RD_RANKS] = {"Dare", "Ordeal", "Nightmare"};
    const RushDare *list[TR_ROOM];
    const unsigned n = tr_list(list);
    memset(root + TR_SHOWN, 0, 128);                         /* without any, the page still asks for the line of help of the first */
    for (unsigned i = 0; i < n || !i; ++i) {
        const char *name = "", *help = tr_nothing;
        uint32_t state = 2;
        if (i < n) {
            const RushDare *d = list[i];
            const int now = d->number == pd.sworn, won = pd_has(pd.beaten, d->number);
            snprintf(ts.name[i], sizeof ts.name[i], "%ls   (%s)", d->name, rank[d->rank]);
            snprintf(ts.help[i], sizeof ts.help[i], "%s%ls", !now ? "" : won ? "Won, and sworn again for your next battle. " : "Sworn for your next battle. ", rush_rule(d, now ? pd.guest.team : 0));
            name = ts.name[i]; help = ts.help[i];
            state = won ? 2 : 1;
        }
        uint8_t *e = entry + TR_ROW * i;
        memcpy(e, &state, 4); memcpy(e + 8, &name, 8); memcpy(e + 16, &help, 8); memcpy(e + 24, &i, 4);
        root[TR_SHOWN + i] = (uint8_t)i;
    }
    const uint16_t none = 0xffff;
    memcpy(root + TR_COUNT, &n, 4);
    memcpy(root + TR_WORN, &none, 2);
}
/* A row is drawn: its state, whether it is new, and its mark. */
static unsigned (*tr_next_state)(uint8_t *, unsigned);
static unsigned tr_state(uint8_t *root, unsigned row) { const unsigned state = tr_next_state(root, row); ts.won = state != 1; return state; }
static unsigned (*tr_next_new)(uint8_t *, unsigned);
static unsigned tr_new(uint8_t *root, unsigned row) { return rush_run() ? 0 : tr_next_new(root, row); }
static uintptr_t (*tr_next_mark)(void *, const char *);
static uintptr_t tr_mark(void *node, const char *picture) { return tr_next_mark(node, rush_run() && !ts.won ? "wr_parts00_list_icon_0002" : picture); }
static void (*tr_next_wear)(uint8_t *, unsigned);
static void tr_wear(uint8_t *page, unsigned row) { if (!rush_run()) tr_next_wear(page, row); }
/* The words above the list. */
static const char *(*tr_next_head)(uint8_t *, unsigned);
static const char *tr_head(uint8_t *root, unsigned which) { return rush_run() && which == TR_HEAD ? "TRIALS" : tr_next_head(root, which); }
/* The heading of the page (rival_report.h, rw_title). */
static int tr_heading(void *node, const char *name) {
    if (!name || strcmp(name, "wr_text_img_title_06") || !rush_run() || !rl_trials[0]) return 0;
    const CoopTexture *art = rush_load_image(&ts.art, rl_trials);
    return art && rush_lend_picture(rv_ptr((uint8_t *)node + 8), art->id, 1);
}
/* The number of the command with our words, 0 without one. */
static const uint8_t *tr_table(unsigned at, unsigned step, unsigned *n) {
    const uint8_t *list = rv_ptr(mm_base + at);
    if (!list || !mm_readable(list, 16) || memcmp(list, "xlce", 4) || re_u32(list + 8) != 16 || re_u32(list + 12) != step) return NULL;
    *n = re_u32(list + 4);
    return *n <= 4096 && mm_readable(list, 16 + (size_t)*n * step) ? list : NULL;
}
static unsigned tr_command(void) {
    enum { WORDS = 0xce49b0 + 7 * 8, COMMANDS = 0xce49a8 };
    for (int lent = 0; ; lent = 1) {
        unsigned n, m;
        const uint8_t *words = tr_table(WORDS, 16, &n), *commands = tr_table(COMMANDS, 24, &m);
        if (!words || !commands || m <= TR_COMMAND) return 0;
        for (unsigned i = TR_COMMAND + 1; i < m; ++i) {
            const unsigned w = rv_u16(commands + 16 + 24 * i);
            if (w >= TR_WORDS && w - TR_WORDS < n && (const char *)rv_ptr(words + 16 + 16 * (w - TR_WORDS)) == tr_label) return i;
        }
        const unsigned stock = rv_u16(commands + 16 + 24 * TR_COMMAND);
        const char *called = stock >= TR_WORDS && stock - TR_WORDS < n ? (const char *)rv_ptr(words + 16 + 16 * (stock - TR_WORDS)) : NULL;
        if (lent || n >= 1000 || !called || !mm_readable(called, 40) || strcmp(called, "COMMAND_LC_COMMAND_NAME_WRMAIN06_NAME")) return 0;
        uint8_t *more = calloc(1, 16 + 16 * ((size_t)n + 1)), *own = calloc(1, 16 + 24 * ((size_t)m + 1));
        if (!more || !own) { free(more); free(own); return 0; }
        memcpy(more, words, 16 + 16 * (size_t)n); memcpy(own, commands, 16 + 24 * (size_t)m);
        const uint32_t n1 = n + 1, m1 = m + 1;
        memcpy(more + 4, &n1, 4); memcpy(own + 4, &m1, 4);
        const char *const say[2] = {tr_label, tr_hint};
        memcpy(more + 16 + 16 * n, say, 16);
        uint8_t *row = own + 16 + 24 * m;                    /* the game's own for the titles, picture and all, with other words */
        memcpy(row, commands + 16 + 24 * TR_COMMAND, 24);
        const uint16_t w = (uint16_t)(TR_WORDS + n);
        memcpy(row, &w, 2);
        memcpy(mm_base + WORDS, &more, 8); memcpy(mm_base + COMMANDS, &own, 8);
    }
}
/* The report makes its menu (rival_report.h, rw_commands). */
static void tr_button(uint8_t *args) {
    uint8_t *master = rv_ptr(args + 8), *rows = rv_ptr(args + 16);
    const unsigned n = rv_u16(args + 24);
    if (!rush_run() || !master || !mm_readable(master, 0xae0) || rows != master + 0x270 || !n || n > 16) return;
    for (unsigned i = 0; i < n; ++i) {
        uint8_t *p = rows + i * RW_ROW;
        if (re_u32(p) != TR_KIND || re_u32(p + 0x10) != TR_COMMAND) continue;
        const uint32_t command = tr_command();
        if (!command) { rush_log("Rush: the button of the trials keeps the game's name."); return; }
        const char *const say[2] = {tr_label, tr_hint};
        memcpy(p + 0x10, &command, 4);
        memcpy(p + 0x18, say, 16);
        return;
    }
}
#endif
