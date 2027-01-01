/* What a challenge of the Palace does while the battle is fought: to a blow, after a kill, at the end of a turn, in the
 * thinking of the computer. rivals.c stands where the game counts damage, ends turns and weighs targets, and hands the
 * question on (rv_rush, see RvRush there). Everything else is seen to before each turn (rk_turn).
 *
 * rk_hit(), rk_scores(), rk_score(), rk_walks() and rk_throws() are asked by the previews and by the computer's thinking on
 * its own thread, about scratch copies of units too: they only read. The others belong to the game thread.
 * Part of rush_hall.h, after rush_field.h. */
#ifndef RUSH_RULES_H
#define RUSH_RULES_H
enum { RK_PHALANX = 11, RK_BERSERK = 14, RK_STRONG = 39, RK_NEAR = 2, RK_AI = 7, RK_CARDS = 24, RK_CARD_RULE = 216, RK_STORM = 5,
       RK_EDGE = 25, RK_KNOCK = 1000, RK_MOST = 256 };

static int rk_is(unsigned feat) { return pf.on && pf.on->feat == feat; }
static unsigned rk_units(void) { return min(battle_capacity_unit_count(), (unsigned)RK_MOST); }
static int rk_stands(const uint8_t *u, unsigned i) { return u[0x10] && u[VS_UNIT_SLOT] == i && rv_u16(u + 0x148); }
/* The kind of weapon behind a blow; a finishing move counts as its weapon. 0: magic, a stone, a fall. */
static unsigned rk_kind(const uint8_t *cmd) {
    int finisher = 0;
    if (!cmd) return 0;
    const RvCastScope scope = {.path = 1, .action = cmd[0], .id = (uint16_t)rv_u16(cmd + 2), .effect = (uint16_t)rv_u16(cmd + 6)};
    return rv_attack_family(&scope, &finisher);
}

/* ---- a blow ---- */
static int rk_hit(const uint8_t *actor, const uint8_t *target, const uint8_t *cmd, int amount) {
    const RushDare *d = pf.on;
    int percent = 100;
    if (!d || amount <= 0) return amount;
    if (d->feat == RX_LEARN) {
        const unsigned kind = pf.scar[target[VS_UNIT_SLOT]];
        if (kind && pd_dare(target + VS_CHARACTER) && rk_kind(cmd) == kind) percent -= RK_EDGE;
    } else if (d->feat == RX_ALONE) {
        if (pd_dare(actor + VS_CHARACTER) && rv_alone(actor)) percent += RK_EDGE;
        if (pd_dare(target + VS_CHARACTER) && rv_alone(target)) percent = percent * (100 - RK_EDGE) / 100;
    } else if (d->feat == RX_STORM && pf.storm && pd_dare(actor + VS_CHARACTER)) percent += RK_EDGE;
    return percent == 100 ? amount : max((int)(((int64_t)amount * percent + 50) / 100), 1);
}
static void rk_heal(uint8_t *u) {
    uint8_t *ch = u + VS_CHARACTER;
    const int gain = (int)(rv_u16(ch + 0x12e) + 3) / 4, got = u[VS_CONDITIONS] & 1 ? 0 : ((int (*)(uint8_t *, int))(mm_base + 0x334160))(ch, gain);
    if (got > 0) ((void (*)(uint8_t *, unsigned, int, unsigned, unsigned, unsigned))(mm_base + 0x2e9e90))(u, 2, got, 1, 0, 0);       /* the green number of the game */
    if (got > 0) ++pf.healed;
}
static void rk_called(wchar_t out[40], const uint8_t *u), rk_say(unsigned thing, const wchar_t *format, const wchar_t *a, const wchar_t *b);
#include "rush_last.h"
/* HP were lost in the real battle, by the hand of somebody else. */
static void rk_blow(uint8_t *target, uint8_t *actor, const uint8_t *cmd) {
    const RushDare *d = pf.on;
    pb_blow(target, actor);
    gl_slain(target, actor, cmd);
    if (!d) return;
    const int fell = !rv_u16(target + 0x148);
    if (d->feat == RX_LEARN && pd_dare(target + VS_CHARACTER)) { const unsigned kind = rk_kind(cmd); if (kind) pf.scar[target[VS_UNIT_SLOT]] = (uint8_t)kind; }
    if (d->feat == RX_REAPER && fell && rv_u16(actor + 0x148) && pd_dare(actor + VS_CHARACTER) && actor[0x188] != target[0x188]) rk_heal(actor);
    if (d->feat == RX_LUST && fell && rv_u16(actor + 0x148) && actor[0x188] != target[0x188]) le_hungry(actor);
}
/* Over the Edge: a weapon that hits pushes, for certain. The game itself asks first whether this unit can be pushed at all,
 * and finds the place where it lands. The chance stands at +6 of what it hands over; strength moves it by a few points. */
static void *rk_next_push;
static void *rk_push(void *work, void *dice, uint8_t *block, const uint8_t *cmd, void *actor, uint8_t *target) {
    const uint16_t sure = RK_KNOCK;
    if (rk_is(RX_CLIFFS) && cmd && cmd[0] == WEAPON_ACTION) memcpy(block + 6, &sure, 2);
    return ((void *(*)(void *, void *, uint8_t *, const uint8_t *, void *, uint8_t *))rk_next_push)(work, dice, block, cmd, actor, target);
}

/* ---- the end of a turn ---- */
static uint32_t rk_tile(const uint8_t *u) { return rv_u32(u + 0x14) + 1; }
static void rk_picked(const uint8_t *u) {
    if (!u || !rk_is(RX_DUG_IN) || u[VS_UNIT_SLOT] >= RK_MOST - 1) return;
    const unsigned turn = (u[VS_UNIT_SLOT] + 1u) << 8 | u[0x1df];
    if (turn == pf.stood) return;                              /* asked again in the middle of the same turn */
    pf.stood = turn;
    pf.stance[u[VS_UNIT_SLOT]] = rk_tile(u);
}
static void rk_end(uint8_t *battle, uint8_t *u, uint8_t *job) {
    const RushDare *d = pf.on;
    if (rk_is(RX_BURST)) le_gifts(battle, job);
    if (!d || !rv_u16(u + 0x148) || !pd_dare(u + VS_CHARACTER)) return;
    const unsigned i = u[VS_UNIT_SLOT];
    if (d->feat == RX_DUG_IN && i < RK_MOST - 1 && pf.stance[i] == rk_tile(u)) {
        ((void (*)(uint8_t *, unsigned, unsigned))(mm_base + 0x353fb0))(u + RV_BANK, RK_PHALANX, 1);
        ++pf.dug;
    } else if (d->feat == RX_LOBBER) {
        uint16_t bag[4];
        if (fk_bag(bag, u[VS_CHARACTER + 9], u[VS_CHARACTER + 0x4a], u[VS_CHARACTER + 0x4d])) memcpy(u + VS_CHARACTER + 0x104, bag, sizeof bag);
    }
}
/* How far somebody throws: the skill stands in a place where the game may not look for it. */
static unsigned rk_throws(const uint8_t *u, unsigned rank) { return rk_is(RX_LOBBER) && pd_dare(u + VS_CHARACTER) ? max(rank, rv_lobber_rank(u[VS_CHARACTER + 0x4a])) : rank; }
static int rk_walks(const uint8_t *ch) { return rk_is(RX_DROWNED) && pd_dare(ch) != NULL; }

/* ---- what the computer looks for ---- */
static int rk_scores(const uint8_t *actor) { return pf.on && !pf.on->both && (pf.on->feat == RX_HUNTER || pf.on->feat == RX_REAPER) && pd_dare(actor + VS_CHARACTER); }
static unsigned rk_score(const uint8_t *actor, const uint8_t *target, const uint8_t *cmd, int lethal) {
    (void)actor; (void)cmd;
    const uint8_t *ch = target + VS_CHARACTER;
    if (rk_is(RX_HUNTER)) return rv_role(ch[0x49]) & 12 ? 400 : 100;
    return lethal ? 500 : rv_u16(ch + 0x10) * 2u < rv_u16(ch + 0x12e) ? 200 : 100;
}

/* ---- names ---- */
static const char *rk_name(const uint8_t *ch) { return (pf.on || ev_is(EV_FALLEN)) && ch[0x50] == 2 && ch[8] == 2 && ch[9] < RUSH_FOES && pf.called[ch[9]][0] ? pf.called[ch[9]] : NULL; }
/* A shadow is the dark one of the two: the colours the game gives its upgraded soldiers go with every body. Whoever wears them anyway has the
 * ordinary ones of that body in this battle: 0 for everybody but the upgraded dragon, whose ordinary form has 1. */
enum { RK_DARK = 13, RK_DRAGON = 152 };
static int rk_colour(const uint8_t *ch) {
    if (!pf.on || pf.on->feat != RX_SHADOW || ch[0x50] != 2 || ch[8] != 2 || (ch[9] | 1u) >= RUSH_FOES || !pf.called[ch[9] | 1][0]) return -1;
    if (ch[9] & 1) return RK_DARK;
    return ((int (*)(const uint8_t *))(mm_base + 0x331920))(ch) == RK_DARK ? ch[0x49] == RK_DRAGON : -1;
}
/* The name on the panel, for a few words in the corner. */
static void rk_called(wchar_t out[40], const uint8_t *u) {
    const char *name = ((const char *(*)(const void *))COOP_ENGINE(0x332e10))(u + VS_CHARACTER);
    const char *own = rk_name(u + VS_CHARACTER);
    if (own) name = own;
    out[0] = 0;
    if (!name || !mm_readable(name, 1) || !MultiByteToWideChar(CP_UTF8, 0, name, -1, out, 40) || !out[0]) wcscpy(out, L"An enemy");
    out[39] = 0;
}
static void rk_say(unsigned thing, const wchar_t *format, const wchar_t *a, const wchar_t *b) {
    const RushThing none = {0}, shown = thing ? rg_thing(thing) : none;
    AcquireSRWLockExclusive(&rush_lock);
    RushPalace *h = &rush.ui.hall;
    h->tell = pf.on ? pf.on->number : ~0u;                   /* ~0: no challenge, only the words */
    ++h->tells;
    h->tell_thing = shown;
    swprintf(h->tell_line, 64, format, a, b);
    h->tell_line[63] = 0;
    h->tell_at = fd_when();
    ReleaseSRWLockExclusive(&rush_lock);
}

/* ---- before every turn ---- */
static uint8_t *rk_foe(uint8_t *pool, unsigned place) {
    for (unsigned i = 0; i < rk_units(); ++i) { uint8_t *u = pool + i * VS_UNIT_STRIDE; if (u[0x10] && u[VS_UNIT_SLOT] == i && u[VS_CHARACTER + 0x50] == 2 && u[VS_CHARACTER + 8] == 2 && u[VS_CHARACTER + 9] == place) return u; }
    return NULL;
}
static void rk_near(uint8_t *pool) {
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE;
        int close_ = 0;
        if (!rk_stands(u, i)) { pf.quick[i] = 0; continue; }
        if (!pd_dare(u + VS_CHARACTER)) continue;
        for (unsigned k = 0; k < rk_units() && !close_; ++k) {
            const uint8_t *o = pool + k * VS_UNIT_STRIDE;
            close_ = k != i && rk_stands(o, k) && o[0x188] == u[0x188] && rv_distance(rv_u32(u + 0x14), rv_u32(o + 0x14)) <= RK_NEAR;
        }
        const int is = starting_status_active(u + VS_CONDITIONS, FD_QUICK) != 0;
        if (close_ && !is) pf.quick[i] = rv_apply_mark(u, FD_QUICK) != 0;
        else if (!close_ && pf.quick[i]) { if (is) starting_status_remove_native(u + VS_CONDITIONS, FD_QUICK, u); pf.quick[i] = 0; }
    }
}
/* The game's own severe weather, held for the whole battle. */
static void rk_weather(uint8_t *battle) {
    pf.storm = rv_outdoors() != 0;
    if (!pf.storm) return;
    battle[0x1a08] = RK_STORM;
    if (mm_base[0xf2240d] != RK_STORM) ((void (*)(void *, unsigned, unsigned))(mm_base + 0x3219f0))(mm_base + 0xf22408, RK_STORM, 0);
}
/* Is this a free place somebody can walk on? */
static int rk_empty(const uint8_t *pool, uint32_t at) {
    for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; if (rk_stands(u, i) && rv_u32(u + 0x14) == at) return 0; }
    return 1;
}
static int rk_walk(unsigned q) { return rush_data.rival_walk[256 * rush.battle.map + q / 8] >> (q & 7) & 1; }
/* A place for a card: one of those this battlefield names for them, or anywhere somebody can walk; never under a unit. On a small battlefield the
 * dice may miss every time: then the next free place from anywhere.
 * The game's own roll writes eight bytes: the place and how likely it was. */
static int rk_place(uint8_t *battle, uint32_t *tile) {
    const uint8_t *pool = rv_units(battle);
    uint8_t *board = rv_ptr(battle + 0x1b70);
    for (unsigned t = 0; pool && t < 48; ++t) {
        uint32_t at[2] = {~0u, 0};
        pd_roll(1);
        uint32_t seed = pd.dice;
        if (t < 8 && board) ((void *(*)(void *, void *, void *, uint32_t *))(mm_base + 0x471620))(battle + 0x3908, at, board, &seed);
        if (at[0] & 0x80008000u) {
            const unsigned q = pd_roll(1024);
            if (!rk_walk(q)) continue;
            at[0] = ra_xy(q);
        }
        if (rk_empty(pool, at[0])) { *tile = at[0]; return 1; }
    }
    for (unsigned i = 0, from = pd_roll(1024); pool && i < 1024; ++i) {
        const unsigned q = (from + i) % 1024;
        if (rk_walk(q) && rk_empty(pool, ra_xy(q))) { *tile = ra_xy(q); return 1; }
    }
    return 0;
}
/* Buff cards on free places, like the ones the game drops. This battlefield's own number of them is lifted meanwhile;
 * the game has places for thirty. */
static unsigned rk_rain(uint8_t *battle, unsigned n) {
    static const uint8_t kind[] = {0, 0, 1, 1, 2, 2, 12, 14};
    uint8_t *list = rv_ptr(battle + 0x1b50), *stage = rv_ptr(mm_base + 0xe71f50 + 0x1da78);
    if (!list || re_cards_off || !(battle[0x20] & 1) || (stage && (!mm_readable(stage, 0xd8) || stage[0xc7]))) return 0;
    uint8_t *most = stage ? stage + 0xd0 : re_row(0xd68400, 4, RK_CARD_RULE), was;
    const uint8_t more = RK_CARDS;
    unsigned put = 0;
    if (!most) return 0;
    was = *most;
    if (was < more && !mm_write(most, &more, 1)) return 0;
    for (unsigned i = 0; i < n; ++i) {
        uint32_t tile;
        if (!rk_place(battle, &tile)) break;
        put += ((unsigned (*)(void *, uint32_t, unsigned))(mm_base + 0x3adcb0))(list, tile, kind[pd_roll(sizeof kind)]) & 1;
    }
    if (was < more) mm_write(most, &was, 1);
    return put;
}
static void rk_grant(uint8_t *u, unsigned bank) { ((void (*)(uint8_t *, unsigned, unsigned))(mm_base + 0x353fb0))(u + RV_BANK, bank, 1); }
/* One of two sworn ones has fallen. */
static void rk_avenge(uint8_t *pool, unsigned place) {
    uint8_t *u = rk_foe(pool, place ^ 1);
    wchar_t name[40];
    if (!u || !rv_u16(u + 0x148)) return;
    rk_grant(u, RK_BERSERK);
    if (rv_apply_mark(u, RK_STRONG)) starting_status_pin(u + VS_CONDITIONS, RK_STRONG, starting_status_row(RK_STRONG));
    if (rv_apply_mark(u, FD_QUICK)) starting_status_pin(u + VS_CONDITIONS, FD_QUICK, starting_status_row(FD_QUICK));
    rk_called(name, u);
    rk_say(0, L"%ls goes berserk.", name, NULL);
    ++pf.avenged;
}
/* Its traits pass on to everybody who still stands. */
static void rk_inherit(uint8_t *pool, unsigned place) {
    unsigned heirs = 0;
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (!rk_stands(u, i) || !fd_enemy(u) || u[VS_CHARACTER + 9] >= RUSH_FOES || u[VS_CHARACTER + 9] == place) continue;
        uint8_t *has = pf.lent[u[VS_CHARACTER + 9]];
        for (unsigned k = 0; k < PL_MOST && pf.lent[place][k]; ++k) {
            unsigned at = 0;
            while (at < PL_MOST && has[at] && has[at] != pf.lent[place][k]) ++at;
            if (at < PL_MOST && !has[at]) has[at] = pf.lent[place][k];
        }
        pw_arrive(u, has, NULL, NULL);
        ++heirs;
    }
    const RushTrait *t = rush_trait(pf.lent[place][0]);
    if (heirs && t) rk_say(0, L"%ls passes to the others.", t->name, NULL);
}
/* Our soldiers do as they like. Orders can be given, but nobody can be taken by the hand. */
static unsigned rk_puppets(uint8_t *pool) {
    unsigned n = 0;
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (!rk_stands(u, i) || u[VS_CHARACTER + 0x50] != 1) continue;
        if (!u[CP_UNIT_AI]) u[CP_UNIT_AI] = pf.order[i] ? pf.order[i] : RK_AI;
        pf.order[i] = u[CP_UNIT_AI];
        ++n;
    }
    return n;
}
static void rk_turn(uint8_t *battle, uint8_t *pool, const RushDare *d, int first) {
    uint32_t here = 0;
    unsigned ours = 0;
    const uint8_t *one = NULL;
    for (unsigned i = 0; i < rk_units(); ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE, *ch = u + VS_CHARACTER;
        if (!rk_stands(u, i)) continue;
        if (ch[0x50] == 1) { ++ours; one = ch; }
        if (fd_enemy(u) && ch[9] < RUSH_FOES) here |= 1u << ch[9];
        if (first && pf.lends) pw_arrive(u, pl_lent(ch), &pf.lent_all, &pf.lent_there);
        if (first && d->feat == RX_ONE_EACH && ch[0x50] == 1) { const unsigned orb = fd_bag_orb(u); pf.mine[i] = (uint16_t)orb; pf.given += orb != 0; }
    }
    if (d->feat == RX_ONE_EACH && !first)
        for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; if (pf.mine[i] && u[0x10] && u[VS_UNIT_SLOT] == i && !fd_bag_orb(u)) pf.mine[i] = 0; }
    if (first && d->feat == RX_CHAMPION && ours == 1) pf.lone = pw_key(one);
    pf.ours = ours;
    const uint32_t gone = pf.here & ~here & ~pf.fell;
    pf.here |= here;
    pf.fell |= gone;
    for (unsigned k = 0; k < RUSH_FOES; ++k) {
        if (!(gone >> k & 1)) continue;
        pf.last_foe = k;
        if (d->feat == RX_KIN && !(pf.fell >> (k ^ 1) & 1)) rk_avenge(pool, k);
        else if (d->feat == RX_HEIRS) rk_inherit(pool, k);
        else if (d->feat == RX_SMITH && pf.arms[k]) { const RushThing t = rg_thing(pf.arms[k]); rk_say(pf.arms[k], L"%ls is yours.", t.name, NULL); }
    }
    if (d->feat == RX_BELL) rk_near(pool);
    else if (d->feat == RX_STORM) rk_weather(battle);
    else if (d->feat == RX_CARDS) pf.rained += rk_rain(battle, first ? RK_CARDS : 1 + pd_roll(2));
    else if (d->feat == RX_PUPPETS) pf.puppets = rk_puppets(pool);
    else if (d->feat == RX_BLOOD) le_bleed();
    else if (d->feat == RX_BURST) le_places(pool);
    else if (d->feat == RX_LUST) le_again(pool);
    else if (d->feat == RX_UNDEAD && first) le_curse(pool);
    else if (d->feat == RX_SLEEPER) le_doze(pool, first, pf.pieces != 0);
}

/* ---- is it really there? ---- */
static int rk_slot(const uint8_t *ch, unsigned from, unsigned to) {
    for (unsigned i = 0; i < es_slot_limit(ch); ++i) { const uint8_t *s = loadout_skill_at(ch, i); if (s && rv_u16(s) >= from && rv_u16(s) <= to) return 1; }
    return 0;
}
static int rk_shows(const uint8_t *u, const RushDare *d) {
    const uint8_t *ch = u + VS_CHARACTER;
    const unsigned at = ch[9];
    switch (d->feat) {
    case RX_BARELY: case RX_CHASM: return ((int (*)(const uint8_t *, uint16_t))(mm_base + 0x333730))(ch, 195) > 0;
    case RX_ARCHERS: return ((int (*)(const uint8_t *, uint16_t))(mm_base + 0x333730))(ch, 200) > 0;
    case RX_PAIRED: return rv_dual_wielding(ch);
    case RX_SMITH: return at < RUSH_FOES && pf.arms[at] && (rv_u16(ch + 0x54) == pf.arms[at] || rv_u16(ch + 0x56) == pf.arms[at]);
    case RX_BREATH: return rk_slot(ch, FK_BREATH, FK_BREATH + 1);
    case RX_LOBBER: return rk_slot(ch, 779, 782);
    case RX_DROWNED: return rk_slot(ch, fk_water[0], fk_water[0]) || rk_slot(ch, fk_water[1], fk_water[1]) || rk_slot(ch, fk_water[2], fk_water[2]) || rk_slot(ch, fk_water[3], fk_water[3]);
    case RX_MIRROR: return at < rush_data.n_own && rv_u16(ch) == rv_u16(rush_data.own[at].row + 2);
    case RX_SHADOW: case RX_KIN: return at < rush.battle.foes;
    case RX_UNDEAD: return le_is_undead(ch);
    default: return 0;
    }
}
/* Units that show it; for a rule that no unit shows: 1. */
static unsigned rk_holds(const uint8_t *pool, const RushDare *d, unsigned holds) {
    unsigned n = 0;
    for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; n += rk_stands(u, i) && fd_enemy(u) && rk_shows(u, d); }
    if (d->feat == RX_UNDEAD) for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; n += rk_stands(u, i) && !fd_enemy(u) && le_is_undead(u + VS_CHARACTER); }
    switch (d->feat) {
    case RX_BARELY: case RX_ARCHERS: case RX_SMITH: case RX_BREATH: case RX_LOBBER: case RX_DROWNED: case RX_MIRROR: case RX_UNDEAD: return n;
    case RX_BLOOD: return le_blood.n ? holds : 0;
    case RX_SLEEPER: return pf.dragon == 1;
    case RX_GATE: return le_stage() && mm_readable(le_stage(), 230) && le_stage()[0x14] == LE_ENDLESS ? holds : 0;
    case RX_DEAD: return pf.risen;
    case RX_STRANGERS: {
        unsigned here = 0;
        for (unsigned i = 0; i < rk_units(); ++i) { const uint8_t *u = pool + i * VS_UNIT_STRIDE; if (!rk_stands(u, i) || u[VS_CHARACTER + 0x50] != 1) continue; if (le_guest(u + VS_CHARACTER) < 0) return 0; ++here; }
        return here;
    }
    case RX_PAIRED: return min(n, holds);
    case RX_CHASM: return lt_ready && lift_enabled ? n : 0;
    case RX_SHADOW: case RX_KIN: return n >= 2 ? n : 0;
    case RX_STORM: return pf.storm ? holds : 0;
    case RX_CARDS: return pf.rained;
    case RX_PUPPETS: return pf.puppets;
    case RX_CHAMPION: return pf.ours == 1;
    case RX_ONE_EACH: return pf.given ? pf.orbs + pf.given : 0;
    case RX_TRADE: case RX_HEIRS: case RX_LEGENDS: return pf.lent_there;
    case RX_GONE: { unsigned dead = 0; for (unsigned i = 0; i < RUSH_FOES; ++i) dead += pf.called[i][0] != 0; return dead + (rr.on && rv_live && !rv_pending.settled ? rv_pending.count : 0); }
    default: return holds;
    }
}

/* ---- around the battle ---- */
static void rk_begin(const RushDare *d) {
    if (d->feat == RX_PUPPETS) for (unsigned i = 0; i < RUSH_PLACES; ++i) pf.ai[i] = mm_base[RUSH_ARMY + i * RUSH_SOLDIER + 0x40 + 0xa0];
    if (d->feat == RX_UNDEAD) le_copy();
    if (d->feat == RX_STRANGERS && !le_hire()) { pf.on = NULL; rush_log("Rush: the strangers did not come. Your own army fights this battle; the prize is not lost."); }
    pf.changed = 1;
}
/* Nobody fights on their own any more who did not before. */
static void rk_free(void) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        uint8_t *ai = mm_base + RUSH_ARMY + i * RUSH_SOLDIER + 0x40 + 0xa0;
        if (pw_soldier(i) && !pf.ai[i] && *ai) *ai = 0;
    }
}
/* Everything that was lent for one battle goes back. Also when a save is loaded in the middle of it. */
static void rk_after(void) {
    if (!pf.changed) return;
    pf.changed = 0;
    pf.tame = 0;
    if (rk_is(RX_PUPPETS) || pf.puppets) { rk_free(); pf.tame = 1; }
    if (rk_is(RX_ONE_EACH)) pf.tame = 2;
    if (le_blood.n) le_stanch();
    pf.puppets = 0;
}
/* The army is at rest on the map. The game has copied everybody back from the battle by now, whatever the order was. */
static void rk_home(void) {
    if (pf.on) return;
    if (pf.tame & 1) rk_free();
    if (pf.tame & 2) lo_tidy();
    pf.tame = 0;
    le_return();
    le_keep.on = 0;
    le_lay();
    le_farewell(1);
}

/* ---- Help about one enemy ---- */
enum { PL_HELP = 0x5340 };
static int rk_speaks(const RushDare *d) { return d->feat == RX_HEIRS || d->feat == RX_LEGENDS || d->feat == RX_MIRROR || d->feat == RX_GONE || d->feat == RX_KIN || d->feat == RX_SHADOW || d->feat == RX_SMITH; }
static const char *rk_help(unsigned at) {
    static char texts[RUSH_FOES][720];
    static const char *const rank[RD_RANKS] = {"Dare", "Ordeal", "Nightmare"};
    const RushDare *d = pf.on;
    if (at >= RUSH_FOES || !d || !rk_speaks(d)) return NULL;
    char *out = texts[at];
    unsigned n = (unsigned)snprintf(out, sizeof *texts, "%s of the Palace  /  %ls", rank[d->rank], d->name);
    const uint8_t *has = pf.lent[at];
    unsigned many = 0;
    while (many < PL_MOST && has[many]) ++many;
    if (d->feat == RX_KIN || d->feat == RX_SHADOW) {
        uint8_t *pool = rv_primary(), *u = pool ? rk_foe(pool, at ^ 1) : NULL;
        wchar_t name[40] = L"";
        if (u) rk_called(name, d->feat == RX_SHADOW ? rk_foe(pool, at & ~1u) ? rk_foe(pool, at & ~1u) : u : u);
        if (d->feat == RX_SHADOW) n += (unsigned)snprintf(out + n, sizeof *texts - n, at & 1 ? "\xef\xa3\xbf\x80The shadow of %ls." : "\xef\xa3\xbf\x80This is %ls. The shadow stands close by.", name);
        else n += (unsigned)snprintf(out + n, sizeof *texts - n, u && rv_u16(u + 0x148) ? "\xef\xa3\xbf\x80Sworn kin: %ls." : "\xef\xa3\xbf\x80Their sworn kin %ls has fallen.", name);
        return out;
    }
    if (d->feat == RX_SMITH) { const RushThing t = rg_thing(pf.arms[at]); if (pf.arms[at]) snprintf(out + n, sizeof *texts - n, "\xef\xa3\xbf\x80""Fell them, and this is yours: %ls.", t.name); return out; }
    if (!many) { snprintf(out + n, sizeof *texts - n, "\xef\xa3\xbf\x80No traits."); return out; }
    if (many > 3) {                                           /* only their names, two or three in a line */
        unsigned line = 64;
        for (unsigned k = 0; k < many; ++k) {
            const RushTrait *t = rush_trait(has[k]);
            const unsigned size = t ? (unsigned)wcslen(t->name) + 2 : 0;
            if (!t || n + size + 8 >= sizeof *texts) continue;
            if (line + size > 62) { memcpy(out + n, "\xef\xa3\xbf\x80", 5); n += 4; line = 0; }
            n += (unsigned)snprintf(out + n, sizeof *texts - n, k + 1 < many ? "%ls, " : "%ls", t->name);
            line += size;
        }
        return out;
    }
    pw_describe(out, sizeof *texts, n, has);
    return out;
}
#endif
