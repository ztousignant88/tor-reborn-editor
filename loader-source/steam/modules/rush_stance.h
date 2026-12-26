/* Who looks where when a battle begins. The game turns the whole party the way its side of the map looks, and the enemies of
 * our lists all stand alike; but a run draws its places, and the enemies are often off to one side. So everybody looks to
 * where most of the others are, the near ones first. Part of rush_mode.h; game thread. */
#ifndef RUSH_STANCE_H
#define RUSH_STANCE_H
/* 0 east, 1 south, 2 west, 3 north, as in the enemies' rows and for the game's own turning. */
static unsigned ry_toward(int x, int y, const uint8_t (*tile)[2], unsigned n, unsigned otherwise) {
    float u = 0, v = 0;
    for (unsigned i = 0; i < n; ++i) {
        const float dx = (float)(tile[i][0] - x), dy = (float)(tile[i][1] - y), d = dx * dx + dy * dy;
        if (d > 0) { u += dx / d; v += dy / d; }
    }
    const float along = u < 0 ? -u : u, across = v < 0 ? -v : v;
    if (along < .0001f && across < .0001f) return otherwise & 3;
    return along >= across ? (u > 0 ? 0 : 2) : v > 0 ? 1 : 3;
}
/* The places of the party, by the game's own rule (0x2EE560): four in a row, three rows. */
static void ry_place(const RushStart *st, unsigned i, uint8_t at[2]) {
    static const int8_t way[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    const int8_t *a = way[(st->side + 3) & 3], *b = way[(st->side + 2) & 3];
    at[0] = (uint8_t)(st->x + a[0] * (int)(i % 4) + b[0] * (int)(i / 4));
    at[1] = (uint8_t)(st->y + a[1] * (int)(i % 4) + b[1] * (int)(i / 4));
}
/* scene: the line-up is in it, twelve places from +0x7C on. NULL: as many as the battle allows, from the first place on. */
static unsigned ry_party(const uint8_t *scene, const RushCard *card, uint8_t at[12][2]) {
    const RushStart *st = rush_data.starts + card->start;
    unsigned n = 0;
    for (unsigned i = 0; i < 12 && scene; ++i) if (scene[0x7c + 0x3c0 * i]) ry_place(st, i, at[n++]);
    for (unsigned i = 0; !n && i < 12 && i < card->bring; ++i) ry_place(st, i, at[i]);
    if (!n) n = min(12u, (unsigned)card->bring);
    return n;
}
/* One of ours is put on the field. */
static void *rush_next_placed;
static uint8_t *rush_placed(uint8_t *scene, void *battle, uint8_t *character, uint32_t tile, unsigned facing) {
    const RushCard *card = &rush.battle;
    if (rush.phase && re_u32(scene + 0x1d80c) == RUSH_STAGE && card->foes && card->foes <= RUSH_FOES)
        facing = ry_toward((int)(tile & 0xffff), (int)(tile >> 16), (const uint8_t (*)[2])card->foe_tile, card->foes, facing);
    return ((uint8_t *(*)(uint8_t *, void *, uint8_t *, uint32_t, unsigned))rush_next_placed)(scene, battle, character, tile, facing);
}
#endif
