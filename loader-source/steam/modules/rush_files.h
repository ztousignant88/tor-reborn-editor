/* Reads one of the game's own Data files, the way the game stores them: a
 * scrambled ZIP that holds a single packed file. Read only. */
#ifndef RUSH_FILES_H
#define RUSH_FILES_H
#include "rush_frame.h"
#include <stdlib.h>
#include <string.h>

static uint32_t rf_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t rf_u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }

static void rf_mask(uint8_t *p, size_t n, const uint8_t *key, unsigned words, unsigned seed) {
    const size_t whole = n & ~(size_t)3, size = words * 4u;
    size_t k = seed % words * 4u;
    for (size_t i = 0; i < whole; ++i) { p[i] ^= key[k]; if (++k == size) k = 0; }
}
static void rf_unscramble(uint8_t *p, size_t n) {
    static const uint8_t a[60] = {
        0xb0, 0xbc, 0x6d, 0x19, 0xe5, 0x14, 0xb6, 0xea, 0xf4, 0xcb, 0x16, 0xb1, 0x7d, 0xe5, 0x7f, 0xb5, 0x0b, 0x7c, 0x5e, 0xc4,
        0x2d, 0x4f, 0x31, 0x99, 0x67, 0x98, 0x19, 0xe8, 0x28, 0x58, 0xde, 0xc9, 0xc1, 0x9b, 0xc9, 0x83, 0x34, 0xc4, 0x64, 0x85,
        0x36, 0xfa, 0x0e, 0xde, 0xfb, 0xe7, 0x68, 0x99, 0x71, 0x32, 0x34, 0x36, 0xe5, 0x01, 0x7d, 0x63, 0x5c, 0x81, 0x77, 0x7c};
    static const uint8_t b[68] = {
        0xc6, 0x53, 0x98, 0xed, 0xd0, 0xaa, 0xe0, 0x1b, 0x43, 0x31, 0x16, 0x32, 0xce, 0x0d, 0x52, 0x57, 0x7b, 0x72, 0x0f, 0xfb,
        0xb7, 0xa9, 0xc6, 0xf1, 0xf1, 0x72, 0x2c, 0x89, 0x5f, 0xb2, 0x1b, 0xfa, 0xa8, 0xdb, 0xe3, 0xe2, 0x41, 0xb5, 0xbe, 0xc9,
        0x5d, 0xae, 0xc6, 0x21, 0xe4, 0xd2, 0x88, 0x74, 0x97, 0x26, 0x4f, 0x87, 0x7a, 0xf0, 0x69, 0x7a, 0xb7, 0x7e, 0x15, 0x09,
        0xba, 0x55, 0xad, 0xca, 0xb1, 0x60, 0x34, 0x76};
    const uint8_t first = p[0];
    for (size_t i = 0; i + 1 < n; ++i) p[i] = (uint8_t)(p[i] << 3 | p[i + 1] >> 5);
    p[n - 1] = (uint8_t)(p[n - 1] << 3 | first >> 5);
    rf_mask(p, n, a, 15, 8);
    rf_mask(p + 16, n - 16, b, 17, p[15] & 0x7f);
}

/* ---- deflate ---- */
typedef struct { const uint8_t *p, *end; uint64_t bits; unsigned n; int bad; } RfBits;
static void rf_fill(RfBits *b) { while (b->n <= 56 && b->p < b->end) { b->bits |= (uint64_t)*b->p++ << b->n; b->n += 8; } }
static unsigned rf_take(RfBits *b, unsigned n) {
    if (b->n < n) { b->bad = 1; return 0; }
    const unsigned v = (unsigned)(b->bits & ((1ull << n) - 1));
    b->bits >>= n; b->n -= n;
    return v;
}
/* Every 15-bit pattern answers with symbol << 4 | length. */
static int rf_table(const uint8_t *len, unsigned n, uint16_t *t) {
    unsigned count[16] = {0}, next[16] = {0}, code = 0;
    for (unsigned i = 0; i < n; ++i) ++count[len[i]];
    count[0] = 0;
    for (unsigned k = 1; k < 16; ++k) { code = (code + count[k - 1]) << 1; next[k] = code; if (code + count[k] > 1u << k) return 0; }
    memset(t, 0, 32768 * sizeof *t);
    for (unsigned i = 0; i < n; ++i) {
        const unsigned l = len[i];
        if (!l) continue;
        unsigned c = next[l]++, r = 0;
        for (unsigned k = 0; k < l; ++k) { r = r << 1 | (c & 1); c >>= 1; }
        for (; r < 32768; r += 1u << l) t[r] = (uint16_t)(i << 4 | l);
    }
    return 1;
}
static unsigned rf_symbol(RfBits *b, const uint16_t *t) {
    const unsigned e = t[b->bits & 32767];
    if (!(e & 15) || (e & 15) > b->n) { b->bad = 1; return 0; }
    b->bits >>= e & 15; b->n -= e & 15;
    return e >> 4;
}
/* part: only the first SIZE bytes are wanted, it ends when they are there. */
static int rf_inflate(const uint8_t *in, size_t n, uint8_t *out, size_t size, int part) {
    static const uint16_t base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t more[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t far_base[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    RfBits b = {in, in + n, 0, 0, 0};
    uint16_t *lit = malloc(65536 * sizeof *lit), *dist = lit + 32768;
    size_t at = 0;
    int last = 0;
    if (!lit) return 0;
    while (!last && !b.bad) {
        rf_fill(&b);
        last = (int)rf_take(&b, 1);
        const unsigned kind = rf_take(&b, 2);
        if (!kind) {
            rf_take(&b, b.n & 7);
            rf_fill(&b);
            unsigned len = rf_take(&b, 16);
            const unsigned check = rf_take(&b, 16);
            if (b.bad || (len ^ check) != 0xffff || (len > size - at && !part)) break;
            len = (unsigned)min((size_t)len, size - at);
            unsigned left = len;
            for (; left && b.n; --left) out[at++] = (uint8_t)rf_take(&b, 8);
            if (left > (size_t)(b.end - b.p)) { b.bad = 1; break; }
            memcpy(out + at, b.p, left);
            b.p += left; at += left;
            continue;
        }
        uint8_t len[320] = {0};
        unsigned nl = 288, nd = 30;
        if (kind == 1) {
            for (unsigned i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            memset(len + 288, 5, 30);
        } else if (kind == 2) {
            uint8_t small[19] = {0};
            nl = rf_take(&b, 5) + 257; nd = rf_take(&b, 5) + 1;
            const unsigned nc = rf_take(&b, 4) + 4;
            for (unsigned i = 0; i < nc; ++i) { rf_fill(&b); small[order[i]] = (uint8_t)rf_take(&b, 3); }
            if (nl > 286 || nd > 30 || !rf_table(small, 19, lit)) { b.bad = 1; break; }
            for (unsigned i = 0; i < nl + nd && !b.bad;) {
                rf_fill(&b);
                const unsigned s = rf_symbol(&b, lit);
                unsigned times = 1, value = s;
                if (s == 16) { value = i ? len[i - 1] : 0; times = 3 + rf_take(&b, 2); }
                else if (s == 17) { value = 0; times = 3 + rf_take(&b, 3); }
                else if (s == 18) { value = 0; times = 11 + rf_take(&b, 7); }
                if (i + times > nl + nd) { b.bad = 1; break; }
                while (times--) len[i++] = (uint8_t)value;
            }
        } else b.bad = 1;
        if (b.bad || !rf_table(len + nl, nd, dist) || !rf_table(len, nl, lit)) { b.bad = 1; break; }
        for (;;) {
            rf_fill(&b);
            const unsigned s = rf_symbol(&b, lit);
            if (b.bad || s == 256) break;
            if (part && at == size) break;
            if (s < 256) { if (at >= size) { b.bad = 1; break; } out[at++] = (uint8_t)s; continue; }
            if (s > 285) { b.bad = 1; break; }
            unsigned run = base[s - 257] + rf_take(&b, more[s - 257]);
            rf_fill(&b);
            const unsigned d = rf_symbol(&b, dist);
            if (b.bad || d > 29) { b.bad = 1; break; }
            const size_t back = far_base[d] + rf_take(&b, d < 2 ? 0 : d / 2 - 1);
            if (part) run = (unsigned)min((size_t)run, size - at);
            if (b.bad || back > at || run > size - at) { b.bad = 1; break; }
            for (unsigned i = 0; i < run; ++i, ++at) out[at] = out[at - back];
        }
        if (part && at == size) break;
    }
    free(lit);
    return !b.bad && (last || part) && at == size;
}

/* "ashg": runs of plain bytes and copies of earlier ones. */
static uint8_t *rf_ashg(const uint8_t *p, size_t n, size_t *size) {
    if (n < 16 || memcmp(p, "ashg", 4)) return NULL;
    const size_t whole = rf_u32(p + 8);
    const unsigned window = p[13] & 31;
    if (!whole || whole > 16u << 20 || window > 15 || (p[12] != 2 && p[12]) || (!p[12] && whole > n - 16)) return NULL;
    uint8_t *out = malloc(whole);
    size_t i = 16, o = 0;
    if (!out) return NULL;
    if (!p[12]) { memcpy(out, p + 16, whole); o = whole; }
    while (o < whole && i < n) {
        const unsigned op = p[i++];
        if (!(op & 128)) {
            if (op > n - i || op > whole - o) break;
            memcpy(out + o, p + i, op);
            i += op; o += op;
            continue;
        }
        if (i >= n) break;
        const unsigned v = (op & 127) << 8 | p[i++], back = 1 + (v & ((1u << window) - 1));
        unsigned run = 3 + (v >> window);
        if (back > o || run > whole - o) break;
        for (; run; --run, ++o) out[o] = out[o - back];
    }
    if (o != whole) { free(out); return NULL; }
    *size = whole;
    return out;
}
/* `path` is below the game's folder. The caller frees the result. most: no more than so many bytes of it, 0 for all. */
static uint8_t *rf_open_to(const wchar_t *path, size_t *size, size_t most) {
    wchar_t full[MAX_PATH * 4];
    if (!rush_home[0] || wcslen(rush_home) + wcslen(path) >= sizeof full / sizeof *full) return NULL;
    wcscpy(full, rush_home);
    wcscat(full, path);
    HANDLE h = CreateFileW(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER length = {0};
    DWORD got = 0;
    uint8_t *file = NULL, *out = NULL;
    if (GetFileSizeEx(h, &length) && length.QuadPart > 128 && length.QuadPart < 64 << 20 && (file = malloc((size_t)length.QuadPart)) &&
        ReadFile(h, file, (DWORD)length.QuadPart, &got, NULL) && got == length.QuadPart) {
        const size_t n = got;
        rf_unscramble(file, n);
        size_t end = n - 22;
        while (end && end + 65557 > n && rf_u32(file + end) != 0x06054b50) --end;
        const size_t dir = rf_u32(file + end) == 0x06054b50 ? rf_u32(file + end + 16) : n;
        if (dir + 46 <= n && rf_u32(file + dir) == 0x02014b50) {
            const unsigned method = rf_u16(file + dir + 10);
            const size_t packed = rf_u32(file + dir + 20), full_ = rf_u32(file + dir + 24), whole = most ? min(full_, most) : full_, local = rf_u32(file + dir + 42);
            if (local + 30 <= n && rf_u32(file + local) == 0x04034b50 && whole && whole < 128u << 20) {
                const size_t at = local + 30 + rf_u16(file + local + 26) + rf_u16(file + local + 28);
                if (at <= n && packed <= n - at && (method == 8 || (!method && packed == full_)) && (out = malloc(whole))) {
                    if (!method) memcpy(out, file + at, whole);
                    else if (!rf_inflate(file + at, packed, out, whole, whole < full_)) { free(out); out = NULL; }
                    *size = whole;
                }
            }
        }
    }
    free(file);
    CloseHandle(h);
    return out;
}
static uint8_t *rf_open(const wchar_t *path, size_t *size) { return rf_open_to(path, size, 0); }
#endif
