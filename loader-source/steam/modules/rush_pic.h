/* A small set of picture tools: cut, scale, stretch a frame, shade, lay one
 * picture over another. Dots are red, green, blue, alpha from the low byte up. */
#ifndef RUSH_PIC_H
#define RUSH_PIC_H
#include "rush_face.h"
#include "rush_bc7.h"

typedef struct { int w, h; uint32_t *p; } RiPic;
typedef struct { int w, h; uint8_t *a; } RiMask;
typedef struct { uint8_t *p; size_t n; } RiFile;
#define RI_INK(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

static inline RiPic ri_new(int w, int h) { RiPic a = {w, h, w > 0 && h > 0 && w <= 8192 && h <= 8192 ? calloc((size_t)w * h, 4) : NULL}; return a; }
static inline void ri_free(RiPic *a) { free(a->p); a->p = NULL; }
static inline RiMask rm_new(int w, int h) { RiMask m = {w, h, calloc((size_t)w * h, 1)}; return m; }
static inline uint32_t ri_mix(uint32_t under, uint32_t over) {
    const unsigned a = over >> 24, b = under >> 24;
    if (a == 255 || !b) return a ? over : under;
    if (!a) return under;
    const unsigned whole = a * 255 + b * (255 - a);
    uint32_t out = (whole + 127) / 255 << 24;
    for (unsigned s = 0; s < 24; s += 8) out |= ((over >> s & 255) * a * 255 + (under >> s & 255) * b * (255 - a) + whole / 2) / whole << s;
    return out;
}
static inline void ri_over(RiPic *d, const RiPic *s, int x, int y) {
    if (!d->p || !s->p) return;
    for (int j = y < 0 ? -y : 0; j < s->h && y + j < d->h; ++j)
        for (int i = x < 0 ? -x : 0; i < s->w && x + i < d->w; ++i) { uint32_t *q = d->p + (size_t)(y + j) * d->w + x + i; *q = ri_mix(*q, s->p[(size_t)j * s->w + i]); }
}
static inline void ri_put(RiPic *d, const RiPic *s, int x, int y) {
    for (int j = 0; j < s->h && d->p && s->p; ++j)
        for (int i = 0; i < s->w; ++i) if (x + i >= 0 && x + i < d->w && y + j >= 0 && y + j < d->h) d->p[(size_t)(y + j) * d->w + x + i] = s->p[(size_t)j * s->w + i];
}
static inline void ri_ink(RiPic *d, const RiMask *m, int x, int y, uint32_t rgb, unsigned a) {
    for (int j = 0; j < m->h && d->p && m->a; ++j)
        for (int i = 0; i < m->w; ++i) {
            if (x + i < 0 || x + i >= d->w || y + j < 0 || y + j >= d->h || !m->a[(size_t)j * m->w + i]) continue;
            uint32_t *q = d->p + (size_t)(y + j) * d->w + x + i;
            *q = ri_mix(*q, (rgb & 0xffffff) | (m->a[(size_t)j * m->w + i] * a + 127) / 255 << 24);
        }
}
static inline void ri_box(RiPic *d, int x, int y, int w, int h, uint32_t ink) {
    for (int j = y; j < y + h && d->p; ++j) for (int i = x; i < x + w; ++i) if (i >= 0 && i < d->w && j >= 0 && j < d->h) d->p[(size_t)j * d->w + i] = ri_mix(d->p[(size_t)j * d->w + i], ink);
}
/* Lanczos weights for one direction. Nothing outside the cut-out is used. */
typedef struct { int *from, *count; int *weight; int most; } RiTaps;
static inline int ri_taps(RiTaps *t, float at, float size, int full, int out) {
    const float scale = size / (float)out, wide = scale > 1 ? scale : 1, reach = 3 * wide;
    t->most = (int)reach * 2 + 3;
    t->from = malloc((size_t)out * sizeof(int)); t->count = malloc((size_t)out * sizeof(int)); t->weight = malloc((size_t)out * t->most * sizeof(int));
    if (!t->from || !t->count || !t->weight) return 0;
    const int low = at > 0 ? (int)at : 0, high = at + size + .999f < (float)full ? (int)(at + size + .999f) : full;
    for (int i = 0; i < out; ++i) {
        const float mid = at + ((float)i + .5f) * scale;
        int a = (int)(mid - reach + .5f), b = (int)(mid + reach + .5f), n = 0;
        float sum = 0, w[512];
        if (mid - reach + .5f < (float)low) a = low;
        if (b > high) b = high;
        for (int k = a; k < b && n < t->most && n < 512; ++k) {
            const float x = ((float)k + .5f - mid) / wide, q = x * 3.14159265f;
            w[n] = x > -1e-5f && x < 1e-5f ? 1 : x <= -3 || x >= 3 ? 0 : 3 * sinf(q) * sinf(q / 3) / (q * q);
            sum += w[n++];
        }
        t->from[i] = a; t->count[i] = n;
        for (int k = 0; k < n; ++k) t->weight[(size_t)i * t->most + k] = (int)lrintf(w[k] / sum * 65536);
    }
    return 1;
}
static inline void ri_taps_free(RiTaps *t) { free(t->from); free(t->count); free(t->weight); }
static inline uint32_t ri_clip(const int *v) {
    uint32_t out = 0;
    for (int c = 0; c < 4; ++c) { int k = (v[c] + 32768) >> 16; out |= (uint32_t)(k < 0 ? 0 : k > 255 ? 255 : k) << 8 * c; }
    return out;
}
/* A cut-out of a picture at another size. */
static inline RiPic ri_scale(const RiPic *s, float x, float y, float cw, float ch, int w, int h) {
    RiPic out = ri_new(w, h);
    RiTaps across = {0}, down = {0};
    uint32_t *mid = NULL;
    if (!s->p || !out.p) { ri_free(&out); return out; }
    if (ri_taps(&across, x, cw, s->w, w) && ri_taps(&down, y, ch, s->h, h) && (mid = malloc((size_t)w * s->h * 4))) {
        const int first = down.from[0], last = down.from[h - 1] + down.count[h - 1];
        uint32_t *line = malloc((size_t)s->w * 4);
        for (int j = first; line && j < last; ++j) {
            const uint32_t *p = s->p + (size_t)j * s->w;
            for (int i = 0; i < s->w; ++i) {
                const unsigned a = p[i] >> 24;
                line[i] = a == 255 ? p[i] : a ? a << 24 | ((p[i] >> 16 & 255) * a + 127) / 255 << 16 | ((p[i] >> 8 & 255) * a + 127) / 255 << 8 | ((p[i] & 255) * a + 127) / 255 : 0;
            }
            for (int i = 0; i < w; ++i) {
                int v[4] = {0};
                const int *t = across.weight + (size_t)i * across.most;
                for (int k = 0; k < across.count[i]; ++k) { const uint32_t c = line[across.from[i] + k]; v[0] += t[k] * (int)(c & 255); v[1] += t[k] * (int)(c >> 8 & 255); v[2] += t[k] * (int)(c >> 16 & 255); v[3] += t[k] * (int)(c >> 24); }
                mid[(size_t)j * w + i] = ri_clip(v);
            }
        }
        free(line);
        for (int j = 0; line && j < h; ++j) {
            const int *t = down.weight + (size_t)j * down.most;
            for (int i = 0; i < w; ++i) {
                int v[4] = {0};
                for (int k = 0; k < down.count[j]; ++k) { const uint32_t c = mid[(size_t)(down.from[j] + k) * w + i]; v[0] += t[k] * (int)(c & 255); v[1] += t[k] * (int)(c >> 8 & 255); v[2] += t[k] * (int)(c >> 16 & 255); v[3] += t[k] * (int)(c >> 24); }
                uint32_t c = ri_clip(v);
                const unsigned a = c >> 24;
                if (a && a < 255) { uint32_t q = a << 24; for (unsigned b = 0; b < 24; b += 8) { const unsigned z = (c >> b & 255) * 255 / a; q |= (z > 255 ? 255 : z) << b; } c = q; }
                out.p[(size_t)j * w + i] = c;
            }
        }
    }
    free(mid); ri_taps_free(&across); ri_taps_free(&down);
    return out;
}
static inline RiPic ri_size(const RiPic *s, int w, int h) { return ri_scale(s, 0, 0, (float)s->w, (float)s->h, w, h); }
/* Stretch a frame: its borders keep their size. */
static inline RiPic ri_nine(const RiPic *s, int x, int y, int sw, int sh, int w, int h, int l, int t, int r, int b) {
    RiPic out = ri_new(w, h);
    const int xs[4] = {0, l, sw - r, sw}, ys[4] = {0, t, sh - b, sh}, xd[4] = {0, l, w - r, w}, yd[4] = {0, t, h - b, h};
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            RiPic part = ri_scale(s, (float)(x + xs[i]), (float)(y + ys[j]), (float)(xs[i + 1] - xs[i]), (float)(ys[j + 1] - ys[j]), xd[i + 1] - xd[i], yd[j + 1] - yd[j]);
            ri_put(&out, &part, xd[i], yd[j]);
            ri_free(&part);
        }
    return out;
}
static inline RiMask rm_rounded(int w, int h, int r) {
    RiMask m = rm_new(w, h);
    for (int j = 0; j < h && m.a; ++j)
        for (int i = 0; i < w; ++i) {
            unsigned in = 0;
            for (int k = 0; k < 16; ++k) {
                const float x = (float)i + ((float)(k % 4) + .5f) / 4, y = (float)j + ((float)(k / 4) + .5f) / 4;
                const float dx = x < (float)r ? (float)r - x : x > (float)(w - r) ? x - (float)(w - r) : 0, dy = y < (float)r ? (float)r - y : y > (float)(h - r) ? y - (float)(h - r) : 0;
                in += dx * dx + dy * dy <= (float)(r * r);
            }
            m.a[(size_t)j * w + i] = (uint8_t)(in * 255 / 16);
        }
    return m;
}
static inline void rm_blur(RiMask *m, float soft) {
    const int reach = (int)(soft * 3 + .99f);
    float w[128], sum = 0;
    uint8_t *mid = malloc((size_t)m->w * m->h);
    if (mid && m->a && reach > 0 && reach < 60) {
        for (int k = -reach; k <= reach; ++k) sum += w[k + reach] = expf(-(float)(k * k) / (2 * soft * soft));
        for (int k = 0; k <= 2 * reach; ++k) w[k] /= sum;
        for (int j = 0; j < m->h; ++j) for (int i = 0; i < m->w; ++i) { float v = 0; for (int k = -reach; k <= reach; ++k) if (i + k >= 0 && i + k < m->w) v += w[k + reach] * m->a[(size_t)j * m->w + i + k]; mid[(size_t)j * m->w + i] = (uint8_t)(v + .5f); }
        for (int j = 0; j < m->h; ++j) for (int i = 0; i < m->w; ++i) { float v = 0; for (int k = -reach; k <= reach; ++k) if (j + k >= 0 && j + k < m->h) v += w[k + reach] * mid[(size_t)(j + k) * m->w + i]; m->a[(size_t)j * m->w + i] = (uint8_t)(v + .5f); }
    }
    free(mid);
}
/* Every dot takes the strongest value up to `reach` dots away, both ways. */
static inline void rm_grow(RiMask *m, int reach) {
    uint8_t *mid = malloc((size_t)m->w * m->h);
    if (mid && m->a) {
        for (int j = 0; j < m->h; ++j) for (int i = 0; i < m->w; ++i) { uint8_t v = 0; for (int k = -reach; k <= reach; ++k) if (i + k >= 0 && i + k < m->w && m->a[(size_t)j * m->w + i + k] > v) v = m->a[(size_t)j * m->w + i + k]; mid[(size_t)j * m->w + i] = v; }
        for (int j = 0; j < m->h; ++j) for (int i = 0; i < m->w; ++i) { uint8_t v = 0; for (int k = -reach; k <= reach; ++k) if (j + k >= 0 && j + k < m->h && mid[(size_t)(j + k) * m->w + i] > v) v = mid[(size_t)(j + k) * m->w + i]; m->a[(size_t)j * m->w + i] = v; }
    }
    free(mid);
}
static inline RiMask rm_copy(const RiMask *m) { RiMask c = rm_new(m->w, m->h); if (c.a && m->a) memcpy(c.a, m->a, (size_t)m->w * m->h); return c; }
/* A picture with a soft shadow under it. */
static inline void ri_shadowed(RiPic *d, const RiPic *s, int x, int y, float soft, int drop, unsigned a) {
    if (!s->p) return;
    RiMask m = rm_new(s->w + 24, s->h + 24);
    for (int j = 0; j < s->h && m.a; ++j) for (int i = 0; i < s->w; ++i) m.a[(size_t)(j + 12) * m.w + i + 12] = (uint8_t)((s->p[(size_t)j * s->w + i] >> 24) * a / 255);
    rm_blur(&m, soft);
    ri_ink(d, &m, x - 12, y - 12 + drop, 0, 255);
    ri_over(d, s, x, y);
    free(m.a);
}

/* ---- pictures inside the game's archives ---- */
static inline RiFile ri_file(const wchar_t *path) { RiFile f = {0}; f.p = rf_open(path, &f.n); return f; }
static inline RiFile ri_entry(RiFile f, unsigned i) {
    if (f.n < 12 || memcmp(f.p, "pakd", 4)) return (RiFile){0};
    const unsigned count = rf_u32(f.p + 4);
    if (i >= count || count > 65536 || 12 + 4ull * count > f.n) return (RiFile){0};
    const size_t from = rf_u32(f.p + 8 + 4 * i), to = i + 1 < count && rf_u32(f.p + 12 + 4 * i) <= from ? f.n : rf_u32(f.p + 12 + 4 * i);
    return from < to && to <= f.n ? (RiFile){f.p + from, to - from} : (RiFile){0};
}
/* A named picture in one part ("ARC") of a menu file. */
static inline RiFile ri_named(RiFile f, const char *name) {
    if (f.n < 64 || memcmp(f.p, "ARC", 4)) return (RiFile){0};
    const unsigned n = rf_u16(f.p + 6), m = rf_u16(f.p + 8);
    size_t at = (48 + 4 * (size_t)m + 31) & ~(size_t)31;
    for (unsigned i = 0; i < n && at + 24 <= f.n; ++i) {
        const unsigned index = rf_u16(f.p + at + 6), length = f.p[at + 14];
        if (at + 20 + length > f.n) break;
        if (!memcmp(f.p + at, "tex", 4) && length > strlen(name) && !strcmp((const char *)f.p + at + 20, name) && index < m) {
            const size_t body = rf_u32(f.p + 48 + 4 * index);
            if (body + 8 > f.n) break;
            const size_t size = rf_u32(f.p + body), head = rf_u32(f.p + body + 4);
            return size <= f.n && body + head <= f.n - size ? (RiFile){f.p + body + head, size} : (RiFile){0};
        }
        at += (20 + (size_t)length + 31) & ~(size_t)31;
    }
    return (RiFile){0};
}
/* Unpacks a texture, or the part of it that is asked for (w = 0: all of it). */
static inline RiPic ri_unpack(RiFile t, int x, int y, int w, int h) {
    RsPart p = {0};
    const char *name;
    if (!t.p || !rs_texture(t.p, t.n, &p, &name) || t.p[0x10] != 13 || !rs_blocks(&p, 13)) return (RiPic){0};
    if (!w) { x = y = 0; w = (int)p.w; h = (int)p.h; }
    if (x < 0 || y < 0 || x + w > (int)p.w || y + h > (int)p.h) return (RiPic){0};
    RiPic out = ri_new(w, h);
    for (int by = y / 4; out.p && by * 4 < y + h; ++by)
        for (int bx = x / 4; bx * 4 < x + w; ++bx) {
            uint32_t c[16];
            rb_decode(p.data + (size_t)by * p.row + (size_t)bx * 16, c);
            for (int k = 0; k < 16; ++k) { const int u = bx * 4 + k % 4 - x, v = by * 4 + k / 4 - y; if (u >= 0 && u < w && v >= 0 && v < h) out.p[(size_t)v * w + u] = c[k]; }
        }
    return out;
}
#endif
