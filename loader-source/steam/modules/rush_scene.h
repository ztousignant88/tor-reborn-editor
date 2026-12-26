/* Pictures of the three battlefields, drawn from the game's own map files the
 * moment they are needed. A helper thread reads the file; the graphics thread
 * then draws the map once into a texture the card shows. */
#ifndef RUSH_SCENE_H
#define RUSH_SCENE_H
#include "rush_files.h"
#include <math.h>

typedef struct { float pos[3], normal[3]; uint8_t colour[4]; float uv[2]; } RsVertex;   /* the game's own layout */
_Static_assert(sizeof(RsVertex) == 36, "map vertex");
enum { RS_DECOR = 24, RS_WIDE = 1408, RS_HIGH = 832 };   /* four times the largest picture, rounded up */
typedef struct { unsigned type, w, h, row, bc1, first, count; const uint8_t *data; } RsPart;
typedef struct {
    unsigned seq, n_parts, n_vertices, n_marks;
    RsPart part[RS_DECOR + 1];                            /* the ground first, then plants, rocks, barrels */
    RsVertex *vertex;
    float box[4];                                         /* left, top, right, bottom on the picture plane */
    uint8_t *store;
} RsScene;
enum { RS_GATE = RUSH_CARDS, RS_SLOTS };                   /* the three battles, and the ruin of the Chaos Gate */
static struct { volatile LONG seq[RS_SLOTS]; RsScene *volatile inbox[RS_SLOTS]; } rs_mail;

static const float RS_SIN = .5f, RS_COS = .8660254f, RS_SIDE = .70710678f, RS_STEP = .40824829f;
static void rs_free(RsScene *s) { if (s) { free(s->vertex); free(s->store); free(s); } }
static void rs_point(RsVertex *v, float x, float y, float z, float u, float w, uint32_t colour) {
    *v = (RsVertex){{x, y, z}, {0, 1, 0}, {0}, {u, w}};
    memcpy(v->colour, &colour, 4);
}
/* "btx": width, height, row bytes, format, where the pixels start, name. */
static int rs_texture(const uint8_t *d, size_t n, RsPart *p, const char **name) {
    if (n < 0x34 || memcmp(d, "btx\0\3\1", 6)) return 0;
    const unsigned format = d[0x10], at = rf_u32(d + 0x18), title = rf_u32(d + 0x24);
    p->w = rf_u16(d + 8); p->h = rf_u16(d + 10); p->row = rf_u32(d + 12); p->bc1 = format == 7;
    const uint64_t rows = format >= 7 && format <= 13 ? (p->h + 3u) / 4 : p->h, bytes = rows * p->row;
    if (title >= n || !memchr(d + title, 0, n - title) || at > n || bytes > n - at || !p->w || !p->h) return 0;
    p->data = d + at;
    *name = (const char *)d + title;
    /* Returns the whole length; the caller checks the format it can use. */
    return (int)(at + bytes);
}
static int rs_blocks(const RsPart *p, unsigned format) {
    return (format == 13 || format == 7) && !(p->w & 3) && !(p->h & 3) && p->row >= p->w / 4 * (format == 7 ? 8u : 16u);
}
static void rs_read(RsScene *out, const uint8_t *pack, size_t n, const RushCard *card) {
    if (n < 64 || memcmp(pack, "pakd", 4)) return;
    const unsigned entries = rf_u32(pack + 4);
    if (!entries || entries > 64 || 12 + 8ull * entries > n) return;
    const uint32_t from = rf_u32(pack + 8), to = rf_u32(pack + 12);
    if (from > to || to > n || to - from < 0x80) return;
    const uint8_t *s = pack + from;
    const size_t size = to - from;
    size_t part[8];
    for (unsigned i = 0; i < 8; ++i) { part[i] = (size_t)rf_u32(s + 0x24 + 4 * i) + 0x10; if (i < 7 && part[i] > size) return; }
    const unsigned width = rf_u16(s + 0x56), depth = rf_u16(s + 0x58);
    if (width > 64 || depth > 64 || rf_u16(s + 0x50) != width * depth) return;

    /* The colour sheet, and the first picture of every moving tile (water). */
    RsPart sheet = {0}, moving[2] = {{0}};
    for (size_t at = part[3]; at + 0x34 < part[4];) {
        RsPart t = {0};
        const char *name;
        const int length = rs_texture(s + at, size - at, &t, &name);
        if (!length) { at += 4; continue; }
        if (rs_blocks(&t, s[at + 0x10]) && s[at + 0x10] == 13 && strlen(name) > 9 && !strstr(name, "ripple")) {
            if (!memcmp(name + 5, "_00_", 4) && !sheet.data) sheet = t;
            else if (!memcmp(name + 5, "_a0", 3) && (name[8] == '0' || name[8] == '1')) moving[name[8] - '0'] = t;
        }
        at += (size_t)length;
    }
    if (!sheet.data) return;

    /* The ground: one list of triangles. */
    const size_t mesh = part[4];
    if (mesh + 0x50 > size) return;
    const size_t list = mesh + 0x40 + rf_u32(s + mesh + 0x48);
    if (list + 16 > size) return;
    const unsigned ground = rf_u32(s + list + 4), head = rf_u32(s + list + 12);
    if (rf_u32(s + list + 8) != sizeof(RsVertex) || ground % 3 || !ground || ground > 400000 || list + head > size || (uint64_t)ground * 36 > size - list - head) return;

    uint8_t high[64 * 64];
    uint16_t decor[64 * 64];
    size_t at = part[1];
    unsigned things = 0;
    for (unsigned i = 0; i < width * depth; ++i) {
        if (at + 0x50 > size) return;
        const unsigned step = rf_u32(s + at);
        if (step < 0x50 || step > size - at) return;
        high[i] = (uint8_t)rf_u16(s + at + 0x46);
        decor[i] = rf_u16(s + at + 0x4a);
        things += decor[i] != 0xffff;
        at += step;
    }

    /* Everything else in the file is one sheet per kind of object. */
    size_t bytes = (size_t)sheet.row * (sheet.h / 4);
    out->n_parts = 1;
    out->part[0] = sheet;
    for (unsigned i = 1; i < entries && out->n_parts <= RS_DECOR; ++i) {
        const uint32_t a = rf_u32(pack + 8 + 4 * i), b = rf_u32(pack + 12 + 4 * i), type = rf_u32(pack + 12 + 4 * (entries + i));
        RsPart *t = out->part + out->n_parts;
        const char *name;
        if (a > b || b > n || !rs_texture(pack + a, b - a, t, &name) || !rs_blocks(t, pack[a + 0x10])) { *t = (RsPart){0}; continue; }
        t->type = type;
        bytes += (size_t)t->row * (t->h / 4);
        ++out->n_parts;
    }
    out->store = malloc(bytes);
    out->vertex = malloc(((size_t)ground + 6 * (things + RUSH_UNITS + RUSH_FOES)) * sizeof(RsVertex));
    if (!out->store || !out->vertex) return;
    uint8_t *put = out->store;
    for (unsigned i = 0; i < out->n_parts; ++i) {
        RsPart *t = out->part + i;
        memcpy(put, t->data, (size_t)t->row * (t->h / 4));
        t->data = put;
        put += (size_t)t->row * (t->h / 4);
    }
    /* Moving tiles: event, size, target sheet, source sheet, ... then rows of target, first, last. */
    size_t limit = size;
    for (unsigned i = 0; i < 11; ++i) { const size_t v = (size_t)rf_u32(s + 0x24 + 4 * i) + 0x10; if (v > part[6] && v < limit) limit = v; }
    for (size_t a = part[6]; part[6] != part[3] && a + 20 <= limit;) {
        const unsigned length = rf_u16(s + a + 2), rows = rf_u16(s + a + 14), first = rf_u16(s + a + 16), source = rf_u16(s + a + 6);
        if (length < 20 || length > limit - a || first < 20 || first + rows * 8 > length) break;
        if (!rf_u16(s + a) && !rf_u16(s + a + 4) && rf_u16(s + a + 12) && source < 2 && moving[source].data)
            for (unsigned r = 0; r < rows; ++r) {
                const RsPart *m = moving + source;
                const unsigned to_cell = rf_u16(s + a + first + 8 * r), cell = rf_u16(s + a + first + 8 * r + 2), across = sheet.w / 64, m_across = m->w / 64;
                if (!across || !m_across || to_cell >= across * (sheet.h / 32) || cell >= m_across * (m->h / 32)) continue;
                for (unsigned y = 0; y < 8; ++y)
                    memcpy(out->store + (to_cell / across * 8 + y) * sheet.row + to_cell % across * 256,
                           m->data + (cell / m_across * 8 + y) * m->row + cell % m_across * 256, 256);
            }
        a += length;
    }

    /* Some rooms lie on a huge black sheet that hides the outside: leave that out. */
    RsVertex *v = out->vertex;
    unsigned count = 0;
    for (unsigned i = 0; i < ground; i += 3) {
        int black = 1, outside = 0;
        memcpy(v + count, s + list + head + (size_t)i * sizeof *v, 3 * sizeof *v);
        for (unsigned k = 0; k < 3; ++k) {
            const RsVertex *p = v + count + k;
            black &= !(p->colour[0] | p->colour[1] | p->colour[2]);
            outside |= p->pos[0] < -1 || p->pos[2] < -1 || p->pos[0] > (float)width + 1 || p->pos[2] > (float)depth + 1;
        }
        if (!black || !outside) count += 3;
    }
    if (!count) return;
    out->part[0].count = count;
    out->box[0] = out->box[1] = 1e9f; out->box[2] = out->box[3] = -1e9f;
    for (unsigned i = 0; i < count; ++i) {
        const float x = (v[i].pos[0] - v[i].pos[2]) * RS_SIDE, y = (v[i].pos[0] + v[i].pos[2]) * RS_SIDE * RS_SIN - v[i].pos[1] * RS_COS;
        if (!(fabsf(x) < 200 && fabsf(y) < 200)) return;
        if (x < out->box[0]) out->box[0] = x;
        if (y < out->box[1]) out->box[1] = y;
        if (x > out->box[2]) out->box[2] = x;
        if (y > out->box[3]) out->box[3] = y;
    }
    for (unsigned k = 1; k < out->n_parts; ++k) {
        RsPart *t = out->part + k;
        RushObject cut = {(uint16_t)t->type, 0, 0, 0, (uint16_t)t->w, (uint16_t)t->h, (int16_t)(-(int)t->w / 2), (int16_t)(-(int)t->h * 4 / 5)};
        for (unsigned i = 0; i < rush_data.n_objects; ++i) if (rush_data.objects[i].type == t->type) cut = rush_data.objects[i];
        t->first = count;
        if (cut.u + cut.w > t->w || cut.v + cut.h > t->h) continue;
        const float u0 = (float)cut.u / t->w, v0 = (float)cut.v / t->h, u1 = u0 + (float)cut.w / t->w, v1 = v0 + (float)cut.h / t->h, px = 1.3f / 128;
        for (unsigned i = 0; i < width * depth; ++i) {
            if (decor[i] == 0xffff || (decor[i] & 255) != t->type) continue;
            /* Facing the viewer, standing on the middle of its tile. */
            const float cx = (float)(i % width) + .5f, cy = high[i] * RS_STEP, cz = (float)(i / width) + .5f;
            RsVertex q[4];
            for (unsigned c = 0; c < 4; ++c) {
                /* A little towards the viewer, so the foot is not lost in the ground. */
                const float side = (float)(cut.x + (c & 1 ? cut.w : 0)) * px, up = -(float)(cut.y + (c & 2 ? cut.h : 0)) * px, lift = .6f;
                rs_point(q + c, cx + RS_SIDE * (side - RS_SIN * up + RS_COS * lift), cy + RS_COS * up + RS_SIN * lift, cz + RS_SIDE * (RS_COS * lift - side - RS_SIN * up),
                         c & 1 ? u1 : u0, c & 2 ? v1 : v0, 0xff808080u);
            }
            static const uint8_t corner[6] = {0, 1, 2, 2, 1, 3};
            for (unsigned c = 0; c < 6; ++c) v[count++] = q[corner[c]];
        }
        t->count = count - t->first;
    }
    /* Where you and the enemies start: blue and red panels, as in battle. */
    const unsigned marks = count;
    static const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
    const RushStart *st = rush_data.starts + card->start;
    const int p = (st->side + 3) % 4, q = (st->side + 2) % 4;
    for (int i = 0; i < RUSH_UNITS + (int)card->foes && i < RUSH_UNITS + RUSH_FOES; ++i) {
        const int foe = i - RUSH_UNITS, x = foe < 0 ? st->x + dx[p] * (i % 4) + dx[q] * (i / 4) : card->foe_tile[foe][0],
                  y = foe < 0 ? st->y + dy[p] * (i % 4) + dy[q] * (i / 4) : card->foe_tile[foe][1];
        if (x < 0 || y < 0 || x >= (int)width || y >= (int)depth) continue;
        if (foe < 0 && x < 32 && y < 32 && !(rush_data.stand[128 * card->map + 4 * y + (x >> 3)] >> (x & 7) & 1)) continue;      /* nobody can stand there */
        const float h = high[y * (int)width + x] * RS_STEP + .06f;
        static const float fx[6] = {0, 1, 0, 0, 1, 1}, fz[6] = {0, 0, 1, 1, 0, 1};
        for (unsigned c = 0; c < 6; ++c) rs_point(v + count++, (float)x + .04f + .92f * fx[c], h, (float)y + .04f + .92f * fz[c], 0, 0, foe < 0 ? 0xc8ff8428u : 0xc82838f0u);
    }
    out->n_marks = count - marks;
    out->n_vertices = count;
}
typedef struct { unsigned slot, seq; RushCard card; } RsJob;
static DWORD WINAPI rs_work(void *context) {
    RsJob *job = context;
    RsScene *scene = calloc(1, sizeof *scene);
    if (scene) {
        wchar_t path[64];
        size_t n = 0;
        scene->seq = job->seq;
        swprintf(path, 64, L"Data\\bg\\%.23hs.dat", rush_data.maps[job->card.map].file);
        uint8_t *pack = rf_open(path, &n);
        if (pack) rs_read(scene, pack, n, &job->card);
        free(pack);
        rs_free(InterlockedExchangePointer((void *volatile *)&rs_mail.inbox[job->slot], scene));
    }
    free(job);
    return 0;
}
static inline void rs_ask(unsigned slot, const RushCard *card) {
    RsJob *job = malloc(sizeof *job);
    if (!job || card->map >= rush_data.n_maps || card->start >= rush_data.n_starts) { free(job); return; }
    *job = (RsJob){slot, (unsigned)InterlockedIncrement(&rs_mail.seq[slot]), *card};
    if (!QueueUserWorkItem(rs_work, job, WT_EXECUTELONGFUNCTION)) free(job);
}
#endif
