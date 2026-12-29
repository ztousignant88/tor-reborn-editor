/* What the game leaves undone around a run: the music of the map, effects that go on in a place that
 * is gone, the music that is still being read when the game ends, and the coins a shop asks for.
 * Part of rush_mode.h, game thread only.
 *
 * The map starts its music in its own step (0x3e5d50): what still plays fades for a second, then the
 * map's own piece begins. That step rests while our screen is up, and our screen comes before the
 * second is over: the map stayed silent, or the piece before it went on. So we carry on with the
 * game's rule, in the map's own field, and see to it that a piece really plays.
 *
 * Map +0x107c: 0 its music is to begin, 1 the piece before fades, 2 done.
 * State of the music (0x286110): 0 none, 1 to 4 being loaded, 5 plays, 6 fades. */
enum { MU_AT = 0x107c, MU_PIECE = 7, MU_FADE = 1000, MU_SLOW = 3500, MU_SILENT = 1500, MU_TRIES = 3, MU_LEFT = 400, MU_LONG = 5000 };
static struct { uint8_t *map; uint64_t since; unsigned seen, tries; } mu;

/* ---- a song of the player's own ----
 * The Music page of the Warren Report can put another song in the place of two pieces: the map's, for the Rush screen, and the one
 * of the report itself (user, 27 December 2026). They begin and fade exactly when the game's own would, and the battles, their
 * formation and the shops keep what the game has for them. The songs of that page are played by their own numbers, without the
 * exchange for the older recordings the options offer: one hears what one has chosen.
 * Every run has its song in its own record: MU_PIECE is the usual music, 0 a run from before that, which keeps what was
 * chosen for all runs then (Song in rush-options.ini). With Random Music a new run draws one. */
enum { MR_PIECE = 23, MS_LAST = 81, MR_NEXT = 0x100c0, MR_IS = 0x10098, MR_PAGE_PLAYS = 0x33c, MR_PAGE_STATE = 0x35c, MR_PAGE_OVER = 5, MR_PAGE_WHOSE = 0x228, MR_PAGE_NOW = 0x238 };
static struct { unsigned old, bad; } ms;
/* The pieces a song of that page can have. Six numbers in between are nothing. */
static int ms_known(unsigned piece) { return piece && piece <= MS_LAST && piece != 29 && piece != 30 && piece != 60 && piece != 65 && piece != 75 && piece != 76; }
/* Those that go on for as long as one likes. The other fourteen have an end, some after half a minute. */
static int ms_endless(unsigned piece) { return ms_known(piece) && piece > 2 && piece != 6 && piece != 24 && piece != 27 && piece != 64 && piece != 66 && piece != 70 && piece != 71 && piece < 77; }
/* The song of this run, 0: the usual music. */
static unsigned ms_set(void) {
    const RushRecord *run = rush_run();
    const unsigned song = !run ? 0 : run->song ? run->song : ms.old;
    return ms_known(song) && song != MU_PIECE ? song : 0;
}
static unsigned ms_song(void) { const unsigned song = ms_set(); return song != ms.bad ? song : 0; }
/* What a new run begins with. */
static unsigned ms_begin(void) {
    uint8_t list[MS_LAST];
    unsigned n = 0;
    if (!op.set[OP_MUSIC]) return MU_PIECE;
    for (unsigned piece = 1; piece <= MS_LAST; ++piece) if (ms_endless(piece) && piece != MU_PIECE) list[n++] = (uint8_t)piece;
    const unsigned song = list[rush_spin(n)];
    rush_log("Rush: this run has song %u, by chance.", song);
    return song;
}
static struct { uint8_t *page; const uint8_t *what; uint64_t over; unsigned heard, soon, tries; } mr;         /* what: the piece the report asked for; heard: it is ours and belongs there */
static const uint8_t *mr_channel(void) {
    const uint8_t *all = rv_ptr(mm_base + 0xce1aa8), *one = all && mm_readable(all + 0x548, 8) ? rv_ptr(all + 0x548) : NULL;
    return one && mm_readable(one + MR_IS, 0x30) ? one : NULL;
}
static unsigned mu_state(void) { return ((unsigned (*)(unsigned))COOP_ENGINE(0x286110))(0); }
static void (*mu_next_map)(unsigned, unsigned, unsigned, unsigned), (*mr_next_play[4])(unsigned, unsigned, unsigned, unsigned);
static void mu_play(unsigned slot, unsigned piece, unsigned fade, unsigned mapped) {
    const unsigned song = !slot && (piece == MU_PIECE || piece == MR_PIECE) ? ms_song() : 0, soon = song && piece == MR_PIECE && mu_state() == 6;
    ((void (*)(unsigned, unsigned, unsigned, unsigned))COOP_ENGINE(0x288700))(slot, song ? song : piece, fade, song ? 0 : mapped);
    if (slot || piece != MR_PIECE) return;
    const uint8_t *channel = song ? mr_channel() : NULL;
    mr.what = channel ? rv_ptr(channel + MR_NEXT) : NULL;
    if (channel && !mr.what) mr.what = rv_ptr(channel + MR_IS);                                            /* it plays already and just goes on */
    mr.heard = mr.what != NULL;
    mr.soon = soon;
    mr.over = 0;
}
/* A song of the Music page is being listened to, or was: that page has the word. */
static int mr_listens(const uint8_t *page) {
    if (!page || !mm_readable(page + MR_PAGE_WHOSE, 0x140)) return 0;
    const uint8_t *report = rv_ptr(page + MR_PAGE_WHOSE);
    return report && mm_readable(report + MR_PAGE_NOW, 8) && rv_ptr(report + MR_PAGE_NOW) == page && (re_u32(page + MR_PAGE_PLAYS) != ~0u || re_u32(page + MR_PAGE_STATE) == MR_PAGE_OVER);
}
/* Every frame of the report. Its own piece never ends, so the game has no need to look after it; ours can have an end. And a song that is
 * just fading out, because one comes from the Rush screen, is not begun again by the game's player: it takes it for one that plays. */
static void mr_step(void) {
    if (!mr.heard) return;
    const uint8_t *channel = ms_song() ? mr_channel() : NULL;
    if (!channel) { mr.heard = 0; return; }
    const uint8_t *next = rv_ptr(channel + MR_NEXT);
    if (next) { mr.heard = next == mr.what; mr.over = 0; return; }                                        /* one is on its way, the piece before it still fades */
    const unsigned now = mu_state();
    const int listens = mr_listens(mr.page);
    if (now == 5) { mr.heard = !listens && rv_ptr(channel + MR_IS) == mr.what; mr.soon = mr.tries = 0; }
    else if (now == 6 && !mr.soon) mr.heard = 0;                                                          /* somebody has stopped it */
    if (now || listens) { mr.over = 0; return; }
    if (!mr.over) mr.over = rush_ms();
    if (!mr.soon && rush_ms() - mr.over < MU_SILENT) return;
    if (++mr.tries > MU_TRIES) { mr.heard = 0; return; }
    mu_play(0, MR_PIECE, 0, 1);
}
static void (*mr_next_frame)(uint8_t *);
static void mb_step(void);
static void mr_frame(uint8_t *count) { mr_next_frame(count); mr_step(); mb_step(); }

static void mu_fade(unsigned ms) { ((void (*)(unsigned, unsigned))COOP_ENGINE(0x2895b0))(0, ms); }
static void mu_step(uint8_t *ui) {
    if (!mm_readable(ui + MU_AT, 4)) return;
    const uint32_t to = re_u32(ui + MU_AT);
    const unsigned now = mu_state();
    const uint64_t t = rush_ms();
    if (mu.map != ui || mu.seen != (to << 8 | (now & 255))) { mu.map = ui; mu.seen = to << 8 | (now & 255); mu.since = t; }
    const uint64_t age = t - mu.since;
    if (now == 5 && age > MU_LONG) mu.tries = 0;                                                          /* a song that has an end begins again after it */
    uint32_t next = to;
    int begin = 0;
    if (!to) {
        if (now <= 1 || now == 3) begin = 1;
        else if (now == 5) { mu_fade(MU_FADE); next = 1; }
        else if (now == 6) next = 1;
        else if ((now == 2 || now == 4) && age > MU_SLOW) { mu_fade(0); mu.since = t; }              /* it never gets ready */
    } else if (to == 1) {
        if (!now) begin = 1;
        else if (age > MU_SLOW) next = 0;                                                             /* something else has begun meanwhile */
    } else if (to == 2 && now < 5 && age > (now ? MU_SLOW : MU_SILENT) && mu.tries < MU_TRIES) {                /* asked for, but nothing plays */
        if (++mu.tries == MU_TRIES && ms_song()) { ms.bad = ms_song(); rush_log("Rush: song %u does not play. The usual music is back.", ms.bad); }
        next = 0;
    }
    if (begin) {
        mu_play(0, MU_PIECE, 0, 1);
        next = 2;
        rush_log("Rush: the music of the map begins.");
    }
    if (next != to) memcpy(ui + MU_AT, &next, 4);
}
/* Our screen opens. An effect that still runs belongs to a place that is gone. The game has one call for it, all
 * effects at once, as when a shop has counted its money. Not while somebody speaks. */
static void mu_open(void) {
    mu.tries = 0;
    if (!(((unsigned (*)(unsigned))COOP_ENGINE(0x287f50))(1) & 0xff)) ((void (*)(unsigned))COOP_ENGINE(0x2895d0))(MU_LEFT);
}

/* ---- choosing it ----
 * The Music page (0x4c2380) has a small menu for the song under the cursor: Play, Pause, Back. In a run it gets one more
 * command. The game copies the entries (0x80 bytes) and tells the page the number of the one that was chosen:
 *   +0x00 name of the picture, +0x48 words, +0x50 number of a command for the words or -1, +0x60 the line of help, +0x6c its own number.
 * Page: +0x2e0 the menu, which holds at +0x2e0 whom to tell (the function at +8), +0x338 the row under the cursor or -1.
 * List of the report's root: +0x1ec4 how many rows, +0x1ec8 their entries; piece of an entry at +6. */
enum { MS_ENTRY = 0x80, MS_MOST = 8, MS_NUMBER = 0x7a31, MS_BACK = 0x19f, MS_MUSIC = 265, MS_COUNT = 0x1ec4, MS_ROWS = 0x1ec8, MS_CURSOR = 0x338, MS_MENU = 0x2e0, MS_TELL = 0x4c1630 };
static void (*ms_next_menu)(uint8_t *);
static void (*ms_next_fill)(uint8_t *, uint8_t *, unsigned, int, int, unsigned);
static const char *(*ms_next_name)(uint8_t *, unsigned);
static uint8_t *ms_page;
static void ms_ready(const wchar_t *file) {
    ms.old = GetPrivateProfileIntW(L"RushOptions", L"Song", 0, file);
    ms.bad = ~0u;
}
/* For this run alone, and at once. While a song of the page is being listened to, the report's music comes back when one leaves the page, as ever. */
static void ms_choose(const uint8_t *page, unsigned piece) {
    RushRecord *run = rush_run();
    if (!run) return;
    run->song = (uint8_t)piece;
    ms.bad = ~0u;
    mu.tries = mr.tries = 0;
    if (ms_set()) rush_log("Rush: song %u for this run.", ms_set());
    else rush_log("Rush: this run has the usual music again.");
    if (!mr_listens(page)) mu_play(0, MR_PIECE, 0, 1);
}
static uint8_t *ms_root(void) { uint8_t *root = rv_ptr(mm_base + 0xf32e20); return rush_run() && root && mm_readable(root + MS_COUNT, 0x204) ? root : NULL; }
static unsigned ms_piece(uint8_t *root, unsigned entry) {
    const uint8_t *row = ((const uint8_t *(*)(uint8_t *, unsigned))COOP_ENGINE(0x4890a0))(root, entry);
    return row && mm_readable(row, 10) ? rv_u16(row + 6) : 0;
}
/* The song under the cursor, 0 without one. */
static unsigned ms_under(const uint8_t *page) {
    uint8_t *root = ms_root();
    if (!root || !page) return 0;
    const unsigned row = re_u32(page + MS_CURSOR);
    const unsigned piece = row < re_u32(root + MS_COUNT) && row < 256 ? ms_piece(root, rv_u16(root + MS_ROWS + 2 * row)) : 0;
    return ms_known(piece) ? piece : 0;
}
static unsigned ms_now(void) { return ms_set() ? ms_set() : MU_PIECE; }
/* Every row again: the mark goes from one to the other. */
static void ms_rows(uint8_t *page) {
    uint8_t *root = ms_root();
    for (unsigned i = 0; root && i < re_u32(root + MS_COUNT) && i < 256; ++i) ((void (*)(uint8_t *, unsigned))COOP_ENGINE(0x4c37c0))(page, i);
}
static const char *ms_name(uint8_t *root, unsigned entry) {
    const char *name = ms_next_name(root, entry);
    if (!name || root != ms_root() || ms_piece(root, entry) != ms_now()) return name;
    static char text[2][128];                                                                             /* two: a row that is still shown keeps its own */
    static unsigned turn;
    char *to = text[turn ^= 1];
    if (snprintf(to, sizeof *text, "%s   (Rush)", name) >= (int)sizeof *text) return name;
    return to;
}
static void ms_tell(uint8_t *page, unsigned number) {
    if ((number & 0xffff) != MS_NUMBER) { ((void (*)(uint8_t *, unsigned))COOP_ENGINE(MS_TELL))(page, number); return; }
    const unsigned piece = ms_under(page);
    if (!piece) return;
    ms_choose(page, piece == ms_now() ? MU_PIECE : piece);
    ms_rows(page);
}
static void ms_fill(uint8_t *menu, uint8_t *entries, unsigned n, int x, int y, unsigned last) {
    static uint8_t more[MS_ENTRY * (MS_MOST + 1)];
    const unsigned piece = ms_page ? ms_under(ms_page) : 0, at = (n & 0xffff) - 1;
    if (!piece || !(n & 0xffff) || (n & 0xffff) > MS_MOST || (piece == ms_now() && !ms_set()) || !mm_readable(entries, MS_ENTRY * (n & 0xffff)) ||
        rv_u16(entries + MS_ENTRY * at + 0x6c) != MS_BACK) { ms_next_fill(menu, entries, n, x, y, last); return; }
    const int back = piece == ms_now();
    memcpy(more, entries, MS_ENTRY * at);
    memcpy(more + MS_ENTRY * (at + 1), entries + MS_ENTRY * at, MS_ENTRY);
    uint8_t *own = more + MS_ENTRY * at;
    memcpy(own, entries + MS_ENTRY * at, MS_ENTRY);
    /* the picture of the Music command itself: what that command has in the game's list */
    const char *picture = NULL;
    const uint8_t *list = rv_ptr(mm_base + 0xce49a8);
    if (list && mm_readable(list, 16) && re_u32(list + 4) > MS_MUSIC && re_u32(list + 12) == 24 && mm_readable(list + re_u32(list + 8) + 24 * MS_MUSIC, 4))
        picture = ((const char *(*)(unsigned))COOP_ENGINE(0x2bde10))(rv_u16(list + re_u32(list + 8) + 24 * MS_MUSIC + 2));
    memset(own, 0, 0x40);
    if (picture) snprintf((char *)own, 0x40, "%s", picture);
    const char *words = back ? "Restore Default" : "Set for Rush Mode", *help = back ? "In this run, go back to the usual songs of the Rush Mode screen and here." : "In this run, play the selected song on the Rush Mode screen and here.";
    const uint32_t none = ~0u;
    const uint16_t number = MS_NUMBER;
    memcpy(own + 0x48, &words, 8);
    memcpy(own + 0x50, &none, 4);
    memcpy(own + 0x60, &help, 8);
    memcpy(own + 0x6c, &number, 2);
    if (!own[0]) { ms_next_fill(menu, entries, n, x, y, last); return; }                                  /* without a picture the game would look for one by the number */
    ms_next_fill(menu, more, n + 1, x, y, last);
}
static void ms_menu(uint8_t *page) {
    ms_page = page;
    ms_next_menu(page);
    ms_page = NULL;
    if (!rush_run()) return;
    uint8_t *menu = rv_ptr(page + MS_MENU), *whom = menu ? rv_ptr(menu + 0x318) : NULL;
    if (!whom || !mm_readable(whom, 0x20) || rv_ptr(whom + 8) != mm_base + MS_TELL || rv_ptr(whom + 0x18) != page) { rush_log("Rush: the menu of the songs is not the one we know."); return; }
    void *own = (void *)ms_tell;
    memcpy(whom + 8, &own, 8);
}

/* ---- the button for it ----
 * That menu does not come up: a key, a controller and the mouse all begin a song at once. Below the list are the buttons
 * Play and Stop. In a run a third one stands beside them (the user, 27 December 2026: "maybe
 * when you click on the song we should add a button beside play that selects it"): a check mark sets the song for the Rush
 * screen, and on the song that is set a cross takes it back. Both are the game's own round buttons (check_btn, close_btn).
 * With the mouse it is about the song that was clicked, with a controller or the keys about the one under the cursor, playing or not.
 * It has the small sign of a button like the other two: X, or what is in that place on another controller, or the key for it. Held
 * down with a direction that button leafs through the list, so ours answers when it is let go and nothing has moved.
 * The page is laid out in a file (mn_warrenreport): records one behind the other, each with its place, its number and how much
 * belongs to it. While the page is made, the game gets a copy of that file in which the button Stop is there twice; the second one,
 * with numbers and a place of its own, is ours. Everything else is asked of the game the way the page does it for Stop.
 *   Record: +0x7c kind, +0x80 place, +0x90 size, +0xd4 how many parts, +0xd8 number, +0xe0 name, +0x204 where it is in the file,
 *   +0x208 how long with all its parts; a button: +0x254 the number of its picture, +0x258 of its words.
 *   Page: +0x110 the parts, +0x2a8 Play, +0x2b0 Stop, +0x2b8 and +0x2c0 the words beside the mouse for them, +0x340 the row of the song. */
enum { MB_KIND = 0x7c, MB_PLACE = 0x80, MB_SIZE = 0x90, MB_PARTS = 0xd4, MB_NUMBER = 0xd8, MB_NAME = 0xe0, MB_SELF = 0x204, MB_LONG = 0x208, MB_PICTURE = 0x254, MB_WORDS = 0x258,
       MB_STOP = 1308, MB_STOP_WORDS = 1310, MB_STOP_PICTURE = 1309, MB_FIRST = 1461,                         /* ours: 1461 the button, 1462 its picture, 1463 its light under the mouse, 1464 its words */
       MB_KEY_TEXT = 0x489, MB_MODE = 0xce1a38, MB_MOUSE = 2, MB_HELD = 0xce1a20, MB_X_BUTTON = 0x800, MB_MOVES = 0x3c,
       MB_KEY = (int)0x92739cdb, MB_PICTURE_KEY = 0x0b7acd61, MB_ANCHOR = (int)0xa4eeb2b8, MB_X = 894, MB_PITCH = 122, MB_LAYOUT = 9, MB_NODES = 0x110, MB_ROW = 0x340, MB_TIP = 0x4f };
static struct {
    int making;                                              /* the page is being made */
    uint8_t *file; unsigned files, sum;                      /* the copy; it stays, for good */
    uint8_t *page, *node, *picture, *tip;
    int shown, what;                                         /* what: 0 the check mark, 1 the cross */
    int was, armed; unsigned row;                            /* the controller's button: down a moment ago, and to be answered */
    CoopTexture art[2];
} mb;
static uintptr_t (*mb_next_make)(uint8_t *, unsigned, unsigned);
static uint8_t *(*mb_next_file)(void *, void *, void *);
static void (*mb_next_frame[2])(void *, unsigned);
static unsigned (*mb_next_enter)(uint8_t *, unsigned);
static void (*mb_next_end)(uint8_t *);
static float mb_float(const uint8_t *at) { float v; memcpy(&v, at, 4); return v; }
/* The file with one more button, or NULL if it is not the one we know. */
static uint8_t *mb_grow(const uint8_t *d) {
    if (!mm_readable(d, 16) || re_u32(d) != 0x000d0301) return NULL;
    const unsigned n = re_u32(d + 8);
    if (n < 0x1000 || n > 4u << 20 || !mm_readable(d, n)) return NULL;
    unsigned stop = 0, stops = 0, words = 0, high = 0;
#define MB_EACH(r) for (unsigned r = 0; r + MB_LONG + 4 <= n; r += 4) if (re_u32(d + r + MB_SELF) == r)
    MB_EACH(r) {
        const unsigned id = re_u32(d + r + MB_NUMBER);
        if (!re_u32(d + r + MB_KIND)) continue;
        if (id > high) high = id;
        if (id == MB_STOP) { stop = r; ++stops; }
        if (id == MB_STOP_WORDS) words = r;
    }
    const unsigned size = stops == 1 ? re_u32(d + stop + MB_LONG) : 0, end = stop + size, more = size;
    if (!size || end > n || high >= MB_FIRST || re_u32(d + stop + MB_KIND) != 10 || strcmp((const char *)d + stop + MB_NAME, "btn_music_stop") || re_u32(d + stop + MB_PARTS) != 3 ||
        words <= stop || words + re_u32(d + words + MB_LONG) != end || re_u32(d + stop + MB_PICTURE) != MB_STOP_PICTURE || re_u32(d + stop + MB_WORDS) != MB_STOP_WORDS ||
        words + MB_KEY_TEXT + 12 > end || memcmp(d + words + MB_KEY_TEXT, "CANCEL_NAME", 12)) return NULL;
    /* A part really begins 16 bytes behind the place it says. They are empty everywhere, so nothing is lost where the file is cut. */
    for (unsigned i = 0; i < 16; ++i) if (d[stop + i] || end + i >= n || d[end + i]) return NULL;
    const unsigned sum = rv_sum(d, n);
    if (mb.file && mb.files == n && mb.sum == sum) return mb.file;                                         /* the page once more */
    uint8_t *out = malloc((size_t)n + more), *own = out ? out + end : NULL;
    if (!out) return NULL;
    memcpy(out, d, end);
    memcpy(own, d + stop, more);
    memcpy(own + (words - stop) + MB_KEY_TEXT, "SQUARE", 6);                                              /* the sign of the other button; the game knows it for every controller */
    memcpy(own + more, d + end, n - end);
    unsigned parent = 0, all = n + more, inner = 0;
    MB_EACH(r) {
        if (r >= end) { const unsigned at = r + more; memcpy(out + at + MB_SELF, &at, 4); }
        else if (r >= stop) {
            static const char *const name[4] = {"btn_music_rush", "img_music_rush", "btn_icon_select_rush", "txt_music_rush"};
            const unsigned at = r + size, id = MB_FIRST + inner;
            if (inner > 3 || (r == words) != (inner == 3)) { free(out); return NULL; }
            memcpy(out + at + MB_SELF, &at, 4);
            memcpy(out + at + MB_NUMBER, &id, 4);
            memset(out + at + MB_NAME, 0, strlen((const char *)d + r + MB_NAME));
            strcpy((char *)out + at + MB_NAME, name[inner++]);
        } else if (r + re_u32(d + r + MB_LONG) >= end && re_u32(d + r + MB_LONG) > size) { const unsigned longer = re_u32(d + r + MB_LONG) + more; memcpy(out + r + MB_LONG, &longer, 4); parent = r; }
    }
#undef MB_EACH
    if (inner != 4) { free(out); return NULL; }
    /* The disc of the game's check mark is smaller than those of Play and Stop in the same 64 dots; like this they are as wide. */
    const unsigned picture = MB_FIRST + 1, sign = MB_FIRST + 3, siblings = re_u32(d + parent + MB_PARTS) + 1;
    const float x = MB_X, wide = 78, off = (64 - wide) / 2;
    memcpy(own + MB_PICTURE, &picture, 4); memcpy(own + MB_WORDS, &sign, 4); memcpy(own + MB_PLACE, &x, 4);
    memcpy(out + parent + MB_PARTS, &siblings, 4);
    memcpy(out + 8, &all, 4);
    for (unsigned r = end; r < end + more; r += 4)
        if (re_u32(out + r + MB_SELF) == r && re_u32(out + r + MB_NUMBER) == picture) for (unsigned k = 0; k < 2; ++k) { memcpy(out + r + MB_PLACE + 4 * k, &off, 4); memcpy(out + r + MB_SIZE + 4 * k, &wide, 4); }
    /* An older copy stays where it is: a page made from it may still be there. This happens once, if ever. */
    mb.file = out; mb.files = n; mb.sum = sum;
    return out;
}
static uint8_t *mb_layout(void *pack, void *found, void *what) {
    uint8_t *file = mb_next_file(pack, found, what), *more = mb.making && file ? mb_grow(file) : NULL;
    return more ? more : file;
}
static void mb_see(uint8_t *node, int on) { ((void (*)(uint8_t *, unsigned, unsigned))((void **)rv_ptr(node))[1])(node, on != 0, 1); }
static const char *mb_words(int what) { return what ? "Restore Default" : "Set for Rush Mode"; }
/* The song it is about, 0 without one: the one that was clicked, or with a controller or the keys the one under the cursor. */
static unsigned mb_song(void) {
    if (mb.page && rv_u16(mm_base + MB_MODE) != MB_MOUSE) return ms_under(mb.page);
    uint8_t *root = ms_root();
    const unsigned row = root && mb.page ? re_u32(mb.page + MB_ROW) : ~0u, piece = root && row < re_u32(root + MS_COUNT) && row < 256 ? ms_piece(root, rv_u16(root + MS_ROWS + 2 * row)) : 0;
    return ms_known(piece) ? piece : 0;
}
static int mb_paint(int what) {
    static const char *const name[2] = {"check_btn", "close_btn"};
    const CoopTexture *art = rl_button[what][0] ? rush_load_image(mb.art + what, rl_button[what]) : NULL;
    return (art && rush_lend_picture(rv_ptr(mb.picture + 8), art->id, 1)) || (((int (*)(uint8_t *, const char *))COOP_ENGINE(0x2698b0))(mb.picture, name[what]) & 255);
}
/* Is it there, and which of the two? Not on the song that plays anyway. What was used last stands at 0xce1a38: 0 a controller,
 * 1 the keyboard, 2 the mouse. */
static void mb_look(void) {
    if (!mb.page) return;
    const unsigned piece = mb_song();
    int on = piece && !(piece == ms_now() && !ms_set());
    const int what = on && piece == ms_now();
    if (on && (!mb.shown || what != mb.what)) {
        on = mb_paint(what);
        if (on) ((void (*)(uint8_t *, const char *, unsigned))COOP_ENGINE(0x487630))(mb.tip, mb_words(what), 0);
        mb.what = what;
    }
    if (on == mb.shown) return;
    mb.shown = on;
    if (!on) ((unsigned (*)(uint8_t *, unsigned))COOP_ENGINE(0x275790))(mb.tip, 0);
    mb_see(mb.node, on);
}
static void mb_click(uint8_t *page) {
    const unsigned piece = page == mb.page && mb.shown ? mb_song() : 0;
    if (!piece) return;
    rush_sound(2);
    ms_choose(page, piece == ms_now() ? MU_PIECE : piece);
    ms_rows(page);
    mb_look();
}
/* Every picture of the report. */
static void mb_step(void) {
    const uint32_t held = re_u32(mm_base + MB_HELD);
    const int down = (held & MB_X_BUTTON) != 0, was = mb.was;
    mb.was = down;
    if (!mb.page) { mb.armed = 0; return; }
    mb_look();
    const unsigned row = re_u32(mb.page + MS_CURSOR);
    if (!(((unsigned (*)(const uint8_t *))COOP_ENGINE(0x276f00))(mb.page) & 0xff) || rv_ptr(mb.page + MS_MENU)) mb.armed = 0;      /* something else has the input */
    else if (down && !was) { mb.armed = 1; mb.row = row; }
    if ((held & MB_MOVES) || row != mb.row) mb.armed = 0;
    if (down || !mb.armed) return;
    mb.armed = 0;
    if (rv_u16(mm_base + MB_MODE) != MB_MOUSE) mb_click(mb.page);
}
static void mb_over(uint8_t *page) {
    if (page != mb.page || !mb.shown) return;
    rush_sound(0x65);
    ((void (*)(uint8_t *, unsigned, unsigned, unsigned))COOP_ENGINE(0x4873b0))(mb.tip, 1, 0, 0x5a);
}
static void mb_away(uint8_t *page) { if (page == mb.page) ((unsigned (*)(uint8_t *, unsigned))COOP_ENGINE(0x275790))(mb.tip, 0); }
/* The game keeps such a thing as a small object: what it is, what to call, for whom, and at +0x38 where it is itself. */
static void mb_call(void *what[8], void *function) { memset(what, 0, 64); what[0] = mm_base + 0x697f88; what[1] = function; what[2] = mb.page; what[7] = what; }
static uintptr_t mb_make(uint8_t *page, unsigned layout, unsigned kind) {
    mb.making = rush_run() && layout == MB_LAYOUT;
    mb.page = NULL;
    mr.page = mb.making ? page : NULL;
    const uintptr_t back = mb_next_make(page, layout, kind);
    if (!mb.making) return back;
    mb.making = 0;
    uint8_t *(*const find)(uint8_t *, unsigned) = (void *)COOP_ENGINE(0x266360), *const nobody = COOP_ENGINE(0xc98880);
    uint8_t *node = find(page + MB_NODES, (unsigned)MB_KEY), *picture = find(page + MB_NODES, MB_PICTURE_KEY), *anchor = find(page + MB_NODES, (unsigned)MB_ANCHOR);
    if (!node || node == nobody || !picture || picture == nobody || !anchor || anchor == nobody) { rush_log("Rush: the Music page has no button for the Rush screen's song. The command in its menu is there."); return back; }
    uint8_t *tip = ((uint8_t *(*)(unsigned, unsigned))COOP_ENGINE(0x487220))(MB_TIP, 1);
    if (!tip) return back;
    mb.page = page; mb.node = node; mb.picture = picture; mb.tip = tip; mb.shown = 0; mb.what = 0;
    _Alignas(16) void *what[8];
    mb_call(what, (void *)mb_click); ((void (*)(uint8_t *, void *, unsigned, unsigned))COOP_ENGINE(0x268f70))(node, what, 0, 0);
    mb_call(what, (void *)mb_over); ((void (*)(uint8_t *, void *, unsigned, unsigned, float))COOP_ENGINE(0x268e20))(node, what, 0, 0, 0.f);
    mb_call(what, (void *)mb_away); ((void (*)(uint8_t *, void *, unsigned, unsigned))COOP_ENGINE(0x268ed0))(node, what, 0, 0);
    ((void (*)(uint8_t *, const char *, unsigned))COOP_ENGINE(0x487630))(tip, mb_words(0), 0);
    float at[2] = {0, 0};                                    /* as far from ours as the words of Play are from Play */
    const uint8_t *place = ((const uint8_t *(*)(uint8_t *, float *, unsigned))COOP_ENGINE(0x260680))(anchor, at, 0);
    ((void (*)(uint8_t *, int, int, unsigned, unsigned))COOP_ENGINE(0x487700))(tip, (int)mb_float(place) - MB_PITCH, (int)mb_float(place + 4), 0, 1);
    mb_see(node, 0);
    return back;
}
static void mb_frame_0(void *node, unsigned v) { mb_next_frame[0](node, v); mb_look(); }                    /* a song plays */
static void mb_frame_1(void *node, unsigned v) { mb_next_frame[1](node, v); mb_look(); }                    /* it has ended */
/* The page comes up: no song yet. */
static unsigned mb_enter(uint8_t *tip, unsigned v) {
    const unsigned back = mb_next_enter(tip, v);
    if (mb.page && tip == rv_ptr(mb.page + 0x2c0)) { mb_next_enter(mb.tip, v); mb_look(); }
    return back;
}
/* The page goes, with everything of it. */
static void mb_end(uint8_t *tip) {
    const int ours = mb.page && tip == rv_ptr(mb.page + 0x2c0);
    if (mr.page && tip == rv_ptr(mr.page + 0x2c0)) mr.page = NULL;
    mb_next_end(tip);
    if (!ours) return;
    mb_next_end(mb.tip);
    mb.page = mb.node = mb.picture = mb.tip = NULL;
    mb.shown = 0;
}

/* ---- the end of the game ----
 * It lets go of its music and first waits until nothing of it is being read (+0x39). What was read is handed over
 * in the step of a frame, and there are no more of those: if a piece was being loaded just then, the game had no
 * window any more but never ended. So we look into the two lists such a step works through, and take ours out. */
static void (*mu_next_close)(uint8_t *);
static int mu_read(const uint8_t *music) {
    uint8_t *files = rv_ptr(mm_base + 0xce3970);
    if (!files || !mm_readable(files + 0x7f40, 16)) return 0;
    void *lock = rv_ptr(files + 0x7f40);
    if (!lock || ((int (*)(void *))COOP_ENGINE(0x54ff3a))(lock)) return 0;
    int found = 0;
    for (unsigned list = 0x7f48; list <= 0x7f50 && !found; list += 8) {                                   /* read already; not begun */
        uint8_t *file = rv_ptr(files + list);
        for (unsigned n = 0; file && n < 64 && !found; ++n, file = rv_ptr(file + 0x68))
            if (rv_ptr(file + 0x80) == music && rv_ptr(file + 0x60)) { memset(file + 0x60, 0, 8); found = 1; }      /* nobody to tell any more */
    }
    ((int (*)(void *))COOP_ENGINE(0x54ff46))(lock);
    return found;
}
static void mu_close(uint8_t *music) {
    volatile uint8_t *reading = music + 0x39;
    const ULONGLONG from = GetTickCount64();
    while (*reading == 1 && !mu_read(music) && GetTickCount64() - from < 8000) Sleep(5);
    if (*reading == 1) { *reading = 0; rush_log("Rush: the game ended while music was being read (%u ms).", (unsigned)(GetTickCount64() - from)); }
    mu_next_close(music);
}

/* ---- the coins ----
 * A shop offers to buy all coins at once. Platinum Oberyth pays for the Chaos Gate in a run: it stays out of
 * that offer. The list of what can be sold still has it. */
static int (*rush_next_coin)(void *, unsigned);
static int rush_coin(void *party, unsigned item) { return rush_run() && (item & 0xffff) == PG_OBERYTH ? 0 : rush_next_coin(party, item); }

/* ---- the buttons at the counter ----
 * Buy, Sell, Hire, Auction and so on: the game makes the list new each time (0x409850), entries of 0x70 bytes at
 * shop+0x3e0, how many at +0x2060; which of them there are depends on the story, so the list fits any number.
 * In a run nobody is hired: the entries behind Hire move up, each made again by the game's own maker. */
enum { SB_AT = 0x3e0, SB_SIZE = 0x70, SB_MANY = 0x2060, SB_HIRE = 2, SB_MOST = 12 };
static void (*sb_next[2])(uint8_t *);
static void sb_close_up(uint8_t *shop) {
    const unsigned n = shop ? re_u32(shop + SB_MANY) : 0;
    unsigned at = 0;
    if (n > SB_MOST) return;
    while (at < n && re_u32(shop + SB_AT + SB_SIZE * at) != SB_HIRE) ++at;
    if (at >= n) return;
    for (; at + 1 < n; ++at) {
        uint8_t *to = shop + SB_AT + SB_SIZE * at, *from = to + SB_SIZE;
        const unsigned grey = re_u32(from + 0x38);
        ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x30c1e0))(to, re_u32(from), re_u32(from + 8));
        memcpy(to + 0x38, &grey, 4);                         /* bit 0: it cannot be chosen now */
    }
    memcpy(shop + SB_MANY, &at, 4);
}
static void sb_rows(uint8_t *step, unsigned which) { sb_next[which](step); if (rush_run()) sb_close_up(rv_ptr(step + 0x10)); }
static void sb_rows_0(uint8_t *step) { sb_rows(step, 0); }
static void sb_rows_1(uint8_t *step) { sb_rows(step, 1); }
