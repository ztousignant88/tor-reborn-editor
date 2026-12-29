/* Draws the choice of a reward over the dimmed main screen. The three cards are
 * painted once into one large picture; the graphics card then deals, turns,
 * tilts and lights them. Everything on them is the game's own. Included by
 * rush_render.h. */
#ifndef RUSH_CHOICE_H
#define RUSH_CHOICE_H
#include "rush_pic.h"
#include "rush_deal.h"

enum { CA_SIDE = 2048, CA_ROOM = 26, CA_WIDE = CH_W + 2 * CA_ROOM, CA_TALL = CH_H + 2 * CA_ROOM, CA_CELL = 256, CA_THING = 192,
       CW_X = 14, CW_Y = 50, CW_W = CH_W - 28, CW_H = 288, CW_MORE = 316, CW_TALL = 440 };               /* the window on a card; for one single thing; for a new unit */
static const RaPart ca_back = {3 * CA_WIDE, 0, CA_WIDE, CA_TALL}, ca_glow = {0, 700, CA_WIDE, CA_TALL}, ca_rays = {564, 700, 512, 512}, ca_flash = {564, 1216, 256, 256},
    ca_ring = {824, 1216, 128, 128}, ca_shine = {956, 1220, 64, 64}, ca_white = {1940, 10, 8, 8}, ca_glint = {1940, 40, 32, 32}, ca_spark = {1940, 80, 66, 41}, ca_head = {0, 1880, 1024, 100},
    ca_goth = {1520, 1880, 200, 64};
static inline RaPart ca_front(int k) { return (RaPart){(short)(k * CA_WIDE), 0, CA_WIDE, CA_TALL}; }
static inline RaPart ca_shade(unsigned i) { return (RaPart){(short)(1080 + i % 3 * CA_CELL), (short)(700 + i / 3 * CA_CELL), CA_CELL, CA_CELL}; }
static inline RaPart ca_thing(unsigned i) { return (RaPart){(short)(i % 10 * 200), (short)(1476 + i / 10 * 200), CA_THING, CA_THING}; }
static inline RaPart ca_digit(unsigned i) { return (RaPart){(short)(1030 + i * 44), 1880, 44, 64}; }
static struct { short digit[11], goth; } ca_wide;
static inline int cw_h(const RushOffer *o) { return o->kind == RG_UNIT ? CW_TALL : o->kind == RG_GEAR || o->kind == RG_SPELL ? CW_MORE : CW_H; }
/* How rare a unit is; 0: a card from before there were tiers. The user's words for all four. The fifth tier is on no card: it only comes out of a roll (rush_compose_roll). */
static const wchar_t *const ch_rare[5] = {L"Unit", L"Unit", L"Uncommon Unit", L"Rare Unit", L"Legendary Unit"};
/* The colour of a tier; places in the shop and in the army have colours of their own. */
static uint32_t ch_colour(const RushOffer *o) {
    static const uint32_t rare[5] = {RC_RGB(255, 120, 96), RC_RGB(196, 196, 204), RC_RGB(96, 214, 120), RC_RGB(84, 160, 255), RC_RGB(255, 190, 64)};
    static const uint32_t tier[4] = {RC_RGB(200, 200, 200), RC_RGB(84, 160, 255), RC_RGB(178, 96, 255), RC_RGB(255, 190, 64)};
    if (o->shine) return rare[o->shine < 4 ? o->shine + 1 : 0];
    return o->kind == RG_SHOP ? RC_RGB(70, 210, 160) : o->kind == RG_UNIT ? rare[o->tier < 5 ? o->tier : 0] : tier[o->tier & 3];
}
static int ca_view(RiPic *out, const char *name) {
    const RushImage *im = rc_image(name);
    if (!im || im->bytes != 4 || (uint64_t)im->at + (uint64_t)im->w * im->h * 4u > rush_data.n_pixels) return 0;
    *out = (RiPic){im->w, im->h, (uint32_t *)(rush_data.pixels + im->at)};
    return 1;
}
static void ca_copy(RiPic *to, RaPart at, const char *name) {
    RiPic p;
    if (ca_view(&p, name) && p.w <= at.w && p.h <= at.h) ri_put(to, &p, at.x + (at.w - p.w) / 2, at.y + (at.h - p.h) / 2);
}
static void ca_sized(RiPic *to, const RiPic *from, int x, int y, int w, int h) { RiPic p = ri_size(from, w, h); ri_over(to, &p, x, y); ri_free(&p); }
/* An item on its plate, or an arcana, which has none; a multiple of its own 64 dots, or shrunk to `side`. */
static RiPic ca_item(const RushThing *t, int side) {
    char name[12];
    uint32_t icon[64 * 64];
    RiPic plate, out = ri_new(side, side);
    snprintf(name, sizeof name, "ch_pl%u", t->plate < 7 ? t->plate : 0u);
    const int bare = t->plate == RUSH_ARCANA;
    const int there = rush_item(t->icon, t->tone, icon);
    if (side >= 64 && side % 64 == 0) {
        if (!bare && ca_view(&plate, name)) ca_sized(&out, &plate, 0, 0, side, side);
        for (int y = 0; y < side && there && out.p; ++y) for (int x = 0; x < side; ++x) out.p[y * side + x] = ri_mix(out.p[y * side + x], icon[y * 64 / side * 64 + x * 64 / side]);
    } else {
        RiPic both = ri_new(64, 64), one = {64, 64, icon};
        if (!bare && ca_view(&plate, name)) ri_over(&both, &plate, 0, 0);
        if (there) ri_over(&both, &one, 0, 0);
        ca_sized(&out, &both, 0, 0, side, side);
        ri_free(&both);
    }
    return out;
}
static void ca_small(RiPic *to, const RushThing *t, int side, int x, int y) { RiPic p = ca_item(t, side); ri_over(to, &p, x, y); ri_free(&p); }
static void ca_body(RiPic *to, const RushBody *b, int centre, int foot) {
    if (!b) return;
    const RushPose *s = b->pose;
    for (int j = 0; j < s->h; ++j)
        for (int i = 0; i < s->w; ++i) {
            const int x = centre - s->w / 2 + i, y = foot - s->h + j;
            const uint32_t c = b->colour[s->px[j * s->w + i]];
            if (c >> 24 && x >= 0 && x < to->w && y >= 0 && y < to->h) to->p[(size_t)y * to->w + x] = ri_mix(to->p[(size_t)y * to->w + x], c);
        }
}
static unsigned ca_fit(RcCanvas *c, const wchar_t *s, int room) {
    static const uint8_t font[] = {RF_NAME, RF_PLACE, RF_BODY, RF_SMALL, RF_TINY};
    unsigned i = 0;
    while (i + 1 < sizeof font && !rc_fits(c, font[i], s, room)) ++i;
    return font[i];
}
/* Like rc_wrap, every line in the middle. Returns the baseline after the last. */
static int ca_centre(RcCanvas *c, unsigned font, int x, int y, int width, int step, unsigned lines, const wchar_t *s, uint32_t ink) {
    while (*s && lines--) {
        int fit = 0;
        for (int i = 1;; ++i)
            if (!s[i] || s[i] == L' ') {
                if (fit && rc_width(c, font, s, i) > width) break;
                fit = i;
                if (!s[i]) break;
            }
        rc_text_n(c, font, x, y, s, fit, ink, RC_CENTRE);
        y += step;
        s += fit;
        while (*s == L' ') ++s;
    }
    return y;
}
static void ca_box(RiPic *to, int x, int y, int w, int h, int r, uint32_t ink) {
    RiMask m = rm_rounded(w, h, r);
    ri_ink(to, &m, x, y, ink, ink >> 24);
    free(m.a);
}
static void ca_line(RiPic *to, int x, int y, int w) {                                                          /* a fine rule that fades at both ends */
    for (int i = 0; i < w; ++i) { const float v = 1 - fabsf((float)i / (float)w - .5f) * 2; ri_box(to, x + i, y, 1, 2, RI_INK(150, 120, 84, lrintf(190 * v))); }
}
/* The window: a piece of the title screen's tapestry in the colour of the tier. */
static void ca_window(RiPic *to, int ox, int oy, const RushOffer *o) {
    const int tall = cw_h(o);
    static const short from[RG_KINDS][2] = {{0, 0}, {60, 190}, {300, 40}, {520, 150}, {20, 20}, {500, 20}, {260, 90}, {60, 190}, {300, 40}, {520, 150}, {20, 20}};
    const uint32_t ink = ch_colour(o);
    RiPic cloth = {0}, sent = {0};
    char name[12];
    ca_view(&cloth, "ch_cloth");
    snprintf(name, sizeof name, "ch_el%u", o->element);
    const int god = o->kind == RG_SPELL && ca_view(&sent, name);
    RiMask in = rm_rounded(CW_W, tall, 8);
    for (int y = 0; y < tall && in.a; ++y)
        for (int x = 0; x < CW_W; ++x) {
            const float dx = ((float)x + .5f) / CW_W * 2 - 1, dy = ((float)y + .5f) / (float)tall * 2 - 1, r = dx * dx + dy * dy, fall = 1 - .42f * r, core = .42f * expf(-2.4f * r);
            const uint32_t c = cloth.p ? cloth.p[(size_t)(from[o->kind][1] + y) * cloth.w + from[o->kind][0] + x] : 0;
            const float light = (.299f * (float)(c & 255) + .587f * (float)(c >> 8 & 255) + .114f * (float)(c >> 16 & 255)) / 255;
            uint32_t v = 0;
            for (unsigned s = 0; s < 24; s += 8) {
                const float t = (float)(ink >> s & 255), q = (t * (light * .95f + .05f) + (float)(c >> s & 255) * .22f) * fall + t * core;
                v |= (uint32_t)(q > 255 ? 255 : q) << s;
            }
            v |= 0xff000000u;
            if (god) { const uint32_t g = sent.p[(size_t)(y + (sent.h - tall) / 2) * sent.w + x + (sent.w - CW_W) / 2]; v = ri_mix(v, (g & 0xffffff) | (g >> 24) * 235 / 255 << 24); }
            const int edge = min(min(x, y), min(CW_W - 1 - x, tall - 1 - y));
            if (edge < 14) v = ri_mix(v, RI_INK(8, 5, 4, (14 - edge) * (14 - edge)));
            uint32_t *d = to->p + (size_t)(oy + CW_Y + y) * to->w + ox + CW_X + x;
            *d = ri_mix(*d, (v & 0xffffff) | (uint32_t)in.a[(size_t)y * CW_W + x] << 24);
        }
    free(in.a);
}
/* A description in the smallest letters, as much as goes into these lines. One that is too long ends with a whole sentence. */
static void ca_short(RcCanvas *c, wchar_t s[256], int width, int lines, const wchar_t *text) {
    wcsncpy(s, text, 255);
    s[255] = 0;
    for (;;) {
        int n = 0;
        for (const wchar_t *p = s; *p; ++n) {
            int fit = 0;
            for (int i = 1;; ++i) if (!p[i] || p[i] == L' ') { if (fit && rc_width(c, RF_TINY, p, i) > width) break; fit = i; if (!p[i]) break; }
            p += fit;
            while (*p == L' ') ++p;
        }
        wchar_t *end = NULL;
        for (wchar_t *p = s; *p; ++p) if (*p == L'.' && p[1] == L' ') end = p + 1;
        if (n <= lines || !end) break;
        *end = 0;
    }
}
static void ca_help(RcCanvas *c, int middle, int y, int width, int step, int lines, const wchar_t *text) {
    wchar_t s[256];
    ca_short(c, s, width, lines, text);
    ca_centre(c, RF_TINY, middle, y, width, step, (unsigned)lines, s, rc_ink);
}
static void ca_paint(RiPic *to, RcCanvas *c, int k, const RushFrame *f) {
    const RushOffer *o = f->offer + k;
    const int ox = k * CA_WIDE + CA_ROOM, oy = CA_ROOM, mid = ox + CH_W / 2;
    const uint32_t soft = RC_RGB(128, 112, 100), brown = RC_RGB(150, 84, 16);
    wchar_t s[80];
    RiPic p;
    ca_copy(to, ca_front(k), "ch_front");
    wcsncpy(s, o->kind == RG_BOOKS ? f->stand.recipes : rush_word(RTX_KIND + (o->kind == RG_SCROLLS ? RG_SPELL : o->kind > RG_BOOKS ? RG_GEAR : o->kind) - RG_PACK), 79);
    s[79] = 0;
    CharUpperW(s);
    rc_text(c, RF_HEAD, ox + 32, oy + 36, s, rc_bar, 0);
    ca_window(to, ox, oy, o);
    if (o->tier) {                                                                                            /* one mark for each step up */
        const int w = 34 * o->tier + 26, y = oy + CW_Y + cw_h(o);
        ca_box(to, mid - w / 2 - 2, y - 20, w + 4, 40, 12, RI_INK(196, 160, 88, 255));
        ca_box(to, mid - w / 2, y - 18, w, 36, 10, RI_INK(26, 19, 14, 255));
        if (ca_view(&p, "ch_tier")) for (int i = 0; i < o->tier; ++i) ri_over(to, &p, mid - 17 * o->tier + 34 * i - 3, y - 20);
    }
    if (o->kind == RG_GEAR || o->kind == RG_SPELL) {
        /* The thing itself, for whoever the player wants to have it. */
        const RushThing *t = o->thing;
        int y = oy + CW_Y + CW_MORE + 58;
        rc_text(c, ca_fit(c, t->name, CH_W - 36), mid, y, t->name, rc_ink, RC_CENTRE);
        ca_line(to, ox + 26, y + 13, CH_W - 52);
        const unsigned worth[2] = {t->attack, t->defence};
        int wide = -36;
        for (int i = 0; i < 2; ++i) if (worth[i]) { swprintf(s, 80, L"%u", worth[i]); wide += rc_width(c, RF_LABEL, rush_word(RTX_ATK + i), (int)wcslen(rush_word(RTX_ATK + i))) + 12 + rc_width(c, RF_NAME, s, (int)wcslen(s)) + 36; }
        if (wide > 0) {
            y += 52;
            for (int i = 0, x = mid - wide / 2; i < 2; ++i)
                if (worth[i]) { swprintf(s, 80, L"%u", worth[i]); x += rc_text(c, RF_LABEL, x, y, rush_word(RTX_ATK + i), soft, 0) + 12; x += rc_text(c, RF_NAME, x, y, s, rc_ink, 0) + 36; }
        }
        ca_help(c, mid, y + 42, CH_W - 44, 25, wide > 0 ? 4 : 5, o->help);
    } else if (o->kind == RG_PACK) {
        for (int i = 0; i < o->things; ++i) {
            const int y = oy + 368 + 84 * i;
            if (i) ca_line(to, ox + 26, y - 5, CH_W - 52);
            ca_small(to, o->thing + i, 62, ox + 22, y + 5);
            swprintf(s, 80, L"%u", o->count[i]);
            const int w = rc_text(c, RF_NAME, ox + CH_W - 28, y + 47, s, rc_ink, RC_RIGHT_ALIGN);
            if (ca_view(&p, "times")) ri_over(to, &p, ox + CH_W - 36 - w - p.w, y + 26);
            const wchar_t *n = o->thing[i].name;
            if (rc_fits(c, RF_BODY, n, 236)) rc_text(c, RF_BODY, ox + 98, y + 45, n, rc_ink, 0);
            else rc_wrap(c, RF_SMALL, ox + 98, y + 34, 236, 25, 2, n, rc_ink);
        }
    } else if (o->kind == RG_BOOKS) {
        /* The name of the pack, how many books, and the finished pieces that come with them: two, or one big one. Without books: two or three pieces. */
        const int books = o->count[0] != 0, one = books && o->things == 2;
        rc_text(c, ca_fit(c, o->help, CH_W - 36), mid, oy + 384, o->help, rc_ink, RC_CENTRE);
        ca_line(to, ox + 26, oy + 397, CH_W - 52);
        if (!books) wcscpy(s, o->things == 2 ? L"Two finished pieces:" : L"Three finished pieces:");
        else if (o->count[0] == 1) swprintf(s, 80, L"The recipe book, and %ls:", one ? L"this" : L"one of each"); else swprintf(s, 80, L"%u recipe books, and %ls:", o->count[0], one ? L"this" : L"one of each");
        rc_text(c, ca_fit(c, s, CH_W - 40) == RF_TINY ? RF_TINY : RF_SMALL, mid, oy + 430, s, soft, RC_CENTRE);
        if (one) {
            const wchar_t *n = o->thing[1].name;
            ca_small(to, o->thing + 1, 92, ox + 26, oy + 474);
            if (rc_fits(c, RF_NAME, n, 270)) rc_text(c, RF_NAME, ox + 136, oy + 532, n, rc_ink, 0);
            else rc_wrap(c, RF_BODY, ox + 136, oy + 514, 270, 32, 2, n, rc_ink);
        } else for (int i = books; i < o->things; ++i) {
            const int three = o->things - books > 2, top = oy + 446 + (three ? 61 : 84) * (i - books), side = three ? 48 : 62;
            if (i > books) ca_line(to, ox + 26, top - (three ? 3 : 5), CH_W - 52);
            ca_small(to, o->thing + i, side, ox + 26, top + 5);
            const wchar_t *n = o->thing[i].name;
            if (rc_fits(c, RF_BODY, n, 300)) rc_text(c, RF_BODY, ox + 104, top + (three ? 38 : 45), n, rc_ink, 0);
            else rc_wrap(c, RF_SMALL, ox + 104, top + (three ? 25 : 34), 300, 25, 2, n, rc_ink);
        }
    } else if (o->kind == RG_SETS) {
        /* What one soldier puts on: pictures and names, in two rows side by side. */
        rc_text(c, RF_SMALL, mid, oy + 386, L"One full set:", soft, RC_CENTRE);
        for (int j = 0; j < o->parts; ++j) {
            const int x = ox + 16 + 202 * (j % 2), top = oy + 402 + 76 * (j / 2);
            const wchar_t *n = o->set[j].name;
            ca_small(to, o->set + j, 58, x, top);
            rc_wrap(c, RF_TINY, x + 66, top + (rc_fits(c, RF_TINY, n, 130) ? 36 : 25), 130, 23, 3, n, rc_ink);
        }
    } else if (o->kind == RG_PAIR && !o->help[0]) {
        const int few = o->things > 2;                                                                          /* a weapon and two accessories */
        for (int i = 1; i < o->things && few; ++i) {
            const int top = oy + 494 + 68 * (i - 1);
            ca_small(to, o->thing + i, 58, ox + 26, top);
            rc_text(c, rc_fits(c, RF_BODY, o->thing[i].name, 300) ? RF_BODY : RF_SMALL, ox + 104, top + 38, o->thing[i].name, rc_ink, 0);
        }
        if (few) ca_line(to, ox + 26, oy + 484, CH_W - 52);
        for (int i = 0; i < (few ? 1 : o->things); ++i) {
            const RushThing *t = o->thing + i;
            const int top = oy + (few ? 364 : 372) + 128 * i, x = ox + 134, two = !rc_fits(c, RF_BODY, t->name, 276);
            const unsigned worth[2] = {t->attack, t->defence};
            if (i) ca_line(to, ox + 26, top - 2, CH_W - 52);
            ca_small(to, t, 92, ox + 26, top + 16);
            rc_wrap(c, RF_BODY, x, top + (two ? 38 : 54), 276, 30, 2, t->name, rc_ink);
            for (int k = 0, at = x; k < 2; ++k)
                if (worth[k]) { swprintf(s, 80, L"%u", worth[k]); at += rc_text(c, RF_LABEL, at, top + (two ? 104 : 94), rush_word(RTX_ATK + k), soft, 0) + 10; at += rc_text(c, RF_BODY, at, top + (two ? 104 : 94), s, rc_ink, 0) + 28; }
        }
    } else if (o->kind == RG_SCROLLS || o->kind == RG_PAIR) {
        /* Two spells or accessories with what they do; three spells by their names. */
        const int three = o->things > 2, tall = three ? 88 : 132, side = three ? 66 : 76, wide = three ? 304 : 304;
        for (int i = 0; i < o->things; ++i) {
            const int top = oy + 366 + tall * i, x = ox + 22 + side + 14;
            const wchar_t *n = o->thing[i].name;
            if (i) ca_line(to, ox + 26, top, CH_W - 52);
            ca_small(to, o->thing + i, side, ox + 22, top + (three ? 12 : 26));
            const unsigned font = rc_fits(c, RF_BODY, n, wide) ? RF_BODY : RF_SMALL;
            rc_text(c, font, x, top + (three ? 54 : 34), n, rc_ink, 0);
            if (three) continue;
            wchar_t told[256];
            ca_short(c, told, wide, 4, i ? o->more : o->help);
            rc_wrap(c, RF_TINY, x, top + 57, wide, 21, 4, told, soft);
        }
    } else if (o->kind == RG_GOTH) {
        wchar_t n[16];
        rc_number(n, 16, o->goth);
        swprintf(s, 80, L"+%ls", n);
        const int a = rc_width(c, RF_BIG, s, (int)wcslen(s)), b = rc_width(c, RF_FUNDS, rush_word(RTX_GOTH), (int)wcslen(rush_word(RTX_GOTH)));
        rc_text(c, RF_BIG, mid - (a + b + 14) / 2, oy + 436, s, brown, 0);
        rc_text(c, RF_FUNDS, mid - (a + b + 14) / 2 + a + 14, oy + 436, rush_word(RTX_GOTH), brown, 0);
        ca_line(to, ox + 26, oy + 474, CH_W - 52);
        rc_text(c, RF_LABEL, mid, oy + 520, rush_word(RTX_FUNDS), soft, RC_CENTRE);
    } else if (o->kind == RG_SHOP) {
        const int y = ca_centre(c, RF_BODY, mid, oy + 386, CH_W - 40, 29, 2, rush_word(RTX_SHELF), rc_ink);
        ca_line(to, ox + 26, y - 14, CH_W - 52);
        for (int i = 0; i < o->things; ++i) {
            const int x = ox + 16 + 202 * (i % 2), top = oy + 436 + 92 * (i / 2);
            const wchar_t *n = o->thing[i].name;
            ca_small(to, o->thing + i, 58, x, top);
            const int two = !rc_fits(c, RF_TINY, n, 130);
            rc_wrap(c, RF_TINY, x + 66, top + (two ? 25 : 36), 130, 23, 3, n, rc_ink);
        }
    } else if (o->kind == RG_UNIT) {
        /* The user's words: the game has none for this. */
        const wchar_t *what = o->things ? o->thing[0].name : ch_rare[o->tier < 5 ? o->tier : 0];
        const int y = oy + (o->tier ? 546 : 532);              /* the rank hangs over the edge of the picture */
        wchar_t new_[40];
        swprintf(new_, 40, L"New %ls", ch_rare[o->tier < 5 ? o->tier : 0]);
        rc_text(c, RF_NAME, mid, y, !o->things ? L"Gain a Random" : o->count[0] ? new_ : L"Saved by You", rc_ink, RC_CENTRE);
        rc_text(c, rc_fits(c, RF_BIG, what, CH_W - 20) ? RF_BIG : RF_FUNDS, mid, y + 58, what, brown, RC_CENTRE);
    }
}
static int rush_compose_choice(uint32_t *pixels, const RushFrame *f) {
    RiPic to = {CA_SIDE, CA_SIDE, pixels}, p;
    RcCanvas c;
    memset(pixels, 0, (size_t)CA_SIDE * CA_SIDE * 4);
    if (!rc_open(&c, pixels, CA_SIDE, CA_SIDE)) return 0;
    for (int k = 0; k < RUSH_GIFTS; ++k) if (f->offer[k].kind > RG_NONE && f->offer[k].kind < RG_KINDS) ca_paint(&to, &c, k, f);
    rc_close(&c);
    ca_copy(&to, ca_back, "ch_back"); ca_copy(&to, ca_glow, "ch_glow"); ca_copy(&to, ca_rays, "ch_rays"); ca_copy(&to, ca_flash, "rl_flash"); ca_copy(&to, ca_ring, "rl_ring");
    ca_copy(&to, ca_glint, "rl_glint"); ca_copy(&to, ca_spark, "rl_spark"); ca_copy(&to, ca_head, "ch_head");
    for (int y = -2; y < ca_white.h + 2; ++y) for (int x = -2; x < ca_white.w + 2; ++x) pixels[(ca_white.y + y) * CA_SIDE + ca_white.x + x] = ~0u;
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) { const float v = 1 - fabsf((float)x - 31.5f) / 31.5f; pixels[(ca_shine.y + y) * CA_SIDE + ca_shine.x + x] = 0xffffffu | (uint32_t)lrintf(255 * v * v) << 24; }
    /* What stands in the windows. */
    for (unsigned k = 0; k < RUSH_GIFTS; ++k) {
        const RushOffer *o = f->offer + k;
        for (unsigned i = 0; i < 3; ++i) {
            const RaPart at = ca_thing(k * 4 + i);
            if (o->kind == RG_GOTH || o->kind == RG_SHOP) {
                if (!i && ca_view(&p, o->kind == RG_GOTH ? "ch_goth" : "ch_town")) ca_sized(&to, &p, at.x, at.y, CA_THING, CA_THING);
            } else if (o->kind != RG_PACK && o->things == 1 && o->parts) { if (i < o->parts) ca_small(&to, o->set + (i ? 3 - i : 0), CA_THING, at.x, at.y); }          /* one set: the weapon and two more pieces */
            else if (i < o->things && (o->kind == RG_PACK || o->kind >= RG_BOOKS || !i)) ca_small(&to, o->thing + i, CA_THING, at.x, at.y);
        }
    }
    for (unsigned i = 0; i < RUSH_SHADES; ++i) {
        const RaPart at = ca_shade(i);
        const RushBody *b = rush_body(f->shade[i].actor, f->shade[i].family, f->shade[i].palette, NULL);
        if (b && b->pose->w < CA_CELL - 4 && b->pose->h < CA_CELL - 8) ca_body(&to, b, at.x + CA_CELL / 2, at.y + CA_CELL - 6);
    }
    /* Digits for the war funds, each in a cell of its own. */
    uint32_t *line = calloc((size_t)CA_SIDE * RC_LINE_H, 4);
    if (line && rc_open(&c, line, CA_SIDE, RC_LINE_H)) {
        for (unsigned i = 0; i < 11; ++i) {
            const wchar_t s[2] = {i < 10 ? (wchar_t)(L'0' + i) : L',', 0};
            ca_wide.digit[i] = (short)rc_text(&c, RF_FUNDS, (int)i * 44 + 4, 46, s, rc_ink, 0);
        }
        ca_wide.goth = (short)rc_text(&c, RF_FUNDS, ca_goth.x - 1030 + 4, 46, rush_word(RTX_GOTH), rc_ink, 0);
        rc_close(&c);
        for (int y = 0; y < RC_LINE_H; ++y) memcpy(pixels + (1880 + y) * CA_SIDE + 1030, line + y * CA_SIDE, (size_t)(CA_SIDE - 1030) * 4);
    }
    free(line);
    return 1;
}

/* ---- on the graphics card ---- */
/* Every part lies on a card, in dots from its middle; the card has a place and a size on the
 * screen, is turned about its upright and its level axis, and rolled. Parts may float above it. */
typedef struct { float card[4], turn[4], roll[4], rect[4], spin[4], uv[4], tint[4], clip[4]; } ChQuad;
static const char ch_shader[] =
    "cbuffer C:register(b0){float4 card,turn,roll,rect,spin,uv,tint,clp;} Texture2D t:register(t0); SamplerState s:register(s0);"
    "struct O{float4 p:SV_Position;float2 u:T;float2 l:L;};"
    "O vert(uint n:SV_VertexID){O o;float2 q=float2(n==1||n==4||n==5,n==2||n==3||n==5);o.u=uv.xy+q*uv.zw;"
    "float2 d=(q*2-1)*rect.zw;float2 l=rect.xy+float2(d.x*spin.x-d.y*spin.y,d.x*spin.y+d.y*spin.x);o.l=l;"
    "float3 v=float3(l.x*turn.y+spin.z*turn.x,l.y*turn.w+spin.z*turn.z,l.x*turn.x+l.y*turn.z-spin.z);"
    "float w=1+v.z*card.w;float2 a=float2(v.x*roll.x-v.y*roll.y,v.x*roll.y+v.y*roll.x)*card.z+card.xy*w;"
    "o.p=float4(a.x/960-w,w-a.y/540,0,w);return o;}"
    "float4 frag(O i):SV_Target{clip(float4(i.l-clp.xy,clp.zw-i.l));return t.Sample(s,i.u)*tint;}";
static struct {
    ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11Buffer *quad; ID3D11ShaderResourceView *art; unsigned choice; LONG bodies; uint64_t composed, last;
    float lift[RUSH_GIFTS], yaw[RUSH_GIFTS], pitch[RUSH_GIFTS];
} ch;
typedef struct { ID3D11DeviceContext *dc; ChQuad q; float all, dim; } ChPen;
static void ch_forget(void) { if (ch.art) ID3D11ShaderResourceView_Release(ch.art); ch.art = NULL; ch.choice = 0; }
static void ch_release(void) {
    ch_forget();
    if (ch.vs) ID3D11VertexShader_Release(ch.vs);
    if (ch.ps) ID3D11PixelShader_Release(ch.ps);
    if (ch.quad) ID3D11Buffer_Release(ch.quad);
    memset(&ch, 0, sizeof ch);
}
static void ch_init(ID3D11Device *d, __typeof__(&D3DCompile) compile) {
    ID3DBlob *v = NULL, *p = NULL;
    D3D11_BUFFER_DESC bd = {sizeof(ChQuad), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    if (SUCCEEDED(compile(ch_shader, sizeof ch_shader - 1, NULL, NULL, NULL, "vert", "vs_4_0", 0, 0, &v, NULL)) &&
        SUCCEEDED(compile(ch_shader, sizeof ch_shader - 1, NULL, NULL, NULL, "frag", "ps_4_0", 0, 0, &p, NULL)) &&
        SUCCEEDED(ID3D11Device_CreateVertexShader(d, v->lpVtbl->GetBufferPointer(v), v->lpVtbl->GetBufferSize(v), NULL, &ch.vs)) &&
        SUCCEEDED(ID3D11Device_CreatePixelShader(d, p->lpVtbl->GetBufferPointer(p), p->lpVtbl->GetBufferSize(p), NULL, &ch.ps)))
        ID3D11Device_CreateBuffer(d, &bd, NULL, &ch.quad);
    if (v) v->lpVtbl->Release(v);
    if (p) p->lpVtbl->Release(p);
}
static void ch_card(ChPen *p, float x, float y, float size, float yaw, float pitch, float roll) {
    p->q.card[0] = x; p->q.card[1] = y; p->q.card[2] = size; p->q.card[3] = 1 / 1500.f;
    p->q.turn[0] = sinf(yaw); p->q.turn[1] = cosf(yaw); p->q.turn[2] = sinf(pitch); p->q.turn[3] = cosf(pitch);
    p->q.roll[0] = cosf(roll); p->q.roll[1] = sinf(roll);
}
static void ch_flat(ChPen *p) { ch_card(p, 0, 0, 1, 0, 0, 0); }
static void ch_clip(ChPen *p, float l, float t, float r, float b) { p->q.clip[0] = l; p->q.clip[1] = t; p->q.clip[2] = r; p->q.clip[3] = b; }
static void ch_free(ChPen *p) { ch_clip(p, -9999, -9999, 9999, 9999); }
/* x, y: the middle of the part; w, h: its size; spin in radians; up: how far above the card. */
static void ch_put(ChPen *p, RaPart from, float x, float y, float w, float h, float spin, float up, uint32_t rgb, float a) {
    if (a <= .004f || w <= 0 || h <= 0) return;
    const float k = p->dim / 255.f;
    ChQuad *q = &p->q;
    q->rect[0] = x; q->rect[1] = y; q->rect[2] = w / 2; q->rect[3] = h / 2;
    q->spin[0] = cosf(spin); q->spin[1] = sinf(spin); q->spin[2] = up;
    q->uv[0] = (float)from.x / CA_SIDE; q->uv[1] = (float)from.y / CA_SIDE; q->uv[2] = (float)from.w / CA_SIDE; q->uv[3] = (float)from.h / CA_SIDE;
    q->tint[0] = (float)(rgb & 255) * k; q->tint[1] = (float)(rgb >> 8 & 255) * k; q->tint[2] = (float)(rgb >> 16 & 255) * k; q->tint[3] = (a > 1 ? 1 : a) * p->all;
    ID3D11DeviceContext_UpdateSubresource(p->dc, (ID3D11Resource *)ch.quad, 0, NULL, q, 0, 0);
    ID3D11DeviceContext_Draw(p->dc, 6, 0);
}
static void ch_blend(ChPen *p, int add) { ID3D11DeviceContext_OMSetBlendState(p->dc, add ? rr.add : rr.blend, NULL, 0xffffffff); }
static void ch_crisp(ChPen *p, int on) { ID3D11DeviceContext_PSSetSamplers(p->dc, 0, 1, on && rr.nearest ? &rr.nearest : &rr.sampler); }
/* The picture with all cards. Painted when they are dealt, once more if sprites come late. */
static int ch_ready(const RushFrame *f, uint64_t now) {
    const LONG bodies = rush_bodies;
    if (ch.choice == f->offers && ch.art && (ch.bodies == bodies || now - ch.composed < 250 || f->taken)) return 1;
    if (!ch.quad) return 0;
    if (ch.choice != f->offers) { ch_forget(); memset(ch.lift, 0, sizeof ch.lift); memset(ch.yaw, 0, sizeof ch.yaw); memset(ch.pitch, 0, sizeof ch.pitch); }
    uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)CA_SIDE * CA_SIDE * 4);
    if (!pixels) return ch.art != NULL;
    D3D11_TEXTURE2D_DESC td = {.Width = CA_SIDE, .Height = CA_SIDE, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data = {pixels, CA_SIDE * 4, 0};
    ID3D11Texture2D *t = NULL;
    ID3D11ShaderResourceView *view = NULL;
    if (rush_compose_choice(pixels, f) && SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, &data, &t))) ID3D11Device_CreateShaderResourceView(rr.device, (ID3D11Resource *)t, NULL, &view);
    HeapFree(GetProcessHeap(), 0, pixels);
    if (t) ID3D11Texture2D_Release(t);
    if (view) { ch_forget(); ch.art = view; }
    ch.choice = f->offers; ch.bodies = bodies; ch.composed = now;
    return ch.art != NULL;
}
/* Where a taken reward belongs on the main screen. */
static void ch_home(const RushOffer *o, float *x, float *y) {
    *x = RC_ROW + RC_CELL * RUSH_UNITS / 2; *y = RC_BOX + 90;
    if (o->kind == RG_GOTH) { *x = 1700; *y = 722; }
    else if (o->kind == RG_SHOP) { *x = RC_LEFT + 64; *y = 710; }
}
/* What moves and shines on the face of a card. t: since it lies there; lift: how much it is chosen. */
static void ch_face(ChPen *p, const RushFrame *f, int k, float t, float lift, int64_t since) {
    const RushOffer *o = f->offer + k;
    const uint32_t ink = ch_colour(o), white = RC_RGB(255, 255, 255);
    const float tall = (float)cw_h(o), mid = CW_Y + tall / 2 - CH_H / 2.f, rich = o->tier ? .55f + .22f * (float)o->tier : .85f, turn = t / 1000.f;
    ch_put(p, ca_front(k), 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1);
    ch_clip(p, CW_X - CH_W / 2.f + 1, CW_Y - CH_H / 2.f + 1, CW_X + CW_W - CH_W / 2.f - 1, CW_Y + tall - CH_H / 2.f - 1);
    ch_blend(p, 1);
    ch_put(p, ca_rays, 0, mid, 520 + 60 * lift, 520 + 60 * lift, turn * .16f + (float)k, 0, ink, (.42f + .3f * lift) * rich);
    ch_put(p, ca_rays, 0, mid, 400, 400, -turn * .23f, 0, white, (.12f + .14f * lift) * rich);
    ch_blend(p, 0);
    if (o->kind == RG_UNIT) {
        /* Somebody unknown: one dark shape after another before the light. Once the card is taken they
         * run faster and faster, and down instead of across, as on the reel the card turns into.
         * Whoever the card names stands there in the light, as they are. */
        const int known = o->things && since <= 0;
        const float at = ch_shape(t, since), fall = since > 0 ? ro_ease((float)since / 620.f) : 0, part = at - (float)(int)at, in = known ? 1 : ro_ease(part / .22f), out = known ? 0 : ro_ease((part - .78f) / .22f);
        const RaPart who = ca_shade((unsigned)at % RUSH_SHADES);
        ch_crisp(p, 1);
        ch_put(p, who, ((1 - in) * 46 - out * 46) * (1 - fall), mid + tall / 2 - 52 - 768 / 2.f + 18 + (out - (1 - in)) * 150 * fall, 768, 768, 0, 10 + 24 * lift, o->things ? white : RC_RGB(18, 10, 12), in * (1 - out));
        ch_crisp(p, 0);
    } else {
        const int many = min(o->things == 1 && o->parts ? (int)o->parts : o->kind == RG_PACK || o->kind >= RG_BOOKS ? (int)o->things : 1, 3);
        for (int i = many - 1; i >= 0; --i) {
            const float bob = 5 * sinf(turn * 1.9f + (float)(i * 2 + k));
            float size = (many == 1 ? 192.f : i ? 128.f : 160.f) * (1 + .05f * lift), x = many == 1 || !i ? 0 : i == 1 ? -128.f : 128.f, y = mid + (i ? 26 : many == 1 ? -4 : -10) + bob;
            if (many == 2 && !o->count[0]) { size = 156.f * (1 + .05f * lift); x = i ? 88.f : -88.f; y = mid + (i ? 8.f : 0.f) + bob; }      /* two pieces, no book */
            else if (many == 2 && o->kind == RG_BOOKS) { size = (i ? 176.f : 136.f) * (1 + .05f * lift); x = i ? 74.f : -96.f; y = mid + (i ? -4.f : 18.f) + bob; }     /* the piece beside its book */
            ch_put(p, ca_thing((unsigned)(k * 4 + i)), x, y + 11 + 5 * lift, size * 1.03f, size * 1.03f, 0, 0, 0, .36f);
            ch_put(p, ca_thing((unsigned)(k * 4 + i)), x, y, size, size, 0, 14 + 26 * lift, white, 1);
        }
    }
    ch_blend(p, 1);
    for (unsigned i = 0; i < 5u + 5u * o->tier; ++i) {
        const float a = rr_noise(i * 3 + 1 + 97u * (unsigned)k), b = rr_noise(i * 3 + 2 + 97u * (unsigned)k), c = rr_noise(i * 3 + 3 + 97u * (unsigned)k), v = t / (2300 + 1700 * c) + b, w = v - (float)(int)v, size = 9 + 13 * c;
        ch_put(p, ca_glint, (a - .5f) * (CW_W - 30) + 9 * sinf(w * 9 + a * 6), mid + tall / 2 - w * tall, size, size, 0, 30, i & 1 ? ink : white, sinf(w * 3.14159f) * (.5f + .4f * lift));
    }
    /* A band of light runs over the best cards, and over the chosen one. */
    const float run = fmodf(t + 900.f * (float)k, 3600.f) / 900.f;
    if (run < 1 && (o->tier >= 3 || lift > .5f)) {
        ch_clip(p, 6 - CH_W / 2.f, 6 - CH_H / 2.f, CH_W / 2.f - 6, CH_H / 2.f - 6);
        ch_put(p, ca_shine, -420 + 840 * run, 0, 110, 1100, .42f, 0, white, .34f);
    }
    ch_blend(p, 0);
    ch_free(p);
    if (o->kind == RG_GOTH) {
        /* The war funds, before the choice and while the new money is counted in. */
        wchar_t s[16];
        rc_number(s, 16, ch_count(o, since));
        float w = (float)ca_wide.goth + 12, x;
        for (const wchar_t *q = s; *q; ++q) w += (float)ca_wide.digit[*q == L',' ? 10 : *q - L'0'];
        x = -w / 2;
        for (const wchar_t *q = s; *q; ++q) { const unsigned d = *q == L',' ? 10 : (unsigned)(*q - L'0'); ch_put(p, ca_digit(d), x + 22 - 4, 566 - CH_H / 2.f - 14, 44, 64, 0, 0, white, 1); x += (float)ca_wide.digit[d]; }
        ch_put(p, ca_goth, x + 12 + 100 - 4, 566 - CH_H / 2.f - 14, 200, 64, 0, 0, white, 1);
    }
}
static void ch_draw(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    if (!ch_ready(f, now)) return;
    const uint32_t white = RC_RGB(255, 255, 255);
    const int64_t t = (int64_t)(now - f->choice_at), since = f->taken ? (int64_t)(now - f->taken_at) : -1;
    const RushOffer *mine = f->taken ? f->offer + f->taken - 1 : NULL;
    const float edge = ch_edge(f, now), gone = mine ? ro_ease(ch_part(since, ch_hold(f, mine), CT_LEAVE)) : 0, here = ro_ease(ch_part(t, 0, 320)) * (1 - gone);
    const float step = ch.last && now > ch.last && now - ch.last < 200 ? (float)(now - ch.last) : 16, near_ = 1 - expf(-step / 70);
    ch.last = now;
    ChPen pen = {.dc = dc, .all = (float)f->fade / 255.f, .dim = 1};
    ID3D11DeviceContext_VSSetShader(dc, ch.vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(dc, ch.ps, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(dc, 0, 1, &ch.quad);
    ID3D11DeviceContext_PSSetConstantBuffers(dc, 0, 1, &ch.quad);
    ID3D11DeviceContext_PSSetShaderResources(dc, 0, 1, &ch.art);
    ch_crisp(&pen, 0);
    ch_flat(&pen);
    ch_free(&pen);
    ch_put(&pen, ca_white, 960, 540, RC_W, RC_H, 0, 0, RC_RGB(8, 6, 8), .9f * here);
    ch_blend(&pen, 1);
    for (unsigned i = 0; i < 34; ++i) {                                                                       /* sparks from below, as on the title screen */
        const float a = rr_noise(i * 5 + 1), b = rr_noise(i * 5 + 2), c = rr_noise(i * 5 + 3), v = (float)t / (5200 + 5200 * c) + b, w = v - (float)(int)v, size = 5 + 11 * c;
        ch_put(&pen, ca_glint, a * RC_W + 40 * sinf(w * 7 + b * 6), RC_H + 20 - w * (RC_H + 60), size, size, 0, 0, RC_RGB(255, 170, 80), sinf(w * 3.14159f) * .55f * here * (1 - edge));
    }
    ch_blend(&pen, 0);
    const float word = ro_ease(ch_part(t, 60, 420)) * (1 - ro_ease(ch_part(since, 0, 260)));
    ch_put(&pen, ca_head, 960, 152 - 26 * (1 - word), 1024 * (1.3f - .3f * word), 100, 0, 0, white, word);
    const int free_ = !f->taken && t >= ch_ready_at(f);
    for (unsigned n = 0; n < RUSH_GIFTS; ++n) {
        /* The card under the cursor is drawn last. */
        const unsigned top = f->taken ? f->taken - 1 : f->over % RUSH_GIFTS;
        const int k = (int)((top + 1 + n) % RUSH_GIFTS), hot = k == (int)top, taken = f->taken && hot;
        const RushOffer *o = f->offer + k;
        const uint32_t ink = ch_colour(o);
        float to_yaw = 0, to_pitch = 0, over = 0;
        if (free_ && hot) {
            if (f->mouse) { to_yaw = (float)(f->pointer_x - ch_x(k)) / (CH_W / 2.f) * .15f; to_pitch = (float)(f->pointer_y - CH_Y) / (CH_H / 2.f) * .09f; }
            else { to_yaw = .075f * sinf((float)t / 900.f); to_pitch = .04f * sinf((float)t / 1300.f); }
            if (to_yaw > .17f || to_yaw < -.17f || to_pitch > .11f || to_pitch < -.11f) to_yaw = to_pitch = 0;
        }
        ch.lift[k] += ((free_ && hot) || taken ? 1 - ch.lift[k] : -ch.lift[k]) * near_;
        ch.yaw[k] += (to_yaw - ch.yaw[k]) * near_; ch.pitch[k] += (to_pitch - ch.pitch[k]) * near_;
        const float fly = ch_part(t, ch_fly_at(k), CH_FLY), left = (1 - fly) * (1 - fly) * (1 - fly), flip = ch_part(t, ch_turn_at(k), CH_TURN), lift = ch.lift[k];
        if (fly <= 0) continue;
        float x = (float)ch_x(k) + (960 + (float)(k - 1) * 120 - (float)ch_x(k)) * left, y = CH_Y - 1050 * left - 12 * lift, size = (1 + .2f * left) * (1 + .035f * lift), roll = ((float)k * .5f - .8f) * left, yaw = ch.yaw[k], pitch = ch.pitch[k], shown = 1;
        size *= 1 + .07f * sinf(flip * 3.14159f);
        if (taken) {
            const float g = ro_ease(ch_part(since, 0, CT_GATHER)), v = gone;
            float hx, hy;
            ch_home(o, &hx, &hy);
            over = edge * edge * 1.5708f;                                                                     /* on its edge exactly where the roll's window opens */
            x += (960 - x) * g; y += (532 - y) * g; size *= 1 + .07f * g + .05f * sinf(ch_part(since, CT_GATHER, 260) * 3.14159f);
            y += (RO_SLOT_Y + RO_SLOT_H / 2 - y) * ro_ease(edge); size *= 1 + .13f * sinf(edge * 3.14159f) + ((float)RO_SLOT_H / CH_H / 1.11f - 1) * edge * edge;
            x += (hx - x) * v; y += (hy - y) * v - 210 * v * (1 - v); size *= 1 - .9f * v; roll = .5f * v; shown = 1 - ch_part(since, ch_end(f, o) - 130, 130);
        } else if (f->taken) {
            const float v = ch_part(since, 0, 430);
            y += 520 * v * v; roll = (float)(k - (int)top) * .16f * v; size *= 1 - .12f * v; shown = 1 - v;
        }
        if (shown <= 0) continue;
        const float whole = pen.all;
        pen.all *= shown;
        ch_card(&pen, x, y, size, over, 0, roll);
        const float faced = (float)(t - (ch_turn_at(k) + CH_TURN / 2));
        /* Light from behind: a burst as the face appears, a glowing rim on the chosen card. */
        ch_blend(&pen, 1);
        if (faced > 0 && faced < 760) { const float v = faced / 760; ch_put(&pen, ca_flash, 0, 0, 760 + 700 * v, 900 + 700 * v, 0, 0, ink, (1 - v) * (1 - v) * (o->tier > 1 ? 1 : .7f)); }
        ch_put(&pen, ca_glow, 0, 0, ca_glow.w, ca_glow.h, 0, 0, ink, lift * (.72f + .28f * sinf((float)t / 300.f)));
        ch_put(&pen, ca_flash, 0, 0, 1150, 1250, 0, 0, ink, lift * .2f);
        ch_blend(&pen, 0);
        pen.dim = (1 - .45f * (free_ || f->taken ? 1 - lift : 0)) * (.5f + .5f * fabsf(cosf(flip * 3.14159f)));
        if (flip < .5f) { ch_card(&pen, x, y, size, flip * 3.14159f, 0, roll); ch_put(&pen, ca_back, 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1); }
        else { ch_card(&pen, x, y, size, (flip - 1) * 3.14159f + yaw * (1 - edge) + over, pitch * (1 - edge), roll); ch_face(&pen, f, k, faced, lift, taken ? since : -1); }
        pen.dim = 1;
        pen.all = whole;
    }
    ch_flat(&pen);
    ch_blend(&pen, 1);
    const float age = f->taken && gone <= 0 ? (float)(since - CT_GATHER + 120) : -1;
    if (age > 0 && age < 1200) {
        const float mid = 532;
        /* It is yours: a flash, a ring, sparks. */
        const uint32_t ink = ch_colour(mine);
        if (age < 560) {
            const float v = age / 560, r = 260 + 900 * v * (2 - v);
            ch_put(&pen, ca_flash, 960, mid, 700 + 1100 * v, 700 + 1100 * v, 0, 0, ink, (1 - v) * (1 - v));
            ch_put(&pen, ca_ring, 960, mid, 2 * r, 2 * r, 0, 0, white, (1 - v) * .8f);
        }
        for (unsigned i = 0; i < 40; ++i) {
            const float a = rr_noise(i * 3 + 1), b = rr_noise(i * 3 + 2), c = rr_noise(i * 3 + 3), v = age / (560 + 560 * c);
            if (v >= 1) continue;
            const float out = 230 + (260 + 460 * b) * v * (2 - v), size = (i % 3 ? 26 + 30 * c : 54 + 36 * c) * (1 - v * .6f);
            const RaPart from = i % 3 ? ca_glint : ca_spark;
            ch_put(&pen, from, 960 + cosf(a * 6.2832f) * out, mid + sinf(a * 6.2832f) * out * .95f + 190 * v * v, size, size * (float)from.h / (float)from.w, 0, 0, i & 1 ? ink : white, 1 - v * v);
        }
    }
    if (edge > 0) {
        /* Light breaks out as the card comes onto its edge; the roll begins inside of it. */
        ch_put(&pen, ca_flash, 960, RO_SLOT_Y + RO_SLOT_H / 2, 420 + 620 * edge, 520 + 620 * edge, 0, 0, white, edge * edge * edge * .9f);
        ch_put(&pen, ca_flash, 960, RO_SLOT_Y + RO_SLOT_H / 2, 900 + 700 * edge, 900 + 700 * edge, 0, 0, ch_colour(mine), edge * edge * (1 - edge * edge * edge) * 1.5f);
    }
    if (mine && since > ch_end(f, mine) - 200) {
        float hx, hy;
        const float v = ch_part(since, ch_end(f, mine) - 200, 200);
        ch_home(mine, &hx, &hy);
        ch_put(&pen, ca_flash, hx, hy, 260 * v, 260 * v, 0, 0, ch_colour(mine), 1 - .5f * v);
        ch_put(&pen, ca_ring, hx, hy, 300 * v, 300 * v, 0, 0, white, 1 - v);
    }
    ch_blend(&pen, 0);
}
#endif
