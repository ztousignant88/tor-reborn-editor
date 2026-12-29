/* Buried treasure: on every battlefield of a run there are three spots, six where finding one is an objective (DG_ALWAYS_MOST 1: six
 * everywhere; the user decides later, 28 December 2026). The game knows six at most. New ones each time, and what lies there is always one Platinum
 * Oberyth for the Chaos Gate. It is found as the game has it (0x3B2310): one of ours ends a turn there; guests and enemies do not.
 * The spots are in the record of the battle, what is in them in a set of loot that the game leaves empty; both go back afterwards.
 * The game lets an army keep what it dug up when it retreats. Here it goes back into the ground, or digging would pay without
 * fighting. Part of rush_mode.h; game thread. */
#ifndef RUSH_DIG_H
#define RUSH_DIG_H
enum { DG_SPOTS = 3, DG_MOST = 6, DG_ALWAYS_MOST = 0, DG_AT = 0x54, DG_APART = 5, DG_FAR = 26 };
static struct { unsigned had; int on; } dg;
static unsigned rg_owned(unsigned id);
static void lo_set(unsigned id, unsigned count);
static int rush_in_run(void);
/* row: the record of the battle before it is written. */
static void dg_bury(uint8_t *row, const RushCard *card) {
    uint8_t set[24], *loot = re_row(DG_SETS, 24, DG_LENT);
    const uint32_t keep = rush.seed;
    uint16_t spot[DG_MOST];
    unsigned n = 0, want = DG_ALWAYS_MOST ? DG_MOST : DG_SPOTS;
    for (unsigned k = 0; k < RUSH_GOALS; ++k) if (card->goal[k] < rush_data.n_goals && rush_data.goals[card->goal[k]].condition == RUSH_TREASURE) want = DG_MOST;
    static uint16_t list[GD_CELLS];
    dg.on = 0;
    if (!rush_in_run() || !loot || !tr_field(card, 1)) return;
    for (unsigned i = 0; i < 24; ++i) if (loot[i]) { rush_log("Rush: nothing is buried here, the empty set of loot is not empty."); return; }
    rush.seed = (keep ^ (uint32_t)GetTickCount64() * 2654435761u) | 1;             /* not the same spots again after a load */
    for (unsigned apart = DG_APART; n < want && apart; --apart) {
        unsigned all = 0;
        for (unsigned c = 0; c < GD_CELLS; ++c) {
            int fits = tr.d[c] != 255 && !tr.mine[c] && tr.gap[c] >= 2 && tr.d[c] <= DG_FAR;
            for (unsigned i = 0; i < card->foes && fits; ++i) fits = gd_at(card->foe_tile[i][0], card->foe_tile[i][1]) != (int)c;
            for (unsigned i = 0; i < n && fits; ++i) fits = gd_man(c, spot[i]) >= apart;
            if (fits) list[all++] = (uint16_t)c;
        }
        while (all && n < want) {
            spot[n] = list[rush_random(all)];
            unsigned left = 0;
            for (unsigned i = 0; i < all; ++i) if (gd_man(list[i], spot[n]) >= apart) list[left++] = list[i];
            all = left;
            ++n;
        }
    }
    rush.seed = keep;
    if (!n) return;
    for (unsigned i = 0; i < 12; ++i) { set[2 * i] = (uint8_t)PG_OBERYTH; set[2 * i + 1] = (uint8_t)(PG_OBERYTH >> 8); }
    memcpy(rush_saved.loot_row, loot, 24);
    if (!mm_write(loot, set, 24)) return;
    rush_saved.loot = loot;
    for (unsigned i = 0; i < n; ++i) { uint8_t *s = row + DG_AT + 6 * i; s[0] = (uint8_t)(spot[i] & 31); s[1] = (uint8_t)(spot[i] >> 5); s[2] = 0; s[3] = DG_LENT; }
    dg.had = rg_owned(PG_OBERYTH);
    dg.on = 1;
    char where[96] = "";
    for (unsigned i = 0, at = 0; i < n; ++i) at += (unsigned)snprintf(where + at, sizeof where - at, " %u,%u", spot[i] & 31, spot[i] >> 5);
    rush_log("Rush: Platinum Oberyth is buried at%s.", where);
}
/* Back on the map. Returns how many had to be left behind. */
static unsigned dg_back(int victory) {
    const unsigned now = dg.on ? rg_owned(PG_OBERYTH) : 0;
    const int was = dg.on;
    dg.on = 0;
    if (!was || now <= dg.had || !rush_in_run()) return 0;
    if (victory) { rush_log("Rush: %u Platinum Oberyth more than before the battle.", now - dg.had); return 0; }
    lo_set(PG_OBERYTH, dg.had);
    rush_log("Rush: back without a victory, %u Platinum Oberyth stay in the ground.", now - dg.had);
    return now - dg.had;
}
#endif
