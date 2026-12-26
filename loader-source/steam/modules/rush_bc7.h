/* The game's picture format (BC7): 4x4 blocks of 16 bytes. Reading covers every
 * kind of block; writing only makes the kind with one pair of colours. */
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
#endif
