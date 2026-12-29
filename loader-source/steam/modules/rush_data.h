/* Reads rush-mode.dat: our own numbers, and where in the game's files the rest
 * is. Every table is checked before anything points at it. */
#ifndef RUSH_DATA_H
#define RUSH_DATA_H
#include "rush_body.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
RushData rush_data;
wchar_t rush_home[MAX_PATH * 2];
static const uint8_t *rd_section(const uint8_t *file, unsigned size, const char *tag, unsigned stride, unsigned *count) {
    uint32_t sections;
    memcpy(&sections, file + 8, 4);
    for (unsigned i = 0; i < sections; ++i) {
        const uint8_t *e = file + 16 + 16 * i;
        uint32_t at, bytes, rows;
        if (memcmp(e, tag, 4)) continue;
        memcpy(&at, e + 4, 4); memcpy(&bytes, e + 8, 4); memcpy(&rows, e + 12, 4);
        if (at > size || bytes > size - at || !rows || (stride && (uint64_t)rows * stride != bytes)) return NULL;
        *count = stride ? rows : bytes;
        return file + at;
    }
    return NULL;
}
static uint32_t rd_crc(const uint8_t *p, size_t n) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t v = i;
            for (int k = 0; k < 8; ++k) v = v >> 1 ^ (v & 1 ? 0xedb88320u : 0);
            table[i] = v;
        }
    uint32_t v = ~0u;
    while (n--) v = table[(v ^ *p++) & 255] ^ v >> 8;
    return ~v;
}
static uint32_t rl_crc(const uint8_t *p, size_t n) { return rd_crc(p, n); }
static int rush_load(const wchar_t *path) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER size = {0};
    DWORD got = 0;
    uint8_t *file = NULL;
    int ok = GetFileSizeEx(h, &size) && size.QuadPart > 1024 && size.QuadPart < 64 << 20;
    const unsigned n = (unsigned)size.QuadPart;
    ok = ok && (file = malloc(n)) && ReadFile(h, file, n, &got, NULL) && got == n && !memcmp(file, "RUSHDAT1", 8);
    CloseHandle(h);
    uint32_t sections = 0, crc = 0;
    if (ok) { memcpy(&sections, file + 8, 4); memcpy(&crc, file + 12, 4); }
    ok = ok && sections <= 64 && rd_crc(file + 16, n - 16) == crc;
    RushData d = {0};
#define RD(place, tag, count) (place = (const void *)rd_section(file, n, tag, sizeof *place, &count))
    ok = ok && RD(d.maps, "MAPS", d.n_maps) && RD(d.starts, "STRT", d.n_starts) && RD(d.goals, "OBJS", d.n_goals) && RD(d.prizes, "PRIZ", d.n_prizes) &&
         (d.groups = rd_section(file, n, "GRUP", 14, &d.n_groups)) && d.n_goals < 256 && d.n_prizes < 256 &&
         RD(rl_ref.foes, "FOES", rl_ref.n_foes) && RD(rl_ref.heroes, "HERO", rl_ref.n_heroes) && RD(rl_ref.icons, "ICON", rl_ref.n_icons) &&
         RD(rl_ref.pieces, "TEXT", rl_ref.n_pieces) && RD(rl_ref.own, "WORD", rl_ref.n_own) &&
         RD(d.pool, "POOL", d.n_pool) && RD(d.rules, "RULE", d.n_rules) && RD(d.late, "LATE", d.n_late) && d.n_pool == rl_ref.n_heroes;
    unsigned walk = 0, spots = 0, stand = 0;
    ok = ok && (d.stand = rd_section(file, n, "GRND", 128, &stand)) && stand == d.n_maps && RD(d.armies, "FOLK", d.n_armies) && RD(d.forms, "FORM", d.n_forms);
    unsigned companies = 0;
    ok = ok && RD(rl_ref.leads, "LEAD", rl_ref.n_leads) && RD(d.lead_armies, "LEDA", companies) && companies == rl_ref.n_leads && companies <= RUSH_LEADERS;
    unsigned yields = 0;
    ok = ok && RD(d.yields, "YILD", yields) && yields == rl_ref.n_leads;
    ok = ok && (d.rival_walk = rd_section(file, n, "RVMP", 256, &walk)) && walk == d.n_maps && RD(d.rival_spots, "RVST", spots) && spots == d.n_starts &&
         RD(d.rival_groups, "RVGR", d.n_rival_bytes) && RD(d.rival_kinds, "RVKN", d.n_rival_kinds) && RD(d.rival_donors, "RVDN", d.n_rival_donors);
#undef RD
    for (unsigned i = 0; ok && i < d.n_maps; ++i)
        ok = d.maps[i].starts && d.maps[i].first + d.maps[i].starts <= d.n_starts && !d.maps[i].file[23];
    for (unsigned i = 0; ok && i < d.n_starts; ++i) ok = d.starts[i].side < 4 && d.starts[i].size < 9 && d.starts[i].tiles <= RUSH_FOES;
    for (unsigned i = 0; ok && i < d.n_pool; ++i) ok = d.pool[i].tier >= 1 && d.pool[i].tier <= 5 && d.pool[i].number <= RUSH_PEOPLE && d.pool[i].group < 32 + 224 * (d.pool[i].kind == 2);
    while (ok && d.n_roll < d.n_pool && !d.pool[d.n_roll].more) ++d.n_roll;
    for (d.n_more = d.n_roll; ok && d.n_more < d.n_pool && d.pool[d.n_more].more; ++d.n_more) ok = d.pool[d.n_more].more == 1 && d.pool[d.n_more].kind == 1 && !d.pool[d.n_more].number;      /* the upgraded classes */
    for (unsigned i = 0; ok && i < d.n_more; ++i) ok = d.pool[i].tier <= 4;
    for (unsigned i = d.n_more; ok && i < d.n_pool; ++i) ok = !d.pool[i].more && d.pool[i].kind == 2 && d.pool[i].number && d.pool[i].tier >= 4;      /* the bosses come last */
    for (unsigned i = 0; ok && i < d.n_rules; ++i) ok = d.rules[i].only <= RUSH_PEOPLE;
    for (unsigned i = 0; ok && i < d.n_armies; ++i) ok = d.armies[i].map < d.n_maps && d.armies[i].kinds && d.armies[i].kinds <= 16;
    for (unsigned i = 0; ok && i < rl_ref.n_leads; ++i) ok = d.lead_armies[i].kinds <= 16 && d.yields[i].hero <= d.n_roll && d.yields[i].tier <= 4;
    for (unsigned i = 0; ok && i < d.n_forms; ++i) {
        const RushForm *f = d.forms + i;
        ok = f->n && f->n <= 16 && f->role[0] + f->role[1] + f->role[2] + f->role[3] == f->n;
    }
    if (!ok) { free(file); return 0; }
    wcsncpy(rush_home, path, MAX_PATH * 2 - 1);
    if (wcsrchr(rush_home, L'\\')) wcsrchr(rush_home, L'\\')[1] = 0;
    else rush_home[0] = 0;
    rush_data = d;
    return 1;
}
#endif
