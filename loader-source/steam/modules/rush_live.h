/* Everything of the game's that the Rush screen shows is read from the
 * player's own game files while the game starts: pictures, typefaces, words,
 * class tables and enemy rows. rush-mode.dat only says where each thing is.
 * Runs on worker threads; rush_live turns 1 when all of it is there. */
#ifndef RUSH_LIVE_H
#define RUSH_LIVE_H
#include "rush_pic.h"
#include "rush_word.h"
#include "rush_deal.h"
#include "rush_circle.h"

typedef struct { uint16_t file, row; uint8_t job, low, gear, kind; uint16_t sheet, later; } RushRef;       /* one row of a battle's enemy list */
typedef struct { uint32_t key; uint16_t from, count, row; uint8_t table, field; uint16_t at, zero; } RushPiece;    /* part of one of the game's texts */
typedef struct { char name[12]; uint16_t icon; uint8_t kind, local; } RushIcon;
_Static_assert(sizeof(RushRef) == 12 && sizeof(RushPiece) == 16 && sizeof(RushIcon) == 16, "rush-mode.dat references");
static struct {
    const RushRef *foes, *heroes, *leads; const RushPiece *pieces; const wchar_t *own; const RushIcon *icons;
    unsigned n_foes, n_heroes, n_leads, n_pieces, n_own, n_icons;
} rl_ref;
volatile LONG rush_live;                                     /* 0 reading, 1 there, -1 something is missing */
static struct { uint8_t *table; size_t n_table; RiFile banks; uint32_t colours[64][256]; unsigned n_colours; } rl_body;
static RiFile rl_items[4];                                    /* item icons and arcana, everywhere and in this language; kept: rewards show any of them */
static uint8_t rl_badge[6][128 * 44];                       /* DARE, ORDEAL, NIGHTMARE, TRAITS, GENERAL, RIVAL, as the game writes GUEST beside a unit */
static uint8_t rl_title[7][536 * 80];                        /* "Rush", "Back", "Iron Mode", "New Casual Run", "New Iron Mode Run", "Continue Battle", "Continue Run" for the title menu */
static struct { SRWLOCK lock; RushImage image[240 + RP_BOOKS + RP_ORB_COUNT]; unsigned n; uint8_t *pixels; size_t used, room; volatile LONG left, failed; uint64_t begun; } rl;

static uint32_t rl_crc(const uint8_t *p, size_t n);
static RiPic ri_get(RiFile file, unsigned part, const char *name) {
    RiPic p = ri_unpack(ri_named(ri_entry(file, part), name), 0, 0, 0, 0);
    if (!p.p) rush_log("Rush: the game's picture %s was not found.", name);
    return p;
}
/* Hands a finished picture to the screen and frees it. */
static void rl_keep(const char *name, RiPic *p) {
    AcquireSRWLockExclusive(&rl.lock);
    const size_t bytes = p->p ? (size_t)p->w * p->h * 4 : 0;
    if (bytes && rl.used + bytes > rl.room) {
        const size_t room = rl.used + bytes + (8u << 20);
        uint8_t *more = realloc(rl.pixels, room);
        if (more) { rl.pixels = more; rl.room = room; }
    }
    if (bytes && rl.used + bytes <= rl.room && rl.n < sizeof rl.image / sizeof *rl.image) {
        RushImage *im = rl.image + rl.n++;
        memset(im, 0, sizeof *im);
        strncpy(im->name, name, sizeof im->name - 1);
        im->w = (uint16_t)p->w; im->h = (uint16_t)p->h; im->bytes = 4; im->at = (uint32_t)rl.used;
        memcpy(rl.pixels + rl.used, p->p, bytes);
        rl.used += bytes;
    } else InterlockedExchange(&rl.failed, 1);
    ReleaseSRWLockExclusive(&rl.lock);
    ri_free(p);
}
static RiPic rl_ramp(int w, int h, const float (*stop)[5], int stops) {             /* top to bottom: place, r, g, b, a */
    RiPic out = ri_new(w, h);
    for (int j = 0; j < h && out.p; ++j) {
        const float t = (float)j / (float)(h - 1);
        int k = 0;
        while (k + 2 < stops && t > stop[k + 1][0]) ++k;
        const float v = (t - stop[k][0]) / (stop[k + 1][0] - stop[k][0]);
        uint32_t ink = 0;
        for (int c = 0; c < 4; ++c) ink |= (uint32_t)lrintf(stop[k][c + 1] + (stop[k + 1][c + 1] - stop[k][c + 1]) * v) << 8 * c;
        for (int i = 0; i < w; ++i) out.p[(size_t)j * w + i] = ink;
    }
    return out;
}
/* The game's paper, cut the way a 900 dot wide sheet of it would be. */
static RiPic rl_paper(const RiPic *wall, float x, float y, float cw, float ch, int w, int h) {
    const float k = (float)wall->w / 900, v = (float)wall->h / 900;
    RiPic p = ri_scale(wall, x * k, y * v, cw * k, ch * v, w, h);
    for (int i = 0; i < p.w * p.h && p.p; ++i) p.p[i] |= 0xff000000u;
    return p;
}
enum { RL_ROOM = 26 };                                       /* space round a card for its shadow */
static RiPic rl_card(const RiPic *sheet, const RiPic *wall, int w, int h, int gold, int seed) {
    RiPic out = ri_new(w + 2 * RL_ROOM, h + 2 * RL_ROOM);
    RiMask under = rm_new(out.w, out.h), body = rm_rounded(w, h, 12);
    for (int j = 0; j < h && under.a && body.a; ++j) for (int i = 0; i < w; ++i) under.a[(size_t)(j + RL_ROOM + 6) * under.w + i + RL_ROOM] = (uint8_t)(body.a[(size_t)j * w + i] * 170 / 255);
    rm_blur(&under, 9);
    ri_ink(&out, &under, 0, 0, 0, 255);
    RiPic f = gold ? ri_nine(sheet, 148, 22, 90, 96, w + 10, h + 18, 26, 24, 26, 32) : ri_nine(sheet, 20, 24, 86, 86, w + 14, h + 18, 26, 24, 26, 30);
    RiPic paper = rl_paper(wall, (float)((900 - f.w) * seed / 7), (float)((900 - f.h) / 2), (float)f.w, (float)f.h, f.w, f.h);
    for (int i = 0; i < f.w * f.h && f.p && paper.p; ++i) {
        const uint32_t c = f.p[i];
        const int r = (int)(c & 255) - 216, g = (int)(c >> 8 & 255) - 208, b = (int)(c >> 16 & 255) - 200;
        if (c >> 24 == 255 && r < 3 && r > -3 && g < 3 && g > -3 && b < 3 && b > -3) f.p[i] = paper.p[i];
    }
    ri_over(&out, &f, gold ? RL_ROOM - 4 : RL_ROOM - 8, gold ? RL_ROOM - 2 : RL_ROOM - 4);
    free(under.a); free(body.a); ri_free(&f); ri_free(&paper);
    return out;
}
static RiPic rl_sized(RiPic p, int w, int h) { RiPic q = ri_size(&p, w, h); ri_free(&p); return q; }

/* Only the part with something on it. */
static RiPic rl_trimmed(RiPic p) {
    int x0 = p.w, x1 = 0, y0 = p.h, y1 = 0;
    for (int y = 0; p.p && y < p.h; ++y) for (int x = 0; x < p.w; ++x) if (p.p[y * p.w + x] >> 24 > 24) { x0 = min(x0, x); x1 = max(x1, x + 1); y0 = min(y0, y); y1 = max(y1, y + 1); }
    if (x1 <= x0) return p;
    RiPic q = ri_new(x1 - x0, y1 - y0);
    for (int y = y0; q.p && y < y1; ++y) memcpy(q.p + (y - y0) * q.w, p.p + y * p.w + x0, (size_t)q.w * 4);
    ri_free(&p);
    return q;
}

/* ---- first worker: the map table behind everything, cards, places ---- */
enum { RL_BUTTON = (80 + 64 * 64 + 63) & ~63 };
static _Alignas(16) uint8_t rl_button[2][RL_BUTTON];
static void rl_screen(void) {
    const RiFile world = ri_file(L"Data\\worldmap\\Worldmap.dat"), parts = ri_file(L"Data\\menu\\menu_parts.dat"), common = ri_file(L"Data\\menu\\texture_x4\\layout_common.dat"),
                 chip = ri_file(L"Data\\menu\\texture_x4\\layout_chip.dat"), icons = ri_file(L"Data\\menu\\texture_x4\\com_icon.dat");
    RiPic wall = ri_get(parts, 32, "org_wallpaper");
    /* The parchment map of Valeria: two of its four sheets, side by side. */
    RiPic map = ri_new(3200, 1800), base = {0};
    const RiFile sheets = ri_entry(world, 28);
    unsigned found = 0;
    for (size_t at = 0; at + 64 < sheets.n && map.p && found < 2; at += 4) {
        RsPart t;
        const char *name;
        if (memcmp(sheets.p + at, "btx", 4) || !rs_texture(sheets.p + at, sheets.n - at, &t, &name)) continue;
        const int second = !strcmp(name, "worldMap01");
        if (!second && strcmp(name, "worldMap00")) continue;
        RiPic half = ri_unpack((RiFile){sheets.p + at, sheets.n - at}, second ? 0 : 180, 120, second ? 1332 : 1868, 1800);
        ri_put(&map, &half, second ? 1868 : 0, 0);
        ri_free(&half);
        ++found;
    }
    for (int i = 0; i < 3200 * 1800 && map.p; ++i) map.p[i] |= 0xff000000u;
    if (found == 2) base = ri_size(&map, RC_W, RC_H);
    ri_free(&map);
    static const float dusk[4][5] = {{0, 10, 12, 16, 224}, {.26f, 26, 18, 10, 85}, {.6f, 26, 18, 10, 85}, {1, 14, 10, 7, 192}};
    RiPic shade = rl_ramp(RC_W, RC_H, dusk, 4);
    ri_over(&base, &shade, 0, 0);
    ri_free(&shade);
    for (int i = 0; i < RC_W; ++i) { const float t = (float)i / (RC_W - 1); ri_box(&base, i, 56, 1, 50, RI_INK(10, 9, 8, lrintf(t <= .7f ? 200 : 200 * (1 - t) / .3f))); }
    RiPic p = ri_get(common, 0, "com_parts00_com_parts00_helpicon_0");
    ri_over(&base, &p, 102, 49);
    ri_free(&p);
    /* What the Warren Report puts beside somebody new, and beside somebody there is news of. */
    { const RiFile words = ri_file(L"Data\\menu\\texture_x4\\en-us\\menu_localize.dat"), menus = ri_file(L"Data\\menu\\menu_layout.dat");
      p = rl_sized(ri_get(words, 0, "new_04"), 66, 30); rl_keep("news", &p);
      p = rl_sized(rl_trimmed(ri_get(menus, 9, "wr_parts00_update")), 36, 36); rl_keep("changed", &p);
      if (!rl_trials[0] && !rl_heading(words, rl_trials, rl_trials_of, sizeof rl_trials_of / sizeof *rl_trials_of, "rush_trials")) rush_log("Rush: the heading of the trials could not be made. The page keeps the game's own.");
      free(words.p); free(menus.p); }
    /* The two round buttons for the song (rush_music.h), as they are in the file. */
    { static const char *const name[2] = {"check_btn", "close_btn"}, *const own[2] = {"rush_check", "rush_close"};
      for (unsigned i = 0; i < 2; ++i) {
          const RiFile t = ri_named(ri_entry(common, 0), name[i]);
          if (t.n < 80 || t.n > RL_BUTTON || rf_u32(t.p) != 0x00787462 || rf_u32(t.p + 0x24) != 52 || rf_u32(t.p + 0x18) != 80) continue;
          memcpy(rl_button[i], t.p, t.n);
          memset(rl_button[i] + 52, 0, 16);
          strcpy((char *)rl_button[i] + 52, own[i]);
      } }
    p = rl_sized(ri_get(icons, 0, "com_icon_0039_00"), 64, 64); rl_keep("leave", &p);        /* the shops' own Exit, for the Palace and the Chaos Gate */
    /* Town drawings of the world map, 128 dots each: column and row. */
    enum { ARENA, CASTLE, CLIFF, FALLS, FLOATING, PALACE, PIT, PORT, RUINS, SHRINE, SNOW, TOMB, TOWN, VOLCANO, WOOD };       /* RushMap.place */
    static const uint8_t cell[15][2] = {{4, 3}, {4, 0}, {2, 0}, {0, 4}, {3, 5}, {0, 0}, {7, 5}, {0, 1}, {5, 0}, {6, 0}, {3, 0}, {7, 4}, {4, 1}, {7, 0}, {0, 2}};
    static const uint8_t open[4] = {TOWN, WOOD, PALACE, FALLS};       /* shop, Deneb, Palace, the Hanging Gardens with the Chaos Gate below them */
    const RiFile towns = ri_entry(world, 0);
    for (unsigned k = 0; k < 4; ++k) {
        p = ri_unpack(towns, cell[open[k]][0] * 128, cell[open[k]][1] * 128, 128, 128);
        ri_shadowed(&base, &p, 212 + 330 * (int)k, 646, 4, 5, 200);
        ri_free(&p);
    }
    RiMask soft = rm_new(RC_W, 60);
    if (soft.a) memset(soft.a + 24 * RC_W, 170, 36 * RC_W);
    if (soft.a) { RiMask m = soft; rm_blur(&m, 10); ri_ink(&base, &soft, 0, 810, 0, 255); }
    p = rl_paper(&wall, 0, 510 / 1920.f * 900, 900, 230 / 1920.f * 900, RC_W, 230);
    ri_put(&base, &p, 0, 850);
    ri_free(&p);
    ri_box(&base, 0, 844, RC_W, 3, RI_INK(93, 76, 51, 255));
    ri_box(&base, 0, 847, RC_W, 3, RI_INK(205, 191, 174, 255));
    /* The round icons at the left, on a strip of the table: without the rivals, with them, the same in an iron run. */
    static const uint16_t round[RU_ICONS] = {104, 0, 74, 77, 78, 103};      /* the ones the game puts on these commands (list 89 of menu_data.dat; 104 is Warren); 0: the crossed blades of the Rivals, which are ours */
    RiPic icon[RU_ICONS];
    for (unsigned k = 0; k < RU_ICONS; ++k) {
        char name[24];
        sprintf(name, "com_icon_%04u_00", round[k]);
        icon[k] = rl_sized(round[k] ? ri_get(icons, 0, name) : ri_unpack((RiFile){(uint8_t *)(uintptr_t)rw_art, RW_BLADE_BYTES}, 0, 0, 0, 0), 64, 64);
    }
    for (unsigned way = 0; way < 4; ++way) {
        char name[12];
        RiPic strip = ri_new(RC_COLUMN_W, RC_COLUMN_H);
        for (int y = 0; y < RC_COLUMN_H && strip.p && base.p; ++y) memcpy(strip.p + strip.w * y, base.p + (size_t)(RC_COLUMN_Y + y) * RC_W + RC_COLUMN_X, (size_t)strip.w * 4);
        for (unsigned k = 0, row = 0; k < RU_ICONS; ++k) {
            if ((RU_ICON + k == RU_RIVALS && !(way & 1)) || (RU_ICON + k == RU_LOAD && way >= 2)) continue;
            ri_shadowed(&strip, icon + k, 99 - RC_COLUMN_X, 131 + 74 * (int)row++ - RC_COLUMN_Y, 3, 3, 200);
        }
        sprintf(name, "column%u", way);
        rl_keep(name, &strip);
    }
    for (unsigned k = 0; k < RU_ICONS; ++k) ri_free(icon + k);
    rl_keep("base", &base);
    free(soft.a);
    for (unsigned k = 0; k < 15; ++k) {
        char name[12];
        sprintf(name, "pl%u", k);
        p = rl_sized(ri_unpack(towns, cell[k][0] * 128, cell[k][1] * 128, 128, 128), 74, 74);
        rl_keep(name, &p);
    }
    /* Cards: the game's unit panels with its paper inside. */
    const RiFile chips = ri_entry(chip, 0);
    RiPic sheet = ri_get(chip, 0, "bt_parts_03"), cap = ri_unpack(ri_named(chips, "com_cap_base_01"), 0, 0, 0, 0);
    RiPic big = rl_card(&sheet, &wall, RC_BIG, RC_TALL, 1, 1), small = rl_card(&sheet, &wall, RC_SMALL, RC_TALL, 0, 4), lit = rl_card(&sheet, &wall, RC_SMALL, RC_TALL, 1, 4);
    static const struct { int x, w; } caps[3] = {{14, 350}, {380, 296}, {14, 284}};
    for (unsigned k = 0; k < 3; ++k) {
        p = ri_nine(&cap, 0, 0, 127, 27, caps[k].w, 27, 12, 4, 12, 4);
        ri_over(k < 2 ? &big : &small, &p, RL_ROOM + caps[k].x, RL_ROOM + 14);
        if (k == 2) ri_over(&lit, &p, RL_ROOM + caps[k].x, RL_ROOM + 14);
        ri_free(&p);
    }
    rl_keep("big", &big); rl_keep("small", &small); rl_keep("smallhot", &lit);
    /* The game's question window: its frame, its heading, the bar of the answer under the cursor. */
    p = ri_unpack(ri_named(chips, "bt_parts02"), 300, 352, 128, 128); rl_keep("ask_win", &p);
    p = ri_nine(&cap, 0, 0, 127, 27, 1094, 28, 12, 4, 12, 4); rl_keep("ask_cap", &p);
    p = rl_sized(ri_get(common, 0, "com_selecter_02"), RQ_ROW_W, 58); rl_keep("ask_bar", &p);
    /* The page of options: the same, wider, and the dark plate of the word that counts. */
    p = ri_nine(&cap, 0, 0, 127, 27, OP_WIDE - 74, 28, 12, 4, 12, 4); rl_keep("opt_cap", &p);
    p = rl_sized(ri_get(common, 0, "com_selecter_02"), OP_BAR_W, OP_BAR_H); rl_keep("opt_bar", &p);
    p = ri_nine(&cap, 0, 0, 127, 27, 196, 42, 12, 4, 12, 4); rl_keep("opt_on", &p);
    /* The Chaos Gate: its two sheets of paper. */
    p = rl_card(&sheet, &wall, GC_W, GC_H, 1, 5);
    { RiPic top = ri_nine(&cap, 0, 0, 127, 27, GC_W - 28, 27, 12, 4, 12, 4); ri_over(&p, &top, RL_ROOM + 14, RL_ROOM + 14); ri_free(&top); }
    rl_keep("cg_paper", &p);
    ri_free(&sheet); ri_free(&cap); ri_free(&wall);
    p = ri_get(chip, 0, "cmd_menu_text_bg"); rl_keep("plate", &p);
    /* Rows, marks, symbols. */
    RiPic bar = ri_get(common, 0, "com_selecter_04"), go = ri_scale(&bar, 4, 0, 500, 60, 300, 60), hot = ri_scale(&bar, 4, 0, 500, 60, 300, 60), over = ri_scale(&bar, 4, 0, 500, 60, 206, 92);
    ri_over(&hot, &go, 0, 0);
    rl_keep("go", &go); rl_keep("gohot", &hot); rl_keep("placehot", &over);
    ri_free(&bar);
    p = rl_sized(ri_get(icons, 0, "com_icon_0084_00"), 56, 56); rl_keep("swords", &p);
    p = rl_sized(ri_get(icons, 0, "com_icon_0259_00"), 64, 64); rl_keep("cycle", &p);
    p = ri_get(common, 0, "org_unit_panel_02");
    for (int i = 0; i < p.w * p.h && p.p; ++i) { const uint32_t c = p.p[i]; const long a = lrintf((float)(c >> 24) * 1.1f); p.p[i] = RI_INK(lrintf((float)(c & 255) * .66f), lrintf((float)(c >> 8 & 255) * .73f), lrintf((float)(c >> 16 & 255) * .84f), a > 255 ? 255 : a); }
    rl_keep("tile", &p);
    RiPic frame = ri_get(common, 0, "org_class_frame_0000_00");
    p = ri_nine(&frame, 0, 0, frame.w, frame.h, 152, 226, 30, 30, 30, 30); rl_keep("mark", &p);                  /* down to the edge of the screen: the stones for the traits lie inside */
    /* The window of the roll: the same frame, mostly open in the middle. */
    p = ri_nine(&frame, 0, 0, frame.w, frame.h, 330, 372, 30, 30, 30, 30);
    RiMask hole = rm_new(330, 372), in = rm_rounded(296, 338, 10);
    for (int j = 0; j < 338 && hole.a && in.a; ++j) for (int i = 0; i < 296; ++i) hole.a[(size_t)(j + 17) * 330 + i + 17] = in.a[(size_t)j * 296 + i];
    rm_blur(&hole, 1);
    for (int i = 0; i < 330 * 372 && p.p && hole.a; ++i) { const unsigned keep = 255 - hole.a[i] * 195 / 255; p.p[i] = (p.p[i] & 0xffffff) | (p.p[i] >> 24) * keep / 255 << 24; }
    rl_keep("rl_slot", &p);
    free(hole.a); free(in.a); ri_free(&frame);
    p = ri_get(common, 0, "com_num_times"); rl_keep("times", &p);
    p = rl_sized(ri_get(common, 0, "com_parts00_com_parts00_cursol_0_3"), 88, 55); rl_keep("wing", &p);
    p = ri_get(common, 0, "com_cursor_panel_01"); rl_keep("hand", &p);
    for (unsigned k = 1; k <= 8; ++k) {
        char name[40];
        sprintf(name, "com_parts00_element_64_000%u_00", k - 1);
        p = rl_sized(ri_get(common, 0, name), 52, 52);
        sprintf(name, "el%u", k);
        rl_keep(name, &p);
    }
    /* A golden ring round the icon under the cursor: ours, there is no picture of it. */
    p = ri_new(92, 92);
    RiMask glow = rm_new(92, 92), disc = rm_rounded(78, 78, 39);
    for (int j = 0; j < 78 && glow.a && disc.a; ++j) for (int i = 0; i < 78; ++i) glow.a[(size_t)(j + 7) * 92 + i + 7] = disc.a[(size_t)j * 78 + i];
    rm_blur(&glow, 4);
    ri_ink(&p, &glow, 0, 0, RI_INK(255, 196, 60, 0), 255);
    for (int j = 0; j < 92 && p.p; ++j)
        for (int i = 0; i < 92; ++i) {
            const float dx = (float)i - 45.5f, dy = (float)j - 45.5f, r = sqrtf(dx * dx + dy * dy);
            uint32_t *q = p.p + j * 92 + i;
            const float line = r > 34.5f || r < 31 ? 0 : 1, open_ = r < 31.5f ? 0 : r > 32.5f ? 1 : r - 31.5f;
            if (line > 0) *q = ri_mix(*q, RI_INK(255, 240, 170, 255));
            *q = (*q & 0xffffff) | (uint32_t)lrintf((float)(*q >> 24) * open_) << 24;
        }
    rl_keep("ring", &p);
    free(glow.a); free(disc.a);
    free(world.p); free(parts.p); free(common.p); free(chip.p); free(icons.p);
}

/* ---- second worker: the roll's banner and lights, item icons ---- */
static void rl_roll(void) {
    const RiFile menus = ri_file(L"Data\\menu\\menu_layout.dat"), symbols = ri_file(L"Data\\menu\\texture_x4\\com_icon.dat");
    enum { W = 960, H = 214, GW = 760, GH = 330 };
    RiPic band = ri_new(W, H), glow = rl_sized(ri_get(menus, 24, "at_parts_light_blur_01"), GW, GH), line = rl_sized(ri_get(menus, 26, "bt_parts00_partiion_0001_00"), 900, 10);
    for (int j = 4; j < H - 4 && band.p; ++j)
        for (int i = 0; i < W; ++i) {
            const float s = (float)(i < W - 1 - i ? i : W - 1 - i) / 150, v = s > 1 ? 1 : s;
            band.p[(size_t)j * W + i] = RI_INK(14, 10, 8, lrintf(222 * v * v * (3 - 2 * v)));
        }
    int mid = 0;
    for (int i = 0; i < GW * GH && glow.p; ++i) { const unsigned a = (glow.p[i] >> 24) * 3 / 2; glow.p[i] = (glow.p[i] & 0xffffff) | (a > 255 ? 255 : a) << 24; }
    for (int j = 1; j < GH && glow.p; ++j) if (glow.p[(size_t)j * GW + GW / 2] >> 24 > glow.p[(size_t)mid * GW + GW / 2] >> 24) mid = j;
    for (int j = 0; j < H / 2 && glow.p && band.p; ++j)
        for (int i = 0; i < GW; ++i) {
            const uint32_t c = mid + j < GH ? glow.p[(size_t)(mid + j) * GW + i] : 0;
            uint32_t *down = band.p + (size_t)(H / 2 + j) * W + 100 + i, *up = band.p + (size_t)(H / 2 - 1 - j) * W + 100 + i;
            *down = ri_mix(*down, c); *up = ri_mix(*up, c);
        }
    for (int k = 0; k < 4; ++k) ri_over(&band, &line, 30, k & 1 ? H - 10 : 0);
    rl_keep("rl_band", &band);
    ri_free(&glow); ri_free(&line);
    RiPic p = rl_sized(ri_get(menus, 49, "flash_effect_00"), 256, 256);
    for (int i = 0; i < p.w * p.h && p.p; ++i) {             /* for adding light: how bright it is, as alpha */
        const uint32_t c = p.p[i];
        unsigned v = c & 255;
        if ((c >> 8 & 255) > v) v = c >> 8 & 255;
        if ((c >> 16 & 255) > v) v = c >> 16 & 255;
        p.p[i] = 0xffffffu | v * (c >> 24) / 255 << 24;
    }
    for (int j = 0; j < p.h && p.p; ++j)                    /* its two halves do not meet: seen when it is drawn large */
        for (int i = 0; i < 20; ++i) {
            uint32_t *a = p.p + (size_t)j * p.w + p.w / 2 - 1 - i, *b = p.p + (size_t)j * p.w + p.w / 2 + i;
            const int one = (int)(*a >> 24), two = (int)(*b >> 24), to = (two - one) * (20 - i) / 40;
            *a = 0xffffffu | (uint32_t)(one + to) << 24; *b = 0xffffffu | (uint32_t)(two - to) << 24;
        }
    rl_keep("rl_flash", &p);
    p = ri_get(menus, 49, "Select_2"); rl_keep("rl_ring", &p);
    p = ri_get(menus, 26, "bt_result_unit_panel_01"); rl_keep("rl_tile", &p);
    p = ri_unpack(ri_named(ri_entry(menus, 63), "spark01"), 723, 354, 66, 41); rl_keep("rl_spark", &p);
    p = ri_new(32, 32);
    for (int i = 0; i < 1024 && p.p; ++i) { const float dx = (float)(i % 32) - 15.5f, dy = (float)(i / 32) - 15.5f, r = dx * dx + dy * dy; const float v = 255 * (1.1f * expf(-r / 9) + .55f * expf(-r / 52)); p.p[i] = RI_INK(255, 226, 150, v > 255 ? 255 : lrintf(v)); }
    rl_keep("rl_glint", &p);
    /* What can be won. These files are kept: rewards ask for more of them later. */
    rl_items[0] = ri_file(L"Data\\menu\\texture_x4\\itemicon.dat"); rl_items[1] = ri_file(L"Data\\menu\\texture_x4\\en-us\\itemicon.dat");
    rl_items[2] = ri_file(L"Data\\menu\\texture_x4\\spell_icon.dat"); rl_items[3] = ri_file(L"Data\\menu\\texture_x4\\en-us\\spell_icon.dat");
    for (unsigned i = 0; i < rl_ref.n_icons; ++i) {
        uint32_t dots[64 * 64];
        const RiPic icon = {64, 64, dots};
        if (!rush_item(rl_ref.icons[i].icon, rl_ref.icons[i].kind, dots)) continue;
        p = ri_size(&icon, 52, 52);
        rl_keep(rl_ref.icons[i].name, &p);
    }
    /* Money: the sack from the shop's own menu. */
    p = rl_sized(ri_get(symbols, 0, "com_icon_0081_00"), 52, 52); rl_keep("goth", &p);
    free(menus.p); free(symbols.p);
}
/* Any thread, once rush_live is 1. An item, or an arcana (tone RUSH_ARCANA). */
int rush_item(unsigned icon, unsigned tone, uint32_t *out) {
    char name[40];
    const unsigned arcana = tone == RUSH_ARCANA;
    for (unsigned k = 0; k < (arcana ? 1 : 11); ++k) {       /* some icons are only there in one colour */
        const unsigned t = k ? k - 1 : tone;
        if (arcana) sprintf(name, "icon_spell_%04u", icon % 10000); else sprintf(name, "item_icon_%04u_%02u", icon, t);
        for (unsigned from = 0; from < 2; ++from) {
            RiPic p = ri_unpack(ri_named(ri_entry(rl_items[from + 2 * arcana], 0), name), 0, 0, 0, 0);
            const int fine = p.p && p.w == 64 && p.h == 64;
            if (fine) memcpy(out, p.p, 64 * 64 * 4);
            ri_free(&p);
            if (fine) return 1;
        }
    }
    return 0;
}

/* ---- fourth worker: the cards of the rewards ---- */
/* How bright a picture on black is, as the alpha of plain white: for adding light in any colour. */
static void rl_light(RiPic *p) {
    for (int i = 0; i < p->w * p->h && p->p; ++i) {
        const uint32_t c = p->p[i];
        unsigned v = c & 255;
        if ((c >> 8 & 255) > v) v = c >> 8 & 255;
        if ((c >> 16 & 255) > v) v = c >> 16 & 255;
        p->p[i] = 0xffffffu | v * (c >> 24) / 255 << 24;
    }
}
static void rl_deal(void) {
    const RiFile parts = ri_file(L"Data\\menu\\menu_parts.dat"), menus = ri_file(L"Data\\menu\\menu_layout.dat"), chip = ri_file(L"Data\\menu\\texture_x4\\layout_chip.dat"),
                 symbols = ri_file(L"Data\\menu\\texture_x4\\com_icon.dat"), fortune = ri_file(L"Data\\menu\\texture_x4\\bt_fortune.dat"), world = ri_file(L"Data\\worldmap\\Worldmap.dat");
    const int wide = CH_W + 2 * RL_ROOM, tall = CH_H + 2 * RL_ROOM;
    RiPic wall = ri_get(parts, 32, "org_wallpaper"), sheet = ri_get(chip, 0, "bt_parts_03"), cap = ri_unpack(ri_named(ri_entry(chip, 0), "com_cap_base_01"), 0, 0, 0, 0);
    /* The front: the game's gold unit panel with its paper, a caption bar on top. */
    RiPic front = rl_card(&sheet, &wall, CH_W, CH_H, 1, 3), back = rl_card(&sheet, &wall, CH_W, CH_H, 1, 5), p = ri_nine(&cap, 0, 0, 127, 27, CH_W - 28, 27, 12, 4, 12, 4);
    ri_over(&front, &p, RL_ROOM + 14, RL_ROOM + 14);
    ri_free(&p); ri_free(&wall); ri_free(&sheet); ri_free(&cap);
    /* The back: the tapestry of the title screen inside the same frame. */
    RiPic cloth = ri_get(menus, 63, "title_bg");
    RiPic part = ri_scale(&cloth, 566, 0, 1080.f * (CH_W - 28) / (CH_H - 28), 1080, CH_W - 28, CH_H - 28);
    RiMask in = rm_rounded(CH_W - 28, CH_H - 28, 9);
    for (int j = 0; j < part.h && part.p && in.a; ++j)
        for (int i = 0; i < part.w; ++i) {
            const float dx = ((float)i / (float)part.w - .5f) * 2, dy = ((float)j / (float)part.h - .5f) * 2, r = dx * dx + dy * dy, dim = 1.1f - .33f * r;
            uint32_t *q = part.p + (size_t)j * part.w + i;
            *q = RI_INK(lrintf((float)(*q & 255) * dim), lrintf((float)(*q >> 8 & 255) * dim * .96f), lrintf((float)(*q >> 16 & 255) * dim * .9f), in.a[(size_t)j * part.w + i]);
        }
    ri_over(&back, &part, RL_ROOM + 14, RL_ROOM + 14);
    free(in.a); ri_free(&part);
    rl_keep("ch_front", &front); rl_keep("ch_back", &back);
    p = rl_sized(cloth, 960, 540); rl_keep("ch_cloth", &p);                              /* what lies behind the things on a card */
    /* Light: a frame round the card, rays, and what the gods of the elements send. */
    RiPic square = ri_get(fortune, 0, "bt_fortune_square_0000_00");
    p = ri_nine(&square, 0, 0, square.w, square.h, wide, tall, 60, 56, 60, 56);
    for (int i = 0; i < p.w * p.h && p.p; ++i) p.p[i] |= 0xffffffu;
    rl_keep("ch_glow", &p); ri_free(&square);
    p = ri_get(parts, 17, "bt_radial_effect_00"); rl_light(&p); rl_keep("ch_rays", &p);
    static const char *const god[6] = {"0000_30_Hahnela", "0001_35_Vaasa", "0002_35_Nestharot", "0003_15_Greuza", "0004_30_Xoshonell", "0005_35_Lyuneram"};
    for (unsigned k = 0; k < 6; ++k) {
        char name[40];
        sprintf(name, "chmake_god_%s", god[k]);
        p = rl_sized(ri_get(parts, 18, name), 420, 420);
        sprintf(name, "ch_el%u", k + 1);
        rl_keep(name, &p);
    }
    /* The plates items lie on, by rarity, with the frame the game puts round them. */
    static const char *const plate[7] = {"01", "01_01", "01_02", "02", "01_03", "04_00", "04_01"};
    RiPic rim = ri_get(parts, 14, "pt_itemicon_frm_01");
    for (unsigned k = 0; k < 7; ++k) {
        char name[48];
        sprintf(name, "pt_itemicon_back_rare_%s", plate[k]);
        p = ri_get(parts, 22, name);
        if (rim.w == p.w) ri_over(&p, &rim, 0, 0);
        sprintf(name, "ch_pl%u", k);
        rl_keep(name, &p);
    }
    ri_free(&rim);
    p = ri_get(parts, 31, "bt_parts00_skillup_0000_00"); rl_keep("ch_tier", &p);
    p = rl_sized(ri_get(symbols, 0, "com_icon_0081_00"), 192, 192); rl_keep("ch_goth", &p);
    p = ri_unpack(ri_entry(world, 0), 4 * 128, 1 * 128, 128, 128); rl_keep("ch_town", &p);
    free(parts.p); free(menus.p); free(chip.p); free(symbols.p); free(fortune.p); free(world.p);
}

/* ---- third worker: typefaces, words, class tables, enemy rows, unit poses ---- */
static int rl_fonts(void) {
    size_t n = 0, at = 0;
    unsigned found = 0;
    uint8_t *f = rf_open(L"Data\\Font\\en-us.dat", &n);
#define RL_BE(p) ((uint32_t)(p)[0] << 24 | (uint32_t)(p)[1] << 16 | (uint32_t)(p)[2] << 8 | (p)[3])
    while (f && found < 4 && at + 300 < n) {
        const uint8_t *p = f + at;
        if (at > 4 && !memcmp(p, "ttcf", 4) && rf_u32(p - 4) < n - at) { at += rf_u32(p - 4); continue; }      /* the large Asian typefaces */
        const unsigned tables = p[4] << 8 | p[5];
        size_t end = 0;
        if (RL_BE(p) == 0x10000 && tables >= 6 && tables <= 32)
            for (unsigned i = 0; i < tables; ++i) {
                const uint8_t *t = p + 12 + 16 * i;
                const size_t last = (size_t)RL_BE(t + 8) + RL_BE(t + 12);
                if (t[0] < 32 || t[0] > 126 || t[1] < 32 || t[1] > 126 || t[2] < 32 || t[2] > 126 || t[3] < 32 || t[3] > 126 || last > n - at) { end = 0; break; }
                if (last > end) end = last;
            }
        if (!end) { ++at; continue; }
        DWORD added = 0;
        if (AddFontMemResourceEx((void *)p, (DWORD)((end + 3) & ~(size_t)3), NULL, &added) && added) ++found;
        at += end;
    }
#undef RL_BE
    free(f);
    return found == 4;
}
static int rl_blank(wchar_t c) { return c == 32 || (c >= 9 && c <= 13) || (c >= 28 && c <= 31) || c == 0x85 || c == 0xa0 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000; }
/* One of the game's texts without its colour and button codes, on one line. */
static unsigned rl_plain(wchar_t *out, unsigned room, const char *s) {
    static const char code[] = "\xef\xa3\xbf";
    char *raw = malloc(strlen(s) + 1), *w = raw;
    unsigned n = 0;
    if (!raw) return 0;
    while (*s) {
        if (!memcmp(s, code, 3)) {
            const uint8_t c = (uint8_t)s[3];
            const char *end;
            if (c == 0x95 && s[4] == 2 && s[5] == 1 && s[6] && (end = strstr(s + 7, "\xef\xa3\xbf\x96"))) { s = end + 4; continue; }      /* an aside for the undead */
            if (c == 0x80) { *w++ = ' '; s += 4; continue; }
            if (c == 0x84 && s[4] == 1 && (uint8_t)s[5] == 255 && s[6] == 1 && s[7] == 1) { s += 8; continue; }
        }
        *w++ = *s++;
    }
    *w = 0;
    int gap = 0;
    for (const uint8_t *p = (const uint8_t *)raw; *p && n + 1 < room;) {
        const char *end;
        if ((*p == '<' || *p == '{') && (end = strchr((const char *)p, *p == '<' ? '>' : '}'))) { p = (const uint8_t *)end + 1; continue; }
        wchar_t c = *p++;
        if (c >= 0xe0 && (p[0] & 0xc0) == 0x80 && (p[1] & 0xc0) == 0x80) { c = (wchar_t)((c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63)); p += 2; }
        else if (c >= 0xc0 && (p[0] & 0xc0) == 0x80) { c = (wchar_t)((c & 31) << 6 | (p[0] & 63)); ++p; }
        if (rl_blank(c)) { gap = n > 0; continue; }
        if (gap) out[n++] = L' ';
        gap = 0;
        if (n + 1 < room) out[n++] = c;
    }
    out[n] = 0;
    free(raw);
    return n;
}
static RushName rl_names[256];
static RushText rl_texts[RTX_COUNT];
static wchar_t *rl_place(const RushPiece *p, unsigned *room) {
#define RL_AT(list, count, member) (p->row < (count) ? (*room = sizeof (list)[0].member / 2, (wchar_t *)(list)[p->row].member) : NULL)
    switch (p->table) {
    case 0: return RL_AT(rl_texts, RTX_COUNT, text);
    case 1: return p->field == 0 ? RL_AT(rl_names, 256, one) : p->field == 1 ? RL_AT(rl_names, 256, her) : RL_AT(rl_names, 256, help);
    case 2: return p->field == 0 ? RL_AT(rush_data.maps, rush_data.n_maps, name) : RL_AT(rush_data.maps, rush_data.n_maps, floor);
    case 3: return RL_AT(rush_data.goals, rush_data.n_goals, text);
    case 4: return RL_AT(rush_data.prizes, rush_data.n_prizes, text);
    }
#undef RL_AT
    return NULL;
}
static void rl_write(const RushPiece *p, const wchar_t *from, unsigned n) {
    unsigned room = 0;
    wchar_t *to = rl_place(p, &room);
    if (to && p->from + p->count <= n && p->at + p->count < room) memcpy(to + p->at, from + p->from, p->count * 2u);
}
static unsigned rl_words(void) {
    size_t n = 0;
    unsigned done = 0;
    uint8_t *file = rf_open(L"Data\\localize\\LocalizeText_en-us.dat", &n);
    const RiFile pack = {file, n};
    wchar_t *text = malloc(8192 * sizeof *text);
    unsigned own = 0;
    while (own < rl_ref.n_pieces && !rl_ref.pieces[own].key) { rl_write(rl_ref.pieces + own, rl_ref.own, rl_ref.n_own); ++own; ++done; }
    for (unsigned e = 0; file && text && e < 256; ++e) {
        const RiFile part = ri_entry(pack, e);
        if (part.n < 16 || memcmp(part.p, "txte", 4) || rf_u32(part.p + 12) != 32) continue;
        const unsigned rows = rf_u32(part.p + 4);
        const size_t head = rf_u32(part.p + 8);
        if (head + 32ull * rows > part.n) continue;
        for (unsigned i = 0; i < rows; ++i) {
            const size_t k = rf_u32(part.p + head + 32 * i), v = rf_u32(part.p + head + 32 * i + 8);
            if (k >= part.n || v >= part.n) continue;
            const size_t length = strnlen((const char *)part.p + k, part.n - k);
            const uint32_t key = rl_crc(part.p + k, length);
            unsigned lo = own, hi = rl_ref.n_pieces;
            while (lo < hi) { const unsigned m = (lo + hi) / 2; if (rl_ref.pieces[m].key < key) lo = m + 1; else hi = m; }
            if (lo >= rl_ref.n_pieces || rl_ref.pieces[lo].key != key || !memchr(part.p + v, 0, part.n - v)) continue;
            const unsigned whole = rl_plain(text, 8192, (const char *)part.p + v);
            for (; lo < rl_ref.n_pieces && rl_ref.pieces[lo].key == key; ++lo, ++done) rl_write(rl_ref.pieces + lo, text, whole);
        }
    }
    free(text); free(file);
    return done;
}
/* "xlce" tables: how many rows, where they begin, how long one is. */
static const uint8_t *rl_row(RiFile t, unsigned i) {
    if (t.n < 16 || memcmp(t.p, "xlce", 4)) return NULL;
    const uint64_t count = rf_u32(t.p + 4), head = rf_u32(t.p + 8), size = rf_u32(t.p + 12);
    return i < count && head + count * size <= t.n ? t.p + head + i * size : NULL;
}
/* A row of a battle turned into somebody who joins at level 1, the way the rows of story recruits look. Class, sheet and name
 * are our own list's. Gear and spells are left to the game (+0x1B: it picks spells that belong to class and level).
 * The first weapon skill of the row stays where our list has none. */
static void rl_newcomer(RushFoe *f, const RushWho *who) {
    static const uint8_t none[] = {4, 9, 0x0a, 0x0b, 0x0c, 0x0e, 0x0f, 0x12, 0x13, 0x19, 0x1a, 0x1d, 0x1e, 0x1f, 0x20, 0x94, 0x95, 0x96, 0x97, 0x99, 0x9a, 0x9b};
    uint8_t *b = f->row;
    unsigned weapon = b[6] == who->job ? rf_u16(b + 0x22) : 0;
    for (unsigned i = 0; i < sizeof none; ++i) b[none[i]] = 0;
    for (unsigned i = 4; i--;) if (who->skill[i] && who->skill[i] <= 20) weapon = who->skill[i];
    b[8] = b[0x0d] = b[0x10] = b[0x11] = b[0x1b] = b[0x1c] = 1;
    memset(b + 0x22, 0, 0x8e - 0x22);
    if (weapon && weapon <= 20) { b[0x22] = (uint8_t)weapon; b[0x24] = 1; }
    f->pad = who->kind != 1 || b[6] != who->job;             /* not fit to stand in for an enemy */
    f->job = b[6] = who->job;
    memcpy(b + 2, &who->sheet, 2);
    memcpy(b, &who->name, 2);
}
static RushFoe *rl_soldiers(const RushRef *ref, unsigned n, const RushWho *who) {
    RushFoe *out = calloc(n, sizeof *out);
    uint8_t *done = calloc(n, 1);
    for (unsigned i = 0; out && done && i < n; ++i) {
        if (done[i]) continue;
        const char *name = rf_path(rl_body.table, rl_body.n_table, 1001, ref[i].file);
        wchar_t path[160];
        RiFile file = {0};
        if (name && strlen(name) < 120 && !strstr(name, "..") && !strchr(name, ':')) {
            swprintf(path, 160, L"Data\\%hs", name);
            for (wchar_t *p = path; *p; ++p) if (*p == L'/') *p = L'\\';
            file = ri_file(path);
        }
        const RiFile rows = ri_entry(file, 0), looks = ri_entry(file, 1);
        for (unsigned k = i; k < n; ++k) {
            if (done[k] || ref[k].file != ref[i].file) continue;
            done[k] = 1;
            const uint8_t *r = rl_row(rows, ref[k].row);
            /* A battle that was changed by a mod may hold somebody else there now. */
            if (!r || rf_u32(rows.p + 12) < 196 || rf_u16(r + 2) != ref[k].sheet || looks.n < 16 + 8ull * ref[k].row + 8) continue;
            RushFoe *f = out + k;
            uint8_t *b = f->row;
            memcpy(b, r, 196);
            memcpy(&f->actor, looks.p + 16 + 8 * ref[k].row, 8);
            f->job = ref[k].job; f->low = ref[k].low; f->gear = ref[k].gear; f->later = (uint8_t)ref[k].later;
            if (who) rl_newcomer(f, who + k);
            else {                                           /* an enemy: level, gear and place are decided later */
                b[4] = b[8] = b[9] = b[0x0a] = b[0x0b] = b[0x0c] = b[0x0f] = b[0x19] = b[0x96] = b[0x97] = b[0x9a] = 0;
                b[0x0d] = 1;
            }
        }
        free(file.p);
    }
    free(done);
    /* Whoever is missing is replaced by another of the same class, or anybody. Somebody who joins keeps
     * class, sheet, name and skills of their own: only the flags and the element were in the row. */
    unsigned lost = 0, any = 0;
    while (out && any < n && !out[any].actor) ++any;
    for (unsigned i = 0; out && any < n && i < n; ++i) {
        if (out[i].actor) continue;
        unsigned with = any;
        for (unsigned k = 0; k < n; ++k) if (out[k].actor && ref[k].job == ref[i].job) { with = k; break; }
        out[i] = out[with];
        if (who) { rl_newcomer(out + i, who + i); out[i].row[0x98] = 0; out[i].pad = 1; }
        ++lost;
    }
    if (lost) rush_log("Rush: %u of %u soldiers were changed in this game and are skipped.", lost, n);
    if (any == n) { free(out); out = NULL; }
    return out;
}
/* The rows companions of a rival are made from: real ones, without what belonged to their battle. The same rules
 * as in the editor (companion_candidate in backend/rivals.py). A row that is somebody else now stays empty. */
static void rl_donors(void) {
    static const uint8_t none[] = {4, 8, 9, 10, 11, 14, 15, 30, 32, 33, 150, 151, 154, 155, 177, 195};
    const unsigned n = rush_data.n_rival_donors;
    uint8_t (*out)[196] = calloc(n, sizeof *out);
    for (unsigned i = 0; out && i < n; ++i) {
        const RushDonor *d = rush_data.rival_donors + i;
        unsigned first = 0;
        while (first < i && rush_data.rival_donors[first].file != d->file) ++first;
        if (first < i) continue;                             /* its file has been read already */
        const char *name = rf_path(rl_body.table, rl_body.n_table, 1001, d->file);
        wchar_t path[160];
        RiFile file = {0};
        if (name && strlen(name) < 120 && !strstr(name, "..") && !strchr(name, ':')) {
            swprintf(path, 160, L"Data\\%hs", name);
            for (wchar_t *p = path; *p; ++p) if (*p == L'/') *p = L'\\';
            file = ri_file(path);
        }
        const RiFile rows = ri_entry(file, 0);
        for (unsigned k = i; k < n; ++k) {
            const RushDonor *e = rush_data.rival_donors + k;
            const uint8_t *r = e->file == d->file ? rl_row(rows, e->row) : NULL;
            const int hawk = e->job == 58 && e->sheet >= 167 && e->sheet <= 170;       /* a Vartan out of a hawkman's row */
            if (!r || rf_u32(rows.p + 12) < 196 || rf_u16(r + 2) != e->sheet || (r[6] != e->job && !hawk) || r[0x10] != 2 || rf_u16(r) || !r[5]) continue;
            uint8_t *b = out[k];
            memcpy(b, r, 196);
            if (hawk) { b[6] = 58; memset(b + 0x22, 0, 0x96 - 0x22); b[148] = e->element; }
            for (unsigned z = 0; z < sizeof none; ++z) b[none[z]] = 0;
            b[13] = 1;
            if (b[21] > 55) b[21] = 55;
            memset(b + 0x4a, 0, 60); memset(b + 0xad, 0, 4); memset(b + 0xb2, 0, 16);
        }
        free(file.p);
    }
    rush_data.rival_rows = (const uint8_t (*)[196])out;
}
static int rl_tables(void) {
    const RiFile battle = ri_file(L"Data\\battle\\battle_data_release.dat"), sheets = ri_entry(battle, 23), classes = ri_entry(battle, 14), things = ri_entry(battle, 38), banks = ri_entry(battle, 0), colours = ri_entry(battle, 2);
    int ok = 0;
    rl_body.table = rf_plain(L"Data\\FileTable.bin", &rl_body.n_table);
    if (rl_row(sheets, 0) && rl_row(classes, 0) && rl_row(things, 0) && rf_u32(sheets.p + 12) > 0x3d && rf_u32(classes.p + 12) > 0x95 && banks.n && (rl_body.banks.p = malloc(banks.n))) {
        const unsigned a = rf_u32(sheets.p + 4), b = rf_u32(classes.p + 4), c = rf_u32(things.p + 4);
        RushSheet *s = calloc(a, sizeof *s);
        RushClass *k = calloc(b, sizeof *k);
        RushObject *o = calloc(c, sizeof *o);
        unsigned n = 0;
        ok = s && k && o;
        for (unsigned i = 0; ok && i < a; ++i) { const uint8_t *r = rl_row(sheets, i); s[i] = (RushSheet){rf_u16(r + 0x3a), r[0x3c], r[0x3d], r[3], 0, 0}; }
        for (unsigned i = 0; ok && i < rush_data.n_rules; ++i) {                                     /* a body and colours of their own during a run: the upgraded beast people (rush_pool.h) */
            const RushRule *r = rush_data.rules + i;
            if (r->table != RUSH_SHEETS || r->row >= a) continue;
            if (r->column == 0x3a) s[r->row].actor = r->value;
            if (r->column == 0x3c) s[r->row].family = (uint8_t)r->value;
            if (r->column == 0x3d) s[r->row].palette = (uint8_t)r->value;
        }
        for (unsigned i = 0; ok && i < b; ++i) { const uint8_t *r = rl_row(classes, i); k[i] = (RushClass){rf_u16(r + 0x90), rf_u16(r + 0x92), r[0x94], r[0x95], r[0x59] == 1 || i == 55, r[0x98]}; }          /* 55, Princess: rush_own_look() */
        for (unsigned i = 0; ok && i < rush_data.n_rules; ++i) { const RushRule *r = rush_data.rules + i; if (r->table == RUSH_CLASSES && r->column == 0x94 && r->row < b) k[r->row].palette = (uint8_t)r->value; }     /* Aym and Allocer: the colours of their own battles */
        /* The game's small faces of the large monsters; everybody else is cut out of the sprite (rush_heads.h). */
        RiFile small = ri_file(L"Data\\menu\\texture_x4\\com_class.dat");
        const RiFile faces = ri_entry(small, 0);
        uint8_t had[256] = {0};
        for (unsigned i = 0; ok && i < b; ++i) {
            char name[40];
            if (!k[i].family || k[i].face == 255 || had[k[i].face]++) continue;
            snprintf(name, sizeof name, "com_class00_face%04u_00", k[i].face);
            RiPic p = ri_unpack(ri_named(faces, name), 0, 0, 0, 0);
            if (!p.p) continue;
            snprintf(name, sizeof name, "fc%u", k[i].face);
            rl_keep(name, &p);
        }
        free(small.p);
        /* How plants, rocks and barrels are cut from their sheet (first picture). */
        for (unsigned i = 0; ok && i < c; ++i) {
            const unsigned g = rl_row(things, i)[0x1c];
            if (g < 14 || g > 18) continue;
            const RiFile bank = ri_entry(banks, g);
            if (bank.n < 32 || memcmp(bank.p, "SAS3", 4)) continue;
            const size_t frames = rf_u32(bank.p + 8), at = rf_u32(bank.p + 16) >> 1;
            if (at >= bank.n || at + 4 + 14ull * bank.p[at] > bank.n) continue;
            for (unsigned q = 0; q < bank.p[at]; ++q) {
                const uint8_t *e = bank.p + at + 4 + 14 * q;
                if ((e[2] && e[2] != 2) || rf_u16(e)) continue;
                const size_t slot = frames + 4 + 4 * (size_t)e[4], from = slot + 4 <= bank.n ? rf_u32(bank.p + slot) : bank.n;
                if (from + 18 > bank.n || bank.p[from] || bank.p[from + 1] != 1) break;
                const uint8_t *z = bank.p + from + 6;
                o[n++] = (RushObject){(uint16_t)i, 0, rf_u16(z + 8), rf_u16(z + 10), rf_u16(z + 4), rf_u16(z + 6), (int16_t)rf_u16(z), (int16_t)rf_u16(z + 2)};
                break;
            }
        }
        memcpy(rl_body.banks.p, banks.p, banks.n);
        rl_body.banks.n = banks.n;
        /* The colours of all unit sprites: the first bank with twenty or more rows. */
        for (unsigned i = 0; i < 1024 && !rl_body.n_colours; ++i) {
            const RiFile d = ri_entry(colours, i);
            if (d.n < 36 || rf_u32(d.p)) continue;
            const size_t base = rf_u32(d.p + 24), table = rf_u32(d.p + 28), rows = rf_u32(d.p + 32);
            if (base != rf_u32(d.p + 20) || rows < 20 || rows > 256 || 16 + table + 4 * rows > d.n) continue;
            for (unsigned q = 0; q < rows && q < 64; ++q) {
                const size_t start = 16 + base + rf_u32(d.p + 16 + table + 4 * q);
                if (start + 12 > d.n || rf_u32(d.p + start + 4) < 1024 || start + rf_u32(d.p + start + 8) + 1024 > d.n) break;
                memcpy(rl_body.colours[q], d.p + start + rf_u32(d.p + start + 8), 1024);
                rl_body.n_colours = q + 1;
            }
        }
        rush_data.sheets = s; rush_data.n_sheets = a; rush_data.classes = k; rush_data.n_classes = b; rush_data.objects = o; rush_data.n_objects = n;
        ok = ok && n && rl_body.n_colours && rl_body.table;
    }
    free(battle.p);
    if (!ok) return 0;
    /* What the first town's shop sells at each stock level. Goods that also wait for something in the story are left out. */
    const RiFile menu = ri_file(L"Data\\menu\\menu_data.dat"), shelf = ri_entry(menu, 26);
    static uint16_t goods[2048][2];
    for (unsigned i = 0; rl_row(shelf, 0) && rf_u32(shelf.p + 12) >= 38 && i < 2048; ++i) {
        const uint8_t *r = rl_row(shelf, i);
        if (!r) break;
        if (!rf_u16(r) || !r[0x13] || rf_u32(r + 2) || rf_u32(r + 6) || rf_u16(r + 10)) continue;
        goods[rush_data.n_shelf][0] = (uint16_t)rf_u16(r); goods[rush_data.n_shelf++][1] = r[0x13];
    }
    rush_data.shelf = (const uint16_t (*)[2])goods;
    free(menu.p);
    rush_data.foes = rl_soldiers(rl_ref.foes, rl_ref.n_foes, NULL); rush_data.n_foes = rl_ref.n_foes;
    rush_data.heroes = rl_soldiers(rl_ref.heroes, rl_ref.n_heroes, rush_data.pool); rush_data.n_heroes = rl_ref.n_heroes;
    RushFoe *leads = rl_soldiers(rl_ref.leads, rl_ref.n_leads, NULL);
    for (unsigned i = 0; leads && i < rl_ref.n_leads; ++i) {
        const RushRef *is = rl_ref.leads + i;
        leads[i].pad = rf_u16(leads[i].row + 2) != is->sheet || !rf_u16(leads[i].row);       /* somebody else stands there in this game: not a leader */
        leads[i].least = !is->kind ? 0 : is->sheet == RUSH_OGRE_SHEET ? RUSH_LAST_LEVEL : RUSH_AURA_LEVEL;       /* kind: has an aura */
    }
    rush_data.leads = leads; rush_data.n_leads = leads ? rl_ref.n_leads : 0;
    RushFoe *crew = calloc(rl_ref.n_leads, sizeof *crew);                                    /* those who are on no other list, as they join */
    RushWho *their = calloc(rl_ref.n_leads, sizeof *their);
    for (unsigned i = 0; leads && crew && their && i < rl_ref.n_leads; ++i) {
        if (!leads[i].actor || leads[i].pad || !rush_data.yields[i].tier) continue;
        their[i] = (RushWho){.sheet = (uint16_t)rf_u16(leads[i].row + 2), .job = leads[i].job, .tier = rush_data.yields[i].tier, .kind = 2, .group = 255, .name = (uint16_t)rf_u16(leads[i].row)};
        crew[i] = leads[i];
        rl_newcomer(crew + i, their + i);
        crew[i].least = 0;
    }
    rush_data.crew = crew; rush_data.crew_who = their;
    rl_donors();
    return rush_data.foes && rush_data.heroes;
}

/* ---- placeholder words in the game's Mirage typeface, until there is art for them ---- */
static RiMask rl_script(const wchar_t *face, const wchar_t *s, int size, int gap) {
    RiMask out = {0};
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = 4096, .biHeight = -2 * size, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
    uint32_t *px = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bmp = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&px, NULL, 0) : NULL;
    HFONT font = CreateFontW(-size, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    if (bmp && px && font) {
        HGDIOBJ a = SelectObject(dc, bmp), b = SelectObject(dc, font);
        SIZE z = {0};
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        SetTextCharacterExtra(dc, gap);
        SetTextAlign(dc, TA_BASELINE | TA_LEFT);
        GetTextExtentPoint32W(dc, s, (int)wcslen(s), &z);
        TextOutW(dc, 40, size * 3 / 2, s, (int)wcslen(s));
        GdiFlush();
        out = rm_new(z.cx - gap + 80 < 4096 ? z.cx - gap + 80 : 4096, 2 * size);
        for (int j = 0; j < out.h && out.a; ++j) for (int i = 0; i < out.w; ++i) out.a[(size_t)j * out.w + i] = (uint8_t)px[(size_t)j * 4096 + i];
        SelectObject(dc, a); SelectObject(dc, b);
    }
    if (font) DeleteObject(font);
    if (bmp) DeleteObject(bmp);
    if (dc) DeleteDC(dc);
    return out;
}
static RiMask rl_letters(const wchar_t *s, int size, int gap) { return rl_script(L"Mirage", s, size, gap); }
static RiPic rl_ink(const RiMask *m, uint32_t rgb) {
    RiPic p = ri_new(m->w, m->h);
    for (int i = 0; i < m->w * m->h && p.p && m->a; ++i) p.p[i] = (rgb & 0xffffff) | (uint32_t)m->a[i] << 24;
    return p;
}
/* Large words the way the game writes WARNING!: cream letters, amber rim and light. 1024 by 100. */
static int rl_banner(const char *name, const wchar_t *s) {
    enum { K = 2, W = 1024 * K, H = 100 * K };
    RiMask m = rl_letters(s, 62 * K, 9 * K);
    RiPic word = rl_ink(&m, 0xffffff), wide = ri_scale(&word, 30, 0, (float)(m.w - 60), (float)m.h, (m.w - 60) * 112 / 100 < W - 40 ? (m.w - 60) * 112 / 100 : W - 40, m.h), big = ri_new(W, H);
    RiMask face = rm_new(W, H);
    for (int j = 0; j < H && face.a && wide.p; ++j)
        for (int i = 0; i < wide.w; ++i) { const int y = j + 62 * K * 3 / 2 - H / 2 - 21 * K; if (y >= 0 && y < wide.h) face.a[(size_t)j * W + (W - wide.w) / 2 + i] = (uint8_t)(wide.p[(size_t)y * wide.w + i] >> 24); }
    RiMask rim = rm_copy(&face), glow = rm_copy(&face);
    rm_grow(&rim, K); rm_blur(&rim, .5f * K); rm_grow(&glow, 2 * K); rm_blur(&glow, 4 * K);
    ri_ink(&big, &glow, 0, 0, RI_INK(240, 160, 30, 0), 217); ri_ink(&big, &rim, 0, 0, RI_INK(190, 116, 12, 0), 255); ri_ink(&big, &face, 0, 0, RI_INK(255, 246, 218, 0), 255);
    RiPic p = rl_sized(big, 1024, 100);
    const int ok = m.a && p.p;
    rl_keep(name, &p);
    ri_free(&word); ri_free(&wide); free(m.a); free(face.a); free(rim.a); free(glow.a);
    return ok;
}
/* A small plate with a word, like the game's own GUEST and TARGET; the rim in the colour of the rank. */
static void rl_plate(uint8_t *to, const wchar_t *s, uint32_t rim) {
    enum { K = 4, SIZE = 19 * K };
    RiPic big = ri_new(128 * K, 44 * K);
    RiMask m = rl_script(L"Tacos_Font", s, SIZE, 0);
    const int word = m.w - 80, wide = min(word + 16 * K, 118 * K), high = 27 * K, x = (128 * K - wide) / 2, y = (44 * K - high) / 2;
    RiMask pill = rm_rounded(max(wide, 8), high, high / 2), light = rm_new(128 * K, 44 * K);
    for (int j = 0; j < high && light.a && pill.a; ++j) for (int i = 0; i < wide; ++i) light.a[(size_t)(y + j) * light.w + x + i] = pill.a[(size_t)j * pill.w + i];
    RiMask in = rm_copy(&light);
    rm_grow(&light, 2 * K); rm_blur(&light, 1.25f * K);
    ri_ink(&big, &light, 0, 0, rim, 255);
    ri_ink(&big, &in, 0, 0, RI_INK(255, 248, 226, 0), 255);
    if (m.a && word > 0) {
        const int room = wide - 12 * K, w = min(word, room);
        RiPic ink = rl_ink(&m, RI_INK(120, 62, 14, 0)), sized = ri_scale(&ink, 40, 0, (float)word, (float)m.h, w, m.h);
        ri_over(&big, &sized, (128 * K - w) / 2, 22 * K + SIZE * 36 / 100 - SIZE * 3 / 2);
        ri_free(&ink); ri_free(&sized);
    }
    RiPic small = ri_size(&big, 128, 44);
    for (int j = 0; j < 11 && small.p; ++j) for (int i = 0; i < 32; ++i) rb_encode(to + (j * 32 + i) * 16, small.p + (size_t)j * 4 * 128 + i * 4, 128);
    ri_free(&small); ri_free(&big); free(pill.a); free(light.a); free(in.a); free(m.a);
}
/* A word for the title menu, in the typeface and with the shadow of the game's own there. */
static int rl_row_word(uint8_t *to, const wchar_t *s) {
    RiMask m = rl_letters(s, 47 * 4, 0);
    RiPic word = rl_ink(&m, 0xffffff);
    const int room = 536 - (124 - 10) + 10 - 8;              /* a long one is set a little closer: the picture ends there */
    RiPic small = ri_size(&word, min(m.w / 4, room), m.h / 4), card = ri_new(536, 80);
    ri_put(&card, &small, 124 - 10, 58 - 47 * 3 / 2);
    RiMask light = rm_new(536, 80), dark = rm_new(536, 80);
    for (int i = 0; i < 536 * 80 && light.a && dark.a && card.p; ++i) { light.a[i] = (uint8_t)(card.p[i] >> 24); if (i % 536 >= 2 && i >= 3 * 536) dark.a[i] = (uint8_t)(card.p[i - 3 * 536 - 2] >> 24); }
    rm_grow(&dark, 2); rm_blur(&dark, 2);
    if (card.p) memset(card.p, 0, 536 * 80 * 4);
    ri_ink(&card, &dark, 0, 0, 0, 235); ri_ink(&card, &light, 0, 0, 0xffffff, 255);
    for (int j = 0; j < 20 && card.p; ++j) for (int i = 0; i < 134; ++i) rb_encode(to + (j * 134 + i) * 16, card.p + (size_t)j * 4 * 536 + i * 4, 536);
    const int fine = m.a && card.p;
    ri_free(&word); ri_free(&small); ri_free(&card); free(m.a); free(light.a); free(dark.a);
    return fine;
}
/* ---- "FIGHT!" ---- */
/* Between the formation and the first turn the game shows the name of the place, a picture of 2048 by 256. Ours says FIGHT!, in the game's own letters:
 * F and I out of "Field of Fallen Shadow", the rest out of "Valley of Shadow and Light". Only the exclamation mark is drawn here (placeholder), in the
 * light those letters stand in. What is kept is the middle of the picture; around it there is nothing. */
static uint8_t rl_fight[FG_ROWS][FG_COLS][16];
static unsigned rl_columns(const RiPic *p, int (*run)[2], unsigned room) {      /* the letters of a name, from left to right: where their white is */
    unsigned n = 0;
    for (int x = 0, in = 0; p->p && x < p->w; ++x) {
        int white = 0;
        for (int y = 0; y < p->h && !white; ++y) { const uint32_t c = p->p[(size_t)y * p->w + x]; white = (c & 0xff) > 150 && (c >> 16 & 0xff) > 150 && c >> 24 > 200; }
        if (white && !in) { if (n == room) return 0; run[n][0] = x; }
        if (!white && in) run[n++][1] = x;
        in = white;
    }
    return n;
}
static float rl_mark(float x, float y) {                                         /* how far a point is from the exclamation mark; 0, 0 is the middle of its top */
    const float top = 5.6f, foot = 2.3f, high = 44, dot = 5.2f, low = 65.5f - dot;
    const float ax = x < 0 ? -x : x, slope = (top - foot) / high, len = sqrtf(1 + slope * slope);
    const float side = (ax - (top - slope * y)) / len, ends = y < 0 ? -y : y - high, ball = sqrtf(ax * ax + (y - low) * (y - low)) - dot;
    const float stem = side > 0 && ends > 0 ? sqrtf(side * side + ends * ends) : max(side, ends);
    return min(stem, ball);
}
static int rl_fighting(void) {
    enum { X = FG_LEFT * 4, Y = FG_TOP * 4, W = FG_COLS * 4, H = FG_ROWS * 4, REACH = 64, GAP = 12, MARK = 12 };
    int a[32][2], b[32][2], ok = 0;
    RiFile file[2] = {ri_file(L"Data\\menu\\mapname\\en-us\\STRONGHOLD_186.dat"), ri_file(L"Data\\menu\\mapname\\en-us\\STRONGHOLD_212.dat")};
    RiPic one = ri_unpack(file[0], 0, 0, 0, 0), two = ri_unpack(file[1], 0, 0, 0, 0), out = ri_new(W, H);
    const unsigned n = rl_columns(&one, a, 32), m = rl_columns(&two, b, 32);
    if (n >= 2 && m >= 4 && out.p && one.w == FG_W && one.h == FG_H && two.w == FG_W && two.h == FG_H && a[0][0] >= REACH && b[m - 1][1] + REACH <= FG_W) {
        const int (*l)[2] = (const int (*)[2])b + m - 4, stem = a[1][1] - a[1][0];        /* I G H T */
        const int cut = (a[1][0] + a[1][1]) / 2, from = l[0][0] + cut - a[1][0];           /* both I are the same: the seam runs down the middle of it */
        const int wide = cut - a[0][0] + l[3][1] - from + GAP + MARK, left = 1018 - wide / 2, seam = left + cut - a[0][0], end = seam + l[3][1] - from;
        int top = 0;
        while (top < FG_H && (one.p[(size_t)top * FG_W + (a[1][0] + a[1][1]) / 2] & 0xff) <= 150) ++top;
        if (stem > 8 && stem < 40 && l[0][1] - l[0][0] == stem && a[1][0] - a[0][1] < 12 && left - REACH >= X && end + GAP + MARK + REACH <= X + W && top > 40 && top < 140) {
            ok = 1;
            const uint32_t *edge = one.p + (size_t)(top + 32) * FG_W + a[0][0];            /* the light left of the F: what is so far from an edge looks like this */
            for (int k = 0; k < 20 && (*edge & 0xff) <= 200; ++k) ++edge;                   /* past the serif, to the stem */
            for (int j = 0; j < H; ++j) for (int i = 0; i < W; ++i) {
                const int x = X + i, y = Y + j;
                uint32_t c = 0;
                if (x < seam) { if (x - left + a[0][0] >= a[0][0] - REACH) c = one.p[(size_t)y * FG_W + x - left + a[0][0]]; }
                else if (x < end + REACH) c = two.p[(size_t)y * FG_W + x - seam + from];
                const float d = rl_mark((float)x + .5f - (float)(end + GAP) - MARK / 2.f, (float)y + .5f - (float)top);
                if (d < REACH - 2) {
                    uint32_t k = 0;
                    const float away = max(d, 0.f);                                     /* 0: the edge itself, half white */
                    const int step = (int)away;
                    const uint32_t p = step ? edge[-step] : edge[0], q = edge[-step - 1];
                    for (int s = 0; s < 32; s += 8) k |= (uint32_t)((float)(p >> s & 255) + ((float)(q >> s & 255) - (float)(p >> s & 255)) * (away - (float)step) + .5f) << s;
                    /* The brighter of the two lies on top; together they shut out as much as both. */
                    const unsigned ka = k >> 24, ca = c >> 24, both = 255 - (255 - ka) * (255 - ca) / 255;
                    if (!ca || (ka > ca || (ka == ca && (k & 0xff) > (c & 0xff)))) c = k;
                    c = (c & 0xffffff) | both << 24;
                }
                out.p[(size_t)j * W + i] = c;
            }
            for (int j = 0; j < FG_ROWS; ++j) for (int i = 0; i < FG_COLS; ++i) rb_encode(rl_fight[j][i], out.p + (size_t)j * 4 * W + i * 4, W);
        }
    }
    ri_free(&one); ri_free(&two); ri_free(&out); free(file[0].p); free(file[1].p);
    if (ok) rush_data.fight = rl_fight[0][0];
    else rush_log("Rush: the letters for FIGHT! were not found. The game shows the name of the place.");
    return ok;
}
static int rl_lettering(void) {
    static const uint32_t rim[3] = {RI_INK(56, 120, 240, 0), RI_INK(150, 70, 235, 0), RI_INK(236, 70, 30, 0)};
    static const char *const keep[3] = {"pd_dare", "pd_ordeal", "pd_night"};
    static const wchar_t *const rank[3] = {L"DARE", L"ORDEAL", L"NIGHTMARE"};
    for (unsigned i = 0; i < 3; ++i) { rl_plate(rl_badge[i], rank[i], rim[i]); rl_banner(keep[i], rank[i]); }
    rl_plate(rl_badge[3], L"TRAITS", RI_INK(226, 158, 40, 0));
    rl_plate(rl_badge[4], L"GENERAL", RI_INK(214, 40, 60, 0));
    rl_plate(rl_badge[5], L"RIVAL", RI_INK(250, 184, 58, 0));
    rush_data.badges = rl_badge[0];
    rl_fighting();
    /* The title menu's words. "Back" is the game's own, 116 dots further right. */
    const int ok = rl_banner("rl_word", L"CONGRATULATIONS!") & rl_banner("ch_head", L"CHOOSE A REWARD") & rl_banner("cg_head", L"THREE BECOME ONE") &
                   rl_banner("ie_head", L"THE RUN IS OVER") & rl_row_word(rl_title[0], L"Rush") & rl_row_word(rl_title[2], L"Iron Mode") &
                   rl_row_word(rl_title[3], L"New Casual Run") & rl_row_word(rl_title[4], L"New Iron Mode Run") & rl_row_word(rl_title[5], L"Continue Battle") & rl_row_word(rl_title[6], L"Continue Run");
    const RiFile words = ri_file(L"Data\\menu\\texture_x4\\en-us\\menu_localize.dat"), back = ri_named(ri_entry(words, 0), "title_word00_menu_0009_00");
    RsPart t = {0};
    const char *name;
    const int have = back.p && rs_texture(back.p, back.n, &t, &name) && back.p[0x10] == 13 && t.w == 536 && t.h == 80 && t.row == 2144;
    for (int j = 0; j < 20; ++j)
        for (int i = 0; i < 134; ++i) { uint8_t *to = rl_title[1] + (j * 134 + i) * 16; if (have && i >= 29) memcpy(to, t.data + (j * 134 + i - 29) * 16, 16); else { memset(to, 0, 16); to[0] = 64; } }
    free(words.p);
    return ok && have;
}
static DWORD WINAPI rl_work(void *context) {
    const uintptr_t part = (uintptr_t)context;
    int ok = 1;
    if (part == 0) rl_screen();
    else if (part == 1) rl_roll();
    else if (part == 2) rl_deal();
    else {
        rush_data.names = rl_names; rush_data.texts = rl_texts;
        ok = rl_fonts() && rl_lettering();
        const unsigned got = rl_words();
        if (got < rl_ref.n_pieces) rush_log("Rush: %u of the game's texts were not found.", rl_ref.n_pieces - got);
        ok = rl_tables() && ok;
    }
    if (!ok) InterlockedExchange(&rl.failed, 1);
    if (InterlockedDecrement(&rl.left)) return 0;
    rush_data.images = rl.image; rush_data.n_images = rl.n; rush_data.pixels = rl.pixels; rush_data.n_pixels = (unsigned)rl.used; rush_data.title = rl_title[0];
    rush_log(rl.failed ? "Rush: some of the game's pictures or tables could not be read. Rush mode stays off." : "Rush: pictures, words and tables read from the game in %u ms.", (unsigned)(GetTickCount64() - rl.begun));
    MemoryBarrier();
    InterlockedExchange(&rush_live, rl.failed ? -1 : 1);
    return 0;
}
static void rl_start(void) {
    rl.left = 4;
    rl.begun = GetTickCount64();
    for (uintptr_t i = 0; i < 4; ++i) if (!QueueUserWorkItem(rl_work, (void *)i, WT_EXECUTELONGFUNCTION)) rl_work((void *)i);
}
#endif
