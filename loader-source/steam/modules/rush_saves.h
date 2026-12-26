/* What the game's list of saves says about a run. The game writes the level and the class of Denam in front of every
 * save; a run has no Denam, so the list said "Lv. 0 nothing". Now the first soldier stands there, and behind the game's
 * own words come ours: name, victories, soldiers. The list reads this part of a save only. */
#ifndef RUSH_SAVES_H
#define RUSH_SAVES_H

enum { SL_MARK = 0x31485352, SL_FRONT = 40, SL_ROOM = 0x80, SL_FILES = 0x66 };           /* "RSH1"; what the game writes; how much room it has */
/* Is the list of save files complete? The saver is done as soon as it knows which files there are: those lines are 1 then, and turn into 2, or 3 for a
 * file that cannot be read, one by one. Whoever looks before that finds no run in any of them (26 December 2026: no Continue in Iron Mode). */
static int rush_lines_read(void) {
    const uint8_t *store = rv_ptr(mm_base + 0xece610), *list = store && mm_readable(store, 0x40) ? rv_ptr(store + 0x28) : NULL;
    if (!rush_lines_idle()) return 0;
    for (unsigned i = 0; list && mm_readable(list, SL_FILES * 0x48) && i < SL_FILES; ++i) if (re_u32(list + 0x48 * i) == 1) return 0;
    return 1;
}
typedef struct { uint32_t mark; uint16_t won; uint8_t units, level, job, her, sworn, flags; char name[64]; } SlNote;
enum { SL_BATTLE = 1 };                                     /* flags: written in a battle, with everything it needs to go on */
/* The same for an iron run (rush_iron.h). serial: every save has a higher one than all before, so the last one is known without trusting the clock. */
enum { IR_MARK = 0x314e5249, IR_OVER = 1, IR_BATTLE = 2, IR_QUICK = 4 };                 /* "IRN1"; the run has ended; written in the middle of a battle; that battle is in it */
typedef struct { uint32_t mark, serial; uint16_t won, battles; uint8_t units, level, job, her, left, flags, fallen, zero; RushLook look[RUSH_UNITS]; char name[20]; } IrNote;
typedef union { uint32_t mark; SlNote note; IrNote iron; } SlFront;
_Static_assert(sizeof(SlNote) == 76 && sizeof(IrNote) == 88 && SL_FRONT + sizeof(SlFront) <= SL_ROOM, "front of a save");
static struct { SRWLOCK lock; struct { const void *of; SlFront note; } row[2 * SL_FILES]; } sl = {.lock = SRWLOCK_INIT};
static int ir_sign(IrNote *n, const RushUnit *unit, unsigned shown, unsigned army);
static void ir_seen(const IrNote *n);
static int qs_worth(void);
static void rush_put32(uint8_t *at, uint32_t value);
static void *sl_next_write[2], *sl_next_read, *sl_next_row;

/* job: the front of a save, ready to be written: its address at +0x10, its length at +0x18. */
static void sl_sign(uint8_t *job) {
    uint8_t *front = rush_saves ? rv_ptr(job + 0x10) : NULL;
    const RushRecord *run = rush_run();
    if (!front || !run || re_u32(job + 0x18) != SL_FRONT || re_u32(front + SL_FRONT - 4) != 0xdeadbeef) return;
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    const unsigned army = rush_read_army(unit, &shown, &level, jobs);
    if (rush_saves == 2) {
        IrNote iron;
        if (!ir_sign(&iron, unit, shown, army)) return;
        memcpy(front + SL_FRONT, &iron, sizeof iron);
        rush_put32(job + 0x18, SL_FRONT + sizeof iron);
        return;
    }
    if (!army) return;
    SlNote n = {.mark = SL_MARK, .won = (uint16_t)min(rush.won, 65535u), .units = (uint8_t)min(army, 255u), .level = unit[0].level, .job = unit[0].job, .her = unit[0].sex != 0, .sworn = pd.sworn, .flags = qs_worth() ? SL_BATTLE : 0};
    if (!WideCharToMultiByte(CP_UTF8, 0, unit[0].name, -1, n.name, sizeof n.name, NULL, NULL)) n.name[0] = 0;
    n.name[sizeof n.name - 1] = 0;
    const uint16_t kind = n.job;
    memcpy(front + 28, &kind, 2);                          /* the game's own places for them */
    front[31] = n.level;
    memcpy(front + SL_FRONT, &n, sizeof n);
    rush_put32(job + 0x18, SL_FRONT + sizeof n);
}
static void sl_write(unsigned which, uint8_t *job, void *a, void *b, void *c, void *d, unsigned e) {
    ((void (*)(uint8_t *, void *, void *, void *, void *, unsigned))sl_next_write[which])(job, a, b, c, d, e);
    sl_sign(job);
}
static void sl_write_0(uint8_t *job, void *a, void *b, void *c, void *d, unsigned e) { sl_write(0, job, a, b, c, d, e); }
static void sl_write_1(uint8_t *job, void *a, void *b, void *c, void *d, unsigned e) { sl_write(1, job, a, b, c, d, e); }
/* The front of one save is read. of: the game's own line for it; bytes: start, where it reads, length. */
static void sl_front(uint8_t *of, unsigned version, uint8_t **bytes) {
    const uint8_t *start = bytes[0];
    const size_t size = (size_t)(uint32_t)(uintptr_t)bytes[2];
    SlFront n = {0};
    const int iron = rush_saves == 2;
    const size_t want = iron ? sizeof n.iron : sizeof n.note;
    if (rush_saves && size >= SL_FRONT + want && size <= SL_ROOM && mm_readable(start, size)) memcpy(&n, start + SL_FRONT, want);
    if (iron ? n.mark != IR_MARK || !memchr(n.iron.name, 0, sizeof n.iron.name) : n.mark != SL_MARK || !memchr(n.note.name, 0, sizeof n.note.name)) memset(&n, 0, sizeof n);
    if (n.mark == IR_MARK) ir_seen(&n.iron);
    AcquireSRWLockExclusive(&sl.lock);
    unsigned at = 0;
    while (at < 2 * SL_FILES - 1 && sl.row[at].of && sl.row[at].of != of) ++at;
    sl.row[at].of = of;
    sl.row[at].note = n;
    ReleaseSRWLockExclusive(&sl.lock);
    ((void (*)(void *, unsigned, void *))sl_next_read)(of, version, bytes);
}
static SlFront sl_find(const void *of) {
    SlFront n = {0};
    AcquireSRWLockShared(&sl.lock);
    for (unsigned i = 0; i < 2 * SL_FILES && sl.row[i].of; ++i) if (sl.row[i].of == of) { n = sl.row[i].note; break; }
    ReleaseSRWLockShared(&sl.lock);
    return n;
}
static void sl_say(uint8_t *window, unsigned at, const wchar_t *words) {
    char text[200];
    void *part = rv_ptr(window + at);
    if (part && WideCharToMultiByte(CP_UTF8, 0, words, -1, text, sizeof text, NULL, NULL)) ((void (*)(void *, const char *))COOP_ENGINE(0x269650))(part, text);
}
static void sl_hide(uint8_t *window, unsigned at) {
    void *part = rv_ptr(window + at);
    if (part) ((void (*)(void *, int, int))(*(void ***)part)[1])(part, 0, 1);
}
/* What stands in the row. 0: an older save of ours, from before we wrote anything there. */
static int sl_words(const SlNote *n, wchar_t head[64], wchar_t side[64], wchar_t who[96]) {
    head[0] = side[0] = who[0] = 0;
    if (n->mark != SL_MARK) { wcscpy(head, L"Rush"); return 0; }
    if (n->won) swprintf(head, 64, n->won == 1 ? L"Rush: %u Victory" : L"Rush: %u Victories", n->won); else wcscpy(head, L"Rush: A New Run");
    swprintf(side, 64, n->units == 1 ? L"%u Soldier" : L"%u Soldiers", n->units);
    wchar_t name[64] = L"";
    MultiByteToWideChar(CP_UTF8, 0, n->name, -1, name, 64);
    name[63] = 0;
    const wchar_t *kind = n->job < rush_data.n_classes ? n->her ? rush_data.names[n->job].her : rush_data.names[n->job].one : L"";
    if (kind[0] && wcslen(name) + wcslen(kind) <= 24) swprintf(who, 96, L"%ls, %ls", name, kind); else swprintf(who, 96, L"%ls", name);
    return 1;
}
/* One row of the list is written; the game has filled it already. */
static void sl_show(uint8_t *window, int row, uint8_t *of) {
    ((void (*)(void *, int, void *))sl_next_row)(window, row, of);
    if (!rush_saves) return;
    const SlFront n = sl_find(of);
    wchar_t head[64], side[64], who[96];
    if (!sl_words(&n.note, head, side, who)) { sl_hide(window, 0x2a0); sl_hide(window, 0x2a8); }
    sl_say(window, 0x280, head);
    sl_say(window, 0x288, side);
    sl_say(window, 0x290, L"");
    sl_say(window, 0x2b0, who);
}
#endif
