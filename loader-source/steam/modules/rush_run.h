/* One Rush run: what it keeps in its own save, how it begins, who joins, and
 * what the story must not do meanwhile. Part of rush_mode.h. */
#include "rush_roll.h"
#include "equipment_bank.h"

enum { RUSH_RECORD = 0xd524e0, RUSH_PLAY = 0xd520a0, RUSH_PARTY = 0xed3960, RUSH_PAGE = 0xf23640, RUSH_HOME = 11 };
/* 64 bytes among the story flags that no scene or battle of the game uses. The
 * game writes and reads them with every save. */
typedef struct {
    char mark[4];
    uint8_t version, fight, show, song;       /* fight: a battle was entered; show: army place + 1 of a unit still to be presented; song: rush_music.h, 0 in a save from before 27 December 2026 */
    uint16_t won, battles;
    uint32_t seed;                            /* the three battles on offer come from this number */
    uint8_t shelves, bought;                  /* rewards: shop levels ahead of time; upgrades bought from Deneb, each makes the next one dearer */
    uint8_t choosing;                         /* one of gift[] is still to be taken */
    uint8_t due, beaten, tier;                /* units still to join from a reward card, and of which tier (0: any); beaten: see rush_sync */
    RushGift gift[RUSH_GIFTS];
} RushRecord;
_Static_assert(sizeof(RushRecord) == 64, "Rush record");

static volatile LONG rush_saves;              /* 0 while the save files are the story's, 1 the Rush ones, 2 those of an iron run */
static RushRecord *rush_run(void) {
    RushRecord *r = (RushRecord *)(mm_base + RUSH_RECORD);
    return rush_saves && !memcmp(r->mark, "RUSH", 4) && r->version == 1 ? r : NULL;
}
static int rush_in_run(void) { return rush_run() != NULL; }
static int ir_on(void) { return rush_saves == 2 && rush_run(); }
static void rush_keep_seed(void) { if (rush_run()) rush_run()->seed = rush.seed; }
static void rush_flag(unsigned id, unsigned value) {
    ((void (*)(void *, unsigned, unsigned))COOP_ENGINE(0x2cf2a0))(mm_base + RUSH_PLAY, id, value);
}
/* 1 cursor, 2 confirm, 3 cancel, 9 money, 0x3c start. Two belong to the class change: its drums, which go on until they
 * are stopped (rush_drums), and the beat at their end. The money counter 0x1d is the only other one of ours without an
 * end (rush_counter). Game thread only. */
enum { RS_BEAT = 0x10, RS_DRUMS = 0x11, RS_COUNTER = 0x1d, RS_AWARD = 0x3c };
/* Where the two big sounds belong was picked by the user from a list (28 December 2026). The beat: a unit lands, a Legendary turns over,
 * the prize of a challenge, the last card of a merge, the new trait of a farewell. The award: a card bought from Deneb turns over, the
 * name of a sworn challenge, a trait given or merged, a run begins. Every other card that lands or turns has the click, the last of
 * three like the two before it. */
static void rush_sound(unsigned id) {
    ((void (*)(unsigned, unsigned, float, unsigned))COOP_ENGINE(0x288830))(id, 0, 1.f, 1);
}
/* The Chariot Tarot takes a lost turn back. In a run it is as before the story hands it over: not in the battle
 * menu, no turns recorded, nothing about it in the Warren Report. The game asks in these four places only. */
static void *rush_next_chariot;
static uintptr_t rush_chariot(void *story) { return rush_run() ? 0 : ((uintptr_t (*)(void *))rush_next_chariot)(story); }
/* Auto Battle comes with the story, too. In a run it is there from the first battle on. The game's one question for it (0x2cd7b0) reads
 * mark 0x493 of the story. */
static void *rush_next_auto;
static int rush_auto(void *story, unsigned mark) { return rush_run() ? 1 : ((int (*)(void *, unsigned))rush_next_auto)(story, mark); }
/* ---- out of the party formation again ---- */
/* Whoever forgot something goes back to the main screen, in Iron Mode too: the three battles stay and nothing is counted (user,
 * 26 December 2026). Only Retreat in the battle itself is one, and Iron Mode has none: its menu reads +0x22 of the stage (0x4DC54F).
 * The formation asks 0x377DD0 about the same byte, for its row, for its help and when the row is chosen. How it ended it tells
 * once, through 0x492DE0: 3 the battle begins, 4 back to the map. */
static void *rush_next_leave, *rush_next_formed;
static int rush_here(void) { return rush.phase && (re_u16(mm_base + RUSH_STAGE_NOW) == RUSH_STAGE || re_u16(mm_base + RE_STAGE_WORD) == RUSH_STAGE); }
static uint8_t rush_leave(void) { return rush_here() ? 1 : ((uint8_t (*)(void))rush_next_leave)(); }
static unsigned rush_formed(void) {
    const unsigned what = ((uint8_t (*)(void))rush_next_formed)();
    if ((what == 3 || what == 4) && rush_here()) rush.left = what == 4;
    return what;
}
/* The rivals draw anew for every entry. The same battle, entered again after that, has the same ones: this is no way to be rid of them. */
static uint32_t rush_card_key(const RushCard *c) {
    uint32_t key = (c->map * 0x10001u) ^ (c->start * 0x9e3779b9u) ^ c->foes;
    for (unsigned i = 0; i < c->foes; ++i) key = (key ^ c->foe_row[i]) * 0x01000193u;
    return key | 1;
}
static void rush_left(int begun) {
    rush.left = 0;
    if (begun) { memset(rush.entry, 0, sizeof rush.entry); return; }
    rush.entry[rush.entered].key = rush_card_key(rush.ui.card + rush.entered);
    rush.entry[rush.entered].roll = rv_arrival_roll;
}
/* ---- levels: they rise slowly here, so a high one tells of a long run ---- */
enum { RUSH_EXP = 100, RUSH_BANK = 0xd68290, RUSH_LEFT_OVER = 0xeee3dc };
/* What a victory gives everybody who fought: 125 to 250 with victories 18 to 23, and 300 to 600 with 30 to 36 (rush_ramp). */
static int rush_exp(int victory) { return rush_climb(victory, RUSH_EXP, rush_ramp.exp); }
/* All of it together after so many victories. */
static int rush_exp_sum(int victories) {
    const int top = rush_ramp.from[RUSH_CLIMBS - 1] + rush_ramp.over[RUSH_CLIMBS - 1];
    int sum = victories > top ? (victories - top) * rush_exp(top) : 0;
    for (int v = 1; v <= min(victories, top); ++v) sum += rush_exp(v);
    return sum;
}
static void *rush_next_win;
/* What a victory is worth. The game has one sum per battle and shares it out among the units that
 * fought, so a lone one would take it all (from level 1 to 6 in one go). Here the sum follows the
 * number of units on the game's own list: rush_exp each. Beaten enemies add their little on top.
 * EXP nobody could use because of the level limit would come back in the next battle; not here. */
static int rush_win(uint8_t *battle) {
    const int usual = ((int (*)(void *))rush_next_win)(battle);
    const RushRecord *run = rush_run();
    if (!run || !rush.phase) return usual;
    uint32_t who[32];
    void *units = ((void *(*)(void))COOP_ENGINE(0x345620))();
    const int n = units ? ((int (*)(void *, void *))COOP_ENGINE(0x375f70))(units, who) : 0;
    if (n < 1 || n > 30) return usual;
    memset(mm_base + RUSH_LEFT_OVER, 0, 4);
    const int each = rush_exp(run->won + 1);                 /* this victory is counted only when the map is back */
    rush_log("Rush: %d EXP for %d units, %d each, victory %u.", each * n, n, each, run->won + 1u);
    return each * n;
}
static unsigned rush_level_after(unsigned battles) {
    return (unsigned)((int (*)(void *, int))COOP_ENGINE(0x2d5380))(mm_base + RUSH_BANK, rush_exp_sum((int)min(battles, 60000u))) & 255;
}
/* Shop stock and the party's level limit follow the wins. The limit stays a few levels ahead of a
 * unit that fought every battle, so only charms ever meet it. */
enum { RUSH_SHELVES = 14 };                   /* no town sells more from there on */
static unsigned rush_stock(const RushRecord *run) { return min((unsigned)RUSH_SHELVES, 1u + run->won / 3 + run->shelves); }
/* The game rolls for Automatic Skills only while its story switch 0x896 is off. A new game begins with the switch on
 * (0x2CF620), and the story takes it back in one of its first battles, which a run never sees: until 24 December 2026
 * nobody in a run, on either side, ever used one. Returns 0 if they were still shut. */
static int rush_auto_skills(void) {
    if (((uint8_t (*)(void *))COOP_ENGINE(0x2ce350))(mm_base + RUSH_PLAY)) return 1;
    ((void (*)(void *, int))COOP_ENGINE(0x2cf230))(mm_base + RUSH_PLAY, 1);
    return 0;
}
static void rush_limits(const RushRecord *run) {
    const unsigned won = run->won;
    if (!rush_auto_skills()) rush_log("Rush: Automatic Skills are open now.");
    rush_flag(0x46b, rush_stock(run));
    rush_flag(0x882, min(50u, 3 + rush_level_after(won + 1)));
    rush_flag(0x884, min(50u, 10 + 2 * won));
}
/* How large the army of a run usually is by now: one unit at first, two after the first win, then
 * slower and slower up to twelve. The fewer there are, the more often a unit is among the rewards. */
static unsigned rush_places(unsigned won) {
    static const uint8_t opens[] = {1, 2, 3, 5, 7, 9, 11, 14, 17, 20, 23};
    unsigned n = 1;
    for (unsigned i = 0; i < sizeof opens; ++i) n += won >= opens[i];
    return n;
}

/* ---- who can come ---- */
static uint32_t rush_dice;
/* Another number after every load of a casual save: Deneb lays other cards then (the user, 28 December 2026: "i can load in casual and always
 * get the same thing from deneb it doesnt feel good"). Until the next load they stay, also for somebody who walks out and in again. */
static uint32_t rush_day;
static unsigned rush_spin(unsigned n) {       /* its own dice, so the battles on offer stay the same after a load */
    if (!rush_dice) rush_dice = rush.seed ^ 0x9e3779b9u;
    if (!rush_dice) rush_dice = 1;
    rush_dice ^= rush_dice << 13; rush_dice ^= rush_dice >> 17; rush_dice ^= rush_dice << 5;
    return n ? rush_dice % n : 0;
}
#include "rush_dress.h"
#include "rush_skills.h"
#include "rush_options.h"
#include "rush_rival.h"
#include "rush_hall.h"
#include "rush_pool.h"
static RushLook rush_look(const RushFoe *f) {
    const unsigned sheet = re_u16(f->row + 2);
    const RushSheet *s = rush_data.sheets + (sheet < rush_data.n_sheets ? sheet : 0);
    const RushClass *k = rush_data.classes + (f->job < rush_data.n_classes ? f->job : 1);
    if (s->actor && !rush_own_look(f->job)) return (RushLook){s->actor, s->family, s->palette == 255 ? 0 : s->palette};
    return (RushLook){s->sex == 1 && k->female ? k->female : k->male, k->family, k->palette == 255 ? 0 : k->palette};
}
/* Character +0x52: the low five bits are the side (0x13: the player's), 0x20 a guest,
 * 0x40 a member who is a guest for now. The three steps the game takes when somebody
 * joins for good: no guest any more, the player's side, "joined" in the story's list.
 * Loyalty (+0x45) by the rule for somebody hired in a shop, unless it is higher already:
 * some enemies have none, and the game lets a unit like that walk away. */
static int rush_enlisted(const uint8_t *ch) { return (ch[0x52] & 0x7f) == 0x13; }
static void rush_enlist(uint8_t *ch) {
    ((void (*)(void *))COOP_ENGINE(0x334c10))(ch);
    ch[0x52] = (uint8_t)((ch[0x52] & 0x80) | 0x13);
    ((void (*)(void *, void *))COOP_ENGINE(0x2cb580))(mm_base + RUSH_PLAY, ch);
    const uint8_t loyal = ch[0x45];
    ((void (*)(void *, unsigned))COOP_ENGINE(0x3fa4d0))(ch, rush_spin(0x8000));
    ch[0x45] = max(ch[0x45], loyal);
}
/* Whoever is in the army of a run belongs to it: also units from saves of the first
 * version, which joined as guests, and enemies talked over in battle (the game takes
 * their new side from Denam, who is not here). The side decides the look, so the old
 * one is given back first and the new one fetched afterwards. */
static void rush_muster(void) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER, *ch = soldier + 0x40;
        if (!soldier[0]) continue;
        if (rush_enlisted(ch)) {                             /* a portrait from before the class got its own look */
            if (!rush_own_look(ch[0x49])) continue;
            const uint16_t face = ((uint16_t (*)(unsigned, unsigned, unsigned, unsigned, unsigned))COOP_ENGINE(0x330910))(re_u16(ch), ch[0x49], ch[0x4c], ch[0x52] & 0x1f, ch[0x50]);
            if (face == re_u16(ch + 4)) continue;
            ((void (*)(void *))COOP_ENGINE(0x3494e0))(ch);
            ((void (*)(void *))COOP_ENGINE(0x3494f0))(ch);
            rush_log("Rush: the unit in army place %u has the look of class %u now.", i, ch[0x49]);
            continue;
        }
        ((void (*)(void *))COOP_ENGINE(0x3494e0))(ch);
        rush_enlist(ch);
        ((void (*)(void *))COOP_ENGINE(0x3494f0))(ch);
        rush_log("Rush: the unit in army place %u is now a full member.", i);
    }
}
/* A soldier made from a battle's list has no finishing moves (or an enemy's) until the game makes the list anew, which it does
 * after a battle and when the equipment changes. */
static void rush_finishers(void) { for (unsigned i = 0; i < RUSH_PLACES; ++i) if (mm_base[RUSH_ARMY + i * RUSH_SOLDIER]) ((void (*)(void *))COOP_ENGINE(0x334d20))(mm_base + RUSH_ARMY + i * RUSH_SOLDIER + 0x40); }
/* A new unit for the army. Returns the army place + 1. guest: somebody who is only lent (1, or the name of a pumpkinhead; + 256 times the class they come in): then the run has not met them. */
static unsigned rush_join_as(const RushFoe *f, unsigned level, unsigned guest) {
    uint8_t row[196], *first = mm_base + RUSH_ARMY;
    const RushWho *who = rush_who(f);
    const unsigned led = !guest && who >= rush_data.crew_who && who < rush_data.crew_who + rush_data.n_leads ? (unsigned)(who - rush_data.crew_who) + 1 : 0;
    const unsigned boss = !guest && who >= rush_data.pool + rush_data.n_more && who < rush_data.pool + rush_data.n_pool ? who->number : 0;
    if (led) rush_met()->crew[(led - 1) >> 3] |= (uint8_t)(1u << ((led - 1) & 7));             /* before the unit is made: their stats follow from it */
    rush_meet(boss);
    rush_rules(1);
    memcpy(row, f->row, 196);
    row[8] = (uint8_t)(level < 1 ? 1 : level > 50 ? 50 : level);
    if (guest >> 8) row[6] = (uint8_t)(guest >> 8);
    if (who && who->weapon && row[8] < 12 && row[6] == who->job) rd_put_skill(row, who->weapon);
    rush_dress(row, row[8], 0);
    if (who) { rush_own_skills(row, who); if (boss) rd_boss_spells(row, who->share); else rd_spells(row); }
    /* No katana before level 14, and somebody with Double Attack gets two light weapons: then the weapon of the first levels. */
    if (boss && who->weapon && !(rd_skills(row) & rd_hands(row, row[8]))) { memset(row + RD_GEAR, 0, 8); rd_put_skill(row, who->weapon); rd_ranks(row, row[8], 1); }
    if (who && who->kind == 3) row[0] = (uint8_t)(guest ? guest : rush_punkin(who->job == 62));
    uint8_t *soldier = ((uint8_t *(*)(void *, const void *))COOP_ENGINE(0x31bb50))(mm_base + RUSH_PARTY, row);
    if (!soldier || soldier < first || soldier >= first + RUSH_PLACES * RUSH_SOLDIER || !soldier[0]) {
        if (led) rush_met()->crew[(led - 1) >> 3] &= (uint8_t)~(1u << ((led - 1) & 7));
        rush_unmeet(boss);
        return 0;
    }
    uint8_t *ch = soldier + 0x40;
    memcpy(soldier + 0x50, soldier + 0x16e, 2);                        /* full HP */
    rush_enlist(ch);
    ((void (*)(void *))COOP_ENGINE(0x3494f0))(ch);
    if (who) {
        for (unsigned i = 0; i < 4; ++i) rush_teach(soldier, who->skill[i]);       /* also a weapon skill there is no weapon for yet */
        rush_teach_late(soldier);
        if (!guest) rush_meet(who->number);
        if (!guest && who->kind == 3) rush_met()->punkin |= (uint16_t)(1u << (row[0] - RUSH_PUNKIN));
    }
    ((void (*)(void *))COOP_ENGINE(0x334d20))(ch);
    const unsigned place = (unsigned)((soldier - first) / RUSH_SOLDIER);
    rush_log(guest ? "Rush: class %u (sheet %u) is lent at level %u, army place %u." : "Rush: class %u (sheet %u) joined at level %u, army place %u.", row[6], re_u16(f->row + 2), row[8], place);
    return place + 1;
}
static unsigned rush_join(const RushFoe *f, unsigned level) { return rush_join_as(f, level, 0); }
/* Everybody's later skills, whenever the main screen opens: levels rise in battle. */
static void rush_lessons(void) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) if (mm_base[RUSH_ARMY + i * RUSH_SOLDIER]) rush_teach_late(mm_base + RUSH_ARMY + i * RUSH_SOLDIER);
    rush_finishers();
}
/* The bodies that go by on the reel; the first is the unit itself. */
static void rush_line_up(const RushFoe *who) {
    uint8_t seen[256] = {0};
    rush.look[0] = rush_look(who);
    seen[who->job] = 1;
    for (unsigned i = 1; i < RUSH_LOOKS; ++i)
        for (unsigned attempt = 0; attempt < 40; ++attempt) {
            const RushFoe *h = rush_anybody();
            if (!h->actor || (seen[h->job] && attempt < 39)) continue;
            seen[h->job] = 1;
            rush.look[i] = rush_look(h);
            break;
        }
    rush.looks = 1;
}
/* A save can hold a unit that was not presented yet. */
static void rush_line_up_place(unsigned place) {
    const uint8_t *ch = mm_base + RUSH_ARMY + place * RUSH_SOLDIER + 0x40;
    RushFoe who = {0};
    memcpy(who.row + 2, ch, 2);
    who.job = ch[0x49];
    rush_line_up(&who);
}
/* 1 when every one of these bodies has been read (or three seconds are over). */
static int rush_bodies_there(const RushLook *look, unsigned n) {
    int all = 1;
    for (unsigned i = 0; i < n; ++i) {
        int there = 1;
        rush_body(look[i].actor, look[i].family, look[i].palette, &there);
        all &= there;
    }
    if (all || ++rush.look_wait > 180) { rush.look_wait = 0; return 1; }
    return 0;
}

static int rush_lined_up(void) { return rush_bodies_there(rush.look, RUSH_LOOKS); }
/* The dark figures on the card of a new unit: people of its tier, or anybody on the grey one. */
static void rush_line_up_shades(const RushGift *gift, unsigned n) {
    unsigned tier = 0;
    const RushFoe *ally = NULL;
    for (unsigned i = 0; i < n; ++i) if (gift[i].kind == RG_UNIT) { tier = gift[i].tier; ally = rush_comer(gift[i].item[0]); }
    for (unsigned i = 0; i < RUSH_SHADES; ++i) {
        const RushFoe *h = ally ? ally : tier > 1 ? rush_pick(tier, tier == 4 || (tier > 1 && (i & 1))) : NULL;
        rush.shade[i] = rush_look(h ? h : rush_anybody());
    }
    rush.shaded = 1;
}
static int rush_shaded(void) { return rush_bodies_there(rush.shade, RUSH_SHADES); }

#include "rush_gift.h"
#include "rush_loot.h"
#include "rush_gate.h"

/* ---- the run ---- */
static void ir_fled(RushRecord *run), ir_forget(void), qs_forget(void);
static int qs_resume(void);
/* Everything in memory that belongs to one sitting. The record in the save decides. */
static void rush_forget(void) {
    if (rush.held) rush_hide();
    rush.phase = rush.calm = rush.victory = rush.back = rush.away = rush.wait = 0;
    rush.page = rush.shop = rush.looks = rush.look_wait = rush.shaded = 0;
    rush.note = NULL;
    InterlockedExchange(&rush.want, 0);
    AcquireSRWLockExclusive(&rush_lock);
    memset(rush.ui.card, 0, sizeof rush.ui.card);
    rush.ui.reel = rush.ui.choice = 0;
    ph_forget();
    gt_forget();
    ir_forget();
    rush.ui.opt.open = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    rush_uncover();
    rush_rivals(NULL);
    op_battle_over();
    qs_forget();
}
static unsigned ms_begin(void);
static void rush_sync(RushRecord *run) {
    rush.loaded = 0;
    rush.won = run ? run->won : 0;
    rush.battles = run ? run->battles : 0;
    if (!run) return;
    if (run->seed) rush.seed = run->seed;
    if (run->fight) ir_fled(run);
    run->fight = 0;
    rush_rules(1);
    rush_meet_army();
    if (run->show > RUSH_PLACES || (run->show && !mm_base[RUSH_ARMY + (run->show - 1u) * RUSH_SOLDIER])) run->show = 0;
    /* Until 23 December 2026 a beaten enemy could join without being asked. One that a save still waits for stays away. */
    if (run->due && run->beaten) --run->due;
    run->beaten = 0;
    if (run->due > RUSH_UNITS) run->due = 0;
    if (run->tier > 4 || !run->due) run->tier = 0;
    if (run->choosing && !rg_sound(run)) { run->choosing = 0; memset(run->gift, 0, sizeof run->gift); }
    rush_limits(run);
    rush_log("Rush: run loaded, %u won of %u battles.", run->won, run->battles);
}
/* The place on the world map every run stands on. It has no shop and no scene. */
static int rush_settle(void) {
    const uint8_t *table = rv_ptr(mm_base + 0xce4d80);
    if (!table || !mm_readable(table, 16)) return 0;
    const unsigned rows = re_u32(table + 4), head = re_u32(table + 8), size = re_u32(table + 12);
    if (!rows || rows > 512 || size < 16 || size > 256 || !mm_readable(table, head + rows * size)) return 0;
    for (unsigned i = 0; i < rows; ++i) {
        const uint8_t *n = table + head + i * size;
        if (n[2] != RUSH_HOME) continue;
        const uint16_t id = (uint16_t)re_u16(n);
        if (re_u16(n + 0xa)) rush_flag(re_u16(n + 0xa), 1);
        mm_base[RE_PLACE] = mm_base[0xd525ee] = RUSH_HOME;
        memcpy(mm_base + 0xd525e4, &id, 2);
        memcpy(mm_base + 0xd525ea, &id, 2);
        return 1;
    }
    return 0;
}
/* New Game in the Rush menu: the same clean start the game makes for its own
 * story, then one unit instead of Denam, and the world map as the next scene. */
static int rush_begin(void) {
    /* Features a story player would have opened by the end: shop counters, crafting, auction, class marks, menus. */
    static const uint16_t on[] = {0x493, 0x494, 0x496, 0x497, 0x498, 0x499, 0x78e, 0x78f, 0x7e0, 0x827, 0x846, 0x883, 0x885,
                                  0x88c, 0x88d, 0x88e, 0x88f, 0x890, 0x891, 0x892, 0x893, 0x894, 0xe0a};
    static const EquipmentBank none;
    uint8_t *party = mm_base + RUSH_PARTY, *play = mm_base + RUSH_PLAY;
    rush_restore();
    rush_forget();
    rush_rules(1);
    ((void (*)(void *))COOP_ENGINE(0x31ce20))(party);
    ((void (*)(void *))COOP_ENGINE(0x3a00e0))(mm_base + 0xe71e10);
    ((void (*)(void *))COOP_ENGINE(0x36f110))(mm_base + 0xe71e60);
    ((void (*)(void *, unsigned))COOP_ENGINE(0x2c9020))(((void *(*)(void))COOP_ENGINE(0x2c80e0))(), 1);
    ((void (*)(void *))COOP_ENGINE(0x2ce170))(play);
    ((void (*)(void *))COOP_ENGINE(0x2cf620))(play);
    ((void (*)(void *))COOP_ENGINE(0x321420))(mm_base + 0xf223d8);
    equipment_restore_bank(party, &none);
    if (rv_live) rv_reset();                                           /* nobody has been met yet */
    pd_clear();
    pe_begin();
    for (unsigned i = 0; i < sizeof on / sizeof *on; ++i) rush_flag(on[i], 1);
    if (!rush_settle()) rush_log("Rush: the starting place on the world map was not found.");
    /* What the game does itself once it has read a save: chapter 1, its events, and the
     * world map and battles of a story. Without it the map runs as the makers' test map. */
    rush_flag(0x6a3, 1);                                               /* the chapter shown on saves and in the menu */
    mm_base[0xd5263a] = mm_base[0xd52641] = 1;
    ((void (*)(unsigned))COOP_ENGINE(0x2d0940))(0);
    RushRecord *run = (RushRecord *)(mm_base + RUSH_RECORD);
    memset(run, 0, sizeof *run);
    memset(rush_met(), 0, RUSH_MET_ROOM);
    const uint32_t goth = 2000;
    memcpy(mm_base + RUSH_GOTH, &goth, 4);
    unsigned place = 0;
    for (unsigned attempt = 0; attempt < 16 && !place; ++attempt) {
        const RushFoe *who = rush_recruit(op_counts(OP_LEGEND) && !op_mythical() && attempt < 12 ? 4 : 0);
        if (who && (place = rush_join(who, 1))) rush_line_up(who);
    }
    if (!place) rush_log("Rush: no unit could be created.");
    memcpy(run->mark, "RUSH", 4);
    run->version = 1;
    run->show = (uint8_t)place;
    run->song = (uint8_t)ms_begin();
    rush_limits(run);
    rush.loaded = 1;
    rush_log("Rush: a new run begins.");
    return place != 0;
}
/* A battle was won: three rewards to choose from. Nobody joins without being asked: a new unit comes
 * from a reward card, from the game's own Recruit in battle, or from a shop. */
static void rush_reward(RushRecord *run, unsigned army) {
    run->won = (uint16_t)min(rush.won, 0xffffu);
    if (rush.battle.foes) pe_push(pe_deck(), &rush.battle);
    ev_seen(rush.ui.card);
    rush_limits(run);
    rush_draw_gifts(run, army);
    ev_thanks(run, army);
    rush.shaded = 0;                          /* other figures next time */
}
/* The unit of a reward card joins now. Returns 1 when somebody did. */
static int rush_grow(RushRecord *run) {
    if (!run->due || run->show) return 0;
    unsigned place = 0, level = 1, army = 0;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER;
        if (soldier[0]) { ++army; level = max(level, (unsigned)soldier[0x8a]); }
    }
    for (unsigned attempt = 0; attempt < 16 && !place && army < RUSH_UNITS; ++attempt) {
        const RushFoe *ally = attempt ? NULL : rush_comer(pe_deck()->ally);     /* the one who was helped, or the leader who was beaten */
        const RushFoe *who = ally ? ally : rush_recruit(run->tier);
        if (who && (place = rush_join(who, level))) rush_line_up(who);
    }
    pe_deck()->ally = 0;
    --run->due;
    run->tier = 0;
    run->show = (uint8_t)place;
    return place != 0;
}

/* The game counts the army before somebody recruited in battle is accepted (0x4E73D0) and before a
 * shop hires (0x3FA7E6, 0x4099B7); at 100 it says that the army is full. A run is full at twelve. */
static void *rush_next_count;
static int rush_count(int members) {
    const int n = ((int (*)(int))rush_next_count)(members);
    return n >= RUSH_UNITS && rush_run() ? max(n, 100) : n;
}

/* ---- the game's own screens, opened for us ---- */
#define RUSH_STORY(n) \
    static void *rush_next_story_##n; \
    static int rush_story_##n(void *bank, int kind, int index) { \
        return rush_run() ? 0 : ((int (*)(void *, int, int))rush_next_story_##n)(bank, kind, index); \
    }
RUSH_STORY(0) RUSH_STORY(1) RUSH_STORY(2) RUSH_STORY(3) RUSH_STORY(4) RUSH_STORY(5) RUSH_STORY(6) RUSH_STORY(7)
#undef RUSH_STORY
static void *rush_next_shop, *rush_next_party, *rush_next_scene[2];
#include "rush_visitor.h"
static uintptr_t rush_open_shop(unsigned shop, unsigned stock) {
    if (rush.shop) {
        shop = rush.shop;
        stock = rush_run() ? rush_stock(rush_run()) : stock ? stock : 1;
        mm_base[0xd52077] = (uint8_t)shop;
        rush.shop = 0;
        rush_log("Rush: shop %u, stock level %u.", shop, stock);
    }
    vs_enter(shop);
    return ((uintptr_t (*)(unsigned, unsigned))rush_next_shop)(shop, stock);
}
/* The page the menu before a battle opens for one unit; closing it leads back to the map. */
static uintptr_t rush_open_party(unsigned mode, void *list, unsigned index) {
    if (rush.page && rush.page <= RUSH_PLACES) {
        uint8_t *soldier = mm_base + RUSH_ARMY + (rush.page - 1u) * RUSH_SOLDIER, *ch = soldier + 0x40;
        if (soldier[0]) {
            memcpy(mm_base + RUSH_PAGE, &ch, 8);
            mode = 10;
            /* The page looks for the unit in the map's list of the army and shows the first one if it is not there. The map
             * fills that list when it is made and after a page or a shop, so a unit that came with a card is still missing. */
            if (list) index = (uint8_t)((unsigned (*)(void *))COOP_ENGINE(0x348790))(list);
        }
    }
    rush.page = 0;
    return ((uintptr_t (*)(unsigned, void *, unsigned))rush_next_party)(mode, list, index);
}
/* A save has been read and the game asks which scene comes next. A Rush save leads
 * to the world map, or back into the battle it was written in (rush_quick.h). */
static void rush_arrive(void) {
    const int fought = rush_run() && mm_base[0xd52081];
    rush_restore();
    rush_forget();
    rush.loaded = 1;
    LARGE_INTEGER clock;
    QueryPerformanceCounter(&clock);
    rush_day = ((uint32_t)clock.QuadPart ^ (uint32_t)GetTickCount64() * 2654435761u) | 1;
    if (fought && qs_resume()) return;
    if (fought && !ir_on()) {                                /* nobody has run away from it */
        rush_run()->fight = 0;
        rush.note = L"That battle could not be taken up again. Here are your three battles.";
    }
    if (rush_run()) {
        const uint16_t zero = 0;
        memcpy(mm_base + RE_MODE, &zero, 2);
        memcpy(mm_base + RUSH_STAGE_NOW, &zero, 2);
        mm_base[0xd52081] = mm_base[0xd525ec] = mm_base[0xd52091] = mm_base[0xd5208a] = 0;
    }
}
static uintptr_t rush_scene_title(void) { rush_arrive(); return ((uintptr_t (*)(void))rush_next_scene[0])(); }
static uintptr_t rush_scene_map(void) { rush_arrive(); return ((uintptr_t (*)(void))rush_next_scene[1])(); }
