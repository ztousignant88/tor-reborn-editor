#ifndef THROW_FINISHER_BALANCE_H
#define THROW_FINISHER_BALANCE_H

static unsigned throw_ammo_per_unit[4] = {1, 1, 1, 1};
static unsigned throw_triple_limit = 3, throw_rain_limit = 30;

static inline unsigned throw_ammo_unit(unsigned finisher) {
    return finisher >= 416 && finisher <= 419 ? throw_ammo_per_unit[finisher - 416] : 1;
}

static inline unsigned throw_finisher_count(unsigned finisher, unsigned stock) {
    const unsigned affordable = stock / throw_ammo_unit(finisher);
    const unsigned cap = finisher == 418 ? throw_triple_limit : finisher == 419 ? throw_rain_limit : 1;
    return affordable < cap ? affordable : cap;
}

static inline unsigned throw_ammo_cost(unsigned finisher, unsigned records) {
    return (finisher == 418 || finisher == 419 ? records : 1) * throw_ammo_unit(finisher);
}

static inline unsigned throw_balance_value(const wchar_t *path, const wchar_t *key, unsigned maximum) {
    const unsigned amount = GetPrivateProfileIntW(L"ThrowFinisherBalance", key, maximum, path);
    return amount && amount <= maximum ? amount : maximum;
}

static inline void throw_read_balance(const wchar_t *path) {
    static const wchar_t *const names[] = {L"explodingAmmo", L"thunderAmmo", L"tripleAmmo", L"rainAmmo"};
    for (unsigned i = 0; i < sizeof names / sizeof *names; ++i) {
        const unsigned quantity = GetPrivateProfileIntW(L"ThrowFinisherBalance", names[i], 1, path);
        throw_ammo_per_unit[i] = quantity && quantity <= 99 ? quantity : 1;
    }
    throw_triple_limit = throw_balance_value(path, L"tripleLimit", 3);
    throw_rain_limit = throw_balance_value(path, L"rainLimit", 30);
}
#endif
