/* The Palace of the Dead in a run: what is kept in the save, and how the rule of a challenge gets onto the battlefield.
 *
 * After every victory three cards lie in the hall, one of each rank, never the same again before all of a rank were seen.
 * One can be sworn; it goes into the next battle and stays sworn until that battle is won. Then its prize waits.
 *
 * A rule is laid over a whole side (or both). Skills come the way a rival's traits do: the game asks for a unit's skills in
 * a few places, and rivals.c answers there; its hooks hand the question on (rv_rush). Automatic ones, which the game rolls
 * for, are certain here. Conditions are the game's own, held by starting_status.c. Units are seen to before the first turn
 * and whenever somebody new has come. If a rule is not in place then, it is switched off and logged; the prize stays.
 *
 * In the save: a block of its own behind the one of Rivals. Part of rush_run.h; game thread, except for pd_dare() and the
 * three answers to the game, which the computer's thinking asks from its own thread and which only read. */
#ifndef RUSH_HALL_H
#define RUSH_HALL_H
#include "rush_dare.h"
enum { PD_TAG = 0x31445052, PD_FOOT = 0x45434150, PD_VERSION = 1, PD_LOOSE = 96, PD_GRAVES = 24, PD_GOODS = RUSH_GOODS, PD_SOLDIER = 1, PD_RIVAL = 2 };
enum { PD_LOANS = 12, PL_MOST = 8 };                         /* PL_MOST: traits the Palace lends to one unit for one battle */
/* Somebody who fell for good in this run, one of ours or a rival. For challenges to come. */
typedef struct { uint32_t who; uint16_t sheet, skill[4]; uint8_t job, level, element, sex, what, battle, trait[8]; char name[32]; } PdGrave;
typedef struct { uint16_t gear[7], spell[4], bag[4]; } PdKit;                      /* what one of ours had on when they fell */
enum { LE_SIX = 6, LE_LEDGER = 66, LE_NIGHT = 6, LE_ROUNDS = 10 };      /* rush_last.h: strangers, kinds of things they bring, rounds until a dragon wakes, rounds to hold the gate */
/* The book of the army (rush_book.h). Battles are counted from 1; joined, ended: the last one that was fought then. Sites as in the book of the rivals. */
enum { PB_PAGES = 64 };
typedef struct {
    uint32_t who;                                            /* pw_key(); 0: an empty page */
    uint16_t battles, slain, rivals, downed, best, now;      /* best, now: slain in one battle, and in this one */
    uint16_t joined, joined_site, ended, ended_site, actor, face;
    uint8_t family, palette, job, level, sex, element, flags, fate, trait[4];
    char name[32], by[32];                                   /* by: whose blow it was */
} PbPage;
typedef struct { uint16_t kept, site; uint32_t down[8]; PbPage page[PB_PAGES]; } PbBook;      /* kept: the first battle it knows; down: enemies who lie on the ground */
/* The last battles, the newest first, and the bonus objectives of the whole run (rush_progress.h). of: PF_LEFT: not fought to its end. */
enum { PF_LAST = 8, PF_LEFT = 255 };
typedef struct { uint16_t met, of; uint8_t count, zero[3]; struct { uint16_t site; uint8_t met, of; } last[PF_LAST]; } PdFought;
typedef struct {
    uint32_t dice;
    uint16_t offer_at;                                       /* victories + 1 that these three cards belong to */
    uint8_t offer[RD_RANKS], looked;                         /* numbers of challenges; looked: the player has seen them */
    uint8_t sworn, due, pick[3], sworn_count, won_count;     /* for the next battle; beaten, its prize still waits, and what it is */
    uint8_t loose_count, graves, spare;
    uint32_t seen[RD_MOST / 32], beaten[RD_MOST / 32];
    uint8_t loose[PD_LOOSE];                                 /* traits won and not given to anybody yet */
    struct { uint32_t who; uint8_t trait[4]; } worn[RUSH_UNITS];     /* rush_worn.h */
    PdGrave grave[PD_GRAVES];
    /* The Chaos Gate (rush_gate.h). A save from before it ends here and has an empty one. */
    uint16_t altar_at;                                       /* victories + 1 that the altar belongs to */
    uint8_t altar[3], sold, was_free, news;                  /* three traits; one bit for each that is sold; not used any more (older saves can have bits here); something new waits */
    uint8_t forge[3], forge_rank;                            /* three became one, but the choice is still open */
    uint8_t spoil[4];                                        /* not used since 29 December 2026: traits of rivals who were gone for good */
    /* What else a prize can be. A save from before these ends here. */
    struct { uint16_t item; uint8_t count, zero; } goods[PD_GOODS];
    uint8_t set, farewells, room[2];                         /* set: PS_*; farewells: how many soldiers have left through the gate */
    /* An Even Trade, The Champion, One Shot Each. A save from before these ends here. */
    uint8_t trade[2], zero[2];                               /* the trait of our army for the next battle and the one of theirs */
    uint32_t lone;                                           /* the soldier the prize belongs to */
    struct { uint8_t place, slot; uint16_t orb, had; } loan[PD_LOANS];      /* an orb of the Palace in this soldier's bag, and what was there before */
    uint8_t stock[12];                                       /* so many orbs of each kind were our own before */
    /* An iron run (rush_iron.h). A save from before it ends here; in other runs all of it stays 0. */
    struct {
        uint8_t left, over, held, zero;                      /* battles that were not fought to the end; the run has ended; the three battles stay as they are */
        uint16_t at, army, level, spare;                     /* victories + 1 that the battles belong to; how large the army was and how high its level when they were rolled */
        uint32_t print;                                      /* of the lists the battles' numbers belong to */
        uint8_t bring[4];                                    /* how many could come along then */
        RushCard card[RUSH_CARDS];
        uint8_t end[2];
    } iron;
    /* The last of the challenges (rush_last.h). A save from before them ends here. */
    uint8_t undead[14], end[2];                              /* one bit for each army place: undead for this battle alone */
    PdKit kit[PD_GRAVES];                                    /* belongs to grave[] */
    struct {                                                 /* six borrowed soldiers, as long as they are here */
        uint16_t sheet[LE_SIX];
        uint8_t place[LE_SIX], trait[LE_SIX];                /* army places + 1 */
        uint8_t team, lined, zero[2];                        /* team stays: whom the next card of this kind lends */
        struct { uint16_t id; uint8_t lent, had; } item[LE_LEDGER];      /* what they brought, and how many of it were ours before */
        uint8_t line[240];                                   /* the saved line-ups, and which one is used */
        uint32_t page;
        uint8_t who[LE_SIX], told[3][50];                    /* what the story knows of its people: who these six are (0: nobody), and what it said about everybody before */
    } guest;
    /* Deneb's Emporium (rush_deneb.h). A save from before it ends here. */
    struct { uint16_t bought_at, spare; uint32_t packs; } stand;     /* victories + 1 when something was bought the last time; one bit for each pack of recipe books */
    /* What was on the table lately (rush_crowd.h). A save from before 25 December 2026, 4 o'clock, ends here. */
    PeDeck deck;
    /* The book of the army. A save from before 27 December 2026 ends here. */
    PbBook book;
    /* What has been fought. A save from before 28 December 2026, noon, ends here. */
    PdFought fought;
} PdHall;
enum { PS_PICK, PS_ALL, PS_GOODS, PS_BOTH };                 /* one of pick[], every trait on the challenge's list, goods for the bag, or everything in pick[] */
_Static_assert(sizeof(PdGrave) == 60, "a grave in the save");
_Static_assert(sizeof(PdHall) == 44 + 96 + 96 + 24 * 60 + 16 + 40 + 8 + 72 + 12 + 280 + 16 + 720 + 28 + 264 + 244 + 156 + 8 + 184 + 36 + 64 * 104 + 40 && sizeof(PdFought) == 40 && sizeof(RushCard) == 86, "the hall in the save");
static PdHall pd;
static PeDeck *pe_deck(void) { return &pd.deck; }
static struct {
    const RushDare *volatile on;                             /* the rule of the battle that is played now */
    int pain;                                                /* Pain Aura does something in this installation */
    int fresh, shown;                                        /* a battle was set up; its rule was announced */
    uint32_t done[256];                                      /* units that were seen to, by their place in the battle */
    unsigned units, holds;
    PdGrave army[RUSH_PLACES];                               /* our side before the battle */
    PdKit kit[RUSH_PLACES];
    uint32_t key[RUSH_PLACES];
    RvPerson cast[RV_CAST];
    unsigned mustered;
    /* Challenges with code of their own (rush_field.h). */
    unsigned pieces, turns, last, orbs, came_n, general;     /* the melting prize, our turns since its last piece; orbs not thrown yet; the general stands */
    uint64_t near_;                                          /* the general's own, by their place in the enemies' list */
    uint16_t orb[256];
    uint32_t came[RV_PARTY];
    const wchar_t *word;                                     /* what the main screen says after this battle */
    /* Who the enemies are, by their place on the list (rush_kin.h). */
    unsigned lends, lent_all, lent_there;                    /* traits are lent in this battle; how many, how many are in force */
    uint8_t lent[RUSH_FOES][PL_MOST], dealt[RUSH_FOES][PL_MOST], side[2][PL_MOST];     /* now, and before anything was inherited; the same for a whole side */
    char called[RUSH_FOES][32];                              /* names of their own */
    uint16_t arms[RUSH_FOES];                                /* the forged weapon each of them carries */
    /* What happens meanwhile (rush_rules.h). Arrays of 256: by the unit's place in the battle. */
    uint8_t scar[256], quick[256], order[256];               /* the kind of weapon that hit this one last; Quickened by a friend close by; how a puppet fights */
    uint16_t mine[256];                                      /* the orb each of ours still has */
    uint32_t stance[256], here, fell;                        /* where the turn began; enemies who were seen, and who have fallen */
    unsigned stood, last_foe, storm, rained, puppets, given, ours, healed, dug, avenged, raise, stayed;      /* raise: old rivals out of their graves; stayed: soldiers at home who have an orb */
    uint32_t lone;
    /* rush_last.h */
    uint32_t place[256];                                     /* where everybody stood when this turn began, + 1 */
    uint8_t eager[8];                                        /* who acts next: places in the battle + 1 */
    unsigned eager_n, again, bursts, burnt;
    unsigned dragon, dragon_hp, risen;                       /* 1 asleep, 2 awake; how many of our dead stand there */
    unsigned changed;                                        /* something of the game's is set for this battle and has to go back */
    uint8_t ai[RUSH_PLACES];
    unsigned tame;                                           /* look at the army once more when it is back on the map: 1 its orders, 2 its bags */
} pf;

/* ---- small things ---- */
static int pd_has(const uint32_t *set, unsigned number) { return number < RD_MOST && set[number / 32] >> (number & 31) & 1; }
static void pd_mark(uint32_t *set, unsigned number) { if (number < RD_MOST) set[number / 32] |= 1u << (number & 31); }
static unsigned pd_roll(unsigned n) {
    if (!pd.dice) pd.dice = (rush.seed ^ 0x5bd1e995u) | 1;
    pd.dice ^= pd.dice << 13; pd.dice ^= pd.dice >> 17; pd.dice ^= pd.dice << 5;
    return n ? pd.dice % n : 0;
}
#include "rush_worn.h"
static const RushDare *pd_dare(const uint8_t *ch);
static RushThing rg_thing(unsigned id);
static unsigned rg_owned(unsigned id);
static void rg_give(unsigned id, unsigned count);
static void lo_lend(const RushCard *card);
static int le_possible(const RushDare *d);
static void le_same(void);
static int le_guest(const uint8_t *ch);
static unsigned le_team(void);
static void le_raise(uint8_t *row, uint8_t *pair, unsigned i, unsigned level, unsigned who), le_fit(const RushDare *d, RushCard *card, const RushCard *others, unsigned n_others);
static int le_changes(const RushDare *d);
static int ev_is(unsigned what);
static void ev_turn(uint8_t *battle);
static int rr_writable(const uint8_t *p);
static void pb_blow(const uint8_t *target, const uint8_t *actor);
static void gl_slain(const uint8_t *target, const uint8_t *actor, const uint8_t *cmd), gl_turn(void);
static int el_little(uint8_t *node, const char *name);
#include "rush_kin.h"
#include "rush_field.h"
#include "rush_loan.h"
#include "rush_rules.h"
#include "rush_event.h"
#include "rush_book.h"
#include "rush_beast.h"
static void pd_clear(void) {
    memset(&pd, 0, sizeof pd);
    pf.on = NULL;
    pf.fresh = pf.shown = 0;
    pf.mustered = 0;
    pw.fresh = 0;
}
/* ---- the save ---- */
/* rush_quick.h: a battle that a save can take along. */
static size_t qs_append(uint8_t *base, size_t length, size_t capacity, int suspended);
static void qs_load(const uint8_t *data, size_t size);
static int qs_pending(void), qs_turn(uint8_t *battle), qs_picked(void);
static size_t pd_save(uint8_t *base, size_t length, size_t capacity) {
    const uint32_t data = sizeof pd + 12, head[4] = {PD_TAG, data + 4, PD_FOOT, 0};
    if (!rush_saves || !rush_run() || length < 80 || length > capacity || capacity - length < data + 20) return length;
    uint8_t *end = base + length - 16;
    if (rv_u32(end) != 0xffff || rv_u32(end + 8) != 0xdeadbeef) { rush_log("Rush: this save has an end we do not know. The Palace is not kept in it."); return length; }
    memmove(end + 20 + data, end, 16);
    memcpy(end, head, 16);
    const uint32_t version = PD_VERSION, bytes = sizeof pd, sum = rv_sum((const uint8_t *)&pd, sizeof pd);
    memcpy(end + 16, &version, 4); memcpy(end + 20, &bytes, 4); memcpy(end + 24, &pd, sizeof pd);
    memcpy(end + 24 + sizeof pd, &sum, 4);
    memcpy(end + 16 + data, head + 2, 4);
    return length + 20 + data;
}
static void pd_load(const uint8_t *data, size_t size) {
    const RushDare *was = pf.on;
    pd_clear();
    qs_load(data, size);
    if (!rush_saves || !data || size < 80) return;
    for (size_t at = 64; at + 16 <= size;) {
        const uint32_t tag = rv_u32(data + at), bytes = rv_u32(data + at + 4);
        if (tag == 0xffff || bytes < 4 || bytes > size - at - 16) break;
        const uint8_t *in = data + at + 16;
        if (tag == PD_TAG && bytes >= 16) {
            const uint32_t have = rv_u32(in + 4), all = min(have, (uint32_t)sizeof pd);
            if (!rv_u32(in) || have > bytes - 16 || rv_u32(in + 8 + have) != rv_sum(in + 8, have)) rush_log("Rush: the part of the Palace in this save is damaged. It begins anew.");
            else memcpy(&pd, in + 8, all);
            break;
        }
        at = (at + 16 + bytes + 3) & ~(size_t)3;
    }
    unsigned n = 0;
    for (unsigned i = 0; i < min(pd.loose_count, PD_LOOSE); ++i) if (rush_trait(pd.loose[i])) pd.loose[n++] = pd.loose[i];
    pd.loose_count = (uint8_t)n;
    for (unsigned k = 0; k < 3; ++k) { if (!rush_trait(pd.altar[k])) pd.altar_at = 0; if (!rush_trait(pd.forge[k])) pd.forge_rank = 0; }
    pd.graves = min(pd.graves, PD_GRAVES);
    pd.fought.count = min(pd.fought.count, PF_LAST);
    if (!rush_dare(pd.sworn)) pd.sworn = 0;
    if (pd.set > PS_BOTH) pd.set = PS_PICK;
    for (unsigned k = 0; k < 2; ++k) if (!rush_trait(pd.trade[k])) memset(pd.trade, 0, sizeof pd.trade);
    for (unsigned k = 0; k < PD_GOODS; ++k) if (!pd.goods[k].item || pd.goods[k].item >= 2000 || !pd.goods[k].count) { pd.goods[k].item = 0; pd.goods[k].count = 0; }
    if (!rush_dare(pd.due) || ((pd.set == PS_PICK || pd.set == PS_BOTH) && !rush_trait(pd.pick[0])) || (pd.set == PS_ALL && !rush_dare(pd.due)->list[0]) || (pd.set == PS_GOODS && !pd.goods[0].item)) pd.due = 0;
    for (unsigned k = 0; k < RD_RANKS; ++k) if (!rush_dare(pd.offer[k])) pd.offer_at = 0;
    if (was && rush.phase) {
        pf.on = rush_dare(pd.sworn);
        /* A suspended battle has its own saved counters, restored by qs_resume. */
        if (pf.on == was && !qs_pending()) fd_countdown(was, 1);
    }
    if (!pf.on || pf.on->feat != RX_UNDEAD) le_keep.on = 0;
    le_same();
    unsigned worn = 0;
    for (unsigned i = 0; i < RUSH_UNITS; ++i) for (unsigned k = 0; k < PW_PLACES; ++k) worn += pd.worn[i].trait[k] != 0;
    if (pd.sworn || pd.loose_count || worn || pd.graves) rush_log("Rush: Palace: challenge %u is sworn, %u traits are loose, %u are worn, %u have fallen.", pd.sworn, pd.loose_count, worn, pd.graves);
}

/* ---- the cards ---- */
/* Only what this installation can do. The table of skills is not there before the first save is read. */
static int pd_possible(const RushDare *d) {
    const EsTable skills = ssk_skills();
    if (d->status == 34 && !pf.pain) return 0;
    if (d->card && re_cards_off) return 0;
    if (!fd_possible(d)) return 0;
    for (unsigned i = 0; i < 3 && skills.rows && d->skill[i]; ++i) if (!ssk_grantable(ssk_skill_row(skills, d->skill[i]))) return 0;
    return 1;
}
/* What lies on the table: always a Dare and an Ordeal, the third is one of these two again or a Nightmare. At first every hand had one of
 * each, and then nobody had a reason to take anything but the Nightmare, whose traits are the best (the user, 26 December 2026).
 * PD_NIGHTS: in how many hands of a hundred there is a Nightmare. To be looked at again once the user has played it. */
enum { PD_NIGHTS = 33 };
static void pd_hand(uint8_t rank[RD_RANKS]) {
    const int night = pd_roll(100) < PD_NIGHTS || op_counts(OP_NIGHT);
    rank[0] = RD_DARE;
    rank[1] = night || pd_roll(2) ? RD_ORDEAL : RD_DARE;
    rank[2] = night ? RD_NIGHTMARE : RD_ORDEAL;
}
/* Card k of the hand. last: the hand before. */
static void pd_pull(unsigned k, unsigned rank, const uint8_t last[RD_RANKS]) {
    unsigned n = 0, pick = 0;
    for (unsigned again = 0; again < 3 && !n; ++again) {
        if (again) for (unsigned i = 0; i < RD_DARES; ++i) if (rush_dares[i].rank == rank) pd.seen[rush_dares[i].number / 32] &= ~(1u << (rush_dares[i].number & 31));
        for (unsigned i = 0; i < RD_DARES; ++i) {
            const RushDare *d = rush_dares + i;
            if (d->rank != rank || pd_has(pd.seen, d->number) || memchr(pd.offer, d->number, RD_RANKS) || (memchr(last, d->number, RD_RANKS) && again < 2) || !pd_possible(d)) continue;
            if (!pd_roll(++n)) pick = d->number;
        }
    }
    pd.offer[k] = (uint8_t)pick;
    pd_mark(pd.seen, pick);
}
/* The option was switched on when these cards lay there already: the Ordeal stays, and a Nightmare comes beside it. Only once, so
 * switching to and fro does not deal new cards. */
static void pd_night(void) {
    const uint8_t last[RD_RANKS] = {0};
    if (!op_counts(OP_NIGHT) || pd.sworn || !rush_dare(pd.offer[2]) || rush_dare(pd.offer[2])->rank == RD_NIGHTMARE) return;
    pd.offer[1] = pd.offer[2];
    pd_pull(2, RD_NIGHTMARE, last);
    pd.looked = 0;
    rush_log("Rush: a Nightmare joins the cards in the Palace: %u, %u, %u.", pd.offer[0], pd.offer[1], pd.offer[2]);
}
/* A card on the table that does not fit any more: the army has become too small for it, or the player has switched off what it needs.
 * Only this card is replaced, by one of its rank if there is any; the others stay. A challenge that is sworn is left alone. */
static void pd_mend(void) {
    const uint8_t last[RD_RANKS] = {0};
    for (unsigned k = 0; !pd.sworn && pd.offer_at && k < RD_RANKS; ++k) {
        const RushDare *d = rush_dare(pd.offer[k]);
        if (!d || pd_possible(d)) continue;
        pd.offer[k] = 0;
        for (unsigned rank = d->rank + 1u; rank-- && !pd.offer[k];) pd_pull(k, rank, last);
        if (!pd.offer[k]) { pd.offer[k] = d->number; continue; }
        pd.seen[d->number / 32] &= ~(1u << (d->number & 31));     /* it was never really on offer */
        pd.looked = 0;
        rush_log("Rush: challenge %u does not fit any more, %u takes its place in the Palace.", d->number, pd.offer[k]);
    }
}
static void pd_deal(const RushRecord *run) {
    uint8_t rank[RD_RANKS], last[RD_RANKS] = {0};
    if (!run) return;
    if (pd.offer_at == run->won + 1u) { pd_night(); return; }
    if (pd.offer_at) memcpy(last, pd.offer, sizeof last);
    memset(pd.offer, 0, sizeof pd.offer);
    pd_hand(rank);
    for (unsigned k = 0; k < RD_RANKS; ++k) pd_pull(k, rank[k], last);
    if (!rush_dare(pd.sworn) || rush_dare(pd.sworn)->feat != RX_STRANGERS) pd.guest.team = (uint8_t)(1 + pd_roll(RUSH_TEAMS));
    pd.offer_at = (uint16_t)(run->won + 1u);
    pd.looked = 0;
    rush_log("Rush: new cards in the Palace: %u, %u, %u.", pd.offer[0], pd.offer[1], pd.offer[2]);
}
static int pd_swear(unsigned k) {
    const RushDare *d = k < RD_RANKS ? rush_dare(pd.offer[k]) : NULL;
    if (!d || pd.sworn || !rush_run()) return 0;
    pd.sworn = d->number;
    pd.sworn_count = (uint8_t)min(pd.sworn_count + 1u, 255u);
    memset(pd.trade, 0, sizeof pd.trade);
    rush_log("Rush: challenge %u (%ls) is sworn.", d->number, d->name);
    return 1;
}
/* One of three to choose from, none that waits at the gate already if there is a choice. */
static void pd_three(unsigned rank) {
    for (unsigned k = 0; k < 3; ++k) {
        unsigned n = 0;
        for (unsigned strict = 1; strict < 2 && !n; --strict)
            for (unsigned i = 0; i < RD_ALL; ++i) {
                const RushTrait *t = rush_traits + i;
                int out = t->rank != rank || !pw_offered(i);
                for (unsigned j = 0; j < k; ++j) out |= pd.pick[j] == t->number;
                for (unsigned j = 0; strict && j < pd.loose_count; ++j) out |= pd.loose[j] == t->number;
                if (!out && !pd_roll(++n)) pd.pick[k] = t->number;
            }
    }
}
static void pd_minor(void) { pd_three(1); }
/* Three of these to choose from. */
static unsigned pd_among(const uint8_t *all, unsigned n) {
    uint8_t left[64];
    unsigned have = 0, k = 0;
    for (unsigned i = 0; i < n; ++i) if (all[i] && have < sizeof left && rush_trait(all[i]) && !memchr(left, all[i], have)) left[have++] = all[i];
    for (; k < 3 && have; ++k) { const unsigned at = pd_roll(have); pd.pick[k] = left[at]; left[at] = left[--have]; }
    return k;
}
/* Three finishing moves of the list: first those the army can use and has none of yet. */
static void pd_blades(const uint8_t list[8]) {
    for (unsigned k = 0; k < 3; ++k)
        for (int strict = 3, n = 0; strict >= 0 && !n; --strict)
            for (unsigned i = 0; i < 8; ++i) {
                const uint8_t id = list[i];
                if (!rush_trait(id) || memchr(pd.pick, id, k) || (strict > 1 && !pw_wields(pw_finisher(id)))) continue;
                int had = memchr(pd.loose, id, pd.loose_count) != NULL;
                for (unsigned j = 0; j < RUSH_UNITS; ++j) had |= pd.worn[j].who && memchr(pd.worn[j].trait, id, PW_PLACES);
                if ((strict & 1) && had) continue;
                if (!pd_roll((unsigned)++n)) pd.pick[k] = id;
            }
}
/* An Even Trade: three Minor traits lie there once it is sworn. The one that is taken belongs to our whole army for one battle; then the Palace takes another. */
static int pd_trading(void) { const RushDare *d = rush_dare(pd.sworn); return d && d->feat == RX_TRADE && !pd.due && !pd.trade[0]; }
static void pd_trade(unsigned k) {
    if (!pd_trading() || k >= 3 || !rush_trait(pd.pick[k])) return;
    pd.trade[0] = pd.pick[k];
    pd.trade[1] = pl_draw(1, pd.trade, 1);
    memset(pd.pick, 0, sizeof pd.pick);
    rush_log("Rush: an even trade: trait %u for our army, %u for theirs.", pd.trade[0], pd.trade[1]);
}
/* What is won with it. It waits in the save until it is taken. */
static void pd_earn(const RushDare *d) {
    memset(pd.pick, 0, sizeof pd.pick);
    memset(pd.goods, 0, sizeof pd.goods);
    pd.set = PS_PICK;
    pd.due = d->number;
    switch (d->gives) {
    case RP_PICK: memcpy(pd.pick, d->list, sizeof pd.pick); return;
    case RP_ALL: pd.set = PS_ALL; return;
    case RP_BLADE: pd_blades(d->list); return;
    case RP_SONGS:
        fd_goods(FD_MARK_SINGER, 2);
        for (unsigned k = 0; k < FD_SONGS; ++k) fd_goods(FD_SONG + k, 1);
        break;
    case RP_MELT: fd_goods(PG_OBERYTH, max(pf.pieces, 1u)); break;
    case RP_ORBS:
        for (unsigned i = 0; i < 256; ++i) if (pf.orb[i]) fd_goods(pf.orb[i], 1);
        if (!pd.goods[0].item) { pd.due = 0; pf.word = L"Victory, but every orb was thrown. The Palace has nothing left to pay."; return; }
        break;
    case RP_RIVAL: {
        const int got = fd_spoils(pd.pick);
        if (!got) { pd.due = 0; pf.word = d->feat == RX_GRUDGE ? L"Victory, but your rival got away, and the prize with them." : L"Victory, but both rivals got away, and the prize with them."; }
        if (got < 0) pd_minor();
        return;
    }
    case RP_SECOND: pd_three(2); return;
    case RP_THIRD: pd_three(3); return;
    case RP_LONE: pd_three(3); pd.lone = pf.lone; return;
    case RP_TRADE: if (rush_trait(pd.trade[0])) pd.pick[0] = pd.trade[0]; else pd_minor(); memset(pd.trade, 0, sizeof pd.trade); return;
    case RP_OURS: {
        uint8_t left[FD_ORB_KINDS];
        lo_back(left);
        for (unsigned k = 0; k < FD_ORB_KINDS; ++k) if (left[k]) fd_goods(FD_ORB + k, left[k]);
        if (!pd.goods[0].item) { pd.due = 0; pf.word = L"Victory, but every orb was thrown. The Palace has nothing left to pay."; return; }
        break;
    }
    case RP_ARMS:
        pf.fell |= 1;                                        /* the first one on their list falls in every battle that is won */
        for (unsigned i = 0; i < RUSH_FOES; ++i) if (pf.fell >> i & 1 && pf.arms[i]) fd_goods(pf.arms[i], 1);
        if (!pd.goods[0].item) { pd_three(2); return; }
        break;
    case RP_TWO: {
        uint8_t all[RV_PARTY * RV_SLOTS + 3 * PL_MOST];
        unsigned n = 0;
        for (unsigned k = 0; k < pf.came_n; ++k) { const RvPerson *p = fd_person(pf.cast, pf.came[k]); for (unsigned i = 0; p && i < rv_count(p) && i < RV_SLOTS; ++i) all[n++] = p->earned[i]; }
        /* Only the fallen rivals lend traits in this challenge. A grave
         * can have traits even if it did not provide a display name. */
        static const uint8_t empty[PL_MOST] = {0};
        for (unsigned i = 0, raised = 0; i < RUSH_FOES && raised < min(pf.raise, 3u); ++i) if (memcmp(pf.lent[i],empty,PL_MOST)) {
            for (unsigned k = 0; k < PL_MOST; ++k) all[n++] = pf.lent[i][k];
            ++raised;
        }
        n = pd_among(all, n);
        if (n < 2) {                                         /* one of theirs, or none: the rest is drawn, and never the same again */
            const uint8_t one = pd.pick[0];
            pd_three(2);
            if (one && pd.pick[1] == one) pd.pick[1] = pd.pick[2];
            if (one) pd.pick[0] = one;
        }
        pd.pick[2] = 0;
        pd.set = PS_BOTH;
        return;
    }
    case RP_WORN: {
        uint8_t all[RUSH_UNITS * PW_PLACES];
        for (unsigned i = 0; i < RUSH_UNITS; ++i) memcpy(all + i * PW_PLACES, pd.worn[i].trait, PW_PLACES);
        if (!pd_among(all, sizeof all)) pd_three(2);
        return;
    }
    case RP_SCALES: pd.pick[0] = pf.dragon == 1 ? 160 : 88; return;
    case RP_STRANGER: if (!pd_among(pd.guest.trait, LE_SIX)) pd_three(2); return;
    case RP_DEAD: {
        uint8_t all[PD_GRAVES * 3];
        unsigned n = 0;
        for (unsigned i = 0; i < pd.graves; ++i) if (pd.grave[i].what == PD_SOLDIER) { memcpy(all + n, pd.grave[i].trait, 3); n += 3; }
        for (n = pd_among(all, n); n < 3; ++n) pd.pick[n] = pl_draw(3, pd.pick, n);
        return;
    }
    case RP_HELD: if (!pd_among(pf.lent[pf.last_foe % RUSH_FOES], PL_MOST)) pd_three(3); return;
    case RP_MET: if (!pd_among(pf.dealt[0], sizeof pf.dealt)) pd_three(3); return;
    default: if (d->prize) pd.pick[0] = d->prize; else pd_minor(); return;
    }
    pd.set = PS_GOODS;
}
/* The prize is taken: traits wait at the Chaos Gate, goods go into the bag. */
static void pd_take(unsigned k) {
    const RushDare *d = rush_dare(pd.due);
    if (!d) return;
    const unsigned had = pd.loose_count;
    if (pd.set == PS_GOODS) {
        for (unsigned i = 0; i < PD_GOODS; ++i) if (pd.goods[i].item) { rg_give(pd.goods[i].item, pd.goods[i].count); rush_log("Rush: won: item %u, %u of it.", pd.goods[i].item, pd.goods[i].count); }
    } else if (pd.set == PS_ALL) { for (unsigned i = 0; i < sizeof d->list; ++i) pw_drop(d->list[i]); }
    else if (pd.set == PS_BOTH) { for (unsigned i = 0; i < sizeof pd.pick; ++i) pw_drop(pd.pick[i]); }
    else if (k < 3 && pd.lone && pw_award(pd.lone, pd.pick[k])) rush_log("Rush: the trait %u goes to the soldier who stood alone.", pd.pick[k]);
    else if (k < 3) pw_drop(pd.pick[k]);
    if (pd.loose_count != had) {
        pd.news = 1;
        rush_log("Rush: %u traits are won (the last one: %u), %u wait now.", pd.loose_count - had, pd.loose[pd.loose_count - 1], pd.loose_count);
    }
    pd.due = pd.set = 0;
    pd.lone = 0;
    memset(pd.pick, 0, sizeof pd.pick);
    memset(pd.goods, 0, sizeof pd.goods);
}

/* ---- who fell ---- */
static uint32_t pd_who(const uint8_t *ch) { return ((ch[0x51] + 1u) << 24) | ((rv_u16(ch + 4) * 37u & 255) << 16) | rv_u16(ch); }
static void pd_remember(PdGrave *g, const uint8_t *ch) {
    memset(g, 0, sizeof *g);
    g->who = pd_who(ch); g->sheet = (uint16_t)rv_u16(ch);
    g->job = ch[0x49]; g->level = ch[0x4a]; g->element = ch[0x4d]; g->sex = ch[0x4b];
    g->what = PD_SOLDIER;
    for (unsigned i = 0; i < 4; ++i) { const uint8_t *s = loadout_skill_at(ch, i); if (s) g->skill[i] = (uint16_t)rv_u16(s); }
    const char *name = ((const char *(*)(const void *))COOP_ENGINE(0x332e10))(ch);
    if (name && mm_readable(name, 1)) for (unsigned i = 0; i + 1 < sizeof g->name && name[i]; ++i) g->name[i] = name[i];
}
static void pd_pack(PdKit *kit, const uint8_t *ch) { memcpy(kit->gear, ch + 0x54, 14); memcpy(kit->spell, ch + 0xfc, 8); memcpy(kit->bag, ch + 0x104, 8); }
static void pd_bury(const PdGrave *g, const PdKit *kit) {
    static const PdKit none;
    if (pd.graves == PD_GRAVES) { memmove(pd.grave, pd.grave + 1, sizeof pd.grave - sizeof *pd.grave); memmove(pd.kit, pd.kit + 1, sizeof pd.kit - sizeof *pd.kit); --pd.graves; }
    pd.kit[pd.graves] = kit ? *kit : none;
    pd.grave[pd.graves] = *g;
    pd.grave[pd.graves++].battle = (uint8_t)min(rush.battles + 1, 255u);
}
static void pd_muster(void) {
    pf.mustered = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER;
        if (!soldier[0]) continue;
        pf.key[pf.mustered] = pw_key(soldier + 0x40);
        pd_pack(pf.kit + pf.mustered, soldier + 0x40);
        pd_remember(pf.army + pf.mustered++, soldier + 0x40);
    }
    memcpy(pf.cast, rv_cast.cast, sizeof pf.cast);
}
static void pd_count_fallen(void) {
    unsigned lost = 0, gone = 0, traits = 0;
    for (unsigned k = 0; k < pf.mustered; ++k) {
        int here = 0;
        for (unsigned i = 0; i < RUSH_PLACES && !here; ++i) {
            const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER;
            here = soldier[0] && pd_who(soldier + 0x40) == pf.army[k].who;
        }
        if (here) continue;
        const int at = pw_find(pf.key[k]);
        if (at >= 0) memcpy(pf.army[k].trait, pd.worn[at].trait, PW_PLACES);
        traits += pw_strip(at, 0);                                       /* they go with the soldier */
        pd_bury(pf.army + k, pf.kit + k);
        ++lost;
    }
    for (unsigned k = 0; pf.mustered && rv_live && k < RV_CAST; ++k) {
        const RvPerson *p = pf.cast + k;
        int here = !p->id;
        for (unsigned i = 0; i < RV_CAST && !here; ++i) here = rv_cast.cast[i].id == p->id;
        if (here) continue;
        PdGrave g = {.who = p->id, .sheet = (uint16_t)rv_u16(p->row + 2), .job = p->row[6], .level = p->row[8], .what = PD_RIVAL};
        for (unsigned i = 0; i < rv_count(p) && i < sizeof g.trait; ++i) g.trait[i] = p->earned[i];
        strncpy(g.name, p->name, sizeof g.name - 1);
        pd_bury(&g, NULL);                                   /* for "Everyone You Let Go"; nobody is told, and nothing else follows */
        ++gone;
    }
    pf.mustered = 0;
    if (lost || gone) rush_log("Rush: %u of ours (with %u traits) and %u rivals are gone for good.", lost, traits, gone);
}

/* ---- the rule in the battle ---- */
/* Does this unit have the rule? Not the army's own copies outside of the battle. */
static const RushDare *pd_dare(const uint8_t *ch) {
    const RushDare *d = pf.on;
    if (!d || !ch || (ch >= mm_base + RUSH_ARMY && ch < mm_base + RUSH_ARMY + RUSH_PLACES * RUSH_SOLDIER)) return NULL;
    if (d->feat == RX_GENERAL) return ch[0x50] == 2 && ch[8] == 2 && ch[9] < 64 && pf.near_ >> ch[9] & 1 ? d : NULL;
    if (rush_our_rule(d)) return ch[0x50] == 1 ? d : NULL;
    if (d->feat == RX_SLEEPER) return ch[0x50] == 3 ? d : NULL;
    return d->both || ch[0x50] == 2 ? d : NULL;
}
/* Two bonuses the game knows as skills without ranks: hardly a scratch, and the eye of a master archer. */
static unsigned pd_bonus(const RushDare *d) { return d->feat == RX_BARELY || d->feat == RX_CHASM ? 195 : d->feat == RX_ARCHERS ? 200 : 0; }
static int pd_active(const uint8_t *ch) {
    const RushDare *d = pd_dare(ch);
    const uint8_t *worn = pw_worn(ch);
    return (d && (d->skill[0] || pd_bonus(d))) || (worn && !pw_empty(worn)) || pl_lent(ch);
}
/* The skills of the rule and of the soldier's own traits join those the unit has: of one family only the better one. */
static int pd_extra(const uint8_t *ch, uint16_t *out, int n, EsTable skills) {
    const RushDare *d = pd_dare(ch);
    for (unsigned i = 0; d && i < 3 && d->skill[i]; ++i) {
        n = pd_join(out, n, d->skill[i], skills);
    }
    n = pw_skills(ch, pw_worn(ch), out, n, skills);
    return pw_skills(ch, pl_lent(ch), out, n, skills);
}
/* The game asks for the rank of one skill. */
static void pd_direct(const uint8_t *ch, uint16_t id, uint8_t *result) {
    const RushDare *d = result[2] ? NULL : pd_dare(ch);
    int yes = d && d->cheap && id >= 161 && id <= 164;                       /* Channeling I to IV: 5, 10, 15 and 20% off the MP, one after another */
    if (result[2]) return;
    if (d && id && id == pd_bonus(d)) yes = 1;
    if (!yes) yes = pw_direct(ch, pw_worn(ch), id) || pw_direct(ch, pl_lent(ch), id);
    for (unsigned i = 0; d && i < 3 && !yes && d->skill[i]; ++i) {
        const uint8_t *row = ssk_skill_row(ssk_skills(), id);
        yes = d->skill[i] == id && ssk_grantable(row) && row[2] != 5;
    }
    if (yes) { result[0] = 1; result[1] = 0; result[2] = 1; }
}
/* The list of a unit's automatic skills before the game rolls for them: up to 14 of {4, 0, skill, chance}, the count at +0x54. */
static void pd_bless(uint8_t *list, const uint8_t *unit) {
    const RushDare *d = unit ? pd_dare(unit + VS_CHARACTER) : NULL;
    const uint8_t *worn = unit ? pw_worn(unit + VS_CHARACTER) : NULL, *lent = unit ? pl_lent(unit + VS_CHARACTER) : NULL;
    if (d && d->dice) d = NULL;
    const unsigned n = d || worn || lent ? rv_u32(list + 0x54) : 0;
    const EsTable skills = ssk_skills();
    const uint16_t certain = 100;
    if (n > 14 || !skills.rows) return;
    for (unsigned k = 0; k < n; ++k) {
        uint8_t *entry = list + 6 * k;
        const uint8_t *row = entry[0] == 4 ? ssk_skill_row(skills, rv_u16(entry + 2)) : NULL;
        if (row && (pw_certain(worn, row, skills) || pw_certain(lent, row, skills))) memcpy(entry + 4, &certain, 2);
        for (unsigned i = 0; row && d && i < 3 && d->skill[i]; ++i) {
            const uint8_t *own = ssk_skill_row(skills, d->skill[i]);
            if (own && own[2] == 5 && (own == row || ssk_same_group(row, own))) memcpy(entry + 4, &certain, 2);
        }
    }
}
/* Is the rule there for this unit? Asked of the game itself. */
static int pd_holds(const uint8_t *unit, const RushDare *d) {
    const uint8_t *ch = unit + VS_CHARACTER;
    const EsTable skills = ssk_skills();
    uint16_t list[SSK_ITEM_SKILLS];
    const int n = ssk_unit_item_skills(ch, list, skills);
    for (unsigned i = 0; i < 3 && d->skill[i]; ++i) {
        const uint8_t *row = ssk_skill_row(skills, d->skill[i]);
        int in = 0;
        for (int j = 0; j < n; ++j) in |= list[j] == d->skill[i] || (row && ssk_same_group(row, ssk_skill_row(skills, list[j])));
        if (!row || !in || (row[2] != 5 && ((int (*)(const uint8_t *, uint16_t))(mm_base + 0x333730))(ch, d->skill[i]) <= 0 && ssk_family_tier(ch, d->skill[i]) == 0)) return 0;
    }
    return !d->status || starting_status_active(unit + VS_CONDITIONS, d->status);
}
static void pd_card(uint8_t *unit, unsigned card) {
    const StartingCardLoadout four = {{card, card, card, card}, 4};
    starting_card_seed((EnemyCardRing *)(unit + 0x252), &four);
}
/* Before every turn: whoever is new gets the rule. A condition that was lost comes back. */
static void pd_turn(uint8_t *battle) {
    const RushDare *d = pf.on;
    pb_turn(battle);
    gl_turn();
    lb_turn(battle);
    if (qs_turn(battle)) return;
    pw_turn(battle);
    ev_turn(battle);
    if (!d || !battle) return;
    uint8_t *pool = rv_units(battle);
    if (!pool) return;
    unsigned units = 0, holds = 0, fresh = 0;
    if (pf.fresh) { memset(pf.done, 0, sizeof pf.done); pf.fresh = 0; }
    fd_turn(pool, d, !pf.shown);
    if (!pf.shown && d->feat == RX_ONE_EACH) lo_seen(pool);
    rk_turn(battle, pool, d, !pf.shown);
    for (unsigned i = 0; i < battle_capacity_unit_count() && i < 256; ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE, *ch = u + VS_CHARACTER;
        if (!u[0x10] || u[VS_UNIT_SLOT] != i || !rv_u16(u + 0x148)) continue;
        const int ruled = pd_dare(ch) == d;
        const unsigned mark = d->mine && ch[0x50] == 1 ? d->mine : ruled ? d->status : 0;
        if (!ruled && !mark) continue;
        const uint32_t who = 1u << 31 | (uint32_t)ch[0x49] << 16 | rv_u16(ch);
        const int seen = pf.done[i] == who;
        if (mark && !starting_status_active(u + VS_CONDITIONS, mark) && rv_apply_mark(u, mark))
            starting_status_pin(u + VS_CONDITIONS, mark, starting_status_row(mark));
        if (seen || !ruled) continue;
        pf.done[i] = who;
        ++fresh;
        if (d->card) pd_card(u, d->card);
        for (unsigned k = 0; k < 3 && d->skill[k]; ++k) {
            const uint8_t *row = ssk_skill_row(ssk_skills(), d->skill[k]);
            if (row && row[2] != 5) { ep_refresh_skill_stats(ch); break; }
        }
        ++units;
        holds += pd_holds(u, d) != 0;
    }
    if (!fresh && pf.shown) return;
    if (!pf.shown) holds = d->feat >= RX_TRADE ? rk_holds(pool, d, holds) : fd_holds(pool, d, holds);
    rush_log("Rush: challenge %u (%ls): %u of %u units have it.", d->number, d->name, holds, units);
    if (pf.shown) return;
    pf.shown = 1;
    pf.units = units; pf.holds = holds;
    if (!holds) {
        le_off();
        rush_log("Rush: the rule is not in place. This battle goes on without it; the prize is not lost.");
        pf.on = NULL;
        return;
    }
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.hall.banner = d->number;
    rush.ui.hall.banner_at = rush_ms();
    if (rush.ui.hall.tell && (int64_t)(rush_ms() - rush.ui.hall.tell_at) < PT_END) rush.ui.hall.tell_at = fd_when();     /* something was said just now */
    rush.ui.hall.team = le_team();
    ReleaseSRWLockExclusive(&rush_lock);
}
static void pd_spawned(unsigned side) { (void)side; pf.fresh = 1; }
/* What the game's own window says about a unit under the rule: a word on its panel, the rule when Help points at it. */
enum { PD_HELP = 0x5260 };
_Static_assert(PD_HELP + RD_MOST <= PW_HELP, "numbers for Help");
enum { PD_GENERAL = RD_MOST - 1 };                           /* the general's own word and Help */
static unsigned pd_key(const uint8_t *ch) {
    const RushDare *d = pd_dare(ch);
    if (d && d->feat == RX_GENERAL && !ch[9]) return PD_HELP + PD_GENERAL;
    if (d && ch[0x50] == 2 && ch[8] == 2 && ch[9] < RUSH_FOES && rk_speaks(d)) return PL_HELP + ch[9];
    return d ? PD_HELP + d->number : ch ? pw_help_key(ch) : 0;
}
static const char *pd_help(unsigned key) {
    static char text[512];
    const int leads = key == PD_HELP + PD_GENERAL;
    const RushDare *d = leads ? pf.on : key > PD_HELP && key < PD_HELP + RD_MOST ? rush_dare(key - PD_HELP) : NULL;
    if (key >= PL_HELP) return rk_help(key - PL_HELP);
    if (key >= PW_HELP) return pw_help(key);
    if (!d || d != pf.on) return NULL;
    static const char *const rank[RD_RANKS] = {"Dare", "Ordeal", "Nightmare"};
    char rule[256];
    unsigned n = 0, line = 0;
    /* The window holds about 65 letters a line. */
    for (const wchar_t *p = rush_rule(d, le_team()); *p && n + 8 < sizeof rule; ++p) {
        unsigned word = 0;
        while (p[word + 1] && p[word + 1] != L' ') ++word;
        if (*p == L' ' && line + word > 62) { memcpy(rule + n, "\xef\xa3\xbf\x80", 4); n += 4; line = 0; continue; }
        rule[n++] = (char)*p;
        ++line;
    }
    rule[n] = 0;
    char more[96] = "";
    if (leads) strcpy(more, "\xef\xa3\xbf\x80This is the general. It ends when they fall.");
    else if (d->feat == RX_MELT) snprintf(more, sizeof more, "\xef\xa3\xbf\x80Pieces left: %u.", pf.pieces);
    else if (d->feat == RX_GATE) snprintf(more, sizeof more, "\xef\xa3\xbf\x80Rounds left: %u.", pf.pieces);
    else if (d->feat == RX_SLEEPER) snprintf(more, sizeof more, pf.dragon == 1 ? "\xef\xa3\xbf\x80" "Asleep. Rounds left: %u." : "\xef\xa3\xbf\x80It is awake.", pf.pieces);
    else if (d->feat == RX_ORBS) snprintf(more, sizeof more, "\xef\xa3\xbf\x80Orbs left: %u.", pf.orbs);
    else if (d->feat == RX_TRADE && rush_trait(pf.side[0][0]) && rush_trait(pf.side[1][0])) snprintf(more, sizeof more, "\xef\xa3\xbf\x80Yours: %ls. Theirs: %ls.", rush_trait(pf.side[0][0])->name, rush_trait(pf.side[1][0])->name);
    snprintf(text, sizeof text, "%s of the Palace  /  %ls\xef\xa3\xbf\x80%s%s", rank[d->rank], d->name, rule, more);
    return text;
}
/* Around a battle. */
static void pd_begin(void) {
    rk_after();
    lo_back(NULL);
    pf.on = rush_run() ? rush_dare(pd.sworn) : NULL;
    pf.fresh = 1;
    pf.shown = 0;
    pw.fresh = rush_run() != NULL;
    memset(pw.auto_, 0, sizeof pw.auto_);
    pf.word = NULL;
    pf.lends = 0;                                            /* the fallen of rush_event.h: lent anew when the enemies' list is written */
    memset(pf.lent, 0, sizeof pf.lent);
    memset(pf.called, 0, sizeof pf.called);
    pd_muster();
    pb_begin();
    if (!pf.on) return;
    rush_log("Rush: this battle is fought under challenge %u (%ls).", pf.on->number, pf.on->name);
    fd_begin(pf.on);
    rk_begin(pf.on);
}
static void pd_over(int victory) {
    const RushDare *d = rush_dare(pd.sworn);
    pw_tell_rolls();
    rk_after();
    pf.on = NULL;
    le_same();
    le_return();
    le_farewell(0);
    if (!d || !victory) { lo_back(NULL); pd_count_fallen(); pb_over(); return; }
    pd_mark(pd.beaten, d->number);
    pd.won_count = (uint8_t)min(pd.won_count + 1u, 255u);
    pd.sworn = 0;
    pd_earn(d);                                              /* it may ask who of the rivals fell: before the cast of this battle is forgotten */
    pd_count_fallen();
    pb_over();
    rush_log("Rush: challenge %u (%ls) is beaten.", d->number, d->name);
}
/* DARE, ORDEAL, NIGHTMARE or GENERAL on the unit's panel, where the game writes GUEST; TRAITS on that of a soldier who wears some. */
static int pd_badge(uint8_t *widget, unsigned key) {
    enum { W = 128, H = 44, BYTES = (80 + W * H + 63) & ~63 };
    static _Alignas(16) uint8_t btx[PW_BADGE + 2][BYTES];
    static CoopTexture art[PW_BADGE + 2];
    const RushDare *d = key >= PL_HELP ? pf.on : key < PW_HELP ? rush_dare(key - PD_HELP) : NULL;
    const int leads = key == PD_HELP + PD_GENERAL;
    const unsigned which = d ? d->rank : leads ? PW_BADGE + 1 : PW_BADGE;
    if ((!d && !leads && key < PW_HELP) || !rush_data.badges) return 0;
    uint8_t *file = btx[which];
    if (!art[which].ready) {
        const uint32_t header[] = {0x00787462, 0x103, W | H << 16, W * 4, 0x0100000d, 0x501, 80, 255, BYTES, 52, 1, 68, 0};
        memcpy(file, header, sizeof header);
        snprintf((char *)file + 52, 16, "rush_dare%u", which);
        memcpy(file + 80, rush_data.badges + which * W * H, W * H);
    }
    CoopTexture *there = rush_load_image(&art[which], file);
    return there && rush_lend_picture(rv_ptr(widget + 8), there->id, 1);
}
/* Native reserves get 0xff instead of a starting roster index. Rivals
 * and their companions retain their own indices and group entry rules. */
static int pd_reserve(const uint8_t *u) {
    return rush.phase && rush_run() && u[0x188] == 2 && u[VS_CHARACTER + 9] == 0xff &&
           (rk_is(RX_GATE) || (rush.battle.what == EV_WAVES && ev.came < 2));
}
static int pd_leaders_first(void) { return rush.phase && rk_is(RX_GONE) && rush_run(); }
static void pd_picked(const uint8_t *battle, const uint8_t *u) { if (qs_picked()) return; fd_picked(battle, u); rk_picked(u); }
static const RvRush pd_rivals = {pd_active, pd_extra, pd_direct, pd_bless, pd_spawned, pd_turn, pd_picked, pd_key, pd_help, pd_badge, qs_append, pd_load,
                                 rk_hit, rk_blow, rk_end, rk_throws, rk_scores, rk_score, rk_walks, rk_name, rk_colour, pw_rolled, pd_reserve, pd_leaders_first};
static void pd_install(const wchar_t *config) {
    pf.pain = GetPrivateProfileIntW(L"PSPSpellRestoration", L"Enabled", 0, config) != 0;
    rv_rush = &pd_rivals;
    pb_install();
}
#endif
