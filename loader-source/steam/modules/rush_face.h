/* The portraits of your units, read from the game's own files when the screen
 * opens. The game's file list says which file belongs to a portrait number,
 * so portraits added by a mod are found as well. */
#ifndef RUSH_FACE_H
#define RUSH_FACE_H
#include "rush_scene.h"

enum { RF_FACES = 30, RF_SIDE = 1024 };        /* the file list's group of portraits; largest side */
typedef struct { unsigned seq, id, w, h, row; uint8_t *file; const uint8_t *data; } RfFace;
typedef struct { unsigned seq; uint16_t id[RUSH_UNITS]; } RfJob;
static struct { volatile LONG seq; RfFace *volatile inbox[RUSH_UNITS]; } rf_mail;

static void rf_drop(RfFace *f) { if (f) { free(f->file); free(f); } }
static uint8_t *rf_plain(const wchar_t *path, size_t *size) {
    wchar_t full[MAX_PATH * 4];
    if (!rush_home[0] || wcslen(rush_home) + wcslen(path) >= sizeof full / sizeof *full) return NULL;
    wcscpy(full, rush_home);
    wcscat(full, path);
    HANDLE h = CreateFileW(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER n = {0};
    DWORD got = 0;
    uint8_t *p = NULL;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(h, &n) && n.QuadPart > 68 && n.QuadPart < 64 << 20 && (p = malloc((size_t)n.QuadPart)) &&
        (!ReadFile(h, p, (DWORD)n.QuadPart, &got, NULL) || got != n.QuadPart)) { free(p); p = NULL; }
    *size = got;
    CloseHandle(h);
    return p;
}
/* The path of one file of a group, or NULL. */
static const char *rf_path(const uint8_t *t, size_t n, unsigned group, unsigned id) {
    if (rf_u16(t) != 0x1ef1) return NULL;
    const size_t dirs = 68 + 8u * (size_t)rf_u16(t + 2), count = rf_u16(t + 4), runs = dirs + 24 * count, pointers = rf_u32(t + 8), paths = rf_u32(t + 12);
    if (runs > n || pointers > n || paths > n) return NULL;
    for (size_t d = 0; d < count; ++d) {
        const uint8_t *e = t + dirs + 24 * d;
        if (rf_u16(e) != group) continue;
        const size_t first = runs + rf_u32(e + 16);
        for (unsigned r = 0; r < rf_u16(e + 10); ++r) {
            if (first + 8 * r + 8 > n) return NULL;
            const uint8_t *q = t + first + 8 * r;
            const unsigned from = rf_u16(q), length = rf_u16(q + 2);
            if (id < from || id >= from + length) continue;
            const size_t slot = pointers + rf_u32(q + 4) + 4 * (size_t)(id - from);
            if (slot + 4 > n) return NULL;
            const size_t at = paths + 8 * (size_t)rf_u32(t + slot);
            return at < n && memchr(t + at, 0, n - at) ? (const char *)t + at : NULL;
        }
    }
    return NULL;
}
static int rf_read(RfFace *f, const uint8_t *table, size_t length) {
    const char *name = rf_path(table, length, RF_FACES, f->id);
    wchar_t path[160];
    size_t n = 0, size = 0;
    if (!name || strlen(name) > 120 || strstr(name, "..") || strchr(name, ':')) return 0;
    swprintf(path, 160, L"Data\\%hs", name);
    for (wchar_t *p = path; *p; ++p) if (*p == L'/') *p = L'\\';
    uint8_t *pack = rf_open(path, &n);
    if (pack && n > 16 && !memcmp(pack, "pakd", 4)) {
        const unsigned count = rf_u32(pack + 4);
        if (count && count < 64 && 12 + 4ull * count <= n) {
            const uint32_t from = rf_u32(pack + 4 + 4 * count), to = rf_u32(pack + 8 + 4 * count);   /* the last one */
            if (from < to && to <= n) f->file = rf_ashg(pack + from, to - from, &size);
        }
    }
    free(pack);
    RsPart t = {0};
    if (!f->file || !rs_texture(f->file, size, &t, &name) || f->file[0x10] != 13 || !rs_blocks(&t, 13) || t.w > RF_SIDE || t.h > RF_SIDE) return 0;
    f->w = t.w; f->h = t.h; f->row = t.row; f->data = t.data;
    return 1;
}
static DWORD WINAPI rf_work(void *context) {
    RfJob *job = context;
    size_t n = 0;
    uint8_t *table = rf_plain(L"Data\\FileTable.bin", &n);
    for (unsigned i = 0; table && i < RUSH_UNITS && (unsigned)rf_mail.seq == job->seq; ++i) {
        RfFace *f = job->id[i] ? calloc(1, sizeof *f) : NULL;
        if (!f) continue;
        f->seq = job->seq; f->id = job->id[i];
        if (!rf_read(f, table, n)) { rf_drop(f); continue; }
        rf_drop(InterlockedExchangePointer((void *volatile *)&rf_mail.inbox[i], f));
    }
    free(table);
    free(job);
    return 0;
}
static inline void rf_ask(const uint16_t id[RUSH_UNITS]) {         /* 0: nobody */
    RfJob *job = calloc(1, sizeof *job);
    if (!job) return;
    job->seq = (unsigned)InterlockedIncrement(&rf_mail.seq);
    memcpy(job->id, id, sizeof job->id);
    if (!QueueUserWorkItem(rf_work, job, WT_EXECUTELONGFUNCTION)) free(job);
}
#endif
