/* The run's first unit at the counter. The game draws Denam there, always the same picture of him seen from
 * behind, whoever is in the army. In a run his picture stays away and the first unit of the row on the main
 * screen stands in his place: its own sprite and colours, drawn by the game's own routines. */
#ifndef RUSH_VISITOR_H
#define RUSH_VISITOR_H

enum { VS_POSE = 10, VS_WAY = 3 };              /* standing still; seen from behind, towards the keeper */
static struct { unsigned place, shop, large, told; } vs;               /* place in the army + 1 */
static void (*vs_next[2])(uint8_t *, void *, unsigned, unsigned);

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
static void vs_counter(unsigned at, uint8_t *slot, void *ctx, unsigned x, unsigned y) {
    if (!rush_run()) { vs_next[at](slot, ctx, x, y); return; }                /* the story keeps Denam */
    if (!slot[0xe4] || !vs.place || vs.place > RUSH_PLACES) return;
    uint8_t *soldier = mm_base + RUSH_ARMY + (vs.place - 1u) * RUSH_SOLDIER, *ch = soldier + 0x40;
    if (!soldier[0]) return;
    /* A unit's feet are a little above Denam's. A large monster takes a step back, or it stands in the counter;
     * Deneb's shop has a table behind the customer, so there it goes more to the side. */
    const float dx = vs.large ? -12.f : 0.f, dy = !vs.large ? 2.f : vs.shop == 16 ? 4.f : 6.f;
    const int ok = vs_draw(ch, ctx, (float)(int16_t)x + dx, (float)(int16_t)y + dy);
    if (!vs.told) { vs.told = 1; rush_log(ok ? "Rush: the unit in army place %u stands at the counter." : "Rush: the sprite of the unit in army place %u is not there; nobody stands at the counter.", vs.place - 1); }
}
static void vs_counter_0(uint8_t *slot, void *ctx, unsigned x, unsigned y) { vs_counter(0, slot, ctx, x, y); }
static void vs_counter_1(uint8_t *slot, void *ctx, unsigned x, unsigned y) { vs_counter(1, slot, ctx, x, y); }
#endif
