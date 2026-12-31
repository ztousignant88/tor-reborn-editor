/* One Shot Each: every soldier of ours gets one orb for one battle. The game keeps one number for each kind of thing, and what
 * somebody carries is part of it; a thrown orb lowers it. So the Palace adds its orbs to that number, puts them into the
 * soldiers' bags, and afterwards takes back whatever is there beyond our own. What was in the bag before comes back.
 * All of it is in the save, in case one is made meanwhile. Part of rush_hall.h; game thread, never while a battle is on. */
#ifndef RUSH_LOAN_H
#define RUSH_LOAN_H
_Static_assert(FD_ORB_KINDS <= sizeof pd.stock, "one number for each kind of orb");
static void lo_set(unsigned id, unsigned count) { ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x31fbd0))(mm_base + RUSH_PARTY, id, count); }
static uint8_t *lo_bag(unsigned place) { uint8_t *s = mm_base + RUSH_ARMY + place * RUSH_SOLDIER; return place < RUSH_PLACES && s[0] ? s + 0x40 + 0x104 : NULL; }
static unsigned lo_carried(unsigned id) {
    unsigned n = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) { const uint8_t *bag = lo_bag(i); for (unsigned k = 0; bag && k < 4; ++k) n += rv_u16(bag + 2 * k) == id; }
    return n;
}
static void lo_lend(const RushCard *card) {
    unsigned n = 0;
    for (unsigned k = 0; k < FD_ORB_KINDS; ++k) pd.stock[k] = (uint8_t)min(rg_owned(FD_ORB + k), 99u);
    for (unsigned i = 0; i < RUSH_PLACES && n < PD_LOANS; ++i) {
        uint8_t *bag = lo_bag(i);
        unsigned slot = 0;
        if (!bag) continue;
        while (slot < 3 && rv_u16(bag + 2 * slot)) ++slot;
        const uint16_t orb = (uint16_t)fd_orb_of(card, n + 1);
        pd.loan[n].place = (uint8_t)i; pd.loan[n].slot = (uint8_t)slot; pd.loan[n].orb = orb;
        memcpy(&pd.loan[n].had, bag + 2 * slot, 2);
        rg_give(orb, 1);
        memcpy(bag + 2 * slot, &orb, 2);
        ++n;
    }
    rush_log("Rush: %u orbs are lent to our soldiers.", n);
}
static unsigned wp_earned_orb(void);
/* Takes everything back. left: for each kind, how many were not thrown (those of soldiers who stayed at home not counted). */
static void lo_back(uint8_t left[FD_ORB_KINDS]) {
    unsigned n = 0;
    if (left) memset(left, 0, FD_ORB_KINDS);
    if (!pd.loan[0].orb) return;
    for (unsigned i = 0; i < PD_LOANS && pd.loan[i].orb; ++i) {
        uint8_t *bag = lo_bag(pd.loan[i].place);
        const uint16_t none = 0;
        ++n;
        if (!bag || pd.loan[i].slot > 3 || rv_u16(bag + 2 * pd.loan[i].slot) != pd.loan[i].orb) continue;
        memcpy(bag + 2 * pd.loan[i].slot, &none, 2);
        if (pd.loan[i].had && lo_carried(pd.loan[i].had) < rg_owned(pd.loan[i].had)) memcpy(bag + 2 * pd.loan[i].slot, &pd.loan[i].had, 2);
    }
    for (unsigned k = 0; k < FD_ORB_KINDS; ++k) {
        /* On victory the game pays completed objectives before the Palace takes back its loans.
         * Keep that copy separate from unused loans. Never grant an extra item here. */
        const unsigned id = FD_ORB + k, own = pd.stock[k] + (left && wp_earned_orb() == id), now = rg_owned(id);
        unsigned lent = 0, home = 0;
        for (unsigned i = 0; i < PD_LOANS; ++i) if (pd.loan[i].orb == id) { ++lent; home += pf.stayed >> i & 1; }
        if (!lent) continue;
        if (left && now > own + home) left[k] = (uint8_t)min(now - own - home, lent - min(home, lent));
        if (now > own) lo_set(id, own);
        for (unsigned i = 0; i < RUSH_PLACES && lo_carried(id) > min(now, own); ++i) {                 /* moved to another bag meanwhile */
            uint8_t *bag = lo_bag(i);
            for (unsigned s = 0; bag && s < 4 && lo_carried(id) > min(now, own); ++s) if (rv_u16(bag + 2 * s) == id) memset(bag + 2 * s, 0, 2);
        }
    }
    memset(pd.loan, 0, sizeof pd.loan);
    memset(pd.stock, 0, sizeof pd.stock);
    rush_log("Rush: the orbs of %u soldiers go back to the Palace.", n);
}
/* No bag holds an orb that is not ours. */
static void lo_tidy(void) {
    for (unsigned k = 0; k < FD_ORB_KINDS; ++k)
        for (unsigned i = 0; i < RUSH_PLACES; ++i) {
            uint8_t *bag = lo_bag(i);
            for (unsigned s = 0; bag && s < 4; ++s) if (rv_u16(bag + 2 * s) == FD_ORB + k && lo_carried(FD_ORB + k) > rg_owned(FD_ORB + k)) memset(bag + 2 * s, 0, 2);
        }
}
/* With the first turn it is known who came along. */
static void lo_seen(const uint8_t *pool) {
    pf.stayed = 0;
    for (unsigned i = 0; i < PD_LOANS && pd.loan[i].orb; ++i) {
        int here = 0;
        for (unsigned k = 0; k < min(battle_capacity_unit_count(), 256u) && !here; ++k) {
            const uint8_t *u = pool + k * VS_UNIT_STRIDE;
            here = u[0x10] && u[VS_UNIT_SLOT] == k && u[VS_CHARACTER + 0x50] == 1 && u[VS_CHARACTER + 0x51] == pd.loan[i].place;
        }
        if (!here) pf.stayed |= 1u << i;
    }
}
#endif
