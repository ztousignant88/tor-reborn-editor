/* The Rush screen stays where it is while one of the game's own windows opens from it (Options, Save, Load, the question
 * before a run is left). The user, 27 December 2026: "It looks odd when you go into
 * options or start to withdraw. The background does a sudden shift."
 * Those windows lie over the game's map, and that stands at another place and size than the map behind our screen. So the
 * graphics thread draws our screen once more into a picture (rr_still in rush_render.h), the game gets it as one of its own
 * pictures, and we lay it over the map: above everything that belongs to the map, below the first thing that does not. The game darkens
 * it with the window like it darkens the map, its fades to black lie above it. Our screen goes when the still is there and
 * comes back over it, so nothing moves.
 * The game's layers are the children of one window at SQ_ROOT, drawn one after the other by 0x278870 (called at 0x2791af).
 * The still belongs to that one map. The Warren Report and the title are scenes of their own: the map is thrown away for them,
 * [RUSH_WORLD] is empty, and a window of theirs may lie at the very same address (the user's picture, 28 December 2026: the
 * still lay over the rivals). So it goes for good as soon as its map does.
 * The picture is held in memory and in the graphics card only. If anything about it fails, all is as it was before. */
#ifndef RUSH_STILL_H
#define RUSH_STILL_H
enum { SQ_ROOT = 0xce15f0, SQ_LENS = 0xce0370, SQ_MIDDLE = 0xce0330, SQ_HEAD = 80, SQ_BYTES = SQ_HEAD + RC_W * RC_H * 4, SQ_WAIT = 300, SQ_STAY = 250, SQ_PASSES = 3, SQ_TRIES = 3 };
static int rush_picture_there(const CoopTexture *art);
static CoopTexture *rush_load_image(CoopTexture *art, uint8_t *btx);
static struct {
    volatile LONG asked, doing, taken, good;     /* the number of the still that is wanted, drawn, there; whether it came out */
    uint8_t *file;                               /* as a picture file of the game */
    unsigned command, failed, no;                /* what waits for it */
    ULONGLONG from;
    volatile ULONGLONG seen;                     /* since when the game shows it */
    int on;                                      /* it lies over the map */
    unsigned due, passes;
    const uint8_t *map;
    CoopTexture art;
} sq;
/* Graphics thread: where the dots go. */
uint8_t *rush_still_wanted(void) {
    const LONG asked = InterlockedCompareExchange(&sq.asked, 0, 0);
    if (asked == sq.taken) return NULL;
    sq.doing = asked;
    return sq.file + SQ_HEAD;
}
void rush_still_taken(int good) {
    sq.good = good;
    InterlockedExchange(&sq.taken, sq.doing);
}
/* Under rush_lock: from when on our closed screen fades away. */
static ULONGLONG sq_from(ULONGLONG closed, ULONGLONG now) {
    if (!sq.on) return closed;
    const ULONGLONG seen = max(closed, sq.seen);
    if (sq.seen) return min(seen, now);
    return now - closed < SQ_STAY ? now : closed + SQ_STAY;
}
/* 1: the command waits until the still is there. A shop and a unit's page have their own way (RUSH_VISITING). */
static int sq_ask(unsigned command) {
    sq.on = 0;
    if (!rush_run() || command == 104 || command == 106 || sq.failed >= SQ_TRIES) return 0;
    if (!sq.file && !(sq.file = malloc(SQ_BYTES))) { sq.failed = SQ_TRIES; return 0; }
    sq.command = command;
    sq.from = GetTickCount64();
    InterlockedIncrement(&sq.asked);
    return 1;
}
/* The still as a picture of the game. It hands out an old picture for a name it knows, so every still has a name of its own. */
static int sq_make(void) {
    static const uint32_t header[] = {0x00787462, 0x103, RC_W | RC_H << 16, RC_W * 4, 0x01000000, 0x501, SQ_HEAD, 255, SQ_BYTES, 52, 1, 68, 0};      /* 0x01000000: plain dots, red first */
    if (sq.art.ready == 1 && rush_picture_there(&sq.art)) {
        int id = sq.art.id;
        ((void (*)(int *))COOP_ENGINE(0x66800))(&id);                /* our own count, then the picture itself */
    }
    if (sq.art.ready) ((void (*)(void *))COOP_ENGINE(0x26ec10))(sq.art.ref);
    memset(&sq.art, 0, sizeof sq.art);
    memset(sq.file, 0, SQ_HEAD);
    memcpy(sq.file, header, sizeof header);
    snprintf((char *)sq.file + 52, 16, "rush_still_%04u", sq.no++ % 10000);
    return rush_load_image(&sq.art, sq.file) != NULL;
}
/* The command that may go on now, 0: none yet. */
static unsigned sq_ready(ULONGLONG now) {
    const int there = InterlockedCompareExchange(&sq.taken, 0, 0) == sq.asked;
    if (!there && now - sq.from < SQ_WAIT) return 0;
    const unsigned command = sq.command;
    const int made = there && sq.good && sq_make();
    sq.command = sq.passes = sq.due = 0;
    sq.seen = 0;
    sq.map = rv_ptr(mm_base + RUSH_WORLD);
    sq.on = made;
    if (made) sq.failed = 0; else ++sq.failed;
    rush_log(made ? "Rush: a still of the screen lies over the map (%u ms)." : "Rush: no still of the screen (%u ms), the map is shown.", (unsigned)(now - sq.from));
    return command;
}
/* What belongs to the map itself: date, money, its bar, what was found, its commands, a hint; its line of buttons and its pointer. */
static int sq_of_the_map(const uint8_t *window) {
    static const uint32_t own[] = {0x695e60, 0x696140, 0x696380, 0x67fb68, 0x695d78, 0x68e3a0, 0x680498, 0x6805f0, 0x692c90};
    const uintptr_t kind = (uintptr_t)rv_ptr(window) - (uintptr_t)mm_base;
    for (unsigned i = 0; i < sizeof own / sizeof *own; ++i) if (kind == own[i]) return 1;
    return 0;
}
static void sq_draw(void *list) {
    static const float corner[12] = {0, 0, 0, 0, 270, 0, 480, 0, 0, 480, 270, 0};                  /* the game's windows count 480 by 270 from the top left */
    static const float still[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static const uint16_t part[4] = {0, 0, RC_W, RC_H};
    static const uint32_t plain[4] = {~0u, ~0u, ~0u, ~0u};
    const struct { const void *picture; uint8_t none[20]; int32_t style; } of = {sq.art.ref, {0}, -1};
    /* What the windows are drawn with. Said again here, so that nothing the last one left behind can move the still. */
    ((void (*)(void *, const void *))COOP_ENGINE(0x1a0800))(list, mm_base + SQ_LENS);
    ((void (*)(void *, const void *))COOP_ENGINE(0x1a0850))(list, mm_base + SQ_MIDDLE);
    ((void (*)(void *, const void *))COOP_ENGINE(0x1a08a0))(list, still);
    ((void (*)(void *, const float *))COOP_ENGINE(0x273e00))(list, NULL);                          /* nothing is cut off */
    ((void (*)(void *, void *, const void *, const uint16_t *, const float *, const uint32_t *))COOP_ENGINE(0x2734b0))(NULL, list, &of, part, corner, plain);
}
static void sq_lay(void *list) {
    sq.due = 0;
    if (!rush_run() || !rush_picture_there(&sq.art)) { sq.on = 0; return; }
    sq_draw(list);
    if (++sq.passes == SQ_PASSES) sq.seen = GetTickCount64();
}
static void (*sq_next_window)(uint8_t *, void *, void *, void *);
static void sq_window(uint8_t *window, void *list, void *steps, void *place) {
    if (sq.on && rv_ptr(mm_base + RUSH_WORLD) != sq.map) sq.on = sq.due = 0;                      /* another scene */
    const int ours = sq.on && rv_ptr(window + 0x188) == rv_ptr(mm_base + SQ_ROOT), last = ours && !rv_ptr(window + 0x160);
    if (ours && (re_u32(window + 0x1c0) & 3) == 3) {
        if (window == sq.map) sq.due = 1;
        else if (sq.due && !sq_of_the_map(window)) sq_lay(list);
    }
    sq_next_window(window, list, steps, place);
    if (last && sq.due) sq_lay(list);                              /* nothing but the map was there */
}
#endif
