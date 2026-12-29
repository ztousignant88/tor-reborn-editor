/* Draws the Palace of the Dead: the hall with its three cards, the oath in the fire, the card beside the battles, the prize,
 * and the rule before the first turn. What lies where and when is in rush_rite.h. The paintings are the Tarot cards of the
 * game's character creation, the fire, water and crystals the lights of its gods, all read from the player's files when
 * they are needed: one worker reads and unpacks them and paints the cards, so nothing here makes a frame wait.
 * Included by rush_render.h after rush_choice.h. */
#ifndef RUSH_TAROT_H
#define RUSH_TAROT_H
#include "rush_rite.h"

/* ---- pictures out of the game's files ---- */
enum { HA_TAROT, HA_HALL = 22, HA_LICH, HA_WATER, HA_WAVE, HA_CRYSTAL, HA_SHARD, HA_RING, HA_FLAME, HA_GHOST, HA_RUNE, HA_FALL, HA_TROPHY, HA_NOISE, HA_ROOM, HA_WITCH, HA_PUMPKIN, HA_POT, HA_STARS, HA_SMOKE, HA_SLOTS,
       HA_CARD_W = 650, HA_CARD_H = 1357, HA_LEVELS = 5, HB_CELL = 80, HB_ACROSS = 16, HB_DOWN = 8, HB_W = HB_CELL * HB_ACROSS, HB_H = HB_CELL * HB_DOWN };
typedef struct { const wchar_t *file; const char *name; unsigned index; } HaFrom;          /* a texture by its name, or the how-manieth of the file */
static const HaFrom ha_from[HA_SLOTS] = {
    [HA_HALL] = {L"Data\\menu\\shopbg\\shop_bg05.dat", "shop_bg05", 0}, [HA_LICH] = {L"", NULL, 0},                 /* his sprite: ha_lich */
    [HA_WATER] = {L"Data\\effect\\global\\chr_make_god\\gcm0003.efz", NULL, 1}, [HA_WAVE] = {L"Data\\effect\\global\\chr_make_god\\gcm0003.efz", NULL, 2},
    [HA_CRYSTAL] = {L"Data\\effect\\global\\chr_make_god\\gcm0005.efz", NULL, 0}, [HA_SHARD] = {L"Data\\effect\\global\\chr_make_god\\gcm0005.efz", NULL, 1},
    [HA_RING] = {L"Data\\effect\\global\\chr_make_god\\gcm0004.efz", NULL, 0}, [HA_FLAME] = {L"Data\\effect\\global\\chr_make_god\\gcm0004.efz", NULL, 2},
    [HA_GHOST] = {L"Data\\effect\\global\\common\\c_all.efz", "9b199cfc", 0}, [HA_RUNE] = {L"Data\\effect\\global\\common\\c_all.efz", "ea64ee75", 0},
    [HA_FALL] = {L"Data\\effect\\global\\common\\c_all.efz", "6cc2062c", 0},
    [HA_TROPHY] = {L"Data\\effect\\en-us\\results\\r0001.efz", "3038a165", 0}, [HA_NOISE] = {L"Data\\effect\\en-us\\results\\r0001.efz", "98d65dcb", 0},
    /* Deneb's Emporium (rush_brew.h) */
    [HA_ROOM] = {L"Data\\menu\\shopbg\\shop_bg01.dat", "shop_bg01", 0}, [HA_WITCH] = {L"Data\\menu\\sequence\\shop_owner_denev.dat", "shop_owner_denev_Img", 0},
    [HA_PUMPKIN] = {L"Data\\menu\\sequence\\shop_owner_pumpkin.dat", "pumpkin_Img", 0}, [HA_POT] = {L"Data\\menu\\sequence\\shop_item_blend_tubo.dat", "shop_item_blend_tubo_Img", 0},
    [HA_STARS] = {L"Data\\menu\\sequence\\shop_item_blend_tubo.dat", "shop_item_blend_success_Img", 0}, [HA_SMOKE] = {L"Data\\menu\\sequence\\shop_owner_smoke.dat", "shop_owner_smoke_Img", 0}};
typedef struct { unsigned w, h, row, levels; uint8_t *data; } HaPic;                          /* levels: 0 = packed in blocks (BC7), otherwise plain dots, each level half the one before */
enum { HS_NONE, HS_WANTED, HS_BUSY, HS_READ, HS_THERE, HS_MISSING };
/* The large picture with the cards: which challenge or trait is on which of its places. */
typedef struct { uint16_t icon; uint8_t tone, plate; } HaThing;
/* all: the prize is every trait on the list of the challenge; goods: so many kinds of things, with how many of each. sort: pictures of such prizes on a challenge. */
typedef struct { uint8_t won, card[3], prize[3], all, goods, count[RUSH_GOODS], trade, team; HaThing good[RUSH_GOODS], sort[4]; } HaAsk;
_Static_assert(sizeof(HaAsk) == 72, "no gaps: it is compared as bytes");
enum { HA_FORGED = 255 };                                                                    /* won: three traits became one, the prizes are the choice of the next rank */
static struct {
    SRWLOCK lock;
    int works;                                                                                /* the worker runs; under the lock, like the rest up to `made` */
    unsigned char state[HA_SLOTS], painting;
    HaPic pic[HA_SLOTS];
    HaAsk ask, made;
    uint32_t *painted;
    unsigned char book; uint32_t *traits;                                                     /* the pictures of all traits for the Chaos Gate, once painted kept for good */
    unsigned char deck; uint32_t *covers;                                                     /* Deneb's covered cards, and the letters of her scene */
    /* render thread */
    ID3D11ShaderResourceView *view[HA_SLOTS], *atlas, *bound, *line, *lent;       /* lent: another large picture with the same lights in the same places */
    HaAsk shows;
    ID3D11PixelShader *burnt; ID3D11Buffer *fire; ID3D11SamplerState *round;
    float lift[3], yaw[3], pitch[3], heat; uint64_t last, idle, there, formed;
    wchar_t said[96]; int said_wide, gate;                    /* gate: the pictures of the Chaos Gate are wanted */
} ha = {.lock = SRWLOCK_INIT};
static RiFile ha_skills[4];
static const wchar_t *const ha_files[4] = {L"Data\\menu\\texture_x4\\skill_icon.dat", L"Data\\menu\\texture_x4\\en-us\\skill_icon.dat", L"Data\\menu\\texture_x4\\finishblow_icon.dat", L"Data\\menu\\texture_x4\\st_icon.dat"};

/* "MLZ0", the unpacked size, then LZ4 in one block. */
static uint8_t *ha_unpack(const uint8_t *in, size_t n, size_t *size) {
    if (n < 12 || memcmp(in, "MLZ0", 4)) return NULL;
    const size_t all = rf_u32(in + 4);
    uint8_t *out = all >= 16 && all <= 96u << 20 ? malloc(all) : NULL;
    size_t i = 8, o = 0;
    while (out && i < n && o < all) {
        const unsigned t = in[i++];
        size_t l = t >> 4, m = (t & 15) + 4;
        for (unsigned c = l == 15 ? 255 : 0; c == 255 && i < n; l += c) c = in[i++];
        if (l > n - i || l > all - o) break;
        memcpy(out + o, in + i, l);
        i += l; o += l;
        if (o == all || n - i < 2) break;
        const size_t back = rf_u16(in + i);
        i += 2;
        for (unsigned c = (t & 15) == 15 ? 255 : 0; c == 255 && i < n; m += c) c = in[i++];
        if (!back || back > o || m > all - o) break;
        for (; m; --m, ++o) out[o] = out[o - back];
    }
    if (o != all) { free(out); return NULL; }
    *size = all;
    return out;
}
static RiFile ha_find(RiFile f, const char *name, unsigned index) {
    for (size_t at = 0; at + 0x34 <= f.n; at += 4) {
        RsPart p;
        const char *title;
        if (memcmp(f.p + at, "btx\0\3\1", 6) || !rs_texture(f.p + at, f.n - at, &p, &title)) continue;
        if (name ? !strncmp(title, name, strlen(name)) : !index--) return (RiFile){f.p + at, f.n - at};
    }
    return (RiFile){0};
}
static RiFile ha_open(const wchar_t *path) {
    RiFile f = {0};
    size_t n = 0;
    if (wcsstr(path, L".efz")) f.p = rf_plain(path, &f.n); else f = ri_file(path);
    uint8_t *open = !f.p ? NULL : !memcmp(f.p, "ashg", 4) ? rf_ashg(f.p, f.n, &n) : ha_unpack(f.p, f.n, &n);
    if (open) { free(f.p); f = (RiFile){open, n}; }
    return f;
}
static int ha_blocks(HaPic *out, RiFile t) {
    RsPart p = {0};
    const char *title;
    if (!t.p || !rs_texture(t.p, t.n, &p, &title) || t.p[0x10] != 13 || !rs_blocks(&p, 13)) return 0;
    const size_t bytes = (size_t)p.row * (p.h / 4);
    *out = (HaPic){p.w, p.h, p.row, 0, malloc(bytes)};
    if (out->data) memcpy(out->data, p.data, bytes);
    return out->data != NULL;
}
/* A Tarot card: the card alone, smaller, with its smaller copies for small places. */
static int ha_painting(HaPic *out, RiFile t) {
    RiPic all = ri_unpack(t, 24, 4, 976, 2036), part = {0};
    if (all.p) part = ri_scale(&all, 2, 0, 974, 2035, HA_CARD_W, HA_CARD_H);
    ri_free(&all);
    if (!part.p) return 0;
    size_t bytes = 0;
    for (unsigned k = 0; k < HA_LEVELS; ++k) bytes += (size_t)(HA_CARD_W >> k) * (HA_CARD_H >> k) * 4;
    uint32_t *to = malloc(bytes);
    *out = (HaPic){HA_CARD_W, HA_CARD_H, HA_CARD_W * 4, HA_LEVELS, (uint8_t *)to};
    for (unsigned k = 0; to && k < HA_LEVELS; ++k) {
        RiPic one = k ? ri_size(&part, HA_CARD_W >> k, HA_CARD_H >> k) : part;
        if (one.p) memcpy(to, one.p, (size_t)one.w * one.h * 4);
        to += (size_t)(HA_CARD_W >> k) * (HA_CARD_H >> k);
        if (k) ri_free(&one);
    }
    ri_free(&part);
    return out->data != NULL;
}
/* ---- a picture of our own for a skill that has none ----
 * Counterattack, Parry, Swiftfoot, Jump and Wade have only the mark over a unit's head, in colours and on nothing. The pictures of the other passive
 * skills are flat dark shapes with a pale edge on a plate of stone. So: the plate, the shape of the mark, and the numeral of the rank, everything
 * out of the player's files (user, 27 December 2026: "put that counter attack on background", "we may need that process for other skills later").
 * Picture RUSH_MARK + 1000 * rank + number of the mark. */
typedef struct { uint8_t dot[64][64][4]; } HaIcon;
static int ha_icon(unsigned number, HaIcon *out) {
    char name[32];
    int fine = 0;
    snprintf(name, sizeof name, "icon_skill_%04u", number);
    for (unsigned k = 0; k < 2 && !fine; ++k) {
        if (!ha_skills[k].p) ha_skills[k] = ri_file(ha_files[k]);
        RiPic p = ri_unpack(ri_named(ri_entry(ha_skills[k], 0), name), 0, 0, 0, 0);
        fine = p.p && p.w == 64 && p.h == 64;
        if (fine) memcpy(out->dot, p.p, sizeof out->dot);
        ri_free(&p);
    }
    return fine;
}
/* The plate alone stands in no file, but the game painted all its pictures of passive skills on the same one: whatever these fifty, which show different
 * things, have in common is the plate, dot for dot. Where hardly any of them is bare, the dots around say how bright it must be. */
enum { HP_ALL = 49, HP_TERMS = 7 };
typedef struct { HaIcon dot; float bare[64][64][3], ring[64][64]; } HaPlate;        /* bare: without the ring of the little cross at the lower left; ring: how much of a dot it covers */
static const float hp_ink[2][3] = {{14, 32, 46}, {180, 224, 222}}, hp_dark[3] = {4, 20, 24};         /* what is drawn on the plate: dark, with a pale edge; the ring */
static float hp_off(const uint8_t *a, const float *b) { return max(fabsf(a[0] - b[0]), max(fabsf(a[1] - b[1]), fabsf(a[2] - b[2]))); }
static int hp_stone(const uint8_t *d) { return hp_off(d, hp_ink[0]) > 12 && hp_off(d, hp_ink[1]) > 12; }
static void hp_terms(double *f, int x, int y) { const double u = (x - 32) / 20., v = (y - 32) / 20.; f[0] = 1; f[1] = u; f[2] = v; f[3] = v * v; f[4] = v * v * v; f[5] = u * u; f[6] = u * v; }
/* A smooth surface through the dots known so far. */
static int hp_smooth(const int16_t *known, const HaIcon *all, float to[64][64][3]) {
    double f[HP_TERMS];
    for (int c = 0; c < 3; ++c) {
        double m[HP_TERMS][HP_TERMS + 1] = {{0}};
        for (int at = 0; at < 64 * 64; ++at) if (known[at] >= 0) {
            hp_terms(f, at % 64, at / 64);
            for (int i = 0; i < HP_TERMS; ++i) {
                m[i][HP_TERMS] += f[i] * all[known[at]].dot[at / 64][at % 64][c];
                for (int j = 0; j < HP_TERMS; ++j) m[i][j] += f[i] * f[j];
            }
        }
        for (int i = 0; i < HP_TERMS; ++i) for (int r = 0; r < HP_TERMS; ++r) {
            if (m[i][i] < 1e-6) return 0;
            const double q = r == i ? 0 : m[r][i] / m[i][i];
            for (int j = 0; r != i && j <= HP_TERMS; ++j) m[r][j] -= q * m[i][j];
        }
        for (int at = 0; at < 64 * 64; ++at) {
            double v = 0;
            hp_terms(f, at % 64, at / 64);
            for (int i = 0; i < HP_TERMS; ++i) v += m[i][HP_TERMS] / m[i][i] * f[i];
            to[at / 64][at % 64][c] = (float)v;
        }
    }
    return 1;
}
static int hp_panel(int x, int y) { return x >= 12 && x < 52 && y >= 12 && y < 52 && min(x - 12, 51 - x) + min(y - 12, 51 - y) >= 6; }      /* inside the frame, whose corners are round */
static int hp_make(HaPlate *plate, HaIcon *all, uint8_t *votes, float (*even)[64][3]) {
    static const uint16_t from[HP_ALL] = {1, 2, 3, 4, 5, 7, 8, 10, 11, 12, 14, 15, 16, 17, 18, 19, 20, 42, 43, 44, 45, 46, 47, 51, 52, 53, 80, 146, 151, 166, 167, 168, 169, 171, 172, 173, 174, 175, 176, 178, 179, 188,
                                          191, 192, 194, 195, 200, 229, 787};
    static const uint8_t limit[5] = {40, 30, 22, 16, 13};
    static int16_t known[64 * 64];
    unsigned n = 0;
    for (unsigned i = 0; i < HP_ALL; ++i) n += (unsigned)ha_icon(from[i], all + n);
    if (n < 30) return 0;
    for (int at = 0; at < 64 * 64; ++at) {                    /* how many have the same dot here; the ring; the first dots known for sure */
        const int x = at % 64, y = at / 64;
        uint8_t *vote = votes + at * HP_ALL;
        unsigned best = 0;
        for (unsigned i = 0; i < n; ++i) {
            const uint8_t *d = all[i].dot[y][x];
            vote[i] = 0;
            for (unsigned k = 0; k < n; ++k) { const uint8_t *e = all[k].dot[y][x]; vote[i] += abs(d[0] - e[0]) <= 3 && abs(d[1] - e[1]) <= 3 && abs(d[2] - e[2]) <= 3; }
            if (vote[i] > vote[best]) best = i;
        }
        const uint8_t *d = all[best].dot[y][x];
        const int light = d[0] + d[1] + d[2];
        plate->ring[y][x] = max(0.f, min(1.f, 11.7f - sqrtf((x - 15.5f) * (x - 15.5f) + (y - 47.5f) * (y - 47.5f))));
        known[at] = (int16_t)(x >= 14 && x < 50 && y >= 14 && y < 50 && plate->ring[y][x] <= 0 && vote[best] >= 12 && light > 180 && light < 555 ? (int)best : -1);
    }
    for (unsigned turn = 0; turn <= 5; ++turn) {
        if (!hp_smooth(known, all, even)) return 0;
        for (int at = 0; at < 64 * 64 && turn < 5; ++at) {
            const int x = at % 64, y = at / 64;
            const uint8_t *vote = votes + at * HP_ALL;
            unsigned most = 3;
            known[at] = -1;
            if (x < 14 || x >= 50 || y < 14 || y >= 50 || plate->ring[y][x] > 0) continue;
            for (unsigned i = 0; i < n; ++i)
                if (vote[i] > most && hp_off(all[i].dot[y][x], even[y][x]) <= limit[turn] && hp_off(all[i].dot[y][x], hp_ink[1]) > 12) { most = vote[i]; known[at] = (int16_t)i; }
        }
    }
    static uint8_t open[64][64];                              /* dots nobody has: made up below, with the grain of one close by */
    memset(open, 0, sizeof open);
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
        const uint8_t *vote = votes + (y * 64 + x) * HP_ALL;
        const float ring = plate->ring[y][x], far_ = hypotf(x - 15.5f, y - 47.5f);
        float want[3];
        int best = -1;
        for (int c = 0; c < 3; ++c) {                         /* the surface, set right by what is known around: the middle one of the differences */
            float d[81], v = 0;
            int k = 0;
            for (int t = max(y - 4, 0); t < min(y + 5, 64); ++t) for (int u = max(x - 4, 0); u < min(x + 5, 64); ++u) {
                const int i = known[t * 64 + u];
                if (i < 0 || (t == y && u == x)) continue;
                v = all[i].dot[t][u][c] - even[t][u][c];
                int j = k++;
                for (; j && d[j - 1] > v; --j) d[j] = d[j - 1];
                d[j] = v;
            }
            plate->bare[y][x][c] = even[y][x][c] + (k > 5 ? d[k / 2] : 0);
            want[c] = plate->bare[y][x][c] + (hp_dark[c] - plate->bare[y][x][c]) * ring;
        }
        if (far_ < 10 || ring >= 1 || !(hp_panel(x, y) || (far_ < 12.6f && y < 51 && x > 11))) {          /* the frame, the rim, the little cross: what most of them have */
            for (unsigned i = 0; i < n; ++i) if ((best < 0 || vote[i] > vote[best]) && (far_ < 11.2f || hp_stone(all[i].dot[y][x]))) best = (int)i;
            if (best < 0) { best = 0; for (unsigned i = 1; i < n; ++i) if (vote[i] > vote[best]) best = (int)i; }
            memcpy(plate->dot.dot[y][x], all[best].dot[y][x], 4);
            continue;
        }
        float least = 1e9f;
        for (unsigned i = 0; i < n; ++i) {
            const uint8_t *d = all[i].dot[y][x];
            const float off = hp_off(d, want), score = off - (float)min(vote[i], 10) * .4f;
            if (vote[i] >= 3 && off <= (ring > 0 ? 20 : 9) && (ring > 0 || hp_stone(d)) && score < least) { least = score; best = (int)i; }
        }
        open[y][x] = best < 0;
        for (int c = 0; c < 3; ++c) plate->dot.dot[y][x][c] = best < 0 ? (uint8_t)max(0, min(255, (int)lrintf(want[c]))) : all[best].dot[y][x][c];
        plate->dot.dot[y][x][3] = 255;
    }
    static const int8_t side[10] = {2, -2, 4, -4, 6, -6, 8, -8, 10, -10};
    for (int y = 12; y < 52; ++y) for (int x = 12; x < 52; ++x) for (unsigned k = 0; k < 10 && open[y][x] == 1; ++k) {
        const int u = x + side[k], v = y + (int)(k / 2 % 2);
        if (!hp_panel(u, v) || open[v][u] || plate->ring[v][u] > 0) continue;
        for (int c = 0; c < 3; ++c) plate->dot.dot[y][x][c] = (uint8_t)max(0, min(255, (int)lrintf(plate->dot.dot[y][x][c] + (plate->dot.dot[v][u][c] - plate->bare[v][u][c]) * (1 - plate->ring[y][x]))));
        open[y][x] = 2;
    }
    for (int y = 8; y < 54; ++y) for (int x = 12; x < 53; ++x) {      /* a dot alone, unlike both beside it: the plate itself has two */
        uint8_t *d = plate->dot.dot[y][x], *l = d - 4, *r = d + 4;
        const float left[3] = {l[0], l[1], l[2]}, right[3] = {r[0], r[1], r[2]};
        if (plate->ring[y][x] > 0 || hp_off(d, left) <= 16 || hp_off(d, right) <= 16 || hp_off(l, right) > 14) continue;
        for (int c = 0; c < 3; ++c) d[c] = (uint8_t)((l[c] + r[c]) / 2);
    }
    return 1;
}
static const HaPlate *ha_plate(void) {
    static HaPlate plate;
    static int made;
    if (!made) {
        HaIcon *all = malloc(HP_ALL * sizeof *all);
        uint8_t *votes = malloc(64 * 64 * HP_ALL);
        float (*even)[64][3] = malloc(64 * sizeof *even);
        made = all && votes && even && hp_make(&plate, all, votes, even) ? 1 : -1;
        free(all); free(votes); free(even);
    }
    return made > 0 ? &plate : NULL;
}
/* The numeral of a rank with its black outline, out of a picture that has it. What is white in there says where the outline is: the picture has a
 * shape of its own close below. */
static void hp_numeral(HaIcon *to, const HaIcon *from) {
    enum { L = 38, R = 58, T = 4, B = 26 };
    uint8_t white[64][64] = {{0}};
    for (int y = 7; y < 22; ++y) for (int x = L + 2; x < R - 2; ++x) {
        const uint8_t *d = from->dot[y][x];
        const int most = max(d[0], max(d[1], d[2])), least = min(d[0], min(d[1], d[2]));
        white[y][x] = most >= 60 && most - least <= 10;
    }
    for (int y = T; y < B; ++y) for (int x = L; x < R; ++x) {
        static const uint8_t ink[2][3] = {{17, 16, 17}, {30, 31, 46}};
        static const float cover[2][9] = {{1, 1, 1, 0}, {0, 0, 0, 0, 1, .86f, 0, 0, .45f}};     /* by the square of the distance */
        int close = 99;
        for (int v = max(T, y - 3); v < min(B, y + 4); ++v) for (int u = max(L, x - 3); u < min(R, x + 4); ++u)
            if (white[v][u]) close = min(close, (u - x) * (u - x) + (v - y) * (v - y));
        if (!close) { memcpy(to->dot[y][x], from->dot[y][x], 3); continue; }
        if (close > 10) continue;
        const int outer = close > 2;
        const float a = close > 8 ? .22f : cover[outer][close];
        for (int c = 0; c < 3; ++c) to->dot[y][x][c] = (uint8_t)lrintf((float)to->dot[y][x][c] * (1 - a) + (float)ink[outer][c] * a);
    }
}
/* A mark as a picture. Its bright parts are the shape, its dark outline the space between them. 0: it stays as it is. */
static int ha_mounted(uint32_t *mark, unsigned number, unsigned rank) {
    enum { FINE = 8, SIDE = 64 * FINE };
    const HaPlate *plate = ha_plate();
    HaIcon with, to;
    if (!plate || rank > 4 || (rank && !ha_icon(79 + rank, &with))) return 0;
    RiPic p = {64, 64, mark}, big = ri_size(&p, SIDE, SIDE);
    uint8_t *shape = calloc(2, SIDE * SIDE);                  /* how much of the shape is here; how much of it lies in the shade */
    if (!big.p || !shape) { ri_free(&big); free(shape); return 0; }
    int x0 = SIDE, x1 = 0, y0 = SIDE, y1 = 0;
    for (int y = 0; y < SIDE; ++y) for (int x = 0; x < SIDE; ++x) {
        const uint32_t d = big.p[y * SIDE + x];
        if (number >= 96 && x >= (rank == 1 ? 45 : 40) * FINE && y < 19 * FINE) continue;       /* the mark's own numeral */
        const int light = (int)max(d & 255, max(d >> 8 & 255, d >> 16 & 255)), in = max(0, min(255, (light - 76) * 255 / 56)) * (int)(d >> 24) / 255;
        if (in < 8) continue;
        shape[2 * (y * SIDE + x)] = (uint8_t)in;
        shape[2 * (y * SIDE + x) + 1] = (uint8_t)max(0, min(160, (178 - light) * 2));
        x0 = min(x0, x); x1 = max(x1, x + 1); y0 = min(y0, y); y1 = max(y1, y + 1);
    }
    ri_free(&big);
    to = plate->dot;
    const float size = .8f, mid_x = 32 * FINE - (float)(x0 + x1) * size / 2, mid_y = 31 * FINE - (float)(y0 + y1) * size / 2;
    for (int y = 2; y < 62 && x1; ++y) for (int x = 2; x < 62; ++x) {
        enum { EDGE = 6, WIDE = FINE + 2 * EDGE };
        unsigned in = 0, dim = 0, all = 0;
        const float ring = plate->ring[y][x];                 /* the little cross lies on top */
        if (ring >= 1) continue;
        for (int v = -EDGE; v < FINE + EDGE; ++v) for (int u = -EDGE; u < FINE + EDGE; ++u) {
            const int sx = (int)(((float)(x * FINE + u) + .5f - mid_x) / size), sy = (int)(((float)(y * FINE + v) + .5f - mid_y) / size);
            if (sx < x0 || sx >= x1 || sy < y0 || sy >= y1) continue;
            const uint8_t *s = shape + 2 * (sy * SIDE + sx);
            all += s[0];
            if (u >= 0 && u < FINE && v >= 0 && v < FINE) { in += s[0]; dim += s[0] * s[1] / 255u; }
        }
        static const float edge[3] = {176, 222, 220}, dark[3] = {17, 34, 50}, shade[3] = {52, 84, 98};
        if (!all) continue;
        const float a = min(1.f, 1.7f * (float)all / (255.f * WIDE * WIDE)) * .62f, b = (float)in / (255.f * FINE * FINE), c = in ? (float)dim / (float)in : 0;
        for (int k = 0; k < 3; ++k) {
            float v = ring > 0 ? plate->bare[y][x][k] : to.dot[y][x][k];
            v += (edge[k] - v) * a;
            const float ink = dark[k] - (float)y / 12 + (shade[k] - dark[k]) * c;
            v += (ink - v) * b;
            to.dot[y][x][k] = (uint8_t)lrintf(v + (hp_dark[k] - v) * ring);
        }
    }
    free(shape);
    if (rank) hp_numeral(&to, &with);
    memcpy(mark, to.dot, sizeof to.dot);
    return 1;
}
/* The picture of a skill, a finishing move or a trait, 64 by 64 dots. Worker only. */
static int ha_skill(unsigned picture, uint32_t *out) {
    const unsigned kind = picture / RUSH_BLOW;                /* 0 a skill, 1 a finishing move, 2 a mark */
    char name[32];
    snprintf(name, sizeof name, kind == 2 ? "st_icon01_%04u_00" : kind ? "icon_finishblow_%04u" : "icon_skill_%04u", picture % (kind == 2 ? 1000 : RUSH_BLOW));
    for (unsigned k = kind ? kind + 1 : 0; k < (kind ? kind + 2 : 2u) && k < 4; ++k) {
        if (!ha_skills[k].p) ha_skills[k] = ri_file(ha_files[k]);
        RiPic p = ri_unpack(ri_named(ri_entry(ha_skills[k], 0), name), 0, 0, 0, 0);
        const int fine = p.p && p.w == 64 && p.h == 64;
        if (fine) memcpy(out, p.p, 64 * 64 * 4);
        ri_free(&p);
        if (fine && kind == 2) ha_mounted(out, picture % 1000, picture / 1000 % 10);
        if (fine) return 1;
    }
    return 0;
}

/* The lich as he stands in battle: his poses next to each other, all over the same foot (rush_body.h reads them). */
enum { HL_W = 136, HL_H = 144, HL_FOOT = 122 };
static int ha_lich(HaPic *out) {
    static const uint8_t frame[LY_POSES] = {0, 1, 2, 26, 9, 8, 16, 17, 18, 22};
    uint32_t *to = rush_poses(17, frame, LY_POSES, HL_W, HL_H, HL_FOOT);
    if (to) *out = (HaPic){HL_W * LY_POSES, HL_H, HL_W * LY_POSES * 4, 1, (uint8_t *)to};
    return to != NULL;
}
/* ---- the large picture ---- */
/* Its places are those of rush_choice.h: three fronts and the back, light, rays. For a prize the beaten challenge lies where
 * the back is, and the traits' pictures stand where the shapes of units are. Below: words. */
static const uint32_t ha_ink[RD_RANKS] = {RC_RGB(96, 160, 255), RC_RGB(178, 96, 255), RC_RGB(255, 96, 48)};
enum { HA_WIN_X = 14, HA_WIN_Y = 50, HA_WIN_W = CH_W - 28, HA_WIN_H = 318, HA_WORDS = 1476 };
static inline RaPart ha_rank(unsigned r) { return (RaPart){0, (short)(HA_WORDS + 104 * r), 1024, 100}; }
static inline RaPart ha_name(int k) { return (RaPart){1030, (short)(HA_WORDS + 68 * k), 1018, 64}; }
static inline RaPart ha_rule(int k) { return (RaPart){1030, (short)(HA_WORDS + 210 + 68 * k), 1018, 64}; }
static inline RaPart ha_side(int k) { return (RaPart){(short)(0 + 340 * k), (short)(HA_WORDS + 320), 336, 64}; }                /* the name in small, for the card beside the battles: two lines */
static inline RaPart ha_side2(int k) { return (RaPart){(short)(0 + 340 * k), (short)(HA_WORDS + 388), 336, 64}; }
static inline RaPart ha_who(int k) { return (RaPart){(short)(0 + 340 * k), (short)(HA_WORDS + 456), 336, 64}; }
static inline RaPart ha_label(unsigned r) { return (RaPart){(short)(1030 + 340 * r), (short)(HA_WORDS + 420), 336, 64}; }
static inline RaPart ha_trait(int k) { return (RaPart){(short)(1080 + 200 * k), 700, 192, 192}; }
static const wchar_t *const ha_number[22] = {L"0", L"I", L"II", L"III", L"IV", L"V", L"VI", L"VII", L"VIII", L"IX", L"X", L"XI", L"XII", L"XIII", L"XIV", L"XV", L"XVI", L"XVII", L"XVIII", L"XIX", L"XX", L"XXI"};
/* A line of words on nothing, into one of the places above. */
static void ha_words_on(uint32_t *pixels, int side, RaPart at, unsigned font, const wchar_t *s, uint32_t ink, unsigned flags) {
    uint32_t *line = calloc((size_t)at.w * RC_LINE_H, 4);
    RcCanvas c;
    if (line && rc_open(&c, line, at.w, RC_LINE_H)) {
        if (flags & RC_CENTRE) while (font < RF_TINY && !rc_fits(&c, font, s, at.w - 16)) ++font;
        rc_text(&c, font, flags & RC_CENTRE ? at.w / 2 : 6, 44, s, ink, flags | RC_GLOW);
        rc_close(&c);
        for (int y = 0; y < RC_LINE_H; ++y) memcpy(pixels + (size_t)(at.y + y) * (size_t)side + at.x, line + (size_t)y * at.w, (size_t)at.w * 4);
    }
    free(line);
}
static void ha_words(uint32_t *pixels, RaPart at, unsigned font, const wchar_t *s, uint32_t ink, unsigned flags) { ha_words_on(pixels, CA_SIDE, at, font, s, ink, flags); }
static void ha_thing(RiPic *to, const HaThing *g, int side, int x, int y) { const RushThing t = {.icon = g->icon, .tone = g->tone, .plate = g->plate}; ca_small(to, &t, side, x, y); }
/* A trait's picture in a rim of the colour of its rank. */
static void ha_stone(RiPic *to, unsigned trait, int side, int x, int y) {
    const RushTrait *t = rush_trait(trait);
    const int rim = side > 100 ? 6 : side > 50 ? 4 : 2, in = side - 2 * rim;
    uint32_t dots[64 * 64];
    const RiPic p = {64, 64, dots};
    if (!t) return;
    const uint32_t ink = ch_colour(&(RushOffer){.kind = RG_GEAR, .tier = t->rank});
    ca_box(to, x, y, side, side, side / 6, RI_INK(ink & 255, ink >> 8 & 255, ink >> 16 & 255, 255));
    ca_box(to, x + rim, y + rim, in, in, side / 8, RI_INK(18, 24, 32, 255));
    if (ha_skill(t->picture, dots)) { if (in - 4 == 64 || in == 64) ri_over(to, &p, x + (side - 64) / 2, y + (side - 64) / 2); else ca_sized(to, &p, x + rim, y + rim, in, in); }
}
/* What a prize of several parts looks like, in the small place for the prize on a challenge. */
static int ha_sample(RiPic *to, int x, int y, const RushDare *d, const HaAsk *a) {
    unsigned n = 0;
    while (n < sizeof d->list && d->list[n]) ++n;
    const int goods = d->gives == RP_SONGS ? 0 : d->gives == RP_MELT ? 1 : d->gives == RP_ORBS || d->gives == RP_OURS ? 2 : d->gives == RP_ARMS ? 3 : -1;
    if (goods >= 0 && a->sort[goods].icon) { ha_thing(to, a->sort + goods, 64, x + 1, y + 1); return 1; }
    if (n == 2) { ha_stone(to, d->list[1], 44, x + 24, y + 24); ha_stone(to, d->list[0], 44, x - 4, y - 4); return 1; }
    for (unsigned i = 0; n > 2 && i < 4; ++i) ha_stone(to, d->list[i], 34, x - 1 + 35 * (int)(i & 1), y - 1 + 35 * (int)(i >> 1));
    return n > 2;
}
/* The face of a challenge. Its painting is laid on by the graphics card. */
static void ha_face(RiPic *to, RcCanvas *c, RaPart at, const RushDare *d, const HaAsk *a) {
    const int ox = at.x + CA_ROOM, oy = at.y + CA_ROOM, mid = ox + CH_W / 2;
    const uint32_t soft = RC_RGB(128, 112, 100), brown = RC_RGB(150, 84, 16);
    const RushTrait *t = rush_trait(d->prize);
    uint32_t dots[64 * 64];
    RiPic p = {64, 64, dots};
    ca_copy(to, at, "ch_front");
    rc_text(c, RF_HEAD, ox + 32, oy + 36, rush_rank[d->rank], rc_bar, 0);
    rc_text(c, RF_HEAD, ox + CH_W - 32, oy + 36, ha_number[d->arcana % 22], rc_gold, RC_RIGHT_ALIGN);
    rc_text(c, RF_NO, mid, oy + 385, rush_side(d), wcscmp(rush_side(d), L"ENEMIES ONLY") ? soft : RC_RGB(172, 60, 40), RC_CENTRE);
    unsigned font = RF_FUNDS;
    if (!rc_fits(c, font, d->name, CH_W - 40)) font = rc_fits(c, RF_GOTH, d->name, CH_W - 40) ? RF_GOTH : RF_BODY;
    rc_text(c, font, mid, oy + 418, d->name, rc_ink, RC_CENTRE);
    ca_centre(c, RF_SMALL, mid, oy + 450, CH_W - 44, 27, 3, rush_rule(d, a->team), rc_ink);
    ca_line(to, ox + 26, oy + 522, CH_W - 52);
    if (d->gift && ha_sample(to, ox + 26, oy + 541, d, a)) ;
    else if (t && ha_skill(t->picture, dots)) ri_over(to, &p, ox + 26, oy + 544);
    else if (!t && ca_view(&p, "ch_tier")) ca_sized(to, &p, ox + 26, oy + 540, 66, 66);
    rc_text(c, RF_NO, ox + 104, oy + 552, L"PRIZE", soft, 0);
    const wchar_t *name = d->gift ? d->gift : t ? t->name : L"A Minor trait", *line = d->gift ? d->gift_line ? d->gift_line : L"" : t ? t->line : L"One of three. The choice is yours.";
    rc_text(c, ca_fit(c, name, CH_W - 126), ox + 104, oy + 581, name, brown, 0);
    const int two = !rc_fits(c, RF_TINY, line, CH_W - 122);
    wchar_t s[128];
    wcsncpy(s, line, 127);
    s[127] = 0;
    if (two) { rc_text(c, RF_TINY, ox + 104, oy + 604, L"", rc_ink, 0); rc_wrap(c, RF_TINY, ox + 104, oy + 602, CH_W - 122, 21, 2, s, rc_ink); }
    else rc_text(c, RF_TINY, ox + 104, oy + 605, s, rc_ink, 0);
}
/* A trait that was won: like the reward card of a piece of equipment. */
static void ha_gain(RiPic *to, RcCanvas *c, RaPart at, const RushTrait *t, const HaAsk *a) {
    const RushDare *d = a->won == HA_FORGED ? NULL : rush_dare(a->won);
    const wchar_t *home = a->trade ? L"For your whole army" : d && d->gives == RP_LONE ? L"For your champion" : L"For the Chaos Gate";
    const int ox = at.x + CA_ROOM, oy = at.y + CA_ROOM, mid = ox + CH_W / 2, y = oy + CW_Y + CW_MORE;
    const RushOffer o = {.kind = RG_GEAR, .tier = t->rank};
    const int w = 34 * t->rank + 26;
    RiPic p;
    ca_copy(to, at, "ch_front");
    rc_text(c, RF_HEAD, ox + 32, oy + 36, L"TRAIT", rc_bar, 0);
    ca_window(to, ox, oy, &o);
    ca_box(to, mid - w / 2 - 2, y - 20, w + 4, 40, 12, RI_INK(196, 160, 88, 255));
    ca_box(to, mid - w / 2, y - 18, w, 36, 10, RI_INK(26, 19, 14, 255));
    if (ca_view(&p, "ch_tier")) for (int i = 0; i < t->rank; ++i) ri_over(to, &p, mid - 17 * t->rank + 34 * i - 3, y - 20);
    rc_text(c, ca_fit(c, t->name, CH_W - 36), mid, y + 62, t->name, rc_ink, RC_CENTRE);
    ca_line(to, ox + 26, y + 75, CH_W - 52);
    ca_centre(c, RF_SMALL, mid, y + 108, CH_W - 44, 27, 3, t->line, rc_ink);
    if (*t->needs) ca_centre(c, RF_TINY, mid, y + 192, CH_W - 36, 23, 2, t->needs, RC_RGB(150, 84, 16));
    rc_text(c, RF_NO, mid, oy + CH_H - 26, home, RC_RGB(128, 112, 100), RC_CENTRE);
}
/* Several things that were won together, on one card. They themselves hang in the window: a picture of their own, where the second card would be. */
static const RaPart ha_set = {CA_WIDE + 40, 8, 402, 312};
static void ha_gain_all(RiPic *to, RcCanvas *c, const HaAsk *a) {
    const RushDare *d = rush_dare(a->won);
    const RushTrait *t = rush_trait(a->prize[0]);
    const int ox = CA_ROOM, oy = CA_ROOM, mid = ox + CH_W / 2, y = oy + CW_Y + CW_MORE;
    const RushOffer o = {.kind = RG_GEAR, .tier = a->all && t ? t->rank : d->rank + 1};
    unsigned n = a->goods, sum = 0;
    for (unsigned i = 0; i < a->goods; ++i) sum += a->count[i];
    const uint8_t *list = d->list[0] ? d->list : a->prize;
    const unsigned most = d->list[0] ? sizeof d->list : sizeof a->prize;
    if (a->all) for (n = 0; n < most && list[n]; ++n) ;
    wchar_t s[128];
    ca_copy(to, ca_front(0), "ch_front");
    rc_text(c, RF_HEAD, ox + 32, oy + 36, a->all ? L"TRAITS" : L"PRIZE", rc_bar, 0);
    ca_window(to, ox, oy, &o);
    const wchar_t *line = d->gift_line ? d->gift_line : L"";
    if (d->gives == RP_MELT) { swprintf(s, 128, sum == 1 ? L"One piece is left. It never melts." : sum >= 8 ? L"Not one piece has melted." : L"%u of the eight pieces are left.", sum); line = s; }
    if (d->gives == RP_ORBS) { swprintf(s, 128, sum == 1 ? L"The one orb they did not throw." : L"The %u orbs they did not throw.", sum); line = s; }
    if (d->gives == RP_OURS) { swprintf(s, 128, sum == 1 ? L"The one orb you did not throw." : L"The %u orbs you did not throw.", sum); line = s; }
    if (d->gives == RP_ARMS) { swprintf(s, 128, sum == 1 ? L"From the one enemy you felled." : L"From the %u enemies you felled.", sum); line = s; }
    rc_text(c, ca_fit(c, d->gift, CH_W - 36), mid, y + 62, d->gift, rc_ink, RC_CENTRE);
    ca_line(to, ox + 26, y + 75, CH_W - 52);
    ca_centre(c, RF_SMALL, mid, y + 108, CH_W - 44, 27, 3, line, rc_ink);
    rc_text(c, RF_NO, mid, oy + CH_H - 26, a->all ? L"For the Chaos Gate" : L"For your bag", RC_RGB(128, 112, 100), RC_CENTRE);
    const int side = n < 2 ? 192 : n < 5 ? 128 : 76, across = n < 2 ? 1 : n < 5 ? 2 : (int)(n + 1) / 2, down = (int)(n + across - 1) / (across ? across : 1), gap = n < 5 ? 18 : 14;
    for (unsigned i = 0; i < n; ++i) {
        const int row = (int)i / across, in = min(across, (int)n - row * across), x = ha_set.x + (ha_set.w - in * side - (in - 1) * gap) / 2 + ((int)i % across) * (side + gap),
                  top = ha_set.y + (ha_set.h - down * side - (down - 1) * gap) / 2 + row * (side + gap);
        if (a->all) { ha_stone(to, list[i], side, x, top); continue; }
        ha_thing(to, a->good + i, side == 76 ? 64 : side, side == 76 ? x + 6 : x, top);
        if (a->count[i] < 2) continue;
        swprintf(s, 128, L"%u", a->count[i]);
        const int w = rc_text(c, side > 100 ? RF_BIG : RF_NAME, x + side - (side == 76 ? 4 : -4), top + (side == 76 ? 64 : side - 2), s, rc_white, RC_RIGHT_ALIGN | RC_GLOW);
        RiPic p;
        if (side > 100 && ca_view(&p, "times")) ca_sized(to, &p, x + side - w - 22, top + side - 24, 20, 20);
    }
}
static int ha_paint(uint32_t *pixels, const HaAsk *a) {
    static const char *const banner[RD_RANKS] = {"pd_dare", "pd_ordeal", "pd_night"};
    RiPic to = {CA_SIDE, CA_SIDE, pixels};
    RcCanvas c;
    memset(pixels, 0, (size_t)CA_SIDE * CA_SIDE * 4);
    if (!rc_open(&c, pixels, CA_SIDE, CA_SIDE)) return 0;
    for (int k = 0; k < 3; ++k) {
        const RushDare *d = a->won ? NULL : rush_dare(a->card[k]);
        const RushTrait *t = a->won ? rush_trait(a->prize[k]) : NULL;
        if (d) ha_face(&to, &c, ca_front(k), d, a);
        if (t && !a->all) ha_gain(&to, &c, ca_front(k), t, a);
    }
    if ((a->all || a->goods) && rush_dare(a->won) && rush_dare(a->won)->gift) ha_gain_all(&to, &c, a);
    if (a->won && rush_dare(a->won)) ha_face(&to, &c, ca_back, rush_dare(a->won), a); else ca_copy(&to, ca_back, "ch_back");
    rc_close(&c);
    ca_copy(&to, ca_glow, "ch_glow"); ca_copy(&to, ca_rays, "ch_rays"); ca_copy(&to, ca_flash, "rl_flash"); ca_copy(&to, ca_ring, "rl_ring");
    ca_copy(&to, ca_glint, "rl_glint"); ca_copy(&to, ca_spark, "rl_spark");
    for (int y = -2; y < ca_white.h + 2; ++y) for (int x = -2; x < ca_white.w + 2; ++x) pixels[(ca_white.y + y) * CA_SIDE + ca_white.x + x] = ~0u;
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) { const float v = 1 - fabsf((float)x - 31.5f) / 31.5f; pixels[(ca_shine.y + y) * CA_SIDE + ca_shine.x + x] = 0xffffffu | (uint32_t)lrintf(255 * v * v) << 24; }
    for (unsigned r = 0; r < RD_RANKS; ++r) { ca_copy(&to, ha_rank(r), banner[r]); ha_words(pixels, ha_label(r), RF_HEAD, rush_rank[r], ha_ink[r], 0); }
    for (int k = 0; k < 3; ++k) {
        const RushDare *d = rush_dare(a->won ? k ? 0 : a->won : a->card[k]);
        const RushTrait *t = a->won ? rush_trait(a->prize[k]) : NULL;
        uint32_t dots[64 * 64];
        RiPic p = {64, 64, dots};
        if (t && ha_skill(t->picture, dots)) for (int y = 0; y < 192; ++y) for (int x = 0; x < 192; ++x) pixels[(size_t)(ha_trait(k).y + y) * CA_SIDE + ha_trait(k).x + x] = p.p[y / 3 * 64 + x / 3];
        if (!d) continue;
        ha_words(pixels, ha_name(k), RF_FUNDS, d->name, rc_white, RC_CENTRE);
        ha_words(pixels, ha_rule(k), RF_NAME, rush_rule(d, a->team), rc_white, RC_CENTRE);
        ha_words(pixels, ha_who(k), RF_CAP, rush_side(d), rc_gold, RC_CENTRE);
        /* Beside the battles there is little room: two lines. */
        const wchar_t *s = d->name, *cut = NULL;
        const size_t n = wcslen(s);
        for (const wchar_t *q = s; n > 11 && (q = wcschr(q, L' ')); ++q) if (!cut || abs((int)(q - s) * 2 - (int)n) < abs((int)(cut - s) * 2 - (int)n)) cut = q;
        wchar_t one[48] = L"";
        wcsncpy(one, s, cut ? min((size_t)(cut - s), (size_t)47) : 47);
        ha_words(pixels, ha_side(k), RF_SMALL, one, rc_white, 0);
        if (cut) ha_words(pixels, ha_side2(k), RF_SMALL, cut + 1, rc_white, 0);
    }
    return 1;
}
/* All traits, each with a rim in the colour of its rank. */
static const uint32_t *ha_booked(void) {
    AcquireSRWLockShared(&ha.lock);
    const uint32_t *p = ha.book == HS_THERE ? ha.traits : NULL;
    ReleaseSRWLockShared(&ha.lock);
    return p;
}
static uint32_t *ha_bind(void) {
    RiPic to = ri_new(HB_W, HB_H);
    _Static_assert(RD_ALL <= HB_ACROSS * HB_DOWN, "room for the pictures of all traits");
    for (unsigned i = 0; to.p && i < RD_ALL; ++i) {
        uint32_t dots[64 * 64];
        const RiPic p = {64, 64, dots};
        const int x = (int)(i % HB_ACROSS) * HB_CELL, y = (int)(i / HB_ACROSS) * HB_CELL;
        const uint32_t ink = ch_colour(&(RushOffer){.kind = RG_GEAR, .tier = rush_traits[i].rank});
        ca_box(&to, x + 2, y + 2, HB_CELL - 4, HB_CELL - 4, 13, RI_INK(ink & 255, ink >> 8 & 255, ink >> 16 & 255, 255));
        ca_box(&to, x + 6, y + 6, HB_CELL - 12, HB_CELL - 12, 10, RI_INK(18, 24, 32, 255));
        if (ha_skill(rush_traits[i].picture, dots)) ri_over(&to, &p, x + 8, y + 8);
    }
    return to.p;
}
static uint32_t *wb_paint(void);
static DWORD WINAPI ha_work(void *context) {
    (void)context;
    for (;;) {
        RiFile file = {0};
        const wchar_t *path = NULL;
        wchar_t own[64];
        int found = 0, bind = 0, deck = 0;
        HaAsk ask = {0};
        AcquireSRWLockExclusive(&ha.lock);
        if (ha.painting == HS_WANTED) { ha.painting = HS_BUSY; ask = ha.ask; }
        else if (ha.book == HS_WANTED) { ha.book = HS_BUSY; bind = 1; }
        else if (ha.deck == HS_WANTED) { ha.deck = HS_BUSY; deck = 1; }
        else for (unsigned i = 0; i < HA_SLOTS && !found; ++i) if (ha.state[i] == HS_WANTED) found = (int)i + 1;
        if (!found && !bind && !deck && ha.painting != HS_BUSY) ha.works = 0;
        const int more = ha.works;
        ReleaseSRWLockExclusive(&ha.lock);
        if (!more) return 0;
        if (bind) {
            uint32_t *pixels = ha_bind();
            AcquireSRWLockExclusive(&ha.lock);
            ha.traits = pixels;
            ha.book = pixels ? HS_THERE : HS_MISSING;
            ReleaseSRWLockExclusive(&ha.lock);
            continue;
        }
        if (deck) {
            uint32_t *pixels = wb_paint();
            AcquireSRWLockExclusive(&ha.lock);
            ha.covers = pixels;
            ha.deck = pixels ? HS_READ : HS_MISSING;
            ReleaseSRWLockExclusive(&ha.lock);
            continue;
        }
        if (!found) {
            uint32_t *pixels = malloc((size_t)CA_SIDE * CA_SIDE * 4);
            const int fine = pixels && ha_paint(pixels, &ask);
            AcquireSRWLockExclusive(&ha.lock);
            uint32_t *old = ha.painted;
            ha.painted = fine ? pixels : NULL;
            ha.made = ask;
            if (ha.painting == HS_BUSY) ha.painting = fine ? HS_READ : HS_MISSING;
            ReleaseSRWLockExclusive(&ha.lock);
            free(old);
            if (!fine) free(pixels);
            continue;
        }
        const unsigned first = (unsigned)found - 1;
        if (first < HA_HALL) { swprintf(own, 64, L"Data\\effect\\en-us\\chr_make\\cm%04u_0001.efz", first ? first : 22); path = own; } else path = ha_from[first].file;
        if (*path) file = ha_open(path);
        for (unsigned i = first; i < HA_SLOTS; ++i) {
            if (i != first && (i < HA_HALL || first < HA_HALL || wcscmp(ha_from[i].file, path))) continue;
            AcquireSRWLockExclusive(&ha.lock);
            const int mine = ha.state[i] == HS_WANTED;
            if (mine) ha.state[i] = HS_BUSY;
            ReleaseSRWLockExclusive(&ha.lock);
            if (!mine) continue;
            HaPic p = {0};
            const int fine = i == HA_LICH ? ha_lich(&p) : file.p && (i < HA_HALL ? ha_painting(&p, ha_find(file, NULL, 0)) : ha_blocks(&p, ha_find(file, ha_from[i].name, ha_from[i].index)));
            AcquireSRWLockExclusive(&ha.lock);
            ha.pic[i] = p;
            ha.state[i] = fine ? HS_READ : HS_MISSING;
            ReleaseSRWLockExclusive(&ha.lock);
        }
        free(file.p);
    }
}

/* ---- render thread: asking for pictures and taking them ---- */
static ID3D11ShaderResourceView *ha_upload(HaPic *p) {
    D3D11_TEXTURE2D_DESC td = {.Width = p->w, .Height = p->h, .MipLevels = p->levels ? p->levels : 1, .ArraySize = 1, .Format = p->levels ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_BC7_UNORM,
        .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data[HA_LEVELS] = {{p->data, p->row, 0}};
    for (unsigned k = 1; k < p->levels; ++k) {
        data[k].pSysMem = (const uint8_t *)data[k - 1].pSysMem + (size_t)(p->w >> (k - 1)) * (p->h >> (k - 1)) * 4;
        data[k].SysMemPitch = (p->w >> k) * 4;
    }
    ID3D11Texture2D *t = NULL;
    ID3D11ShaderResourceView *view = NULL;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, data, &t))) ID3D11Device_CreateShaderResourceView(rr.device, (ID3D11Resource *)t, NULL, &view);
    RR_RELEASE(t);
    free(p->data);
    p->data = NULL;
    return view;
}
static int ha_same(const HaAsk *a, const HaAsk *b) { return !memcmp(a, b, sizeof *a); }
/* Which pictures this moment needs, and those of the next one if there is time. */
static void ha_update(const RushFrame *f, uint64_t now) {
    const RushPalace *h = &f->hall;
    unsigned char want[HA_SLOTS] = {0};
    HaAsk ask = {0};
    const RushGate *g = &f->gate;
    const int shown = h->open || h->won || h->banner || g->open || f->iron.panel || f->iron.end;
    ask.team = (uint8_t)h->team;
    if (!shown && !h->sworn && !h->card[0]) return;                                                      /* no run, or no Palace */
    if (g->open && g->forge[0] && (g->forging || g->act == GA_MERGE)) { ask.won = HA_FORGED; memcpy(ask.prize, g->forge, 3); }
    else if (h->won) {
        ask.won = (uint8_t)h->won; ask.all = h->all != 0; ask.goods = (uint8_t)min(h->goods, RUSH_GOODS + 0u);
        ask.trade = h->trade != 0;
        if (!ask.goods) memcpy(ask.prize, h->prize, h->prizes < 3 && !h->all ? h->prizes : 3);
        for (unsigned i = 0; i < ask.goods; ++i) { ask.count[i] = h->count[i]; ask.good[i] = (HaThing){h->good[i].icon, h->good[i].tone, h->good[i].plate}; }
    }
    else {
        const uint8_t one = (uint8_t)(h->banner ? h->banner : h->sworn);
        memcpy(ask.card, h->card, 3);
        if (one && !h->open && !memchr(ask.card, one, 3)) { memset(ask.card, 0, 3); ask.card[1] = one; }
    }
    for (unsigned i = 0; i < 4; ++i) ask.sort[i] = (HaThing){h->sort[i].icon, h->sort[i].tone, h->sort[i].plate};
    /* On the main screen the hall is got ready once everything else has settled. */
    if (!ha.idle || shown) ha.idle = now;
    const int ahead = !shown && !f->choice && !f->reel && now - ha.idle > 900;
    if (shown || h->sworn || ahead) for (unsigned k = 0; k < 3; ++k) { const RushDare *d = rush_dare(ask.card[k]); if (d) want[d->arcana] = 1; }
    if (h->won && rush_dare(h->won)) want[rush_dare(h->won)->arcana] = 1;
    ha.gate = g->open || (ahead && now - ha.idle > 1500);
    if (h->open || ahead) for (unsigned i = HA_HALL; i <= HA_GHOST; ++i) want[i] = i != HA_LICH || rush_live == 1;
    if (shown || ahead) want[HA_NOISE] = want[HA_RUNE] = want[HA_FALL] = 1;
    if (h->won) want[HA_TROPHY] = 1;
    int start = 0;
    AcquireSRWLockExclusive(&ha.lock);
    for (unsigned i = 0; i < HA_SLOTS; ++i) {
        if (ha.state[i] == HS_READ) { ha.view[i] = ha_upload(ha.pic + i); ha.state[i] = ha.view[i] ? HS_THERE : HS_MISSING; }
        if (want[i] && ha.state[i] == HS_NONE) ha.state[i] = HS_WANTED;
        if (i < HA_HALL && !want[i] && ha.state[i] == HS_THERE && shown) { RR_RELEASE(ha.view[i]); ha.state[i] = HS_NONE; }
        start |= ha.state[i] == HS_WANTED;
    }
    if (ha.painting == HS_READ) {
        HaPic p = {CA_SIDE, CA_SIDE, CA_SIDE * 4, 1, (uint8_t *)ha.painted};
        ha.painted = NULL;
        ID3D11ShaderResourceView *view = ha_upload(&p);
        if (view) { RR_RELEASE(ha.atlas); ha.atlas = view; ha.shows = ha.made; }
        ha.painting = view ? HS_THERE : HS_MISSING;
    }
    if (ha.painting != HS_BUSY && !(ha.painting != HS_NONE && ha_same(&ask, &ha.ask)) && (shown || h->sworn || ahead || h->fresh)) { ha.ask = ask; ha.painting = HS_WANTED; }
    if (ha.gate && ha.book == HS_NONE) ha.book = HS_WANTED;
    start |= ha.painting == HS_WANTED || ha.book == HS_WANTED;
    if (start && !ha.works) ha.works = QueueUserWorkItem(ha_work, NULL, WT_EXECUTELONGFUNCTION) != 0;
    ReleaseSRWLockExclusive(&ha.lock);
}
/* Closing, or another device: what is on the graphics card goes. What the worker still reads stays with it. */
static void ha_release(void) {
    for (unsigned i = 0; i < HA_SLOTS; ++i) RR_RELEASE(ha.view[i]);
    RR_RELEASE(ha.atlas); RR_RELEASE(ha.line); RR_RELEASE(ha.burnt); RR_RELEASE(ha.fire); RR_RELEASE(ha.round);
    ha.bound = NULL; ha.idle = ha.last = ha.there = 0; ha.said[0] = 0;
    memset(&ha.shows, 0, sizeof ha.shows);
    AcquireSRWLockExclusive(&ha.lock);
    for (unsigned i = 0; i < HA_SLOTS; ++i) {
        if (ha.state[i] == HS_READ) free(ha.pic[i].data);
        if (ha.state[i] == HS_READ || ha.state[i] == HS_THERE || ha.state[i] == HS_WANTED) ha.state[i] = HS_NONE;
    }
    free(ha.painted);
    ha.painted = NULL;
    if (ha.painting != HS_BUSY) ha.painting = HS_NONE; else memset(&ha.ask, 255, sizeof ha.ask);
    free(ha.covers);
    ha.covers = NULL;
    if (ha.deck != HS_BUSY) ha.deck = HS_NONE;
    ReleaseSRWLockExclusive(&ha.lock);
}

/* ---- the brush ---- */
/* As ch_shader, but the picture can end softly at a level, and burn away from below with a glowing edge. low: where it
 * ends and how steeply; heat: how far it has burnt (below -1: not at all), the height of the card, time. */
static const char ha_shader[] =
    "cbuffer C:register(b0){float4 card,turn,roll,rect,spin,uv,tint,clp;} cbuffer F:register(b1){float4 low,heat;}"
    "Texture2D t:register(t0),n:register(t1); SamplerState s:register(s0),w:register(s1);"
    "struct O{float4 p:SV_Position;float2 u:T;float2 l:L;};"
    "float4 burn(O i):SV_Target{clip(float4(i.l-clp.xy,clp.zw-i.l));float4 c=t.Sample(s,i.u)*tint;c.a*=saturate((low.x-i.l.y)*low.y);"
    "float q=n.Sample(w,i.l/430+float2(0,heat.z)).a*.62+n.Sample(w,i.l/170-float2(0,heat.z*1.7)).a*.38;"
    "float b=heat.x*1.42-(.5-i.l.y/heat.y)-q*.42;clip(-b);"
    "float a=saturate(1+b*7),e=saturate(1+b*20);c.rgb*=1-.86*a*a;c.rgb+=(float3(1.0,.34,.05)*a*a*.8+float3(1.3,.95,.45)*e*e)*c.a;return c;}";
static void ha_init(ID3D11Device *d, __typeof__(&D3DCompile) compile) {
    ID3DBlob *p = NULL;
    D3D11_BUFFER_DESC bd = {32, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    D3D11_SAMPLER_DESC sd = {.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR, .AddressU = D3D11_TEXTURE_ADDRESS_WRAP, .AddressV = D3D11_TEXTURE_ADDRESS_WRAP,
        .AddressW = D3D11_TEXTURE_ADDRESS_WRAP, .ComparisonFunc = D3D11_COMPARISON_NEVER, .MaxAnisotropy = 1, .MaxLOD = D3D11_FLOAT32_MAX};
    if (SUCCEEDED(compile(ha_shader, sizeof ha_shader - 1, NULL, NULL, NULL, "burn", "ps_4_0", 0, 0, &p, NULL)))
        ID3D11Device_CreatePixelShader(d, p->lpVtbl->GetBufferPointer(p), p->lpVtbl->GetBufferSize(p), NULL, &ha.burnt);
    RR_RELEASE(p);
    ID3D11Device_CreateBuffer(d, &bd, NULL, &ha.fire);
    ID3D11Device_CreateSamplerState(d, &sd, &ha.round);
}
static void ha_use(ChPen *p, ID3D11ShaderResourceView *view) {
    if (ha.bound == view) return;
    ID3D11DeviceContext_PSSetShaderResources(p->dc, 0, 1, &view);
    ha.bound = view;
}
/* A part of the large picture; a texture of its own, u v and size of the piece from 0 to 1. */
static void ha_put(ChPen *p, RaPart from, float x, float y, float w, float h, float spin, float up, uint32_t rgb, float a) {
    if (!ha.lent && !ha.atlas) return;
    ha_use(p, ha.lent ? ha.lent : ha.atlas);
    ch_put(p, from, x, y, w, h, spin, up, rgb, a);
}
static void ha_view(ChPen *p, ID3D11ShaderResourceView *view, float u, float v, float uw, float vh, float x, float y, float w, float h, float spin, float up, uint32_t rgb, float a) {
    if (!view || a <= .004f || w == 0 || h == 0) return;
    const float k = p->dim / 255.f;
    ChQuad *q = &p->q;
    ha_use(p, view);
    q->rect[0] = x; q->rect[1] = y; q->rect[2] = w / 2; q->rect[3] = h / 2;
    q->spin[0] = cosf(spin); q->spin[1] = sinf(spin); q->spin[2] = up;
    q->uv[0] = u; q->uv[1] = v; q->uv[2] = uw; q->uv[3] = vh;
    q->tint[0] = (float)(rgb & 255) * k; q->tint[1] = (float)(rgb >> 8 & 255) * k; q->tint[2] = (float)(rgb >> 16 & 255) * k; q->tint[3] = (a > 1 ? 1 : a) * p->all;
    ID3D11DeviceContext_UpdateSubresource(p->dc, (ID3D11Resource *)ch.quad, 0, NULL, q, 0, 0);
    ID3D11DeviceContext_Draw(p->dc, 6, 0);
}
static void ha_pic(ChPen *p, unsigned slot, float u, float v, float uw, float vh, float x, float y, float w, float h, float spin, float up, uint32_t rgb, float a) { ha_view(p, ha.view[slot], u, v, uw, vh, x, y, w, h, spin, up, rgb, a); }
static void ha_all(ChPen *p, unsigned slot, float x, float y, float w, float h, float spin, float up, uint32_t rgb, float a) { ha_pic(p, slot, 0, 0, 1, 1, x, y, w, h, spin, up, rgb, a); }
/* on: use the shader above. end, soft: where the picture ends on the card and over how many dots; burnt: 0 to 1 (a little
 * below 0 the last of the glow goes out), or -1. */
static void ha_burn(ChPen *p, int on, float end, float soft, float burnt, float tall, float t) {
    const float v[8] = {end, 1 / soft, 0, 0, burnt <= -1 ? -9 : burnt, tall, t / 5200, 0};
    on = on && ha.burnt && ha.fire && ha.round && (ha.view[HA_NOISE] || burnt <= -1);
    ID3D11DeviceContext_PSSetShader(p->dc, on ? ha.burnt : ch.ps, NULL, 0);
    if (!on) return;
    ID3D11DeviceContext_UpdateSubresource(p->dc, (ID3D11Resource *)ha.fire, 0, NULL, v, 0, 0);
    ID3D11DeviceContext_PSSetConstantBuffers(p->dc, 1, 1, &ha.fire);
    ID3D11DeviceContext_PSSetShaderResources(p->dc, 1, 1, &ha.view[HA_NOISE]);
    ID3D11DeviceContext_PSSetSamplers(p->dc, 1, 1, &ha.round);
}
static ChPen ha_begin(ID3D11DeviceContext *dc, float all) {
    ChPen pen = {.dc = dc, .all = all, .dim = 1};
    ID3D11DeviceContext_VSSetShader(dc, ch.vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(dc, ch.ps, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(dc, 0, 1, &ch.quad);
    ID3D11DeviceContext_PSSetConstantBuffers(dc, 0, 1, &ch.quad);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, rr.smooth ? &rr.smooth : &rr.sampler);
    ha.bound = NULL;
    ch_blend(&pen, 0);
    ch_flat(&pen);
    ch_free(&pen);
    return pen;
}
static void ha_crisp(ChPen *p, int on) { ID3D11DeviceContext_PSSetSamplers(p->dc, 0, 1, on && rr.nearest ? &rr.nearest : rr.smooth ? &rr.smooth : &rr.sampler); }
/* On which place of the large picture this challenge is, -1: not there yet. */
static int ha_place(unsigned number) { for (int k = 0; k < 3; ++k) if (ha.atlas && !ha.shows.won && number && ha.shows.card[k] == number) return k; return -1; }
static uint32_t ha_white(void) { return RC_RGB(255, 255, 255); }

/* ---- a card ---- */
/* Sparks that rise inside a window of the card, or free on the screen. */
static void ha_sparks(ChPen *p, unsigned n, unsigned seed, float t, float x, float y, float w, float h, uint32_t ink, float a, float big) {
    for (unsigned i = 0; i < n; ++i) {
        const float u = rr_noise(i * 3 + 1 + 97 * seed), b = rr_noise(i * 3 + 2 + 97 * seed), c = rr_noise(i * 3 + 3 + 97 * seed), v = t / (2300 + 2700 * c) + b, r = v - (float)(int)v, size = big * (.6f + .9f * c);
        ha_put(p, ca_glint, x + (u - .5f) * w + 14 * sinf(r * 9 + u * 6), y + h / 2 - r * h, size, size, 0, 12, i & 1 ? ink : RC_RGB(255, 236, 200), sinf(r * 3.14159f) * a);
    }
}
/* The front of a challenge: the paper, the painting that fades into it, a rim in the colour of the rank. */
static void ha_front(ChPen *p, RaPart from, const RushDare *d, float t, float lift, float burnt) {
    const uint32_t white = ha_white(), ink = ha_ink[d->rank];
    const float mid = HA_WIN_Y + HA_WIN_H / 2.f - CH_H / 2.f, close = 1 - .06f * lift, sway = .006f * sinf(t / 2100.f) * lift;
    const float uw = .858f * close, vh = uw * HA_WIN_H / HA_WIN_W * HA_CARD_W / HA_CARD_H, top = d->arcana == 12 ? .33f : .162f;
    ha_burn(p, burnt >= 0, 9999, 1, burnt, CH_H, t);
    ha_put(p, from, 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1);
    ha_burn(p, 1, HA_WIN_Y + HA_WIN_H - CH_H / 2.f, 74, burnt, CH_H, t);
    ha_pic(p, d->arcana, .5f - uw / 2 + sway, top + (vh / close - vh) * .3f, uw, vh, 0, mid, HA_WIN_W, HA_WIN_H, 0, 0, white, 1);
    ha_burn(p, 0, 0, 1, -1, 0, 0);
    if (burnt >= 0) return;
    /* the rim: four fine lines and their light */
    const float x = HA_WIN_W / 2.f, y0 = mid - HA_WIN_H / 2.f, tall = HA_WIN_H - 30, a = .85f;
    ha_put(p, ca_white, 0, y0, 2 * x, 3, 0, 1, ink, a);
    ha_put(p, ca_white, -x, y0 + tall / 2, 3, tall, 0, 1, ink, a); ha_put(p, ca_white, x, y0 + tall / 2, 3, tall, 0, 1, ink, a);
    ch_clip(p, -x + 1, y0 + 1, x - 1, y0 + HA_WIN_H);
    ch_blend(p, 1);
    ha_put(p, ca_flash, 0, y0 + 20, 640, 260, 0, 0, ink, .22f + .12f * lift + .05f * sinf(t / 700.f));
    ha_sparks(p, 5 + 4 * d->rank, d->number, t, 0, mid, HA_WIN_W - 30, HA_WIN_H, ink, .55f + .4f * lift, 13);
    const float run = fmodf(t + 1100.f * (float)d->number, 4200.f) / 1000.f;
    if (run < 1 && lift > .5f) { ch_clip(p, 6 - CH_W / 2.f, 6 - CH_H / 2.f, CH_W / 2.f - 6, CH_H / 2.f - 6); ha_put(p, ca_shine, -430 + 860 * run, 0, 110, 1100, .42f, 0, white, .3f); }
    ch_blend(p, 0);
    ch_free(p);
}
/* Embers along the edge that burns. big: how large they are, a: how bright. */
static void ha_embers(ChPen *p, float wide, float burn, float t, float big, float a) {
    const float tall = wide * HA_CARD_H / HA_CARD_W, line = tall / 2 - tall * min(burn * 1.2f, 1.f);
    ch_blend(p, 1);
    ha_put(p, ca_flash, 0, line + 20, wide * 1.9f, 260, 0, 6, RC_RGB(255, 130, 40), .55f * a);
    for (unsigned i = 0; i < 34; ++i) {
        const float u = rr_noise(i * 3 + 7), b = rr_noise(i * 3 + 8), c = rr_noise(i * 3 + 9), v = t / (620 + 700 * c) + b, w = v - (float)(int)v, size = big * (7 + 13 * c) * (1 - w * .6f);
        ha_put(p, i % 5 ? ca_glint : ca_spark, (u - .5f) * wide + 40 * sinf(w * 6 + u * 9), line + 20 - w * (260 + 300 * b), size, i % 5 ? size : size * .6f, 0, 14, i & 1 ? RC_RGB(255, 160, 60) : RC_RGB(255, 224, 150), (1 - w) * a);
    }
    ch_blend(p, 0);
}
/* The whole Tarot card, this wide. */
static void ha_tarot(ChPen *p, const RushDare *d, float w, float burnt, float t) {
    const float h = w * HA_CARD_H / HA_CARD_W;
    if (burnt > -1) ha_burn(p, 1, 9999, 1, burnt, h, t);
    if (!ha.view[d->arcana]) ha_put(p, ca_back, 0, 0, w * CA_WIDE / CH_W, h * CA_TALL / CH_H, 0, 0, ha_white(), 1);
    ha_pic(p, d->arcana, 0, 0, 1, 1, 0, 0, w, h, 0, 0, ha_white(), 1);
    if (burnt > -1) ha_burn(p, 0, 0, 1, -1, 0, 0);
}
/* A soft shadow below a card. */
static void ha_shadow(ChPen *p, float w, float h, float a) { ha_put(p, ca_flash, 16, 26, w * 1.42f, h * 1.3f, 0, 0, 0, a); }

/* ---- the hall ---- */
static void ha_edges(ChPen *p, float a) {
    const RaPart l = {(short)(ca_shine.x + 32), ca_shine.y, 32, 64}, r = {ca_shine.x, ca_shine.y, 32, 64};
    ha_put(p, l, 260, 540, 520, 1080, 0, 0, 0, a); ha_put(p, r, 1660, 540, 520, 1080, 0, 0, 0, a);
    ha_put(p, l, 960, 170, 340, 1920, 1.5708f, 0, 0, a);
}
/* What moves behind a card: air and water, crystals, fire. */
static void ha_element(ChPen *p, const RushDare *d, float x, float y, float t, float a, float lift) {
    const float s = t / 1000.f;
    if (d->rank == RD_DARE) {
        ha_all(p, HA_WATER, x, y, 960, 960, s * .16f, 0, RC_RGB(190, 226, 255), a * (.75f + .25f * lift));
        ha_all(p, HA_WAVE, x, y, 1040, 1040, -s * .11f + 1, 0, RC_RGB(170, 214, 255), a * (.62f + .3f * lift));
    } else if (d->rank == RD_ORDEAL) {
        ha_all(p, HA_CRYSTAL, x, y + 12 * sinf(s * .8f), 1000, 1000, .05f * sinf(s * .31f), 0, RC_RGB(232, 206, 255), a * (.5f + .4f * lift));
        ha_all(p, HA_SHARD, x, y - 15 * sinf(s * .63f), 1070, 1070, -.07f * sinf(s * .27f), 0, RC_RGB(220, 190, 255), a * (.4f + .4f * lift));
    } else {
        ha_all(p, HA_RING, x, y, 1000, 1000, s * .24f, 0, ha_white(), a * (.66f + .34f * lift));
        ha_all(p, HA_FLAME, x, y, 960, 960, s * .37f + 2, 0, RC_RGB(255, 226, 200), a * (.4f + .5f * lift));
    }
}
static void ha_hall(ChPen *p, float t, float light) {
    static const struct { float x, y, wide, a, pace; } ghost[] = {{250, 850, 200, .5f, 1}, {1540, 900, 170, .42f, -.8f}, {1700, 300, 130, .3f, .6f}, {150, 260, 116, .28f, -.5f}, {960, 170, 100, .2f, .9f}};
    const uint32_t white = ha_white();
    const float s = t / 1000.f;
    p->dim = .78f * light;
    ha_all(p, HA_HALL, -520.7f + 1372.2f, -52 + 729, 2744.3f, 1457.9f, 0, 0, white, 1);
    p->dim = 1;
    ha_edges(p, .8f);
    ch_blend(p, 1);
    ha_put(p, ca_flash, 1580, -40, 1700, 1100, 0, 0, RC_RGB(255, 170, 80), .3f * light);
    ha_put(p, ca_flash, 960, 940, 900, 420, 0, 0, RC_RGB(120, 190, 255), (.13f + .04f * sinf(s * 1.3f)) * light);
    for (unsigned i = 0; i < sizeof ghost / sizeof *ghost; ++i) {
        const float a = s * .21f * ghost[i].pace + (float)i * 1.9f, x = ghost[i].x + 190 * sinf(a), y = ghost[i].y + 34 * sinf(a * 2.3f), way = cosf(a) * ghost[i].pace < 0 ? -1 : 1, turn = fabsf(cosf(a));
        ha_pic(p, HA_GHOST, way < 0 ? 1.f : 0.f, 0, way, 1, x, y, ghost[i].wide * (.55f + .45f * min(turn * 3, 1.f)), ghost[i].wide / 2, .1f * sinf(a * 3), 0, RC_RGB(120, 215, 255), ghost[i].a * light * (.75f + .25f * sinf(s * 1.7f + (float)i)));
    }
    ha_sparks(p, 46, 5, t * .45f, 960, 560, 1800, 1100, RC_RGB(255, 206, 128), .5f * light, 9);
    ch_blend(p, 0);
}
/* The lich himself, on the floor below the cards. Magic rises around him while he deals, turns them, or an oath is sworn. */
static void ha_keeper(ChPen *p, const RushFrame *f, uint64_t now, float light) {
    const RushPalace *h = &f->hall;
    const int64_t t = (int64_t)(now - h->at), said = h->word ? (int64_t)(now - h->word_at) : -1, taken = h->taken ? (int64_t)(now - h->taken_at) : -1;
    const int speaks = h->word && said < 60 + 26 * (int64_t)wcslen(h->word);
    const unsigned pose = ph_pose(h, t, said, speaks, h->asked ? (int64_t)(now - h->asked_at) : -1, taken);
    const float s = (float)t / 1000, magic = ph_magic(h, t, taken) * light, foot = LY_Y;
    if (light <= .01f) return;
    ha_put(p, ca_flash, LY_X, foot - 2, 250, 62, 0, 0, 0, .85f * light);
    ch_blend(p, 1);
    ha_put(p, ca_flash, LY_X, foot - 70, 420, 420, 0, 0, RC_RGB(130, 170, 255), (.2f + .5f * magic) * light);
    if (magic > .01f) {
        ch_card(p, LY_X, foot - 4, 1, 0, 1.2f, 0);
        ha_all(p, HA_RING, 0, 0, 430, 430, s * .9f, 0, RC_RGB(170, 200, 255), .95f * magic);
        ha_all(p, HA_RUNE, 0, 0, 260, 260, -s * .6f, 0, RC_RGB(150, 130, 255), .5f * magic);
        ch_flat(p);
        ha_sparks(p, 22, 21, t * 1.4f, LY_X, foot - 96, 260, 220, RC_RGB(150, 190, 255), magic, 13);
    }
    ch_blend(p, 0);
    ha_crisp(p, 1);
    p->dim = light * (.9f + .1f * magic);
    ha_pic(p, HA_LICH, (float)pose / LY_POSES, 0, 1.f / LY_POSES, 1, LY_X, foot + (HL_H / 2 - HL_FOOT) * 2, HL_W * 2, HL_H * 2, 0, 0, ha_white(), light);
    p->dim = 1;
    ha_crisp(p, 0);
}
/* What the lich says: letters that come one by one, near the lower edge. */
static void ha_speech(ChPen *p, const RushFrame *f, uint64_t now) {
    const wchar_t *s = f->hall.word;
    if (!s) return;
    if (!ha.line || wcsncmp(ha.said, s, 95)) {
        enum { WIDE = 1536 };
        uint32_t *line = calloc((size_t)WIDE * RC_LINE_H, 4);
        RcCanvas c;
        RR_RELEASE(ha.line);
        if (line && rc_open(&c, line, WIDE, RC_LINE_H)) {
            ha.said_wide = rc_text(&c, RF_INFO, 8, 44, s, RC_RGB(222, 238, 246), RC_GLOW);
            rc_close(&c);
            ha.line = rr_texture(line, WIDE, RC_LINE_H);
        }
        free(line);
        wcsncpy(ha.said, s, 95);
        ha.said[95] = 0;
    }
    if (!ha.line) return;
    const float shown = ch_part((int64_t)(now - f->hall.word_at), 60, 40 + 26 * (int)wcslen(s)), left = 960 - (float)ha.said_wide / 2 - 8;
    ch_clip(p, left, 960, left + 10 + shown * ((float)ha.said_wide + 12), 1080);
    ha_use(p, ha.line);
    ChQuad *q = &p->q;
    q->rect[0] = left + 768; q->rect[1] = 1030; q->rect[2] = 768; q->rect[3] = 32;
    q->spin[0] = 1; q->spin[1] = q->spin[2] = 0; q->uv[0] = q->uv[1] = 0; q->uv[2] = q->uv[3] = 1;
    q->tint[0] = q->tint[1] = q->tint[2] = 1; q->tint[3] = p->all;
    ID3D11DeviceContext_UpdateSubresource(p->dc, (ID3D11Resource *)ch.quad, 0, NULL, q, 0, 0);
    ID3D11DeviceContext_Draw(p->dc, 6, 0);
    ch_free(p);
}
/* The band for the line on top. */
static void ha_band(ChPen *p, float a) { ha_put(p, ca_white, 960, 82, 1920, 50, 0, 0, 0, .5f * a); }
static void ha_oath(ChPen *p, const RushFrame *f, int64_t since);
static void ha_draw_hall(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushPalace *h = &f->hall;
    const int64_t t = (int64_t)(now - h->at), since = h->taken ? (int64_t)(now - h->taken_at) : -1;
    const uint32_t white = ha_white(), gold = RC_RGB(255, 206, 110);
    const float step = ha.last && now > ha.last && now - ha.last < 200 ? (float)(now - ha.last) : 16, near_ = 1 - expf(-step / 70), going = h->out ? ro_ease(ch_part((int64_t)(now - h->out), 0, PH_CLOSE)) : 0;
    const float leaving = ro_ease(ch_part(since, PO_LEAVE, PO_END - PO_LEAVE)), dusk = ro_ease(ch_part(since, 0, PO_GATHER)), rise = ro_ease(ch_part(t, 120, PH_RISE));
    ha.last = now;
    ChPen pen = ha_begin(dc, (float)f->fade / 255.f * (1 - going) * (1 - leaving));
    ha_put(&pen, ca_white, 960, 540, RC_W, RC_H, 0, 0, RC_RGB(4, 5, 9), ro_ease(ch_part(t, 0, 160)));
    if (dusk < 1) ha_hall(&pen, (float)t, rise * (1 - .9f * dusk));
    if (h->taken) ha_put(&pen, ca_white, 960, 540, RC_W, RC_H, 0, 0, RC_RGB(5, 3, 4), .94f * dusk);
    if (dusk < 1) ha_keeper(&pen, f, now, rise * (1 - dusk));
    const int ready = !h->taken && !h->out && t >= ph_ready_at(h);
    for (int pass = 0; pass < 2; ++pass)
        for (int n = 0; n < 3; ++n) {
            const int top = (int)(h->taken ? h->taken - 1 : h->over % 3), k = (top + 1 + n) % 3, hot = k == top, mine = h->taken && hot;
            const RushDare *d = ph_there(h, k) ? rush_dare(h->card[k]) : NULL;
            const int place = d ? ha_place(d->number) : -1;
            if (!d) continue;
            float to_yaw = 0, to_pitch = 0;
            if (ready && hot && !pass) {
                if (f->mouse) { to_yaw = (float)(f->pointer_x - ph_x(k)) / (CH_W / 2.f) * .15f; to_pitch = (float)(f->pointer_y - PH_Y) / (CH_H / 2.f) * .09f; }
                else { to_yaw = .075f * sinf((float)t / 900.f); to_pitch = .04f * sinf((float)t / 1300.f); }
                if (to_yaw > .17f || to_yaw < -.17f || to_pitch > .11f || to_pitch < -.11f) to_yaw = to_pitch = 0;
            }
            if (!pass) {
                ha.lift[k] += ((ready && hot) || mine ? 1 - ha.lift[k] : -ha.lift[k]) * near_;
                ha.yaw[k] += (to_yaw - ha.yaw[k]) * near_; ha.pitch[k] += (to_pitch - ha.pitch[k]) * near_;
            }
            const float fly = ch_part(t, ph_fly_at(h, k), PH_FLY), left = (1 - fly) * (1 - fly) * (1 - fly), flip = ch_part(t, ph_turn_at(h, k), PH_TURN), lift = ha.lift[k], asked = h->asked == (unsigned)k + 1 && !h->taken ? 1 : 0;
            if (fly <= 0) continue;
            /* From the keeper's hands to its place. */
            float x = (float)ph_x(k) + (960 - (float)ph_x(k)) * left, y = PH_Y + 380 * left - 90 * sinf(fly * 3.14159f) * (h->looked ? 0 : 1) - 12 * lift, size = (1 - .82f * left) * (1 + .05f * lift + .03f * asked), roll = ph_tilt(k) + (2.6f - 1.3f * (float)k) * left, shown = min(fly * 5, 1.f);
            size *= 1 + .07f * sinf(flip * 3.14159f);
            roll *= 1 - .6f * lift;
            const float faced = (float)(t - (ph_turn_at(h, k) + PH_TURN / 2)), awake = h->looked ? fly : ch_part((int64_t)faced, 0, 700);
            if (!pass) {
                /* Behind the cards: their elements. */
                if (awake <= 0) continue;
                ch_flat(&pen);
                ch_blend(&pen, 1);
                ha_put(&pen, ca_flash, x, y, 1100, 1150, 0, 0, ha_ink[d->rank], (.3f + .3f * lift) * awake * (1 - dusk));
                ha_element(&pen, d, x, y, (float)t, awake * (h->taken ? 1 - dusk : ready ? .62f + .38f * lift : .8f), lift);
                ch_blend(&pen, 0);
                continue;
            }
            if (mine) continue;                                                                    /* it burns: ha_oath */
            if (h->taken) {
                const float v = ch_part(since, 0, 460);
                y += 620 * v * v; roll += (float)(k - top) * .3f * v; size *= 1 - .15f * v; shown *= 1 - v;
            }
            if (shown <= 0) continue;
            const float whole = pen.all;
            pen.all *= shown;
            ch_card(&pen, x, y, size, 0, 0, roll);
            ha_shadow(&pen, CH_W, CH_H, .7f);
            ch_blend(&pen, 1);
            if (faced > 0 && faced < 760 && !h->looked) { const float v = faced / 760; ha_put(&pen, ca_flash, 0, 0, 760 + 700 * v, 900 + 700 * v, 0, 0, ha_ink[d->rank], (1 - v) * (1 - v)); }
            ha_put(&pen, ca_glow, 0, 0, ca_glow.w, ca_glow.h, 0, 0, asked ? RC_RGB(255, 226, 150) : gold, lift * (.72f + .28f * sinf((float)t / (asked ? 110.f : 300.f))));
            ch_blend(&pen, 0);
            pen.dim = (1 - .38f * (ready ? 1 - lift : 0)) * (.5f + .5f * fabsf(cosf(flip * 3.14159f)));
            if (flip < .5f || place < 0) { ch_card(&pen, x, y, size, flip < .5f ? flip * 3.14159f : 0, 0, roll); ha_put(&pen, ca_back, 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1); }
            else { ch_card(&pen, x, y, size, (flip - 1) * 3.14159f + ha.yaw[k], ha.pitch[k], roll); ha_front(&pen, ca_front(place), d, (float)t, lift, -1); }
            pen.dim = 1;
            pen.all = whole;
        }
    ch_flat(&pen);
    if (h->taken) { ha_oath(&pen, f, since); return; }
    ha_band(&pen, rise);
    ha_speech(&pen, f, now);
}
/* The oath: the card comes forward and turns, fire closes around it, its rank and name in gold, it burns from below. */
static void ha_oath(ChPen *p, const RushFrame *f, int64_t since) {
    const RushPalace *h = &f->hall;
    const int k = (int)h->taken - 1;
    const RushDare *d = rush_dare(h->card[k]);
    if (!d) return;
    const int place = ha_place(d->number);
    const uint32_t white = ha_white();
    const float t = (float)since, s = t / 1000, g = ro_ease(ch_part(since, 0, PO_GATHER)), turn = ch_part(since, 150, PO_GATHER - 100), shut = ro_ease(ch_part(since, PO_GATHER - 120, PO_FIRE)), burn = ch_part(since, PO_BURN, PO_BURNT - PO_BURN), after = ch_part(since, PO_BURNT - 260, 420);
    const float x = (float)ph_x(k) + (960 - (float)ph_x(k)) * g, y = PH_Y - 12 + (470 - PH_Y + 12) * g, beat = 1 + .012f * sinf(s * 5.1f), wide = 396;
    ch_blend(p, 1);
    ha_put(p, ca_flash, 960, 500, 1500, 1500, 0, 0, RC_RGB(255, 120, 40), .5f * shut * (1 - .7f * burn) * (1 - .8f * after) + .08f * sinf(s * 7) * shut * (1 - after));
    ha_put(p, ca_rays, 960, 480, 1500, 1500, s * .14f, 0, RC_RGB(255, 150, 70), .34f * shut * (1 - burn) * (1 - after));
    /* Two rings that close from outside, against each other. */
    const float r = (1240 + 900 * (1 - shut)) * beat;
    ha_all(p, HA_RING, 960, 470, r, r, -s * .45f + 1.2f * (1 - shut), 0, white, shut * (1 - .85f * after));
    ha_all(p, HA_FLAME, 960, 470, r * .97f, r * .97f, s * .7f - 1.6f * (1 - shut), 0, RC_RGB(255, 236, 214), .75f * shut * (1 - .85f * after));
    ch_blend(p, 0);
    if (burn < 1) {
        const float hop = 1 + .06f * sinf(turn * 3.14159f), roll = ph_tilt(k) * (1 - g) - .06f * g + .008f * sinf(s * 2.3f) * g;
        ch_card(p, x, y, hop, 0, 0, roll);
        ha_shadow(p, wide, wide * 1.7f, .6f * (1 - burn));
        if (turn < .5f) {
            ch_card(p, x, y, (1.05f + .15f * turn) * hop, turn * 3.14159f, 0, roll);
            if (place >= 0) ha_front(p, ca_front(place), d, t, 1, -1);
        } else {
            ch_card(p, x, y, hop, (turn - 1) * 3.14159f + .05f * sinf(s * 1.4f) * g, .03f * sinf(s * 1.1f), roll);
            ha_tarot(p, d, wide, since < PO_BURN ? -1 : burn, t);
        }
        if (burn > 0) { ch_card(p, x, y, 1, 0, 0, roll); ha_embers(p, wide, burn, t, 1, min(burn * 8, 1.f)); }
        ch_flat(p);
    }
    ch_blend(p, 1);
    /* the light as the fire meets */
    const float hit = ch_part(since, PO_GATHER + PO_FIRE - 160, 620);
    if (hit > 0 && hit < 1) { ha_put(p, ca_flash, 960, 480, 900 + 1500 * hit, 900 + 1500 * hit, 0, 0, RC_RGB(255, 190, 110), (1 - hit) * (1 - hit)); ha_put(p, ca_ring, 960, 480, 700 + 1700 * hit, 700 + 1700 * hit, 0, 0, white, (1 - hit) * .6f); }
    ha_sparks(p, 60, 11, t * 1.6f, 960, 560, 1500, 1160, RC_RGB(255, 140, 50), .8f * shut * (1 - after), 12);
    ch_blend(p, 0);
    const float word = ro_ease(ch_part(since, PO_NAME, 420)) * (1 - after);
    if (place >= 0 && word > 0) {
        ha_put(p, ca_flash, 960, 930, 1500, 330, 0, 0, 0, .75f * word);
        ha_put(p, ha_rank(d->rank), 960, 902 + 20 * (1 - word), 1024 * (1.35f - .35f * word), 100, 0, 0, white, word);
        ha_put(p, ha_name(place), 960, 980, 1018 * 1.3f, 64 * 1.3f, 0, 0, white, ro_ease(ch_part(since, PO_NAME + 220, 420)) * (1 - after));
    }
}

/* ---- on the main screen ---- */
/* Other battles for the asking (rc_again draws the ring): its lights glow, and the one that is used up bursts. */
static void ha_draw_rolls(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    static uint64_t since;
    enum { BURST = 1300 };
    if (!ha.atlas || f->iron.on) { since = 0; return; }
    if (!since || now < since) since = now;
    const float s = (float)(now % 3600000) / 1000.f, x = RC_AGAIN_X, y = RC_AGAIN_Y, r = RC_AGAIN, come = ch_part((int64_t)(now - since), 0, 500);
    const float gone = f->rolled_at && now >= f->rolled_at ? ch_part((int64_t)(now - f->rolled_at), 0, BURST) : 1, near_ = f->focus == RU_ROLL ? 1.f : 0.f, beat = .74f + .26f * sinf(s * 2.1f);
    const uint32_t gold = RC_RGB(255, 186, 84), pale = RC_RGB(255, 226, 164);
    const unsigned left = min(f->rolls, RUSH_ROLLS);
    const int endless = f->rolls == RUSH_ENDLESS;            /* nothing goes out then: the whole ring flares */
    ChPen pen = ha_begin(dc, (float)f->fade / 255.f);
    ch_blend(&pen, 1);
    if (left) {
        const float full = .55f + .15f * (float)left;
        ha_put(&pen, ca_flash, x, y, 270, 270, 0, 0, gold, (.19f + .09f * near_) * beat * full * come);
        ha_put(&pen, ca_rays, x, y, 230, 230, s * .22f, 0, pale, (.12f + .09f * near_) * beat * full * come);
        ha_put(&pen, ca_rays, x, y, 170, 170, -s * .31f, 0, gold, (.08f + .07f * near_) * full * come);
    }
    for (unsigned k = 0; k < RUSH_ROLLS; ++k) {
        const int last = k == left && gone < 1;
        if (k >= left && !last) continue;
        const float from = rc_again_at(k, 0) * 6.2831853f, wide = (rc_again_at(k, 1) - rc_again_at(k, 0)) * 6.2831853f;
        const float light = (last ? 1.1f * (1 - gone) * (1 - gone) : (.42f + .10f * sinf(s * 2.1f - (float)k * 1.1f) + (endless ? .6f * (1 - gone) * (1 - gone) : 0))) * come, far_ = last ? 34 * gone : 0;
        for (unsigned i = 0; i < 7; ++i) {
            const float a = from + wide * ((float)i + .5f) / 7, out = r + far_;
            ha_put(&pen, ca_flash, x + out * cosf(a), y + out * sinf(a), 40, 40, 0, 0, gold, light);
        }
        if (last) continue;
        const float run = s * .45f + (float)k * .37f, go = run - floorf(run), a = from + wide * go;      /* a glint that runs along it */
        ha_put(&pen, ca_glint, x + r * cosf(a), y + r * sinf(a), 30, 30, s, 0, pale, sinf(go * 3.1415927f) * come);
    }
    if (left) ha_sparks(&pen, 4 + 2 * left, 61, s * 1000, x, y - 6, 120, 120, pale, .7f * come, 10);
    if (gone < 1) {
        const float fade = (1 - gone) * (1 - gone), wide = 1 - (1 - gone) * (1 - gone);
        ha_put(&pen, ca_flash, x, y, 160 + 300 * wide, 160 + 300 * wide, 0, 0, gold, .42f * fade);
        ha_put(&pen, ca_ring, x, y, 90 + 190 * wide, 90 + 190 * wide, 0, 0, gold, .9f * fade);
        ha_put(&pen, ca_rays, x, y, 300, 300, s * 1.4f, 0, pale, .34f * fade);
        ha_put(&pen, ca_flash, x + 34, y + 34, 60 + 30 * wide, 60 + 30 * wide, 0, 0, pale, .5f * fade);
        const float mid = (rc_again_at(left, 0) + rc_again_at(left, 1)) * 3.1415927f, arc = endless ? 6.2831853f : 2.1f;
        for (unsigned i = 0; i < 26; ++i) {
            const float b = rr_noise(i * 3 + 11), c = rr_noise(i * 3 + 12), d = rr_noise(i * 3 + 13), a = mid + (b - .5f) * arc, out = r + (30 + 100 * c) * wide, size = (9 + 12 * d) * (1 - gone * .6f);
            ha_put(&pen, i % 3 ? ca_glint : ca_spark, x + out * cosf(a), y + out * sinf(a) + 40 * gone * gone, size, size, 0, 0, i & 1 ? gold : pale, min((1 - gone) * 2.2f, 1.f));
        }
    }
    ch_blend(&pen, 0);
}
static void ha_draw_desk(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushPalace *h = &f->hall;
    const RushDare *d = rush_dare(h->sworn);
    const float s = (float)(now % 3600000) / 1000.f;
    if (!ha.atlas || (!d && !h->fresh)) return;
    ChPen pen = ha_begin(dc, (float)f->fade / 255.f);
    if (h->fresh) {
        /* New cards in the Palace: its picture breathes a cold light. */
        const float x = RC_LEFT + RC_PLACE * 2 + 60, y = 694, beat = .62f + .38f * sinf(s * 2.4f);
        ch_blend(&pen, 1);
        ha_put(&pen, ca_flash, x, y, 330, 250, 0, 0, RC_RGB(110, 150, 255), .55f * beat);
        ha_put(&pen, ca_rays, x, y, 250, 250, s * .3f, 0, RC_RGB(170, 190, 255), .42f * beat);
        ha_sparks(&pen, 9, 3, s * 1000, x, y - 10, 170, 150, RC_RGB(150, 190, 255), .9f, 13);
        ch_blend(&pen, 0);
    }
    const int place = d ? ha_place(d->number) : -1;
    if (!d || place < 0 || !ha.view[d->arcana]) return;
    if (ha.formed != h->sworn_at) { ha.formed = h->sworn_at; ha.there = now; }                         /* the first time this one is seen here */
    enum { WIDE = 396, BACK = PS_WAIT + PS_GLOW };                                                      /* as wide as in the hall, so the fire looks the same */
    const int64_t t = (int64_t)(now - ha.there);
    const float form = ch_part(t, BACK, PS_FORM), burnt = form < 1 ? 1 - 1.25f * form : -1, glow = ch_part(t, PS_WAIT, PS_GLOW), hot = glow * (1 - ch_part(t, PS_IN - 150, 450)), done = ch_part(t, PS_IN - 160, 660);
    const float roll = .12f + .012f * sinf(s * 1.1f), tall = (float)PS_W * HA_CARD_H / HA_CARD_W, small = (float)PS_W / WIDE, high = (float)WIDE * HA_CARD_H / HA_CARD_W;
    if (hot > 0) ha_put(&pen, ca_flash, PS_X, PS_Y, 400, 560, 0, 0, RC_RGB(26, 10, 4), .9f * hot);          /* the map is bright: fire needs a dark ground */
    ch_blend(&pen, 1);
    ha_put(&pen, ca_flash, PS_X, PS_Y, 270, 410, 0, 0, ha_ink[d->rank], (.5f + .14f * sinf(s * 1.9f)) * form);
    if (done > 0 && done < 1) { ha_put(&pen, ca_flash, PS_X, PS_Y, 360 + 420 * done, 480 + 420 * done, 0, 0, ha_ink[d->rank], .9f * (1 - done) * (1 - done)); ha_put(&pen, ca_ring, PS_X, PS_Y, 230 + 300 * done, 230 + 300 * done, 0, 0, ha_white(), .5f * (1 - done)); }
    if (hot > 0) {
        ha_put(&pen, ca_flash, PS_X, PS_Y, 330, 440, 0, 0, RC_RGB(255, 104, 30), .17f * hot);
        ha_put(&pen, ca_rays, PS_X, PS_Y, 380, 380, s * .5f, 0, RC_RGB(255, 130, 50), .15f * hot);
        /* what is left of it comes together from all around */
        for (unsigned i = 0; i < 90; ++i) {
            const float a = rr_noise(i * 5 + 3) * 6.283f, b = rr_noise(i * 5 + 4), c = rr_noise(i * 5 + 5), go = ch_part(t, PS_WAIT + (int)(560 * b), 520);
            if (go <= 0 || go >= 1) continue;
            const float away = (1 - go) * (1 - go), r = (95 + 95 * c) * away, spin = a + 1.7f * away, size = (8 + 11 * c) * (.5f + .5f * go);
            ha_put(&pen, i % 4 ? ca_glint : ca_spark, PS_X + r * cosf(spin) + 26 * (b - .5f), PS_Y + 1.25f * r * sinf(spin) + 90 * (c - .5f), size, i % 4 ? size : size * .6f, 0, 0, i & 1 ? RC_RGB(255, 150, 60) : RC_RGB(255, 226, 160), min(go * 4, 1.f) * min((1 - go) * 5, 1.f));
        }
    }
    ch_blend(&pen, 0);
    if (form > 0) {
        const float yaw = .07f * sinf(s * .7f), size = small * (1 + .07f * sinf(3.14159f * min(done * 1.4f, 1.f))), whole = pen.all;
        ch_card(&pen, PS_X, PS_Y, 1, yaw, 0, roll);
        ha_shadow(&pen, PS_W, tall, .75f * form * form * form);
        ch_card(&pen, PS_X, PS_Y, size, yaw, 0, roll);
        if (!ha.burnt || !ha.view[HA_NOISE]) pen.all *= form;                                           /* no fire here: it fades in */
        if (burnt > -1) ha_burn(&pen, 1, 9999, 1, burnt, high, (float)t);
        ha_put(&pen, ca_white, 0, 0, WIDE + 5 / small, high + 5 / small, 0, 0, ha_ink[d->rank], .8f);
        ha_tarot(&pen, d, WIDE, burnt, (float)t);
        pen.all = whole;
        if (hot > 0) ha_embers(&pen, WIDE, max(burnt, 0.f), (float)t, 1.9f, .8f * hot * (1 - .8f * done));
    }
    ch_flat(&pen);
    ch_blend(&pen, 1);
    ha_sparks(&pen, 8, 7, s * 1000, PS_X, PS_Y, PS_W + 40, tall + 60, ha_ink[d->rank], .8f * form, 11);
    if (done > 0 && done < 1) ha_put(&pen, ca_flash, PS_X, PS_Y, 300, 420, 0, 0, ha_ink[d->rank], .3f * (1 - done) * (1 - done));
    ch_blend(&pen, 0);
    const float word = ro_ease(ch_part(t, PS_IN - 200, 400)), x = PS_X + PS_W / 2.f + 16;
    ha_put(&pen, ca_flash, x + 64, PS_Y - 6, 260, 170, 0, 0, 0, .62f * word);
    ha_put(&pen, ha_label(d->rank), x + 168, PS_Y - 32, 336, 64, 0, 0, ha_white(), word);
    ha_put(&pen, ha_side(place), x + 168, PS_Y - 4, 336, 64, 0, 0, ha_white(), word);
    ha_put(&pen, ha_side2(place), x + 168, PS_Y + 23, 336, 64, 0, 0, ha_white(), word);
}

/* ---- the prize ---- */
/* The face of a trait that can be won, its picture in the light. The card lies where the pen says. */
static void ha_treasure(ChPen *p, int k, unsigned rank, int all, float t, float lift) {                /* all: several things on this one card */
    const uint32_t white = ha_white(), ink = ch_colour(&(RushOffer){.kind = RG_GEAR, .tier = (uint8_t)rank});
    const float mid = CW_Y + CW_MORE / 2.f - CH_H / 2.f, turn = (float)t / 1000, bob = 5 * sinf(turn * 1.9f + (float)k);
    ha_put(p, ca_front(k), 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1);
    ch_clip(p, CW_X - CH_W / 2.f + 1, CW_Y - CH_H / 2.f + 1, CW_X + CW_W - CH_W / 2.f - 1, CW_Y + CW_MORE - CH_H / 2.f - 1);
    ch_blend(p, 1);
    ha_put(p, ca_rays, 0, mid, 560, 560, turn * .16f + (float)k, 0, ink, .6f + .3f * lift);
    ha_put(p, ca_rays, 0, mid, 400, 400, -turn * .23f, 0, white, .16f + .14f * lift);
    ch_blend(p, 0);
    if (all) {
        ha_put(p, ha_set, 0, mid + bob + 10, ha_set.w, ha_set.h, 0, 0, 0, .4f);
        ha_put(p, ha_set, 0, mid + bob, ha_set.w, ha_set.h, 0, 10 + 16 * lift, white, 1);
    } else {
        ha_crisp(p, 1);
        ha_put(p, ha_trait(k), 0, mid + bob + 14, 198, 198, 0, 0, 0, .4f);
        ha_put(p, ha_trait(k), 0, mid + bob, 192, 192, 0, 14 + 26 * lift, white, 1);
        ha_crisp(p, 0);
    }
    ch_blend(p, 1);
    ha_sparks(p, 6 + 5u * rank, 40 + (unsigned)k, (float)t, 0, mid, CW_W - 30, CW_MORE, ink, .7f, 13);
    const float run = fmodf((float)t + 900.f * (float)k, 3600.f) / 900.f;
    if (run < 1 && (rank > 1 || lift > .5f)) { ch_clip(p, 6 - CH_W / 2.f, 6 - CH_H / 2.f, CH_W / 2.f - 6, CH_H / 2.f - 6); ha_put(p, ca_shine, -430 + 860 * run, 0, 110, 1100, .42f, 0, white, .34f); }
    ch_blend(p, 0);
    ch_free(p);
}
static void ha_draw_prize(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushPalace *h = &f->hall;
    const RushDare *d = rush_dare(h->won);
    const int64_t t = (int64_t)(now - h->won_at), since = h->taken_prize ? (int64_t)(now - h->prize_at) : -1;
    const int gather = h->prizes > 1 ? PP_GATHER : 0, there = ha.atlas && ha.shows.won == h->won;
    const uint32_t white = ha_white();
    if (!d) return;
    const float step = ha.last && now > ha.last && now - ha.last < 200 ? (float)(now - ha.last) : 16, near_ = 1 - expf(-step / 70), gone = ro_ease(ch_part(since, gather + PP_GO / 2, PP_GO / 2 + PP_LAND)), here = ro_ease(ch_part(t, 0, 320));
    ha.last = now;
    ChPen pen = ha_begin(dc, (float)f->fade / 255.f);
    ha_put(&pen, ca_white, 960, 540, RC_W, RC_H, 0, 0, RC_RGB(8, 6, 8), .9f * here * (1 - gone));
    ch_blend(&pen, 1);
    ha_sparks(&pen, 34, 13, (float)t * .6f, 960, 560, 1900, 1160, RC_RGB(255, 180, 90), .55f * here * (1 - gone), 12);
    ch_blend(&pen, 0);
    if (!there) return;
    const float fly = ch_part(t, PP_FIRST, PP_FLY), left = (1 - fly) * (1 - fly) * (1 - fly), flip = ch_part(t, PP_TURN_AT, PP_TURN), spread = ro_ease(ch_part(t, PP_TURN_AT + PP_TURN, PP_SPREAD)), faced = (float)(t - PP_TURN_AT - PP_TURN / 2);
    if (fly <= 0) return;
    const int ready = !h->taken_prize && t >= PP_READY;
    const float word = ro_ease(ch_part(t, PP_TURN_AT + PP_TURN / 2, 460)) * (1 - ro_ease(ch_part(since, 0, 260)));
    if (word > 0) {
        ch_blend(&pen, 1);
        ha_put(&pen, ca_flash, 960, 174, 1100, 330, 0, 0, RC_RGB(255, 170, 70), .4f * word);
        ch_blend(&pen, 0);
        if (!h->trade) ha_pic(&pen, HA_TROPHY, 150.f / 1024, 20.f / 256, 656.f / 1024, 198.f / 256, 960, 174 - 24 * (1 - word), 430 * (1.3f - .3f * word), 130, 0, 0, white, word);
    }
    const int last = (int)(h->taken_prize ? h->taken_prize - 1 : h->over_prize);
    for (int n = 0; n < (int)h->prizes; ++n) {
        const int k = (last + 1 + n) % (int)h->prizes, hot = k == last, mine = h->taken_prize && hot;
        const RushTrait *r = h->goods ? NULL : rush_trait(h->prize[k]);
        if ((!r && !h->goods) || (flip < .5f && !hot)) continue;                                       /* until it turns there is one card */
        const RushOffer o = {.kind = RG_GEAR, .tier = (uint8_t)(r ? r->rank : d->rank + 1)};
        float home_x = h->goods ? RC_ROW + RC_CELL * RUSH_UNITS / 2 : RC_LEFT + RC_PLACE * 3 + 60, home_y = h->goods ? RC_BOX + 90 : 694;      /* traits go to the gate, goods to the army */
        const uint32_t ink = ch_colour(&o);
        const float army_x = RC_ROW + RC_CELL * RUSH_UNITS / 2;
        if (h->trade || d->gives == RP_LONE) { home_x = army_x; home_y = RC_BOX + 90; }                /* for soldiers, not for the gate */
        float to_yaw = 0, to_pitch = 0;
        if (ready && hot) {
            if (f->mouse) { to_yaw = (float)(f->pointer_x - pp_x(h, k)) / (CH_W / 2.f) * .15f; to_pitch = (float)(f->pointer_y - PP_Y) / (CH_H / 2.f) * .09f; }
            else { to_yaw = .075f * sinf((float)t / 900.f); to_pitch = .04f * sinf((float)t / 1300.f); }
            if (to_yaw > .17f || to_yaw < -.17f || to_pitch > .11f || to_pitch < -.11f) to_yaw = to_pitch = 0;
        }
        ha.lift[k] += ((ready && hot) || mine ? 1 - ha.lift[k] : -ha.lift[k]) * near_;
        ha.yaw[k] += (to_yaw - ha.yaw[k]) * near_; ha.pitch[k] += (to_pitch - ha.pitch[k]) * near_;
        const float lift = ha.lift[k];
        float x = 960 + ((float)pp_x(h, k) - 960) * spread, y = PP_Y - 1050 * left - 12 * lift, size = (1 + .2f * left) * (1 + .035f * lift) * (1 + .08f * sinf(flip * 3.14159f)), roll = -.8f * left, shown = 1;
        if (mine) {
            const float g = ro_ease(ch_part(since, 0, gather ? gather : 1)), v = ro_ease(ch_part(since, gather, PP_GO)), hx = home_x, hy = home_y;
            x += (960 - x) * g; x += (hx - x) * v; y += (hy - y) * v - 190 * v * (1 - v); size *= 1 - .9f * v; roll = .5f * v; shown = 1 - ch_part(since, gather + PP_GO - 90, 130);
        } else if (h->taken_prize) { const float v = ch_part(since, 0, 430); y += 520 * v * v; roll = (float)(k - last) * .16f * v; size *= 1 - .12f * v; shown = 1 - v; }
        if (shown <= 0) continue;
        const float whole = pen.all;
        pen.all *= shown;
        ch_card(&pen, x, y, size, 0, 0, roll);
        ha_shadow(&pen, CH_W, CH_H, .6f);
        ch_blend(&pen, 1);
        if (faced > 0 && faced < 900) { const float v = faced / 900; ha_put(&pen, ca_flash, 0, 0, 760 + 900 * v, 900 + 900 * v, 0, 0, ink, (1 - v) * (1 - v)); ha_put(&pen, ca_rays, 0, 0, 1300, 1300, faced / 900, 0, ink, (1 - v) * .8f); }
        ha_put(&pen, ca_glow, 0, 0, ca_glow.w, ca_glow.h, 0, 0, ink, (flip < .5f ? .5f : lift) * (.72f + .28f * sinf((float)t / 300.f)));
        ch_blend(&pen, 0);
        pen.dim = (1 - .45f * (ready || h->taken_prize ? 1 - lift : 0)) * (.5f + .5f * fabsf(cosf(flip * 3.14159f)));
        if (flip < .5f) { ch_card(&pen, x, y, size, flip * 3.14159f, 0, roll); ha_front(&pen, ca_back, d, (float)t, 1, -1); }
        else {
            ch_card(&pen, x, y, size, (flip - 1) * 3.14159f + ha.yaw[k], ha.pitch[k], roll);
            ha_treasure(&pen, k, o.tier, h->all || h->goods, (float)t, lift);
        }
        pen.dim = 1;
        pen.all = whole;
        if (mine && since > gather + PP_GO - 120) {
            /* It arrives at the gate. */
            const float v = ch_part(since, gather + PP_GO - 120, PP_LAND + 100), hx = home_x, hy = home_y;
            ch_flat(&pen);
            ch_blend(&pen, 1);
            ha_put(&pen, ca_flash, hx, hy, 300 + 340 * v, 260 + 300 * v, 0, 0, ink, (1 - v) * 1.2f);
            ha_put(&pen, ca_ring, hx, hy, 90 + 330 * v, 60 + 220 * v, 0, 0, white, 1 - v);
            ha_sparks(&pen, 14, 21, (float)since * 3, hx, hy - 20, 200, 200, ink, 1 - v, 16);
            ch_blend(&pen, 0);
        }
    }
}

/* ---- over the battle, before its first turn ---- */
static void ha_draw_banner(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushDare *d = rush_dare(f->hall.banner);
    const int64_t t = (int64_t)(now - f->hall.banner_at);
    const int place = d ? ha_place(d->number) : -1;
    if (!d || t < PB_WAIT || t >= PB_END || place < 0) return;
    const uint32_t white = ha_white(), ink = ha_ink[d->rank];
    const float s = (float)t / 1000, in = ch_part(t, PB_WAIT, PB_IN), left = (1 - in) * (1 - in) * (1 - in), out = ch_part(t, PB_BREAK, 420), word = ro_ease(ch_part(t, PB_WAIT + 240, 420)) * (1 - ro_ease(out)), wide = 262;
    ChPen pen = ha_begin(dc, 1);
    const float band = ro_ease(in) * (1 - ro_ease(out)), x = 560, y = 500;
    ha_put(&pen, ca_white, 960, y, RC_W + 4, 330 * band, 0, 0, RC_RGB(8, 6, 8), .74f * band);
    ha_put(&pen, ca_white, 960, y - 165 * band, RC_W + 4, 3, 0, 0, ink, .9f * band);
    ha_put(&pen, ca_white, 960, y + 165 * band, RC_W + 4, 3, 0, 0, ink, .9f * band);
    ch_blend(&pen, 1);
    ha_put(&pen, ca_flash, x, y, 900, 1000, 0, 0, ink, .5f * band);
    ha_put(&pen, ca_rays, x, y, 900, 900, s * .2f, 0, ink, .4f * band);
    if (d->rank == RD_NIGHTMARE) { ha_all(&pen, HA_RING, x, y, 840, 840, s * .4f, 0, white, .8f * band); }
    ch_blend(&pen, 0);
    if (out < 1) {
        const float whole = pen.all, burst = 1 + .5f * out * out;
        pen.all *= min(in * 4, 1.f) * (1 - out);
        ch_card(&pen, x, y - 700 * left, (1 + .35f * left) * burst, (1 - ro_ease(in)) * 3.14159f + .08f * sinf(s * 1.6f), 0, -.07f + .5f * left);
        ha_shadow(&pen, wide, wide * 2.09f, .6f);
        if (in > .5f || ro_ease(in) > .5f) ha_tarot(&pen, d, wide, -1, 0); else ha_put(&pen, ca_back, 0, 0, CA_WIDE * .6f, CA_TALL * .78f, 0, 0, white, 1);
        pen.all = whole;
        ch_flat(&pen);
    }
    ch_blend(&pen, 1);
    if (out > 0 && out < 1) { ha_put(&pen, ca_flash, x, y, 500 + 1700 * out, 700 + 1500 * out, 0, 0, white, (1 - out)); }
    ch_blend(&pen, 0);
    if (word > 0) {
        const float cx = 1230;
        ha_put(&pen, ha_rank(d->rank), cx, y - 96 + 14 * (1 - word), 1229 * (1.25f - .25f * word), 120, 0, 0, white, word);
        ha_put(&pen, ha_name(place), cx, y - 10, 1018 * 1.35f, 64 * 1.35f, 0, 0, white, word);
        ha_put(&pen, ha_rule(place), cx, y + 56, 1018 * 1.15f, 64 * 1.15f, 0, 0, white, word);
        ha_put(&pen, ha_who(place), cx, y + 116, 336 * 1.15f, 64 * 1.15f, 0, 0, white, word);
    }
}
#endif
