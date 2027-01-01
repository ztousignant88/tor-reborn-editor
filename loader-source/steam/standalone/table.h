/* The game's file list, FileTable.bin: numbers, names and stored sizes. Ours is the player's list with the mod's new
 * names and the sizes of the mod's files. Written the way the editor writes it (art_registry.py). */
#ifndef STANDALONE_TABLE_H
#define STANDALONE_TABLE_H
#include "package.h"

typedef struct { uint16_t id; uint8_t named; uint32_t hash, size; const char *path; int file; } SaEntry;     /* file: the mod's, or -1 */
typedef struct { const uint8_t *raw; uint16_t id; SaEntry *entry; size_t count; } SaDirectory;
typedef int (*SaFinder)(const char *name);                      /* the number of the mod's file of this name, or -1 */

static int sa_by_id(const void *a, const void *b) { return ((const SaEntry *)a)->id - ((const SaEntry *)b)->id; }

/* The new list, or NULL if the player's list is no list or has other things in the places the mod needs. */
static uint8_t *sa_table(const uint8_t *t, size_t n, SaPackage *p, SaFinder find, size_t *size) {
    if (n < 68 || rf_u16(t) != 0x1ef1 || rf_u16(t + 6) != 4) return NULL;
    const size_t names = rf_u16(t + 2), dirs = rf_u16(t + 4), offset = rf_u32(t + 8), paths = rf_u32(t + 12);
    const size_t dir_at = 68 + 8 * names, batch_at = dir_at + 24 * dirs;
    SaDirectory *d = calloc(dirs + 1, sizeof *d);
    uint8_t *out = NULL;
    size_t total = 0, extra = 0;
    int ok = d && batch_at <= offset && offset <= paths && paths < n;
    for (size_t i = 0; ok && i < dirs; ++i) {
        const uint8_t *raw = t + dir_at + 24 * i;
        const size_t batches = rf_u16(raw + 10), named = rf_u16(raw + 12), name_at = rf_u16(raw + 14), first = batch_at + rf_u32(raw + 16);
        d[i].raw = raw;
        d[i].id = rf_u16(raw);
        size_t room = (size_t)p->news_count;
        ok = !rf_u32(raw + 4) && first <= offset && batches <= (offset - first) / 8 && (!named || name_at + named <= names);
        for (size_t b = 0; ok && b < batches; ++b) room += rf_u16(t + first + 8 * b + 2);
        ok = ok && room < 1 << 20 && (d[i].entry = calloc(room + 1, sizeof(SaEntry)));
        for (size_t b = 0; ok && b < batches; ++b) {
            const uint8_t *q = t + first + 8 * b;
            const size_t from = rf_u16(q), length = rf_u16(q + 2), pointers = offset + rf_u32(q + 4);
            ok = pointers <= paths && length <= (paths - pointers) / 4 && from + length <= 65536;
            for (size_t k = 0; ok && k < length; ++k) {
                const size_t at = paths + 8 * (size_t)rf_u32(t + pointers + 4 * k);
                const uint8_t *end = at < n ? memchr(t + at, 0, n - at) : NULL;
                ok = end && n - (size_t)(end - t) >= 5;
                if (!ok) break;
                const int file = find((const char *)t + at);
                d[i].entry[d[i].count++] = (SaEntry){(uint16_t)(from + k), 0, 0, rf_u32(end + 1), (const char *)t + at, file};
                if (file >= 0) p->file[file].listed = d[i].id << 16 | (int)(from + k);
            }
        }
        if (!ok) break;
        qsort(d[i].entry, d[i].count, sizeof(SaEntry), sa_by_id);
        for (size_t k = 1; k < d[i].count; ++k) ok &= d[i].entry[k].id != d[i].entry[k - 1].id;
        for (size_t k = 0; k < named; ++k) {
            const uint8_t *row = t + 68 + 8 * (name_at + k);
            const SaEntry key = {.id = rf_u16(row + 6)};
            SaEntry *e = rf_u16(row + 4) == d[i].id ? bsearch(&key, d[i].entry, d[i].count, sizeof key, sa_by_id) : NULL;
            if (e) { e->named = 1; e->hash = rf_u32(row); }
        }
    }
    for (int i = 0; ok && i < p->news_count; ++i) {             /* new numbers; nobody else may have the number or the name */
        const SaNews *new_ = &p->news[i];
        const int file = find(new_->name);
        SaDirectory *to = NULL;
        for (size_t k = 0; k < dirs; ++k) if (d[k].id == new_->directory) to = &d[k];
        if (!to || file < 0) { ok = 0; break; }
        if (p->file[file].listed >= 0) { ok = p->file[file].listed == (int)(new_->directory << 16 | new_->id); continue; }
        for (size_t e = 0; e < to->count; ++e) if (to->entry[e].id == new_->id) ok = 0;
        if (!ok) break;
        SaEntry *e = &to->entry[to->count++];
        *e = (SaEntry){(uint16_t)new_->id, 0, 0, 0, new_->name, file};
        p->file[file].listed = (int)(new_->directory << 16 | new_->id);
        if (to->id == 100) {                                    /* the battlefields are also found by the FNV-1 of the name */
            e->named = 1;
            e->hash = 2166136261u;
            for (const char *c = e->path; *c; ++c) e->hash = e->hash * 16777619u ^ (uint8_t)*c;
        }
    }
    for (size_t i = 0; ok && i < dirs; ++i) qsort(d[i].entry, d[i].count, sizeof(SaEntry), sa_by_id);
    for (size_t i = 0; ok && i < dirs; ++i) for (size_t k = 0; k < d[i].count; ++k) {
        SaEntry *e = &d[i].entry[k];
        if (e->file >= 0) {
            const SaFile *f = &p->file[e->file];
            e->size = (uint32_t)(f->same >= 0 ? p->file[f->same].stored : f->stored);
        }
        ++total;
        extra += (strlen(e->path) + 5 + 7) & ~(size_t)7;
    }
    if (ok && (out = calloc(1, 68 + 24 * dirs + 20 * total + extra))) {
        size_t rows = 0, runs = 0, at = 0, place = 0;
        for (size_t i = 0; i < dirs; ++i) for (size_t k = 0; k < d[i].count; ++k) {
            rows += d[i].entry[k].named;
            runs += !k || d[i].entry[k].id != d[i].entry[k - 1].id + 1;
        }
        uint8_t *row = out + 68, *dir = row + 8 * rows, *run = dir + 24 * dirs, *pointer = run + 8 * runs, *path = pointer + 4 * total;
        const uint8_t *first_run = run;
        size_t row_count = 0;
        memcpy(out, t, 68);
        for (size_t i = 0; i < dirs; ++i, dir += 24) {
            const size_t rows_before = row_count, run_before = (size_t)(run - first_run);
            unsigned length = 0, mine = 0;
            for (size_t k = 0; k < d[i].count; ++k) {
                const SaEntry *e = &d[i].entry[k];
                if (!k || e->id != e[-1].id + 1) {
                    sa_put16(run, e->id);
                    sa_put32(run + 4, (uint32_t)(4 * at));
                    run += 8; ++mine; length = 0;
                }
                sa_put16(run - 6, ++length);
                if (e->named) {
                    sa_put32(row, e->hash); sa_put16(row + 4, d[i].id); sa_put16(row + 6, e->id);
                    row += 8; ++row_count;
                }
                sa_put32(pointer + 4 * at++, (uint32_t)(place / 8));
                const size_t letters = strlen(e->path);
                memcpy(path + place, e->path, letters);
                sa_put32(path + place + letters + 1, e->size);
                place += (letters + 5 + 7) & ~(size_t)7;
            }
            memcpy(dir, d[i].raw, 24);
            sa_put16(dir + 10, mine);
            sa_put16(dir + 12, (unsigned)(row_count - rows_before));
            sa_put16(dir + 14, row_count > rows_before ? (unsigned)rows_before : 65535);
            sa_put32(dir + 16, (uint32_t)run_before);
        }
        sa_put16(out + 2, (unsigned)rows);
        sa_put32(out + 8, (uint32_t)(pointer - out));
        sa_put32(out + 12, (uint32_t)(path - out));
        *size = (size_t)(path - out) + place;
        if (rows > 65535) { free(out); out = NULL; }
    }
    for (size_t i = 0; d && i < dirs; ++i) free(d[i].entry);
    free(d);
    return out;
}
#endif
