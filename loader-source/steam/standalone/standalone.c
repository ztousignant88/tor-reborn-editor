/* See standalone.h. The order of things at the first start: right version? package in order? are the originals it needs
 * untouched? Only then files are written, and only when all of them are there the game gets to see one. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <wchar.h>
#include "standalone.h"
#include "../fingerprints.h"
#include "package.h"
#include "table.h"
#include "progress.h"

#define SA_PACKAGE L"standalone-project.dat"
#define SA_FOLDER L"Standalone\\"
#define SA_DONE L"ready.dat"                                    /* what is in the folder; no package may bring a file of this name */
enum { SA_BUILDER = 1, SA_PATH = MAX_PATH * 4 };                /* another number: files made by an earlier loader are made again */
enum { SA_BUILDING, SA_BUILT, SA_VERIFIED };

typedef FILE *(__cdecl *SaOpenFn)(const char *, const char *, int);
typedef int (__cdecl *SaStatFn)(const char *, void *);
typedef int (__cdecl *SaAccessFn)(const char *, int);
static SaOpenFn sa_real_open;
static SaStatFn sa_real_stat;
static SaAccessFn sa_real_access;
static HANDLE (WINAPI *sa_real_create)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static DWORD (WINAPI *sa_real_module)(HMODULE, LPWSTR, DWORD);

/* A file the game or a module gets from our folder. */
typedef struct { char name[SA_NAME]; const char *stored; int file; } SaGiven;    /* small letters, "/"; where it lies below Standalone\Data */
static struct {
    wchar_t home[SA_PATH];                                      /* the game's folder, with a closing backslash */
    char narrow[2][SA_PATH];                                    /* the same as the game may write it: Windows' code page, UTF-8 */
    int wanted, right_version;
    volatile LONG state;
    INIT_ONCE once;
    SaPackage package;
    SaGiven *given;
    int givens;
    char note[400];
} sa = {.once = INIT_ONCE_STATIC_INIT};

/* ---- names ---- */
static int sa_compare(const void *a, const void *b) { return strcmp(((const SaGiven *)a)->name, ((const SaGiven *)b)->name); }
static int sa_small(char out[SA_NAME], const char *name) {
    size_t n = 0;
    for (; *name; ++name) {
        const char c = *name == '\\' ? '/' : *name >= 'A' && *name <= 'Z' ? (char)(*name + 32) : *name;
        if (c == '/' && n && out[n - 1] == '/') continue;
        if (n + 1 >= SA_NAME) return 0;
        out[n++] = c;
    }
    out[n] = 0;
    return 1;
}
static const SaGiven *sa_given(const char *name) {              /* below Data */
    SaGiven key;
    return sa.givens && sa_small(key.name, name) ? bsearch(&key, sa.given, (size_t)sa.givens, sizeof key, sa_compare) : NULL;
}
static size_t sa_starts(const char *path, const char *home) {   /* the length of the home folder at the start of the path, or 0 */
    size_t n = 0;
    for (; home[n]; ++n) {
        const char a = path[n], b = home[n];
        if (a == b || (a == '/' && b == '\\')) continue;
        if ((a | 32) == (b | 32) && (a | 32) >= 'a' && (a | 32) <= 'z') continue;
        return 0;
    }
    return n;
}
/* The path to use instead, or NULL. Makes the files first if need be. */
static const char *sa_instead(const char *path, char out[SA_PATH], char full[SA_PATH]) {
    if (!path || !*path) return NULL;
    size_t home = 0;
    for (int i = 0; i < 2 && !home; ++i) home = sa_starts(path, sa.narrow[i]);
    if (!home) {                                                /* a relative path, or one written in another way */
        const DWORD n = GetFullPathNameA(path, SA_PATH, full, NULL);
        if (!n || n >= SA_PATH || !(home = sa_starts(full, sa.narrow[0]))) return NULL;
        path = full;
    }
    const char *below = path + home;
    while (*below == '/' || *below == '\\') ++below;
    if (_strnicmp(below, "Data", 4) || (below[4] != '/' && below[4] != '\\')) return NULL;
    for (below += 5; *below == '/' || *below == '\\'; ++below) { }
    if (standalone_begin() != STANDALONE_READY) return NULL;
    const SaGiven *g = sa_given(below);
    if (!g || home + strlen(g->stored) + 20 > SA_PATH) return NULL;
    memcpy(out, path, home);
    strcpy(out + home, "Standalone\\Data\\");
    strcat(out, g->stored);
    return out;
}

/* ---- the game's three questions about a file ---- */
static FILE *__cdecl sa_open_file(const char *path, const char *mode, int share) {
    char own[SA_PATH], full[SA_PATH];
    const char *to = mode && *mode == 'r' && !strchr(mode, '+') ? sa_instead(path, own, full) : NULL;
    return sa_real_open(to ? to : path, mode, share);
}
static int __cdecl sa_size_of(const char *path, void *out) {
    char own[SA_PATH], full[SA_PATH];
    const char *to = sa_instead(path, own, full);
    return sa_real_stat(to ? to : path, out);
}
static int __cdecl sa_is_there(const char *path, int mode) {
    char own[SA_PATH], full[SA_PATH];
    const char *to = mode & 2 ? NULL : sa_instead(path, own, full);
    return sa_real_access(to ? to : path, mode);
}
static IMAGE_THUNK_DATA64 *sa_import(uint8_t *base, const char *name) {
    IMAGE_NT_HEADERS64 *nt = (void *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (void *)(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; ++d) {
        IMAGE_THUNK_DATA64 *names = (void *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk)), *at = (void *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++at)
            if (!IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal) && !strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData))->Name, name)) return at;
    }
    return NULL;
}
typedef struct { const char *name; void *ours, **real; } SaSwap;
static int sa_take_over(uint8_t *base, const SaSwap *swap, int count) {         /* all or none */
    IMAGE_THUNK_DATA64 *at[4];
    DWORD old[4];
    int open = 0;
    for (int i = 0; i < count; ++i) {
        if (!(at[i] = sa_import(base, swap[i].name))) return 0;
        *swap[i].real = (void *)at[i]->u1.Function;
    }
    for (; open < count && VirtualProtect(at[open], 8, PAGE_READWRITE, &old[open]); ++open) { }
    for (int i = 0; open == count && i < count; ++i) InterlockedExchangePointer((void *volatile *)&at[i]->u1.Function, swap[i].ours);
    for (int i = open; i--;) VirtualProtect(at[i], 8, old[i], &old[i]);
    return open == count;
}

/* ---- the same for the modules of this loader ---- */
static HANDLE WINAPI sa_create(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD how, DWORD flags, HANDLE like) {
    const size_t home = wcslen(sa.home), folder = wcslen(SA_FOLDER);
    if (sa.state != STANDALONE_READY || !path || how != OPEN_EXISTING || (access & (GENERIC_WRITE | GENERIC_ALL)) || _wcsnicmp(path, sa.home, home))
        return sa_real_create(path, access, share, security, how, flags, like);
    const wchar_t *below = path + home;
    if (!_wcsnicmp(below, SA_FOLDER, folder)) below += folder;
    if (!_wcsnicmp(below, L"Data\\", 5)) {
        wchar_t to[SA_PATH];
        char name[SA_NAME];
        size_t n = 0;
        for (below += 5; below[n] && below[n] < 128 && n + 1 < SA_NAME; ++n) name[n] = (char)below[n];
        name[n] = 0;
        const SaGiven *g = below[n] ? NULL : sa_given(name);
        if ((g ? swprintf(to, SA_PATH, L"%lsStandalone\\Data\\%hs", sa.home, g->stored) : swprintf(to, SA_PATH, L"%lsData\\%ls", sa.home, below)) > 0)
            return sa_real_create(to, access, share, security, how, flags, like);
    }
    return sa_real_create(path, access, share, security, how, flags, like);
}
static DWORD WINAPI sa_module(HMODULE module, LPWSTR path, DWORD room) {
    const DWORD n = sa_real_module(module, path, room), folder = (DWORD)wcslen(SA_FOLDER);
    const size_t home = wcslen(sa.home);
    if (sa.state != STANDALONE_READY || !n || n + folder >= room || n < home || _wcsnicmp(path, sa.home, home)) return n;
    wmemmove(path + home + folder, path + home, n + 1 - home);
    wmemcpy(path + home, SA_FOLDER, folder);
    return n + folder;
}

/* ---- files ---- */
static int sa_path(wchar_t out[SA_PATH], const wchar_t *folder, const char *name) {
    const int n = name ? swprintf(out, SA_PATH, L"%ls%ls%hs", sa.home, folder, name) : swprintf(out, SA_PATH, L"%ls%ls", sa.home, folder);
    for (wchar_t *c = out; n > 0 && *c; ++c) if (*c == L'/') *c = L'\\';
    return n > 0;
}
static uint8_t *sa_read(const wchar_t *path, size_t *size) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    LARGE_INTEGER n = {0};
    DWORD got = 0;
    uint8_t *data = NULL;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(h, &n) && n.QuadPart <= SA_MOST && (data = malloc((size_t)n.QuadPart + 1)) &&
        (!ReadFile(h, data, (DWORD)n.QuadPart, &got, NULL) || got != n.QuadPart)) { free(data); data = NULL; }
    CloseHandle(h);
    *size = got;
    return data;
}
static uint8_t *sa_read_original(const char *name, size_t *size) {
    wchar_t path[SA_PATH];
    return sa_path(path, L"Data\\", name) ? sa_read(path, size) : NULL;
}
static int sa_write(SaPackage *p, const wchar_t *path, const uint8_t *data, size_t n) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD done = 0;
    int ok = h != INVALID_HANDLE_VALUE && WriteFile(h, data, (DWORD)n, &done, NULL) && done == n;
    DWORD error = ok ? 0 : GetLastError();
    if (h != INVALID_HANDLE_VALUE && !CloseHandle(h) && ok) { ok = 0; error = GetLastError(); }
    if (ok) return 1;
    if (h != INVALID_HANDLE_VALUE) DeleteFileW(path);
    InterlockedCompareExchange(&p->error_code, (LONG)error, 0);
    return sa_fail(p, error == ERROR_DISK_FULL || error == ERROR_HANDLE_DISK_FULL ? SA_FULL : SA_UNWRITTEN);
}
static void sa_make_folders(wchar_t *path) {                    /* all below the game's folder that the path needs */
    for (wchar_t *c = path + wcslen(sa.home); *c; ++c) if (*c == L'\\') { *c = 0; CreateDirectoryW(path, NULL); *c = L'\\'; }
}
static const wchar_t *sa_folder(const SaFile *f) { return f->where == SA_IN_DATA ? SA_FOLDER L"Data\\" : SA_FOLDER; }

/* ---- ready.dat: what is in the folder ----
 * "SAREADY", state, SHA-1 of the package, SHA-1 of the player's file list, then for every file: where, name, the name it
 * is stored under, size, CRC-32; at the end a CRC-32 of all that. Written before the first file too, so that a stop halfway leaves no
 * files behind that nobody knows. */
typedef struct { uint8_t *data; size_t size, room; } SaOut;
static void sa_add(SaOut *o, const void *data, size_t n) {
    if (o->size + n > o->room) {
        const size_t room = 2 * (o->size + n) + 4096;
        uint8_t *more = realloc(o->data, room);
        if (!more) { free(o->data); *o = (SaOut){0}; return; }
        o->data = more; o->room = room;
    }
    memcpy(o->data + o->size, data, n);
    o->size += n;
}
static void sa_add_number(SaOut *o, uint64_t v) {
    uint8_t b[10];
    unsigned n = 0;
    for (; v > 127; v >>= 7) b[n++] = (uint8_t)(v & 127) | 128;
    b[n++] = (uint8_t)v;
    sa_add(o, b, n);
}
static void sa_add_text(SaOut *o, const char *text) { sa_add_number(o, strlen(text)); sa_add(o, text, strlen(text)); }
typedef struct { uint8_t state, key[40]; } SaState;
static int sa_note_files(SaPackage *p, const SaState *s, size_t table_size, uint32_t table_crc) {
    SaOut o = {0};
    wchar_t path[SA_PATH];
    sa_add(&o, "SAREADY", 7);
    sa_add(&o, &s->state, 1);
    sa_add(&o, s->key, sizeof s->key);
    for (int i = 0; i <= p->files; ++i) {
        if (i < p->files && p->file[i].where == SA_HELPER) continue;
        const SaFile *f = &p->file[i], *e = i < p->files && f->same >= 0 ? &p->file[f->same] : f;
        sa_add_number(&o, i < p->files ? f->where : SA_IN_DATA);
        sa_add_text(&o, i < p->files ? f->name : "FileTable.bin");
        sa_add_text(&o, i < p->files ? e->name : "FileTable.bin");
        sa_add_number(&o, i < p->files ? e->stored : table_size);
        sa_add_number(&o, i < p->files ? e->crc : table_crc);
    }
    const uint32_t sum = o.data ? sa_crc(o.data, o.size) : 0;
    sa_add(&o, &sum, 4);
    if (!o.data || o.size < 8) { free(o.data); return sa_fail(p, SA_NO_MEMORY); }
    const int ok = sa_path(path, SA_FOLDER SA_DONE, NULL) && sa_write(p, path, o.data, o.size);
    free(o.data);
    return ok;
}
typedef struct { unsigned where; char name[SA_NAME], stored[SA_NAME]; size_t size; uint32_t crc; } SaRow;
static int sa_next_row(SaRead *r, SaRow *row) {
    if (r->bad || r->p >= r->end) return 0;
    row->where = (unsigned)sa_count(r);
    sa_text(r, row->name);
    sa_text(r, row->stored);
    row->size = sa_count(r);
    row->crc = (uint32_t)sa_number(r);
    return !r->bad && row->where <= SA_BESIDE && sa_allowed(row->where, row->name) && sa_allowed(row->where, row->stored);
}
static uint8_t *sa_read_notes(SaState *s, SaRead *rows) {       /* the caller frees it */
    wchar_t path[SA_PATH];
    size_t n = 0;
    uint8_t *data = sa_path(path, SA_FOLDER SA_DONE, NULL) ? sa_read(path, &n) : NULL;
    if (!data) return NULL;
    if (n < 52 || memcmp(data, "SAREADY", 7) || sa_crc(data, n - 4) != rf_u32(data + n - 4)) { free(data); return NULL; }
    s->state = data[7];
    memcpy(s->key, data + 8, sizeof s->key);
    *rows = (SaRead){data + 48, data + n - 4, 0};
    return data;
}
/* Takes away what an earlier or a failed build has left. Only files we made ourselves; a folder goes when it is empty. */
static void sa_clear(void) {
    SaState s;
    SaRead rows;
    SaRow row;
    wchar_t path[SA_PATH];
    uint8_t *data = sa_read_notes(&s, &rows);
    while (data && sa_next_row(&rows, &row)) {
        if (!sa_path(path, row.where == SA_IN_DATA ? SA_FOLDER L"Data\\" : SA_FOLDER, row.stored)) continue;
        if (!DeleteFileW(path) && GetLastError() != ERROR_FILE_NOT_FOUND) continue;
        for (wchar_t *cut; (cut = wcsrchr(path, L'\\')) && (size_t)(cut - path) > wcslen(sa.home) + wcslen(SA_FOLDER);) {
            *cut = 0;
            if (!RemoveDirectoryW(path)) break;
        }
    }
    free(data);
    if (sa_path(path, SA_FOLDER SA_DONE, NULL)) DeleteFileW(path);
    if (sa_path(path, SA_FOLDER, NULL)) { path[wcslen(path) - 1] = 0; RemoveDirectoryW(path); }
}
/* Everything there from an earlier start? After the start that made them every file is read once more. */
static int sa_all_there(SaPackage *p, const uint8_t key[40]) {
    SaState s = {0};
    SaRead rows = {0};
    SaRow row;
    uint8_t *data = sa_read_notes(&s, &rows);
    int ok = data && !memcmp(s.key, key, 40) && (s.state == SA_BUILT || s.state == SA_VERIFIED), count = 0;
    const SaRead first = rows;
    while (ok && rows.p < rows.end) {
        wchar_t path[SA_PATH];
        WIN32_FILE_ATTRIBUTE_DATA found;
        ok = sa_next_row(&rows, &row) && sa_path(path, row.where == SA_IN_DATA ? SA_FOLDER L"Data\\" : SA_FOLDER, row.stored);
        if (!ok) break;
        if (row.where == SA_IN_DATA) ++count;
        if (strcmp(row.name, row.stored)) continue;             /* kept under another name, which has a row of its own */
        const int settings = row.where == SA_BESIDE && !strcmp(row.name, "menu-mods.ini");           /* the player may change them */
        if (s.state == SA_BUILT && !settings) {
            size_t n = 0;
            uint8_t *file = sa_read(path, &n);
            ok = file && n == row.size && sa_crc(file, n) == row.crc;
            free(file);
        } else ok = GetFileAttributesExW(path, GetFileExInfoStandard, &found) && (settings || (!found.nFileSizeHigh && found.nFileSizeLow == row.size));
    }
    if (ok && (sa.given = calloc((size_t)count + 1, sizeof *sa.given))) {
        rows = first;
        for (sa.givens = 0; sa_next_row(&rows, &row);) {
            if (row.where != SA_IN_DATA) continue;
            SaGiven *g = &sa.given[sa.givens++];
            sa_small(g->name, row.name);
            g->stored = _strdup(row.stored);
            if (!g->stored) ok = 0;
        }
        qsort(sa.given, (size_t)sa.givens, sizeof *sa.given, sa_compare);
    } else ok = 0;
    if (ok && s.state == SA_BUILT) {                            /* only the state changes */
        wchar_t path[SA_PATH];
        const size_t n = (size_t)(rows.end - data);
        data[7] = SA_VERIFIED;
        sa_put32(data + n, sa_crc(data, n));
        if (sa_path(path, SA_FOLDER SA_DONE, NULL)) sa_write(p, path, data, n + 4);
        p->error = SA_FINE;                                     /* not written: next time they are read again */
    }
    free(data);
    if (!ok) sa.givens = 0;
    return ok;
}

/* ---- the first start ---- */
/* Are the originals there and untouched? The names of those that are not, for the message. */
static int sa_check_originals(SaPackage *p, wchar_t *list, size_t room) {
    int wrong = 0;
    for (int i = 0; i < p->needs; ++i) {
        size_t n = 0;
        uint8_t *file = p->need[i].last >= 0 ? sa_read_original(p->need[i].name, &n) : NULL;
        if (p->need[i].last >= 0 && (!file || !sa_same(file, n, p->need[i].check)) && ++wrong <= 6) {
            const size_t at = wcslen(list);
            swprintf(list + at, room - at, L"Data/%hs%ls\n", p->need[i].name, file ? L"" : L" (missing)");
        }
        free(file);
        sa_progress(i, 2 * p->needs);
    }
    if (wrong > 6) {
        const size_t at = wcslen(list);
        swprintf(list + at, room - at, L"and %d more\n", wrong - 6);
    }
    return wrong ? sa_fail(p, SA_CHANGED) : 1;
}
/* The modules compare a few files with checksums in the settings. Ours are packed in another way than the editor's. */
static int sa_set_checksums(SaPackage *p, uint8_t *ini, size_t n) {
    static const char *const keys[5][2] = {
        {"BattleDataSHA256", "battle/battle_data_release.dat"}, {"BattleSHA256", "battle/battle_data_release.dat"},
        {"MenuDataSHA256", "menu/menu_data.dat"}, {"LayoutSHA256", "menu/menu_layout.dat"}, {"PartsSHA256", "menu/menu_parts.dat"}};
    for (int k = 0; k < 5; ++k) {
        char hex[65] = "";
        const size_t length = strlen(keys[k][0]);
        for (size_t at = 0; at + length + 65 <= n; ++at) {
            if ((at && ini[at - 1] != '\n') || memcmp(ini + at, keys[k][0], length) || ini[at + length] != '=') continue;
            if (!hex[0]) {
                const SaFile *f = NULL;
                uint8_t sum[32];
                wchar_t path[SA_PATH];
                size_t size = 0;
                for (int i = 0; i < p->files && !f; ++i) if (p->file[i].where == SA_IN_DATA && !_stricmp(p->file[i].name, keys[k][1])) f = &p->file[i];
                if (f && f->same >= 0) return sa_fail(p, SA_DAMAGED);           /* the modules look for it under its own name */
                uint8_t *file = f && sa_path(path, SA_FOLDER L"Data\\", f->name) ? sa_read(path, &size) : NULL;
                const int ok = file && sa_hash(BCRYPT_SHA256_ALGORITHM, file, size, sum, 32);
                free(file);
                if (!ok) return sa_fail(p, SA_DAMAGED);
                for (int i = 0; i < 32; ++i) snprintf(hex + 2 * i, 3, "%02x", sum[i]);
            }
            memcpy(ini + at + length + 1, hex, 64);
        }
    }
    return 1;
}
static int sa_store(SaPackage *p, SaFile *f) {                  /* compare, pack, write */
    wchar_t path[SA_PATH];
    size_t n = 0;
    if (!sa_same(f->content, f->size, f->check)) return sa_fail(p, SA_DAMAGED);
    if (f->where == SA_HELPER) return 1;                        /* only there for others */
    if (f->where == SA_BESIDE && !strcmp(f->name, "menu-mods.ini")) return 1;    /* later, with the checksums of the others */
    uint8_t *out = sa_pack(f->kind, f->member, f->content, f->size, &n);
    if (!out) return sa_fail(p, SA_NO_MEMORY);
    f->stored = n;
    f->crc = sa_crc(out, n);
    const int ok = sa_path(path, sa_folder(f), f->name) && sa_write(p, path, out, n);
    free(out);
    return ok;
}
static struct { HANDLE slots; SaPackage *package; volatile LONG done; } sa_jobs;
static DWORD WINAPI sa_job(void *file) {
    if (!sa_jobs.package->error) sa_store(sa_jobs.package, file);
    sa_let_go(file);
    InterlockedIncrement(&sa_jobs.done);
    ReleaseSemaphore(sa_jobs.slots, 1, NULL);
    return 0;
}
static int sa_mine(const char *name) {
    const SaGiven *g = sa_given(name);
    return g ? g->file : -1;
}
static int sa_build(SaPackage *p, const uint8_t key[40], const uint8_t *list, size_t list_size) {
    SaState s = {.state = SA_BUILDING};
    SYSTEM_INFO system;
    wchar_t path[SA_PATH];
    SaFile *settings = NULL;
    size_t table_size = 0;
    uint8_t *table = NULL;
    memcpy(s.key, key, 40);
    sa_clear();
    if (sa_path(path, SA_FOLDER L"Data\\", NULL)) sa_make_folders(path);
    if (!sa_note_files(p, &s, 0, 0)) return 0;
    for (int i = 0; i < p->files; ++i) if (p->file[i].same < 0 && p->file[i].where != SA_HELPER && sa_path(path, sa_folder(&p->file[i]), p->file[i].name)) sa_make_folders(path);

    GetSystemInfo(&system);
    const LONG slots = (LONG)min(max(system.dwNumberOfProcessors, 2u), 8u);
    sa_jobs.package = p;
    sa_jobs.done = 0;
    if (!(sa_jobs.slots = CreateSemaphoreW(NULL, slots, slots, NULL))) return sa_fail(p, SA_NO_MEMORY);
    for (int i = 0; i < p->files && !p->error; ++i) {
        SaFile *f = &p->file[i];
        if (f->same < 0 && sa_make(p, i, sa_read_original)) {
            if (f->where == SA_BESIDE && !strcmp(f->name, "menu-mods.ini")) { settings = f; InterlockedIncrement(&f->holds); }
            WaitForSingleObject(sa_jobs.slots, INFINITE);       /* no more at a time than there are processors */
            if (!QueueUserWorkItem(sa_job, f, WT_EXECUTELONGFUNCTION)) sa_job(f);
        }
        sa_progress(p->files + i, 2 * p->files);
    }
    for (LONG i = 0; i < slots; ++i) WaitForSingleObject(sa_jobs.slots, INFINITE);
    CloseHandle(sa_jobs.slots);
    if (p->error) return 0;

    /* The names the game will ask for. */
    if (!(sa.given = calloc((size_t)p->files + 2, sizeof *sa.given))) return sa_fail(p, SA_NO_MEMORY);
    for (int i = 0; i < p->files; ++i) if (p->file[i].where == SA_IN_DATA) {
        SaGiven *g = &sa.given[sa.givens++];
        sa_small(g->name, p->file[i].name);
        g->file = i;
        if (!(g->stored = _strdup(p->file[p->file[i].same >= 0 ? p->file[i].same : i].name))) return sa_fail(p, SA_NO_MEMORY);
    }
    qsort(sa.given, (size_t)sa.givens, sizeof *sa.given, sa_compare);
    for (int i = 1; i < sa.givens; ++i) if (!strcmp(sa.given[i].name, sa.given[i - 1].name)) return sa_fail(p, SA_DAMAGED);
    if (sa_given("FileTable.bin")) return sa_fail(p, SA_DAMAGED);
    if (!(table = sa_table(list, list_size, p, sa_mine, &table_size))) return sa_fail(p, SA_LIST);
    const uint32_t table_crc = sa_crc(table, table_size);
    int ok = sa_path(path, SA_FOLDER L"Data\\", "FileTable.bin") && sa_write(p, path, table, table_size);
    free(table);
    if (ok && settings) {
        ok = sa_set_checksums(p, settings->content, settings->size) && sa_path(path, SA_FOLDER, settings->name) &&
             sa_write(p, path, settings->content, settings->size);
        settings->stored = settings->size;
        settings->crc = sa_crc(settings->content, settings->size);
    }
    if (!ok) return 0;
    strcpy(sa.given[sa.givens].name, "filetable.bin");
    sa.given[sa.givens++].stored = "FileTable.bin";
    qsort(sa.given, (size_t)sa.givens, sizeof *sa.given, sa_compare);
    s.state = SA_BUILT;
    return sa_note_files(p, &s, table_size, table_crc);
}

/* ---- messages ---- */
#ifdef STANDALONE_TEST
void SA_SHOW(const wchar_t *text, const wchar_t *title);        /* the tests write it down */
#else
#define SA_SHOW(text, title) MessageBoxW(NULL, text, title, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND)
#endif
static void sa_say(const SaPackage *p, const wchar_t *list) {
    wchar_t text[2400];
    const wchar_t *name = p->title[0] ? p->title : L"This mod";
    const size_t room = sizeof text / sizeof *text;
    switch (p->error) {
    case SA_VERSION:
        swprintf(text, room, L"%ls needs version 1.0.8 of Tactics Ogre: Reborn on Steam. This is another version.", name);
        break;
    case SA_CHANGED:
        swprintf(text, room, L"%ls needs the game's original files. These have been changed by another mod or by a project from the editor:\n\n%ls\n"
                 L"To get the originals back, use \"Restore originals\" in the editor. Or in Steam: right-click the game, Properties, Installed Files, "
                 L"\"Verify integrity of game files\".", name, list);
        break;
    case SA_LIST:
        swprintf(text, room, L"%ls cannot use the game's file list (Data/FileTable.bin). Another mod has changed it.\n\n"
                 L"In Steam: right-click the game, Properties, Installed Files, \"Verify integrity of game files\".", name);
        break;
    case SA_NEWER:
        swprintf(text, room, L"The files of this mod do not belong together. Extract the whole zip into the game's folder again and replace all files.");
        break;
    case SA_FULL:
        swprintf(text, room, L"There is not enough free space for the files of %ls. They go into this folder:\n\n%lsStandalone", name, sa.home);
        break;
    case SA_UNWRITTEN:
        swprintf(text, room, L"The files of %ls could not be written (Windows error %ld). They go into this folder:\n\n%lsStandalone", name, p->error_code, sa.home);
        break;
    case SA_NO_MEMORY:
        swprintf(text, room, L"There is not enough free memory to prepare %ls. Close other programs and try again.", name);
        break;
    default:
        swprintf(text, room, L"%ls is damaged. Download it again and extract the whole zip into the game's folder.", name);
    }
    text[room - 1] = 0;
    wcsncat(text, L"\n\nThe game starts without the mod.", room - wcslen(text) - 1);
    SA_SHOW(text, p->title[0] ? p->title : L"Tactics Ogre: Reborn");
}

/* ---- the start ---- */
static BOOL CALLBACK sa_begin(PINIT_ONCE once, PVOID unused, PVOID *context) {
    static const char *const words[] = {"", "no memory", "damaged package", "newer package", "changed originals", "file list", "disk full", "not written", "game version"};
    SaPackage *p = &sa.package;
    wchar_t path[SA_PATH], list[1200] = L"";
    uint8_t key[40], *data, *table = NULL;
    size_t size = 0, table_size = 0;
    int ok = 0, made = 0;
    (void)once; (void)unused; (void)context;
    HANDLE alone = CreateMutexW(NULL, FALSE, L"Local\\TOR standalone project");      /* a game started twice */
    if (alone) WaitForSingleObject(alone, INFINITE);
    const ULONGLONG start = GetTickCount64();
    data = sa_path(path, SA_PACKAGE, NULL) ? sa_read(path, &size) : NULL;
    ok = data ? sa_open(p, data, size) : sa_fail(p, SA_DAMAGED);
    if (ok && !sa.right_version) ok = sa_fail(p, SA_VERSION);
    if (ok) {
        table = sa_read_original("FileTable.bin", &table_size);
        ok = table ? sa_sha1(data, size, key) && sa_sha1(table, table_size, key + 20) : sa_fail(p, SA_LIST);
        key[0] ^= SA_BUILDER;
    }
    if (ok && !sa_all_there(p, key)) {
        sa_progress_start(p->title);
        ok = sa_check_originals(p, list, sizeof list / sizeof *list);
        made = ok && sa_build(p, key, table, table_size);
        if (ok && !made) sa_clear();                            /* nothing half finished stays, and the space is free again */
        ok = made;
        sa_progress_end();
    }
    free(table);
    snprintf(sa.note, sizeof sa.note, "Standalone project: %ls %ls, %d files, %s in %llu ms. %s%s\r\n", p->title, p->version, p->files - p->helpers,
             made ? "made" : "checked", (unsigned long long)(GetTickCount64() - start), ok ? "Ready." : "Not used: ", ok ? "" : words[p->error]);
    if (!ok) {
        sa.givens = 0;
        if (!p->error) sa_fail(p, SA_NO_MEMORY);
        if (alone) { ReleaseMutex(alone); CloseHandle(alone); alone = NULL; }
        sa_say(p, list);
    }
    sa_close(p);
    if (alone) { ReleaseMutex(alone); CloseHandle(alone); }
    InterlockedExchange(&sa.state, ok ? STANDALONE_READY : STANDALONE_FAILED);
    return TRUE;
}
int standalone_begin(void) {
    if (!sa.wanted) return STANDALONE_NONE;
    if (!sa.state) InitOnceExecuteOnce(&sa.once, sa_begin, NULL, NULL);
    return (int)sa.state;
}
const char *standalone_note(void) { return sa.note; }
void standalone_attach(HMODULE module) {
    wchar_t path[SA_PATH + 32];
    const DWORD n = GetModuleFileNameW(module, path, SA_PATH);
    wchar_t *name = n && n < SA_PATH ? wcsrchr(path, L'\\') : NULL;
    if (!name) return;
    name[1] = 0;
    wcscpy(sa.home, path);
    wcscpy(name + 1, SA_PACKAGE);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    wcscpy(name + 1, L"Tactics Ogre Reborn.exe");
    wchar_t program[SA_PATH];
    if (!GetModuleFileNameW(NULL, program, SA_PATH) || _wcsicmp(program, path)) return;
    WideCharToMultiByte(CP_ACP, 0, sa.home, -1, sa.narrow[0], SA_PATH, NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, sa.home, -1, sa.narrow[1], SA_PATH, NULL, NULL);
    uint8_t *base = (uint8_t *)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS64 *nt = (void *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    sa.right_version = nt->FileHeader.TimeDateStamp == MM_TIMESTAMP && nt->OptionalHeader.SizeOfImage == MM_IMAGE_SIZE;
    static const SaSwap game[] = {{"_fsopen", (void *)sa_open_file, (void **)&sa_real_open}, {"_stat64i32", (void *)sa_size_of, (void **)&sa_real_stat},
                                  {"_access", (void *)sa_is_there, (void **)&sa_real_access}};
    static const SaSwap own[] = {{"CreateFileW", (void *)sa_create, (void **)&sa_real_create}, {"GetModuleFileNameW", (void *)sa_module, (void **)&sa_real_module}};
    sa.right_version = sa.right_version && sa_take_over((uint8_t *)module, own, 2) && sa_take_over(base, game, 3);
    sa.wanted = 1;
}
