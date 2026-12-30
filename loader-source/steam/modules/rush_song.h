/* The song of a battle in a run.
 *
 * The record of a battle names its song (+0x26). All battles of a run borrow one record, so all of them had the same song. Now each
 * has one the game plays in its own battles on that map (the user, 30 December 2026): by chance where there are several, and then not
 * the one that has just been heard. The same battle always has the same song, also when it is begun again or read from a quick save.
 *
 * Part of rush_mode.h, game thread. */
#ifndef RUSH_SONG_H
#define RUSH_SONG_H
#include "rush_tunes.h"
static struct { uint32_t battle; uint8_t song, before; } rush_tune;
static uint8_t rush_song_of(unsigned map, uint8_t usual) {
    const RushRecord *run = rush_run();
    uint32_t dice = ((run ? run->seed : rush.seed) ^ map * 0x9e3779b1u) + (run ? run->won : rush.won) * 0x85ebca6bu;
    dice ^= dice >> 15; dice *= 0x2c1b3c6du; dice ^= dice >> 12; dice *= 0x297a2d39u; dice ^= dice >> 15;
    if (!rush_tune.song || dice != rush_tune.battle) { rush_tune.before = rush_tune.song; rush_tune.battle = dice; }
    rush_tune.song = usual;
    for (unsigned i = 0; i < sizeof bt_maps / sizeof *bt_maps; ++i) {
        if (bt_maps[i].map != map) continue;
        uint8_t fit[BT_MOST];
        unsigned n = 0;
        for (unsigned k = 0; k < BT_MOST; ++k) if (bt_maps[i].song[k] && bt_maps[i].song[k] != rush_tune.before) fit[n++] = bt_maps[i].song[k];
        if (n) rush_tune.song = fit[dice % n];
        else if (bt_maps[i].song[0]) rush_tune.song = bt_maps[i].song[0];
        break;
    }
    return rush_tune.song;
}
#endif
