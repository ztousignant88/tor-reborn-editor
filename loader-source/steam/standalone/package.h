/* standalone-project.dat: what it needs from the player's game, and how to make its files from that.
 * The format is described in the editor's package.py. Nothing in here trusts the file: every number is checked. */
#ifndef STANDALONE_PACKAGE_H
#define STANDALONE_PACKAGE_H
#include "store.h"
#include "pictures.h"
#include <bcrypt.h>
#include <stdio.h>
#include <wchar.h>

enum { SA_NAME = 160, SA_FORMAT = 1, SA_MOST = 1 << 29 };
enum { SA_IN_DATA, SA_BESIDE, SA_EDITOR_ONLY, SA_HELPER };        /* a helper is never saved: pictures for the files after it */
/* What went wrong. */
enum { SA_FINE, SA_NO_MEMORY, SA_DAMAGED, SA_NEWER, SA_CHANGED, SA_LIST, SA_FULL, SA_UNWRITTEN, SA_VERSION };

/* ---- checksums by Windows ---- */
static int sa_hash(const wchar_t *kind, const uint8_t *data, size_t n, uint8_t *out, unsigned size) {
    BCRYPT_ALG_HANDLE a = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    int ok = BCryptOpenAlgorithmProvider(&a, kind, NULL, 0) >= 0 && BCryptCreateHash(a, &h, NULL, 0, NULL, 0, 0) >= 0;
    for (size_t at = 0; ok && at < n;) {
        const ULONG part = (ULONG)min(n - at, (size_t)1 << 30);
        ok = BCryptHashData(h, (PUCHAR)(uintptr_t)(data + at), part, 0) >= 0;
        at += part;
    }
    ok = ok && BCryptFinishHash(h, out, size, 0) >= 0;
    if (h) BCryptDestroyHash(h);
    if (a) BCryptCloseAlgorithmProvider(a, 0);
    return ok;
}
static int sa_sha1(const uint8_t *data, size_t n, uint8_t out[20]) { return sa_hash(BCRYPT_SHA1_ALGORITHM, data, n, out, 20); }
/* The packages name a content by the first twelve bytes. */
static int sa_same(const uint8_t *data, size_t n, const uint8_t check[12]) {
    uint8_t sum[20];
    return sa_sha1(data, n, sum) && !memcmp(sum, check, 12);
}

/* ---- numbers and texts ---- */
typedef struct { const uint8_t *p, *end; int bad; } SaRead;
static uint64_t sa_number(SaRead *r) {
    uint64_t v = 0;
    for (unsigned shift = 0; shift < 56; shift += 7) {
        if (r->p >= r->end) break;
        const uint8_t b = *r->p++;
        v |= (uint64_t)(b & 127) << shift;
        if (b < 128) return v;
    }
    r->bad = 1;
    return 0;
}
static size_t sa_count(SaRead *r) {                             /* a size: never more than half a gigabyte */
    const uint64_t v = sa_number(r);
    if (v > SA_MOST) { r->bad = 1; return 0; }
    return (size_t)v;
}
static const uint8_t *sa_raw(SaRead *r, size_t n) {
    static const uint8_t none[20];
    if (r->bad || n > (size_t)(r->end - r->p)) { r->bad = 1; return none; }
    r->p += n;
    return r->p - n;
}
static void sa_text(SaRead *r, char out[SA_NAME]) {
    const size_t n = sa_count(r);
    out[0] = 0;
    if (r->bad || n >= SA_NAME) { r->bad = 1; return; }
    memcpy(out, sa_raw(r, r->bad ? 0 : n), r->bad ? 0 : n);
    out[r->bad ? 0 : n] = 0;
    if (strlen(out) != n) r->bad = 1;
}

/* ---- the package ---- */
typedef struct {                                                /* one original file of the game */
    char name[SA_NAME];
    uint8_t check[12], *content;
    size_t size;
    int last;                                                   /* the last file that takes something from it, -1: none */
} SaNeed;
typedef struct {
    char name[SA_NAME], member[SA_NAME];
    uint8_t where, kind, check[12];
    size_t size, steps, own;
    const uint8_t *packed;                                      /* its steps and own bytes, in the package */
    size_t packed_size;
    uint8_t *body, *content;
    int last;
    int same;                                                   /* an earlier file with the same content, kept only once; or -1 */
    volatile LONG holds;
    int listed;                                                 /* its place in the game's file list: directory << 16 | number, or -1 */
    size_t stored;                                              /* as it lies in the folder */
    uint32_t crc;
} SaFile;
typedef struct { unsigned directory, id; char name[SA_NAME]; } SaNews;
typedef struct {
    uint8_t *data;
    size_t size;
    wchar_t title[80], version[40];
    SaNeed *need;
    SaFile *file;
    SaNews *news;
    int needs, files, all_files, helpers, news_count;           /* files: without those only the editor wants, but with the helpers */
    volatile LONG error;                                        /* SA_* */
    volatile LONG error_code;                                   /* from Windows */
} SaPackage;

static int sa_fail(SaPackage *p, int error) {
    InterlockedCompareExchange(&p->error, error, SA_FINE);      /* the first one counts */
    return 0;
}
static uint8_t *sa_unzip(const uint8_t *in, size_t n, size_t size) {                 /* zlib */
    uint8_t *out = n >= 6 && (in[0] & 15) == 8 && !((in[0] << 8 | in[1]) % 31) && !(in[1] & 32) ? malloc(size + 1) : NULL;
    if (out && !rf_inflate(in + 2, n - 6, out, size, 0)) { free(out); out = NULL; }
    return out;
}
static int sa_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
static int sa_ending(const char *name, size_t n, const char *const *ending) {
    for (; *ending; ++ending) {
        const size_t e = strlen(*ending);
        if (n > e && !memcmp(name + n - e, *ending, e)) return 1;
    }
    return 0;
}
/* A package from the internet may only bring data files, and only for the mod's own folder. The same rule as package.allowed. */
static int sa_allowed(unsigned where, const char *name) {
    static const char *const data[] = {".dat", ".efz", ".bin", NULL}, *const beside[] = {".bin", ".ini", ".flag", ".pak", ".json", NULL};
    const char *at = name;
    if (strstr(name, "..")) return 0;
    if (where == SA_HELPER) return !*name;
    if (where == SA_BESIDE) {
        if (!strncmp(at, "RougesReborn/", 13)) at += 13;
        const size_t n = strlen(at);
        if (*at == '_' || !sa_letter(*at) || !sa_ending(at, n, beside)) return 0;
        for (size_t i = 0; i < n; ++i) if (!sa_letter(at[i]) && at[i] != '-' && at[i] != '.') return 0;
        return 1;
    }
    if (where != SA_IN_DATA && where != SA_EDITOR_ONLY) return 0;
    for (const char *start = at;; ++at) {
        if (*at && *at != '/') {
            if (at == start ? !sa_letter(*at) : !sa_letter(*at) && !strchr(" .()&'+-", *at)) return 0;
            continue;
        }
        if (at == start) return 0;
        if (!*at) return sa_ending(start, (size_t)(at - start), data);
        start = at + 1;
    }
}
static const uint8_t *sa_line(const uint8_t *text, size_t n, const char *key, size_t *length) {
    const size_t k = strlen(key);
    for (const uint8_t *p = text, *end = text + n; p < end;) {
        const uint8_t *stop = memchr(p, '\n', (size_t)(end - p));
        if (!stop) stop = end;
        if ((size_t)(stop - p) > k && !memcmp(p, key, k) && p[k] == '=') { *length = (size_t)(stop - p) - k - 1; return p + k + 1; }
        p = stop + 1;
    }
    return NULL;
}
static void sa_wide(const uint8_t *text, size_t n, const char *key, wchar_t *out, int room) {
    size_t length = 0;
    const uint8_t *p = sa_line(text, n, key, &length);
    int got = p && length ? MultiByteToWideChar(CP_UTF8, 0, (const char *)p, (int)min(length, (size_t)room - 1), out, room - 1) : 0;
    out[got] = 0;
}
/* The number of an original (even) or an earlier file (odd) if this step names one, otherwise -1. */
static int64_t sa_source(uint64_t step) { return (step & 15) == 3 ? (int64_t)(step >> 4) : -1; }

/* One step of a helper: what to do and its numbers. sources: which of them name an original or an earlier file (bits). */
typedef struct { unsigned what, count, sources; uint64_t n[9]; } SaDraw;
static int sa_next_drawing(SaRead *r, SaDraw *d) {
    static const uint8_t counts[] = {0, 4, 9, 2, 5, 0, 0, 0, 1, 0, 1}, sources[] = {0, 1, 1 | 1 << 5 | 1 << 7, 0, 1 | 1 << 2, 0, 0, 0, 0, 0, 0};
    const uint64_t what = sa_number(r);
    if (r->bad || what < SP_TEXTURE || what > SP_BLOCKS) { r->bad = 1; return 0; }
    d->what = (unsigned)what;
    d->count = counts[what];
    d->sources = sources[what];
    for (unsigned i = 0; i < d->count; ++i) d->n[i] = sa_count(r);
    return !r->bad;
}

/* Reads everything but the contents. data belongs to the package from here on. */
static int sa_open(SaPackage *p, uint8_t *data, size_t size) {
    SaRead r = {0};
    uint8_t *part[4] = {0};                                     /* INFO, GAME, FILE, NEWS */
    size_t length[4] = {0};
    static const char tags[4][5] = {"INFO", "GAME", "FILE", "NEWS"};
    int bodies = 0, ok = 0;
    p->data = data;
    p->size = size;
    if (size < 16 || memcmp(data, "TORSTAND", 8)) return sa_fail(p, SA_DAMAGED);
    if (rf_u32(data + 8) > SA_FORMAT) return sa_fail(p, SA_NEWER);
    if (rf_u32(data + 8) != SA_FORMAT || sa_crc(data + 16, size - 16) != rf_u32(data + 12)) return sa_fail(p, SA_DAMAGED);
    for (int again = 0; again < 2; ++again) {                   /* the bodies come last, but do not rely on it */
        int body = 0;
        for (size_t at = 16; at < size;) {
            if (size - at < 12) goto damaged;
            const size_t small = rf_u32(data + at + 4), whole = rf_u32(data + at + 8);
            if (small > size - at - 12 || whole > SA_MOST) goto damaged;
            const uint8_t *in = data + at + 12;
            if (!memcmp(data + at, "BODY", 4)) {
                if (again) {
                    if (body >= p->all_files) goto damaged;
                    SaFile *f = &p->file[body];
                    f->packed = in;
                    f->packed_size = small;
                    if (whole != f->steps + f->own) goto damaged;
                }
                ++body;
            } else if (!again) {
                for (int i = 0; i < 4; ++i) if (!memcmp(data + at, tags[i], 4)) {
                    if (part[i] || !(part[i] = sa_unzip(in, small, whole))) goto damaged;
                    length[i] = whole;
                }
            }
            at += 12 + small;
        }
        if (again) break;
        bodies = body;
        if (!part[0] || !part[1] || !part[2] || !part[3]) goto damaged;
        sa_wide(part[0], length[0], "name", p->title, sizeof p->title / sizeof *p->title);
        sa_wide(part[0], length[0], "version", p->version, sizeof p->version / sizeof *p->version);

        r = (SaRead){part[1], part[1] + length[1], 0};
        size_t count = sa_count(&r);
        if (r.bad || count > 65535 || !(p->need = calloc(count + 1, sizeof *p->need))) goto damaged;
        for (p->needs = (int)count, count = 0; count < (size_t)p->needs; ++count) {
            SaNeed *n = &p->need[count];
            sa_text(&r, n->name);
            memcpy(n->check, sa_raw(&r, 12), 12);
            n->size = sa_count(&r);
            n->last = -1;
            if (r.bad || !sa_allowed(SA_IN_DATA, n->name)) goto damaged;
        }
        r = (SaRead){part[2], part[2] + length[2], 0};
        count = sa_count(&r);
        if (r.bad || count > 65535 || count != (size_t)bodies || !(p->file = calloc(count + 1, sizeof *p->file))) goto damaged;
        for (p->all_files = (int)count, count = 0; count < (size_t)p->all_files; ++count) {
            SaFile *f = &p->file[count];
            const uint64_t where = sa_number(&r);
            sa_text(&r, f->name);
            const uint64_t kind = sa_number(&r);
            sa_text(&r, f->member);
            f->size = sa_count(&r);
            memcpy(f->check, sa_raw(&r, 12), 12);
            f->steps = sa_count(&r);
            f->own = sa_count(&r);
            f->last = f->same = f->listed = -1;
            if (r.bad || where > SA_HELPER || kind >= SA_KINDS || !sa_allowed((unsigned)where, f->name)) goto damaged;
            f->where = (uint8_t)where;
            p->helpers += where == SA_HELPER;
            f->kind = (uint8_t)kind;
            if (where != SA_EDITOR_ONLY) {
                if (p->files != (int)count) goto damaged;       /* those for the editor come last */
                p->files = (int)count + 1;
            }
        }
        r = (SaRead){part[3], part[3] + length[3], 0};
        if (!(p->news = calloc(length[3] / 3 + 1, sizeof *p->news))) goto damaged;
        while (r.p < r.end) {
            SaNews *n = &p->news[p->news_count++];
            const uint64_t directory = sa_number(&r), id = sa_number(&r);
            sa_text(&r, n->name);
            if (r.bad || directory > 65535 || id > 65535 || !sa_allowed(SA_IN_DATA, n->name)) goto damaged;
            n->directory = (unsigned)directory;
            n->id = (unsigned)id;
        }
    }
    ok = 1;
    /* Files of the same content are made and kept once. Who takes something from whom, and who is the last to do so? */
    for (int i = 0; ok && i < p->files; ++i) {
        SaFile *f = &p->file[i];
        for (int j = 0; j < i && f->where == SA_IN_DATA && f->same < 0; ++j) {
            const SaFile *e = &p->file[j];
            if (e->same < 0 && e->where == SA_IN_DATA && e->size == f->size && e->kind == f->kind && !memcmp(e->check, f->check, 12) && !strcmp(e->member, f->member))
                f->same = j;
        }
        if (f->same >= 0) continue;
        if (!(f->body = sa_unzip(f->packed, f->packed_size, f->steps + f->own))) { ok = 0; break; }
        r = (SaRead){f->body, f->body + f->steps, 0};
        while (r.p < r.end && ok) {
            SaDraw d = {0};
            if (f->where == SA_HELPER) {
                if (sa_next_drawing(&r, &d) && d.what == SP_PAINT) for (uint64_t k = 2 * d.n[0]; k-- && !r.bad;) sa_number(&r);
            } else {
                const int64_t from = sa_source(sa_number(&r));
                if (from >= 0) { d.sources = 1; d.n[0] = (uint64_t)from; }
            }
            if (r.bad) ok = 0;
            for (unsigned k = 0; ok && d.sources >> k; ++k) if (d.sources >> k & 1) {
                const uint64_t which = d.n[k] >> 1;
                if (!(d.n[k] & 1)) { if (which < (uint64_t)p->needs) p->need[which].last = i; else ok = 0; }
                else if (which < (uint64_t)i) p->file[p->file[which].same >= 0 ? p->file[which].same : (int)which].last = i;
                else if (which > (uint64_t)i || f->where == SA_HELPER) ok = 0;
            }
        }
    }
    if (0) damaged: ok = 0;
    for (int i = 0; i < 4; ++i) free(part[i]);
    return ok ? 1 : sa_fail(p, SA_DAMAGED);
}
static void sa_close(SaPackage *p) {
    for (int i = 0; p->need && i < p->needs; ++i) free(p->need[i].content);
    for (int i = 0; p->file && i < p->all_files; ++i) { free(p->file[i].body); free(p->file[i].content); }
    free(p->need); free(p->file); free(p->news); free(p->data);
    p->need = NULL; p->file = NULL; p->news = NULL; p->data = NULL;
    p->needs = p->files = p->all_files = p->news_count = 0;
}

/* ---- making one file ---- */
typedef uint8_t *(*SaReader)(const char *name, size_t *size);   /* an original file as stored, or NULL */

static void sa_let_go(SaFile *f) {
    if (!InterlockedDecrement(&f->holds)) { free(f->content); f->content = NULL; }
}
/* An original (even) or an earlier file (odd). */
static int sa_from(SaPackage *p, int index, uint64_t number, SaReader reader, const uint8_t **data, size_t *size) {
    const uint64_t which = number >> 1;
    if (!(number & 1)) {
        if (which >= (uint64_t)p->needs) return sa_fail(p, SA_DAMAGED);
        SaNeed *q = &p->need[which];
        if (!q->content) {
            size_t stored = 0;
            uint8_t *file = reader(q->name, &stored);
            if (!file || !(q->content = sa_unpack(file, stored, q->size))) return sa_fail(p, SA_CHANGED);
        }
        *data = q->content;
        *size = q->size;
    } else {
        if (which >= (uint64_t)index) return sa_fail(p, SA_DAMAGED);
        const SaFile *e = &p->file[which];
        if (e->same >= 0) e = &p->file[e->same];
        if (!e->content) return sa_fail(p, SA_DAMAGED);
        *data = e->content;
        *size = e->size;
    }
    return 1;
}
/* The content of a helper: its pictures one after the other. */
static int sa_draw_all(SaPackage *p, int index, SaReader reader, uint8_t *out) {
    const SaFile *f = &p->file[index];
    SaRead r = {f->body, f->body + f->steps, 0}, own = {f->body + f->steps, f->body + f->steps + f->own, 0};
    SpTable t = {0};
    SaDraw d;
    size_t at = 0;
    while (r.p < r.end && !own.bad) {
        const uint8_t *source[9] = {0};
        size_t size[9] = {0};
        int fine = 1;                                           /* 0: no memory */
        if (!sa_next_drawing(&r, &d)) goto damaged;
        const uint64_t *n = d.n;
        const size_t dots = t.width * t.height;
        for (unsigned k = 0; k < d.count; ++k) if (d.sources >> k & 1) {
            if (!sa_from(p, index, n[k], reader, &source[k], &size[k])) { sp_clean(&t); return 0; }
            if (n[k + 1] > size[k]) goto damaged;
            source[k] += n[k + 1];                              /* a place in it follows, always */
            size[k] -= n[k + 1];
        }
        switch (d.what) {
        case SP_TEXTURE:
            if (!n[2] || !n[3] || n[2] > SP_MOST || n[3] > SP_MOST || (n[2] | n[3]) & 3 || size[0] < n[2] * n[3]) goto damaged;
            fine = sp_texture(&t, source[0], n[2], n[3]);
            break;
        case SP_POSE:
            if (!n[2] || !n[3] || n[2] > 65535 || n[3] > 65535 || (n[4] != 4 && n[4] != 8) || size[0] < (n[2] * n[3] * n[4] + 7) / 8 || size[5] < 6 ||
                size[5] < 6 + 12u * source[5][1] || size[7] < 1024) goto damaged;
            fine = sp_pose(&t, source[0], n[2], n[3], (unsigned)n[4], source[5], source[7]);
            if (fine < 0) goto damaged;
            break;
        case SP_PICK: {
            if (!n[0] || !n[1] || n[0] > SP_MOST || n[1] > SP_MOST || !dots) goto damaged;
            const uint8_t *columns = sa_raw(&own, 2 * n[0]), *rows = sa_raw(&own, 2 * n[1]);
            if (own.bad) goto damaged;
            fine = sp_pick(&t, n[0], n[1], columns, rows);
            break;
        }
        case SP_COLOURS: {
            if (!n[4] || n[4] > 256 || size[0] < 1024 || size[2] < 1024) goto damaged;
            const uint8_t *which = sa_raw(&own, n[4]);
            if (own.bad) goto damaged;
            sp_colours(&t, source[0], source[2], which, n[4]);
            break;
        }
        case SP_WARM:
            sp_warm(&t);
            break;
        case SP_OVER:
        case SP_UNDER: {
            const uint8_t *layer = sa_raw(&own, 4 * dots);
            if (own.bad) goto damaged;
            sp_over(&t, layer, d.what == SP_OVER);
            break;
        }
        case SP_PAINT:
            for (uint64_t i = 0, to = 0; i < n[0]; ++i) {
                to += sa_count(&r);
                const size_t many = sa_count(&r);
                if (r.bad || to > dots || many > dots - to) goto damaged;
                const uint8_t *paint = sa_raw(&own, 4 * many);
                if (own.bad) goto damaged;
                if (many) memcpy(t.dots + to, paint, 4 * many);
                to += many;
            }
            break;
        case SP_DOTS:
            if (f->size - at < 4 * dots) goto damaged;
            if (dots) memcpy(out + at, t.dots, 4 * dots);
            at += 4 * dots;
            break;
        default:
            if (!dots || (t.width | t.height) & 3 || n[0] > 2 || f->size - at < dots) goto damaged;
            if (n[0] == 1 && (t.stock_width != t.width || t.stock_height != t.height)) goto damaged;
            sp_blocks(&t, (unsigned)n[0], out + at);
            at += dots;
        }
        if (!fine) { sp_clean(&t); return sa_fail(p, SA_NO_MEMORY); }
    }
    sp_clean(&t);
    return at == f->size && own.p == own.end && !own.bad ? 1 : sa_fail(p, SA_DAMAGED);
damaged:
    sp_clean(&t);
    return sa_fail(p, SA_DAMAGED);
}
/* Its content, from the steps: own bytes, copies out of originals and earlier files, copies with changed colours.
 * Sources that nobody needs any more are let go. The content is not compared with its checksum here. */
static int sa_make(SaPackage *p, int index, SaReader reader) {
    SaFile *f = &p->file[index];
    uint8_t *out = malloc(f->size + 1);
    const uint8_t *own = f->body + f->steps, *old = NULL, *table = NULL;
    size_t at = 0, taken = 0, old_size = 0;
    int64_t near_ = 0;
    int itself = 0;
    SaRead r = {f->body, f->body + f->steps, 0};
    if (!out) return sa_fail(p, SA_NO_MEMORY);
    if (f->where == SA_HELPER) {
        if (!sa_draw_all(p, index, reader, out)) { free(out); return 0; }
        at = f->size;
        taken = f->own;
        r.p = r.end;
    }
    while (r.p < r.end) {
        const uint64_t step = sa_number(&r), n = step >> 2;
        if (r.bad) goto damaged;
        switch (step & 3) {
        case 0:                                                 /* own bytes; the place in the source moves along */
            if (n > f->own - taken || n > f->size - at) goto damaged;
            memcpy(out + at, own + taken, n);
            at += n; taken += n; near_ += (int64_t)n;
            break;
        case 1:                                                 /* a copy */
            if (near_ < 0 || n > f->size - at) goto damaged;
            if (itself) {
                if ((uint64_t)near_ >= at) goto damaged;
                for (const uint8_t *from = out + near_, *end = from + n; from < end; ++from, ++at) out[at] = table ? table[*from] : *from;
            } else {
                if ((uint64_t)near_ > old_size || n > old_size - (uint64_t)near_) goto damaged;
                const uint8_t *from = old + near_;
                if (!table) memcpy(out + at, from, n);
                else for (size_t i = 0; i < n; ++i) out[at + i] = table[from[i]];
                at += n;
            }
            near_ += (int64_t)n;
            break;
        case 2:                                                 /* another place in the source */
            if (n > 1ull << 40) goto damaged;
            near_ += n & 1 ? -(int64_t)((n + 1) >> 1) : (int64_t)(n >> 1);
            if (near_ > 1ll << 40 || near_ < -(1ll << 40)) goto damaged;
            break;
        default:
            if (!(n & 3)) {                                     /* another source */
                near_ = 0;
                itself = n >> 2 == (uint64_t)index * 2 + 1;
                if (!itself && !sa_from(p, index, n >> 2, reader, &old, &old_size)) { free(out); return 0; }
            } else if (n == 1) {
                table = NULL;
            } else if (n == 5) {                                /* this colour becomes that colour */
                if (f->own - taken < 256) goto damaged;
                table = own + taken;
                taken += 256;
            } else goto damaged;
        }
    }
    if (at != f->size || taken != f->own) goto damaged;
    f->content = out;
    f->holds = f->last > index ? 2 : 1;                         /* one for packing it, one for those who take from it */
    free(f->body);
    f->body = NULL;
    for (int i = 0; i < p->needs; ++i) if (p->need[i].last == index) { free(p->need[i].content); p->need[i].content = NULL; }
    for (int i = 0; i < index; ++i) if (p->file[i].last == index) sa_let_go(&p->file[i]);
    return 1;
damaged:
    free(out);
    return sa_fail(p, SA_DAMAGED);
}
#endif
