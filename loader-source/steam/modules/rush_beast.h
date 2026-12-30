/* Large monsters in a run.
 *
 * The auction. Its list (0x409b50) takes large monsters of the classes 27 to 43. The upgraded ones have the numbers 151 to
 * 164. Each counts as its ordinary class: for the list, and for the goods the shops get for it, a table with a column for
 * each of the 17 classes and nothing behind them (0x40afbb). The price comes from what the monster is made of and needs
 * no class. Ifrit and the lords of the shrines (249 to 254) stay out.
 *
 * The last soldier. A story always has Denam, whom nobody can sell or send away. A run has nobody like that: the last one
 * could be sold at the auction (30 December 2026) or dismissed, and without a soldier the Rush screen cannot come up.
 * The auction then offers nobody, and Dismiss gets the answer Denam gives.
 *
 * Part of rush_mode.h, game thread. */
#ifndef RUSH_BEAST_H
#define RUSH_BEAST_H
enum { BE_FIRST = 151, BE_MANY = 14, BE_CLASS = 0x49, BE_PLAIN = 1 };          /* 1: Warrior, never on the list */
/* ---- the auction ---- */
static const uint8_t be_ordinary[BE_MANY] = {33, 34, 42, 42, 39, 36, 40, 40, 41, 41, 42, 42, 43, 43};     /* roll_pool.stronger() in tools/ */
static uint8_t be_counts[256];
static uint8_t (*be_next_list[2])(void), be_shut;       /* shut: without its half of the goods the list stays as it is */
static int le_guest(const uint8_t *ch);
/* Only one is left. Whoever is lent for one battle does not count. */
static int be_last(void) {
    unsigned n = 0;
    if (!rush_run()) return 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) { const uint8_t *ch = pw_soldier(i); n += ch && le_guest(ch) < 0; }
    return n < 2;
}
static uint8_t be_list(unsigned which) {
    uint8_t was[RUSH_PLACES] = {0};
    const int last = be_last();
    if (rush_run() && (last || !be_shut)) for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        uint8_t *job = mm_base + RUSH_ARMY + i * RUSH_SOLDIER + 0x40 + BE_CLASS;
        const uint8_t as = last ? BE_PLAIN : be_counts[*job];
        if (pw_soldier(i) && as != *job) { was[i] = *job; *job = as; }
    }
    const uint8_t any = be_next_list[which]();               /* the game's own rules, whatever they are */
    for (unsigned i = 0; i < RUSH_PLACES; ++i) if (was[i]) mm_base[RUSH_ARMY + i * RUSH_SOLDIER + 0x40 + BE_CLASS] = was[i];
    return any;
}
static uint8_t be_list_0(void) { return be_list(0); }
static uint8_t be_list_1(void) { return be_list(1); }
/* ---- Dismiss ---- */
enum { BE_WHO = 0x7128, BE_STAYS = 13027 };            /* the window's soldier; the text DISMISS_HERO */
static uint8_t (*be_next_stays[2])(const uint8_t *);
static void (*be_next_says[2])(uint8_t *, int, const char *);
/* May this one not be sent away? */
static uint8_t be_stays(unsigned which, const uint8_t *ch) {
    const uint8_t stays = be_next_stays[which](ch);
    return stays || (ch && le_guest(ch) < 0 && be_last());
}
static uint8_t be_stays_0(const uint8_t *ch) { return be_stays(0, ch); }
static uint8_t be_stays_1(const uint8_t *ch) { return be_stays(1, ch); }
/* What the one who stays says. -1: a line of their own, and that is a farewell for everybody but Denam. */
static void be_says(unsigned which, uint8_t *window, int text, const char *name) {
    uint8_t *ch = rv_ptr(window + BE_WHO);
    if (text < 0 && ch && be_last()) { text = BE_STAYS; name = ((const char *(*)(void *))COOP_ENGINE(0x332e10))(ch); }
    be_next_says[which](window, text, name);
}
static void be_says_0(uint8_t *window, int text, const char *name) { be_says(0, window, text, name); }
static void be_says_1(uint8_t *window, int text, const char *name) { be_says(1, window, text, name); }
/* A monster is sold: which column of the goods. */
static int be_auction(uint8_t **relay) {
    static const uint8_t before[9] = {0x0f, 0xb6, 0x43, BE_CLASS, 0xb9, 0x40, 0, 0, 0};      /* movzx eax, byte [rbx+49h]; mov ecx, 40h */
    uint8_t *site = mm_base + 0x40afbb, *r = *relay, patch[9] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
    for (unsigned i = 0; i < 256; ++i) be_counts[i] = (uint8_t)(i >= BE_FIRST && i < BE_FIRST + BE_MANY ? be_ordinary[i - BE_FIRST] : i);
    if (memcmp(site, before, 9)) return 0;
    uint8_t code[28] = {0x0f, 0xb6, 0x43, BE_CLASS, 0x48, 0xb9, 0, 0, 0, 0, 0, 0, 0, 0, 0x0f, 0xb6, 0x04, 0x01, 0xb9, 0x40, 0, 0, 0, 0xe9};
    const void *table = be_counts;                           /* mov rcx, table; movzx eax, byte [rcx+rax]; mov ecx, 40h; jmp on */
    memcpy(code + 6, &table, 8);
    memcpy(r, code, sizeof code);
    mpm_rel32(r + 24, site + 9);
    const intptr_t jump = r - (site + 5);
    if (jump < INT32_MIN || jump > INT32_MAX) return 0;
    const int32_t delta = (int32_t)jump;
    memcpy(patch + 1, &delta, 4);
    *relay = r + 32;
    FlushInstructionCache(GetCurrentProcess(), r, 32);
    return mm_write(site, patch, 9);
}
#endif
