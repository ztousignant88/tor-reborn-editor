/* The title menu: a Rush row that turns the menu into the Rush one, with its
 * own set of save files, and New Game there begins a run. Part of rush_mode.h.
 *
 * The saves of the story are the files GAME-*.xml in the game's save folder.
 * While Rush is on, the game's own save, load and list routines work with
 * RUSH-* instead: they all take the first letters from one text in the game.
 * SYSTEM (options, gallery) stays shared.
 *
 * In the Rush menu the same row leads one step further, to Iron Mode with its files
 * IRON-*. That menu has no list of saves: a run is gone on with, or a new one begun.
 * New Game reads "New Casual Run" in the one and "New Iron Mode Run" in the other. Continue reads "Continue Run",
 * and "Continue Battle" when the quick save was written in a battle (rush_quick.h). */
enum { RUSH_SAVE_NAME = 0xbc5a60, RUSH_ROW_NAMES = 0x697138, RUSH_ROW = 7, RUSH_WORD_W = 536, RUSH_WORD_H = 80 };
enum { RT_RUSH, RT_BACK, RT_IRON, RT_CASUAL, RT_IRON_RUN, RT_BATTLE, RT_RUN, RT_WORDS };        /* our words, in the order of rl_title */
static struct {
    int menu;                                 /* 1: the Rush menu is showing, 2: the one of Iron Mode */
    int shown;                                /* the same, for the rows that were built last */
    unsigned row;                             /* where the cursor stands when the rows are built again */
    int turn;                                 /* changing over: 1 the file name is next, 2 the list is being read */
    int begin;                                /* New Game was chosen in it */
    int back;                                 /* the cursor goes to one row: 1 Options, which were open, 2 the rows are coming up */
    uint8_t first;                            /* the row the game would start on, by its number (menu +0x270) */
    uint64_t since;                           /* when the list was asked for */
    CoopTexture art[RT_WORDS];
} rush_title;
static int ir_quick(void), qs_waits(void);
static void *rush_next_gallery, *rush_next_names[4], *rush_next_pick[3], *rush_next_title_step, *rush_next_title_message, *rush_next_title_end, *rush_next_title_check;

/* The load screen keeps a finished picture of every row, by its number in the list.
 * It empties them only when it finds changed files itself. Here the list is read
 * again on the title menu, so by then nothing is new to it and the rows of the
 * other set of saves would stay. This is the call it uses. */
static void rush_forget_rows(void) {
    uint8_t *store = rv_ptr(mm_base + 0xece610);
    if (!store || !mm_readable(store, 0x40)) return;
    uint8_t *rows = rv_ptr(store + 0x20);
    if (rows && mm_readable(rows, 0x3300)) ((void (*)(void *))COOP_ENGINE(0x4210d0))(rows);
}
static int rush_name_saves(int ours) {
    static const wchar_t name[3][6] = {L"GAME-", L"RUSH-", L"IRON-"};
    uint8_t *text = mm_base + RUSH_SAVE_NAME;
    if (memcmp(text, name[0], 10) && memcmp(text, name[1], 10) && memcmp(text, name[2], 10)) return 0;
    if (!mm_write(text, name[ours], 10)) return 0;
    const LONG was = InterlockedExchange(&rush_saves, ours);
    rush_forget_rows();
    if (!was != !ours) {
        rush_rules(ours != 0);                /* before a save is read: units take their stats and skills from the lists */
        rush_rivals_on(ours != 0);
    }
    op_apply();
    rush_log(ours == 2 ? "Rush: the save files are now those of the iron run (IRON-)." : ours ? "Rush: the save files are now the Rush ones (RUSH-)." : "Rush: the save files are the story's again (GAME-).");
    return 1;
}
enum { RUSH_READING = 6000 };
/* The game reads and writes its saves on a thread of its own. */
static int rush_saver_idle(void) {
    const uint8_t *saver = rv_ptr(mm_base + 0xd69dc8);
    return !saver || !mm_readable(saver, 8) || !rv_ptr(saver);
}
/* The lines of the list are read one by one after it, by the names of that moment. */
static int rush_lines_idle(void) {
    uint8_t *files = rv_ptr(mm_base + 0xf6c770);
    if (!files || !mm_readable(files, 0x90) || !(files = rv_ptr(files + 0x88)) || !mm_readable(files, 8)) return 1;
    void **calls = (void **)(void *)rv_ptr(files);
    return !mm_readable(calls, 0x18) || !((uint8_t (*)(void *, int))calls[2])(files, 1);
}
static int rush_lines_read(void);
/* The game counts who uses a picture and throws it away with the last one. Is ours still the one behind its number?
 * The loader's object has the number at +0xbc, the entry in the list has it at +0x38 and the texture at +0x28.
 * Do not compare that texture with +0xc0 of the loader's object: it is empty in the running game (25 December 2026),
 * although the picture is there and in use. Whoever compared them called every picture lost, at once and every time. */
static uint8_t *rush_pictures(void) {
    uint8_t *all = rv_ptr(mm_base + 0xf6c030);
    if (!all || !mm_readable(all + 0x380, 8) || !(all = rv_ptr(all + 0x380)) || !mm_readable(all, 0x148)) return NULL;
    return all;
}
static int rush_picture_there(const CoopTexture *art) {
    const uint8_t *all = rush_pictures(), *list = all ? rv_ptr(all + 0x30) : NULL;
    if (art->id < 0 || !list || !mm_readable(list + 8 * (size_t)art->id, 8)) return 0;
    const uint8_t *one = rv_ptr(list + 8 * (size_t)art->id), *ours = rv_ptr(art->ref + 0x38);
    return one && ours && mm_readable(one, 0x3c) && mm_readable(ours, 0xc8) && (int)re_u32(ours + 0xbc) == art->id && (int)re_u32(one + 0x38) == art->id && re_u32(one + 0x20) && rv_ptr(one + 0x28);
}
/* The loader finds a picture it has made before by its name (0x168180) and hands the old one out, even if its texture is
 * gone. So a new one needs a new name. Every attempt leaves a little of the game's own memory behind, and that is a fixed
 * room (220 MB) which ends the game when it is full: on 24 December 2026 the check above was wrong, a picture was "made
 * again" in every frame, 500,000 times in one evening. Hence each picture has RUSH_REMAKES of its own in one session, told
 * by the first letter of its name; after that the game's own word stays.
 * It should never come to that: we count ourselves as one of those who use the picture, for good. */
enum { RUSH_REMAKES = 8 };
static CoopTexture *rush_load_image(CoopTexture *art, uint8_t *btx) {
    if (art->ready == 1 && !rush_picture_there(art)) {
        const unsigned remade = btx[52] > '0' && btx[52] <= '9' ? btx[52] - '0' : 0;
        if (remade >= RUSH_REMAKES) return NULL;
        rush_log("Rush: picture %d (%s) is gone from the game's list. Making it again (%u of %u).", art->id, (const char *)btx + 52, remade + 1, (unsigned)RUSH_REMAKES);
        btx[52] = (uint8_t)('1' + remade);
        art->ready = 0;
    }
    const int had = art->ready == 1;
    CoopTexture *there = coop_load_image(art, btx);
    uint8_t *all = there && !had ? rush_pictures() : NULL;
    if (all) ((void (*)(void *, int *))COOP_ENGINE(0x64040))(all, &there->id);
    return there;
}
static CoopTexture *rush_title_art(unsigned which) {
    enum { BYTES = (80 + RUSH_WORD_W * RUSH_WORD_H + 63) & ~63 };
    static _Alignas(16) uint8_t btx[RT_WORDS][BYTES];
    static const char *const name[RT_WORDS] = {"rush_title_new", "rush_title_back", "rush_title_iron", "rush_title_cas", "rush_title_irun", "rush_title_batt", "rush_title_run"};
    if (rush_live != 1 || !rush_data.title) return NULL;
    if (!rush_title.art[which].ready) {
        const uint32_t header[] = {0x00787462, 0x103, RUSH_WORD_W | RUSH_WORD_H << 16, RUSH_WORD_W * 4, 0x0100000d, 0x501, 80, 255, BYTES, 52, 1, 68, 0};
        memcpy(btx[which], header, sizeof header);
        strcpy((char *)btx[which] + 52, name[which]);
        memcpy(btx[which] + 80, rush_data.title + which * RUSH_WORD_W * RUSH_WORD_H, RUSH_WORD_W * RUSH_WORD_H);
    }
    return rush_load_image(rush_title.art + which, btx[which]);
}
static void rush_drop_row(uint8_t *menu, unsigned id) {
    uint32_t row[7], n = min(re_u32(menu + 0x2e8), 7u), to = 0;
    memcpy(row, menu + 0x2cc, sizeof row);
    for (unsigned i = 0; i < n; ++i) if (row[i] != id) row[to++] = row[i];
    memcpy(menu + 0x2cc, row, sizeof row);
    memcpy(menu + 0x2e8, &to, 4);
}
/* Our own row goes above Options. */
static void rush_add_row(uint8_t *menu) {
    uint32_t row[7], n = re_u32(menu + 0x2e8), at = 0;
    memcpy(row, menu + 0x2cc, sizeof row);
    while (at < n && row[at] != 4) ++at;
    if (n >= 7) return;
    memmove(row + at + 1, row + at, (n - at) * 4);
    row[at] = RUSH_ROW;
    ++n;
    memcpy(menu + 0x2cc, row, sizeof row);
    memcpy(menu + 0x2e8, &n, 4);
}
/* The menu has listed its rows up to Credits and asks whether the gallery is
 * open. After this come Gallery (if we say so) and the last row, Exit Game. */
static unsigned rush_title_rows(void *list, unsigned which, uint8_t *menu) {
    const unsigned gallery = ((unsigned (*)(void *, unsigned))rush_next_gallery)(list, which) & 255;
    if (re_u32(menu + 0x2e8) < 3 || re_u32(menu + 0x2e8) > 5) return gallery;
    rush_title.shown = rush_title.menu;
    if (rush_title.menu == 2) {
        const uint32_t alive = ir_look() != 0, row[3] = {alive ? 2 : 0, alive ? 0 : 4, 4}, n = 2 + alive;       /* Continue, New Game, Options */
        memcpy(menu + 0x2cc, row, sizeof row);
        memcpy(menu + 0x2e8, &n, 4);
        return 0;
    }
    if (rush_title.menu) { rush_drop_row(menu, 3); rush_add_row(menu); return 0; }
    for (unsigned i = 0; i < 500 && !rush_live; ++i) Sleep(10);      /* it is there long before the title, but on a very busy computer. Without it Rush would be missing */
    if (rush_live != 1 || !rush_data.title) return gallery;
    for (unsigned i = 0; i < RT_WORDS; ++i) if (!rush_title_art(i)) rush_log("Rush: word %u of the title menu has no picture. The game's own stands in for it.", i);        /* never without the row */
    /* The game has layouts for up to seven rows. Credits gives way. */
    if (re_u32(menu + 0x2e8) + (gallery != 0) + 2 > 7) rush_drop_row(menu, 3);
    rush_add_row(menu);
    return gallery;
}
/* A row is about to get its picture by name. Ours have no name in the game.
 * The words of this menu are only lent to the row: 0xe0850 sets one without
 * counting who uses it, and the next word just takes its place. The other way,
 * 0xe0700, gives up the word that was there before. The row never owned that
 * one, so the game would throw a word away that it still has to draw.
 * But every image gives up what it holds when it goes, ours as well: so ours is
 * counted here once for each image that gets it.
 * The word on a unit's panel (`owned`) is the image's own: there 0xe0700 is the
 * right way, it counts the new one and gives up the old one. */
static int rush_lend_picture(uint8_t *image, int id, int owned) {
    if (!image || !mm_readable(image, 0x3e8)) return 0;
    void **does = (void **)rv_ptr(image);
    const uint8_t *paint = rv_ptr(image + 0x390);
    if (!does || ((int (*)(void *))does[0x148 / 8])(image) != 1) return 0;
    if (!paint || !mm_readable(paint, 0x280) || !rv_ptr(paint + 0x270)) return 0;
    if (owned) { ((void (*)(void *, int *))COOP_ENGINE(0xe0700))(image, &id); return 1; }
    uint8_t *all = rush_pictures();
    if (!all) return 0;
    if ((int)re_u32(paint + 0x268) != id) ((void (*)(void *, int *))COOP_ENGINE(0x64040))(all, &id);
    ((void (*)(void *, int *))COOP_ENGINE(0xe0850))(image, &id);
    return 1;
}
static uintptr_t rush_title_name(unsigned site, uint8_t *node, const char *name) {
    const char *const *names = (const char *const *)(mm_base + RUSH_ROW_NAMES);
    const int in = rush_title.shown;
    const int which = name == names[RUSH_ROW] ? !in ? RT_RUSH : ir_none() ? RT_IRON_RUN : RT_IRON
                      : in && name == names[0] ? in == 2 ? RT_IRON_RUN : RT_CASUAL : in && name == names[5] ? RT_BACK :
                      in && name == names[2] ? (in == 2 ? ir_quick() : qs_waits()) ? RT_BATTLE : RT_RUN : -1;
    if (which >= 0) {
        CoopTexture *art = rush_title_art((unsigned)which);
        if (art && rush_lend_picture(rv_ptr(node + 8), art->id, 0)) return 0;
        if (name == names[RUSH_ROW]) name = names[0];
    }
    return ((uintptr_t (*)(void *, const char *))rush_next_names[site])(node, name);
}
static uintptr_t rush_title_name_0(uint8_t *node, const char *name) { return rush_title_name(0, node, name); }
static uintptr_t rush_title_name_1(uint8_t *node, const char *name) { return rush_title_name(1, node, name); }
static uintptr_t rush_title_name_2(uint8_t *node, const char *name) { return rush_title_name(2, node, name); }
static uintptr_t rush_title_name_3(uint8_t *node, const char *name) { return rush_title_name(3, node, name); }

static void rush_put32(uint8_t *at, uint32_t value) { memcpy(at, &value, 4); }
/* The way Load leaves the title: fade out, then tell the title scene to end. */
static void rush_title_leave(uint8_t *menu) {
    static uint32_t black = 0xff000000;
    ((void (*)(void *, unsigned))COOP_ENGINE(0x4af450))(menu, 1);
    const int frames = (int)((float (*)(void *, const char *))COOP_ENGINE(0x27b4e0))(menu, (const char *)mm_base + 0x697400);
    ((void (*)(void *, uint32_t *, int, int, unsigned))COOP_ENGINE(0x4ac4f0))(menu, &black, frames, 9, 0);
    ((void (*)(void *, unsigned))COOP_ENGINE(0x279840))(menu, 0);
    rush_put32(menu + 0x234, 0);
    rush_sound(RS_AWARD);
    ((void (*)(void))COOP_ENGINE(0x32b5c0))();
    uint8_t *game = rv_ptr(mm_base + 0xce4e30);
    if (game && mm_readable(game + 0x6a0, 1)) game[0x6a0] = 0;
}
/* The rows on screen stop listening, as when the game leaves this menu. Its own
 * way back (rush_title_step) makes the new rows listen. */
static void rush_title_quiet(uint8_t *menu) {
    uint8_t *rows = rv_ptr(menu + 0x2f8);
    ((void (*)(void *, unsigned))COOP_ENGINE(0x279840))(menu, 0);
    ((void (*)(void *, unsigned))COOP_ENGINE(0x2687f0))(rv_ptr(menu + 0x300), 0);
    if (rows) rush_put32(rows + 0x10c, re_u32(rows + 0x10c) & ~1u);
}
static uintptr_t rush_title_pick(unsigned site, uint8_t *menu, uint8_t *event, uint8_t sound) {
    const uint32_t what = re_u32(event + 8), at = re_u32(event + 0x10), n = re_u32(menu + 0x2e8);
    if (what == 3 && at < n && at < 7) {
        const unsigned id = re_u32(menu + 0x2cc + 4 * at);
        if (rush_title.turn || rush.ui.ask || rush.ui.opt.open) return 0;
        if (rush_title.menu && id == 4) {                   /* Options: ours, over the menu that waits */
            rush_put32(menu + 0x330, at);
            rush_put32(menu + 0x230, 7);
            rush_title.row = at;
            rush_title.back = 1;
            rush_title_quiet(menu);
            rush_sound(2);
            op_open(rush_title.shown == 2);
            return 0;
        }
        if (id == RUSH_ROW || (rush_title.menu && id == 5)) {
            rush_put32(menu + 0x330, at);
            rush_put32(menu + 0x230, 7);                   /* no state of the game's: the menu waits */
            rush_title.menu += id == RUSH_ROW ? 1 : -1;
            rush_title.turn = 1;
            rush_title.row = 0;
            rush_title_quiet(menu);
            rush_sound(id == RUSH_ROW ? 2 : 3);
            return 0;
        }
        if (rush_title.menu && !id) {
            rush_put32(menu + 0x330, at);
            if (rush_title.menu == 2 && ir_alive()) {      /* there is a run: this would be its end */
                rush_put32(menu + 0x230, 7);
                rush_title.row = at;
                rush_title_quiet(menu);
                rush_sound(2);
                ir_ask();
                return 0;
            }
            rush_title.begin = 1;
            rush_title_leave(menu);
            return 0;
        }
    }
    return ((uintptr_t (*)(void *, void *, uint8_t))rush_next_pick[site])(menu, event, sound);
}
static uintptr_t rush_title_pick_0(uint8_t *menu, uint8_t *event, uint8_t sound) { return rush_title_pick(0, menu, event, sound); }
static uintptr_t rush_title_pick_1(uint8_t *menu, uint8_t *event, uint8_t sound) { return rush_title_pick(1, menu, event, sound); }
static uintptr_t rush_title_pick_2(uint8_t *menu, uint8_t *event, uint8_t sound) { return rush_title_pick(2, menu, event, sound); }
/* Every frame of the menu. Changing over takes two steps, each when the saver rests. */
static uintptr_t rush_title_step(uint8_t *menu, void *event) {
    const unsigned state = re_u32(menu + 0x230);
    rush.stepped = rush_ms();
    if (rush.ui.ask) {
        const unsigned chosen = ir_answer();
        if (chosen == 1) { rush_title.begin = 1; rush_title_leave(menu); }
    }
    if (rush.ui.opt.open) {
        rush_poll_mouse();
        rush_poll_pad(GetTickCount64());
        op_step();
    }
    if (rush_title.back == 2 && !state && re_u32(menu + 0x234) == 11 && !menu[0x271]) { menu[0x270] = rush_title.first; rush_title.back = 0; }
    if (state == 7 && !rush_title.turn && !rush_title.begin && !rush.ui.ask && !rush.ui.opt.open) rush_title.turn = 2;      /* the same rows again, and they listen */
    /* Continue was chosen and the menu is back: the save could not be read. The one before it, then. */
    if (!state && re_u32(menu + 0x234) == 11 && ir_missed()) { rush_title_quiet(menu); rush_put32(menu + 0x230, 7); rush_title.row = 0; rush_title.turn = 2; }
    ir_panel(rush_title.menu == rush_title.shown && rush_title.turn != 1 && !rush_title.begin && (!state || state == 7) ? (int)rush_title.menu : 0);
    if (!rush_title.turn) rush_title.since = rush_ms();
    const int late = rush_ms() - rush_title.since > RUSH_READING;                                                             /* never for ever */
    if (rush_title.turn && rush_saver_idle() && (rush_title.turn == 1 ? rush_lines_idle() : late || rush_lines_read())) {
        if (rush_title.turn == 2 && late) rush_log("Rush: the list of saves took too long. The menu shows what is known.");
        if (rush_title.turn == 1) {
            if (!rush_name_saves(rush_title.menu)) { rush_title.menu = 0; rush_log("Rush: the save names look different in this version. Rush stays closed."); }
            ((void (*)(void))COOP_ENGINE(0x32aed0))();
            rush_title.turn = 2;
            rush_title.since = rush_ms();
        } else {
            rush_title.turn = 0;
            /* The new menu can have fewer rows than the old one. The game looks up the
             * row the cursor was on and does not expect it to be gone. */
            rush_put32(menu + 0x330, rush_title.row);
            rush_put32(menu + 0x334, 0xffffffffu);
            const int waits = rush_title.menu == 1 && !rush_title.row && qs_waits();
            if (rush_title.back == 1 || waits) {             /* the cursor stays on Options, or goes to the battle that waits */
                if (rush_title.back != 2) rush_title.first = menu[0x270];
                menu[0x270] = rush_title.back == 1 ? 4 : 2;
                rush_title.back = 2;
            }
            ((void (*)(void *))COOP_ENGINE(0x4aee30))(menu);
            ((void (*)(void *, unsigned))COOP_ENGINE(0x4ac580))(menu, 0);
            rush_put32(menu + 0x234, 1);
            rush_put32(menu + 0x230, 0);
            menu[0x248] = 0;
        }
    }
    return ((uintptr_t (*)(void *, void *))rush_next_title_step)(menu, event);
}
/* Message 9 ends the title by loading a save. For a new run nothing is loaded. */
static uintptr_t rush_title_message(uint8_t *title, uint8_t *message) {
    const uintptr_t result = ((uintptr_t (*)(void *, void *))rush_next_title_message)(title, message);
    if (re_u32(message + 8) == 9 && rush_title.begin) rush_put32(title + 0x320, 4);
    return result;
}
static uintptr_t rush_title_end(uint8_t *title) {
    if (rush_title.begin) {
        const uint32_t fade[3] = {0xff000000, 0, 0x80};
        rush_title.begin = 0;
        rush_begin();
        ((void (*)(unsigned, const void *))COOP_ENGINE(0x294550))(4, fade);
        ((void (*)(void))COOP_ENGINE(0x2d0ba0))();
    }
    return ((uintptr_t (*)(void *))rush_next_title_end)(title);
}
/* The title scene has just been entered and looks for save files. Whatever was
 * played before, the menu starts with the story's own. */
static uintptr_t rush_title_check(void *out) {
    if (rush_saves) rush_name_saves(0);
    rush_title.menu = rush_title.turn = rush_title.begin = 0;
    rush_title.row = 0;
    rush_restore();
    rush_forget();
    return ((uintptr_t (*)(void *))rush_next_title_check)(out);
}
