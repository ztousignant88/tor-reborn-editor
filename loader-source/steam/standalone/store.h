/* How the game stores its files: as they are, as a scrambled ZIP with one member (.dat), or as one LZ4 block (MLZ0).
 * Unpacks the player's files and packs ours. */
#ifndef STANDALONE_STORE_H
#define STANDALONE_STORE_H
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../modules/rush_files.h"          /* rf_inflate, rf_mask, rf_u16, rf_u32 */
#pragma GCC diagnostic pop

enum { SA_RAW, SA_DAT, SA_MLZ0, SA_KINDS };

static uint32_t sa_crc(const uint8_t *p, size_t n) {
    static uint32_t table[4][256];
    static volatile LONG ready;
    if (!ready) {                                               /* made twice if two threads meet here: the same numbers */
        for (unsigned i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0);
            table[0][i] = c;
        }
        for (unsigned i = 0; i < 256; ++i)
            for (int k = 1; k < 4; ++k) table[k][i] = table[k - 1][i] >> 8 ^ table[0][table[k - 1][i] & 255];
        MemoryBarrier();
        ready = 1;
    }
    uint32_t c = ~0u;
    for (; n >= 4; n -= 4, p += 4) {
        c ^= rf_u32(p);
        c = table[3][c & 255] ^ table[2][c >> 8 & 255] ^ table[1][c >> 16 & 255] ^ table[0][c >> 24];
    }
    while (n--) c = c >> 8 ^ table[0][(c ^ *p++) & 255];
    return ~c;
}
static void sa_put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void sa_put16(uint8_t *p, unsigned v) { const uint16_t s = (uint16_t)v; memcpy(p, &s, 2); }

/* ---- the game's scrambling ---- */
static const uint8_t sa_key_a[60] = {
    0xb0, 0xbc, 0x6d, 0x19, 0xe5, 0x14, 0xb6, 0xea, 0xf4, 0xcb, 0x16, 0xb1, 0x7d, 0xe5, 0x7f, 0xb5, 0x0b, 0x7c, 0x5e, 0xc4,
    0x2d, 0x4f, 0x31, 0x99, 0x67, 0x98, 0x19, 0xe8, 0x28, 0x58, 0xde, 0xc9, 0xc1, 0x9b, 0xc9, 0x83, 0x34, 0xc4, 0x64, 0x85,
    0x36, 0xfa, 0x0e, 0xde, 0xfb, 0xe7, 0x68, 0x99, 0x71, 0x32, 0x34, 0x36, 0xe5, 0x01, 0x7d, 0x63, 0x5c, 0x81, 0x77, 0x7c};
static const uint8_t sa_key_b[68] = {
    0xc6, 0x53, 0x98, 0xed, 0xd0, 0xaa, 0xe0, 0x1b, 0x43, 0x31, 0x16, 0x32, 0xce, 0x0d, 0x52, 0x57, 0x7b, 0x72, 0x0f, 0xfb,
    0xb7, 0xa9, 0xc6, 0xf1, 0xf1, 0x72, 0x2c, 0x89, 0x5f, 0xb2, 0x1b, 0xfa, 0xa8, 0xdb, 0xe3, 0xe2, 0x41, 0xb5, 0xbe, 0xc9,
    0x5d, 0xae, 0xc6, 0x21, 0xe4, 0xd2, 0x88, 0x74, 0x97, 0x26, 0x4f, 0x87, 0x7a, 0xf0, 0x69, 0x7a, 0xb7, 0x7e, 0x15, 0x09,
    0xba, 0x55, 0xad, 0xca, 0xb1, 0x60, 0x34, 0x76};
static void sa_unscramble(uint8_t *p, size_t n) {
    const uint8_t first = p[0];
    for (size_t i = 0; i + 1 < n; ++i) p[i] = (uint8_t)(p[i] << 3 | p[i + 1] >> 5);
    p[n - 1] = (uint8_t)(p[n - 1] << 3 | first >> 5);
    rf_mask(p, n, sa_key_a, 15, 8);
    rf_mask(p + 16, n - 16, sa_key_b, 17, p[15] & 0x7f);
}
static void sa_scramble(uint8_t *p, size_t n) {
    rf_mask(p + 16, n - 16, sa_key_b, 17, p[15] & 0x7f);
    rf_mask(p, n, sa_key_a, 15, 8);
    const uint8_t last = p[n - 1];
    for (size_t i = n - 1; i; --i) p[i] = (uint8_t)(p[i] >> 3 | p[i - 1] << 5);
    p[0] = (uint8_t)(p[0] >> 3 | last << 5);
}

/* ---- unpacking ---- */
static int sa_unlz4(const uint8_t *p, size_t n, uint8_t *out, size_t size) {
    size_t i = 0, at = 0;
    while (i < n) {
        const unsigned both = p[i++];
        size_t run = both >> 4, back;
        if (run == 15) for (unsigned more = 255; more == 255; run += more) { if (i >= n) return 0; more = p[i++]; }
        if (run > n - i || run > size - at) return 0;
        memcpy(out + at, p + i, run);
        i += run; at += run;
        if (i == n) break;                                      /* the last piece has no copy */
        if (n - i < 2) return 0;
        back = rf_u16(p + i); i += 2;
        run = (both & 15) + 4;
        if ((both & 15) == 15) for (unsigned more = 255; more == 255; run += more) { if (i >= n) return 0; more = p[i++]; }
        if (!back || back > at || run > size - at) return 0;
        for (; run; --run, ++at) out[at] = out[at - back];
    }
    return at == size;
}
/* The content of a stored file, `size` bytes, or NULL. `file` is used up. */
static uint8_t *sa_unpack(uint8_t *file, size_t n, size_t size) {
    uint8_t *out = malloc(size + 1);
    int ok = 0;
    if (!out) { free(file); return NULL; }
    uint8_t head[40];
    if (n > sizeof head) { memcpy(head, file, sizeof head); sa_unscramble(head, sizeof head); }
    if (n >= 8 && !memcmp(file, "MLZ0", 4)) {
        ok = rf_u32(file + 4) == size && sa_unlz4(file + 8, n - 8, out, size);
    } else if (n > sizeof head && rf_u32(head) == 0x04034b50) {
        sa_unscramble(file, n);
        size_t end = n - 22;
        while (end && end + 65557 > n && rf_u32(file + end) != 0x06054b50) --end;
        const size_t dir = rf_u32(file + end) == 0x06054b50 ? rf_u32(file + end + 16) : n;
        if (dir + 46 <= n && rf_u32(file + dir) == 0x02014b50) {
            const unsigned method = rf_u16(file + dir + 10);
            const size_t packed = rf_u32(file + dir + 20), whole = rf_u32(file + dir + 24), local = rf_u32(file + dir + 42);
            if (whole == size && local + 30 <= n && rf_u32(file + local) == 0x04034b50) {
                const size_t at = local + 30 + rf_u16(file + local + 26) + rf_u16(file + local + 28);
                if (at <= n && packed <= n - at && method == 8) ok = rf_inflate(file + at, packed, out, size, 0);
                else if (at <= n && packed <= n - at && !method && packed == size) { memcpy(out, file + at, size); ok = 1; }
            }
        }
    } else if (n == size) { memcpy(out, file, n); ok = 1; }
    free(file);
    if (!ok) { free(out); return NULL; }
    return out;
}

/* ---- deflate: quick, not the smallest ---- */
typedef struct { uint8_t *out; size_t at, room; uint64_t bits; unsigned n; int full; } SaBits;
static void sa_bits(SaBits *b, uint32_t value, unsigned n) {
    b->bits |= (uint64_t)value << b->n;
    for (b->n += n; b->n >= 8; b->n -= 8, b->bits >>= 8) {
        if (b->at < b->room) b->out[b->at++] = (uint8_t)b->bits; else b->full = 1;
    }
}
/* Huffman code lengths of at most `most` bits, and the codes with their bits turned round. */
static void sa_codes(const uint32_t *count, unsigned n, unsigned most, uint8_t *len, uint16_t *code) {
    uint32_t weight[2 * 288], c[288];
    uint16_t order[288], up[2 * 288];
    memcpy(c, count, n * sizeof *c);
    for (;;) {
        unsigned used = 0;
        for (unsigned i = 0; i < n; ++i) if (c[i]) {
            unsigned k = used++;
            for (; k && c[order[k - 1]] > c[i]; --k) order[k] = order[k - 1];
            order[k] = (uint16_t)i;
        }
        for (unsigned k = 0; k < used; ++k) weight[k] = c[order[k]];
        unsigned leaf = 0, node = used, end = used;             /* leaves, then joined nodes: both rows go upwards */
        while (used - leaf + end - node > 1) {
            unsigned pair[2];
            for (int k = 0; k < 2; ++k) pair[k] = leaf < used && (node == end || weight[leaf] <= weight[node]) ? leaf++ : node++;
            weight[end] = weight[pair[0]] + weight[pair[1]];
            up[pair[0]] = up[pair[1]] = (uint16_t)end;
            ++end;
        }
        uint8_t depth[2 * 288];
        unsigned deepest = 0;
        depth[end - 1] = 0;
        for (unsigned k = end - 1; k--;) { depth[k] = (uint8_t)(depth[up[k]] + 1); if (depth[k] > deepest) deepest = depth[k]; }
        if (deepest <= most) {
            memset(len, 0, n);
            for (unsigned k = 0; k < used; ++k) len[order[k]] = depth[k];
            break;
        }
        for (unsigned i = 0; i < n; ++i) if (c[i]) c[i] = (c[i] + 1) / 2;       /* flatter, and again */
    }
    unsigned per[16] = {0}, next[16] = {0}, value = 0;
    for (unsigned i = 0; i < n; ++i) ++per[len[i]];
    per[0] = 0;
    for (unsigned k = 1; k < 16; ++k) next[k] = value = (value + per[k - 1]) << 1;
    for (unsigned i = 0; i < n; ++i) {
        unsigned v = len[i] ? next[len[i]]++ : 0, r = 0;
        for (unsigned k = 0; k < len[i]; ++k, v >>= 1) r = r << 1 | (v & 1);
        code[i] = (uint16_t)r;
    }
}
enum { SA_TOKENS = 32768, SA_WINDOW = 32768, SA_HASH = 32768, SA_TRIES = 8 };
typedef struct {
    uint32_t token[SA_TOKENS];                                  /* a byte, or 1 << 31 | length << 16 | (distance - 1) */
    int32_t head[SA_HASH], before[SA_WINDOW];
    uint8_t length_code[259], far_code[512];
} SaPacker;
static const uint16_t sa_length_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t sa_length_more[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t sa_far_base[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static unsigned sa_far(const SaPacker *z, unsigned d) { return d < 256 ? z->far_code[d] : z->far_code[256 + (d >> 7)]; }  /* d: distance - 1 */
static void sa_block(SaPacker *z, SaBits *b, unsigned tokens, int last) {
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint32_t lit[286] = {0}, far_[30] = {0}, small[19] = {0};
    uint8_t lit_len[286], far_len[30], small_len[19];
    uint16_t lit_code[286], far_code[30], small_code[19];
    lit[256] = 1;
    far_[0] = far_[1] = small[0] = small[1] = 1;                /* never fewer than two codes: some readers insist */
    lit[0] += 1;
    for (unsigned i = 0; i < tokens; ++i) {
        const uint32_t t = z->token[i];
        if (!(t >> 31)) { ++lit[t]; continue; }
        ++lit[257 + z->length_code[t >> 16 & 511]];
        ++far_[sa_far(z, t & 0xffff)];
    }
    sa_codes(lit, 286, 15, lit_len, lit_code);
    sa_codes(far_, 30, 15, far_len, far_code);
    for (unsigned i = 0; i < 286; ++i) ++small[lit_len[i]];
    for (unsigned i = 0; i < 30; ++i) ++small[far_len[i]];
    sa_codes(small, 19, 7, small_len, small_code);
    sa_bits(b, (unsigned)last | 2 << 1, 3);
    sa_bits(b, 286 - 257, 5);
    sa_bits(b, 30 - 1, 5);
    sa_bits(b, 19 - 4, 4);
    for (unsigned i = 0; i < 19; ++i) sa_bits(b, small_len[order[i]], 3);
    for (unsigned i = 0; i < 286; ++i) sa_bits(b, small_code[lit_len[i]], small_len[lit_len[i]]);
    for (unsigned i = 0; i < 30; ++i) sa_bits(b, small_code[far_len[i]], small_len[far_len[i]]);
    for (unsigned i = 0; i < tokens; ++i) {
        const uint32_t t = z->token[i];
        if (!(t >> 31)) { sa_bits(b, lit_code[t], lit_len[t]); continue; }
        const unsigned length = t >> 16 & 511, d = (t & 0xffff) + 1, l = z->length_code[length], f = sa_far(z, d - 1);
        sa_bits(b, lit_code[257 + l], lit_len[257 + l]);
        if (sa_length_more[l]) sa_bits(b, length - sa_length_base[l], sa_length_more[l]);
        sa_bits(b, far_code[f], far_len[f]);
        if (f > 3) sa_bits(b, d - sa_far_base[f], f / 2 - 1);
    }
    sa_bits(b, lit_code[256], lit_len[256]);
}
static unsigned sa_alike(const uint8_t *a, const uint8_t *b, unsigned most) {
    unsigned n = 0;
    for (; n + 8 <= most; n += 8) {
        uint64_t x, y;
        memcpy(&x, a + n, 8); memcpy(&y, b + n, 8);
        if (x != y) return n + (unsigned)__builtin_ctzll(x ^ y) / 8;
    }
    while (n < most && a[n] == b[n]) ++n;
    return n;
}
static size_t sa_deflate(const uint8_t *in, size_t n, uint8_t *out, size_t room) {
    SaPacker *z = malloc(sizeof *z);
    SaBits b = {out, 0, room, 0, 0, 0};
    unsigned tokens = 0;
    if (!z) return 0;
    for (unsigned i = 0; i < 29; ++i) for (unsigned l = sa_length_base[i]; l < 259; ++l) z->length_code[l] = (uint8_t)i;
    for (unsigned i = 0; i < 30; ++i) {
        for (unsigned d = sa_far_base[i] - 1u; d < 256; ++d) z->far_code[d] = (uint8_t)i;
        for (unsigned d = (sa_far_base[i] - 1u + 127) >> 7; d < 256; ++d) z->far_code[256 + d] = (uint8_t)i;
    }
    memset(z->head, 0xff, sizeof z->head);
#define SA_SLOT(p) ((rf_u32(p) * 2654435761u) >> 17)
    for (size_t at = 0; at < n;) {
        unsigned best = 0, back = 0;
        if (n - at >= 8) {
            const unsigned slot = SA_SLOT(in + at), most = (unsigned)min(n - at, (size_t)258);
            int64_t old = z->head[slot];
            for (int tries = SA_TRIES; tries && old >= 0 && (int64_t)at - old <= SA_WINDOW; --tries) {
                if (!best || in[old + best] == in[at + best]) {
                    const unsigned l = sa_alike(in + old, in + at, most);
                    if (l > best) { best = l; back = (unsigned)((int64_t)at - old); if (l == most) break; }
                }
                const int64_t older = z->before[old & (SA_WINDOW - 1)];
                if (older >= old) break;
                old = older;
            }
            z->before[at & (SA_WINDOW - 1)] = z->head[slot];
            z->head[slot] = (int32_t)at;
        }
        if (best < 4) { z->token[tokens++] = in[at++]; }
        else {
            z->token[tokens++] = 1u << 31 | best << 16 | (back - 1);
            const size_t end = at + best;
            for (++at; at < end; ++at) if (best <= 32 && n - at >= 8) {
                const unsigned slot = SA_SLOT(in + at);
                z->before[at & (SA_WINDOW - 1)] = z->head[slot];
                z->head[slot] = (int32_t)at;
            }
        }
        if (tokens == SA_TOKENS && at < n) { sa_block(z, &b, tokens, 0); tokens = 0; }
    }
    sa_block(z, &b, tokens, 1);
    sa_bits(&b, 0, 7);
    free(z);
    return b.full ? 0 : b.at;
}

/* ---- packing ---- */
static size_t sa_lz4_length(uint8_t *out, size_t o, size_t n) {
    for (; n >= 255; n -= 255) out[o++] = 255;
    out[o++] = (uint8_t)n;
    return o;
}
static size_t sa_lz4(const uint8_t *in, size_t n, uint8_t *out) {                   /* room: n + n / 255 + 16 */
    int32_t *last = malloc(65536 * sizeof *last);
    size_t o = 0, from = 0;
    if (!last) return 0;
    memset(last, 0xff, 65536 * sizeof *last);
    for (size_t at = 0; at + 12 < n;) {
        const unsigned slot = (rf_u32(in + at) * 2654435761u) >> 16;
        const int64_t old = last[slot];
        last[slot] = (int32_t)at;
        if (old < 0 || (int64_t)at - old > 65535 || rf_u32(in + old) != rf_u32(in + at)) { ++at; continue; }
        size_t run = 4;
        while (at + run < n - 5 && in[(size_t)old + run] == in[at + run]) ++run;
        const size_t plain = at - from;
        out[o++] = (uint8_t)(min(plain, (size_t)15) << 4 | min(run - 4, (size_t)15));
        if (plain >= 15) o = sa_lz4_length(out, o, plain - 15);
        memcpy(out + o, in + from, plain);
        o += plain;
        sa_put16(out + o, (unsigned)((int64_t)at - old));
        o += 2;
        if (run - 4 >= 15) o = sa_lz4_length(out, o, run - 19);
        at += run;
        from = at;
    }
    const size_t plain = n - from;
    out[o++] = (uint8_t)(min(plain, (size_t)15) << 4);
    if (plain >= 15) o = sa_lz4_length(out, o, plain - 15);
    memcpy(out + o, in + from, plain);
    free(last);
    return o + plain;
}
/* The stored file, or NULL if there is no memory for it. The caller frees it. */
static uint8_t *sa_pack(int kind, const char *member, const uint8_t *in, size_t n, size_t *size) {
    const size_t name = strlen(member), room = n + n / 2 + 4096 + 2 * name;
    uint8_t *out = malloc(room);
    if (!out) return NULL;
    if (kind == SA_RAW) { memcpy(out, in, n); *size = n; return out; }
    if (kind == SA_MLZ0) {
        memcpy(out, "MLZ0", 4);
        sa_put32(out + 4, (uint32_t)n);
        const size_t packed = sa_lz4(in, n, out + 8);
        if (!packed) { free(out); return NULL; }
        *size = 8 + packed;
        return out;
    }
    const size_t start = 30 + name, packed = sa_deflate(in, n, out + start, room - start - 46 - name - 22);
    if (!packed) { free(out); return NULL; }
    uint8_t *dir = out + start + packed, *end = dir + 46 + name;
    memset(out, 0, 30); memset(dir, 0, 46); memset(end, 0, 22);
    sa_put32(out, 0x04034b50);
    sa_put16(out + 4, 20);
    sa_put16(out + 8, 8);
    sa_put16(out + 12, (2022 - 1980) << 9 | 11 << 5 | 11);
    sa_put32(out + 14, sa_crc(in, n));
    sa_put32(out + 18, (uint32_t)packed);
    sa_put32(out + 22, (uint32_t)n);
    sa_put16(out + 26, (unsigned)name);
    memcpy(out + 30, member, name);
    sa_put32(dir, 0x02014b50);
    sa_put16(dir + 4, 20);
    memcpy(dir + 6, out + 4, 26);                               /* the same from "version needed" to the length of the name */
    memcpy(dir + 46, member, name);
    sa_put32(end, 0x06054b50);
    sa_put16(end + 8, 1);
    sa_put16(end + 10, 1);
    sa_put32(end + 12, (uint32_t)(46 + name));
    sa_put32(end + 16, (uint32_t)(start + packed));
    *size = (size_t)(end + 22 - out);
    sa_scramble(out, *size);
    return out;
}
#endif
