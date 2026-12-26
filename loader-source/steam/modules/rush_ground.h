/* The ground of a battlefield as the game walks on it: which tiles somebody can stand on (rush-mode.dat), how high they are (the
 * player's own map file), and how far it is from one to another, with steps of one and leaps over one tile, which everybody can do
 * (0x3C2F30). Part of rush_mode.h; game thread. A tile is x + 32 * y. */
#ifndef RUSH_GROUND_H
#define RUSH_GROUND_H
enum { GD_CELLS = 1024, GD_NONE = 255 };
static struct { unsigned of; uint8_t z[GD_CELLS], all[GD_CELLS]; } gd;                    /* z: how high, GD_NONE where nobody can stand; all: also under walls and water */
static const uint8_t *rr_height_of(const RushMap *map);
static const int8_t gd_way[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
static unsigned gd_man(unsigned a, unsigned b) { return (unsigned)abs((int)(a & 31) - (int)(b & 31)) + (unsigned)abs((int)(a >> 5) - (int)(b >> 5)); }
static int gd_at(int x, int y) { return x < 0 || y < 0 || x > 31 || y > 31 ? -1 : x + 32 * y; }
static int gd_open(unsigned map) {
    if (gd.of == map + 1) return 1;
    const uint8_t *h = map < rush_data.n_maps ? rr_height_of(rush_data.maps + map) : NULL;
    gd.of = 0;
    if (!h) return 0;
    memcpy(gd.all, h, sizeof gd.all);
    for (unsigned c = 0; c < GD_CELLS; ++c) gd.z[c] = rush_data.stand[128 * map + (c >> 3)] >> (c & 7) & 1 ? h[c] : GD_NONE;
    gd.of = map + 1;
    return 1;
}
/* The tile that somebody gets to from here in one go. -1: none that way. */
static int gd_next(int c, unsigned way, int leap) {
    const int x = c & 31, y = c >> 5, q = gd_at(x + gd_way[way][0], y + gd_way[way][1]), r = gd_at(x + 2 * gd_way[way][0], y + 2 * gd_way[way][1]);
    if (q >= 0 && gd.z[q] != GD_NONE && abs(gd.z[q] - gd.z[c]) <= 1) return q;
    return leap && q >= 0 && r >= 0 && gd.z[r] != GD_NONE && gd.all[q] != GD_NONE && gd.all[q] <= min(gd.z[c], gd.z[r]) && abs(gd.z[r] - gd.z[c]) <= 1 ? r : -1;
}
/* How many steps it is from any of these tiles, 255 where nobody gets. shut: tiles nobody may pass. */
static void gd_walk(uint8_t far_[GD_CELLS], const uint16_t *from, unsigned n, int leap, const uint8_t *shut) {
    static uint16_t queue[GD_CELLS];
    unsigned head = 0, tail = 0;
    memset(far_, 255, GD_CELLS);
    for (unsigned i = 0; i < n; ++i) if (from[i] < GD_CELLS && gd.z[from[i]] != GD_NONE && far_[from[i]]) { far_[from[i]] = 0; queue[tail++] = from[i]; }
    while (head < tail) {
        const int c = queue[head++];
        for (unsigned k = 0; k < 4; ++k) {
            const int q = gd_next(c, k, leap);
            if (q < 0 || far_[q] != 255 || (shut && shut[q])) continue;
            far_[q] = (uint8_t)min(far_[c] + 1, 254);
            queue[tail++] = (uint16_t)q;
        }
    }
}
#endif
