/* Unit sprites, read from the game's own files the first time one is needed,
 * the way Rivals does it for the Warren Report: the body's sheet, the pose
 * list of its kind, and the colour row. Kept until the game closes. */
#ifndef RUSH_BODY_H
#define RUSH_BODY_H
#include "rush_live.h"

enum { RY_SLOTS = 512, RY_BODIES = 20 };                     /* the file list's group of unit sheets */
static struct { SRWLOCK lock; uint32_t key[RY_SLOTS]; RushBody *volatile body[RY_SLOTS]; volatile LONG n, done, busy; } ry;
volatile LONG rush_bodies;                                   /* goes up whenever another one is there */

/* One pose without its empty border. x and y are its corner, seen from the foot point. page: on which of its two sheets the body has it. */
static int ry_pose_on(unsigned page, RushPose *out, RiFile bank, const uint8_t *px, unsigned w, unsigned h, unsigned bits, unsigned frame, const uint32_t *colour) {
    if (bank.n < 20) return 0;
    const size_t list = rf_u32(bank.p + 8), slot = list + 4 + 4 * (size_t)frame;
    if (slot + 4 > bank.n || frame >= rf_u32(bank.p + list)) return 0;
    const size_t at = rf_u32(bank.p + slot);
    if (at + 6 > bank.n || bank.p[at] != page) return 0;
    const unsigned count = bank.p[at + 1];
    const uint8_t *cell = bank.p + at + 6;
    int x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
    if (at + 6 + 12ull * count > bank.n) return 0;
#define RY_CELL const uint8_t *c = cell + 12 * i; const int x = (int16_t)rf_u16(c), y = (int16_t)rf_u16(c + 2), cw = rf_u16(c + 4), ch = rf_u16(c + 6); const unsigned u = rf_u16(c + 8), v = rf_u16(c + 10); if (!cw || !ch) continue;
    for (unsigned i = 0; i < count; ++i) { RY_CELL if (u + cw > w || v + ch > h) return 0; if (x < x0) x0 = x; if (y < y0) y0 = y; if (x + cw > x1) x1 = x + cw; if (y + ch > y1) y1 = y + ch; }
    const int pw = x1 - x0, ph = y1 - y0;
    if (pw <= 0 || ph <= 0 || pw > 1024 || ph > 1024) return 0;
    uint8_t *all = calloc((size_t)pw * ph, 1);
    int l = pw, t = ph, r = -1, b = -1;
    if (!all) return 0;
    for (unsigned i = 0; i < count; ++i) {
        RY_CELL
        for (int j = 0; j < ch; ++j)
            for (int k = 0; k < cw; ++k) {
                const size_t p = (size_t)(v + j) * w + u + k;
                const uint8_t q = bits == 8 ? px[p] : px[p / 2] >> 4 * (p & 1) & 15;
                if (!q) continue;
                const int dx = x + k - x0, dy = y + j - y0;
                all[(size_t)dy * pw + dx] = q;
            }
    }
#undef RY_CELL
    for (int j = 0; j < ph; ++j) for (int i = 0; i < pw; ++i) if (colour[all[(size_t)j * pw + i]] >> 24 && all[(size_t)j * pw + i]) { if (i < l) l = i; if (i > r) r = i; if (j < t) t = j; b = j; }
    uint8_t *cut = r >= l && b >= t && r - l < 400 && b - t < 400 ? malloc((size_t)(r - l + 1) * (b - t + 1)) : NULL;
    if (cut) {
        for (int j = t; j <= b; ++j) memcpy(cut + (size_t)(j - t) * (r - l + 1), all + (size_t)j * pw + l, r - l + 1);
        *out = (RushPose){(int16_t)(x0 + l), (int16_t)(y0 + t), (uint16_t)(r - l + 1), (uint16_t)(b - t + 1), cut};
    }
    free(all);
    return cut != NULL;
}
static int ry_pose(RushPose *out, RiFile bank, const uint8_t *px, unsigned w, unsigned h, unsigned bits, unsigned frame, const uint32_t *colour) { return ry_pose_on(0, out, bank, px, w, h, bits, frame, colour); }
/* A walk in place: its pictures go to pose[1] and on. 0: there is none. */
static unsigned ry_walk(RiFile bank, unsigned sequence, const uint8_t *px, unsigned w, unsigned h, unsigned bits, const uint32_t *colour, RushPose *pose, uint8_t *times, uint8_t *loop) {
    const size_t at = bank.n >= 20 + 4 * (size_t)sequence ? rf_u32(bank.p + 16 + 4 * (size_t)sequence) >> 1 : 0;
    unsigned steps = 0, end = 0;
    uint8_t frame[256];
    uint16_t time[256];
    if (at && at < bank.n && at + 4 + 14ull * bank.p[at] <= bank.n)
        for (unsigned i = 0; i < bank.p[at]; ++i) {
            const uint8_t *e = bank.p + at + 4 + 14 * i;
            if (!e[2]) { frame[steps] = e[4]; time[steps++] = rf_u16(e); }
            else if (e[2] == 11 && !end) end = rf_u16(e);
        }
    if (end && steps > 6) { steps = 4; end = time[3] + 16u; }
    if (!end || end > 255) steps = 0;
    for (unsigned i = 0; i < steps; ++i) {
        unsigned same = 0;
        while (same < i && frame[same] != frame[i]) ++same;
        if (same < i) pose[1 + i] = pose[1 + same];
        else if (!ry_pose(pose + 1 + i, bank, px, w, h, bits, frame[i], colour)) return 0;
        times[i] = (uint8_t)time[i];
    }
    *loop = (uint8_t)end;
    return steps;
}
/* Every kind of body has a pose of its own for the game's menus. For nearly all it is the one they stand in; Dorgalua as the last one of the
 * Palace, three times as tall in battle as anybody else, has a small figure there. It is a single picture, without a walk. */
enum { RY_TALL = 250, RY_MENU = 113 };
static int ry_menu_pose(RushPose *out, RiFile bank, const uint8_t *px, unsigned w, unsigned h, unsigned bits, const uint32_t *colour) {
    const size_t slot = 16 + 16 * (size_t)RY_MENU, at = bank.n >= slot + 4 && rf_u32(bank.p + 12) > 4 * RY_MENU ? rf_u32(bank.p + slot) >> 1 : 0;
    if (!at || at + 4 > bank.n || at + 4 + 14ull * bank.p[at] > bank.n) return 0;
    for (unsigned i = 0; i < bank.p[at]; ++i) {
        const uint8_t *e = bank.p + at + 4 + 14 * i;
        if (!e[2]) return ry_pose(out, bank, px, w, h, bits, e[4], colour);
    }
    return 0;
}
static RushBody *ry_read(unsigned actor, unsigned family, unsigned palette) {
    const char *name = rf_path(rl_body.table, rl_body.n_table, RY_BODIES, actor);
    wchar_t path[160];
    RushBody *out = calloc(1, sizeof *out);
    if (!out || !name || strlen(name) > 120 || strstr(name, "..") || strchr(name, ':')) { free(out); return NULL; }
    swprintf(path, 160, L"Data\\%hs", name);
    for (wchar_t *p = path; *p; ++p) if (*p == L'/') *p = L'\\';
    const RiFile file = ri_file(path), bank = ri_entry(rl_body.banks, family);
    RiFile body = ri_entry(ri_entry(file, 0), 0);
    if (body.n > 4 && !memcmp(body.p, "pakd", 4)) body = ri_entry(body, 0);          /* the giant of the Palace has his sheets in a pack of their own */
    out->actor = (uint16_t)actor; out->family = (uint8_t)family; out->palette = (uint8_t)palette;
    if (palette >= rl_body.n_colours) palette = 0;
    memcpy(out->colour, rl_body.colours[palette], sizeof out->colour);
    out->colour[0] = 0;
    int ok = 0;
    const size_t tex = body.n > 24 ? 16 + (size_t)rf_u32(body.p + 20) : 0;
    if (tex && tex + 26 <= body.n) {
        const size_t size = rf_u32(body.p + tex + 4), px = tex + rf_u32(body.p + tex + 8);
        const unsigned w = rf_u16(body.p + tex + 20), h = rf_u16(body.p + tex + 22), bits = rf_u16(body.p + tex + 24);
        if ((bits == 4 || bits == 8) && w && h && px <= body.n && size <= body.n - px && size * 8 >= (size_t)w * h * bits) {
            ok = ry_pose(out->pose, bank, body.p + px, w, h, bits, 0, out->colour);
            /* In every kind sequence 0 is walking in place, 2 the same from behind; picture 4 stands with its back to us. */
            RushPose small;
            if (ok && out->pose[0].h > RY_TALL && ry_menu_pose(&small, bank, body.p + px, w, h, bits, out->colour)) { out->whole = out->pose[0]; out->pose[0] = small; }
            else if (ok) {
                out->steps = (uint8_t)ry_walk(bank, 0, body.p + px, w, h, bits, out->colour, out->pose, out->time, &out->loop);
                if (ry_pose(out->back, bank, body.p + px, w, h, bits, 4, out->colour)) out->back_steps = (uint8_t)ry_walk(bank, 2, body.p + px, w, h, bits, out->colour, out->back, out->back_time, &out->back_loop);
            }
        }
    }
    free(file.p);
    if (!ok) { free(out); rush_log("Rush: the sprite of body %u was not found.", actor); return NULL; }
    if (!out->steps) { out->steps = 1; out->loop = 48; out->time[0] = 0; out->pose[1] = out->pose[0]; }
    return out;
}
static DWORD WINAPI ry_work(void *context) {
    (void)context;
    for (;;) {
        while (ry.done < ry.n) {
            const uint32_t key = ry.key[ry.done];
            InterlockedExchangePointer((void *volatile *)&ry.body[ry.done], ry_read(key & 0xffff, key >> 16 & 255, key >> 24));
            InterlockedIncrement(&ry.done);
            InterlockedIncrement(&rush_bodies);
        }
        InterlockedExchange(&ry.busy, 0);
        if (ry.done >= ry.n || InterlockedExchange(&ry.busy, 1)) return 0;
    }
}
/* The sprite, or NULL while it is being read (or if there is none: *ready tells). */
const RushBody *rush_body(unsigned actor, unsigned family, unsigned palette, int *ready) {
    const uint32_t key = (actor & 0xffff) | (family & 255) << 16 | (palette & 255) << 24;
    const RushBody *found = NULL;
    int there = 1, start = 0;
    if (actor && rush_live == 1) {
        AcquireSRWLockExclusive(&ry.lock);
        LONG i = 0;
        while (i < ry.n && ry.key[i] != key) ++i;
        if (i == ry.n) {
            if (i < RY_SLOTS) { ry.key[i] = key; MemoryBarrier(); ry.n = i + 1; there = 0; start = !InterlockedExchange(&ry.busy, 1); }
        } else { there = i < ry.done; found = there ? ry.body[i] : NULL; }
        ReleaseSRWLockExclusive(&ry.lock);
        if (start && !QueueUserWorkItem(ry_work, NULL, WT_EXECUTELONGFUNCTION)) ry_work(NULL);
    }
    if (ready) *ready = there;
    return found;
}
/* The head of a standing sprite, 64 by 64 dots, cut the way the game's small faces were made. */
void rush_head(const RushBody *b, int above, uint32_t *to) {
    enum { SIDE = 64 };
    /* Where the head of a large monster is, seen from the foot; the first is for people: under the top of the head. */
    static const signed char head[10][2] = {{-32, -100}, {4, -44}, {0, -108}, {0, -76}, {0, -44}, {0, -44}, {-32, -84}, {-8, -88}, {-28, -112}, {-16, -112}};
    const RushPose *s = b->whole.px ? &b->whole : b->pose;
    memset(to, 0, SIDE * SIDE * sizeof *to);
    int first = 0, x0 = head[0][0], y0;
    while (first < s->h - 1) { int x = 0; while (x < s->w && !(b->colour[s->px[first * s->w + x]] >> 24)) ++x; if (x < s->w) break; ++first; }
    y0 = max(s->y + first - above, head[0][1]);
    if (b->family && b->family < 10) { x0 = head[b->family][0]; y0 = head[b->family][1]; }
    const int giant = s->h > RY_TALL;                                  /* Dorgalua as the last one of the Palace: his head takes half as much room again */
    if (giant) { x0 = 22; y0 = -260; }
    for (int y = 0; y < SIDE; ++y)
        for (int x = 0; x < SIDE; ++x) {
            const int u = (giant ? x * 3 / 2 : x) + x0 - s->x, v = (giant ? y * 3 / 2 : y) + y0 - s->y;
            if (u >= 0 && u < s->w && v >= 0 && v < s->h) to[y * SIDE + x] = b->colour[s->px[v * s->w + u]];
        }
}
/* Chosen battle poses of a class, w by h dots each, next to each other and all over the same foot; NULL if one is missing. The caller frees it.
 * A body has two sheets, the second one is packed. For a worker thread. */
uint32_t *rush_poses(unsigned job, const uint8_t *frame, unsigned n, unsigned w, unsigned h, unsigned foot) {
    if (rush_live != 1 || job >= rush_data.n_classes) return NULL;
    const RushClass *k = rush_data.classes + job;
    const char *name = rf_path(rl_body.table, rl_body.n_table, RY_BODIES, k->male);
    wchar_t path[160];
    if (!name || strlen(name) > 120 || strstr(name, "..") || strchr(name, ':')) return NULL;
    swprintf(path, 160, L"Data\\%hs", name);
    for (wchar_t *p = path; *p; ++p) if (*p == L'/') *p = L'\\';
    const RiFile file = ri_file(path), bank = ri_entry(rl_body.banks, k->family), packed = ri_entry(file, 1);
    RiFile more = {0};
    uint8_t *second = packed.p ? rf_ashg(packed.p, packed.n, &more.n) : NULL;
    more.p = second;
    const RiFile sheet[2] = {ri_entry(ri_entry(file, 0), 0), ri_entry(more, 0)};
    const uint32_t *colour = rl_body.colours[k->palette < rl_body.n_colours ? k->palette : 0];
    uint32_t *to = calloc((size_t)w * n * h, 4);
    unsigned found = 0;
    for (unsigned i = 0; to && i < n; ++i)
        for (unsigned page = 0; page < 2; ++page) {
            const RiFile body = sheet[page];
            RushPose s = {0};
            const size_t tex = body.n > 24 ? 16 + (size_t)rf_u32(body.p + 20) : 0;
            if (!tex || tex + 26 > body.n) continue;
            const size_t size = rf_u32(body.p + tex + 4), px = tex + rf_u32(body.p + tex + 8);
            const unsigned sw = rf_u16(body.p + tex + 20), sh = rf_u16(body.p + tex + 22), bits = rf_u16(body.p + tex + 24);
            if ((bits != 4 && bits != 8) || !sw || !sh || px > body.n || size > body.n - px || size * 8 < (size_t)sw * sh * bits) continue;
            if (!ry_pose_on(page, &s, bank, body.p + px, sw, sh, bits, frame[i], colour)) continue;
            for (int y = 0; y < s.h; ++y)
                for (int x = 0; x < s.w; ++x) {
                    const int u = (int)w / 2 + s.x + x, v = (int)foot + s.y + y;
                    const uint8_t q = s.px[y * s.w + x];
                    if (q && u > 0 && v > 0 && u < (int)w - 1 && v < (int)h - 1 && colour[q] >> 24) to[(size_t)v * w * n + i * w + (unsigned)u] = colour[q];
                }
            free((void *)s.px);
            ++found;
            break;
        }
    free(second);
    free(file.p);
    if (found < n) { rush_log("Rush: %u of %u poses of class %u were found.", found, n, job); free(to); return NULL; }
    return to;
}
#endif
