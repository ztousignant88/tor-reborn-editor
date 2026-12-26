/* Draws Deneb's Emporium: her room, the cauldron, three covered cards, and herself, who sits on the one that is chosen.
 * What lies where and when is in rush_stand.h. Her room, her sprite, the cauldron with its loose lid, the stars and the
 * smoke are the ones of the game's own shop, the covers are the Star, the Moon and the Sun of its Tarot cards, all read from
 * the player's files when they are needed (rush_tarot.h). What was bought is painted by rush_choice.h.
 * Included by rush_render.h after rush_flip.h. */
#ifndef RUSH_BREW_H
#define RUSH_BREW_H
#include "rush_stand.h"

/* ---- the large picture: the lights are where all large pictures have them ---- */
static const RaPart wb_coin = {1080, 700, 192, 192}, wb_hand = {1284, 702, 48, 48}, wb_wing = {1344, 702, 88, 55}, wb_exit = {1444, 702, 64, 64}, wb_plate = {1284, 780, 248, 52},
    wb_funds = {0, 1480, 400, 64}, wb_goth = {410, 1480, 200, 64}, wb_once = {620, 1480, 900, 64};
static inline RaPart wb_digit(unsigned i) { return (RaPart){(short)(i * 48), 1560, 44, 64}; }
static inline RaPart wb_price(unsigned k) { return (RaPart){(short)(k * 320), 1640, 300, 80}; }
enum { WB_ARCH_X = 30, WB_ARCH_Y = 30, WB_ARCH_W = CH_W - 60, WB_ARCH_H = 478, WB_ARCH_R = 96, WB_PLATE_X = 58, WB_PLATE_Y = 532, WB_PLATE_W = CH_W - 116, WB_PLATE_H = 74 };
static const uint32_t wb_ink[SD_CARDS] = {RC_RGB(96, 214, 120), RC_RGB(84, 160, 255), RC_RGB(255, 190, 64)};
static struct {
    ID3D11ShaderResourceView *art, *line;
    wchar_t said[128]; int wide;                                                              /* her words, as they were painted */
    float lift[SD_CARDS], yaw[SD_CARDS], pitch[SD_CARDS], side; uint64_t last;
    uint32_t glow;
} wb;
static short wb_wide[11];                                                                     /* how wide each digit is; written before the picture is there */

/* A window with a flat arch on top. */
static RiMask wb_arch(int w, int h, int r) {
    RiMask m = rm_new(w, h);
    for (int j = 0; j < h && m.a; ++j)
        for (int i = 0; i < w; ++i) {
            unsigned in = 0;
            for (int k = 0; k < 16; ++k) {
                const float x = ((float)i + ((float)(k % 4) + .5f) / 4) / (float)w * 2 - 1, y = (float)j + ((float)(k / 4) + .5f) / 4, v = 1 - y / (float)r;
                in += v <= 0 || x * x + v * v <= 1;
            }
            m.a[(size_t)j * w + i] = (uint8_t)(in * 255 / 16);
        }
    return m;
}
static uint32_t wb_mix(uint32_t a, uint32_t b, float v) {
    uint32_t out = 0;
    for (unsigned s = 0; s < 24; s += 8) out |= (uint32_t)lrintf((float)(a >> s & 255) * (1 - v) + (float)(b >> s & 255) * v) << s;
    return out;
}
static inline uint32_t wb_solid(uint32_t rgb) { return rgb | 0xff000000u; }
/* A shape in one colour that grows darker towards the lower edge. */
static void wb_metal(RiPic *to, const RiMask *m, int x, int y, uint32_t top, uint32_t end) {
    for (int j = 0; j < m->h && m->a; ++j) {
        const float v = (float)j / (float)m->h, sheen = .5f + .5f * sinf(v * 9.4f + .7f);
        const uint32_t c = wb_mix(wb_mix(top, end, v), RC_RGB(255, 250, 232), .16f * sheen);
        for (int i = 0; i < m->w; ++i) {
            const unsigned a = m->a[(size_t)j * m->w + i];
            if (!a || x + i < 0 || x + i >= to->w || y + j < 0 || y + j >= to->h) continue;
            uint32_t *q = to->p + (size_t)(y + j) * to->w + x + i;
            *q = ri_mix(*q, c | a << 24);
        }
    }
}
/* The painting: a cut-out of the Tarot card. The sky of the Star becomes green, as its card is. */
static RiPic wb_painting(unsigned k) {
    static const short from[SD_CARDS][2] = {{17, 326}, {18, 330}, {19, 322}};
    wchar_t path[64];
    swprintf(path, 64, L"Data\\effect\\en-us\\chr_make\\cm%04u_0001.efz", (unsigned)from[k][0]);
    RiFile file = ha_open(path);
    RiPic all = file.p ? ri_unpack(ha_find(file, NULL, 0), 24, 4, 976, 2036) : (RiPic){0}, out = {0};
    if (all.p) out = ri_scale(&all, 72, from[k][1], 832, 832.f * WB_ARCH_H / WB_ARCH_W, WB_ARCH_W, WB_ARCH_H);
    ri_free(&all);
    free(file.p);
    for (int i = 0; out.p && i < out.w * out.h; ++i) {
        float c[3], light = 0;
        for (unsigned s = 0; s < 3; ++s) c[s] = (float)(out.p[i] >> 8 * s & 255);
        if (!k) {
            const float cold = c[2] - c[0], v = cold <= 0 ? 0 : cold > 70 ? 1 : cold / 70;
            const float green = c[1] * .45f + c[2] * .62f, blue = c[1] * .5f + c[0] * .42f;
            c[1] += (green - c[1]) * v; c[2] += (blue - c[2]) * v; c[0] *= 1 - .45f * v;
        }
        for (unsigned s = 0; s < 3; ++s) light += c[s] / 3;
        /* a little of the card's colour over everything, dark towards the lower corners */
        const float x = (float)(i % out.w) / (float)out.w * 2 - 1, y = (float)(i / out.w) / (float)out.h, fall = 1 - .34f * x * x * y - .30f * y * y;
        uint32_t v = 0;
        for (unsigned s = 0; s < 3; ++s) { const float t = (c[s] * .86f + light * (float)(wb_ink[k] >> 8 * s & 255) / 255 * .22f) * fall; v |= (uint32_t)(t > 255 ? 255 : t) << 8 * s; }
        out.p[i] = v | 0xff000000u;
    }
    return out;
}
static void wb_cover(RiPic *to, unsigned k) {
    const uint32_t gold = RC_RGB(236, 204, 128), brass = RC_RGB(120, 84, 40), ink = wb_ink[k], rim = wb_mix(gold, ink, .3f), low = wb_mix(brass, ink, .22f);
    const int ox = ca_front((int)k).x + CA_ROOM, oy = CA_ROOM;
    RiPic cloth = {0}, art = wb_painting(k);
    RiMask body = rm_rounded(CH_W, CH_H, 20), in = rm_rounded(CH_W - 10, CH_H - 10, 16), deep = rm_rounded(CH_W - 14, CH_H - 14, 14), soft = rm_new(CA_WIDE, CA_TALL);
    for (int y = 0; y < CH_H && soft.a && body.a; ++y) memcpy(soft.a + (size_t)(y + CA_ROOM + 4) * CA_WIDE + CA_ROOM, body.a + (size_t)y * CH_W, CH_W);
    rm_blur(&soft, 7);
    ri_ink(to, &soft, ox - CA_ROOM, oy - CA_ROOM, 0, 190);
    wb_metal(to, &body, ox, oy, rim, low);
    ri_ink(to, &in, ox + 5, oy + 5, RC_RGB(10, 8, 12), 255);
    /* tapestry of the title screen, dark, in the colour of the card */
    ca_view(&cloth, "ch_cloth");
    for (int y = 0; y < deep.h && deep.a; ++y)
        for (int x = 0; x < deep.w; ++x) {
            const float dx = (float)x / (float)deep.w * 2 - 1, dy = (float)y / (float)deep.h * 2 - 1, r = dx * dx + dy * dy;
            const uint32_t c = cloth.p ? cloth.p[(size_t)((y + 20) % cloth.h) * cloth.w + (x + 60) % cloth.w] : 0x808080;
            const float light = (.299f * (float)(c & 255) + .587f * (float)(c >> 8 & 255) + .114f * (float)(c >> 16 & 255)) / 255;
            uint32_t v = 0;
            for (unsigned s = 0; s < 24; s += 8) { const float t = (float)(ink >> s & 255) * (.10f + .62f * light) * (1 - .30f * r); v |= (uint32_t)(t > 255 ? 255 : t < 0 ? 0 : t) << s; }
            uint32_t *q = to->p + (size_t)(oy + 7 + y) * to->w + ox + 7 + x;
            *q = ri_mix(*q, v | (uint32_t)deep.a[(size_t)y * deep.w + x] << 24);
        }
    /* a fine line of gold all around */
    RiMask line = rm_rounded(CH_W - 34, CH_H - 34, 10), hole = rm_rounded(CH_W - 38, CH_H - 38, 9);
    for (int y = 0; y < hole.h && line.a && hole.a; ++y) for (int x = 0; x < hole.w; ++x) { uint8_t *q = line.a + (size_t)(y + 2) * line.w + x + 2; *q = (uint8_t)(*q * (255 - hole.a[(size_t)y * hole.w + x]) / 255); }
    wb_metal(to, &line, ox + 17, oy + 17, wb_mix(rim, 0, .15f), low);
    /* the window */
    RiMask far_ = wb_arch(WB_ARCH_W + 22, WB_ARCH_H + 22, WB_ARCH_R + 11), out = wb_arch(WB_ARCH_W + 12, WB_ARCH_H + 12, WB_ARCH_R + 6), edge = wb_arch(WB_ARCH_W + 4, WB_ARCH_H + 4, WB_ARCH_R + 2), pane = wb_arch(WB_ARCH_W, WB_ARCH_H, WB_ARCH_R);
    ri_ink(to, &far_, ox + WB_ARCH_X - 11, oy + WB_ARCH_Y - 11, RC_RGB(8, 6, 9), 150);
    wb_metal(to, &out, ox + WB_ARCH_X - 6, oy + WB_ARCH_Y - 6, rim, low);
    ri_ink(to, &edge, ox + WB_ARCH_X - 2, oy + WB_ARCH_Y - 2, RC_RGB(16, 10, 10), 255);
    for (int y = 0; y < pane.h && pane.a; ++y)
        for (int x = 0; x < pane.w; ++x) {
            const int near_ = min(min(x, pane.w - 1 - x), pane.h - 1 - y);
            uint32_t c = art.p ? art.p[(size_t)y * art.w + x] : wb_solid(wb_mix(ink, 0, .5f));
            if (near_ < 16) c = ri_mix(c, RI_INK(8, 5, 8, (16 - near_) * (16 - near_) * 3 / 4));
            uint32_t *q = to->p + (size_t)(oy + WB_ARCH_Y + y) * to->w + ox + WB_ARCH_X + x;
            *q = ri_mix(*q, (c & 0xffffff) | (uint32_t)pane.a[(size_t)y * pane.w + x] << 24);
        }
    /* the plate for the price, over the lower edge of the window */
    RiMask a = rm_rounded(WB_PLATE_W + 8, WB_PLATE_H + 8, 20), b = rm_rounded(WB_PLATE_W, WB_PLATE_H, 17), n = rm_rounded(WB_PLATE_W + 24, WB_PLATE_H + 24, 28);
    rm_blur(&n, 4);
    ri_ink(to, &n, ox + WB_PLATE_X - 12, oy + WB_PLATE_Y - 9, 0, 150);
    wb_metal(to, &a, ox + WB_PLATE_X - 4, oy + WB_PLATE_Y - 4, rim, low);
    wb_metal(to, &b, ox + WB_PLATE_X, oy + WB_PLATE_Y, wb_mix(RC_RGB(34, 24, 22), ink, .10f), RC_RGB(14, 10, 12));
    free(a.a); free(b.a); free(n.a); free(far_.a); free(out.a); free(edge.a); free(pane.a); free(line.a); free(hole.a); free(body.a); free(in.a); free(deep.a); free(soft.a);
    ri_free(&art);
}
static uint32_t *wb_paint(void) {
    RiPic to = ri_new(CA_SIDE, CA_SIDE), p;
    wchar_t s[32];
    if (!to.p) return NULL;
    for (unsigned k = 0; k < SD_CARDS; ++k) wb_cover(&to, k);
    ca_copy(&to, ca_glow, "ch_glow"); ca_copy(&to, ca_rays, "ch_rays"); ca_copy(&to, ca_flash, "rl_flash"); ca_copy(&to, ca_ring, "rl_ring");
    ca_copy(&to, ca_glint, "rl_glint"); ca_copy(&to, ca_spark, "rl_spark");
    for (int y = -2; y < ca_white.h + 2; ++y) for (int x = -2; x < ca_white.w + 2; ++x) to.p[(ca_white.y + y) * CA_SIDE + ca_white.x + x] = ~0u;
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) { const float v = 1 - fabsf((float)x - 31.5f) / 31.5f; to.p[(ca_shine.y + y) * CA_SIDE + ca_shine.x + x] = 0xffffffu | (uint32_t)lrintf(255 * v * v) << 24; }
    if (ca_view(&p, "ch_goth")) ri_put(&to, &p, wb_coin.x, wb_coin.y);
    if (ca_view(&p, "hand")) ri_put(&to, &p, wb_hand.x, wb_hand.y);
    if (ca_view(&p, "wing")) ri_put(&to, &p, wb_wing.x, wb_wing.y);
    if (ca_view(&p, "leave")) ri_put(&to, &p, wb_exit.x, wb_exit.y);
    if (ca_view(&p, "plate")) ri_put(&to, &p, wb_plate.x, wb_plate.y);
    uint32_t *line = calloc((size_t)CA_SIDE * 96, 4);
    RcCanvas c;
    if (line && rc_open(&c, line, CA_SIDE, 96)) {
        for (unsigned i = 0; i < 11; ++i) { s[0] = i < 10 ? (wchar_t)(L'0' + i) : L','; s[1] = 0; wb_wide[i] = (short)rc_text(&c, RF_FUNDS, (int)i * 48 + 5, 46, s, rc_white, RC_GLOW); }
        for (int y = 0; y < 64; ++y) memcpy(to.p + (size_t)(wb_digit(0).y + y) * CA_SIDE, line + (size_t)y * CA_SIDE, 540 * 4);
        memset(line, 0, (size_t)CA_SIDE * 96 * 4);
        for (unsigned k = 0; k < SD_CARDS; ++k) { rc_number(s, 32, sd_price[k]); rc_text(&c, RF_BIG, (int)k * 320 + 150, 58, s, rc_white, RC_CENTRE | RC_GLOW); }
        for (int y = 0; y < 80; ++y) memcpy(to.p + (size_t)(wb_price(0).y + y) * CA_SIDE, line + (size_t)y * CA_SIDE, 960 * 4);
        rc_close(&c);
        /* Exit, on its plate as beside the shops' own icon */
        if (rc_open(&c, to.p, CA_SIDE, CA_SIDE)) { rc_text(&c, RF_NAME, wb_plate.x + 40, wb_plate.y + 36, rush_word(RTX_EXIT), rc_ink, 0); rc_close(&c); }
    }
    free(line);
    ha_words(to.p, wb_funds, RF_LABEL, rush_word(RTX_FUNDS), rc_white, 0);
    ha_words(to.p, wb_goth, RF_GOTH, rush_word(RTX_GOTH), rc_white, 0);
    ha_words(to.p, wb_once, RF_NAME, L"One card for every victory", RC_RGB(214, 200, 176), RC_CENTRE);
    return to.p;
}

/* ---- asking for the pictures and taking them ---- */
static const uint8_t wb_needs[] = {HA_ROOM, HA_WITCH, HA_PUMPKIN, HA_POT, HA_STARS, HA_SMOKE, HA_RUNE};
/* Under ha.lock. 1: everything was read, or is not to be had. */
static int wb_want(void) {
    int start = 0, all = 1;
    for (unsigned i = 0; i < sizeof wb_needs; ++i) {
        unsigned char *state = ha.state + wb_needs[i];
        if (*state == HS_NONE) *state = HS_WANTED;
        start |= *state == HS_WANTED; all &= *state >= HS_READ;
    }
    if (ha.deck == HS_NONE) ha.deck = HS_WANTED;
    start |= ha.deck == HS_WANTED; all &= ha.deck >= HS_READ;
    if (start && !ha.works) ha.works = QueueUserWorkItem(ha_work, NULL, WT_EXECUTELONGFUNCTION) != 0;
    return all;
}
/* Game thread, while the player still looks at the Rush screen. */
int rush_stand_load(void) {
    if (rush_live != 1) return 1;
    AcquireSRWLockExclusive(&ha.lock);
    const int all = wb_want();
    ReleaseSRWLockExclusive(&ha.lock);
    return all;
}
/* now: her scene is up. */
static void wb_update(int now) {
    AcquireSRWLockExclusive(&ha.lock);
    for (unsigned i = 0; i < sizeof wb_needs; ++i) {
        const unsigned at = wb_needs[i];
        if (ha.state[at] == HS_READ) { ha.view[at] = ha_upload(ha.pic + at); ha.state[at] = ha.view[at] ? HS_THERE : HS_MISSING; }
    }
    if (ha.deck == HS_READ) {
        HaPic p = {CA_SIDE, CA_SIDE, CA_SIDE * 4, 1, (uint8_t *)ha.covers};
        ha.covers = NULL;
        RR_RELEASE(wb.art);
        wb.art = ha_upload(&p);
        ha.deck = wb.art ? HS_THERE : HS_MISSING;
    }
    if (now) wb_want();
    ReleaseSRWLockExclusive(&ha.lock);
}
static void wb_release(void) { RR_RELEASE(wb.art); RR_RELEASE(wb.line); memset(&wb, 0, sizeof wb); ha.lent = NULL; }

/* ---- the scene ---- */
static const float wb_mouth = SD_POT_Y - 60;                                                  /* where the pot is open */
static float wb_slow(float v) { return 1 - (1 - v) * (1 - v) * (1 - v); }
static float wb_spring(float v) { const float w = v - 1; return 1 + w * w * (2.4f * w + 1.4f); }            /* goes a little too far, then back */
static void wb_room(ChPen *p, float t, float light, uint32_t ink) {
    static const struct { float x, y, w, h; } window[] = {{168, 196, 420, 520}, {1016, 40, 420, 460}, {806, 214, 300, 560}, {1440, 800, 520, 300}, {720, 1010, 460, 260}};
    const float s = t / 1000;
    p->dim = .62f * light;
    ha_all(p, HA_ROOM, 1081.6f, 453.6f, 3891, 2067, 0, 0, ha_white(), 1);
    p->dim = 1;
    ha_edges(p, .86f);
    ha_put(p, ca_flash, 960, 560, 2100, 1300, 0, 0, RC_RGB(10, 6, 14), .42f);
    ch_blend(p, 1);
    for (unsigned i = 0; i < sizeof window / sizeof *window; ++i)
        ha_put(p, ca_flash, window[i].x, window[i].y, window[i].w, window[i].h, 0, 0, RC_RGB(255, 196, 120), (.20f + .04f * sinf(s * (.7f + .2f * (float)i) + (float)i)) * light);
    ha_put(p, ca_flash, 960, 1000, 1500, 620, 0, 0, ink, (.16f + .03f * sinf(s * 1.6f)) * light);
    ha_sparks(p, 40, 9, t * .32f, 960, 520, 1860, 1060, RC_RGB(255, 214, 150), .42f * light, 7);              /* dust in the light */
    ch_blend(p, 0);
}
/* The lid: flat on the pot, or one of the ways it turns in the air. */
static void wb_lid(ChPen *p, unsigned way, float x, float y, float spin, float a) {
    static const short at[5][4] = {{142, 17, 68, 48}, {142, 77, 68, 42}, {231, 67, 62, 61}, {327, 3, 54, 62}, {231, 3, 70, 38}};
    const short *c = at[way % 5];
    ha_pic(p, HA_POT, (float)c[0] / 512, (float)c[1] / 128, (float)c[2] / 512, (float)c[3] / 128, x, y, (float)c[2] * 2, (float)c[3] * 2, spin, 0, ha_white(), a);
}
/* The cauldron. boil: 0 to 1; lid: it is on. */
static void wb_pot(ChPen *p, float t, float light, float boil, uint32_t ink, int lid) {
    const uint32_t white = ha_white();
    const float s = t / 1000, shake = 3 * boil * sinf(t / 13), swell = 1 + .05f * boil * fabsf(sinf(t / 90)), x = SD_POT_X + shake, y = SD_POT_Y;
    ha_pic(p, HA_POT, 390.f / 512, 0, 122.f / 512, 1, x, y + 62, 300, 190, 0, 0, white, .95f * light);
    ch_blend(p, 1);
    ch_card(p, SD_POT_X, y + 62, 1, 0, 1.13f, 0);
    cg_runes(p, 0, 0, 470 + 60 * boil, s * .35f, ink, (.55f + .45f * boil) * light);
    cg_runes(p, 0, 0, 330 + 40 * boil, -s * .5f, white, (.16f + .3f * boil) * light);
    ch_flat(p);
    ch_blend(p, 0);
    ha_crisp(p, 1);
    p->dim = light;
    ha_pic(p, HA_POT, 0, 0, 128.f / 512, 1, x, y - 12 * (swell - 1) * 8, 256 * swell, 256 * swell, 0, 0, white, light);
    p->dim = 1;
    if (lid) { wb_lid(p, 0, x + 2, y - 48 + 1.5f * sinf(t / 23) * boil, 0, light); ha_crisp(p, 0); return; }
    ha_crisp(p, 0);
    /* what boils inside, and rises from it */
    ch_blend(p, 1);
    ha_put(p, ca_flash, x, wb_mouth + 22, 190, 84, 0, 0, ink, (.75f + .2f * sinf(s * 3.1f)) * light);
    ha_put(p, ca_flash, x, wb_mouth + 22, 110, 44, 0, 0, white, (.35f + .5f * boil) * light);
    ha_put(p, ca_flash, x, wb_mouth - 30, 420 + 300 * boil, 360 + 300 * boil, 0, 0, ink, (.26f + .5f * boil) * light);
    ha_sparks(p, 16 + (unsigned)(24 * boil), 31, t * (1.2f + 1.6f * boil), x, wb_mouth - 90 - 90 * boil, 120 + 180 * boil, 240 + 240 * boil, ink, (.7f + .3f * boil) * light, 10 + 8 * boil);
    ha_crisp(p, 1);
    for (unsigned i = 0; i < 2; ++i) {
        const float at = t / 95 + 4 * (float)i;
        const unsigned frame = (unsigned)at & 7;
        ha_pic(p, HA_SMOKE, (float)frame / 8, 0, i ? -.125f : .125f, 1, x + (i ? 22.f : -18.f), wb_mouth - 72, 128, 256, 0, 0, ink, (.30f + .4f * boil) * light);
    }
    ha_crisp(p, 0);
    ch_blend(p, 0);
}
/* Where she sits. */
typedef struct { float x, y, spin, air; unsigned pose; int right; } WbSeat;
static unsigned wb_legs(float t) {                                                            /* her legs, crossed one way and the other */
    static const struct { uint8_t pose; uint16_t until; } step[] = {{0, 1100}, {1, 1210}, {2, 1320}, {3, 1430}, {4, 1540}, {5, 2300}, {6, 2410}, {7, 2520}, {8, 2630}, {9, 2740}, {8, 3500}, {7, 3610}, {6, 3720}, {5, 4300}, {4, 4410}, {3, 4520}, {2, 4630}, {1, 4740}};
    const unsigned at = (unsigned)t % step[sizeof step / sizeof *step - 1].until;
    unsigned i = 0;
    while (at >= step[i].until) ++i;
    return step[i].pose;
}
static WbSeat wb_hop(float x0, float y0, float x1, float y1, float v, float high) {
    const float w = ro_ease(v);
    return (WbSeat){x0 + (x1 - x0) * w, y0 + (y1 - y0) * w - high * 4 * v * (1 - v), (x1 > x0 ? 1.f : -1.f) * .22f * sinf(v * 6.2832f), 4 * v * (1 - v), 5, x1 > x0};
}
/* She goes back to her cauldron: for how long already, below 0 not yet. On the card of a soldier she stays until it turns into the reel. */
static float wb_down(const RushFrame *f, uint64_t now) {
    if (!f->taken) return -1;
    if (f->offer[f->stand.sold - 1].kind != RG_UNIT) return (float)(int64_t)(now - f->taken_at);
    return f->reel ? (float)(int64_t)(now - f->reel_at) + CT_EDGE + 160 : -1;
}
/* top: the upper edge of every card just now, x: its middle. */
static WbSeat wb_seat(const RushFrame *f, uint64_t now, const float x[SD_CARDS], const float top[SD_CARDS]) {
    const RushStand *s = &f->stand;
    const float t = (float)(int64_t)(now - s->at), pot_x = SD_POT_X, pot_y = SD_POT_Y - 58;
    const unsigned k = s->sold ? s->sold - 1 : s->over;
    WbSeat at = {pot_x, pot_y, 0, 0, wb_legs(t), 0};
    if (t < SD_JUMP || s->none) return at;
    if (sd_sinks(s)) {                                                                        /* back to her cauldron while the cards go */
        const float v = (float)(int64_t)(now - s->out) / SD_SINK;
        return v >= 1 ? at : wb_hop(x[k], SD_Y - 12 - (CH_H / 2.f - 6) * sd_size() * 1.05f, pot_x, pot_y, v, 70);
    }
    if (t < SD_JUMP + SD_JUMPS) return wb_hop(pot_x, pot_y, x[k], top[k], (t - SD_JUMP) / SD_JUMPS, 130);
    if (s->sold) {
        const float since = (float)(int64_t)(now - s->sold_at);
        if (since >= CS_READY && !f->choice) return at;                                       /* the roll, or all is over */
        const float down = wb_down(f, now);
        if (down >= 0) return down >= 520 ? at : wb_hop(960, f->offer[k].kind == RG_UNIT ? 548 - CH_H / 2.f : top[k], pot_x, pot_y, down / 520, 70);
        at.x = x[k]; at.y = top[k];
        if (since >= SP_LEAP && since < SP_LANDS) { const float v = (since - SP_LEAP) / (SP_LANDS - SP_LEAP); at.y -= 58 * 4 * v * (1 - v); at.spin = .16f * sinf(v * 12.566f); at.pose = 5; at.air = 4 * v * (1 - v); at.right = v > .3f && v < .7f; }          /* she turns around with the card */
        return at;
    }
    if (s->hop_at && now - s->hop_at < SD_HOP && s->from != k) return wb_hop(x[s->from], top[s->from], x[k], top[k], (float)(now - s->hop_at) / SD_HOP, 64);
    at.x = x[k]; at.y = top[k];
    at.right = k == 0;                                                                        /* she looks towards the middle */
    if (s->asked) { const float v = ch_part((int64_t)(now - s->asked_at), 0, 260); at.y -= 26 * 4 * v * (1 - v); if (v < 1) at.pose = 1; }
    return at;
}
static void wb_witch(ChPen *p, const RushStand *s, const WbSeat *at, float t, float light) {
    const float way = at->right ? -1.f : 1.f, y = at->y;
    const uint32_t white = ha_white();
    ha_crisp(p, 1);
    p->dim = light;
    if (s->other) {
        const unsigned frame = (unsigned)(t / 130) & 7;
        ha_pic(p, HA_PUMPKIN, (float)(frame + (at->right ? 1 : 0)) / 8, 0, way / 8, 1, at->x, y - 60, 128, 256, at->spin, 0, white, light);
    } else {
        const unsigned c = at->pose % 5, r = at->pose / 5;
        ha_pic(p, HA_WITCH, (float)(c + (at->right ? 1u : 0u)) * 96 / 512, (float)r / 2, way * 96 / 512, .5f, at->x - 20 * way, y - 64, 192, 256, at->spin, 0, white, light);
    }
    p->dim = 1;
    ha_crisp(p, 0);
    if (s->other || at->air > .2f) return;
    /* the tip of her wand */
    const float x = at->x + way * (6 - 58) * 2, top = y + (49 - 96) * 2, beat = .5f + .5f * sinf(t / 260);
    ch_blend(p, 1);
    ha_put(p, ca_flash, x, top, 60 + 20 * beat, 60 + 20 * beat, 0, 0, wb.glow, .7f * light);
    ha_put(p, ca_glint, x, top, 26 + 12 * beat, 26 + 12 * beat, t / 900, 0, white, .9f * light);
    ch_blend(p, 0);
}
/* A covered card. dark: 0 to 1. */
static void wb_card(ChPen *p, const RushStand *s, int k, float t, float lift, float asked, float pay) {
    const uint32_t white = ha_white(), ink = wb_ink[k];
    const int poor = s->poor >> k & 1;
    const float py = WB_PLATE_Y + WB_PLATE_H / 2.f - CH_H / 2.f, beat = asked * (.5f + .5f * sinf(t / 95)), whole = p->dim;
    ha_put(p, ca_front(k), 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1);
    ch_blend(p, 1);
    ch_clip(p, WB_ARCH_X - CH_W / 2.f, WB_ARCH_Y - CH_H / 2.f + 26, WB_ARCH_X + WB_ARCH_W - CH_W / 2.f, WB_PLATE_Y - CH_H / 2.f - 6);
    ha_put(p, ca_flash, 0, -60, 620, 620, 0, 0, ink, .07f + .10f * lift + .04f * sinf(t / 620 + (float)k));
    ha_sparks(p, 7 + 5 * (unsigned)k, 60 + (unsigned)k, t * .8f, 0, -40, WB_ARCH_W - 30, WB_ARCH_H - 30, ink, .5f + .45f * lift, 12);
    ch_free(p);
    const float run = fmodf(t + 1300.f * (float)k, 4400.f) / 1000.f;
    if (run < 1 && (lift > .5f || k == 2)) { ch_clip(p, 6 - CH_W / 2.f, 6 - CH_H / 2.f, CH_W / 2.f - 6, CH_H / 2.f - 6); ha_put(p, ca_shine, -430 + 860 * run, 0, 110, 1100, .42f, 0, white, .3f); ch_free(p); }
    ch_blend(p, 0);
    /* the price, a little above the card */
    const float up = 10 + 14 * lift, coin = 60 * (1 + .10f * beat), spin = asked > .01f ? cosf(t / 170) : 1;
    p->dim = whole * (poor ? .8f : 1);
    ha_put(p, wb_coin, -98, py, coin * (.2f + .8f * fabsf(spin)), coin, 0, up, white, 1 - pay);
    ha_put(p, wb_price((unsigned)k), 32, py, 300 * (1 + .04f * beat), 80 * (1 + .04f * beat), 0, up, poor ? RC_RGB(255, 92, 72) : RC_RGB(255, 222, 142), 1 - pay);
    p->dim = whole;
}
/* The war funds in the corner. */
static void wb_purse(ChPen *p, const RushStand *s, int64_t since, float light) {
    const uint32_t white = ha_white(), gold = RC_RGB(255, 222, 142);
    const float busy = s->sold ? ch_part(since, SP_COINS, 200) * (1 - ch_part(since, SP_PAID, 200)) : 0;
    wchar_t n[16];
    float x = SD_PURSE_X + 40;
    ha_put(p, ca_flash, 250, SD_PURSE_Y - 14, 760, 250, 0, 0, 0, .75f * light);
    ha_put(p, wb_funds, SD_PURSE_X + 40 + 194, SD_PURSE_Y - 48, 400, 64, 0, 0, white, light);
    ha_put(p, wb_coin, SD_PURSE_X, SD_PURSE_Y - 8, 62 * (1 + .12f * busy * fabsf(sinf((float)since / 60))), 62, 0, 0, white, light);
    rc_number(n, 16, sd_funds(s, since));
    for (const wchar_t *q = n; *q; ++q) { const unsigned d = *q == L',' ? 10 : (unsigned)(*q - L'0'); ha_put(p, wb_digit(d), x + 22 - 5, SD_PURSE_Y + 2, 44, 64, 0, 0, gold, light); x += (float)wb_wide[d]; }
    ha_put(p, wb_goth, x + 10 + 100 - 6, SD_PURSE_Y + 5, 200, 64, 0, 0, gold, light);
}
/* Coins from the purse into the pot. */
static void wb_coins(ChPen *p, int64_t since, uint32_t ink) {
    enum { FLY = 620, NEXT = (SP_PAID - SP_COINS - FLY) / (SP_ALL - 1) };
    for (int i = 0; i < SP_ALL; ++i) {
        const float a = rr_noise((unsigned)i * 7 + 3), b = rr_noise((unsigned)i * 7 + 4), v = (float)(since - SP_COINS - i * NEXT) / FLY;
        if (v <= 0 || v >= 1.35f) continue;
        if (v >= 1) {                                                                         /* it splashes */
            const float w = (v - 1) / .35f;
            ch_blend(p, 1);
            ha_put(p, ca_glint, SD_POT_X + (a - .5f) * 150 * w, wb_mouth - 90 * w + 70 * w * w, 40 * (1 - w), 40 * (1 - w), 0, 0, i & 1 ? ink : RC_RGB(255, 230, 160), 1 - w);
            ch_blend(p, 0);
            continue;
        }
        const float x = SD_PURSE_X + (SD_POT_X - SD_PURSE_X) * v, y = SD_PURSE_Y + (wb_mouth - SD_PURSE_Y) * v - (300 + 150 * b) * 4 * v * (1 - v), size = 46 * (.75f + .35f * a), turn = cosf((float)since / 55 + 9 * a);
        ha_put(p, wb_coin, x, y, size * (.18f + .82f * fabsf(turn)), size, .3f * sinf(v * 5 + a * 6), 0, ha_white(), min(v * 8, 1.f));
    }
}
/* What she says, beside her. */
static void wb_words(ChPen *p, const RushFrame *f, uint64_t now, const WbSeat *at, float step, float light) {
    const RushStand *s = &f->stand;
    enum { WIDE = 1536, LONG = 7000 };
    if (!s->say[0] || !s->said_at) return;
    if (!wb.line || wcsncmp(wb.said, s->say, 127)) {
        uint32_t *line = calloc((size_t)WIDE * RC_LINE_H, 4);
        RcCanvas c;
        RR_RELEASE(wb.line);
        if (line && rc_open(&c, line, WIDE, RC_LINE_H)) {
            wb.wide = rc_text(&c, RF_INFO, 8, 44, s->say, RC_RGB(250, 238, 226), RC_GLOW);
            rc_close(&c);
            wb.line = rr_texture(line, WIDE, RC_LINE_H);
        }
        free(line);
        wcsncpy(wb.said, s->say, 127);
        wb.said[127] = 0;
        wb.side = 0;
    }
    if (!wb.line) return;
    const float w = (float)wb.wide + 16, y = max(at->y - 178.f, 62.f);
    const int64_t age = (int64_t)(now - s->said_at);
    const int left = at->x + 120 + w > RC_W - 40;
    const float to = left ? at->x - 130 - w : at->x + 112, a = light * ch_part(age, 0, 140) * (1 - ch_part(age, LONG, 500)), shown = ch_part(age, 40, 60 + 24 * (int)wcslen(s->say));
    wb.side = wb.side ? wb.side + (to - wb.side) * step : to;
    if (a <= .004f) return;
    const float x = wb.side < 20 ? 20 : wb.side;
    ha_put(p, ca_flash, x + w / 2, y, w * 1.5f, 170, 0, 0, RC_RGB(14, 8, 18), .85f * a);
    ha_put(p, ca_flash, x + w / 2, y, w * 1.2f, 110, 0, 0, RC_RGB(14, 8, 18), .7f * a);
    ch_clip(p, x - 4, 0, x + 6 + shown * w, 1080);
    ha_view(p, wb.line, 0, 0, 1, 1, x + WIDE / 2, y, WIDE, RC_LINE_H, 0, 0, ha_white(), a);
    ch_free(p);
}
/* Stars of the game's own workshop around the card. */
static void wb_stars(ChPen *p, float x, float y, float age) {
    static const struct { float x, y; short from; } at[] = {{-300, -210, 0}, {290, -150, 90}, {-270, 160, 220}, {310, 190, 150}, {-110, -390, 300}, {150, 330, 60}, {250, -340, 380}, {-330, -20, 430}};
    ha_crisp(p, 1);
    for (unsigned i = 0; i < sizeof at / sizeof *at; ++i) {
        const int frame = (int)((age - at[i].from) / 52);
        if (age < at[i].from || frame >= 22) continue;
        ha_pic(p, HA_STARS, (float)(frame % 5) * 96 / 512, (float)(frame / 5) * 96 / 512, 96.f / 512, 96.f / 512, x + at[i].x, y + at[i].y, 192, 192, 0, 0, ha_white(), 1);
    }
    ha_crisp(p, 0);
}
static void wb_draw(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t ms, uint64_t now, int card) {
    const RushStand *s = &f->stand;
    if (!s->open) return;
    const int64_t t = (int64_t)(now - s->at), since = s->sold ? (int64_t)(now - s->sold_at) : -1, taken = f->taken ? (int64_t)(now - f->taken_at) : -1;
    const float whole = (float)f->fade / 255.f * sd_whole(s, now), light = .7f + .3f * ro_ease(ch_part(t, 60, SD_RISE - 120));       /* never quite dark, or it would blink */
    const int64_t going = sd_sinks(s) ? (int64_t)(now - s->out) : -1;
    const float step = wb.last && now > wb.last && now - wb.last < 200 ? (float)(now - wb.last) : 16, near_ = 1 - expf(-step / 70);
    const uint32_t white = ha_white();
    wb.last = now;
    if (t < 60) memset(wb.lift, 0, sizeof wb.lift);
    ha.lent = wb.art;
    ChPen pen = ha_begin(dc, whole);
    ChPen *p = &pen;
    if (!wb.art) { ha.lent = NULL; return; }
    ch_ready(f, now);                                                                         /* what lies under the covers is painted while it is still dark */
    ha.bound = NULL;
    const int mine = s->sold ? (int)s->sold - 1 : (int)s->over;
    wb.glow = wb.glow ? wb_mix(wb.glow, wb_ink[mine], near_ * .6f) : wb_ink[mine];
    const uint32_t glow = wb.glow, ink = wb_ink[mine];
    if (whole >= 1) ha_put(p, ca_white, 960, 540, RC_W, RC_H, 0, 0, RC_RGB(5, 3, 8), 1);      /* her room covers everything by itself. Black below it while it comes or goes would sink both screens into the dark */
    wb_room(p, (float)t, light, glow);
    const int back = (s->sold && (wb_down(f, now) >= 420 || (since >= CS_READY && !f->choice))) || going >= SD_SINK - 40, lid = t < SD_LID || back || s->none;
    const float boil = s->sold ? ch_part(since, SP_GATHER - 100, 300) * .35f + ro_ease(ch_part(since, SP_BOIL, CS_TURN - SP_BOIL)) * .65f - ro_ease(ch_part(since, CS_TURN + 200, 700)) * 1.f : s->none ? 0 : going >= 0 ? ch_part(going, 200, 120) * (1 - ch_part(going, SD_SINK - 60, 160)) * .6f : t < SD_LID ? ch_part(t, SD_LID - 420, 420) * .6f : (1 - ch_part(t, sd_fly_at(2) + 200, 500)) * .5f;
    const int ready = !s->sold && !s->out && !s->none && t >= SD_READY;
    /* behind the chosen card */
    float x[SD_CARDS], y[SD_CARDS], size[SD_CARDS], roll[SD_CARDS], top[SD_CARDS], shown[SD_CARDS];
    const float edge = f->choice ? ch_edge(f, now) : 0, leave = f->taken && f->offer[mine].kind != RG_UNIT ? ro_ease(ch_part(taken, 0, CT_LEAVE)) : 0;
    const float gather = s->sold ? ro_ease(ch_part(since, 60, SP_GATHER)) : 0, shiver = s->sold ? ch_part(since, SP_BOIL, CS_TURN - SP_BOIL) * (1 - ch_part(since, CS_TURN, 200)) : 0;
    for (int k = 0; k < SD_CARDS; ++k) {
        const float a = ch_part((int64_t)(now - s->asked_at), 0, 240);
        const float to = (ready && k == mine) || (s->sold && k == mine) ? 1 : 0, asked = s->asked == (unsigned)k + 1 ? wb_spring(a) : 0;
        float yaw = 0, pitch = 0;
        if (ready && k == mine) {
            if (f->mouse) { yaw = (float)(f->pointer_x - sd_x(k)) / (CH_W / 2.f) * .15f; pitch = (float)(f->pointer_y - SD_Y) / (CH_H / 2.f) * .09f; }
            else { yaw = .075f * sinf((float)t / 900.f); pitch = .04f * sinf((float)t / 1300.f); }
            if (yaw > .19f || yaw < -.19f || pitch > .12f || pitch < -.12f) yaw = pitch = 0;
        }
        wb.lift[k] += (to - wb.lift[k]) * near_; wb.yaw[k] += (yaw - wb.yaw[k]) * near_; wb.pitch[k] += (pitch - wb.pitch[k]) * near_;
        const float form = sd_formed(t, k), bob = 5 * sinf((float)t / 1150 + 2.1f * (float)k) * (1 - gather);
        x[k] = (float)sd_x(k); y[k] = SD_Y + bob - 12 * wb.lift[k];
        size[k] = sd_size() * (.25f + .75f * wb_spring(form)) * (1 + .05f * wb.lift[k] + .03f * asked);
        roll[k] = .018f * (float)(k - 1) * (1 - wb.lift[k]) + (1 - form) * .5f * (float)(k - 1);
        shown[k] = sd_there(s, k) ? min(form * 3, 1.f) : 0;
        if (s->sold && k == mine) {
            const float hx = SD_PURSE_X, hy = SD_PURSE_Y - 40;
            x[k] += (960 - x[k]) * gather; y[k] += (548 - y[k]) * gather;
            size[k] += (1 - size[k]) * gather;
            roll[k] = roll[k] * (1 - gather) + .02f * shiver * shiver * sinf((float)since / 23.f);
            size[k] *= 1 + .035f * shiver * shiver + .08f * sinf(ch_part(since, CS_TURN, CH_TURN) * 3.14159f);
            y[k] += (RO_SLOT_Y + RO_SLOT_H / 2 - y[k]) * ro_ease(edge); size[k] *= 1 + .13f * sinf(edge * 3.14159f) + ((float)RO_SLOT_H / CH_H - 1) * edge * edge;
            x[k] += (hx - x[k]) * leave; y[k] += (hy - y[k]) * leave - 210 * leave * (1 - leave); size[k] *= 1 - .9f * leave; roll[k] -= .5f * leave;
            shown[k] = f->choice && card ? 1 - ch_part(taken, CT_LEAVE - 130, 130) * (leave > 0) : since < CS_READY ? 1 : 0;
        } else if (s->sold || going >= 0) {                                                   /* back into the pot, the farther one a little later */
            const float v = s->sold ? ch_part(since, 40 + 110 * abs(k - 1), SP_GATHER - 40) : ch_part(going, 45 * abs(k - 1), SD_SINK - 90), w = v * v * (3 - 2 * v);
            x[k] += (SD_POT_X - x[k]) * w; y[k] += (wb_mouth + 10 - y[k]) * w - 260 * 4 * w * (1 - w); size[k] *= 1 - .9f * w; roll[k] += (k < mine ? 5.5f : -5.5f) * w;
            shown[k] *= v < .96f;
        }
        top[k] = y[k] - (CH_H / 2.f - 6) * size[k];
    }
    if (shown[mine] > 0 && t >= sd_fly_at(mine) + SD_FLY) {
        const float in = sd_formed(t, mine) * (1 - leave) * (1 - edge), up = wb.lift[mine];
        ch_blend(p, 1);
        ha_put(p, ca_rays, x[mine], y[mine], 1050, 1050, (float)t / 4200, 0, ink, (.20f + .22f * up + .3f * shiver) * in);
        ha_put(p, ca_rays, x[mine], y[mine], 860, 860, -(float)t / 3300, 0, white, (.05f + .06f * up + .2f * shiver) * in);
        cg_runes(p, x[mine], y[mine], 800 + 50 * up + 40 * shiver, -(float)t / 9000, ink, (.25f + .5f * up) * in);
        ha_put(p, ca_flash, x[mine], y[mine], 980, 1120, 0, 0, ink, (.22f + .16f * up + .3f * shiver) * in);
        ch_blend(p, 0);
    }
    wb_pot(p, (float)t, light, max(boil, 0.f), glow, lid);
    /* Three lights leave the pot and become cards. */
    for (int k = 0; k < SD_CARDS && !s->sold; ++k) {
        const float v = ch_part(t, sd_fly_at(k), SD_FLY), form = sd_formed(t, k);
        if (!sd_there(s, k) || v <= 0 || form >= 1) continue;
        ch_blend(p, 1);
        for (int i = 0; i < 12 && v < 1; ++i) {
            const float w = v - .022f * (float)i, e = ro_ease(w);
            if (w <= 0) break;
            const float lx = SD_POT_X + ((float)sd_x(k) - SD_POT_X) * e, ly = wb_mouth + (SD_Y - wb_mouth) * e - 190 * 4 * w * (1 - w), r = 150 * (1 - .07f * (float)i);
            ha_put(p, ca_flash, lx, ly, r, r, 0, 0, wb_ink[k], .75f * (1 - .08f * (float)i));
            if (!i) ha_put(p, ca_glint, lx, ly, 84, 84, (float)t / 160, 0, white, 1);
        }
        if (v >= 1) {
            ha_put(p, ca_flash, (float)sd_x(k), SD_Y, 500 + 900 * form, 600 + 900 * form, 0, 0, wb_ink[k], (1 - form) * (1 - form) * 1.2f);
            ha_put(p, ca_ring, (float)sd_x(k), SD_Y, 200 + 900 * wb_slow(form), 200 + 900 * wb_slow(form), 0, 0, white, (1 - form) * .8f);
        }
        ch_blend(p, 0);
    }
    /* a pillar of light from the pot, before the card turns */
    if (s->sold && boil > .3f && !f->taken) {
        const float v = (boil - .3f) / .7f, h = wb_mouth - 120;
        ch_blend(p, 1);
        ha_put(p, ca_shine, SD_POT_X, wb_mouth - h / 2 + 16, 190 * v + 50, h, 0, 0, ink, .55f * v);
        ha_put(p, ca_shine, SD_POT_X, wb_mouth - h / 2 + 16, 80 * v + 12, h, 0, 0, white, .4f * v);
        ch_blend(p, 0);
    }
    for (int n = 0; n < SD_CARDS; ++n) {
        const int k = (mine + 1 + n) % SD_CARDS, hot = k == mine;
        if (shown[k] <= 0 || size[k] <= .01f) continue;
        const float all = pen.all, flip = s->sold && hot ? ch_part(since, CS_TURN, CH_TURN) : 0, lift = wb.lift[k], faced = (float)(since - CS_TURN - CH_TURN / 2);
        pen.all *= shown[k];
        ch_card(p, x[k], y[k], size[k], 0, 0, roll[k]);
        ha_shadow(p, CH_W, CH_H, .75f);
        ch_blend(p, 1);
        ha_put(p, ca_glow, 0, 0, ca_glow.w, ca_glow.h, 0, 0, s->asked == (unsigned)k + 1 ? RC_RGB(255, 236, 170) : wb_ink[k], lift * (.8f + .2f * sinf((float)t / (s->asked ? 110.f : 300.f))) * (s->sold ? 1 - ch_part(since, CS_TURN - 140, 140) + ch_part(since, CS_TURN + CH_TURN, 240) : 1));
        if (hot && s->sold && faced > 0 && faced < 760) { const float v = faced / 760; ha_put(p, ca_flash, 0, 0, 760 + 700 * v, 900 + 700 * v, 0, 0, ink, (1 - v) * (1 - v)); }
        ch_blend(p, 0);
        pen.dim = (s->sold ? 1 : 1 - .40f * (ready ? 1 - lift : 0)) * (.5f + .5f * fabsf(cosf(flip * 3.14159f))) * (s->poor >> k & 1 ? .82f : 1);
        if (flip < .5f) { ch_card(p, x[k], y[k], size[k], flip * 3.14159f + wb.yaw[k], wb.pitch[k], roll[k]); wb_card(p, s, k, (float)t, lift, s->asked == (unsigned)k + 1, s->sold && hot ? ch_part(since, SP_COINS, 240) : 0); }
        else {
            ch_card(p, x[k], y[k], size[k], (flip - 1) * 3.14159f + wb.yaw[k] * (1 - edge) + edge * edge * 1.5708f, 0, roll[k]);
            ha_use(p, ch.art);
            ch_face(p, f, k, faced, lift, f->taken ? taken : -1);
        }
        pen.dim = 1;
        pen.all = all;
    }
    ch_flat(p);
    if (s->sold) wb_coins(p, since, ink);
    if (s->sold && f->choice) {
        /* It turned: a flash, a ring, stars. */
        const float age = (float)(since - CS_TURN - CH_TURN / 2);
        if (age > 0 && age < 1700 && !f->taken) {
            ch_blend(p, 1);
            if (age < 560) { const float v = age / 560, r = 260 + 900 * v * (2 - v); ha_put(p, ca_flash, x[mine], y[mine], 700 + 1100 * v, 700 + 1100 * v, 0, 0, ink, (1 - v) * (1 - v)); ha_put(p, ca_ring, x[mine], y[mine], 2 * r, 2 * r, 0, 0, white, (1 - v) * .8f); }
            for (unsigned i = 0; i < 40; ++i) {
                const float a = rr_noise(i * 3 + 1), b = rr_noise(i * 3 + 2), c = rr_noise(i * 3 + 3), v = age / (560 + 560 * c);
                if (v >= 1) continue;
                const float out = 230 + (260 + 460 * b) * v * (2 - v), r = (i % 3 ? 26 + 30 * c : 54 + 36 * c) * (1 - v * .6f);
                ha_put(p, ca_glint, x[mine] + cosf(a * 6.2832f) * out, y[mine] + sinf(a * 6.2832f) * out * .95f + 190 * v * v, r, r, 0, 0, i & 1 ? ink : white, 1 - v * v);
            }
            ch_blend(p, 0);
            wb_stars(p, x[mine], y[mine], age);
        }
        if (edge > 0) {
            ch_blend(p, 1);
            ha_put(p, ca_flash, 960, RO_SLOT_Y + RO_SLOT_H / 2, 420 + 620 * edge, 520 + 620 * edge, 0, 0, white, edge * edge * edge * .9f);
            ha_put(p, ca_flash, 960, RO_SLOT_Y + RO_SLOT_H / 2, 900 + 700 * edge, 900 + 700 * edge, 0, 0, ink, edge * edge * (1 - edge * edge * edge) * 1.5f);
            ch_blend(p, 0);
        }
        if (leave > 0) {
            const float v = ch_part(taken, CT_LEAVE - 200, 200);
            ch_blend(p, 1);
            ha_put(p, ca_flash, SD_PURSE_X, SD_PURSE_Y - 40, 260 * v, 260 * v, 0, 0, ink, 1 - .5f * v);
            ha_put(p, ca_ring, SD_PURSE_X, SD_PURSE_Y - 40, 300 * v, 300 * v, 0, 0, white, 1 - v);
            ch_blend(p, 0);
        }
    }
    /* the lid flies off to the left and falls */
    if (!s->none && t >= SD_LID && t < SD_LID + 1100) {
        static const uint8_t way[] = {1, 2, 3, 4, 3, 2, 1, 0};
        const float v = (float)(t - SD_LID) / 1100;
        ha_crisp(p, 1);
        wb_lid(p, way[(unsigned)(v * 15) % 8], SD_POT_X - 640 * v, SD_POT_Y - 50 - 760 * v + 1000 * v * v, -v * 5, light);
        ha_crisp(p, 0);
    }
    const WbSeat at = wb_seat(f, now, x, top);
    wb_purse(p, s, since, light);
    const float once = light * ch_part(t, s->none ? SD_NOTHING : SD_READY, 400) * (s->sold ? 1 - ch_part(since, 0, 200) : 1);
    ha_put(p, ca_flash, SD_POT_X, 1062, 620, 84, 0, 0, 0, .8f * once);
    ha_put(p, wb_once, SD_POT_X, 1062, 900 * .84f, 64 * .84f, 0, 0, white, .9f * once);
    wb_witch(p, s, &at, (float)t, light);
    /* little sparks where she lands */
    if (s->hop_at && !s->sold) {
        const float v = (float)(int64_t)(now - s->hop_at - SD_HOP) / 420;
        ch_blend(p, 1);
        for (unsigned i = 0; i < 12 && v > 0 && v < 1; ++i) { const float a = rr_noise(i * 5 + 2), b = rr_noise(i * 5 + 4); ha_put(p, ca_glint, x[mine] + (a - .5f) * 260 * (1 + v), top[mine] - 60 * b * v + 40 * v * v, 28 * (1 - v), 28 * (1 - v), 0, 0, i & 1 ? ink : white, 1 - v); }
        ch_blend(p, 0);
    }
    wb_words(p, f, now, &at, near_, 1);
    if (sd_leaves(s, t)) {
        const float a = ch_part(t, SD_RISE, 260);
        const int hot = f->mouse && px_hit(0, f->pointer_x, f->pointer_y);
        ha_put(p, ca_flash, PX_HALL_X, PX_HALL_Y + 2, 130, 130, 0, 0, 0, .7f * a);
        if (hot) { ch_blend(p, 1); ha_put(p, ca_flash, PX_HALL_X, PX_HALL_Y, 170, 170, 0, 0, RC_RGB(255, 206, 110), .8f + .2f * sinf((float)(now % 100000) / 260.f)); ch_blend(p, 0); }
        ha_put(p, wb_exit, PX_HALL_X, PX_HALL_Y, 64, 64, 0, 0, white, a);
        ha_put(p, wb_plate, PX_HALL_X - 44 - 124, PX_HALL_Y, 248, 52, 0, 0, white, a);
    }
    if (f->mouse && !f->reel) ha_put(p, wb_hand, (float)f->pointer_x + 19, (float)f->pointer_y + 19, 48, 48, 0, 0, white, 1);
    else if (ready) { const unsigned wave = (unsigned)(ms / 33) % 32; ha_put(p, wb_wing, (float)sd_x(mine) - CH_W * .4375f - 74 + 44 + (float)((wave < 16 ? wave : 32 - wave) / 2), SD_Y + 40, 88, 55, 0, 0, white, 1); }
    ha.lent = NULL;
}
#endif
