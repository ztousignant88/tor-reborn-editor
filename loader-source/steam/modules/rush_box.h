/* The small faces in front of the names of the Warren Report (rival_report.h, rw_little), in the box the game puts around the
 * faces of its class window. The user, 27 December 2026: "I thought the faces beside the names would come out looking like
 * these style in the box."
 * That window (part pt_organize_class_icon) draws a plate, a face and round corners on top of each other. A row of the report has
 * room for one picture only, so the three are put together here, out of the player's own files, at the sizes that window has:
 * the plate (org_parts00_bg_0001_00) 68 dots wide, the face 64 in the middle of it. Four by four dots are one tile of a picture; a tile
 * that is all face is handed on as it is, only the edges are made anew.
 * All of them (494 in the game) are made by a thread of its own when the game starts, in less than a second. Until then, or if the files
 * cannot be read, the faces are shown without a box.
 * Works in the story as well; the only thing it needs from a run is the face of Leonar (rush_eligible.h). */
#ifndef RUSH_BOX_H
#define RUSH_BOX_H
#include "rush_pic.h"
enum { BX_SIDE = 72, BX_PLATE = 2, BX_WIDE = 68, BX_FACE = 4, BX_DOTS = 64, BX_ROUND = 10, BX_TILES = BX_SIDE / 4, BX_ENOUGH = 1500, BX_PART = 34,
       BX_BYTES = (80 + BX_SIDE * BX_SIDE + 63) & ~63, BX_ROOM = 64 };
typedef struct { char name[32]; CoopTexture art; uint8_t *btx; } BxFace;
static struct {
    volatile LONG ready;                                     /* 1: all made; -1: the files cannot be read */
    uint32_t plate[BX_SIDE * BX_SIDE];                       /* the box without a face */
    BxFace *one;                                             /* the game's, and behind them those made while playing */
    uint8_t *files;                                          /* their pictures */
    unsigned n, most;                                        /* how many there are, and may be: a mod can bring faces of its own */
} bx;
/* How much of the dot lies in the face's round corners, 0 to 255. */
static unsigned bx_round(int x, int y) {
    const float half = BX_DOTS / 2.f, u = fabsf((float)x + .5f - half) - half + BX_ROUND, v = fabsf((float)y + .5f - half) - half + BX_ROUND;
    if (u <= 0 || v <= 0) return 255;
    const float d = .5f + BX_ROUND - sqrtf(u * u + v * v);
    return d <= 0 ? 0 : d >= 1 ? 255 : (unsigned)(d * 255);
}
/* The plate at its size in the window. Its colours have no weight there: it darkens what is behind it. */
static int bx_plate(const RiPic *from) {
    if (!from->p || from->w != BX_DOTS || from->h != BX_DOTS) return 0;
    memset(bx.plate, 0, sizeof bx.plate);
    for (int y = 0; y < BX_WIDE; ++y)
        for (int x = 0; x < BX_WIDE; ++x) {
            const float u = min(max(((float)x + .5f) * BX_DOTS / BX_WIDE - .5f, 0.f), BX_DOTS - 1.f), v = min(max(((float)y + .5f) * BX_DOTS / BX_WIDE - .5f, 0.f), BX_DOTS - 1.f);
            const int i = min((int)u, BX_DOTS - 2), j = min((int)v, BX_DOTS - 2);
            const float a = u - (float)i, b = v - (float)j;
            const uint32_t *at = from->p + (size_t)j * BX_DOTS + i;
            const float sum = ((float)(at[0] >> 24) * (1 - a) + (float)(at[1] >> 24) * a) * (1 - b) + ((float)(at[BX_DOTS] >> 24) * (1 - a) + (float)(at[BX_DOTS + 1] >> 24) * a) * b;
            bx.plate[(size_t)(y + BX_PLATE) * BX_SIDE + x + BX_PLATE] = (uint32_t)(sum + .5f) << 24;
        }
    return bx.plate[BX_SIDE * BX_SIDE / 2 + BX_SIDE / 2] != 0;
}
/* A face of 64 by 64 dots in the box. */
static void bx_paint(const uint32_t *face, uint32_t *to) {
    memcpy(to, bx.plate, sizeof bx.plate);
    for (int y = 0; y < BX_DOTS; ++y)
        for (int x = 0; x < BX_DOTS; ++x) {
            const uint32_t dot = face[(size_t)y * BX_DOTS + x], a = ((dot >> 24) * bx_round(x, y) + 127) / 255;
            uint32_t *d = to + (size_t)(y + BX_FACE) * BX_SIDE + x + BX_FACE;
            if (a) *d = ri_mix(*d, (dot & 0xffffff) | a << 24);
        }
}
/* The whole picture file. tiles: the game's own, if the face is one of its pictures. */
static void bx_pack(const uint32_t *face, const uint8_t *tiles, size_t row, uint8_t *to) {
    static const uint32_t header[] = {0x00787462, 0x103, BX_SIDE | BX_SIDE << 16, BX_SIDE * 4, 0x0100000d, 0x501, 80, 255, BX_BYTES, 52, 1, 68, 0};
    uint32_t px[BX_SIDE * BX_SIDE];
    memset(to, 0, BX_BYTES);
    memcpy(to, header, sizeof header);
    bx_paint(face, px);
    for (unsigned j = 0; j < BX_TILES; ++j)
        for (unsigned i = 0; i < BX_TILES; ++i) {
            const uint32_t *at = px + (size_t)j * 4 * BX_SIDE + i * 4, *own = face + ((size_t)j * 4 - BX_FACE) * BX_DOTS + i * 4 - BX_FACE;
            uint8_t *tile = to + 80 + (j * BX_TILES + i) * 16;
            int same = tiles && i && j && i < BX_TILES - 1 && j < BX_TILES - 1;
            for (unsigned k = 0; same && k < 16; ++k) { const uint32_t dot = own[k / 4 * BX_DOTS + k % 4]; same = dot >> 24 == 255 && dot == at[k / 4 * BX_SIDE + k % 4]; }
            if (same) memcpy(tile, tiles + (j - 1) * row + (i - 1) * 16, 16);
            else rb_fit(tile, at, BX_SIDE, BX_ENOUGH);
        }
}
/* One of the game's small faces. */
static int bx_file(RiFile t, uint8_t *to) {
    RsPart p = {0};
    const char *called;
    if (!t.p || !rs_texture(t.p, t.n, &p, &called) || t.p[0x10] != 13 || !rs_blocks(&p, 13) || p.w != BX_DOTS || p.h != BX_DOTS) return 0;
    uint32_t px[BX_DOTS * BX_DOTS], one[16];
    for (unsigned j = 0; j < BX_DOTS / 4; ++j)
        for (unsigned i = 0; i < BX_DOTS / 4; ++i) {
            rb_decode(p.data + (size_t)j * p.row + (size_t)i * 16, one);
            for (unsigned k = 0; k < 4; ++k) memcpy(px + ((size_t)j * 4 + k) * BX_DOTS + i * 4, one + 4 * k, 16);
        }
    bx_pack(px, p.data, p.row, to);
    return 1;
}
/* All faces of com_unit.dat. */
static unsigned bx_all(RiFile f) {
    if (f.n < 64 || memcmp(f.p, "ARC", 4)) return 0;
    const unsigned n = rf_u16(f.p + 6), m = rf_u16(f.p + 8);
    bx.most = n + BX_ROOM;
    bx.one = calloc(bx.most, sizeof *bx.one);
    bx.files = malloc((size_t)bx.most * BX_BYTES);
    if (!bx.one || !bx.files) return 0;
    size_t at = (48 + 4 * (size_t)m + 31) & ~(size_t)31;
    for (unsigned i = 0; i < n && at + 24 <= f.n; ++i) {
        const unsigned length = f.p[at + 14];
        if (at + 20 + length > f.n) break;
        const char *name = (const char *)f.p + at + 20;
        BxFace *one = bx.one + bx.n;
        if (!memcmp(f.p + at, "tex", 4) && length > 14 && !memcmp(name, "com_unit_face_", 14) && strnlen(name, length) < sizeof one->name) {
            memcpy(one->name, name, strnlen(name, length));
            one->btx = bx.files + (size_t)bx.n * BX_BYTES;
            if (bx_file(ri_named(f, one->name), one->btx)) snprintf((char *)one->btx + 52, 16, "box_face%03u", bx.n++);
            else memset(one, 0, sizeof *one);
        }
        at += (20 + (size_t)length + 31) & ~(size_t)31;
    }
    return bx.n;
}
static int bx_read(void) {
    size_t n = 0;
    uint8_t *head = rf_open_to(L"Data\\menu\\menu_parts.dat", &n, 12 + 4 * 256);          /* only as much of that large file as it takes */
    const size_t end = head && n >= 16 + 4 * (BX_PART + 1) && !memcmp(head, "pakd", 4) && rf_u32(head + 4) > BX_PART + 1 ? rf_u32(head + 8 + 4 * (BX_PART + 1)) : 0;
    free(head);
    RiFile parts = {0};
    if (end) parts.p = rf_open_to(L"Data\\menu\\menu_parts.dat", &parts.n, end);
    RiFile part = {0};
    if (parts.p && parts.n >= end) { const size_t from = rf_u32(parts.p + 8 + 4 * BX_PART); if (from < end) part = (RiFile){parts.p + from, end - from}; }
    RiPic plate = ri_unpack(ri_named(part, "org_parts00_bg_0001_00"), 0, 0, 0, 0);
    int ok = bx_plate(&plate);
    ri_free(&plate);
    free(parts.p);
    RiFile units = {0};
    if (ok) units = ri_file(L"Data\\menu\\texture_x4\\com_unit.dat");
    ok = units.p && bx_all(ri_entry(units, 0));
    free(units.p);
    return ok;
}
#ifndef BX_ALONE
static DWORD WINAPI bx_work(void *context) {
    const ULONGLONG from = GetTickCount64();
    (void)context;
    const int ok = bx_read();
    if (ok) rush_log("Warren Report: %u faces in boxes, made in %u ms.", bx.n, (unsigned)(GetTickCount64() - from));
    else rush_log("Warren Report: the game's small faces or their box could not be read. The names get faces without a box.");
    MemoryBarrier();
    InterlockedExchange(&bx.ready, ok ? 1 : -1);
    return 0;
}
/* A face the game does not have, made from the sprite, gets its box here. */
static BxFace *bx_find(const char *name) {
    static uint32_t px[EL_DOTS * EL_DOTS];
    _Static_assert(EL_DOTS == BX_DOTS, "faces");
    if (bx.ready != 1) return NULL;
    for (unsigned i = 0; i < bx.n; ++i) if (!strcmp(bx.one[i].name, name)) return bx.one + i;
    if (!rush_run() || bx.n == bx.most || strlen(name) >= sizeof bx.one->name || !el_pixels(name, px)) return NULL;
    BxFace *one = bx.one + bx.n;
    strcpy(one->name, name);
    one->btx = bx.files + (size_t)bx.n * BX_BYTES;
    bx_pack(px, NULL, 0, one->btx);
    snprintf((char *)one->btx + 52, 16, "box_face%03u", bx.n++);
    return one;
}
/* The face in front of a name (rw_maker). */
static int bx_little(uint8_t *node, const char *name) {
    BxFace *one = bx_find(name);
    const CoopTexture *art = one ? rush_load_image(&one->art, one->btx) : NULL;
    return art && rush_lend_picture(rv_ptr(node + 8), art->id, 1) ? 1 : el_little(node, name);
}
/* The Warren Report is ours whenever Rivals is there, with or without the Rush mode. After rush_install, which says where the game is. */
static void bx_start(void) {
    static int begun;
    if (!rv_live || begun) return;
    begun = 1;
    if (!rush_home[0]) {
        const DWORD n = GetModuleFileNameW(NULL, rush_home, sizeof rush_home / sizeof *rush_home - 1);
        wchar_t *end = n ? wcsrchr(rush_home, L'\\') : NULL;
        if (end) end[1] = 0;
        else rush_home[0] = 0;
    }
    rw_maker = bx_little;
    if (!QueueUserWorkItem(bx_work, NULL, WT_EXECUTELONGFUNCTION)) bx_work(NULL);
}
#endif
#endif
