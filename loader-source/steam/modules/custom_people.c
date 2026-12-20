/* Warren Report People entries for project characters (Steam 1.0.8).
 *
 * The editor writes custom-people.bin at Apply (backend/custom_people.py):
 * "TORPPL01", u32 count, then per entry u16 character sheet, u8 show
 * (0 = while the character is in the army, 1 = always), u8 0, u16 picture
 * key (0 = none, else a stock People picture), u16 0, and three u16-length
 * UTF-8 strings: list name, full name / age line, biography.
 *
 * Native People list (report root = *(exe+0xF32E20)):
 * - 0x48B540 fills it from WarrenReport.dat entry 3 (56-byte rows: +2 People
 *   id, +6 list order, +8 flag, +10 picture key, +44..55 filter groups).
 *   Root +0x42F0 last id, +0x42F4 count, +0x42F8 512 ids in list order,
 *   +0x46F8 512 positions (1-based), +0x5DF8 row pointer by id (ids 0-191;
 *   +0x63F8 is the age table pointer).
 * - Text: 0x489810 name (row), 0x489750 full name (id), 0x4898D0 biography
 *   (id). Read marks: 0x489830 new badge (id) and 0x488770 mark read (id)
 *   keep bits in the save next to other report categories, so entries added
 *   here keep no read state and show no "new" badge. 0x489CE0 runs the read
 *   tasks of a list position (kind 5), skipped for these entries.
 * - Picture key 0 skips both pictures (stock rows do this too, e.g. id 44).
 *   Byte +5 = 0 skips the age calculation (0x489590).
 *
 * Entries take report ids that no stock row uses, from 191 down, and are
 * appended after the stock list each time it is filled. The hooks patch the
 * functions themselves, so they also cover the Rivals journal's native
 * fallbacks. While the Rivals journal is open it owns ids 2-161 and never
 * calls these functions, and every hook checks that the id's row pointer is
 * still ours before answering.
 */
#define CP_FILE L"custom-people.bin"
enum { CP_MAX = 128, CP_IDS = 192, CP_ROW = 56, CP_ROOT = 0xF32E20,
       CP_ARMY = 0xEEE658, CP_STRIDE = 0x7E0, CP_UNITS = 105, CP_TEMPLATE = 0x40,
       CP_FILE_LIMIT = 1 << 20, CP_ORDER = 400 };
typedef struct { uint16_t sheet, picture; uint8_t always; const char *name, *full, *bio; } CpEntry;
static CpEntry cp_entries[CP_MAX];
static unsigned cp_count;
static uint8_t cp_rows[CP_MAX][CP_ROW];
static uint8_t cp_owner[CP_IDS];     /* entry + 1 for each report id handed out */
static void *cp_native[7];

static unsigned cp_u16(const void *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static unsigned cp_u32(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void cp_put16(void *p, unsigned v) { uint16_t x = (uint16_t)v; memcpy(p, &x, 2); }
static void cp_put32(void *p, unsigned v) { uint32_t x = v; memcpy(p, &x, 4); }
static uint8_t *cp_ptr(const void *p) { uint8_t *v; memcpy(&v, p, sizeof v); return v; }

static int cp_in_army(unsigned sheet) {
    const uint8_t *unit = mm_base + CP_ARMY;
    for (unsigned i = 0; i < CP_UNITS; i++, unit += CP_STRIDE)
        if (cp_u16(unit + CP_TEMPLATE) == sheet) return 1;
    return 0;
}

/* The entry behind a report id, only while the root still points at our row. */
static const CpEntry *cp_entry(const uint8_t *root, unsigned id) {
    if (id >= CP_IDS || !cp_owner[id] || !root) return NULL;
    unsigned e = cp_owner[id] - 1u;
    return cp_ptr(root + 0x5df8 + 8 * id) == cp_rows[e] ? &cp_entries[e] : NULL;
}

static void cp_populate(uint8_t *root) {
    ((void (*)(uint8_t *))cp_native[0])(root);
    memset(cp_owner, 0, sizeof cp_owner);
    if (!root || !mm_readable(root, 0x6404)) return;
    const uint8_t *table = cp_ptr(root + 0xc8);
    if (!table || !mm_readable(table, 16) || memcmp(table, "xlce", 4)) return;
    unsigned rows = cp_u32(table + 4), head = cp_u32(table + 8);
    if (cp_u32(table + 12) != CP_ROW || rows > 8192 || !mm_readable(table, head + (size_t)rows * CP_ROW)) return;
    uint8_t used[CP_IDS] = {1};
    for (unsigned i = 0; i < rows; i++) {
        unsigned id = cp_u16(table + head + i * CP_ROW + 2);
        if (id < CP_IDS) used[id] = 1;
    }
    unsigned count = cp_u32(root + 0x42f4), last = cp_u32(root + 0x42f0), next = CP_IDS - 1, shown = 0;
    if (count > 512) return;
    for (unsigned e = 0; e < cp_count && count < 512; e++) {
        const CpEntry *entry = &cp_entries[e];
        if (!entry->always && !cp_in_army(entry->sheet)) continue;
        while (next && (used[next] || cp_ptr(root + 0x5df8 + 8 * next))) next--;
        if (!next) { mm_log("Warren Report People: no free report ids left.\r\n"); break; }
        uint8_t *row = cp_rows[e];
        memset(row, 0, CP_ROW);
        cp_put16(row + 2, next);
        cp_put16(row + 6, CP_ORDER + e);
        cp_put16(row + 10, entry->picture);
        memset(row + 44, 1, 12);
        uint8_t *slot = row;
        memcpy(root + 0x5df8 + 8 * next, &slot, sizeof slot);
        cp_put16(root + 0x42f8 + 2 * count, next);
        cp_put16(root + 0x46f8 + 2 * count, count + 1);
        count++;
        if (next > last) last = next;
        cp_owner[next] = (uint8_t)(e + 1);
        used[next] = 1;
        next--;
        shown++;
    }
    cp_put32(root + 0x42f4, count);
    cp_put32(root + 0x42f0, last);
    if (shown) mm_log("Warren Report People: added project characters.\r\n");
}
static const char *cp_name(uint8_t *root, uint8_t *row) {
    for (unsigned e = 0; e < cp_count; e++)
        if (row == cp_rows[e] && cp_entry(root, cp_u16(row + 2))) return cp_entries[e].name;
    return ((const char *(*)(uint8_t *, uint8_t *))cp_native[1])(root, row);
}
static const char *cp_bio(uint8_t *root, int id) {
    const CpEntry *entry = cp_entry(root, (unsigned)id);
    return entry ? entry->bio : ((const char *(*)(uint8_t *, int))cp_native[2])(root, id);
}
static const char *cp_full(uint8_t *root, int id) {
    const CpEntry *entry = cp_entry(root, (unsigned)id);
    return entry ? entry->full : ((const char *(*)(uint8_t *, int))cp_native[3])(root, id);
}
static unsigned cp_badge(uint8_t *root, int id) {
    return cp_entry(root, (unsigned)id) ? 0 : ((unsigned (*)(uint8_t *, int))cp_native[4])(root, id);
}
static void cp_read(uint8_t *root, int id) {
    if (!cp_entry(root, (unsigned)id)) ((void (*)(uint8_t *, int))cp_native[5])(root, id);
}
static void cp_tasks(uint8_t *root, int kind, int index) {
    if (kind == 5 && (unsigned)index < 512 && root && cp_entry(root, cp_u16(root + 0x42f8 + 2 * index))) return;
    ((void (*)(uint8_t *, int, int))cp_native[6])(root, kind, index);
}

static int cp_text(const uint8_t *data, size_t size, size_t *at, char *out, size_t *used, size_t room, const char **text) {
    if (*at + 2 > size) return 0;
    unsigned n = cp_u16(data + *at);
    *at += 2;
    if (n > size - *at || *used + n + 1 > room) return 0;
    memcpy(out + *used, data + *at, n);
    out[*used + n] = 0;
    if (memchr(out + *used, 0, n)) return 0;
    *text = out + *used;
    *used += n + 1;
    *at += n;
    return 1;
}
static int cp_load(const wchar_t *config) {
    wchar_t path[32768];
    if (wcslen(config) >= sizeof path / sizeof *path) return 0;
    wcscpy(path, config);
    wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash || (size_t)(slash + 1 - path) + wcslen(CP_FILE) >= sizeof path / sizeof *path) return 0;
    wcscpy(slash + 1, CP_FILE);
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    uint8_t *data = HeapAlloc(GetProcessHeap(), 0, CP_FILE_LIMIT + 1);
    char *text = HeapAlloc(GetProcessHeap(), 0, CP_FILE_LIMIT);
    DWORD size = 0;
    int ok = data && text && ReadFile(file, data, CP_FILE_LIMIT + 1, &size, NULL) && size <= CP_FILE_LIMIT;
    CloseHandle(file);
    ok = ok && size >= 12 && !memcmp(data, "TORPPL01", 8) && cp_u32(data + 8) <= CP_MAX;
    size_t at = 12, used = 0;
    unsigned count = ok ? cp_u32(data + 8) : 0;
    for (unsigned i = 0; ok && i < count; i++) {
        CpEntry *e = &cp_entries[i];
        if (at + 8 > size) { ok = 0; break; }
        e->sheet = (uint16_t)cp_u16(data + at);
        e->always = data[at + 2] == 1;
        e->picture = (uint16_t)cp_u16(data + at + 4);
        at += 8;
        ok = e->sheet && data[at - 6] <= 1 &&
             cp_text(data, size, &at, text, &used, CP_FILE_LIMIT, &e->name) &&
             cp_text(data, size, &at, text, &used, CP_FILE_LIMIT, &e->full) &&
             cp_text(data, size, &at, text, &used, CP_FILE_LIMIT, &e->bio);
    }
    if (data) HeapFree(GetProcessHeap(), 0, data);
    if (!ok || at != size) {
        if (text) HeapFree(GetProcessHeap(), 0, text);
        memset(cp_entries, 0, sizeof cp_entries);
        return 0;
    }
    cp_count = count;
    return 1;
}

static void mm_install_custom_people(const wchar_t *config) {
    if (!GetPrivateProfileIntW(L"CustomPeople", L"Enabled", 0, config)) return;
    if (!cp_load(config)) { mm_log("Warren Report People: invalid custom-people.bin. Report unchanged.\r\n"); return; }
    if (!cp_count) return;
    static const struct { unsigned rva, length; const char *prologue; void *hook; } fn[] = {
        {0x48b540, 5, "\x48\x89\x5c\x24\x10", (void *)cp_populate},
        {0x489810, 7, "\x48\x8b\x81\xc8\x00\x00\x00", (void *)cp_name},
        {0x4898d0, 6, "\x48\x63\xc2\x45\x33\xc0", (void *)cp_bio},
        {0x489750, 6, "\x48\x63\xc2\x45\x33\xc0", (void *)cp_full},
        {0x489830, 5, "\x48\x89\x5c\x24\x08", (void *)cp_badge},
        {0x488770, 5, "\x48\x89\x5c\x24\x08", (void *)cp_read},
        {0x489ce0, 9, "\x40\x53\x48\x81\xec\xe0\x00\x00\x00", (void *)cp_tasks},
    };
    enum { COUNT = sizeof fn / sizeof *fn };
    for (unsigned i = 0; i < COUNT; i++)
        if (memcmp(mm_base + fn[i].rva, fn[i].prologue, fn[i].length)) {
            mm_log("Warren Report People: unexpected Steam function. Report unchanged.\r\n");
            return;
        }
    uint8_t *page = mm_near_page();
    if (!page) return;
    /* 16-byte relays to the hooks, then the trampolines (copied entry + jump back). */
    uint8_t *trampoline = page + 16 * COUNT;
    for (unsigned i = 0; i < COUNT; i++) {
        mm_abs_jump(page + 16 * i, fn[i].hook);
        memcpy(trampoline, mm_base + fn[i].rva, fn[i].length);
        mm_abs_jump(trampoline + fn[i].length, mm_base + fn[i].rva + fn[i].length);
        cp_native[i] = trampoline;
        trampoline += fn[i].length + 14;
    }
    FlushInstructionCache(GetCurrentProcess(), page, (SIZE_T)(trampoline - page));
    for (unsigned i = 0; i < COUNT; i++) {
        uint8_t patch[16];
        memset(patch, 0x90, sizeof patch);
        patch[0] = 0xe9;
        int32_t rel = (int32_t)((intptr_t)(page + 16 * i) - (intptr_t)(mm_base + fn[i].rva + 5));
        memcpy(patch + 1, &rel, 4);
        if (!mm_write(mm_base + fn[i].rva, patch, fn[i].length)) {
            while (i--) mm_write(mm_base + fn[i].rva, fn[i].prologue, fn[i].length);
            mm_log("Warren Report People: incomplete registration. Rolled back.\r\n");
            return;
        }
    }
    mm_log("Warren Report People: project character entries ready.\r\n");
}
