/* The run's first unit at the counter. The game draws Denam there, always the same picture of him seen from
 * behind, whoever is in the army. In a run his picture stays away and the first unit of the row on the main
 * screen stands in his place: its own sprite and colours, drawn by the game's own routines. */
#ifndef RUSH_VISITOR_H
#define RUSH_VISITOR_H

enum { VS_POSE = 10, VS_WAY = 3 };              /* standing still; seen from behind, towards the keeper */
static struct { unsigned place, shop, large, told; } vs;               /* place in the army + 1 */
static void (*vs_next[2])(uint8_t *, void *, unsigned, unsigned);

/* Dorgalua as the last one of the Palace. A figure's first word names its kind of body. At the counter he stands in the pose of the game's menus,
 * where he has a small figure; his others are three times as tall as anybody. */
enum { VS_BANKS = 0xd69dd0, VS_GIANT = 24 };
/* His file is seventeen times as large as anybody else's, and the game's request for it comes back with nothing when the army's sprites are
 * read: the story never has him in the army, and the game stops at the empty answer. Then the same file is taken out of the player's game
 * and handed over; the game frees it, so it lies in the game's own memory. The game does not clear the answer before it asks; that is done here. */
enum { VS_ALLOC = 0x37650 };
static void (*vs_next_wait)(void *);
static void vs_giant_file(void *request, void **archive, unsigned sprite, unsigned actor) {
    if (sprite == 155 && actor == 35) *archive = NULL;
    vs_next_wait(request);
    if (sprite != 155 || actor != 35 || *archive) return;
    RiFile file = ri_file(L"Data\\object\\DorgaluaXL00.dat");
    void *to = file.n > 32 && !memcmp(file.p, "pakd\2", 5) && rf_u32(file.p + 20) == 35 && rf_u32(file.p + 24) == 0x1009b ? ((void *(*)(size_t))COOP_ENGINE(VS_ALLOC))(file.n) : NULL;
    if (to) { memcpy(to, file.p, file.n); *archive = to; }
    rush_log(to ? "Rush: the sprite of Dorgalua's last form was taken from its file." : "Rush: the sprite of Dorgalua's last form could not be read.");
    free(file.p);
}
static int vs_run(void) { return rush_run() != NULL; }

/* A shop of a run opens. The map has everybody's sprite in memory; a missing one is read now, as for a recruit. */
static void vs_enter(unsigned shop) {
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown = 0, level;
    vs.place = vs.told = 0;
    vs.shop = shop;
    if (!rush_run() || !rush_read_army(unit, &shown, &level, jobs) || !shown) return;
    uint8_t *ch = mm_base + RUSH_ARMY + unit[0].place * RUSH_SOLDIER + 0x40;
    void *sprites = rv_ptr(mm_base + 0xd6a1b8);
    if (!sprites) return;
    const int body = ((int16_t (*)(void *))COOP_ENGINE(0x332680))(ch);
    if (body <= 0) return;
    if (!((uint8_t (*)(void *, int))COOP_ENGINE(0x2e5d10))(sprites, body)) ((void (*)(void *, unsigned))COOP_ENGINE(0x31eeb0))(ch, 7);
    vs.place = unit[0].place + 1u;
    vs.large = unit[0].family != 0;
}
/* The unit at x, y of the scene (480 x 270), the way the game draws one in its own windows (0x3ece20). */
static int vs_draw(uint8_t *ch, void *ctx, float x, float y) {
    _Alignas(16) uint8_t entry[0x100] = {0};
    void *skin = NULL, *who = ch;
    uint8_t *colours = mm_base + 0xe8f9e0;
    ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x1a1450))(ctx, 8, 1);
    memcpy(entry + 0xe0, &who, 8);
    ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x3ee7e0))(entry, VS_POSE, VS_WAY);
    if (rv_ptr(entry) == mm_base + VS_BANKS + 8 * VS_GIANT) ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x3ee7e0))(entry, RY_MENU, 0);
    if (!((uint8_t (*)(void *, void *, void *, void **))COOP_ENGINE(0x3ed780))(ctx, ch, entry, &skin) || !skin) return 0;
    const int lit = ((int (*)(void *))COOP_ENGINE(0x26f160))(skin) == 1;
    const unsigned shade = ((uint8_t (*)(void *))COOP_ENGINE(0x333ba0))(ch);
    ((void (*)(void *, void *, unsigned, unsigned, int, int))COOP_ENGINE(0x2f18c0))(colours, ctx, re_u16(ch + 0x52) & 31, ch[0x50], lit, (int)shade);
    ((void (*)(void *, void *))COOP_ENGINE(0x339ea0))(colours + 32 * (intptr_t)((int (*)(void *))COOP_ENGINE(0x331920))(ch), ctx);
    if (lit) {
        ((void (*)(void *, unsigned))COOP_ENGINE(0x1a0c60))(ctx, 2);
        ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x1a1450))(ctx, 4, 0);
        ((void (*)(void *, void *))COOP_ENGINE(0x26f440))(skin, ctx);
    }
    ((void (*)(void *, void *, float, float, int, int, float, float))COOP_ENGINE(0x2e0ce0))(entry, ctx, x, y, 0, 0, 1.f, 1.f);
    if (lit) {
        ((void (*)(void *, unsigned))COOP_ENGINE(0x1a1690))(ctx, 0);
        ((void (*)(void *, unsigned))COOP_ENGINE(0x1a0c60))(ctx, 1);
        ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x1a1450))(ctx, 4, 1);
    }
    return 1;
}
/* A window asks a figure for a pose: the cheer for a new level behind a battle (0x11), and a turn (0x73) and a leap (0x74) in the army's windows. Not every set of figures
 * has them, and the game then draws nothing at all. Dorgalua and Rodrick have none of the three. Instead of a cheer they take 0x12 of their own set: they crouch, raise an
 * arm and stand again, the same pictures at nearly the same moments as the others' cheer. Its own sound (2052) stays out: the window has one. Everybody else, the giant with
 * the figure for menus too, stays as they stand. */
enum { VS_CHEER = 0x11, VS_LEAP = 0x74, VS_ARM_UP = 0x12, VS_MUTE = 0x80 };
static void (*vs_next_pose)(uint8_t *, unsigned, unsigned), (*vs_next_pose_army)(uint8_t *, unsigned, unsigned);
static int vs_knows(uint8_t *figure, unsigned pose) {
    const uint8_t *set = rv_ptr(figure);
    if (!set || !(set = rv_ptr(set)) || memcmp(set, "SAS3", 4)) return 1;                           /* nothing to look at: as the game does it */
    if (4 * pose + 3 >= re_u32(set + 12)) return 0;
    for (unsigned way = 0; way < 4; ++way) if (re_u32(set + 16 + 16 * pose + 4 * way) >= 2) return 1;     /* the game's own test (0x2e2878) */
    return 0;
}
static void vs_posed(void (*next)(uint8_t *, unsigned, unsigned), uint8_t *figure, unsigned pose, unsigned way) {
    if (vs_knows(figure, pose)) { next(figure, pose, way); return; }
    if ((pose != VS_CHEER && pose != VS_LEAP) || rv_ptr(figure) == mm_base + VS_BANKS + 8 * VS_GIANT || !vs_knows(figure, VS_ARM_UP)) return;
    next(figure, VS_ARM_UP, way);
    figure[0x58] |= VS_MUTE;
}
static void vs_pose(uint8_t *figure, unsigned pose, unsigned way) { vs_posed(vs_next_pose, figure, pose, way); }
static void vs_pose_army(uint8_t *figure, unsigned pose, unsigned way) { vs_posed(vs_next_pose_army, figure, pose, way); }
static void vs_counter(unsigned at, uint8_t *slot, void *ctx, unsigned x, unsigned y) {
    if (!rush_run()) { vs_next[at](slot, ctx, x, y); return; }                /* the story keeps Denam */
    if (!slot[0xe4] || !vs.place || vs.place > RUSH_PLACES) return;
    uint8_t *soldier = mm_base + RUSH_ARMY + (vs.place - 1u) * RUSH_SOLDIER, *ch = soldier + 0x40;
    if (!soldier[0]) return;
    /* A unit's feet are a little above Denam's. A large monster takes half a step back, or it stands in the counter; no further
     * down than this, or it stands on the chest in the foreground (user, 28 December). The same spot is free in all three shops. */
    const float dx = vs.large ? -6.f : 0.f, dy = vs.large ? 0.f : 2.f;
    const int ok = vs_draw(ch, ctx, (float)(int16_t)x + dx, (float)(int16_t)y + dy);
    if (!vs.told) { vs.told = 1; rush_log(ok ? "Rush: the unit in army place %u stands at the counter." : "Rush: the sprite of the unit in army place %u is not there; nobody stands at the counter.", vs.place - 1); }
}
static void vs_counter_0(uint8_t *slot, void *ctx, unsigned x, unsigned y) { vs_counter(0, slot, ctx, x, y); }
static void vs_counter_1(uint8_t *slot, void *ctx, unsigned x, unsigned y) { vs_counter(1, slot, ctx, x, y); }
#endif
