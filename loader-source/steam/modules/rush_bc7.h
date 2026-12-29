/* The game's picture format (BC7): 4x4 blocks of 16 bytes. Reading covers every
 * kind of block; writing makes the kind with one pair of colours, and where that
 * is not good enough (rb_fit) the one with two pairs. */
#ifndef RUSH_BC7_H
#define RUSH_BC7_H
#include <stdint.h>
#include <string.h>

/* Which pair of colours a dot uses (low bits) and where an index is one bit
 * shorter (8), after Sergii Kudlai's bcdec (MIT). First dot in the low bits. */
static const uint64_t rb_parts[2][64] = {{
    0x9100110011001108, 0x9000100010001008, 0x9110111011101118, 0x9110110011001008, 0x9100100010000008, 0x9111111011101108,
    0x9111111011001008, 0x9110110010000008, 0x9100100000000008, 0x9111111111101108, 0x9111111010000008, 0x9110100000000008,
    0x9111111111101008, 0x9111111100000008, 0x9111111111110008, 0x9111000000000008, 0x9111011100010008, 0x0000000010001918,
    0x0111000900000008, 0x0000100011001918, 0x0000000010001908, 0x0111001900010008, 0x0011000900000008, 0x9000110011001118,
    0x0000100010001908, 0x0011000900010008, 0x0110011001100918, 0x0011011001101908, 0x0001011911101008, 0x0000111911110008,
    0x0111000110001918, 0x0011100110011908, 0x9010101010101018, 0x9111000011110008, 0x0101101009011018, 0x0011001911001108,
    0x0011110000111908, 0x0101010910101018, 0x9001011010010118, 0x9010010101011018, 0x0111001111001918, 0x0001001911001008,
    0x0011001001001908, 0x0011101111011908, 0x0110100110010918, 0x9100001100111108, 0x9001100101100118, 0x0000011009100008,
    0x0000001009110018, 0x0000010011100908, 0x0100111009000008, 0x0010011900100008, 0x9100100100110118, 0x9001001101101108,
    0x0011100111000918, 0x0110001110011908, 0x9001001100110118, 0x9001110011000118, 0x9000000101111118, 0x9110011100011008,
    0x9100110011110008, 0x0000111111001908, 0x0111011101000908, 0x9110111000100018}, {
    0xa222122011009108, 0x1222112a11009008, 0x9122112a10020008, 0x911011002200a228, 0xa211221900000008, 0xa200220011009108,
    0x911111112200a208, 0x9122112a11001108, 0xa222111900000008, 0xa222111911110008, 0xa222222219110008, 0xa100210029002108,
    0xa110211029102118, 0xa210221022902218, 0xa221221121109108, 0x0222002a10029108, 0xa211211011009008, 0x0022100a11009118,
    0xa211221922110008, 0x911122002200a208, 0xa220222011109118, 0x1222122a10009008, 0xa210221019000008, 0x0122092a00110008,
    0x000011002290a218, 0xa222221921002108, 0x011012291a210118, 0x12211a2109100008, 0xa200201920112208, 0xa222200201900118,
    0x91002a1022101108, 0x9222112a00020008, 0xa221221920000008, 0x910021002200a228, 0xa220220021009108, 0x02100a1002900218,
    0x00002a2219110008, 0x0210290a10210218, 0x021010a921020218, 0x91002a1100221108, 0x910000222a111108, 0xa222222210109018,
    0x9212121a00000008, 0xa211220022912208, 0x910022001100a208, 0x922102201a210228, 0x901022222a221018, 0x9212121a12120008,
    0xa222101010109018, 0x911022201110a228, 0xa111200021912008, 0xa112211221920008, 0xa220111011902228, 0xa000211921112008,
    0xa222011001900118, 0xa112291200000008, 0xa222222201900118, 0xa200190011002208, 0xa200221922112208, 0xa192000000000008,
    0x900020001000a008, 0xa229222022212228, 0xa222222222229018, 0x0222102a11029118}};
static const uint8_t rb_weight[3][16] = {{0, 21, 43, 64}, {0, 9, 18, 27, 37, 46, 55, 64}, {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64}};

static inline void rb_decode(const uint8_t *block, uint32_t out[16]) {
    /* pairs, partition bits, colour bits, alpha bits, extra low bit (1 each, 2 per pair), index bits, second index bits */
    static const uint8_t kinds[8][7] = {{3, 4, 4, 0, 1, 3, 0}, {2, 6, 6, 0, 2, 3, 0}, {3, 6, 5, 0, 0, 2, 0}, {2, 6, 7, 0, 1, 2, 0},
                                        {1, 0, 5, 6, 0, 2, 3}, {1, 0, 7, 8, 0, 2, 2}, {1, 0, 7, 7, 1, 4, 0}, {2, 6, 5, 5, 1, 2, 0}};
    unsigned __int128 bits;
    memcpy(&bits, block, 16);
    unsigned kind = 0;
    while (kind < 8 && !(block[0] >> kind & 1)) ++kind;
    if (kind == 8) { memset(out, 0, 64); return; }
    bits >>= kind + 1;
#define RB_TAKE(n) ({ const unsigned n_ = (n), v_ = (unsigned)bits & ((1u << n_) - 1); bits >>= n_; v_; })
    const uint8_t *k = kinds[kind];
    const uint64_t part = k[0] > 1 ? rb_parts[k[0] - 2][RB_TAKE(k[1])] : 8;
    const unsigned turn = k[6] ? RB_TAKE(2) : 0, swap = kind == 4 ? RB_TAKE(1) : 0, ends = 2u * k[0];
    unsigned end[6][4];
    for (unsigned c = 0; c < 4; ++c) for (unsigned e = 0; e < ends; ++e) end[e][c] = c < 3 ? RB_TAKE(k[2]) : k[3] ? RB_TAKE(k[3]) : 255;
    unsigned low[6] = {0};
    if (k[4]) for (unsigned e = 0; e < ends; e += k[4]) { low[e] = RB_TAKE(1); if (k[4] == 2) low[e + 1] = low[e]; }
    for (unsigned e = 0; e < ends; ++e)
        for (unsigned c = 0; c < (k[3] ? 4u : 3u); ++c) {
            unsigned size = c < 3 ? k[2] : k[3], v = end[e][c];
            if (k[4]) { v = v << 1 | low[e]; ++size; }
            v <<= 8 - size;
            end[e][c] = v | v >> size;
        }
    uint8_t one[16], two[16];
    for (unsigned i = 0; i < 16; ++i) one[i] = rb_weight[k[5] - 2][RB_TAKE(k[5] - (part >> 4 * i >> 3 & 1u))];
    if (k[6]) for (unsigned i = 0; i < 16; ++i) two[i] = rb_weight[k[6] - 2][RB_TAKE(k[6] - (i == 0))];
    else memcpy(two, one, 16);
#undef RB_TAKE
    for (unsigned i = 0; i < 16; ++i) {
        const unsigned e = 2 * (unsigned)(part >> 4 * i & 3), colour = swap ? two[i] : one[i], alpha = swap ? one[i] : two[i];
        uint8_t v[4];
        for (unsigned c = 0; c < 4; ++c) { const unsigned w = c < 3 ? colour : alpha; v[c] = (uint8_t)((end[e][c] * (64 - w) + end[e + 1][c] * w + 32) >> 6); }
        if (turn) { const uint8_t t = v[turn - 1]; v[turn - 1] = v[3]; v[3] = t; }
        memcpy(out + i, v, 4);
    }
}
static inline unsigned rb_apart(const uint8_t *a, const uint8_t *b) {
    unsigned sum = 0;
    for (unsigned c = 0; c < 4; ++c) sum += (unsigned)((a[c] - b[c]) * (a[c] - b[c]));
    return sum;
}
/* One pair of colours (the two dots furthest apart) and sixteen steps between them. */
static inline void rb_encode(uint8_t *out, const uint32_t *px, int stride) {
    uint8_t p[16][4], end[2][4], index[16];
    unsigned low[2], from = 0, to = 0, most = 0;
    for (unsigned i = 0; i < 16; ++i) { memcpy(p[i], px + i / 4 * stride + i % 4, 4); if (!p[i][3]) memset(p[i], 0, 4); }
    for (unsigned i = 0; i < 16; ++i) for (unsigned j = 0; j < i; ++j) { const unsigned d = rb_apart(p[i], p[j]); if (d > most) { most = d; from = i; to = j; } }
    const uint8_t *pick[2] = {p[from], p[to]};
    for (unsigned e = 0; e < 2; ++e) {
        low[e] = pick[e][3] > 127;                        /* solid stays solid, clear stays clear */
        for (unsigned c = 0; c < 4; ++c) { const int v = (pick[e][c] + 1 - (int)low[e]) >> 1; end[e][c] = (uint8_t)(v > 127 ? 127 : v < 0 ? 0 : v); }
    }
    for (unsigned turn = 0; turn < 2; ++turn) {
        for (unsigned i = 0; i < 16; ++i) {
            unsigned best = ~0u;
            for (unsigned s = 0; s < 16; ++s) {
                uint8_t v[4];
                for (unsigned c = 0; c < 4; ++c) v[c] = (uint8_t)(((end[0][c] * 2 + low[0]) * (64 - rb_weight[2][s]) + (end[1][c] * 2 + low[1]) * rb_weight[2][s] + 32) >> 6);
                const unsigned d = rb_apart(v, p[i]);
                if (d < best) { best = d; index[i] = (uint8_t)s; }
            }
        }
        if (index[0] < 8) break;                          /* the first index has three bits only */
        uint8_t t[4]; memcpy(t, end[0], 4); memcpy(end[0], end[1], 4); memcpy(end[1], t, 4);
        const unsigned l = low[0]; low[0] = low[1]; low[1] = l;
    }
    unsigned __int128 bits = 64;
    unsigned at = 7;
    for (unsigned c = 0; c < 4; ++c) for (unsigned e = 0; e < 2; ++e, at += 7) bits |= (unsigned __int128)end[e][c] << at;
    bits |= (unsigned __int128)low[0] << 63 | (unsigned __int128)low[1] << 64;
    at = 65;
    for (unsigned i = 0; i < 16; ++i) { bits |= (unsigned __int128)(index[i] & (i ? 15 : 7)) << at; at += i ? 4 : 3; }
    memcpy(out, &bits, 16);
}
/* ---- blocks with clear, dark and bright dots side by side ----
 * How far two dots are apart to the eye: on black and on white. Colour counts as much as the dot covers. */
static inline unsigned rb_seen(const uint8_t *a, const uint8_t *b) {
    const int veil = 255 * (b[3] - a[3]);
    unsigned sum = 0;
    for (unsigned c = 0; c < 3; ++c) {
        const int dark = (a[c] * a[3] - b[c] * b[3]) / 128, light = (a[c] * a[3] - b[c] * b[3] + veil) / 128;
        sum += (unsigned)(dark * dark + light * light);
    }
    return sum;
}
typedef struct { uint8_t end[2][4], low[2]; } RbPair;       /* seven bits (kind 6) or five (kind 7) and the extra low bit */
static inline void rb_steps(const RbPair *pair, unsigned size, unsigned kind, uint8_t to[16][4]) {
    int from[2][4];
    for (unsigned e = 0; e < 2; ++e) for (unsigned c = 0; c < 4; ++c) { const unsigned v = (unsigned)(pair->end[e][c] << 1 | pair->low[e]) << (7 - size); from[e][c] = (int)(v | v >> (size + 1)); }
    for (unsigned s = 0; s < 4u << 2 * (kind == 6); ++s) {
        const int w = rb_weight[kind == 6 ? 2 : 0][s];
        for (unsigned c = 0; c < 4; ++c) to[s][c] = (uint8_t)((from[0][c] * (64 - w) + from[1][c] * w + 32) >> 6);
    }
}
/* The best pair for the dots of `mask`, and what is still wrong with them. */
static inline unsigned rb_pair(const uint8_t p[16][4], unsigned mask, unsigned kind, RbPair *best, uint8_t index[16]) {
    const unsigned size = kind == 6 ? 7 : 5, steps = kind == 6 ? 16 : 4, top = (1u << size) - 1;
    float end[2][4];
    unsigned from = 16, to = 16, most = 0, least = ~0u;
    for (unsigned i = 0; i < 16; ++i) {
        if (!(mask >> i & 1)) continue;
        if (from == 16) from = to = i;
        for (unsigned j = 0; j < i; ++j) if (mask >> j & 1) { const unsigned d = rb_apart(p[i], p[j]); if (d > most) { most = d; from = j; to = i; } }
    }
    for (unsigned c = 0; c < 4; ++c) { end[0][c] = p[from][c]; end[1][c] = p[to][c]; }
    for (unsigned round = 0; round < 3; ++round) {
        RbPair pair;
        uint8_t step[16][4], at[16] = {0};
        for (unsigned e = 0; e < 2; ++e) {
            float off[2] = {0, 0};
            uint8_t v[2][4];
            for (unsigned l = 0; l < 2; ++l)
                for (unsigned c = 0; c < 4; ++c) {
                    const float all = (float)(2 * top + 1);
                    int q = (int)((end[e][c] * all / 255.f - (float)l) / 2.f + .5f);
                    q = q < 0 ? 0 : q > (int)top ? (int)top : q;
                    const float d = (float)(2 * q + (int)l) * 255.f / all - end[e][c];
                    v[l][c] = (uint8_t)q;
                    off[l] += c == 3 ? 4 * d * d : d * d;                                      /* solid must stay solid */
                }
            pair.low[e] = off[1] < off[0];
            memcpy(pair.end[e], v[pair.low[e]], 4);
        }
        rb_steps(&pair, size, kind, step);
        unsigned wrong = 0;
        for (unsigned i = 0; i < 16; ++i) {
            if (!(mask >> i & 1)) continue;
            unsigned near_ = ~0u;
            for (unsigned s = 0; s < steps; ++s) { const unsigned d = rb_seen(step[s], p[i]); if (d < near_) { near_ = d; at[i] = (uint8_t)s; } }
            wrong += near_;
        }
        if (wrong < least) { least = wrong; *best = pair; for (unsigned i = 0; i < 16; ++i) if (mask >> i & 1) index[i] = at[i]; }
        else break;
        if (!wrong) break;
        /* The ends that suit these steps best. */
        float aa = 0, ab = 0, bb = 0, ax[4] = {0}, bx[4] = {0};
        for (unsigned i = 0; i < 16; ++i) {
            if (!(mask >> i & 1)) continue;
            const float w = (float)rb_weight[kind == 6 ? 2 : 0][at[i]] / 64.f, u = 1 - w;
            aa += u * u; ab += u * w; bb += w * w;
            for (unsigned c = 0; c < 4; ++c) { ax[c] += u * p[i][c]; bx[c] += w * p[i][c]; }
        }
        const float all = aa * bb - ab * ab;
        if (all < 1e-4f) break;
        for (unsigned c = 0; c < 4; ++c) {
            const float a = (ax[c] * bb - bx[c] * ab) / all, b = (bx[c] * aa - ax[c] * ab) / all;
            end[0][c] = a < 0 ? 0 : a > 255 ? 255 : a; end[1][c] = b < 0 ? 0 : b > 255 ? 255 : b;
        }
    }
    return least;
}
static inline void rb_turn(RbPair *pair, uint8_t index[16], unsigned mask, unsigned last) {
    uint8_t t[4]; memcpy(t, pair->end[0], 4); memcpy(pair->end[0], pair->end[1], 4); memcpy(pair->end[1], t, 4);
    const uint8_t l = pair->low[0]; pair->low[0] = pair->low[1]; pair->low[1] = l;
    for (unsigned i = 0; i < 16; ++i) if (mask >> i & 1) index[i] = (uint8_t)(last - index[i]);
}
/* enough: how much may be wrong with a block before two pairs are tried. Returns what is wrong. */
static inline unsigned rb_fit(uint8_t *out, const uint32_t *px, int stride, unsigned enough) {
    uint8_t p[16][4], index[16] = {0};
    RbPair pair[2] = {0};
    for (unsigned i = 0; i < 16; ++i) { memcpy(p[i], px + i / 4 * stride + i % 4, 4); if (!p[i][3]) memset(p[i], 0, 4); }
    unsigned wrong = rb_pair(p, 0xffff, 6, pair, index), shape = 64;
    unsigned __int128 bits;
    unsigned at;
#define RB_PUT(v, n) do { bits |= (unsigned __int128)(v) << at; at += (n); } while (0)
    for (unsigned s = 0; s < 64 && wrong > enough; ++s) {
        uint8_t in[16];
        RbPair two[2] = {0};
        unsigned mask = 0;
        for (unsigned i = 0; i < 16; ++i) mask |= (unsigned)(rb_parts[0][s] >> 4 * i & 1) << i;
        const unsigned one = rb_pair(p, ~mask & 0xffff, 7, two, in);
        if (one >= wrong) continue;
        const unsigned both = one + rb_pair(p, mask, 7, two + 1, in);
        if (both < wrong) { wrong = both; shape = s; memcpy(pair, two, sizeof pair); memcpy(index, in, 16); }
    }
    if (shape == 64) {
        if (index[0] > 7) rb_turn(pair, index, 0xffff, 15);
        bits = 64; at = 7;
        for (unsigned c = 0; c < 4; ++c) for (unsigned e = 0; e < 2; ++e) RB_PUT(pair[0].end[e][c], 7);
        RB_PUT(pair[0].low[0], 1); RB_PUT(pair[0].low[1], 1);
        for (unsigned i = 0; i < 16; ++i) RB_PUT(index[i], i ? 4 : 3);
    } else {
        const uint64_t part = rb_parts[0][shape];
        for (unsigned k = 0; k < 2; ++k) {
            unsigned mask = 0, first = 16;
            for (unsigned i = 0; i < 16; ++i) if ((part >> 4 * i & 1) == k) { mask |= 1u << i; if (part >> 4 * i & 8) first = i; }
            if (first < 16 && index[first] > 1) rb_turn(pair + k, index, mask, 3);
        }
        bits = 128; at = 8;
        RB_PUT(shape, 6);
        for (unsigned c = 0; c < 4; ++c) for (unsigned e = 0; e < 4; ++e) RB_PUT(pair[e / 2].end[e & 1][c], 5);
        for (unsigned e = 0; e < 4; ++e) RB_PUT(pair[e / 2].low[e & 1], 1);
        for (unsigned i = 0; i < 16; ++i) RB_PUT(index[i], part >> 4 * i & 8 ? 1 : 2);
    }
#undef RB_PUT
    memcpy(out, &bits, 16);
    return wrong;
}
#endif
