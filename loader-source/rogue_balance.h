#ifndef ROGUE_BALANCE_H
#define ROGUE_BALANCE_H
#include <stdint.h>

static struct {
    unsigned chance[10];
    int dex_per_point, dex_limit;
    unsigned goth_per_level, trap_level_damage, trap_dex_percent, trap_damage_cap;
    int trap_height;
    unsigned detect_radius;
} rogue_balance = {{43, 30, 35, 37, 39, 41, 42, 33, 44, 45},
                   8, 15, 100, 4, 150, 9999, 3, 128};

/* The stock role indices are shared by the forecast and the committed roll. */
static inline int steal_hit_percent(int role, unsigned source_dex, unsigned target_dex) {
    if (role < 0 || (unsigned)role >= sizeof rogue_balance.chance / sizeof *rogue_balance.chance)
        return 0;
    int adjustment = ((int)source_dex - (int)target_dex) / rogue_balance.dex_per_point;
    if (adjustment < -rogue_balance.dex_limit) adjustment = -rogue_balance.dex_limit;
    if (adjustment > rogue_balance.dex_limit) adjustment = rogue_balance.dex_limit;
    const int chance = (int)rogue_balance.chance[role] + adjustment;
    if (chance < 0) return 0;
    return chance > 100 ? 100 : chance;
}

/* Save the final payload at placement so rewind and gear swaps keep it. */
static inline unsigned trap_scaled_payload(unsigned level, unsigned dex) {
    if (!level || level > 255 || dex > 65535) return 0;
    const unsigned damage = rogue_balance.trap_level_damage * level +
                            rogue_balance.trap_dex_percent * dex / 100;
    if (!damage) return 1;
    return damage > rogue_balance.trap_damage_cap ? rogue_balance.trap_damage_cap : damage;
}

#ifdef _WINDOWS_
static inline unsigned rogue_balance_value(const wchar_t *path, const wchar_t *key,
                                          unsigned fallback, unsigned minimum, unsigned maximum) {
    const unsigned amount = GetPrivateProfileIntW(L"Balance", key, fallback, path);
    return amount >= minimum && amount <= maximum ? amount : fallback;
}

static inline void read_rogue_balance(const wchar_t *path) {
    static const wchar_t *const keys[] = {L"steal", L"weapon", L"armor", L"shield", L"helmet",
                                          L"gauntlet", L"boots", L"accessory", L"loot", L"gold"};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; ++i)
        rogue_balance.chance[i] = rogue_balance_value(path, keys[i], rogue_balance.chance[i], 0, 100);
    rogue_balance.dex_per_point = rogue_balance_value(path, L"dexPerPoint", 8, 1, 1000);
    rogue_balance.dex_limit = rogue_balance_value(path, L"dexLimit", 15, 0, 100);
    rogue_balance.goth_per_level = rogue_balance_value(path, L"gothPerLevel", 100, 0, 99999);
    rogue_balance.trap_level_damage = rogue_balance_value(path, L"trapLevelDamage", 4, 0, 999);
    rogue_balance.trap_dex_percent = rogue_balance_value(path, L"trapDexPercent", 150, 0, 1000);
    rogue_balance.trap_damage_cap = rogue_balance_value(path, L"trapDamageCap", 9999, 1, 9999);
    rogue_balance.trap_height = rogue_balance_value(path, L"trapHeight", 3, 0, 31);
    rogue_balance.detect_radius = rogue_balance_value(path, L"detectRadius", 128, 0, 128);
}
#endif
#endif
