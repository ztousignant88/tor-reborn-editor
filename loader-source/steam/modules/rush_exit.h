/* Three things that would show what lies behind the Rush screen.
 *
 * The map of the world: in a run nothing of it is to be seen. The Rush screen comes up with the
 * map's first step and lies over it while it loads, fades in and saves (rush_early in rush_mode.h).
 * What is chosen meanwhile waits until the map rests. On the way to a battle it is black, on the
 * way to a shop or a unit's page our screen stays until the map has gone dark. All this only while
 * the map's steps come, and not for long if something else is up.
 *
 * What stands on the map: the game's own windows (Options, Save, Load) lie over it. In a run it
 * is a map and nothing more, without Denam, the places and the way between them.
 *
 * The question before the game closes (Alt+F4, the X of the window): the game stops the map
 * and opens a window of its own, which our screen would hide. While our screen is up we ask,
 * with the game's words, in its window's look. The rest is left to the game. */
enum { RUSH_COMING = 1, RUSH_GOING, RUSH_VISITING, RQ_STATE = 0xece604, RQ_RESULT = 0xece608, RQ_WHICH = 0xece60c };
static struct {
    unsigned cover, spent, odd, bare, asked, over, chosen, mine;      /* chosen: 1 yes, 2 no; mine: the question is our own, on the title menu (rush_iron.h) */
    unsigned early, keys;                                       /* our screen is up while the map comes; it takes keys */
    unsigned steps, longest, state[16], at[16];                 /* the way back, for the log */
    ULONGLONG from, victory;
    uint8_t *map;
} rx;

/* Under rush_lock, from any thread. */
static int rush_covering(void) { return rx.cover && (rush.ui.ask || GetTickCount64() - rush.last < (rx.cover == RUSH_COMING ? 3000u : 400u)); }
/* Our screen is up: over a map that rests, or over one that still moves. */
static int rush_showing(void) { return rush.ui.open && (!rx.cover || rush.held || rush_covering()); }
/* The game shows an error of its own about a save: nothing of ours may lie over it. */
static int rush_aside(void) {
    const uint8_t *errors = rv_ptr(mm_base + 0xece630);
    return errors && mm_readable(errors, 0x28) && re_u32(errors + 0x20);
}
static void rush_cover(unsigned how) {
    AcquireSRWLockExclusive(&rush_lock);
    rx.cover = how;
    ReleaseSRWLockExclusive(&rush_lock);
    rx.spent = rx.odd = 0;
}
/* Takes away what lies over a map that does not rest. */
static void rush_drop(void) {
    const int up = !rush.held && rush.ui.open;
    if (up) rush_hide();
    rush_cover(0);
    rx.early = rx.keys = 0;
}
static void rush_uncover(void) { rush_drop(); rx.bare = 0; rx.map = NULL; }
static int rush_idle(const uint8_t *ui);
static void rush_early(void);
/* The map comes up. States 2 to 9, 0x15 and 1; 0x16: the game saves by itself. Pages and shops
 * (0x11, 0x12) lie over a map that waits: gone when the page is no more, or when the shop says so. */
static int rush_coming(const uint8_t *ui) {
    if (!mm_readable(ui, 0x1069)) return 0;
    const unsigned state = ui[0x1065];
    return (state && state < 10) || state == 0x15 || state == 0x16 || (state == 0x11 && !rv_ptr(mm_base + 0xf32868)) || (state == 0x12 && mm_base[0xc9b8d8]);
}
static void rush_way(const char *how) {
    char line[300];
    unsigned n = 0;
    line[0] = 0;
    for (unsigned i = 0; i < rx.steps && n < sizeof line - 24; ++i) n += (unsigned)snprintf(line + n, sizeof line - n, " %x:%u", rx.state[i], rx.at[i]);
    rush_log("Rush: %s after %u ms (state:ms%s; longest step %u).", how, (unsigned)(GetTickCount64() - rx.from), line, rx.longest);
}
/* Every step of the map while the Rush screen is not up. gap: ms since the last one. */
static void rush_step_cover(const uint8_t *ui, int run, unsigned gap) {
    const unsigned state = mm_readable(ui, 0x1069) ? ui[0x1065] : 0;
    const int coming = rush_coming(ui);
    if (rx.map != ui || (!coming && state != 10)) { rx.map = (uint8_t *)ui; rx.bare = 0; }
    if (!run) { if (rx.cover) rush_drop(); return; }
    if (coming && !rx.bare && rx.cover != RUSH_COMING) {
        if (rx.cover) rush_drop();
        rx.early = rx.steps = rx.longest = 0;
        rx.from = GetTickCount64();
        rush_cover(RUSH_COMING);
        gap = 0;
    }
    if (!rx.cover) return;
    if (rx.cover == RUSH_COMING) {
        rx.longest = max(rx.longest, gap);
        if (rx.steps < 16 && (!rx.steps || rx.state[rx.steps - 1] != state)) { rx.state[rx.steps] = state; rx.at[rx.steps++] = (unsigned)(GetTickCount64() - rx.from); }
    }
    gap = min(gap, 100u);
    if (rx.cover == RUSH_GOING) { if ((rx.spent += gap) > 4000) rush_cover(0); return; }
    if (rx.cover == RUSH_VISITING) { if ((rx.spent += gap) > 900 || (state != 10 && state != 0x10)) rush_drop(); return; }       /* dark by now: the page or the shop comes */
    if (state == 9 || state == 0x15 || state == 1 || state == 10) rx.spent += gap;
    rx.odd = state == 10 && !rush_idle(ui) ? rx.odd + gap : 0;
    if ((!coming && state != 10) || rx.odd > 800 || rx.spent > 9000) {
        rush_log("Rush: the map is shown (state %u, step %u/%u/%u).", state, ui[0x1066], ui[0x1067], ui[0x1068]);
        rush_way("given up");
        rush_drop();
        rx.bare = 1;
        return;
    }
    rush_early();
}

/* ---- the question ---- */
static void rush_ask_answer(unsigned chosen) { if (!rx.chosen && rush_ms() > rush.ui.ask_at + 130) rx.chosen = chosen; }
/* Keys while it is up, under rush_lock. The window of the game has its two lines above each other. */
static int rush_ask_key(unsigned key, int repeated) {
    if (key == VK_UP || key == VK_DOWN) { rush.ui.mouse = 0; if (!repeated) rush.ui.no ^= 1; }
    else if (key == VK_RETURN) { rush.ui.mouse = 0; if (!repeated) rush_ask_answer(1 + rush.ui.no); }
    else if (key == VK_ESCAPE) { if (!repeated) rush_ask_answer(2); }
    else return key != VK_F3 && key != VK_F4 && key != VK_F5 && key != VK_SHIFT && key != VK_CONTROL && key != VK_MENU;
    return 1;
}
static void rush_ask_click(unsigned message) {
    const int row = rq_hit(rush.mx, rush.my);
    rush.ui.mouse = 1;
    if (message == WM_RBUTTONDOWN) rush_ask_answer(2);
    else if (row >= 0) { rush.ui.no = (unsigned)row; rush_ask_answer(1 + (unsigned)row); }
}
/* A text of the game by its number, the lines kept. */
static void rush_ask_text(unsigned id, unsigned at, wchar_t *out, unsigned room) {
    const uint8_t *row = ((const uint8_t *(*)(unsigned))COOP_ENGINE(0x2bc2a0))(id);
    const char *text = row && mm_readable(row + 8 * at, 8) ? ((const char *(*)(void *, const void *, unsigned))COOP_ENGINE(0x2b95d0))(rv_ptr(mm_base + 0xce4998), rv_ptr(row + 8 * at), 0) : NULL;
    unsigned n = 0;
    out[0] = 0;
    if (!text || !mm_readable(text, 1)) return;
    while (*text && n + 2 < room) {
        const char *end = strchr(text, '\n'), *code = strstr(text, "\xef\xa3\xbf\x80");       /* the two ways the game breaks a line */
        const char *stop = !end || (code && code < end) ? code : end;
        const size_t bytes = stop ? (size_t)(stop - text) : strlen(text);
        char line[512];
        if (bytes >= sizeof line) break;
        memcpy(line, text, bytes);
        line[bytes] = 0;
        n += rl_plain(out + n, room - n - 1, line);
        if (!stop) break;
        out[n++] = L'\n';
        out[n] = 0;
        text = stop + (stop == end ? 1 : 4);
    }
}
static void rush_poll_mouse(void);
static void rush_poll_pad(ULONGLONG now);
static void rush_counter(int on);
static void rush_ask_open(void) {
    static wchar_t question[256], title[32], answer[2][32];
    const unsigned which = re_u32(mm_base + RQ_WHICH);
    rush_ask_text(which, 1, question, 256);
    rush_ask_text(0x2050, 0, title, 32);
    rush_ask_text(0x1771, 0, answer[0], 32);
    rush_ask_text(0x1772, 0, answer[1], 32);
    rush_counter(0);
    AcquireSRWLockExclusive(&rush_lock);
    memcpy(rush.ui.question, question, sizeof question);
    memcpy(rush.ui.title, title, sizeof title);
    memcpy(rush.ui.answer, answer, sizeof answer);
    rush.ui.no = ((uint8_t (*)(unsigned))COOP_ENGINE(0x2bbd30))(which) != 0;        /* where the game puts its cursor */
    rush.ui.ask = ++rx.asked;
    rush.ui.ask_at = rush_ms();
    rush.ui.mouse = 0;
    rx.over = rush.ui.no;
    rx.chosen = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    rush.pad_held = ~0u;
    rush.pad_scan = 0;
    GetCursorPos(&rush.pointer);
    rush_log("Rush: the game asks before it closes.");
}
/* In place of the steps of the game's own window. It runs instead of the map's. */
/* Only the drawing is left out. The game still knows where the party stands, its shops ask for it. */
static void *rush_next_spots, *rush_next_walker, *rush_next_ring, *rush_next_pointer;
static void rush_spots(void *layer, void *draw, unsigned pass) {          /* places and roads */
    if (!rush_run()) ((void (*)(void *, void *, unsigned))rush_next_spots)(layer, draw, pass);
}
static void rush_walker(void *who, void *draw) { if (!rush_run()) ((void (*)(void *, void *))rush_next_walker)(who, draw); }
static uintptr_t rush_ring(void *pointer) {                                 /* is the ring on the ground to be drawn? */
    return rush_run() ? 0 : ((uintptr_t (*)(void *))rush_next_ring)(pointer);
}
static void rush_pointer(void *window, unsigned opacity) {                  /* the map's pointer and the name beside it */
    ((void (*)(void *, unsigned))rush_next_pointer)(window, rush_run() ? 0 : opacity);
}

static void (*rush_next_exit)(void);
static void rush_exit(void) {
    const uint32_t state = re_u32(mm_base + RQ_STATE);
    if (rx.mine) {                                            /* that question goes first; the title menu puts itself right */
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.ask = rx.mine = rx.chosen = 0;
        ReleaseSRWLockExclusive(&rush_lock);
    }
    if (rush.ui.opt.open) op_shut();                          /* the same for the options over the title menu */
    AcquireSRWLockShared(&rush_lock);
    const int ours = rush_showing() || rush_covering(), up = rush.ui.ask != 0;
    ReleaseSRWLockShared(&rush_lock);
    if (!up && !(state == 1 && ours)) { rush_next_exit(); return; }
    if (!up) rush_ask_open();
    rush_poll_mouse();
    rush_poll_pad(GetTickCount64());
    AcquireSRWLockExclusive(&rush_lock);
    const unsigned chosen = rx.chosen, over = rush.ui.no;
    if (chosen) {
        rush.ui.ask = 0;
        if (chosen == 1) rush.ui.ended = rush_ms();
        rush.act = 0;
        rush.last = GetTickCount64();
        ++rush.ui.version;
    }
    ReleaseSRWLockExclusive(&rush_lock);
    uint32_t next = 1;
    if (!chosen) {
        if (over != rx.over) rush_sound(1);
        rx.over = over;
        memcpy(mm_base + RQ_RESULT, &next, 4);                   /* still waiting */
        return;
    }
    /* On as after its own window has closed: 3 fades out and ends the game, 5 goes back. */
    rush_sound(chosen == 1 ? 2 : 3);
    rush.pad_held = ~0u;
    next = chosen == 1 ? 3 : 5;
    memcpy(mm_base + RQ_STATE, &next, 4);
    rush_log(chosen == 1 ? "Rush: the game closes." : "Rush: the game goes on.");
    rush_next_exit();
}
