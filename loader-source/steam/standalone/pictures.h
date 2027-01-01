/* Pictures drawn from the game's own pictures. The recipes are described in the editor's pictures.py, which draws the same
 * way; both have to come to exactly the same bytes. One picture lies on the table, finished ones go to the end of the file.
 * Nothing in here trusts the package: every number is checked. */
#ifndef STANDALONE_PICTURES_H
#define STANDALONE_PICTURES_H
#include "store.h"
#include "../modules/rush_bc7.h"

enum { SP_TEXTURE = 1, SP_POSE, SP_PICK, SP_COLOURS, SP_WARM, SP_OVER, SP_UNDER, SP_PAINT, SP_DOTS, SP_BLOCKS };
enum { SP_MOST = 1024, SP_NOTHING = 65535 };                    /* dots across or down */
typedef struct { uint8_t c[4]; } SpDot;
typedef struct {
    SpDot *dots, *stock;                                        /* the picture; as it came from the game */
    size_t width, height, stock_width, stock_height;
    const uint8_t *blocks;                                      /* the game's own blocks of it */
} SpTable;

/* ---- packing 4 x 4 dots (BC7) ---- */
static const uint8_t sp_weights[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
static unsigned sp_far(const uint8_t *a, const uint8_t *b, unsigned channels) {
    unsigned sum = 0;
    for (unsigned i = 0; i < channels; ++i) { const int d = a[i] - b[i]; sum += (unsigned)(d * d); }
    return sum;
}
static SpDot sp_end(const double *v) {
    SpDot chosen = {{0}};
    double best = 1e20;
    for (int bit = 0; bit < 2; ++bit) {
        SpDot q;
        double error = (v[3] < 0.5 && bit) || (v[3] > 254.5 && !bit) ? 1e6 : 0.0;
        for (unsigned c = 0; c < 4; ++c) {
            const double half = (v[c] - bit) / 2;
            int n = (int)half;                                  /* rounded as Python does it: halves to the even number */
            if (half - n > 0.5 || (half - n == 0.5 && (n & 1))) ++n;
            q.c[c] = (uint8_t)(2 * (n > 127 ? 127 : n) + bit);
            const double d = q.c[c] - v[c];
            error += d * d;
        }
        if (error < best || (error == best && memcmp(q.c, chosen.c, 4) < 0)) { best = error; chosen = q; }
    }
    return chosen;
}
static void sp_encode(uint8_t *out, const SpDot p[16]) {        /* one line of colours, sixteen steps */
    double v[2][4], t, s;
    SpDot from = p[0], ends[2], fit[2] = {0};
    unsigned best = ~0u, selected[16] = {0};
    int empty = 1;
    for (int i = 0; i < 16; ++i) for (int c = 0; c < 4; ++c) if (p[i].c[c]) empty = 0;
    if (empty) { memset(out, 0, 16); out[0] = 64; return; }
    for (int k = 0; k < 2; ++k) {
        unsigned most = 0, at = 0;
        for (unsigned i = 0; i < 16; ++i) { const unsigned d = sp_far(p[i].c, from.c, 4); if (d > most) { most = d; at = i; } }
        from = p[at];
        for (int c = 0; c < 4; ++c) v[k][c] = from.c[c];
    }
    for (int pass = 0; pass < 4; ++pass) {
        SpDot steps[16];
        unsigned error = 0, chosen[16];
        double aa = 0, bb = 0, ab = 0, xa[4] = {0}, xb[4] = {0};
        ends[0] = sp_end(v[0]);
        ends[1] = sp_end(v[1]);
        for (int i = 0; i < 16; ++i) for (int c = 0; c < 4; ++c)
            steps[i].c[c] = (uint8_t)(((64 - sp_weights[i]) * ends[0].c[c] + sp_weights[i] * ends[1].c[c] + 32) / 64);
        for (int i = 0; i < 16; ++i) {
            unsigned least = ~0u;
            for (unsigned k = 0; k < 16 && least; ++k) { const unsigned d = sp_far(p[i].c, steps[k].c, 4); if (d < least) { least = d; chosen[i] = k; } }
            error += least;
        }
        if (error < best) { best = error; fit[0] = ends[0]; fit[1] = ends[1]; memcpy(selected, chosen, sizeof selected); }
        if (!error) break;
        for (int i = 0; i < 16; ++i) {
            t = sp_weights[chosen[i]] / 64.0;
            s = 1 - t;
            aa += s * s; bb += t * t; ab += s * t;
            for (int c = 0; c < 4; ++c) { xa[c] += s * p[i].c[c]; xb[c] += t * p[i].c[c]; }
        }
        const double det = aa * bb - ab * ab;
        if (det < 1e-8) break;
        for (int c = 0; c < 4; ++c) {
            const double a = (bb * xa[c] - ab * xb[c]) / det, b = (aa * xb[c] - ab * xa[c]) / det;
            v[0][c] = a < 0 ? 0 : a > 255 ? 255 : a;
            v[1][c] = b < 0 ? 0 : b > 255 ? 255 : b;
        }
    }
    const int turn = selected[0] >= 8;
    uint64_t low = 64, high = fit[!turn].c[0] & 1;
    for (int c = 0, shift = 7; c < 4; ++c) for (int e = 0; e < 2; ++e, shift += 7) low |= (uint64_t)(fit[e ^ turn].c[c] >> 1) << shift;
    low |= (uint64_t)(fit[turn].c[0] & 1) << 63;
    for (int i = 0; i < 16; ++i) high |= (uint64_t)(turn ? 15 - selected[i] : selected[i]) << (i ? 4 * i : 1);
    memcpy(out, &low, 8);
    memcpy(out + 8, &high, 8);
}
/* The line between two ends in four steps; the numbers of the steps go where the format wants them. */
static uint32_t sp_quarter(uint8_t a[3], uint8_t b[3], const uint8_t (*p)[3], unsigned channels) {
    static const uint8_t weights[4] = {0, 21, 43, 64};
    uint8_t steps[4][3];
    unsigned chosen[16];
    uint32_t bits;
    for (int i = 0; i < 4; ++i) for (unsigned c = 0; c < channels; ++c) steps[i][c] = (uint8_t)(((64 - weights[i]) * a[c] + weights[i] * b[c] + 32) / 64);
    for (int i = 0; i < 16; ++i) {
        unsigned least = ~0u;
        for (unsigned k = 0; k < 4; ++k) { const unsigned d = sp_far(p[i], steps[k], channels); if (d < least) { least = d; chosen[i] = k; } }
    }
    if (chosen[0] >= 2) {
        for (unsigned c = 0; c < channels; ++c) { const uint8_t swap = a[c]; a[c] = b[c]; b[c] = swap; }
        for (int i = 0; i < 16; ++i) chosen[i] = 3 - chosen[i];
    }
    bits = chosen[0];
    for (int i = 1; i < 16; ++i) bits |= (uint32_t)chosen[i] << (2 * i - 1);
    return bits;
}
static void sp_encode_clear(uint8_t *out, const SpDot p[16]) {  /* opacity has steps of its own */
    uint8_t rgb[16][3], alpha[16][3] = {{0}}, a[3], b[3], low[3] = {255}, high[3] = {0}, from[3];
    int first = -1;
    for (int i = 0; i < 16; ++i) {
        memcpy(rgb[i], p[i].c, 3);
        alpha[i][0] = p[i].c[3];
        if (p[i].c[3] < low[0]) low[0] = p[i].c[3];
        if (p[i].c[3] > high[0]) high[0] = p[i].c[3];
        if (first < 0 && p[i].c[3] > 16) first = i;
    }
    if (high[0] - low[0] < 64) { sp_encode(out, p); return; }
    memcpy(from, rgb[first], 3);
    for (int k = 0; k < 2; ++k) {
        unsigned most = 0;
        int at = -1;
        for (int i = first; i < 16; ++i) if (p[i].c[3] > 16) { const unsigned d = sp_far(rgb[i], from, 3); if (at < 0 || d > most) { most = d; at = i; } }
        memcpy(from, rgb[at], 3);
        memcpy(k ? b : a, from, 3);
    }
    const uint64_t colours = sp_quarter(a, b, rgb, 3), opacity = sp_quarter(low, high, alpha, 1);
    unsigned __int128 bits = 1 << 5;
    for (int c = 0; c < 3; ++c) bits |= (unsigned __int128)((a[c] >> 1) | (b[c] >> 1) << 7) << (8 + 14 * c);
    bits |= (unsigned __int128)low[0] << 50 | (unsigned __int128)high[0] << 58 | (unsigned __int128)colours << 66 | (unsigned __int128)opacity << 97;
    memcpy(out, &bits, 16);
}

/* ---- the steps ---- */
static int sp_new(SpTable *t, size_t width, size_t height) {    /* an empty picture on the table; 0: no memory */
    SpDot *dots = calloc(width * height, sizeof *dots);
    if (!dots) return 0;
    free(t->dots);
    t->dots = dots; t->width = width; t->height = height;
    return 1;
}
static void sp_clean(SpTable *t) { free(t->dots); free(t->stock); t->dots = t->stock = NULL; }
static int sp_texture(SpTable *t, const uint8_t *blocks, size_t width, size_t height) {
    SpDot *stock = malloc(width * height * sizeof *stock);
    if (!stock || !sp_new(t, width, height)) { free(stock); return 0; }
    for (size_t y = 0; y < height; y += 4) for (size_t x = 0; x < width; x += 4) {
        uint32_t dots[16];
        rb_decode(blocks + y * width + 4 * x, dots);
        for (size_t j = 0; j < 4; ++j) memcpy(stock + (y + j) * width + x, dots + 4 * j, 16);
    }
    memcpy(t->dots, stock, width * height * sizeof *stock);
    free(t->stock);
    t->stock = stock; t->stock_width = width; t->stock_height = height;
    t->blocks = blocks;
    return 1;
}
static int sp_cell(const uint8_t *cell, int out[6]) {           /* x, y, width, height, and where in the sheet; 0: an empty part */
    for (int i = 0; i < 6; ++i) out[i] = i < 2 ? (int16_t)(cell[2 * i] | cell[2 * i + 1] << 8) : cell[2 * i] | cell[2 * i + 1] << 8;
    return out[2] && out[3];
}
/* 1 drawn, 0 no memory, -1 does not fit. parts: flag, count, 4 bytes, then the parts of the figure (checked by the caller). */
static int sp_pose(SpTable *t, const uint8_t *sheet, size_t across, size_t down, unsigned bits, const uint8_t *parts, const uint8_t *colours) {
    int left = INT32_MAX, top = INT32_MAX, right = INT32_MIN, bottom = INT32_MIN, c[6];
    for (int i = 0; i < parts[1]; ++i) if (sp_cell(parts + 6 + 12 * i, c)) {
        if ((size_t)(c[4] + c[2]) > across || (size_t)(c[5] + c[3]) > down) return -1;
        left = min(left, c[0]); top = min(top, c[1]);
        right = max(right, c[0] + c[2]); bottom = max(bottom, c[1] + c[3]);
    }
    if (left == INT32_MAX || right - left > SP_MOST || bottom - top > SP_MOST) return -1;
    if (!sp_new(t, (size_t)(right - left), (size_t)(bottom - top))) return 0;
    for (int i = 0; i < parts[1]; ++i) if (sp_cell(parts + 6 + 12 * i, c))
        for (int y = 0; y < c[3]; ++y) for (int x = 0; x < c[2]; ++x) {
            const size_t from = (size_t)(c[5] + y) * across + (size_t)(c[4] + x);
            const unsigned index = bits == 8 ? sheet[from] : sheet[from / 2] >> (4 * (from & 1)) & 15;
            if (index) memcpy(t->dots[(size_t)(c[1] - top + y) * t->width + (size_t)(c[0] - left + x)].c, colours + 4 * index, 4);
        }
    return 1;
}
static unsigned sp_u16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static int sp_pick(SpTable *t, size_t width, size_t height, const uint8_t *columns, const uint8_t *rows) {
    SpTable old = *t;
    t->dots = NULL;
    if (!sp_new(t, width, height)) { t->dots = old.dots; return 0; }
    for (size_t y = 0; y < height; ++y) {
        const unsigned row = sp_u16(rows + 2 * y);
        if (row < old.height) for (size_t x = 0; x < width; ++x) {
            const unsigned column = sp_u16(columns + 2 * x);
            if (column < old.width) t->dots[y * width + x] = old.dots[row * old.width + column];
        }
    }
    free(old.dots);
    return 1;
}
static uint8_t sp_byte(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static void sp_colours(SpTable *t, const uint8_t *from, const uint8_t *to, const uint8_t *which, size_t count) {
    SpDot last = {{0}}, made = {{0}};
    for (size_t i = 0; i < t->width * t->height; ++i) {
        SpDot *p = &t->dots[i];
        if (!p->c[3]) continue;
        if (memcmp(p, &last, 4)) {
            unsigned least = ~0u, best = 0;
            for (size_t k = 0; k < count; ++k) { const unsigned d = sp_far(from + 4 * which[k], p->c, 3); if (d < least) { least = d; best = which[k]; } }
            last = made = *p;
            for (int c = 0; c < 3; ++c) made.c[c] = sp_byte(p->c[c] + to[4 * best + (unsigned)c] - from[4 * best + (unsigned)c]);
        }
        *p = made;
    }
}
static void sp_warm(SpTable *t) {
    for (size_t i = 0; i < t->width * t->height; ++i) {
        uint8_t *c = t->dots[i].c;
        const int r = c[0], g = c[1], b = c[2], warm = r - b;
        if (c[3] && warm >= 8) { c[0] = sp_byte(b - warm / 2); c[1] = sp_byte(r + warm / 3); c[2] = sp_byte(g + warm / 2); }
    }
}
static void sp_over(SpTable *t, const uint8_t *own, int on_top) {
    for (size_t i = 0; i < t->width * t->height; ++i, own += 4) {
        const uint8_t *back = on_top ? t->dots[i].c : own, *front = on_top ? own : t->dots[i].c;
        SpDot out;
        if (front[3]) {
            const unsigned under = back[3] * (255u - front[3]), above = front[3] * 255u, total = under + above;
            for (int c = 0; c < 3; ++c) out.c[c] = (uint8_t)((back[c] * under + front[c] * above + total / 2) / total);
            out.c[3] = (uint8_t)((total + 127) / 255);
        } else memcpy(out.c, back, 4);
        t->dots[i] = out;
    }
}
static void sp_blocks(const SpTable *t, unsigned kind, uint8_t *out) {
    SpDot last[16], block[16];
    int filled = 0;
    for (size_t y = 0; y < t->height; y += 4) for (size_t x = 0; x < t->width; x += 4, out += 16) {
        int unchanged = kind == 1;
        for (size_t i = 0; i < 16; ++i) {
            const size_t at = (y + i / 4) * t->width + x + i % 4;
            block[i] = t->dots[at];
            if (kind != 2 && !block[i].c[3]) block[i] = (SpDot){{0}};
            if (unchanged && (t->stock[at].c[3] || block[i].c[3]) && memcmp(&t->stock[at], &block[i], 4)) unchanged = 0;
        }
        if (unchanged) memcpy(out, t->blocks + y * t->width + 4 * x, 16);
        else if (filled && !memcmp(last, block, sizeof last)) memcpy(out, out - 16, 16);
        else if (kind == 2) sp_encode_clear(out, block);
        else sp_encode(out, block);
        memcpy(last, block, sizeof last);
        filled = !unchanged;
    }
}
#endif
