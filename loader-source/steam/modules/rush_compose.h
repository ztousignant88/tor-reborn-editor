/* Paints the Rush main screen into CPU memory (RGBA, 1920x1080 plus a strip
 * that holds the cursors and a name plate). Runs only when the snapshot
 * changes. Words, typefaces, frames and icons are the game's own. */
#include "rush_frame.h"
#include "rush_roll.h"
#include "rush_rite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

enum { RF_INFO, RF_NAME, RF_PLACE, RF_BODY, RF_SMALL, RF_TINY, RF_HEAD, RF_LABEL, RF_NO, RF_NUM, RF_TIMES, RF_FUNDS, RF_GOTH, RF_BIG, RF_ASK, RF_CAP, RF_COUNT };
enum { RC_MASK_H = 96, RC_LEFT_ALIGN = 0, RC_RIGHT_ALIGN = 1, RC_CENTRE = 2, RC_GLOW = 4 };
typedef struct { uint32_t *p; int w, h; HDC dc; HBITMAP bmp; uint32_t *mask; HGDIOBJ old; HFONT font[RF_COUNT]; } RcCanvas;
#define RC_RGB(r, g, b) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16)
static const uint32_t rc_white = RC_RGB(255, 255, 255), rc_ink = RC_RGB(56, 48, 45), rc_bar = RC_RGB(236, 229, 218), rc_gold = RC_RGB(243, 212, 139);

static inline void rc_over(uint32_t *d, uint32_t rgb, unsigned a) {
    const uint32_t o = *d;
    uint32_t v = 0xff000000u;
    for (unsigned s = 0; s < 24; s += 8)
        v |= ((((rgb >> s) & 255) * a + ((o >> s) & 255) * (255 - a) + 127) / 255) << s;
    *d = v;
}
static const RushImage *rc_image(const char *name) {
    for (unsigned i = 0; i < rush_data.n_images; ++i)
        if (!strncmp(rush_data.images[i].name, name, 12)) return rush_data.images + i;
    return NULL;
}
static void rc_blit(uint32_t *p, const RushImage *im, int x, int y) {
    if (!im || (uint64_t)im->at + (uint64_t)im->w * im->h * im->bytes > rush_data.n_pixels) return;
    const uint8_t *s = rush_data.pixels + im->at;
    for (int j = 0; j < im->h; ++j)
        for (int i = 0; i < im->w; ++i, s += im->bytes) {
            if (x + i < 0 || x + i >= RC_W || y + j < 0 || y + j >= RC_H) continue;
            uint32_t *d = p + (y + j) * RC_W + x + i;
            const uint32_t rgb = RC_RGB(s[0], s[1], s[2]);
            if (im->bytes == 3 || s[3] == 255) *d = 0xff000000u | rgb;
            else if (s[3]) rc_over(d, rgb, s[3]);
        }
}
/* The game's own typefaces and sizes: letters, headings, digits, money. */
static const struct { const wchar_t *face; short size, weight, extra; } rc_style[RF_COUNT] = {
    {L"Alps Condensed", 36, FW_BOLD, 0}, {L"Alps Condensed", 35, FW_BOLD, 0}, {L"Alps Condensed", 32, FW_BOLD, 0}, {L"Alps Condensed", 27, FW_BOLD, 0},
    {L"Alps Condensed", 24, FW_BOLD, 0}, {L"Alps Condensed", 21, FW_BOLD, 0},
    {L"Tacos_Font", 22, FW_NORMAL, 0}, {L"Tacos_Font", 24, FW_NORMAL, 0}, {L"Tacos_Font", 19, FW_NORMAL, 0},
    {L"Tacos_Font_Number SemLt Cond", 37, 350, -9}, {L"Tacos_Font_Number SemLt Cond", 28, 350, -7}, {L"Mirage", 36, FW_NORMAL, 0}, {L"Mirage", 27, FW_NORMAL, 0}, {L"Mirage", 54, FW_NORMAL, 0},
    {L"Alps Condensed", 33, FW_BOLD, 0}, {L"Tacos_Font", 20, FW_NORMAL, 0}};
static void rc_close(RcCanvas *c) {
    if (c->old) SelectObject(c->dc, c->old);
    for (unsigned i = 0; i < RF_COUNT; ++i) if (c->font[i]) DeleteObject(c->font[i]);
    if (c->bmp) DeleteObject(c->bmp);
    if (c->dc) DeleteDC(c->dc);
}
static int rc_open(RcCanvas *c, uint32_t *pixels, int w, int h) {
    memset(c, 0, sizeof *c);
    c->p = pixels; c->w = w; c->h = h;
    BITMAPINFO info = {0};
    info.bmiHeader = (BITMAPINFOHEADER){.biSize = sizeof(BITMAPINFOHEADER), .biWidth = RC_LINE_W, .biHeight = -RC_MASK_H,
                                        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB};
    c->dc = CreateCompatibleDC(NULL);
    if (!c->dc) return 0;
    c->bmp = CreateDIBSection(c->dc, &info, DIB_RGB_COLORS, (void **)&c->mask, NULL, 0);
    if (!c->bmp || !c->mask) { rc_close(c); return 0; }
    c->old = SelectObject(c->dc, c->bmp);
    SetBkMode(c->dc, TRANSPARENT);
    SetTextColor(c->dc, RGB(255, 255, 255));
    for (unsigned i = 0; i < RF_COUNT; ++i) {
        c->font[i] = CreateFontW(-rc_style[i].size, 0, 0, 0, rc_style[i].weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY, DEFAULT_PITCH, rc_style[i].face);
        if (!c->font[i]) { rc_close(c); return 0; }
    }
    return 1;
}
static int rc_width(RcCanvas *c, unsigned font, const wchar_t *s, int n) {
    SIZE z = {0};
    if (n <= 0) return 0;
    SelectObject(c->dc, c->font[font]);
    SetTextCharacterExtra(c->dc, rc_style[font].extra);
    GetTextExtentPoint32W(c->dc, s, n, &z);
    return z.cx;
}
/* y is the baseline. Returns the width. */
static int rc_text_n(RcCanvas *c, unsigned font, int x, int y, const wchar_t *s, int n, uint32_t ink, unsigned flags) {
    const int w = rc_width(c, font, s, n), base = 62, pad = 6;
    if (n <= 0 || w <= 0 || w > RC_LINE_W - 40) return 0;
    if (flags & RC_RIGHT_ALIGN) x -= w;
    if (flags & RC_CENTRE) x -= w / 2;
    const int span = w + 2 * pad + 12;
    for (int j = 0; j < RC_MASK_H; ++j) memset(c->mask + j * RC_LINE_W, 0, (size_t)(span + 8) * 4);
    SetTextAlign(c->dc, TA_BASELINE | TA_LEFT);
    TextOutW(c->dc, pad, base, s, n);
    GdiFlush();
    for (int j = 3; j < RC_MASK_H - 3; ++j)
        for (int i = 3; i < span; ++i) {
            const int px = x + i - pad, py = y + j - base;
            if (px < 0 || px >= c->w || py < 0 || py >= c->h) continue;
            const uint32_t *m = c->mask + j * RC_LINE_W + i;
            const unsigned a = *m & 255;
            uint32_t *d = c->p + py * c->w + px;
            unsigned edge = 0;
            if (flags & RC_GLOW)
                for (int v = -3; v <= 3; ++v)
                    for (int u = -3; u <= 3; ++u) {
                        const int r = u * u + v * v;
                        if (r > 10) continue;
                        const unsigned k = (m[v * RC_LINE_W + u] & 255) * (r <= 2 ? 14u : r <= 5 ? 9u : 4u) / 16;
                        if (k > edge) edge = k;
                    }
            if (c->h == RC_LINE_H) {            /* a line of its own: keep the background clear */
                const unsigned whole = 255 - (255 - edge) * (255 - a) / 255, light = whole ? a * 255 / whole : 0;
                if (whole) *d = whole << 24 | (ink >> 16 & 255) * light / 255 << 16 | (ink >> 8 & 255) * light / 255 << 8 | (ink & 255) * light / 255;
                continue;
            }
            if (edge) rc_over(d, 0, edge);
            if (a) rc_over(d, ink, a);
        }
    return w;
}
static int rc_text(RcCanvas *c, unsigned font, int x, int y, const wchar_t *s, uint32_t ink, unsigned flags) {
    return rc_text_n(c, font, x, y, s, (int)wcslen(s), ink, flags);
}
/* Word wrap. Returns the baseline after the last line. */
static int rc_wrap(RcCanvas *c, unsigned font, int x, int y, int width, int step, unsigned lines, const wchar_t *s, uint32_t ink) {
    while (*s && lines--) {
        int fit = 0;
        for (int i = 1;; ++i)
            if (!s[i] || s[i] == L' ') {
                if (fit && rc_width(c, font, s, i) > width) break;
                fit = i;
                if (!s[i]) break;
            }
        rc_text_n(c, font, x, y, s, fit, ink, 0);
        y += step;
        s += fit;
        while (*s == L' ') ++s;
    }
    return y;
}

static void rc_sprite(uint32_t *p, const RushBody *b, int centre, int foot) {
    if (!b) return;
    const RushPose *s = b->pose;
    const int x = centre - s->w / 2, y = foot - s->h;
    for (int j = 0; j < s->h; ++j)
        for (int i = 0; i < s->w; ++i) {
            const uint32_t c = b->colour[s->px[j * s->w + i]];
            if (c >> 24 && x + i >= 0 && x + i < RC_W && y + j >= 0 && y + j < RC_H) rc_over(p + (y + j) * RC_W + x + i, RC_RGB(c & 255, c >> 8 & 255, c >> 16 & 255), c >> 24);
        }
}
static void rc_box(uint32_t *p, int x, int y, int w, int h, int r, uint32_t rgb, unsigned a) {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int dx = i < r ? r - i : i >= w - r ? i - w + r + 1 : 0, dy = j < r ? r - j : j >= h - r ? j - h + r + 1 : 0;
            if (dx * dx + dy * dy <= r * r) rc_over(p + (y + j) * RC_W + x + i, rgb, a);
        }
}
/* A part of a ring (from and to in turns, clockwise from the right), or with half as large as r a round plate. */
static void rc_arc(uint32_t *p, float cx, float cy, float r, float half, float from, float to, uint32_t rgb, unsigned a) {
    const int reach = (int)(r + half + 2);
    for (int j = -reach; j <= reach; ++j)
        for (int i = -reach; i <= reach; ++i) {
            const float x = (float)i, y = (float)j, d = sqrtf(x * x + y * y);
            float in = min(half + .5f - fabsf(d - r), 1.f);
            if (in <= 0) continue;
            if (to - from < 1) {
                float turn = atan2f(y, x) / 6.2831853f - from;
                turn -= floorf(turn);
                const float room = min(turn, to - from - turn) * 6.2831853f * d + .5f;           /* dots to the nearer end */
                if (room <= 0) continue;
                in = min(in, room);
            }
            rc_over(p + ((int)cy + j) * RC_W + (int)cx + i, rgb, (unsigned)((float)a * in));
        }
}
static void rc_number(wchar_t *out, size_t n, unsigned v) {
    wchar_t raw[16];
    int len = swprintf(raw, 16, L"%u", v), at = 0;
    for (int i = 0; i < len && at < (int)n - 2; ++i) {
        if (i && !((len - i) % 3)) out[at++] = L',';
        out[at++] = raw[i];
    }
    out[at] = 0;
}

/* Digits as the game writes them: the empty places are filled with faint zeros. */
static void rc_digits(RcCanvas *c, unsigned font, int right, int y, unsigned value, unsigned places, uint32_t ink) {
    wchar_t s[12];
    swprintf(s, 12, L"%0*u", (int)places, value);
    unsigned zeros = 0;
    while (zeros + 1 < places && s[zeros] == L'0') ++zeros;
    const int n = (int)wcslen(s) - (int)zeros, w = rc_width(c, font, s + zeros, n) + rc_style[font].extra / 2;
    rc_text_n(c, font, right - w, y, s + zeros, n, ink, 0);
    rc_text_n(c, font, right - w, y, s, (int)zeros, RC_RGB(196, 188, 180), RC_RIGHT_ALIGN);
}
/* The line on top: what the game itself says about the thing under the cursor. */
static int rc_fits(RcCanvas *c, unsigned font, const wchar_t *s, int room) { return rc_width(c, font, s, (int)wcslen(s)) <= room; }
/* The largest of the three text sizes that fits on one line. */
static unsigned rc_fit(RcCanvas *c, const wchar_t *s, int room) { return rc_fits(c, RF_BODY, s, room) ? RF_BODY : rc_fits(c, RF_SMALL, s, room) ? RF_SMALL : RF_TINY; }
/* The names and the help of the round icons are the game's own, but for the rivals. */
static const wchar_t *rush_icon_word(unsigned at) { return at == RU_RIVALS ? L"Rivals" : rush_word(RTX_ICON + (at < RU_RIVALS ? 0 : at - RU_ICON - 1)); }
static const wchar_t *rush_icon_help(const RushFrame *f, unsigned at) {
    static const wchar_t *const book[] = {L"", L"The book of your rivals. Nobody has become one yet.", L"Read about the rivals you have met.", L"Read about the rivals you have met. Somebody new is in the book.", L"Read about the rivals you have met. There is news of them."};
    return at == RU_RIVALS ? book[f->rivals <= RN_CHANGED ? f->rivals : RN_READ] : rush_word(RTX_ICON_HELP + (at < RU_RIVALS ? 0 : at - RU_ICON - 1));
}
static const wchar_t *rush_hint(const RushFrame *f) {
    const unsigned at = f->focus;
    if (f->gate.open) return *f->gate.line ? f->gate.line : L" ";
    if (f->hall.open || f->hall.won) return ph_hint(&f->hall);
    if (f->message[0]) return f->message;
    if (at >= RU_UNIT && at < RU_UNIT + f->units) return rush_data.names[f->unit[at - RU_UNIT].job].help;
    if (at >= RU_PLACE && at < RU_PLACE + 4) return rush_word(RTX_PLACE_HELP + at - RU_PLACE);
    if (at == RU_ROLL) return f->rolls ? rush_word(RTX_ROLL_HELP) : L"These three stay. New battles come with the next victory.";
    if (at == RU_GO) return rush_word(RTX_GO_HELP);
    if (at >= RU_CARD && at < RU_CARD + RUSH_CARDS) return rush_word(at - RU_CARD == f->selected ? RTX_GO_HELP : RTX_SCOUT_HELP);
    if (at >= RU_ICON && at < RU_ICON + RU_ICONS) return rush_icon_help(f, at);
    return rush_word(RTX_CARD_HELP);
}
#include "rush_heads.h"
static void rc_card(RcCanvas *c, const RushFrame *f, unsigned i) {
    const RushCard *card = f->card + i;
    const int big = i == f->selected, y = RC_TOP;
    const RECT art = rush_picture(f->selected, i);
    const int x = art.left - 14, wide = art.right - art.left;
    if (card->map >= rush_data.n_maps) return;
    const RushMap *m = rush_data.maps + card->map;
    char name[12];
    wchar_t s[64];
    rc_blit(c->p, rc_image(big ? "big" : f->focus == RU_CARD + i ? "smallhot" : "small"), x - 26, y - 26);
    rc_text(c, RF_HEAD, x + 32, y + 36, rush_word(big ? RTX_BATTLE : RTX_FIELD), rc_bar, 0);
    snprintf(name, sizeof name, "pl%u", m->place);
    rc_blit(c->p, rc_image(name), x + 8, y + 42);
    const int room = wide - (big ? 58 : 66), full = rc_fits(c, RF_NAME, m->name, room);
    if (m->floor[0]) {
        rc_text(c, full ? RF_NAME : rc_fit(c, m->name, room), x + 84, y + 76, m->name, rc_ink, 0);
        rc_text(c, rc_fit(c, m->floor, room), x + 84, y + 106, m->floor, rc_ink, 0);
    } else if (full) rc_text(c, RF_NAME, x + 84, y + 92, m->name, rc_ink, 0);
    else rc_wrap(c, RF_BODY, x + 84, rc_fits(c, RF_BODY, m->name, room) ? y + 90 : y + 76, room, 30, 2, m->name, rc_ink);
    hd_card(c, f, i);
    const int party = big ? y + 480 : y + 436;
    const int after = rc_text(c, RF_HEAD, x + 18, party, rush_word(RTX_PARTY), rc_ink, 0);
    swprintf(s, 64, L"%u", card->bring);
    rc_text(c, RF_HEAD, x + 30 + after, party, s, rc_ink, 0);
    if (big) rc_text(c, RF_HEAD, x + 398, y + 36, rush_word(RTX_BONUS), rc_bar, 0);
    for (unsigned k = 0; k < RUSH_GOALS; ++k) {
        if (card->goal[k] >= rush_data.n_goals || card->prize[k] >= rush_data.n_prizes) continue;
        const RushPrize *prize = rush_data.prizes + card->prize[k];
        char icon[13] = {0};
        memcpy(icon, prize->icon, 12);
        if (big) {
            const int row = y + 78 + 126 * (int)k;
            rc_blit(c->p, rc_image(icon), x + 382, row - 18);
            const int next = rc_wrap(c, RF_BODY, x + 442, row, 236, 29, 3, rush_data.goals[card->goal[k]].text, rc_ink);
            swprintf(s, 64, f->coins[i][k] ? L"%ls \u00d7%u" : L"%ls", prize->text, f->coins[i][k]);
            rc_text(c, rc_fit(c, s, 236), x + 442, next + 1, s, RC_RGB(150, 84, 16), 0);
        } else rc_blit(c->p, rc_image(icon), x + 70 + 60 * (int)k, y + 442);
    }
    if (big) {
        const int hot = f->focus == RU_GO || f->focus == RU_CARD + i;
        rc_blit(c->p, rc_image(hot ? "gohot" : "go"), x + 380, y + 432);
        rc_blit(c->p, rc_image("swords"), x + 404, y + 434);
        rc_text(c, RF_NAME, x + 474, y + 474, rush_word(RTX_GO), rc_ink, 0);
    }
}
static void rc_plate(RcCanvas *c, int left, int top, int w, int h) {
    for (int g = 5; g; --g) rc_box(c->p, left - g, top - g + 3, w + 2 * g, h + 2 * g, 8 + g, 0, 24);
    rc_box(c->p, left, top, w, h, 8, RC_RGB(222, 217, 207), 255);
}
/* A place for a trait below a soldier: a small stone in the colour of its rank, or its empty setting. */
static void rc_stone(RcCanvas *c, int x, int y, unsigned rank) {
    static const uint32_t ink[4] = {0, RC_RGB(84, 160, 255), RC_RGB(178, 96, 255), RC_RGB(255, 190, 64)};
    for (int v = -10; v <= 10; ++v)
        for (int u = -10; u <= 10; ++u) {
            const int r = abs(u) + abs(v);
            if (r > 10 || x + u < 0 || x + u >= c->w || y + v < 0 || y + v >= c->h) continue;
            uint32_t *d = c->p + (y + v) * c->w + x + u;
            if (r > 8) rc_over(d, RC_RGB(70, 60, 54), rank ? 235 : 120);
            else if (!rank) rc_over(d, RC_RGB(255, 252, 246), 90);
            else { rc_over(d, ink[rank & 3], 255); rc_over(d, v < 0 ? rc_white : 0, (unsigned)(v < 0 ? (u <= 0 ? 110 : 40) : (u > 0 ? 70 : 20))); }
        }
}
static void rc_army(RcCanvas *c, const RushFrame *f) {
    for (unsigned i = 0; i < RUSH_UNITS; ++i) {
        const int x = RC_ROW + RC_CELL * (int)i, y = RC_BOX;
        rc_blit(c->p, rc_image("tile"), x + 6, y + 86);
        if (f->gate.open ? i == f->gate.who : f->focus == RU_UNIT + i) rc_blit(c->p, rc_image("mark"), x - 4, y - 6);
        const int there = i < f->units && !(f->reel && i == f->reel_slot);       /* a new one is still being rolled */
        if (there) {
            const RushUnit *u = f->unit + i;
            char name[12];
            rc_sprite(c->p, rush_body(u->actor, u->family, u->palette, NULL), x + 72, y + 127);
            if (u->element >= 1 && u->element <= 8) {
                snprintf(name, sizeof name, "el%u", u->element);
                rc_blit(c->p, rc_image(name), x + 5, y + 101);
            }
        }
        rc_text(c, RF_NO, x + 8, y + 178, rush_word(RTX_NO), rc_ink, 0);
        rc_digits(c, RF_NUM, x + 125, y + 178, i + 1, 3, there ? rc_ink : RC_RGB(176, 168, 160));
        for (int k = 0; k < 3 && there; ++k) { const RushTrait *t = rush_trait(f->gate.worn[i][k]); rc_stone(c, x + 46 + 26 * k, RC_STONE, t ? t->rank : 0); }
    }
    if (f->focus >= RU_UNIT && f->focus < RU_UNIT + f->units && !f->reel) {
        const unsigned i = f->focus - RU_UNIT;
        const RushUnit *u = f->unit + i;
        const RushName *job = rush_data.names + u->job;
        const wchar_t *class_name = u->sex ? job->her : job->one;
        const int first = rc_width(c, RF_NAME, u->name, (int)wcslen(u->name)), second = rc_width(c, RF_NAME, class_name, (int)wcslen(class_name));
        const int w = first + second + 60;
        int left = RC_ROW + RC_CELL * (int)i + 72 - w / 2;
        if (left < RC_ROW + 4) left = RC_ROW + 4;             /* beside the portrait */
        if (left + w > RC_W - 20) left = RC_W - 20 - w;
        rc_plate(c, left, 796, w, 43);
        rc_text(c, RF_NAME, left + 18, 829, u->name, rc_ink, 0);
        rc_text(c, RF_NAME, left + 42 + first, 829, class_name, RC_RGB(128, 112, 100), 0);
    }
}
/* A strip of the game's paper with a line on it, for the edge of a battle's picture. Its two ends are as far apart as the line is long. */
static void rc_tag(RcCanvas *c, int x, int top, int most, int room, const wchar_t *s, uint32_t ink, int right) {
    const RushImage *plate = rc_image("plate");
    if (!plate || plate->bytes != 4 || plate->h > RC_LEAD_H || (uint64_t)plate->at + plate->w * plate->h * 4u > rush_data.n_pixels) return;
    const unsigned font = rc_fit(c, s, room);
    const int text = rc_width(c, font, s, (int)wcslen(s)), whole = plate->w, w = min(min(max(text + 44, 96), whole), most) & ~1;
    if (right) x += most - w;
    for (unsigned y = 0; y < plate->h; ++y) {
        const uint8_t *from = rush_data.pixels + plate->at + y * plate->w * 4;
        uint32_t *to = c->p + (top + (int)y) * RC_W + x;
        memcpy(to, from, (size_t)w / 2 * 4);
        memcpy(to + w / 2, from + (whole - w / 2) * 4, (size_t)w / 2 * 4);
    }
    rc_text(c, font, x + (w - text) / 2, top + 35, s, ink, 0);
}
/* Other battles for the asking: the game's own sign in a ring of three lights that go out one after the other, the number beside it. */
static float rc_again_at(unsigned k, int end) { return .125f + (float)(k + (end != 0)) / RUSH_ROLLS + (end ? -.024f : .024f); }      /* in turns; a gap at the number */
/* The sign for "without end", a loop lying on its side, around a point. */
static void rc_endless(uint32_t *p, int cx, int cy, uint32_t rgb) {
    enum { N = 96, W = 13, H = 8 };
    float at[N][2];
    for (unsigned i = 0; i < N; ++i) {
        const float t = (float)i / N * 6.2831853f, s = sinf(t), d = 1 + s * s;
        at[i][0] = 10.f * cosf(t) / d; at[i][1] = 13.5f * s * cosf(t) / d;
    }
    for (int y = -H; y <= H; ++y)
        for (int x = -W; x <= W; ++x) {
            float best = 1e9f;
            for (unsigned i = 0; i < N; ++i) { const float u = (float)x - at[i][0], v = (float)y - at[i][1]; best = min(best, u * u + v * v); }
            const float in = min(1.35f + .5f - sqrtf(best), 1.f);
            if (in > 0) rc_over(p + (cy + y) * RC_W + cx + x, rgb, (unsigned)(255 * in));
        }
}
static void rc_again(RcCanvas *c, const RushFrame *f) {
    enum { X = RC_AGAIN_X, Y = RC_AGAIN_Y, R = RC_AGAIN };
    static const uint32_t dark = RC_RGB(34, 26, 20), gold = RC_RGB(255, 204, 104), cream = RC_RGB(255, 240, 200), dead = RC_RGB(112, 98, 82);
    for (int g = 0; g < 7; ++g) rc_arc(c->p, X, Y + 2, 0, (float)(R + 11 - g), 0, 1, dark, 16);
    rc_arc(c->p, X, Y, 0, R - 7, 0, 1, dark, 150);
    if (f->focus == RU_ROLL) rc_blit(c->p, rc_image("ring"), X - 46, Y - 46);
    rc_blit(c->p, rc_image("cycle"), X - 32, Y - 32);
    if (!f->rolls) rc_arc(c->p, X, Y, 0, 31, 0, 1, dark, 150);
    for (unsigned k = 0; k < RUSH_ROLLS; ++k) {
        const float from = rc_again_at(k, 0), to = rc_again_at(k, 1);
        rc_arc(c->p, X, Y, R, 4.5f, from - .006f, to + .006f, dark, 225);
        rc_arc(c->p, X, Y, R, k < f->rolls ? 3 : 2, from, to, k < f->rolls ? gold : dead, k < f->rolls ? 255 : 120);
        if (k < f->rolls) rc_arc(c->p, X, Y, R + .5f, 1, from + .008f, to - .008f, cream, 255);
    }
    const int x = X + 34, y = Y + 34;
    wchar_t s[8];
    swprintf(s, 8, L"%u", (unsigned)f->rolls);
    rc_arc(c->p, x, y, 0, 18, 0, 1, dark, 235);
    rc_arc(c->p, x, y, 16, 1.5f, 0, 1, f->rolls ? gold : dead, 255);
    if (f->rolls == RUSH_ENDLESS) rc_endless(c->p, x, y, rc_white);
    else rc_text(c, RF_TIMES, x + 1, y + 10, s, f->rolls ? rc_white : RC_RGB(170, 158, 146), RC_CENTRE);
    /* its name, in lines as the card below has them */
    const wchar_t *at = rush_word(RTX_ROLL), *line[3] = {at};
    int n[3] = {0}, lines = 0;
    while (*at && lines < 3) {
        const wchar_t *end = at, *cut = NULL;
        for (; *end; ++end) if (*end == L' ' && rc_width(c, RF_SMALL, at, (int)(end - at)) <= 124) cut = end;
        if (rc_width(c, RF_SMALL, at, (int)(end - at)) <= 124 || !cut || lines == 2) cut = end;
        line[lines] = at; n[lines++] = (int)(cut - at);
        at = *cut ? cut + 1 : cut;
    }
    for (int i = 0; i < lines; ++i) rc_text_n(c, RF_SMALL, X + 81, Y + 8 - 13 * (lines - 1) + 26 * i, line[i], n[i], f->rolls ? rc_white : RC_RGB(196, 188, 178), RC_GLOW);
}
int rush_compose(uint32_t *pixels, const RushFrame *f) {
    RcCanvas c;
    wchar_t s[64];
    if (!rc_open(&c, pixels, RC_W, RC_TOTAL)) return 0;
    memset(pixels, 0, (size_t)RC_W * RC_TOTAL * 4);
    rc_blit(pixels, rc_image("base"), 0, 0);
    hd_light(&c);
    static const char *const column[2][2] = {{"column0", "column1"}, {"column2", "column3"}};
    rc_blit(pixels, rc_image(column[f->iron.on != 0][f->rivals != RN_OFF]), RC_COLUMN_X, RC_COLUMN_Y);
    for (unsigned i = 0; i < RUSH_CARDS; ++i) if (i != f->selected) rc_card(&c, f, i);
    rc_card(&c, f, f->selected);
    if (f->focus >= RU_ICON && f->focus < RU_ICON + RU_ICONS) rc_blit(pixels, rc_image("ring"), 131 - 46, 163 + 74 * rush_icon_row(f, f->focus) - 46);
    if (f->rivals == RN_NEW) rc_blit(pixels, rc_image("news"), 131 - 62, 163 + 74 * rush_icon_row(f, RU_RIVALS) - 46);
    if (f->rivals == RN_CHANGED) rc_blit(pixels, rc_image("changed"), 131 - 50, 163 + 74 * rush_icon_row(f, RU_RIVALS) - 44);
    for (unsigned i = 0; i < 4; ++i) {
        const int x = RC_LEFT + RC_PLACE * (int)i, hot = f->focus == RU_PLACE + i;
        const wchar_t *name = rush_word(RTX_PLACE + i);
        if (hot) rc_blit(pixels, rc_image("placehot"), x + 116, 664);
        const int two = rc_width(&c, RF_PLACE, name, (int)wcslen(name)) > 190;
        /* rc_wrap has no glow, so the two lines are cut here. */
        const wchar_t *second = NULL;
        if (two) for (const wchar_t *p = name; *p; ++p) if (*p == L' ' && rc_width(&c, RF_PLACE, name, (int)(p - name)) <= 190) second = p + 1;
        const uint32_t ink = hot ? RC_RGB(232, 226, 216) : RC_RGB(178, 170, 160);
        if (second) {
            rc_text_n(&c, RF_PLACE, x + 130, 703, name, (int)(second - name) - 1, ink, RC_GLOW);
            rc_text(&c, RF_PLACE, x + 130, 738, second, ink, RC_GLOW);
        } else rc_text(&c, RF_PLACE, x + 130, 721, name, ink, RC_GLOW);
    }
    const unsigned value[2] = {f->battles, f->won};
    for (unsigned i = 0; i < 2; ++i) {
        rc_text(&c, RF_LABEL, 1816, 146 + 82 * (int)i, rush_word(RTX_BATTLES + i), rc_white, RC_RIGHT_ALIGN | RC_GLOW);
        rc_number(s, 64, value[i]);
        rc_text(&c, RF_INFO, 1816, 184 + 82 * (int)i, s, rc_white, RC_RIGHT_ALIGN | RC_GLOW);
    }
    if (f->iron.on) {
        /* No other battles for the asking. The battles that were not fought to the end are counted instead. */
        static const uint32_t steel = RC_RGB(190, 208, 232);
        rc_text(&c, RF_LABEL, 1816, 310, L"Retreats", rc_white, RC_RIGHT_ALIGN | RC_GLOW);
        rc_number(s, 64, f->iron.left);
        rc_text(&c, RF_INFO, 1816, 348, s, rc_white, RC_RIGHT_ALIGN | RC_GLOW);
        const int w = rc_width(&c, RF_HEAD, L"Iron Mode", 9) + 36;
        for (int g = 4; g; --g) rc_box(pixels, 1816 - w - g, 390 - g + 2, w + 2 * g, 30 + 2 * g, 5 + g, 0, 26);
        rc_box(pixels, 1816 - w, 390, w, 30, 5, steel, 255);
        rc_box(pixels, 1816 - w + 2, 392, w - 4, 26, 4, RC_RGB(44, 52, 70), 255);
        rc_text(&c, RF_HEAD, 1816 - w + 18, 414, L"Iron Mode", rc_white, 0);
    } else {
        rc_again(&c, f);
    }
    rc_text(&c, RF_LABEL, 1816, 690, rush_word(RTX_FUNDS), rc_white, RC_RIGHT_ALIGN | RC_GLOW);
    const int unit = rc_text(&c, RF_GOTH, 1816, 732, rush_word(RTX_GOTH), rc_gold, RC_RIGHT_ALIGN | RC_GLOW);
    rc_number(s, 64, f->goth);
    rc_text(&c, RF_FUNDS, 1816 - unit - 24, 732, s, rc_gold, RC_RIGHT_ALIGN | RC_GLOW);
    rc_army(&c, f);
    /* Cursors and the name plate keep straight alpha in the strip under the picture. */
    static const char *const part[5] = {"wing", "hand", "plate", "leave", "plate"};
    static const uint16_t at[5] = {10, 210, 410, RC_LEAVE, RC_LEAVE + 80};
    for (unsigned k = 0; k < 5; ++k) {
        const RushImage *im = rc_image(part[k]);
        if (im && im->bytes == 4 && im->h <= RC_HEADS - RC_H - 20 && (uint64_t)im->at + im->w * im->h * 4u <= rush_data.n_pixels)
            for (unsigned y = 0; y < im->h; ++y)
                memcpy(pixels + (RC_H + 10 + y) * RC_W + at[k], rush_data.pixels + im->at + y * im->w * 4, im->w * 4u);
    }
    if (f->focus >= RU_ICON && f->focus < RU_ICON + RU_ICONS) rc_text(&c, RF_NAME, 410 + 40, RC_H + 46, rush_icon_word(f->focus), rc_ink, 0);
    rc_text(&c, RF_NAME, RC_LEAVE + 80 + 40, RC_H + 46, rush_word(RTX_EXIT), rc_ink, 0);
    for (unsigned i = 0; i < RUSH_CARDS; ++i)                    /* the names of leaders */
        if (f->lead[i][0]) rc_tag(&c, RC_LEAD + RC_LEAD_W * (int)i, RC_H + 10, 250, 206, f->lead[i], rc_ink, 0);
    rc_close(&c);
    return 1;
}
/* The help line alone, on a clear background. Returns its width. */
static int rush_compose_line(uint32_t *pixels, const RushFrame *f) {
    RcCanvas c;
    if (!rc_open(&c, pixels, RC_LINE_W, RC_LINE_H)) return 0;
    memset(pixels, 0, (size_t)RC_LINE_W * RC_LINE_H * 4);
    const int w = rc_text(&c, RF_INFO, 6, 46, rush_hint(f), rc_white, RC_GLOW);
    rc_close(&c);
    return w;
}
/* ---- the game's question window (rush_exit.h), clear around it ---- */
static void rq_lay(uint32_t *d, uint32_t c) {
    const unsigned a = c >> 24, o = *d >> 24, all = a * 255 + o * (255 - a);
    uint32_t v = ((all + 127) / 255) << 24;
    if (!a) return;
    for (unsigned s = 0; s < 24; s += 8) v |= (((c >> s & 255) * a * 255 + (*d >> s & 255) * o * (255 - a) + all / 2) / all) << s;
    *d = v;
}
/* One of the game's pictures at a place on the screen. frame: its corners as they are, the middle as often as it takes. */
static void rq_put_on(uint32_t *p, int wide, int tall, const char *name, int x, int y, int w, int h, int frame) {
    const RushImage *im = rc_image(name);
    if (!im || im->bytes != 4 || (uint64_t)im->at + (uint64_t)im->w * im->h * 4 > rush_data.n_pixels) return;
    const uint8_t *px = rush_data.pixels + im->at;
    if (!frame) { w = im->w; h = im->h; }
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int u = !frame || i < 64 ? i : i >= w - 60 ? im->w - w + i : 65, v = !frame || j < 64 ? j : j >= h - 60 ? im->h - h + j : 65;
            uint32_t c;
            if (x + i < 0 || x + i >= wide || y + j < 0 || y + j >= tall || u < 0 || u >= im->w || v < 0 || v >= im->h) continue;
            memcpy(&c, px + ((size_t)v * im->w + (size_t)u) * 4, 4);
            rq_lay(p + (y + j) * wide + x + i, c);
        }
}
static void rq_put(uint32_t *p, const char *name, int x, int y, int w, int h, int frame) { rq_put_on(p, RQ_W, RQ_ALL, name, x - RQ_X, y - RQ_Y, w, h, frame); }
static int rush_compose_ask(uint32_t *p, const RushFrame *f) {
    RcCanvas c;
    if (!rc_open(&c, p, RQ_W, RQ_ALL)) return 0;
    memset(p, 0, (size_t)RQ_W * RQ_ALL * 4);
    /* Its lines, each broken again where it is too long. */
    const wchar_t *line[RQ_LINES];
    int length[RQ_LINES], n = 0;
    const uint32_t ink = RC_RGB(56, 45, 38);
    for (const wchar_t *s = f->question; *s && n < RQ_LINES;) {
        int end = 0, fit = 0;
        while (s[end] && s[end] != L'\n') ++end;
        for (int i = 1; i <= end; ++i)
            if (i == end || s[i] == L' ') { if (fit && rc_width(&c, RF_ASK, s, i) > 1010) break; fit = i; }
        line[n] = s; length[n++] = fit;
        s += fit;
        while (*s == L' ') ++s;
        if (*s == L'\n') ++s;
    }
    const int tall = RQ_TALL + (n > 1 ? n - 1 : 0) * RQ_LINE, top = RQ_END - tall;
    rq_put(p, "ask_win", RQ_LEFT, top, RQ_WIDE, tall, 1);
    rq_put(p, "ask_cap", RQ_LEFT + 37, top + 30, 0, 0, 0);
    rc_text(&c, RF_CAP, RQ_LEFT + 37 + 24 - RQ_X, top + 51 - RQ_Y, f->title, RC_RGB(237, 232, 206), 0);
    for (int i = 0; i < n; ++i) rc_text_n(&c, RF_ASK, RQ_LEFT + 82 - RQ_X, top + 116 + 11 + i * RQ_LINE - RQ_Y, line[i], length[i], ink, 0);
    rq_put(p, "ask_win", RQ_PICK_X, RQ_PICK_Y, RQ_PICK_W, RQ_PICK_H, 1);
    rq_put(p, "ask_bar", RQ_ROW_X, RQ_ROW_Y + (f->no ? RQ_ROW_H : 0) - 4, 0, 0, 0);
    for (int i = 0; i < 2; ++i) rc_text(&c, RF_ASK, RQ_ROW_X + 36 - RQ_X, RQ_ROW_Y + i * RQ_ROW_H + 36 - RQ_Y, f->answer[i], ink, 0);
    rq_put(p, "wing", RQ_X + 10, RQ_Y + RQ_H + 5, 0, 0, 0);
    rq_put(p, "hand", RQ_X + 110, RQ_Y + RQ_H + 5, 0, 0, 0);
    rc_close(&c);
    return 1;
}
/* ---- one picture with everything the roll needs, clear where nothing is ---- */
enum { RA_W = 2048, RA_H = 1300, RA_CELL = 256, RA_CELLS = 520, RA_FOOT = 250 };
typedef struct { short x, y, w, h; } RaPart;
enum { RA_BAND, RA_FLASH, RA_RING, RA_TILE, RA_SPARK, RA_GLINT, RA_SLOT, RA_WORD, RA_LINE, RA_NAME, RA_DARK, RA_SHADE, RA_PARTS };
static const RaPart ra_part[RA_PARTS] = {{0, 0, 960, 214}, {964, 0, 256, 256}, {1224, 0, 128, 128}, {1224, 132, 160, 96}, {1388, 132, 66, 41}, {1460, 132, 32, 32}, {1500, 0, 330, 372},
    {0, 218, 1024, 100}, {0, 322, 1200, 64}, {0, 390, 1200, 64}, {1400, 0, 16, 16}, {1430, 0, 16, 64}};
static inline RaPart ra_cell(unsigned i) { return (RaPart){(short)(i % 8 * RA_CELL), (short)(RA_CELLS + i / 8 * RA_CELL), RA_CELL, RA_CELL}; }
static void ra_picture(uint32_t *p, unsigned part, const char *name) {
    const RushImage *im = rc_image(name);
    const RaPart at = ra_part[part];
    if (!im || im->bytes != 4 || im->w > at.w || im->h > at.h || (uint64_t)im->at + (uint64_t)im->w * im->h * 4u > rush_data.n_pixels) return;
    for (int y = 0; y < im->h; ++y) memcpy(p + (at.y + y) * RA_W + at.x, rush_data.pixels + im->at + y * im->w * 4, im->w * 4u);
}
/* left and top are inside the cell. Clear dots beside the body take its
 * colour, or enlarging it would draw a dark rim. */
static void ra_body(uint32_t *p, unsigned cell, const RushBody *b, const RushPose *s, int left, int top) {
    const RaPart at = ra_cell(cell);
    for (int y = 0; y < s->h; ++y)
        for (int x = 0; x < s->w; ++x) {
            const int u = left + x, v = top + y;
            const uint32_t c = b->colour[s->px[y * s->w + x]];
            if (u < 1 || v < 1 || u >= RA_CELL - 1 || v >= RA_CELL - 1 || !(c >> 24)) continue;
            const uint32_t rgb = RC_RGB(c & 255, c >> 8 & 255, c >> 16 & 255);
            uint32_t *d = p + (at.y + v) * RA_W + at.x + u;
            for (int k = -1; k <= 1; ++k)
                for (int i = -1; i <= 1; ++i) if (!(d[k * RA_W + i] >> 24)) d[k * RA_W + i] = rgb;
            *d = (c & 0xff000000u) | rgb;
        }
}
static void ra_text(uint32_t *p, unsigned part, unsigned font, const wchar_t *one, const wchar_t *two) {
    const RaPart at = ra_part[part];
    uint32_t *line = calloc((size_t)at.w * RC_LINE_H, 4);
    RcCanvas c;
    if (!line) return;
    if (rc_open(&c, line, at.w, RC_LINE_H)) {
        const int a = rc_width(&c, font, one, (int)wcslen(one)), b = *two ? rc_width(&c, font, two, (int)wcslen(two)) + 34 : 0;
        const int x = (at.w - a - b) / 2;
        rc_text(&c, font, x, 46, one, rc_white, RC_GLOW);
        if (b) rc_text(&c, font, x + a + 34, 46, two, rc_gold, RC_GLOW);
        rc_close(&c);
        for (int y = 0; y < at.h; ++y) memcpy(p + (at.y + y) * RA_W + at.x, line + y * at.w, (size_t)at.w * 4);
    }
    free(line);
}
/* Cells: the bodies on the reel, then the unit's walk. */
static int rush_compose_roll(uint32_t *p, const RushFrame *f) {
    static const char *const art[RA_WORD + 1] = {"rl_band", "rl_flash", "rl_ring", "rl_tile", "rl_spark", "rl_glint", "rl_slot", "rl_word"};
    if (f->reel_slot >= RUSH_UNITS) return 0;
    const RushUnit *u = f->unit + f->reel_slot;
    memset(p, 0, (size_t)RA_W * RA_H * 4);
    for (unsigned i = 0; i <= RA_WORD; ++i) ra_picture(p, i, art[i]);
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) p[(ra_part[RA_DARK].y + y) * RA_W + ra_part[RA_DARK].x + x] = 0xff000000u;
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 16; ++x) p[(ra_part[RA_SHADE].y + y) * RA_W + ra_part[RA_SHADE].x + x] = (uint32_t)(238 * (63 - y) * (63 - y) / (63 * 63)) << 24 | RC_RGB(16, 11, 8);
    ra_text(p, RA_LINE, RF_INFO, rush_word(RTX_NEW), L"");
    ra_text(p, RA_NAME, RF_NAME, u->name, u->sex ? rush_data.names[u->job].her : rush_data.names[u->job].one);
    for (unsigned i = 0; i < RUSH_LOOKS; ++i) {
        const RushBody *b = rush_body(f->look[i].actor, f->look[i].family, f->look[i].palette, NULL);
        if (b) ra_body(p, i, b, b->pose, RA_CELL / 2 - b->pose->w / 2, RA_FOOT - b->pose->h);
    }
    const RushBody *w = rush_body(u->actor, u->family, u->palette, NULL);
    for (unsigned k = 0; w && k < w->steps; ++k) {
        const RushPose *first = w->pose + 1, *s = first + k;
        ra_body(p, RUSH_LOOKS + k, w, s, RA_CELL / 2 - first->w / 2 - first->x + s->x, RA_FOOT - first->h - first->y + s->y);
    }
    return 1;
}
unsigned rush_hit(const RushFrame *f, int x, int y) {
    for (unsigned i = 0; i < RU_ICONS; ++i) {
        if (!rush_icon_there(f, RU_ICON + i)) continue;
        const int u = x - 131, v = y - (163 + 74 * rush_icon_row(f, RU_ICON + i));
        if (u * u + v * v <= 34 * 34) return RU_ICON + i;
    }
    if (y >= RC_TOP && y < RC_TOP + RC_TALL)
        for (unsigned i = 0; i < RUSH_CARDS; ++i) {
            const int left = rush_picture(f->selected, i).left - 14, wide = i == f->selected ? RC_BIG : RC_SMALL;
            if (x >= left && x < left + wide)
                return i == f->selected && y >= RC_TOP + 430 && x >= left + 376 && x < left + wide - 8 ? RU_GO : RU_CARD + i;
        }
    if (!f->iron.on && x >= RC_AGAIN_X - RC_AGAIN - 6 && x < RC_AGAIN_X + 200 && y >= RC_AGAIN_Y - RC_AGAIN - 6 && y < RC_AGAIN_Y + RC_AGAIN + 14) return RU_ROLL;
    if (y >= 640 && y < 780 && x >= RC_LEFT && x < RC_LEFT + RC_PLACE * 4) return RU_PLACE + (unsigned)(x - RC_LEFT) / RC_PLACE;
    if (y >= RC_BOX - 4 && x >= RC_ROW && x < RC_ROW + RC_CELL * RUSH_UNITS) return RU_UNIT + (unsigned)(x - RC_ROW) / RC_CELL;
    return RU_NONE;
}
