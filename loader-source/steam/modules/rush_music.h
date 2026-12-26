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
enum { MU_AT = 0x107c, MU_PIECE = 7, MU_FADE = 1000, MU_SLOW = 3500, MU_SILENT = 1500, MU_TRIES = 3, MU_LEFT = 400 };
static struct { uint8_t *map; uint64_t since; unsigned seen, tries; } mu;

static void mu_fade(unsigned ms) { ((void (*)(unsigned, unsigned))COOP_ENGINE(0x2895b0))(0, ms); }
static void mu_step(uint8_t *ui) {
    if (!mm_readable(ui + MU_AT, 4)) return;
    const uint32_t to = re_u32(ui + MU_AT);
    const unsigned now = ((unsigned (*)(unsigned))COOP_ENGINE(0x286110))(0);
    const uint64_t t = rush_ms();
    if (mu.map != ui || mu.seen != (to << 8 | (now & 255))) { mu.map = ui; mu.seen = to << 8 | (now & 255); mu.since = t; }
    const uint64_t age = t - mu.since;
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
    } else if (to == 2 && now < 5 && age > (now ? MU_SLOW : MU_SILENT) && mu.tries < MU_TRIES) { ++mu.tries; next = 0; }      /* asked for, but nothing plays */
    if (begin) {
        ((void (*)(unsigned, unsigned, unsigned, unsigned))COOP_ENGINE(0x288700))(0, MU_PIECE, 0, 1);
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
