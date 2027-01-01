/* Rush mode (Steam 1.0.8). Off unless menu-mods.ini has [RushMode] Enabled=1 (Integrated mods > Rush Mode in the
 * editor, which also puts rush-mode.dat beside the game).
 *
 * rush_title.h puts Rush on the title menu and gives it its own save files,
 * rush_run.h begins a run and keeps its record, rush_iron.h is the run that is
 * never taken back, this file is the main screen and the battles. Main screen: the world map stays loaded but its step and input calls are
 * skipped while our own picture covers it (the same hold Versus Settings
 * uses). Battles: a rolled map, start and enemy list are written over random
 * stage 211 and started with the random-encounter sequence (bank C, mode word
 * 1), so formation, battle, victory and EXP screens are the game's own.
 * Every edited table goes back as soon as the world map is idle again. */
#include <stdarg.h>
static void rush_log(const char *format, ...);
#include "rush_data.h"
#include "rush_rite.h"
#include "rush_circle.h"
#include "rush_stand.h"

enum {
    RUSH_STAGE = 211, RUSH_COMMAND = 0x71b1, RUSH_ARMY = 0xeee658, RUSH_SOLDIER = 0x7e0, RUSH_PLACES = 105,
    RUSH_CHARIOT_GOAL = 56,                 /* the objective "Win without using the Chariot Tarot.": there is none in a run */
    RUSH_GOTH = 0xeee5e0, RUSH_WORLD = 0xf2eef8, RUSH_STAGE_NOW = 0xd525e8, RUSH_POOL_BYTES = 528 * 22, RUSH_PAIR_BYTES = 640 * 2,
};
/* Rewards no stock objective pool uses. They hold our prizes for one battle. */
static const uint8_t rush_reward_id[RUSH_GOALS] = {134, 135, 136};

static SRWLOCK rush_lock = SRWLOCK_INIT;
static struct {
    RushFrame ui;                       /* under rush_lock */
    int mx, my;                         /* under rush_lock */
    unsigned act;                       /* under rush_lock: what was chosen */
    ULONGLONG opened, closed;           /* under rush_lock */
    volatile LONG ready, want;
    HWND volatile window;
    uint8_t *held;                      /* world map object we are covering */
    unsigned phase, calm, victory, battles, won, release, away, back, pad_held, wait, rolled_army, rolled_level;
    ULONGLONG last, repeat_at;
    POINT pointer;
    uint32_t seed;
    int row;                            /* ini ShiftMenu=1: also open from the Shift menu and with F11, on any save */
    int loaded;                         /* a save was read or a run begun: look at its record */
    unsigned page, shop;                /* army place + 1 whose page to open; shop to open */
    RushLook look[RUSH_LOOKS];          /* the bodies of the next roll */
    int looks; unsigned look_wait, rolls, heard, passed; uint64_t clicked;
    int rang, turned;
    RushLook shade[RUSH_SHADES];        /* the dark figures on the card of a new unit */
    unsigned shaded, choices, dealt, counting, drums;      /* the choice of a reward: cards heard so far; money sound running, drums running */
    const wchar_t *note;                /* the line on top when the screen opens next */
    int fresh;                          /* roll three new battles then */
    uint64_t stepped;                   /* when the title menu made its last step */
    RushCard battle;
    int left;                           /* the party formation was left, the battle never began */
    unsigned entered;                   /* the card of this battle, and what the rivals drew for a battle that was left like that */
    struct { uint32_t key, roll; } entry[RUSH_CARDS];
} rush;
static struct {
    uint8_t *stage, *route, *origin, *pools, *pairs, *loot, *reward[RUSH_GOALS], *home;
    uint16_t map; uint8_t corner[2];           /* a map the game has no starting places for: ours */
    uint8_t stage_row[230], route_map[2], route_song, origin_row[12], reward_row[RUSH_GOALS][12];
    uint8_t pool_rows[RUSH_POOL_BYTES], pair_rows[RUSH_PAIR_BYTES], loot_row[24];
    int live;
} rush_saved;

static void rush_log(const char *format, ...) {
    char line[400];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(line, sizeof line - 3, format, args);
    va_end(args);
    if (n < 0) return;
    strcat(line, "\r\n");
    mm_log(line);
}
static unsigned rush_random(unsigned n) {
    rush.seed ^= rush.seed << 13;
    rush.seed ^= rush.seed >> 17;
    rush.seed ^= rush.seed << 5;
    return n ? rush.seed % n : 0;
}
static int rush_covering(void), rush_showing(void), rush_aside(void), rush_deaf(void), ir_on(void);
static ULONGLONG sq_from(ULONGLONG closed, ULONGLONG now);
int rush_snapshot(RushFrame *out) {
    if (rush_aside()) return 0;
    AcquireSRWLockShared(&rush_lock);
    const ULONGLONG now = GetTickCount64();
    unsigned fade = 0;
    if (rush_showing()) fade = now - rush.opened >= 200 ? 255 : (unsigned)(now - rush.opened) * 255 / 200;
    else if (!rush.ui.open && rush.closed && now - sq_from(rush.closed, now) < 260) fade = 255 - (unsigned)(now - sq_from(rush.closed, now)) * 255 / 260;
    /* The rule of the Palace before the first turn: over the battle, which goes on. */
    const int night = rush_covering(), banner = !fade && !night && rush.phase && rush.ui.hall.banner && rush_ms() - rush.ui.hall.banner_at < PB_END;
    const int tell = !fade && !night && rush.phase && rush.ui.hall.tell && rush_ms() - rush.ui.hall.tell_at < PT_END;       /* and what is left of a prize that dwindles */
    /* The panel of Iron Mode beside the title menu. */
    const int panel = rush.ui.iron.panel && rush_ms() - rush.stepped < 250 && !(rush.ui.iron.panel_out && rush_ms() - rush.ui.iron.panel_out > IT_OUT);
    const int page = rush.ui.opt.open && rush_ms() - rush.stepped < 250;
    const int any = fade || night || rush.ui.ask || rush.ui.ended || banner || tell || panel || page;
    if (any) {
        *out = rush.ui;
        if (!banner) out->hall.banner = 0;
        if (!tell) out->hall.tell = 0;
        if (!panel) out->iron.panel = 0;
        if (!page) out->opt.open = 0;
        out->fade = fade;
        out->night = night || fade == 255;
        out->pointer_x = rush.mx;
        out->pointer_y = rush.my;
    }
    ReleaseSRWLockShared(&rush_lock);
    return any;
}
static void rush_say(const wchar_t *text) {
    wcsncpy(rush.ui.message, text, 127);
    ++rush.ui.version;
}

/* ---- the player's army and the three rolled battles ---- */
/* A class can have a look of its own that goes before the person's (class +0x59). The game has it for the Dark Priest,
 * a run also for the Princess: the story shows Catiua as one by its chapter, and a run stays in the first. */
static int rush_own_look(unsigned job) {
    const EsTable jobs = es_table(0xd68338, 0x96);
    return jobs.rows && job < jobs.count && jobs.rows[job * jobs.stride + 0x59] == 1;
}
/* Four bonus objectives take a spell: to heal, to remove a debuff, to exorcise, to buff an ally. Can this soldier cast one of them already, and is it at
 * hand (ready, in the bag, or in the first town's shop)? A bit each. Two objectives are ours, in rows the game never uses and has no words for
 * (12 and 15; rush_goal.h counts them): find buried treasure, buff an ally. */
enum { RUSH_BY_HEALING = 9, RUSH_BY_CURING = 10, RUSH_BY_EXORCISM = 11, RUSH_TREASURE = 12, RUSH_BY_BUFFING = 15, RUSH_UNHURT = 1, RUSH_REVIVE = 17, RUSH_NO_RANGED = 58, RUSH_RECRUIT = 8,
       RUSH_HAND = 57, RUSH_LEDGE = 64, RUSH_PIT = 61, RUSH_KNOCK = 5, RUSH_FINISH = 62, RUSH_BACK = 63, RUSH_CAN_FINISH = 1, RUSH_STEADFAST = 191,
       RUSH_SPELLS = 1u << RUSH_BY_HEALING | 1u << RUSH_BY_CURING | 1u << RUSH_BY_EXORCISM | 1u << RUSH_BY_BUFFING };
static const struct { uint16_t item, goal; } rush_spell_for[] = {
    {1290, RUSH_BY_HEALING}, {1289, RUSH_BY_CURING},                                    /* Heal, Ease */
    {1271, RUSH_BY_EXORCISM}, {1364, RUSH_BY_EXORCISM},                                 /* Exorcism, Banish */
    {1163, RUSH_BY_BUFFING}, {1314, RUSH_BY_BUFFING}, {1276, RUSH_BY_BUFFING},           /* Instill Air, Instill Shadow, Boon of Swiftness */
    {1395, RUSH_BY_BUFFING}, {1396, RUSH_BY_BUFFING}, {1399, RUSH_BY_BUFFING},           /* Decoy, Bridle, Lion Dance */
    {1407, RUSH_BY_BUFFING}, {1410, RUSH_BY_BUFFING},                                   /* Ardent Conga, Stirring Folclore */
    {1353, RUSH_BY_BUFFING}, {1354, RUSH_BY_BUFFING}, {1355, RUSH_BY_BUFFING}, {1360, RUSH_BY_BUFFING}};      /* Gift of Renewal, Nullify Strike, Negate Spell, Holy Shield */
static unsigned rush_casts;                                  /* what the army can */
static int rush_doors;                                       /* the five objectives in the rows of the story's doors can be counted (rush_goal.h) */
static int rush_door(unsigned condition) { return condition == RUSH_HAND || condition == RUSH_PIT || condition == RUSH_LEDGE || condition == RUSH_FINISH || condition == RUSH_BACK; }
static unsigned rg_spell_level(unsigned job, const uint8_t *book, const EsTable *jobs, const EsTable *fx, const EsTable *sets);
static int rg_at_hand(const uint8_t *ch, unsigned id);
static unsigned rush_can_cast(const uint8_t *ch) {
    const EsTable jobs = es_table(0xd68338, 0x52), fx = es_table(0xd68348, 0x92), sets = es_table(0xd68350, 1), goods = es_table(0xd68318, 0x35);
    unsigned can = 0;
    for (unsigned i = 0; i < 8; ++i) if (re_u16(ch + 0x34 + 2 * i)) can = RUSH_CAN_FINISH;       /* the finishing moves the game has given them */
    if (!jobs.rows || !fx.rows || !sets.rows || goods.count <= 1410 - 1000) return can;
    for (unsigned k = 0; k < sizeof rush_spell_for / sizeof *rush_spell_for; ++k) {
        const unsigned item = rush_spell_for[k].item, level = rg_spell_level(ch[0x49], goods.rows + (item - 1000) * goods.stride, &jobs, &fx, &sets);
        if (level && level <= ch[0x4a] && !(can >> rush_spell_for[k].goal & 1) && rg_at_hand(ch, item)) can |= 1u << rush_spell_for[k].goal;
    }
    return can;
}
static unsigned rush_read_army(RushUnit *unit, unsigned *shown, unsigned *top, uint8_t jobs[256]) {
    unsigned total = 0;
    *shown = *top = 0;
    memset(jobs, 0, 256);
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER, *ch = soldier + 0x40;
        const unsigned sheet = re_u16(ch), job = ch[0x49];
        if (!soldier[0] || !job || job >= rush_data.n_classes || sheet >= rush_data.n_sheets) continue;
        rush_casts = total++ ? rush_casts | rush_can_cast(ch) : rush_can_cast(ch);
        jobs[job] = 1;
        if (*shown >= RUSH_UNITS) continue;
        RushUnit *u = unit + (*shown)++;
        const RushSheet *s = rush_data.sheets + sheet;
        const RushClass *k = rush_data.classes + job;
        memset(u, 0, sizeof *u);
        u->place = (uint16_t)i;
        u->sex = ((int (*)(void *))COOP_ENGINE(0x333440))(ch) == 1;
        if (s->actor && !rush_own_look(job)) { u->actor = s->actor; u->family = s->family; u->palette = s->palette; }
        else { u->actor = u->sex && k->female ? k->female : k->male; u->family = k->family; u->palette = k->palette; }
        if (u->palette == 255) u->palette = 0;
        u->face = re_u16(ch + 4);                             /* the game keeps the portrait number here */
        u->job = (uint8_t)job;
        u->level = ch[0x4a];
        u->element = ch[0x4d];
        if (u->level > *top) *top = u->level;
        const char *name = ((const char *(*)(void *))COOP_ENGINE(0x332e10))(ch);
        if (!name || !mm_readable(name, 1) || !MultiByteToWideChar(CP_UTF8, 0, name, -1, u->name, 32)) wcscpy(u->name, L"Soldier");
        u->name[31] = 0;
    }
    return total;
}
/* gear: the story level this soldier was taken at. Skills, bag and gear belong to it. */
static int rush_foe_fits(const RushFoe *f, unsigned job, unsigned level, unsigned back) {
    return f->job == job && f->gear <= level + 2 && f->gear + back >= level;
}
/* A soldier of this class as the story has them around this level: not from later
 * than two levels on, and not long before. If the story has none yet, its first ones
 * (rush_dress takes away what is too good); then one of the recruits. */
static unsigned rush_foe_near(unsigned job, unsigned level, unsigned back) {
    unsigned n = 0, pick = 0xffff;
    for (unsigned i = 0; i < rush_data.n_foes; ++i)
        if (rush_foe_fits(rush_data.foes + i, job, level, back) && !rush_random(++n)) pick = i;
    if (n) return pick;
    if (back < 50) return rush_foe_near(job, level, back < 6 ? 12 : 50);
    unsigned first = 255;
    for (unsigned i = 0; i < rush_data.n_foes; ++i) {
        if (rush_data.foes[i].job != job || rush_data.foes[i].gear > first) continue;
        if (rush_data.foes[i].gear < first) { first = rush_data.foes[i].gear; n = 0; }
        if (!rush_random(++n)) pick = i;
    }
    if (n) return pick;
    for (unsigned i = 0; i < rush_data.n_roll; ++i)
        if (rush_data.heroes[i].job == job && !rush_data.heroes[i].pad && !rush_random(++n)) pick = rush_data.n_foes + i;
    return pick;
}
static unsigned rush_foe_row(unsigned job, unsigned level) { return rush_foe_near(job, level, 5); }
/* Later in a run the enemies come more and more often in the upgraded class of theirs, which has
 * 15 points more in every main stat: a Warrior as a Gladiator. Four in a hundred at level 20,
 * nearly half at level 30, all from level 44 on. The story has most of them from level 40 to 45. In a run
 * that stays low they come too: two in a hundred in the twentieth battle, two more in each one after it. */
enum { RUSH_LATER = 20, RUSH_LATER_MORE = 4, RUSH_LATE = 19, RUSH_LATE_MORE = 2 };
static unsigned rush_foe_later(unsigned row, unsigned level) {
    const unsigned share = max(level < RUSH_LATER ? 0 : (level - RUSH_LATER + 1) * RUSH_LATER_MORE, rush.won < RUSH_LATE ? 0 : (rush.won - RUSH_LATE + 1) * RUSH_LATE_MORE);
    if (!share || row >= rush_data.n_foes || !rush_data.foes[row].later) return row;
    if (rush_random(100) >= share) return row;
    const unsigned other = rush_foe_row(rush_data.foes[row].later, level);
    return other < rush_data.n_foes ? other : row;
}
/* Three are never offered any more (the user, 28 December 2026): "Win without using a ranged weapon attack or casting stones." speaks against half
 * the classes, and no battle of the story has it; "Perform an action to revive an incapacitated ally." makes the player let somebody fall; "Use a
 * recruit skill." does not fit this mode. Their places in the list stay, so that saved battles keep their objectives. */
static int rush_goal_out(unsigned condition) { return condition == RUSH_NO_RANGED || condition == RUSH_REVIVE || condition == RUSH_RECRUIT; }
/* An objective this army can meet: it has the class, or somebody who can cast such a spell. */
static int rush_goal_fits(const RushGoal *g, unsigned tier, const uint8_t jobs[256]) {
    if (g->tier != tier || g->condition == RUSH_CHARIOT_GOAL || rush_goal_out(g->condition) || ((g->condition == RE_CARD_CONDITION || g->condition == RUSH_HAND) && re_cards_off)) return 0;
    if (rush_door(g->condition) && !rush_doors) return 0;
    if (g->condition == RUSH_FINISH && !(rush_casts & RUSH_CAN_FINISH)) return 0;
    if (g->condition < 32 && RUSH_SPELLS >> g->condition & 1 && !(rush_casts >> g->condition & 1)) return 0;
    for (unsigned j = g->need; j && j <= max(g->need, g->last); ++j) if (jobs[j]) return 1;
    return !g->need;
}
static int ev_undead(const uint8_t *row), pd_all_undead(void);
/* One who can be laid to rest: the spells take only an undead who is down already, and the battle is over with the last enemy who stands, or with the
 * leaders. So somebody else has to be there still (the user, 29 December 2026: it "can almost never be fulfilled against a single undead"). */
static int rush_undead_on(const RushCard *card) {
    const int all = pd_all_undead();
    unsigned leaders = 0;
    for (unsigned i = 0; i < card->foes && i < RUSH_FOES; ++i) leaders += rush_leads(card, i) != 0;
    for (unsigned i = 0; card->foes > 1 && i < card->foes && i < RUSH_FOES; ++i) {
        const RushFoe *f = rush_foe(card->foe_row[i]);
        if (f && (all || ev_undead(f->row)) && (leaders != 1 || !rush_leads(card, i))) return 1;
    }
    return 0;
}
/* A pit or ledges beside the battle, and enemies who come to harm there: the game brings back whoever flies or teleports (0x451890), they jump down
 * any height, and Steadfast and Deathproof cannot be pushed at all. One other among them is enough: to get at that one
 * is part of the game (the user, 28 December 2026). */
static int rush_sinks(const RushFoe *f) {
    enum { WAY = 0x4e, OWN_WAY = 0x30, TELEPORTS = 4, FLIES = 5, DEATHPROOF = 179, JUMPS = 183, LEAPS = 184 };
    const EsTable jobs = es_table(0xd68338, WAY + 1), sheets = es_table(0xd68340, OWN_WAY + 1);
    const unsigned sheet = re_u16(f->row + 2);
    unsigned way = sheet < sheets.count && sheets.rows ? sheets.rows[sheet * sheets.stride + OWN_WAY] : 0;
    if (!way && jobs.rows && f->job < jobs.count) way = jobs.rows[f->job * jobs.stride + WAY];
    if (!way || way == TELEPORTS || way == FLIES || way > 11) return 0;
    for (unsigned i = 0; i < 4; ++i) { const unsigned s = re_u16(f->row + 0x22 + 4 * i); if (s == RUSH_STEADFAST || s == DEATHPROOF || s == JUMPS || s == LEAPS) return 0; }
    return 1;
}
static int rush_push(const RushCard *card, unsigned ground) {
    unsigned n = 0;
    if (card->start >= rush_data.n_starts || rush_data.starts[card->start].size > 2 || !(rush_data.starts[card->start].pad & ground)) return 0;
    for (unsigned i = 0; i < card->foes && i < RUSH_FOES; ++i) { const RushFoe *f = rush_foe(card->foe_row[i]); n += f && rush_sinks(f); }
    return n != 0;
}
/* Three objectives a single push could meet: one of them is enough for a battle. */
static int rush_pushes(unsigned condition) { return condition == RUSH_KNOCK || condition == RUSH_LEDGE || condition == RUSH_PIT; }
/* May this objective stand in place k of the card, beside the one in the other of the last two places? The last place has the hard ones; where there
 * is none of them, one more of the middle ones. */
static int rush_goal_may(const RushCard *card, unsigned k, unsigned goal, const uint8_t jobs[256]) {
    if (goal >= rush_data.n_goals) return 0;
    const RushGoal *g = rush_data.goals + goal;
    if (!k) return rush_goal_fits(g, 0, jobs);
    const unsigned other = card->goal[k == 1 ? 2 : 1], beside = other < rush_data.n_goals ? rush_data.goals[other].condition : 0;
    if (g->condition == beside) return 0;
    if (g->condition == RUSH_BY_EXORCISM && !rush_undead_on(card)) return 0;
    if (g->condition == RUSH_BY_BUFFING && card->bring < 2) return 0;                /* somebody else has to be there for it, see gl_tally */
    if (rush_pushes(g->condition) && rush_pushes(beside)) return 0;
    if ((g->condition == RUSH_PIT && !rush_push(card, RUSH_CHASM)) || (g->condition == RUSH_LEDGE && !rush_push(card, RUSH_DROP))) return 0;
    return rush_goal_fits(g, k, jobs) || (k == 2 && rush_goal_fits(g, 1, jobs));
}
static unsigned rush_goal(unsigned tier, const uint8_t jobs[256], const RushCard *card) {
    unsigned n = 0, pick = 255;
    /* The last place: each of the hard ones as often as all the middle ones together. Exorcism comes later (rush_undead_goals). */
    for (unsigned i = 0; tier == 2 && i < rush_data.n_goals; ++i)
        if (rush_data.goals[i].tier == 2 && rush_data.goals[i].condition != RUSH_BY_EXORCISM && rush_goal_may(card, tier, i, jobs) && !rush_random(++n)) pick = i;
    if (n && rush_random(n + 1)) return pick;
    n = 0; pick = 255;
    for (unsigned i = 0; i < rush_data.n_goals; ++i) {
        const RushGoal *g = rush_data.goals + i;
        if ((tier && g->tier != 1) || !rush_goal_may(card, tier, i, jobs)) continue;
        /* Class goals are many; take each of them half as often. */
        if (g->need && rush_random(2)) continue;
        if (!rush_random(++n)) pick = i;
    }
    return pick;
}
#include "rush_stance.h"
#include "rush_crowd.h"
/* How many there are for each of ours, who they are, and how they come. */
static unsigned rush_odds(const RushCard *c) {               /* 100: as many as we are, and nobody special */
    const unsigned odds = min(max(100u * c->foes / max(c->bring, 1u), 100u), 250u);
    unsigned more = c->what == EV_WAVES || c->what == EV_THREE ? 120 : 100;
    for (unsigned i = 0; i < c->foes; ++i) {
        const RushFoe *f = rush_foe(c->foe_row[i]);
        if (!f) continue;
        if (!i && c->what == EV_LEADER) more += f->least ? 100 : 50;
        else more += pe_upgraded(f->job) || tr_role(f->job) == TR_BEAST ? 3 : 0;
    }
    return odds * more / 100;
}
/* How hard a battle is for this part of the run, 0 to 2: about every third one is harder than usual, about every tenth much harder. */
static unsigned rush_hard(const RushCard *c, unsigned won) {
    if (won + 1 >= PS_FROM) { const unsigned share = ps_share(c, won); return share >= 109 ? 2 : share >= 103; }       /* by the strength of everybody in it */
    const unsigned odds = rush_odds(c), usual = 112 + min(won, 30u) * 11 / 5;
    return odds >= usual + 35 ? 2 : odds >= usual;
}
/* A run speeds up twice (the user, 29 December 2026: "keep the beginning basically as it is and accelerate a little around level 20 and a little more
 * around level 30 to 35", meant as victories; "do middle for now"; and the objectives with it, "when exp starts ramping and the enemy difficulty starts
 * ramping and the store starts costing more money"). Nothing changes up to victory from[0]; then two climbs, each over a few victories so that no
 * battle jumps. exp: for everybody who fought, 100 before. coins: of the objectives, in percent; gear for one soldier costs 14,000 in the shop at
 * victory 21 and 44,500 at 39, so what a battle's coins buy stays the same instead of falling by a third. The plan: output/rush-mode/exp-plan.md. */
enum { RUSH_CLIMBS = 2 };
static struct { int from[RUSH_CLIMBS], over[RUSH_CLIMBS], exp[RUSH_CLIMBS], coins[RUSH_CLIMBS]; } rush_ramp = {{17, 29}, {6, 7}, {250, 600}, {120, 160}};
static int rush_climb(int victory, int is, const int to[RUSH_CLIMBS]) {
    for (unsigned k = 0; k < RUSH_CLIMBS && victory > rush_ramp.from[k]; ++k) is += (to[k] - is) * min(victory - rush_ramp.from[k], rush_ramp.over[k]) / rush_ramp.over[k];
    return is;
}
/* A victory pays no Goth (user, 25 December 2026): the money of a run is in the coins of the bonus objectives. What an objective comes to grows with
 * the run; the easy one pays one and a half times that sum, the next one two and a half, the hard one three and a half times. A harder battle pays a
 * little more, and rush_better gives it better prizes. */
static unsigned rush_worth(const RushCard *c, unsigned won) {
    const unsigned w = min(won, 40u);
    return (900 + 140 * w + 11 * w * w / 2) * (100 + 15 * rush_hard(c, won)) / 100 * (unsigned)rush_climb((int)won + 1, 100, rush_ramp.coins) / 100 * ps_pay(won + 1) / 100;
}
static unsigned rush_coins(const RushCard *c, unsigned won, const RushPrize *p) {
    if (p->kind != 1 || p->count || !p->goth) return 0;
    return min(max((rush_worth(c, won) * (2 * p->tier + 3u) / 2 + p->goth / 2u) / p->goth, 1u), 99u);
}
static int rush_pays_coins(const RushCard *card) { for (unsigned k = 0; k < RUSH_GOALS; ++k) if (card->prize[k] < rush_data.n_prizes && rush_coins(card, 0, rush_data.prizes + card->prize[k])) return 1; return 0; }
static unsigned rush_coin_prize(const RushCard *card, unsigned tier) {      /* the coins this comes to a handful of; if none does, the dearest: no pile holds more than 99 */
    unsigned n = 0, pick = 255, least = 0;
    for (int strict = 1; strict >= 0 && !n; --strict)
        for (unsigned i = 0; i < rush_data.n_prizes; ++i) {
            const RushPrize *p = rush_data.prizes + i;
            const unsigned coins = p->tier == tier ? rush_coins(card, rush.won, p) : 0;
            if (strict ? coins >= 2 && coins <= 20 && !rush_random(++n) : coins && p->goth > least) { pick = i; least = p->goth; n += !strict; }
        }
    return pick;
}
/* Level Up Charms help those who stayed behind (the user: "they help the player manage levels"). Once everybody is at 50 there is nobody they could help. */
enum { RUSH_LEVEL_UP = 1626 };
static int rush_behind(void) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) { const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER; if (soldier[0] && soldier[0x8a] < 50) return 1; }
    return 0;
}
static unsigned rush_mark_weight(unsigned id);
/* One objective may roll a book or orb. The primary draw still has just 1/2/5/9
 * chances at army levels 10/15/20/25. The size of the book list cannot inflate it. */
static int rush_prize_fits(const RushPrize *p, unsigned level, const RushCard *card, unsigned have) {
    if (p->level > level || (p->top && p->top < level)) return 0;
    for (unsigned k = 0; k < have; ++k) {
        const RushPrize *q = rush_data.prizes + card->prize[k];
        if (q->item == p->item && q->kind == p->kind) return 0;
        if (p->pool == RP_SLOT && (q->pool == RP_SLOT || q->pool == RP_BOOK || q->pool == RP_ORB)) return 0;
    }
    return 1;
}
static unsigned rush_prize_from(unsigned pool, unsigned level, const RushCard *card, unsigned have) {
    unsigned total = 0, pick = 255;
    for (unsigned i = 0; i < rush_data.n_prizes; ++i) {
        const RushPrize *p = rush_data.prizes + i;
        if (p->pool != pool || !rush_prize_fits(p, level, card, have)) continue;
        const unsigned weight = pool == RP_MARK ? rush_mark_weight(p->item) : 1;
        total += weight;
        if (rush_random(total) < weight) pick = i;
    }
    return pick;
}
static unsigned rush_thing_of(unsigned tier, unsigned level, const RushCard *card, unsigned have, int behind) {       /* behind: one of those behind the door */
    unsigned n = 0, pick = 255;
    for (unsigned i = 0; i < rush_data.n_prizes; ++i) {
        const RushPrize *p = rush_data.prizes + i;
        if (p->tier != tier || (p->door == RP_NEVER) != behind || p->pool == RP_BOOK || p->pool == RP_ORB) continue;
        if (p->kind == 1 && (!p->count || p->item == PG_OBERYTH || (p->item == RUSH_LEVEL_UP && !rush_behind()))) continue;
        if (rush_prize_fits(p, level, card, have) && !rush_random(++n)) pick = i;
    }
    return pick;
}
/* Anything but coins; none of the first ones on the card. */
static unsigned rush_thing(unsigned tier, unsigned level, const RushCard *card, unsigned have) {
    const unsigned pick = rush_thing_of(tier, level, card, have, 0);
    if (pick >= rush_data.n_prizes) return pick;
    const RushPrize *p = rush_data.prizes + pick;
    if (p->pool == RP_MARK) return rush_prize_from(RP_MARK, level, card, have);
    if (p->pool == RP_SLOT) {
        const unsigned pool = level < 15 || rush_random(100) < 70 ? RP_BOOK : RP_ORB;
        return rush_prize_from(pool, level, card, have);
    }
    const unsigned stat = p->door == RP_DOOR ? rush_thing_of(tier, level, card, have, 1) : 255;
    return stat != 255 ? stat : pick;
}
static unsigned rush_prize(unsigned tier, unsigned level, const RushCard *card, unsigned have) {
    return rush_random(100) < (tier ? 35u : 45u) ? rush_coin_prize(card, tier) : rush_thing(tier, level, card, have);
}
/* What a harder battle offers: the easy objective pays what the next one does elsewhere, in the hardest ones that one pays like the third too. Coins stay
 * coins. Once it is known who fights there. */
static void rush_better(RushCard *card, unsigned level) {
    const unsigned hard = rush_hard(card, rush.won);
    for (unsigned k = hard; k-- > 0;) {
        const RushPrize *p = rush_data.prizes + card->prize[k];
        RushCard rest = *card;
        unsigned pick = 255;
        if (p->tier != k || p->item == PG_OBERYTH) continue;
        rest.prize[0] = card->prize[(k + 1) % RUSH_GOALS]; rest.prize[1] = card->prize[(k + 2) % RUSH_GOALS];
        for (unsigned attempt = 0; attempt < 12 && pick == 255; ++attempt) {
            pick = rush_coins(card, rush.won, p) && !attempt ? rush_coin_prize(card, k + 1) : rush_thing(k + 1, level, &rest, 2);
            if (pick == rest.prize[0] || pick == rest.prize[1]) pick = 255;
        }
        if (pick != 255) card->prize[k] = (uint8_t)pick;
    }
}
/* One of the three pays in coins at least. */
static void rush_sure_coins(RushCard *card, unsigned tiers) {
    if (rush_pays_coins(card)) return;
    const unsigned k = rush_random(tiers), coin = rush_coin_prize(card, k);
    if (coin != 255) card->prize[k] = (uint8_t)coin;
}
/* bring: places for our soldiers. */
static int rush_roll_card(RushCard *card, unsigned bring, unsigned level, const uint8_t jobs[256], const RushCard *others, unsigned n_others) {
    memset(card, 0, sizeof *card);
    pe_know();
    const unsigned map = pe_map(bring, others, n_others);
    if (map == 0xffff) return 0;
    card->map = (uint16_t)map;
    card->bring = (uint8_t)bring;
    card->foes = (uint8_t)pe_foes(bring);
    if (!pe_start(card) || !pe_people(card, level, others, n_others)) return 0;
    for (unsigned k = 0; k < RUSH_GOALS; ++k) {
        for (unsigned attempt = 0; attempt < 20; ++attempt) {
            const unsigned goal = rush_goal(k, jobs, card);
            if (goal != 255) { card->goal[k] = (uint8_t)goal; break; }
            if (attempt == 19) return 0;
        }
        const unsigned prize = rush_prize(k, level, card, k);
        if (prize == 255) return 0;
        card->prize[k] = (uint8_t)prize;
    }
    rush_sure_coins(card, RUSH_GOALS);
    return 1;
}
static void rush_keep_seed(void);
static void rush_undead_goals(RushCard *card, const uint8_t jobs[256]), rush_fit_goals(RushCard *card, const uint8_t jobs[256]), fd_fit(RushCard *card, unsigned level), fd_dress(uint8_t *row, uint8_t *pair, unsigned i, const RushCard *card, unsigned level), fk_sent(const uint8_t *scene, RushCard *card);
static int fd_copies(void);
static void ev_plan(RushCard *card, unsigned level), ev_seen(const RushCard *card), ev_won(void), ev_faces(void);
static const wchar_t *ev_called(const RushFoe *f);
static const RushFoe *rush_comer(unsigned number);
static const RushWho *rush_who(const RushFoe *f);
static unsigned rush_yield(unsigned k), rush_ticket(unsigned hero);
static int rush_crewed(unsigned k);
static void le_prepare(uint8_t *row, const RushCard *card);
static unsigned le_more(uint8_t *rows, uint8_t *pairs, const RushCard *card, unsigned level, unsigned room);
/* rush_iron.h, for an iron run; in any other they do nothing. */
enum { IR_FIGHT = 1, IR_TITLE };
static int ir_restore(unsigned army, const uint8_t jobs[256]), ir_over(void), ir_rest(uint8_t *ui), ir_step_end(uint8_t *ui), ir_look(void), ir_alive(void), ir_none(void), ir_missed(void);
static void ir_keep(unsigned army, unsigned level), ir_publish(void), ir_wish(int tell), ir_then(unsigned what), ir_press(void), ir_ask(void), ir_panel(int shown), ir_farewell(uint8_t *ui);
static unsigned ir_answer(void);
/* Game thread, world map loaded. */
static int rush_roll(void) {
    RushUnit unit[RUSH_UNITS];
    RushCard card[RUSH_CARDS];
    uint8_t jobs[256];
    unsigned shown, level;
    const unsigned army = rush_read_army(unit, &shown, &level, jobs);
    if (!army) { rush_log("Rush: no units found in this save."); return 0; }
    rush_keep_seed();                          /* the same three after a load */
    uint8_t slots[RUSH_CARDS];
    pe_slots(army, slots);
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        int ok = 0;
        for (unsigned attempt = 0; attempt < 8 && !ok; ++attempt) ok = rush_roll_card(card + i, slots[i], level, jobs, card, i);
        if (!ok) { rush_log("Rush: could not roll battle %u.", i + 1); return 0; }
        rush_log("Rush: battle card %u: map %u, start %u, %u enemies %s, bring %u, objectives %u/%u/%u.", i + 1,
                 rush_data.maps[card[i].map].id, card[i].start, card[i].foes, pe_how(card + i), card[i].bring, rush_data.goals[card[i].goal[0]].condition,
                 rush_data.goals[card[i].goal[1]].condition, rush_data.goals[card[i].goal[2]].condition);
    }
    ev_plan(card, level);
    rush_undead_goals(card, jobs);             /* now it is known who fights there */
    /* Platinum Oberyth pays at the Chaos Gate: one of the three battles always has some, most often a hard one. */
    unsigned all = 0, at = 0, k = 0;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) all += 1 + rush_hard(card + i, rush.won);
    for (at = rush_random(all); at >= 1 + rush_hard(card + k, rush.won); ++k) at -= 1 + rush_hard(card + k, rush.won);
    for (unsigned i = 0; i < rush_data.n_prizes; ++i)
        if (rush_data.prizes[i].kind == 1 && rush_data.prizes[i].item == PG_OBERYTH) { card[k].prize[RUSH_GOALS - 1] = (uint8_t)i; rush_sure_coins(card + k, RUSH_GOALS - 1); }
    for (unsigned i = 0; i < RUSH_CARDS; ++i) rush_better(card + i, level);
    fd_fit(card, level);                       /* a challenge comes last and throws no dice of the run: what is offered stays the same with it and without */
    rush_fit_goals(card, jobs);
    AcquireSRWLockExclusive(&rush_lock);
    memcpy(rush.ui.card, card, sizeof card);
    memset(rush.ui.unit, 0, sizeof rush.ui.unit);
    memcpy(rush.ui.unit, unit, shown * sizeof *unit);
    rush.ui.units = shown;
    rush.rolled_army = army;
    rush.rolled_level = level;
    rush.ui.goth = re_u32(mm_base + RUSH_GOTH);
    rush.ui.won = rush.won; rush.ui.rolls = (uint8_t)pe_rolls();
    rush.ui.battles = rush.battles;
    rush.ui.selected = 0;
    rush.ui.focus = RU_CARD;
    ++rush.ui.version;
    ReleaseSRWLockExclusive(&rush_lock);
    ir_keep(army, level);
    return 1;
}

/* ---- one battle on borrowed tables ---- */
enum { BT_AT = 0x26 };                             /* where the record of a battle names its song */
static uint8_t rush_song_of(unsigned map, uint8_t usual);
enum { DG_SETS = 0xd683c8, DG_LENT = 3 };          /* rush_dig.h: what can lie in the ground; a set the game leaves empty */
static void rush_restore(void) {
    if (!rush_saved.live) return;
    rush_saved.live = 0;
    int ok = 1;
    if (re_row(RE_STAGES, 230, RUSH_STAGE) == rush_saved.stage) ok &= mm_write(rush_saved.stage, rush_saved.stage_row, 230);
    if (rv_ptr(mm_base + RE_CONTEXT + 8) == rush_saved.home) ok &= mm_write(rush_saved.route + 2, rush_saved.route_map, 2) && mm_write(rush_saved.route + BT_AT, &rush_saved.route_song, 1);
    if (rush_saved.origin && mm_readable(rush_saved.origin, 12)) ok &= mm_write(rush_saved.origin, rush_saved.origin_row, 12);
    if (re_row(RE_POOLS, 22, 0) == rush_saved.pools) ok &= mm_write(rush_saved.pools, rush_saved.pool_rows, RUSH_POOL_BYTES);
    if (re_row(RE_PAIRS, 2, 0) == rush_saved.pairs) ok &= mm_write(rush_saved.pairs, rush_saved.pair_rows, RUSH_PAIR_BYTES);
    if (rush_saved.loot && re_row(DG_SETS, 24, DG_LENT) == rush_saved.loot) ok &= mm_write(rush_saved.loot, rush_saved.loot_row, 24);
    for (unsigned k = 0; k < RUSH_GOALS; ++k)
        if (re_row(RE_REWARDS, 12, rush_reward_id[k]) == rush_saved.reward[k]) ok &= mm_write(rush_saved.reward[k], rush_saved.reward_row[k], 12);
    rush_log(ok ? "Rush: battle data restored." : "Rush: some battle data could not be restored. Restart the game.");
}
/* Where the party begins, by map and side (0x2D3E30). The game has no row for its youngest maps. */
static void *rush_next_corner[4];
static int16_t *rush_corner(unsigned k, void *bank, int16_t *out, unsigned map, unsigned side) {
    if (rush_saved.live && !rush_saved.origin && map == rush_saved.map) { out[0] = rush_saved.corner[0]; out[1] = rush_saved.corner[1]; return out; }
    return ((int16_t *(*)(void *, int16_t *, unsigned, unsigned))rush_next_corner[k])(bank, out, map, side);
}
static int16_t *rush_corner_0(void *b, int16_t *o, unsigned m, unsigned s) { return rush_corner(0, b, o, m, s); }
static int16_t *rush_corner_1(void *b, int16_t *o, unsigned m, unsigned s) { return rush_corner(1, b, o, m, s); }
static int16_t *rush_corner_2(void *b, int16_t *o, unsigned m, unsigned s) { return rush_corner(2, b, o, m, s); }
static int16_t *rush_corner_3(void *b, int16_t *o, unsigned m, unsigned s) { return rush_corner(3, b, o, m, s); }
#include "rush_dig.h"
static uint8_t *rush_route(void) {
    uint8_t *bank = rv_ptr(mm_base + RE_CONTEXT + 8);
    if (!bank || !mm_readable(bank, 8) || memcmp(bank, "PGRS", 4)) return NULL;
    const unsigned n = re_u16(bank + 6);
    if (!n || n > 64 || !mm_readable(bank, 8 + 44 * n)) return NULL;
    for (unsigned i = 0; i < n; ++i)
        if (re_u16(bank + 8 + 44 * i + 0x10) == RUSH_STAGE) return bank + 8 + 44 * i;
    return NULL;
}
static int rush_prepare(const RushCard *card, unsigned exp) {
    const RushMap *map = rush_data.maps + card->map;
    const RushStart *st = rush_data.starts + card->start;
    uint8_t *stage = re_row(RE_STAGES, 230, RUSH_STAGE), *route = rush_route(), *origin = re_row(RE_DEPLOYMENT, 12, map->id);
    uint8_t *pools = re_row(RE_POOLS, 22, 0), *pairs = re_row(RE_PAIRS, 2, 0);
    if (!stage || !route || (!origin && map->id < re_count(RE_DEPLOYMENT, 12)) || !pools || !pairs || re_count(RE_POOLS, 22) * 22 != RUSH_POOL_BYTES ||
        re_count(RE_PAIRS, 2) * 2 != RUSH_PAIR_BYTES || !mm_readable(pools, RUSH_POOL_BYTES) || !mm_readable(pairs, RUSH_PAIR_BYTES) ||
        !re_u16(stage + 0x28)) {
        rush_log("Rush: battle tables look different from the stock game (stage %d, route %d, start %d). Nothing changed.", !!stage, !!route, !!origin);
        return 0;
    }
    rush_restore();
    rush_saved.stage = stage; rush_saved.route = route; rush_saved.origin = origin; rush_saved.pools = pools; rush_saved.pairs = pairs;
    rush_saved.home = rv_ptr(mm_base + RE_CONTEXT + 8);
    memcpy(rush_saved.stage_row, stage, 230);
    memcpy(rush_saved.route_map, route + 2, 2);
    rush_saved.route_song = route[BT_AT];
    if (origin) memcpy(rush_saved.origin_row, origin, 12);
    rush_saved.map = map->id;
    rush_saved.corner[0] = st->x; rush_saved.corner[1] = st->y;
    rush_saved.loot = NULL;
    memcpy(rush_saved.pool_rows, pools, RUSH_POOL_BYTES);
    memcpy(rush_saved.pair_rows, pairs, RUSH_PAIR_BYTES);
    for (unsigned k = 0; k < RUSH_GOALS; ++k) {
        if (!(rush_saved.reward[k] = re_row(RE_REWARDS, 12, rush_reward_id[k]))) return 0;
        memcpy(rush_saved.reward_row[k], rush_saved.reward[k], 12);
    }
    rush_saved.live = 1;
    int ok = 1;
    ReBonus bonus = {0};
    bonus.count = bonus.shown = RUSH_GOALS;
    for (unsigned k = 0; k < RUSH_GOALS; ++k) {
        const RushPrize *p = rush_data.prizes + card->prize[k];
        const unsigned coins = rush_coins(card, rush.won, p);
        const uint16_t what = p->kind == 2 ? p->goth : p->item, count = (uint16_t)(p->kind == 2 ? 1 : coins ? coins : p->count);
        uint8_t row[12] = {0, p->kind};          /* rule 0: given every time */
        memcpy(row + 2, &what, 2);
        memcpy(row + 4, &count, 2);
        ok &= mm_write(rush_saved.reward[k], row, 12);
        bonus.condition[k] = rush_data.goals[card->goal[k]].condition;
        bonus.reward[k] = rush_reward_id[k];
    }
    const uint16_t pool = ok ? (uint16_t)re_bonus_pool(&bonus) : 0;
    if (!pool) { rush_log("Rush: the bonus objectives could not be set up."); rush_restore(); return 0; }
    uint8_t row[230];
    memcpy(row, stage, 230);
    row[0x0e] = st->side;
    row[0x10] = (uint8_t)card->bring; row[0x11] = 0; row[0x12] = (uint8_t)card->foes; row[0x13] = 0;
    row[0x22] = !ir_on();                         /* Retreat in the battle: not in Iron Mode (the user); the party formation has rush_leave */
    row[0x2a] = (uint8_t)exp; row[0x2b] = 0;      /* in hundreds; a run gives its own (rush_win) */
    row[0x2d] = 255; row[0xd7] = 0;               /* the party's level */
    row[0x2e] = 0; row[0xb4] = row[0xb7] = 1;     /* no level sync */
    for (unsigned i = 0; i < 5; ++i) memcpy(row + 0x30 + 2 * i, &pool, 2);
    memset(row + 0x54, 0, 60);                    /* buried treasure belongs to the old map */
    dg_bury(row, card);
    le_prepare(row, card);
    const uint8_t corner[2] = {st->x, st->y};
    const uint8_t song = rush_song_of(map->id, rush_saved.route_song);
    ok &= mm_write(stage, row, 230) && mm_write(route + 2, &map->id, 2) && mm_write(route + BT_AT, &song, 1) && (!origin || mm_write(origin + 2 * st->side, corner, 2));
    if (!ok) { rush_restore(); return 0; }
    rush_log("Rush: song %u for this battle.", song);
    rush_log("Rush: stage %u set: map %u, side %u, start %u,%u, bring %u, %u enemies, EXP %u, objective pool %u (pairings %u/%u/%u).",
             RUSH_STAGE, map->id, st->side, st->x, st->y, card->bring, card->foes, exp, pool, bonus.pair[0], bonus.pair[1], bonus.pair[2]);
    return 1;
}
/* The enemy list has just been read from the disc and its pictures are about
 * to load. Put the rolled units over it, each with the picture pair the game
 * stored beside that same unit. */
static void (*rush_next_roster)(void *);
static void rush_dress(uint8_t *row, unsigned level, unsigned from), wy_open(uint8_t *row), fk_phalanx(uint8_t *row, unsigned level);
static int qs_again(uint8_t *scene, uint8_t *pairs);
static void qs_note(const uint8_t *rows, const uint8_t *pairs, unsigned count);
/* The enemies' level is that of the highest unit the player sends out. The game works it out right after this
 * (0x2EE4D0), from the line-up that is already in the scene (twelve places from +0x0C on). */
static unsigned rush_sent;
static unsigned rush_sent_level(uint8_t *scene) {
    unsigned any = 0;
    uint32_t level = 0;
    for (unsigned i = 0; i < 12; ++i) any |= scene[0x7c + 0x3c0 * i];
    if (any) ((void *(*)(void *, uint32_t *))COOP_ENGINE(0x2ee4d0))(scene, &level);
    return level <= 50 ? level : 0;
}
static int ro_ordinary(const RushCard *card, unsigned i, const uint8_t *row);
static void rush_outfit(uint8_t *rows, const RushCard *card, unsigned level, unsigned count);
static void fd_reunion(const uint8_t (*party)[2], unsigned come);
/* room: rows there are. Returns how many were written. */
static unsigned rush_fill(uint8_t *rows, uint8_t *pairs, const RushCard *card, const uint8_t *scene, unsigned room) {
    const RushStart *st = rush_data.starts + card->start;
    uint8_t party[12][2];
    const unsigned come = ry_party(scene, card, party);
    if (scene && card == &rush.battle) fd_reunion((const uint8_t (*)[2])party, come);
    unsigned level = rush_sent ? rush_sent : 1;
    for (unsigned i = 0; i < RUSH_PLACES && !rush_sent; ++i) if (mm_base[RUSH_ARMY + i * RUSH_SOLDIER]) level = max(level, (unsigned)mm_base[RUSH_ARMY + i * RUSH_SOLDIER + 0x8a]);
    for (unsigned i = 0; i < card->foes; ++i) {
        const RushFoe *f = rush_foe(card->foe_row[i]);
        uint8_t *r = rows + 196 * i;
        if (!f) f = rush_data.foes;
        memcpy(r, f->row, 196);
        r[0x10] = 2;
        if (card->foe_row[i] < RUSH_OWN) {
            const int before = ee_preview;
            ee_preview = ro_ordinary(card, i, r);
            rush_dress(r, level, f->gear ? f->gear : 1);
            ee_preview = before;
        }       /* copies of ours have what ours have */
        if (card->foe_row[i] < rush_data.n_foes) wy_open(r);
        if (card->foe_row[i] < RUSH_OWN) fk_phalanx(r, level);
        r[8] = r[9] = r[0x11] = 0;                /* the party's level; nobody from the story */
        r[0x0a] = card->foe_tile[i][0]; r[0x0b] = card->foe_tile[i][1]; r[0x0d] = 1; r[0x10] = 2;
        r[0x0c] = (uint8_t)ry_toward(r[0x0a], r[0x0b], (const uint8_t (*)[2])party, come, st->face);
        memcpy(pairs + 8 * i, &f->actor, 4);
        memcpy(pairs + 8 * i + 4, &f->sprite, 4);
        fd_dress(r, pairs + 8 * i, i, card, level);
    }
    const unsigned n = le_more(rows, pairs, card, level, min(room, 32u));
    rush_outfit(rows, card, level, n);
    for (unsigned i = 0; i < n; ++i) rush_think(rows + 196 * i, level);
    return n;
}
static void rush_roster(uint8_t *list, uint8_t *pairs) {
    uint8_t *scene = list - 0x1d820;
    const unsigned stage = rush.phase ? re_u32(scene + 0x1d80c) : 0;     /* the scene's own copy */
    if (stage && stage != RUSH_STAGE) rush_log("Rush: a different battle (stage %u) is loading. Its enemies stay.", stage);
    if (stage == RUSH_STAGE && !qs_again(scene, pairs)) {
        uint8_t *rows = rv_ptr(scene + 0x1da68);
        int32_t count;
        memcpy(&count, scene + 0x1da70, 4);
        if (count >= (int)rush.battle.foes && count <= 64 && mm_readable(rows, 196u * (unsigned)count) && mm_readable(pairs, 8u * (unsigned)count)) {
            rush_sent = rush_sent_level(scene);
            if (fd_copies()) fk_sent(scene, &rush.battle);
            const unsigned room = (unsigned)count;
            count = (int32_t)rush_fill(rows, pairs, &rush.battle, scene, room);
            rush_sent = 0;
            memcpy(scene + 0x1da70, &count, 4);
            qs_note(rows, pairs, (unsigned)count);
            rush_log("Rush: %u enemies placed, %d rows of %u used.", rush.battle.foes, (int)count, room);
        } else rush_log("Rush: enemy list not usable (%d rows). The stock enemies stay.", (int)count);
    }
    rush_next_roster(list);
}
static void rush_hide(void), rush_uncover(void), rush_focus(unsigned to), ph_forget(void), gt_forget(void);
#include "rush_run.h"
#include "rush_song.h"
#include "rush_marks.h"
#include "rush_eligible.h"
#include "rush_box.h"
#include "rush_exit.h"
#include "rush_music.h"
#include "rush_still.h"
#include "rush_trials.h"
#include "rush_progress.h"
static void ir_muster(const RushUnit *unit, unsigned shown), ir_back(RushRecord *run, int victory, unsigned army);
static int rush_start(uint8_t *ui) {
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    AcquireSRWLockShared(&rush_lock);
    rush.battle = rush.ui.card[rush.entered = rush.ui.selected];
    ReleaseSRWLockShared(&rush_lock);
    rush.left = 0;
    rv_entry_again = rush.entry[rush.entered].key == rush_card_key(&rush.battle) ? rush.entry[rush.entered].roll : 0;
    rush_read_army(unit, &shown, &level, jobs);
    const unsigned node = cv_location();
    uint8_t **place = node ? ((uint8_t **(*)(unsigned))COOP_ENGINE(0x3e3f80))(node) : NULL;
    if (!place || !*place || !mm_readable(*place, 3)) { rush_log("Rush: the party's place on the map is unknown."); return 0; }
    if (!rush_prepare(&rush.battle, rush_run() ? rush.battle.bring : min(140u, max(8u, level * 4)))) return 0;
    /* What an arrival stores (0x3E3360), then the random-encounter start. */
    const uint16_t zero = 0, one = 1, here = (uint16_t)re_u16(*place);
    mm_base[0xd52640] = mm_base[RE_PLACE];
    mm_base[RE_PLACE] = mm_base[0xd525ee] = (*place)[2];
    memcpy(mm_base + 0xd5263e, &zero, 2);
    memcpy(mm_base + 0xd525e4, &here, 2);
    memcpy(mm_base + 0xd525ea, &here, 2);
    uint8_t *context = mm_base + RE_CONTEXT;
    void *screen = mm_base + RE_BANK_SCREEN, *state = mm_base + RE_BANK_STATE;
    memcpy(context, &rush_saved.home, 8);
    memcpy(mm_base + RE_CURRENT_SCREEN, &screen, 8);
    memcpy(mm_base + RE_CURRENT_STATE, &state, 8);
    ((void (*)(unsigned))COOP_ENGINE(0x2d1900))(re_u16(rush_saved.route + 4));
    memcpy(mm_base + RE_LAST_SCENE, &zero, 2);
    ((void (*)(unsigned))COOP_ENGINE(0x2d19d0))(RUSH_STAGE);
    memcpy(mm_base + RE_MODE, &one, 2);
    memcpy(mm_base + RE_LAST_INVOCATION, &zero, 2);
    memcpy(mm_base + RE_STEP_WORD, &zero, 2);
    mm_base[RE_STEP_BYTE] = 0;
    ui[0x1067] = 10;
    ui[0x1068] = 0;
    qs_forget();
    rush.phase = 1;
    rush.calm = rush.victory = 0;
    if (rush_run()) rush_run()->fight = 1;
    if (ir_on()) ir_muster(unit, shown);
    rush_rivals(&rush.battle);
    pd_begin();
    wp_begin();
    op_battle(pf.on && pf.on->feat == RX_CHASM);
    if (rush_run()) pe_remember(&rush.battle);
    rush_log("Rush: battle %u started.", rush.won + 1);
    return 1;
}

#include "rush_palace.h"
#include "rush_altar.h"
/* ---- the screen: focus, keys, mouse, pad ---- */
static int rush_idle(const uint8_t *ui) {
    return ui && ui == rv_ptr(mm_base + RUSH_WORLD) && mm_readable(ui, 0x1069) && ui[0x1065] == 10 && ui[0x1066] == 1 &&
           ui[0x1067] == 1 && !ui[0x1068];
}
static int rush_outdated(unsigned army, unsigned level, const uint8_t jobs[256]) {
    if (min(army, 12u) != min(rush.rolled_army, 12u) || level > rush.rolled_level + 2 || level + 2 < rush.rolled_level) return 1;
    for (unsigned i = 0; i < RUSH_CARDS; ++i)
        for (unsigned k = 0; k < RUSH_GOALS; ++k) {
            const unsigned goal = rush.ui.card[i].goal[k];
            if (goal < rush_data.n_goals && !rush_goal_may(rush.ui.card + i, k, goal, jobs)) return 1;
        }
    return 0;
}
/* Sets the reel for the unit at this army place going. Under rush_lock. */
static void rush_begin_reel(const RushUnit *unit, unsigned shown, unsigned place) {
    for (unsigned i = 0; i < shown; ++i)
        if (unit[i].place == place) {
            rush.ui.reel = ++rush.rolls;
            rush.ui.reel_slot = i;
            rush.ui.reel_at = rush_ms() + (rush.ui.choice ? 60000 : 260);      /* rush_step_choice says when its card turns over */
            rush.ui.reel_out = 0;
            rush.ui.reel_card = rush.ui.choice != 0;
            memcpy(rush.ui.look, rush.look, sizeof rush.look);
            rush.passed = 0; rush.clicked = 0; rush.rang = rush.turned = 0;
        }
}
/* The choice of a reward begins. Under rush_lock. */
static void rush_deal(const RushOffer *offer) {
    memcpy(rush.ui.offer, offer, sizeof rush.ui.offer);
    memcpy(rush.ui.shade, rush.shade, sizeof rush.shade);
    rush.ui.choice = rush.ui.offers = ++rush.choices;
    rush.ui.choice_at = rush_ms() + 160;
    rush.ui.taken = 0;
    rush.ui.over = 1;
    rush.dealt = 0;
}
/* The three battles. fresh: 1 rolls new ones, 0 keeps them if they still suit the party, -1 keeps them.
 * In an iron run they stay in any case once the player has seen them. */
static int rush_battles(int fresh, unsigned army, unsigned level, const uint8_t jobs[256]) {
    const int kept = ir_restore(army, jobs);
    if (kept == 2) return 1;
    if (kept && fresh > 0) fresh = 0;
    if (!rush.ui.card[0].foes || (!fresh && rush_outdated(army, level, jobs))) fresh = 1;
    return fresh <= 0 || rush_roll();
}
/* A run without a soldier (from a version that let the last one go): there is nothing to come back to. An iron run ends, any
 * other goes to the title, where a save can be loaded. Not at once: the army may still be on its way. */
static unsigned rush_empty;
static void ir_leave(uint8_t *ui);
static void rush_nobody(uint8_t *ui) {
    enum { WAIT = 30 };
    if (++rush_empty < WAIT) return;
    rush_empty = 0;
    rush_log("Rush: nobody is left in this run.");
    if (ir_on()) pd.iron.over = 1; else ir_leave(ui);
}
/* fresh: see rush_battles.
 * Our screen may have come up with the map (rx.early): then only the rest is done here. */
static void rush_open(uint8_t *ui, int fresh, const wchar_t *message) {
    const RushRecord *run = rush_run();
    const uint8_t *none = NULL;
    const unsigned up = rx.early;
    memcpy(mm_base + RUSH_PAGE, &none, 8);      /* the unit whose page was open */
    if (ir_over()) { ir_farewell(ui); return; }
    /* The party may have changed since the last time, or another save was loaded. */
    if (run) { rush_rules(1); rush_muster(); rush_lessons(); rush_marks_back(); }
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    const unsigned army = rush_read_army(unit, &shown, &level, jobs);
    if (!army) { if (run) rush_nobody(ui); else rush_log("Rush: no units found in this save."); return; }
    rush_empty = 0;
    if (!rush_battles(fresh, army, level, jobs)) return;
    if (run) { rk_home(); pd_deal(run); pd_mend(); pg_deal(run); pw_tidy(); for (unsigned i = 0; i < RUSH_UNITS; ++i) if (pd.worn[i].who) pw_refresh((pd.worn[i].who >> 24) - 1u); }
    RushOffer offer[RUSH_GIFTS];
    if (run && run->choosing) rg_present(run, offer);
    AcquireSRWLockExclusive(&rush_lock);
    memset(rush.ui.unit, 0, sizeof rush.ui.unit);
    memcpy(rush.ui.unit, unit, shown * sizeof *unit);
    rush.ui.units = shown;
    rush.ui.won = rush.won; rush.ui.rolls = (uint8_t)pe_rolls();
    rush.ui.battles = rush.battles;
    rush.held = ui;
    rush.release = 0;
    rush.ui.goth = re_u32(mm_base + RUSH_GOTH);
    if (!up) {
        rush.act = 0;
        rush.pad_held = ~0u;
        rush.ui.mouse = 0;
        rush.ui.reel = rush.ui.choice = rush.ui.stall = rush.ui.stand.open = 0;
        rush.ui.hall.open = rush.ui.gate.open = 0;
    }
    if (run) { gt_publish(); ph_publish(); ph_win(); }
    ir_publish();
    if (rush.ui.hall.won) ;                                  /* the prize of the Palace first */
    else if (run && run->choosing) { if (!rush.ui.choice) rush_deal(offer); }
    else if (run && run->show && rush.looks) rush_begin_reel(unit, shown, run->show - 1u);
    if (!up) {
        rush.heard = rush.ui.focus;
        rush.ui.open = 1;
        rush.opened = GetTickCount64();
        rush_say(message);
    } else ++rush.ui.version;
    ReleaseSRWLockExclusive(&rush_lock);
    rush.back = rush.away = 0;
    if (!up) { GetCursorPos(&rush.pointer); mu_open(); }
    rx.early = rx.keys = 0;
    ir_wish(0);                                 /* back from a page, a shop, a battle: something may have changed */
    if (up) rush_way("the map rests");
    rush_log("Rush: main screen opened.");
}
/* Under rush_lock: no key for our screen now. A unit that is still to be presented, or cards on their way, come first. */
static int rush_deaf(void) { return rush_covering() && !(rx.early && rx.keys); }
static void rush_poll_mouse(void);
static void rush_poll_pad(ULONGLONG now);
static void rush_step_choice(void);
static void rush_focus(unsigned to);
/* Our screen over a map that comes up. Everything it shows is known by then; the army, the bag and
 * the map's own lists stay as they are until the map rests. Called with every step of the map. */
static void rush_early(void) {
    RushRecord *run = rush_run();
    const ULONGLONG now = GetTickCount64();
    if (!run || rush_live != 1) return;
    if (ir_over()) { if (!rx.early) ir_farewell(NULL); rush.pad_held = ~0u; return; }
    if (!rx.early) {
        RushUnit unit[RUSH_UNITS];
        uint8_t jobs[256];
        unsigned shown, level;
        const unsigned army = rush_read_army(unit, &shown, &level, jobs);
        if (!army) return;
        if (!rush_battles(rush.fresh, army, level, jobs)) return;
        /* Somebody new is seen with the roll, not before. */
        for (unsigned i = 0; run->show && i < shown; ++i)
            if (unit[i].place == run->show - 1u) { memmove(unit + i, unit + i + 1, (shown - i - 1) * sizeof *unit); --shown; }
        pd_deal(run);
        pg_deal(run);
        AcquireSRWLockExclusive(&rush_lock);
        memset(rush.ui.unit, 0, sizeof rush.ui.unit);
        memcpy(rush.ui.unit, unit, shown * sizeof *unit);
        rush.ui.units = shown;
        if (rush.ui.focus >= RU_UNIT + max(shown, 1u)) rush_focus(RU_CARD + rush.ui.selected);
        rush.ui.won = rush.won; rush.ui.rolls = (uint8_t)pe_rolls();
        rush.ui.battles = rush.battles;
        rush.ui.goth = re_u32(mm_base + RUSH_GOTH);
        rush.act = 0;
        rush.ui.mouse = rush.ui.reel = rush.ui.choice = rush.ui.taken = rush.ui.stall = rush.ui.stand.open = 0;
        rush.ui.hall.open = rush.ui.gate.open = 0;
        gt_publish();
        ph_publish();
        ph_win();
        ir_publish();
        rush.ui.open = 1;
        rush.opened = now;
        rush_say(rush.note ? rush.note : L"");
        rx.early = 1;
        rx.keys = 0;
        ReleaseSRWLockExclusive(&rush_lock);
        rush.heard = rush.ui.focus;
        rush.fresh = -1;
        rush.note = NULL;
        rush.pad_held = ~0u;
        GetCursorPos(&rush.pointer);
        mu_open();
    }
    if (run->choosing && !rush.ui.choice) {
        if (!rush.shaded) rush_line_up_shades(run->gift, RUSH_GIFTS);
        if (!rush.ui.hall.won && rush_shaded()) {
            RushOffer offer[RUSH_GIFTS];
            rg_present(run, offer);
            AcquireSRWLockExclusive(&rush_lock);
            rush_deal(offer);
            ReleaseSRWLockExclusive(&rush_lock);
        }
    }
    const unsigned keys = rush.ui.hall.won ? 1 : run->choosing ? rush.ui.choice != 0 : !run->show && !run->due && now - rush.opened > 250;
    AcquireSRWLockExclusive(&rush_lock);
    rx.keys = keys;
    ReleaseSRWLockExclusive(&rush_lock);
    if (!keys) { rush.pad_held = ~0u; return; }
    rush_poll_mouse();
    rush_poll_pad(now);
    if (rush.ui.hall.won) { ph_step_prize(); return; }
    if (rush.ui.choice) { if (!rush.ui.taken) rush_step_choice(); }          /* its sounds; a card that is taken is handed over when the map rests */
    else if (rush.heard != rush.ui.focus) { rush_sound(1); rush.heard = rush.ui.focus; }
}
static void rush_counter(int on), rush_drums(int on);
static int rush_step_join(void);
static void dn_forget(void), dn_visit(void);
static int dn_step(RushRecord *run);
static void rush_hide(void) {
    rush_counter(0);
    rush_drums(0);
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.open = 0;
    rush.closed = GetTickCount64();
    rx.cover = rx.early = rx.keys = 0;           /* whoever wants something else over the map says so afterwards */
    if (rush.ui.stall) rush.ui.stall = rush.ui.stand.open = rush.ui.choice = rush.ui.taken = rush.ui.reel = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    dn_forget();
    rush.held = NULL;
}
static void rush_focus(unsigned to) {
    /* The mouse may have lit a battle already without opening it. */
    const unsigned open = to >= RU_CARD && to < RU_CARD + RUSH_CARDS ? to - RU_CARD : rush.ui.selected;
    if (to == rush.ui.focus && open == rush.ui.selected) return;
    rush.ui.focus = to;
    rush.ui.message[0] = 0;
    rush.ui.selected = open;
    ++rush.ui.version;
}
/* Deneb's covered cards, see rush_deneb.h. Under rush_lock. */
static int dn_mine(void);
static void dn_key(unsigned key, int repeated);
static void dn_click(unsigned message);
static void dn_hover(void);
/* Which control an arrow leads to. */
static unsigned rush_step(const RushFrame *f, unsigned key) {
    const unsigned at = f->focus == RU_GO ? RU_CARD + f->selected : f->focus, units = f->units ? f->units : 1;
    if (at >= RU_UNIT) {
        const unsigned i = at - RU_UNIT;
        if (key == VK_LEFT) return RU_UNIT + (i + units - 1) % units;
        if (key == VK_RIGHT) return RU_UNIT + (i + 1) % units;
        return key == VK_UP ? RU_PLACE + i / 3 : at;
    }
    if (at >= RU_PLACE) {
        const unsigned i = at - RU_PLACE;
        if (key == VK_LEFT) return i ? at - 1 : RU_LEAVE;
        if (key == VK_RIGHT) return i < 3 ? at + 1 : at;
        return key == VK_UP ? (i == 3 && !f->iron.on ? RU_ROLL : RU_CARD + f->selected) : RU_UNIT + (i * 3 < units ? i * 3 : units - 1);
    }
    if (at == RU_ROLL) return key == VK_LEFT ? RU_CARD + RUSH_CARDS - 1 : key == VK_DOWN ? RU_PLACE + 3 : at;
    if (at >= RU_CARD) {
        const unsigned i = at - RU_CARD;
        if (key == VK_LEFT) return i ? at - 1 : RU_ICON;
        if (key == VK_RIGHT) return i + 1 < RUSH_CARDS ? at + 1 : f->iron.on ? at : RU_ROLL;
        return key == VK_DOWN ? RU_PLACE + i : at;
    }
    const unsigned i = at ? at - RU_ICON : 0;
    if (key == VK_RIGHT) return at == RU_LEAVE ? RU_PLACE : RU_CARD + f->selected;
    for (unsigned to = i; (to += key == VK_UP ? ~0u : key == VK_DOWN ? 1u : RU_ICONS) < RU_ICONS;) if (rush_icon_there(f, RU_ICON + to)) return RU_ICON + to;
    return RU_ICON + i;
}
static void rush_choose(unsigned what) {
    if (what >= RU_CARD && what < RU_CARD + RUSH_CARDS) {
        if (rush.ui.selected == what - RU_CARD) rush.act = RU_GO;
        rush_focus(what);
    } else rush.act = what;
}
/* A press while a unit is being rolled: on to the end of the spin, or close. */
static void rush_reel_press(void) {
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - rush.ui.reel_at);
    if (rush.ui.reel_out || t < RO_OPEN) return;
    if (t < RO_SETTLE - 420) rush.ui.reel_at = now - (RO_SETTLE - 420);
    else if (t >= RO_READY) rush.ui.reel_out = now;
}
/* A press while a reward is chosen: the deal hurries on, or the card under the cursor is taken. */
static void rush_choice_press(void) {
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - rush.ui.choice_at);
    if (rush.ui.taken || t < CH_FIRST) return;
    if (rush.ui.stall && t < CS_TURN) rush.ui.choice_at = rush.ui.stand.sold_at = now - CS_TURN;       /* no more waiting, but it is seen to turn over */
    else if (t < ch_ready_at(&rush.ui)) { if (!rush.ui.stall) rush.ui.choice_at = now - CH_READY; }
    else if (t >= ch_ready_at(&rush.ui) + CH_GUARD && rush.ui.over < RUSH_GIFTS) { rush.ui.taken = rush.ui.over + 1; rush.ui.taken_at = now; }
}
/* Returns 1 when the key belongs to our screen. */
static int rush_key(unsigned key, int repeated) {
    switch (key) {
    /* WASD and C (Cancel) are the game's own. Its lists do not know the arrows; here they are an extra, like the number pad. */
    case 'W': case VK_NUMPAD8: key = VK_UP; break;
    case 'A': case VK_NUMPAD4: key = VK_LEFT; break;
    case 'S': case VK_NUMPAD2: key = VK_DOWN; break;
    case 'D': case VK_NUMPAD6: key = VK_RIGHT; break;
    case VK_SPACE: case 'F': key = VK_RETURN; break;
    case 'C': case VK_BACK: case VK_F11: key = VK_ESCAPE; break;
    }
    if (rush.ui.ask) return rush_ask_key(key, repeated);
    if (op_mine()) return op_key(key, repeated);
    if (rush.ui.iron.end && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) { if (!repeated && (key == VK_RETURN || key == VK_ESCAPE)) ir_press(); return 1; }
    if (ph_mine() && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) { ph_key(key, repeated); return 1; }
    if (gt_mine() && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) { gt_key(key, repeated); return 1; }
    if (dn_mine() && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) { dn_key(key, repeated); return 1; }
    if (!rush.ui.choice && !rush.ui.reel && ph_turning() && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) { if (!repeated) ph_hurry(); return 1; }
    if (rush.ui.choice && !rush.ui.reel && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) {
        /* There is no way round the choice: Escape does nothing here. */
        rush.ui.mouse = 0;
        if (rush.ui.stall) { if (!repeated && (key == VK_RETURN || key == VK_ESCAPE)) rush_choice_press(); }
        else if (key == VK_RETURN && !repeated) rush_choice_press();
        else if (key == VK_LEFT && !rush.ui.taken) rush.ui.over = (rush.ui.over + RUSH_GIFTS - 1) % RUSH_GIFTS;
        else if (key == VK_RIGHT && !rush.ui.taken) rush.ui.over = (rush.ui.over + 1) % RUSH_GIFTS;
    } else if (rush.ui.reel && ((key >= VK_LEFT && key <= VK_DOWN) || key == VK_RETURN || key == VK_ESCAPE)) {
        if (!repeated && (key == VK_RETURN || key == VK_ESCAPE)) rush_reel_press();
    } else if (key >= VK_LEFT && key <= VK_DOWN) {
        rush.ui.mouse = 0;
        rush_focus(rush_step(&rush.ui, key));
    } else if (key == VK_RETURN) {
        if (!repeated) { rush.ui.mouse = 0; rush_choose(rush.ui.focus); }
    } else if (key == VK_ESCAPE) {
        if (!repeated) rush.act = RU_BACK;
    } else return key != VK_F3 && key != VK_F4 && key != VK_F5 && key != VK_SHIFT && key != VK_CONTROL && key != VK_MENU;
    return 1;
}
static MMDispatchFn rush_next_dispatch;
static int rush_message(const MSG *msg) {
    if (msg->message != WM_KEYDOWN && msg->message != WM_LBUTTONDOWN && msg->message != WM_LBUTTONDBLCLK && msg->message != WM_RBUTTONDOWN && msg->message != WM_MOUSEWHEEL) return 0;
    HWND root = GetAncestor(msg->hwnd, GA_ROOT);
    if (!root || root != GetForegroundWindow()) return 0;
    rush.window = root;
    const int repeated = (msg->lParam & (1L << 30)) != 0;
    int mine = 0;
    if (rush_aside()) return 0;
    AcquireSRWLockExclusive(&rush_lock);
    if (msg->message == WM_MOUSEWHEEL) {                     /* only the list of the Chaos Gate rolls */
        mine = rush.ui.ask || rush.ui.opt.open || rush_deaf() || rush_showing();
        if (mine && gt_mine() && !rush.ui.ask && !rush.ui.opt.open && !rush_deaf()) { rush.ui.mouse = 1; gt_wheel((int16_t)HIWORD(msg->wParam) > 0); }
    } else if (rush.ui.ask) {
        if (msg->message == WM_KEYDOWN) mine = rush_key((unsigned)msg->wParam, repeated);
        else { rush_ask_click(msg->message); mine = 1; }
    } else if (rush.ui.opt.open) {
        if (msg->message == WM_KEYDOWN) mine = op_mine() ? rush_key((unsigned)msg->wParam, repeated) : 1;       /* on its way out it still covers the menu below */
        else { if (op_mine()) op_click(msg->message); mine = 1; }
    } else if (rush_deaf()) mine = msg->message != WM_KEYDOWN || (msg->wParam != VK_F3 && msg->wParam != VK_F4 && msg->wParam != VK_F5 && msg->wParam != VK_SHIFT && msg->wParam != VK_CONTROL && msg->wParam != VK_MENU);
    else if (!rush_showing()) {
        if (msg->message == WM_KEYDOWN && msg->wParam == VK_F11 && rush.ready && rush.row) {
            if (!repeated) InterlockedExchange(&rush.want, 1);
            mine = 1;
        }
    } else if (msg->message == WM_KEYDOWN) mine = rush_key((unsigned)msg->wParam, repeated);
    else if (rush.ui.iron.end) { ir_press(); mine = 1; }
    else if (ph_mine()) { ph_click(msg->message); mine = 1; }
    else if (gt_mine()) { gt_click(msg->message); mine = 1; }
    else if (dn_mine()) { dn_click(msg->message); mine = 1; }
    else if (rush.ui.reel) { rush_reel_press(); mine = 1; }
    else if (rush.ui.choice) {
        const int at = ch_hit(rush.mx, rush.my);
        const int64_t t = (int64_t)(rush_ms() - rush.ui.choice_at);
        rush.ui.mouse = 1;
        if (rush.ui.stall) rush_choice_press();
        else if (msg->message != WM_RBUTTONDOWN && !rush.ui.taken) {
            if (at >= 0) rush.ui.over = (unsigned)at;
            if (at >= 0 || t < CH_READY) rush_choice_press();     /* beside the cards a click only hurries the deal */
        }
        mine = 1;
    }
    else if (ph_turning()) { ph_hurry(); mine = 1; }
    else if (msg->message == WM_RBUTTONDOWN) { rush.act = RU_BACK; mine = 1; }
    else {
        rush.ui.mouse = 1;
        const unsigned hit = rush_hit(&rush.ui, rush.mx, rush.my);
        if (hit) rush_focus(hit);
        if (hit >= RU_CARD && hit < RU_CARD + RUSH_CARDS) ;    /* pick; the button starts it */
        else rush_choose(hit);
        mine = 1;
    }
    ReleaseSRWLockExclusive(&rush_lock);
    return mine;
}
static LRESULT WINAPI rush_dispatch(const MSG *msg) {
    if (msg && rush_message(msg)) return 0;
    return rush_next_dispatch(msg);
}
static void rush_poll_mouse(void) {
    HWND window = rush.window ? rush.window : GetForegroundWindow();
    RECT r;
    POINT p;
    if (!window || window != GetForegroundWindow() || !GetCursorPos(&p)) return;
    const int moved = p.x != rush.pointer.x || p.y != rush.pointer.y;
    rush.pointer = p;
    if (!GetClientRect(window, &r) || !ScreenToClient(window, &p) || r.right <= 0 || r.bottom <= 0) return;
    const double sx = (double)r.right / RC_W, sy = (double)r.bottom / RC_H, s = sx < sy ? sx : sy;
    AcquireSRWLockExclusive(&rush_lock);
    rush.mx = (int)((p.x - r.right * .5) / s + RC_W / 2);
    rush.my = (int)((p.y - r.bottom * .5) / s + RC_H / 2);
    if (rush.ui.ask) {
        const int row = rq_hit(rush.mx, rush.my);
        if (moved) { rush.ui.mouse = 1; if (row >= 0) rush.ui.no = (unsigned)row; }
    } else if (rush.ui.opt.open) {
        if (moved && op_mine()) { rush.ui.mouse = 1; op_hover(); }
    } else if (rush.ui.iron.end) ;                            /* nothing there to point at */
    else if (ph_mine()) {
        if (moved) { rush.ui.mouse = 1; ph_hover(); }
    } else if (gt_mine()) {
        if (moved) { rush.ui.mouse = 1; gt_hover(); }
    } else if (dn_mine()) {
        if (moved) { rush.ui.mouse = 1; dn_hover(); }
    } else if (moved && !rush.ui.reel) {
        rush.ui.mouse = 1;
        const int card = ch_hit(rush.mx, rush.my);
        if (rush.ui.choice && card >= 0 && !rush.ui.taken && !rush.ui.stall) rush.ui.over = (unsigned)card;
        const unsigned hit = rush.ui.choice || rush.ui.stall ? 0 : rush_hit(&rush.ui, rush.mx, rush.my);
        /* Hovering lights a control. A battle opens up only on a click. */
        if (hit && hit != rush.ui.focus && !(hit >= RU_UNIT + rush.ui.units)) { rush.ui.focus = hit; rush.ui.message[0] = 0; ++rush.ui.version; }
    }
    ReleaseSRWLockExclusive(&rush_lock);
}
/* The controller as the game reads it, whatever make it is: 0x28dc70 puts all of them into one record at 0xce2dd0
 * (+0xc buttons, +0x1c the left stick, up is negative). Which buttons confirm and cancel depends on the
 * controller and on the player's options; they stand at +0x224 and +0x228 of [0xce4e30].
 * 1 up, 2 down, 4 left, 8 right, 0x1000 confirm, 0x2000 cancel. */
enum { RUSH_PAD = 0xce2dd0, RUSH_KEYS = 0xce4e30, RUSH_STICK = 0x40 };
static unsigned rush_pad_bits(void) {
    const uint8_t *pad = mm_base + RUSH_PAD, *keys = rv_ptr(mm_base + RUSH_KEYS);
    const uint32_t down = re_u32(pad + 0xc);
    const int x = (int8_t)pad[0x1c], y = (int8_t)pad[0x1d];
    unsigned bits = (down & 4 ? 1u : 0) | (down & 0x10 ? 2u : 0) | (down & 0x20 ? 4u : 0) | (down & 8 ? 8u : 0);
    /* A stick is never pushed quite straight: only the way it leans most counts. */
    if (!bits && abs(x) > abs(y)) bits = x >= RUSH_STICK ? 8 : x <= -RUSH_STICK ? 4 : 0;
    else if (!bits) bits = y >= RUSH_STICK ? 2 : y <= -RUSH_STICK ? 1 : 0;
    if (down & (keys ? re_u32(keys + 0x224) : 0x400u)) bits |= 0x1000;
    if (down & (keys ? re_u32(keys + 0x228) : 0x200u)) bits |= 0x2000;
    return bits;
}
static void rush_poll_pad(ULONGLONG now) {
    static const uint8_t way[4] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT};
    const unsigned bits = rush_pad_bits();
    unsigned fresh = bits & ~rush.pad_held;
    int again = 0;                                            /* held down, like a key that repeats */
    if ((bits & 15) && (bits & 15) == (rush.pad_held & 15) && now >= rush.repeat_at) { fresh |= bits & 15; rush.repeat_at = now + 110; again = 1; }
    else if (fresh & 15) rush.repeat_at = now + 380;
    rush.pad_held = bits;
    if (!fresh) return;
    AcquireSRWLockExclusive(&rush_lock);
    for (unsigned i = 0; i < 4; ++i) if (fresh >> i & 1) { rush_key(way[i], again); break; }
    if (fresh & 0x1000) rush_key(VK_RETURN, 0);
    else if (fresh & 0x2000) rush_key(VK_ESCAPE, 0);
    ReleaseSRWLockExclusive(&rush_lock);
}

/* ---- world map hooks ---- */
static void (*rush_next_tick)(void *), (*rush_next_input)(void *, void *), (*rush_next_bar)(void *, int), (*rush_next_menu)(void *, int);
static uintptr_t (*rush_next_rows)(uint8_t *, uint8_t *, unsigned, int, int, unsigned);
static void (*rush_next_result[2])(unsigned);

static void rush_give_back(uint8_t *ui) {
    /* Same refresh as leaving the map's Options dialog. */
    void *bar = rv_ptr(ui + 0x240);
    if (bar) ((void (*)(void *))COOP_ENGINE(0x3dc840))(bar);
    ((void (*)(unsigned))COOP_ENGINE(0x2ea490))(0);
    if (rv_ptr(mm_base + 0xf31f00)) ((void (*)(void *, int))COOP_ENGINE(0x3e3570))(ui, 1);
}
/* Two sounds that go on until they are told to stop: the money counter of the game's shop, and the drums of its class
 * change. The game has one call for it, all effects at once (its number is the time of the fade); voices are not among them. */
static void rush_endless(unsigned *runs, unsigned id, int on) {
    if ((unsigned)on == *runs) return;
    *runs = (unsigned)on;
    if (on) rush_sound(id);
    else ((void (*)(unsigned))COOP_ENGINE(0x2895d0))(id);
}
static void rush_counter(int on) { rush_endless(&rush.counting, RS_COUNTER, on); }
static void rush_drums(int on) { rush_endless(&rush.drums, RS_DRUMS, on); }
/* The sounds of the roll, and its end. The drums and the beat as when a class changes. */
static void rush_step_reel(void) {
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - rush.ui.reel_at);
    if (rush.ui.reel_out) {
        if (now - rush.ui.reel_out < RO_CLOSE) return;
        if (rush.rang < 2) { rush.rang = 2; rush_sound(9); }     /* in its place: the sound of every reward that arrives */
        if (now - rush.ui.reel_out < RO_CLOSE + RO_LAND) return;
        RushRecord *run = rush_run();
        if (run) run->show = 0;
        rush.looks = 0;
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.reel = 0;
        rush.ui.focus = RU_UNIT + rush.ui.reel_slot;
        rush.heard = rush.ui.focus;
        rush.ui.message[0] = 0;
        ++rush.ui.version;
        ReleaseSRWLockExclusive(&rush_lock);
    } else if (t >= RO_SETTLE) {
        if (!rush.rang) { rush.rang = 1; rush_drums(0); rush_sound(RS_BEAT); }
    } else if (t > 0) {
        if (t >= RO_DRUMS) rush_drums(1);
        const unsigned at = (unsigned)(ro_position(t) + .5f);
        if (at != rush.passed && now - rush.clicked >= 60) { rush.passed = at; rush.clicked = now; rush_sound(1); }
    }
}
/* The card of a unit does not leave. The new unit joins behind it, and when all pictures are there the
 * card turns over into the roll. Only the unit goes to the row. 0: there is nobody to show. */
static int rush_step_turn(void) {
    if (!rush.ui.reel && rush_step_join()) {
        if (!rush.ui.reel) return 1;
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.reel_at = max(rush_ms(), rush.ui.taken_at + CT_WHIRL) + CT_EDGE;
        ReleaseSRWLockExclusive(&rush_lock);
    }
    if (!rush.ui.reel) return 0;
    const uint64_t now = rush_ms();
    if (!rush.turned && now + CT_EDGE >= rush.ui.reel_at) { rush.turned = 1; rush_sound(1); }
    if (now < rush.ui.reel_at) return 1;
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.choice = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    return 1;
}
/* The choice of a reward: its sounds, the payout, and its end. */
static void rush_step_choice(void) {
    const uint64_t now = rush_ms();
    RushRecord *run = rush_run();
    AcquireSRWLockShared(&rush_lock);
    const unsigned over = rush.ui.over, taken = rush.ui.taken;
    const int64_t t = (int64_t)(now - rush.ui.choice_at), since = (int64_t)(now - rush.ui.taken_at);
    ReleaseSRWLockShared(&rush_lock);
    if (!run) { rush.ui.choice = 0; return; }                /* cannot happen: only a run has one */
    if (!taken) {
        const unsigned done = ch_landed(t) + ch_turned(t);
        if (done > rush.dealt) {
            int best = 0;
            for (unsigned k = 0; k < ch_turned(t); ++k) best |= k + RUSH_GIFTS >= rush.dealt && rush.ui.offer[k].tier >= 3;
            rush.dealt = done;
            rush_sound(best ? RS_BEAT : 1);
        } else if (t >= CH_READY && over != rush.heard) rush_sound(1);
        rush.heard = over;
        return;
    }
    const RushOffer *mine = rush.ui.offer + taken - 1;
    if (run->choosing) { rush_sound(2); rush_take(run, taken - 1); }
    rush_counter(mine->kind == RG_GOTH && since >= CT_COUNT && since < CT_COUNTED);
    if (mine->kind == RG_UNIT) { if (rush_step_turn()) return; }
    else if (since < ch_end(&rush.ui, mine)) return;
    rush_sound(9);
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.choice = 0;
    rush.ui.goth = re_u32(mm_base + RUSH_GOTH);
    ++rush.ui.version;
    ReleaseSRWLockExclusive(&rush_lock);
    rush.heard = rush.ui.focus;
}
/* Units that are still to join do so now, each with a roll of its own. 1: still busy. */
static int rush_step_join(void) {
    RushRecord *run = rush_run();
    if (!run || (!run->show && !run->due)) return 0;
    if (!run->show && !rush_grow(run)) return run->due != 0;
    if (!rush.looks) rush_line_up_place(run->show - 1u);
    if (!rush_lined_up()) return 1;
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    const unsigned army = rush_read_army(unit, &shown, &level, jobs);
    AcquireSRWLockExclusive(&rush_lock);
    rush_begin_reel(unit, shown, run->show - 1u);
    memset(rush.ui.unit, 0, sizeof rush.ui.unit);
    memcpy(rush.ui.unit, unit, shown * sizeof *unit);
    rush.ui.units = shown;
    gt_publish();
    ++rush.ui.version;
    ReleaseSRWLockExclusive(&rush_lock);
    if (!rush.ui.reel) { run->show = 0; rush.looks = 0; }    /* no room in the row: nothing to present */
    rush_battles(0, army, level, jobs);
    return 1;
}
/* One of the game's own screens. The map's command opens it; we come back when it is gone. */
static void rush_visit_now(uint8_t *ui, unsigned command) {
    rush_log("Rush: opening the game's own command %u.", command);
    if (rush_run() && (command == 104 || command == 106)) { rush_counter(0); rush.held = NULL; rush_cover(RUSH_VISITING); }       /* a shop, a unit's page: the map goes dark first */
    else rush_hide();
    rush_give_back(ui);
    rush.back = 1;
    rush.away = rush.calm = 0;
    rush_next_menu(ui, (int)command);
}
static void rush_visit(uint8_t *ui, unsigned command) { if (!sq_ask(command)) rush_visit_now(ui, command); }
static void rush_go(uint8_t *ui) {
    if (rush_start(ui)) {
        rush_hide();
        if (rush_run()) rush_cover(RUSH_GOING);
        rush_next_tick(ui);
    } else {
        AcquireSRWLockExclusive(&rush_lock);
        rush_say(L"This battle could not start. Nothing was changed. Check menu-mods.log.");
        ReleaseSRWLockExclusive(&rush_lock);
    }
}
static void rush_step_held(uint8_t *ui, ULONGLONG now) {
    mu_step(ui);
    if (sq.command) {                                              /* a step or two, until the still is there */
        const unsigned command = sq_ready(now);
        if (command) { AcquireSRWLockExclusive(&rush_lock); rush.act = 0; ReleaseSRWLockExclusive(&rush_lock); rush_visit_now(ui, command); }
        return;
    }
    if (sq.on && now - rush.opened >= 260) sq.on = 0;              /* our screen has come up over it */
    const unsigned news = rr_news();
    if (news != rush.ui.rivals) { AcquireSRWLockExclusive(&rush_lock); rush.ui.rivals = news; if (news == RN_OFF && rush.ui.focus == RU_RIVALS) rush.ui.focus = RU_REPORT; ++rush.ui.version; ReleaseSRWLockExclusive(&rush_lock); }
    if (rx.cover && now - rush.opened >= 260) rush_cover(0);       /* our screen has come up and hides the map by itself */
    rush_poll_mouse();
    rush_poll_pad(now);
    AcquireSRWLockExclusive(&rush_lock);
    unsigned act = rush.act;
    const unsigned focus = rush.ui.focus;
    rush.act = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    AcquireSRWLockExclusive(&rush_lock);
    ev_faces();
    ReleaseSRWLockExclusive(&rush_lock);
    if (ir_step_end(ui)) return;
    if (ph_step_prize()) return;
    RushRecord *run = rush_run();
    if (run && run->choosing && !rush.ui.choice && !rush.ui.reel) {      /* the reward cards come after the prize */
        RushOffer offer[RUSH_GIFTS];
        rg_present(run, offer);
        AcquireSRWLockExclusive(&rush_lock);
        rush_deal(offer);
        ReleaseSRWLockExclusive(&rush_lock);
    }
    if (run && dn_step(run)) return;
    if (rush.ui.choice) { rush_step_choice(); return; }          /* the card of a unit turns while its roll is already set */
    if (rush.ui.reel) { rush_step_reel(); return; }
    if (rush_step_join()) return;
    if (ph_step() || gt_step() || ph_step_turn()) return;
    if (ir_rest(ui)) return;
    if (act == RU_BACK) {
        /* Escape, Backspace, the right button: too easily pressed once too often on the way out of the game's own screens. A run is left with the Withdraw icon only. */
        if (rush_run()) act = RU_NONE; else act = RU_LEAVE;
    }
    if (act) rush_sound(act == RU_LEAVE || (act == RU_ROLL && !pe_rolls()) ? 3 : 2);
    else if (focus != rush.heard) rush_sound(1);
    rush.heard = focus;
    if (rush.release) {
        /* Let the closing press end before the map sees it. */
        if (((re_u32(mm_base + 0xce1a20) & 3) || (rush.pad_held & 0x3000)) && rush.release++ < 60) return;
        if (rush.release < 6) { ++rush.release; return; }
        rush_hide();
        rush_give_back(ui);
        rush_log("Rush: main screen closed.");
        return;
    }
    if (ir_on() && (act == RU_GO || act == RU_LEAVE)) ir_then(act == RU_GO ? IR_FIGHT : IR_TITLE);       /* the run is saved first */
    else if (ir_on() && act == RU_SAVE) ir_wish(1);
    else if (ir_on() && (act == RU_LOAD || act == RU_ROLL)) ;          /* not in Iron Mode */
    else if (act == RU_LEAVE && rush_run()) rush_visit(ui, 273);            /* a run is left through Return to Title, and only from here */
    else if (act == RU_LEAVE) rush.release = 1;
    else if (act == RU_ROLL && !pe_rolls()) ;                                  /* three times, then not before the next victory: rush_hint says so */
    else if (act == RU_ROLL) {
        ev_seen(rush.ui.card);
        const int ok = rush_roll();
        if (ok) pe_spend();
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.focus = RU_ROLL;
        if (ok) { rush.ui.rolls = (uint8_t)pe_rolls(); rush.ui.rolled_at = rush_ms(); ++rush.ui.version; }
        rush_say(ok ? L"" : L"No new battles could be rolled. Check menu-mods.log.");
        ReleaseSRWLockExclusive(&rush_lock);
    } else if (act == RU_GO) rush_go(ui);
    else if (act >= RU_ICON && act < RU_LEAVE) {
        static const uint16_t own[] = {108, 108, 33, 37, 38};     /* Warren Report, the same with the page of the rivals open, Options, Save, Load */
        rw_go_straight(act == RU_RIVALS);
        rush_visit(ui, own[act - RU_ICON]);
    } else if (act == RU_PLACE + 1 && run) dn_visit();
    else if (act == RU_PLACE + 2 && run) ph_open();                      /* a run has no use for the lich's goods yet, but for his cards */
    else if (act == RU_PLACE + 3) {
        if (run) gt_open();
        else {
            AcquireSRWLockExclusive(&rush_lock);
            rush_say(L"The Chaos Gate opens in a run.");
            ReleaseSRWLockExclusive(&rush_lock);
        }
    } else if (act >= RU_PLACE && act < RU_PLACE + 3) {
        static const uint8_t shop[3] = {1, 16, 17};           /* a town's shop, Deneb's, the one in the Palace of the Dead */
        rush.shop = shop[act - RU_PLACE];
        rush_visit(ui, 104);
    } else if (act >= RU_UNIT && act < RU_UNIT + rush.ui.units) {
        rush.page = rush.ui.unit[act - RU_UNIT].place + 1u;
        rush_visit(ui, 106);
    }
}
/* A step of the map itself. On the way to a shop or a page it may be the last for a while: dark now, so our screen goes. */
static void rush_map_step(uint8_t *ui) {
    rush_next_tick(ui);
    if (rx.cover == RUSH_VISITING && (!mm_readable(ui, 0x1069) || (ui[0x1065] != 10 && ui[0x1065] != 0x10))) rush_drop();
}
static void rush_world_tick(uint8_t *ui) {
    const ULONGLONG now = GetTickCount64(), gap = now - rush.last;
    rush.last = now;
    rush.ui.ended = 0;
    if (rush.held && rush.held != ui) rush_hide();          /* a different map was loaded */
    if (rush.held) { rush_step_held(ui, now); return; }
    RushRecord *run = rush_run();
    if (rush.loaded) rush_sync(run);
    if (rush.phase == 1 && mm_readable(ui, 0x1069) && (ui[0x1065] != 10 || gap > 1500)) rush.phase = 2;
    if (rush.phase == 2) {
        rush.calm = rush_idle(ui) ? rush.calm + 1 : 0;
        /* A run: with the first step of the new map, so that the save the game makes there knows of the victory. */
        if (rush.calm >= 4 || (run && rush_coming(ui))) {
            const int victory = rush.victory != 0, begun = victory || !rush.left;
            if (run) rush_rules(1);
            rush.phase = rush.calm = rush.victory = 0;
            rush_restore();
            rush_rivals(NULL);
            op_battle_over();
            if (run) pd_over(victory);
            if (run && begun) wp_fought(victory);
            rush.battles += (unsigned)begun;
            rush.won += (unsigned)victory;
            rush_left(begun);
            if (victory) rush_log("Rush: the map begins %u ms after the victory.", (unsigned)(now - rx.victory));
            rush_log(victory ? "Rush: battle won, %u so far." : !begun ? "Rush: back from the party formation, nothing is counted, %u won so far." : "Rush: back without a victory, %u won so far.", rush.won);
            if (run) {
                RushUnit unit[RUSH_UNITS];
                uint8_t jobs[256];
                unsigned shown, level;
                const unsigned army = rush_read_army(unit, &shown, &level, jobs);
                run->fight = 0;
                run->battles = (uint16_t)min(rush.battles, 0xffffu);
                if (begun) ir_back(run, victory, army);
                if (victory && !ir_over()) { rush_reward(run, army); pd_deal(run); pg_deal(run); }
            }
            rush.fresh = victory ? 1 : -1;
            const unsigned left = dg_back(victory);
            rush.note = victory ? (pf.word && run ? pf.word : rush_word(RTX_VICTORY)) : left ? L"What you dug up stays behind. It is yours when the battle is won." :
                        !begun ? L"The battle had not begun. Nothing is counted." :
                        ir_on() ? L"These three battles stay until one of them is won." : NULL;
            InterlockedExchange(&rush.want, 1);
        }
    }
    rush_step_cover(ui, run != NULL, (unsigned)min(gap, 60000ull));
    if (rx.cover) sq.on = 0;                                       /* black, or our own screen, lies over the map */
    if (rush.phase) { rush_map_step(ui); return; }
    if (rx.early) {
        /* Our screen is up already and has the map as soon as it rests. */
        if (rush_idle(ui)) InterlockedExchange(&rush.want, 1); else { rush.wait = 0; rush_map_step(ui); return; }
    } else if (rush.back) {
        /* One of the game's own screens was opened from ours. Come back once
         * it has clearly covered the map and gone again. */
        if (gap > 300 || !rush_idle(ui)) rush.away = 1;
        rush.calm = rush_idle(ui) ? rush.calm + 1 : 0;
        if (rush.calm >= (rush.away ? 6u : 90u)) {            /* 90: the command was refused */ rush.calm = 0; InterlockedExchange(&rush.want, 1); }
    } else if (run && !rush.phase && rush_idle(ui)) InterlockedExchange(&rush.want, 1);      /* a run has no other map */
    if (InterlockedCompareExchange(&rush.want, 0, 0) && !rush.phase) {
        /* The Shift menu may still be folding away. Wait up to three seconds. */
        if (rush_idle(ui)) {
            /* A unit waits to be presented, or a reward to be chosen: the bodies they show come first. */
            if (run && run->choosing && !rush.shaded) rush_line_up_shades(run->gift, RUSH_GIFTS);
            if (run && !run->choosing && !run->show && rush_live == 1) rush_grow(run);
            if (run && !run->choosing && run->show && !rush.looks) rush_line_up_place(run->show - 1u);
            if (rush_live != 1 || (run && (run->choosing ? !rush_shaded() : run->show && !rush_lined_up()))) { rush_map_step(ui); return; }
            InterlockedExchange(&rush.want, 0);
            rush.wait = 0;
            const int fresh = rush.fresh;
            const wchar_t *note = rush.note;
            rush.fresh = 0;
            rush.note = NULL;
            rush_open(ui, fresh, note ? note : L"");
            if (rush.held) return;
        } else if (++rush.wait > 180) {
            InterlockedExchange(&rush.want, 0);
            rush.wait = 0;
            rush_log("Rush: the world map is busy (state %u, step %u/%u/%u). Try again when it is still.", ui[0x1065], ui[0x1066], ui[0x1067], ui[0x1068]);
        }
    }
    rush_map_step(ui);
}
static void rush_world_input(uint8_t *ui, uint8_t *event) {
    if (!rush.held && !rush_covering()) rush_next_input(ui, event);
}
static int rush_command(uint8_t *ui, int id) {
    if (rush.held) return 1;
    if (id != RUSH_COMMAND) return 0;
    if (ui && ui == rv_ptr(mm_base + RUSH_WORLD)) InterlockedExchange(&rush.want, 1);
    return 1;
}
static void rush_bar_command(uint8_t *ui, int id) { if (!rush_command(ui, id)) rush_next_bar(ui, id); }
static void rush_menu_command(uint8_t *ui, int id) { if (!rush_command(ui, id)) rush_next_menu(ui, id); }
static void rush_result(unsigned which, unsigned lost) {
    if (rush.phase && !lost && (re_u16(mm_base + RUSH_STAGE_NOW) == RUSH_STAGE || re_u16(mm_base + RE_STAGE_WORD) == RUSH_STAGE)) { rush.victory = 1; rx.victory = GetTickCount64(); le_rest(); ev_won(); rush_log("Rush: victory."); }
    rush_next_result[which](lost);
}
static void rush_result_a(unsigned lost) { rush_result(0, lost); }
static void rush_result_b(unsigned lost) { rush_result(1, lost); }

/* Shift menu, only with ShiftMenu=1: our row under Options. */
static unsigned rush_menu_rows(uint8_t *rows, unsigned n) {
    static const char name[] = "Rush", help[] = "Begin a new battle with a different enemy.";
    if (!rows || n < 2 || n >= 10 || !rush.ready || !rush.row || rush_run()) return n;
    unsigned model = 0;
    while (model < n && re_u16(rows + 0x80 * model + 0x6c) != 33) ++model;
    if (model == n) model = 0;
    uint8_t row[0x80];
    memcpy(row, rows + 0x80 * model, 0x80);
    memset(row, 0, 0x40);
    memcpy(row, name, sizeof name);
    const char *text = help;
    const uint16_t id = RUSH_COMMAND;
    memcpy(row + 0x60, &text, 8);
    memcpy(row + 0x6c, &id, 2);
    uint8_t *at = rows + 0x80 * (model + 1);
    memmove(at + 0x80, at, (n - model - 1) * 0x80);
    memcpy(at, row, 0x80);
    return n + 1;
}
static uintptr_t rush_menu(uint8_t *menu, uint8_t *rows, unsigned n, int x, int y, unsigned flags) {
    return rush_next_rows(menu, rows, rush_menu_rows(rows, n), x, y, flags);
}

#include "rush_title.h"
#include "rush_deneb.h"
#include "rush_saves.h"
#include "rush_iron.h"
#include "rush_quick.h"
#include "rush_goal.h"
/* extra: what else the hook is told. 1 = RBX as its second argument (the game's call has
 * only one), 2 = RDI as its third (the game's call has two, and they stay as they are),
 * 3 = R14 as its fourth, where the game only passes a 0. */
static int rush_hook(unsigned site, void *hook, void **next, uint8_t **relay, int extra) {
    uint8_t *p = mm_base + site;
    int32_t delta;
    if (p[0] != 0xe8) { rush_log("Rush: no call at 0x%x.", site); return 0; }
    memcpy(&delta, p + 1, 4);
    void *target = p + 5 + delta;
    if (!mm_readable(target, 5)) return 0;
    *next = target;
    uint8_t *r = *relay;
    static const uint8_t move[3][3] = {{0x48, 0x89, 0xda}, {0x49, 0x89, 0xf8}, {0x45, 0x89, 0xf1}};    /* mov rdx, rbx; mov r8, rdi; mov r9d, r14d */
    static const uint8_t sprite[] = {0x48, 0x8d, 0x55, 0x97, 0x45, 0x89, 0xf8, 0x41, 0x89, 0xf9};               /* lea rdx, [rbp - 69h]; mov r8d, r15d; mov r9d, edi */
    if (extra == 4) { memcpy(r, sprite, sizeof sprite); mm_abs_jump(r + sizeof sprite, hook); }
    else if (extra) { memcpy(r, move[extra - 1], 3); mm_abs_jump(r + 3, hook); }
    else mm_abs_jump(r, hook);
    *relay = r + 32;
    return 1;
}
static int rush_beside(const wchar_t *config, const wchar_t *name, wchar_t path[MAX_PATH * 4]) {
    const wchar_t *slash = wcsrchr(config, L'\\');
    if (!slash || (size_t)(slash - config) > MAX_PATH * 4 - 20) return 0;
    memcpy(path, config, (size_t)(slash - config + 1) * sizeof *path);
    wcscpy(path + (slash - config + 1), name);
    return 1;
}
/* Is Rush on? Then Rivals is put in place too, asleep until a run needs it. */
static int rush_wanted(const wchar_t *config) {
    return GetPrivateProfileIntW(L"RushMode", L"Enabled", 0, config) != 0;
}
static void rush_install(const wchar_t *config) {
    wchar_t path[MAX_PATH * 4];
    if (!rush_wanted(config)) return;
    rush.row = GetPrivateProfileIntW(L"RushMode", L"ShiftMenu", 0, config) != 0;
    if (!rush_beside(config, L"rush-mode.dat", path) || !rush_load(path)) { rush_log("Rush: rush-mode.dat is missing or damaged. Rush mode is off."); return; }
    if (!vs_round_card_available && !vs_install_round_card()) { rush_log("Rush: the picture layer could not start. Rush mode is off."); return; }
    LARGE_INTEGER clock;
    QueryPerformanceCounter(&clock);
    rush.seed = (uint32_t)clock.QuadPart ^ (uint32_t)GetTickCount64() * 2654435761u;
    if (!rush.seed) rush.seed = 1;
    enum { RELAYS = 2 * 4096 };
    uint8_t *page = mm_near_alloc(RELAYS), *relay = page;
    if (!page) return;
    void *tick, *input, *bar, *menu, *rows, *roster, *result[2];
    struct { unsigned site; void *hook, **next; int extra; } call[] = {
        {0x3e5615, (void *)rush_world_tick, &tick, 0}, {0x3e590a, (void *)rush_world_input, &input, 0},
        {0x3e58fe, (void *)rush_bar_command, &bar, 0}, {0x48c067, (void *)rush_menu_command, &menu, 0},
        {0x2efa5c, (void *)rush_roster, &roster, 1}, {0x36ce9d, (void *)rush_result_a, &result[0], 0},
        {0x36842a, (void *)rush_result_b, &result[1], 0}, {0x48c4c9, (void *)rush_menu, &rows, 0},
        /* A run has no story: nothing on the map may start a scene. */
        {0x3e3166, (void *)rush_story_0, &rush_next_story_0, 0}, {0x3e3226, (void *)rush_story_1, &rush_next_story_1, 0},
        {0x3e33e0, (void *)rush_story_2, &rush_next_story_2, 0}, {0x3e399c, (void *)rush_story_3, &rush_next_story_3, 0},
        {0x3e4e06, (void *)rush_story_4, &rush_next_story_4, 0}, {0x3e5745, (void *)rush_story_5, &rush_next_story_5, 0},
        {0x3e698e, (void *)rush_story_6, &rush_next_story_6, 0}, {0x48c64b, (void *)rush_story_7, &rush_next_story_7, 0},
        {0x3e67b2, (void *)rush_open_shop, &rush_next_shop, 0}, {0x3e6832, (void *)rush_open_party, &rush_next_party, 0},
        /* Denam at the counter, in either order of drawing. */
        /* The file of the giant of the Palace, when his sprite is read for the army. */
        {0x31efb1, (void *)vs_giant_file, (void **)&vs_next_wait, 4},
        {0x47b413, (void *)vs_pose, (void **)&vs_next_pose, 0}, {0x529768, (void *)vs_pose_army, (void **)&vs_next_pose_army, 0},
        {0x30e4c5, (void *)vs_counter_0, (void **)&vs_next[0], 0}, {0x30e471, (void *)vs_counter_1, (void **)&vs_next[1], 0},
        {0x424f5c, (void *)rush_scene_title, &rush_next_scene[0], 0}, {0x3e28d9, (void *)rush_scene_map, &rush_next_scene[1], 0},
        {0x376be4, (void *)rush_aura, &rush_next_aura, 0}, {0x376eaa, (void *)rush_aura, &rush_next_aura, 0},
        {0x37213b, (void *)rush_win, &rush_next_win, 0}, {0x36d29a, (void *)rush_banner, &rush_next_banner, 0}, {0x3783da, (void *)rush_place, &rush_next_place, 0},
        {0x373ba6, (void *)rush_chariot, &rush_next_chariot, 0}, {0x459eec, (void *)rush_chariot, &rush_next_chariot, 0},
        {0x4c81e6, (void *)rush_chariot, &rush_next_chariot, 0}, {0x4dc5c8, (void *)rush_chariot, &rush_next_chariot, 0},
        {0x2cd7b9, (void *)rush_auto, &rush_next_auto, 0},
        {0x4926bd, (void *)rush_leave, &rush_next_leave, 0}, {0x492cb9, (void *)rush_leave, &rush_next_leave, 0},
        {0x495fd7, (void *)rush_leave, &rush_next_leave, 0}, {0x48233a, (void *)rush_formed, &rush_next_formed, 0},
        {0x2c2fe5, (void *)rush_exit, (void **)&rush_next_exit, 0},
        /* The map without anything on it. */
        {0x43c9a2, (void *)rush_spots, &rush_next_spots, 0}, {0x436300, (void *)rush_walker, &rush_next_walker, 0},
        {0x436a7d, (void *)rush_ring, &rush_next_ring, 0}, {0x433304, (void *)rush_pointer, &rush_next_pointer, 0},
        {0x2791af, (void *)sq_window, (void **)&sq_next_window, 0},                                        /* a still of our screen over it, below the game's windows */
        /* The class window: who may become what, and which mark it takes (in the list, and when it is used up). */
        /* Which form of a skill somebody has. */
        {0x43e9f1, (void *)rush_forms, &rush_next_form[0], 0}, {0x448f57, (void *)rush_forms, &rush_next_form[1], 0}, {0x448fc0, (void *)rush_forms, &rush_next_form[2], 0}, {0x4417d2, (void *)rush_forms_of, &rush_next_form[3], 0},
        {0x3c0224, (void *)pw_rank_with, &pw_next_rank, 0}, {0x3c0236, (void *)pw_finishers, &pw_next_list, 0}, {0x4673d5, (void *)pw_tab_rank, &pw_next_tab, 0},       /* finishing moves out of traits */
        {0x4e6f11, (void *)rush_change, (void **)&rush_next_change, 0}, {0x4e68c3, (void *)rush_change, (void **)&rush_next_change, 0},
        {0x521a4c, (void *)rush_fits, (void **)&rush_next_fits, 0}, {0x521a5a, (void *)rush_mark, &rush_next_mark, 0}, {0x521684, (void *)rush_mark, &rush_next_mark, 0},
        {0x521c71, (void *)rush_figure, (void **)&rush_next_figure, 0},
        /* Which classes can use a thing: a face for every class of the army. And the faces in the lists of units. */
        {0x3f3b13, (void *)el_count, &el_next_count, 0}, {0x3f7f57, (void *)el_count, &el_next_count, 0}, {0x3f2cd8, (void *)el_pages, &el_next_pages, 0}, {0x3f4f34, (void *)el_rows, &el_next_rows, 0},
        {0x3f52a2, (void *)el_room, &el_next_room, 1}, {0x3f52ea, (void *)el_style, &el_next_style, 0}, {0x3f5364, (void *)el_name, &el_next_name, 3},
        {0x3f7e18, (void *)el_unit_face, &el_next_unit, 0}, {0x3fedb7, (void *)el_unit_face, &el_next_unit, 0}, {0x404c77, (void *)el_unit_face, &el_next_unit, 0}, {0x49db1c, (void *)el_unit_face, &el_next_unit, 0},
        /* Twelve units are a full army. */
        {0x4e73d0, (void *)rush_count, &rush_next_count, 0}, {0x3fa7e6, (void *)rush_count, &rush_next_count, 0}, {0x4099b7, (void *)rush_count, &rush_next_count, 0},
        /* Everybody looks at the enemies when a battle begins. */
        {0x2f086e, (void *)rush_placed, &rush_next_placed, 0},
        /* Where the party begins on a map without a row for it. */
        {0x2d1466, (void *)rush_corner_0, &rush_next_corner[0], 0}, {0x2ee73c, (void *)rush_corner_1, &rush_next_corner[1], 0},
        {0x2ef468, (void *)rush_corner_2, &rush_next_corner[2], 0}, {0x2f0817, (void *)rush_corner_3, &rush_next_corner[3], 0},
        /* Over the Edge: every weapon hit pushes. */
        {0x44e5d2, (void *)rk_push, &rk_next_push, 0},
        /* "Knock back an enemy." means a push. */
        {0x46cd71, (void *)gl_push, &gl_next_push, 0},
        {0x46ca28, (void *)gl_tally, &gl_next_tally, 0},
        /* Two objectives of our own: the moment somebody digs something up, and the words for both. */
        {0x3b239d, (void *)gl_dug, &gl_next_dug, 0}, {0x4f42da, (void *)gl_words, &gl_next_words, 0},
        /* No card under anybody: where new ones may fall, and one more look at the end of a turn. */
        {0x470875, (void *)gl_shut, &gl_next_shut, 0}, {0x3b2c07, (void *)gl_step, &gl_next_step, 0},
        /* Hold the Gate: who is left to be beaten. Strangers: who can be lined up. */
        {0x368379, (void *)le_left_0, (void **)&le_next_left[0], 0}, {0x36cdec, (void *)le_left_1, (void **)&le_next_left[1], 0}, {0x363106, (void *)le_left_2, (void **)&le_next_left[2], 0},
        {0x48219a, (void *)le_list, (void **)&le_next_list, 0},
        /* The title menu. */
        {0x4ac6a6, (void *)rush_title_rows, &rush_next_gallery, 2},
        {0x4aca5f, (void *)rush_title_name_0, &rush_next_names[0], 0}, {0x4acd02, (void *)rush_title_name_1, &rush_next_names[1], 0},
        {0x4af22e, (void *)rush_title_name_2, &rush_next_names[2], 0}, {0x4af4da, (void *)rush_title_name_3, &rush_next_names[3], 0},
        {0x4ac46c, (void *)rush_title_pick_0, &rush_next_pick[0], 0}, {0x4ad296, (void *)rush_title_pick_1, &rush_next_pick[1], 0},
        {0x4ad2d9, (void *)rush_title_pick_2, &rush_next_pick[2], 0}, {0x4ad2a6, (void *)rush_title_step, &rush_next_title_step, 0},
        {0x4259e1, (void *)rush_title_message, &rush_next_title_message, 0}, {0x425079, (void *)rush_title_end, &rush_next_title_end, 0},
        {0x425104, (void *)rush_title_check, &rush_next_title_check, 0},
        /* The list of saves. */
        {0x32b884, (void *)sl_write_0, &sl_next_write[0], 0}, {0x32b9ea, (void *)sl_write_1, &sl_next_write[1], 0},
        {0x32a59b, (void *)sl_front, &sl_next_read, 0}, {0x41d729, (void *)sl_show, &sl_next_row, 0},
        /* The buttons at a counter: when it opens again, and the first time. */
        {0x409497, (void *)sb_rows_0, (void **)&sb_next[0], 0}, {0x40eaa4, (void *)sb_rows_1, (void **)&sb_next[1], 0},
        /* The auction: who can be sold there, when the counter is made and when it opens. */
        {0x408baa, (void *)be_list_0, (void **)&be_next_list[0], 0}, {0x40a5d1, (void *)be_list_1, (void **)&be_next_list[1], 0},
        /* Dismiss: whether somebody stays, and what they say then. Twice: the unit's window has two ways to it. */
        {0x4e58a0, (void *)be_stays_0, (void **)&be_next_stays[0], 0}, {0x4e72c9, (void *)be_stays_1, (void **)&be_next_stays[1], 0},
        {0x4e58b3, (void *)be_says_0, (void **)&be_next_says[0], 0}, {0x4e72dc, (void *)be_says_1, (void **)&be_next_says[1], 0},
        /* The song of the Rush screen: where the map begins its own, and the Music page of the report. */
        {0x3e5da7, (void *)mu_play, (void **)&mu_next_map, 0},
        /* the report's own music: it opens, it comes back, its Music page is left, a scene has been watched; and its frame */
        {0x42828b, (void *)mu_play, (void **)&mr_next_play[0], 0}, {0x4291aa, (void *)mu_play, (void **)&mr_next_play[1], 0}, {0x4c36d0, (void *)mu_play, (void **)&mr_next_play[2], 0},
        {0x4c3a6b, (void *)mu_play, (void **)&mr_next_play[3], 0}, {0x42973a, (void *)mr_frame, (void **)&mr_next_frame, 0},
        {0x4c2ef9, (void *)ms_menu, (void **)&ms_next_menu, 0},
        {0x4c2207, (void *)ms_fill, (void **)&ms_next_fill, 0}, {0x4c37ff, (void *)ms_name, (void **)&ms_next_name, 0},
        /* The trials in the place of the titles (rush_trials.h). */
        {0x4c4988, (void *)tr_build, (void **)&tr_next_build, 0}, {0x4c5050, (void *)tr_state, (void **)&tr_next_state, 0},
        {0x4c5124, (void *)tr_new, (void **)&tr_next_new, 0}, {0x4c50cb, (void *)tr_mark, (void **)&tr_next_mark, 0},
        {0x4c45a6, (void *)tr_wear, (void **)&tr_next_wear, 0}, {0x4c4abd, (void *)tr_head, (void **)&tr_next_head, 0},
        /* The first page of the report (rush_progress.h): it is made, a line of it, the window beside it from two places; and the objectives of a battle that is over. */
        {0x428c55, (void *)wp_open, &wp_next_page, 0}, {0x4c8695, (void *)wp_row, &wp_next_line, 0},
        {0x427a2e, (void *)wp_window, &wp_next_window, 0}, {0x427ab3, (void *)wp_window, &wp_next_window, 0},
        {0x2ed02d, (void *)wp_judge, &wp_next_judge, 0},
        {0x4c23ea, (void *)mb_make, (void **)&mb_next_make, 0}, {0xbc679, (void *)mb_layout, (void **)&mb_next_file, 0},
        {0x4c2bae, (void *)mb_frame_0, (void **)&mb_next_frame[0], 0}, {0x4c2d8d, (void *)mb_frame_1, (void **)&mb_next_frame[1], 0},
        {0x4c3425, (void *)mb_enter, (void **)&mb_next_enter, 0}, {0x4c14bd, (void *)mb_end, (void **)&mb_next_end, 0},
        /* All coins sold at once, and the end of the music. */
        {0x40e6a0, (void *)rush_coin, (void **)&rush_next_coin, 0}, {0x290086, (void *)mu_close, (void **)&mu_next_close, 0},
        /* An iron run: Continue on the title menu, Load in a battle, and Game Over. */
        {0x4ad82e, (void *)ir_resume, &ir_next_load, 0},
        {0x306c13, (void *)ir_battle_load, &ir_next_list, 0},
        {0x36841c, (void *)ir_defeat_0, &ir_next_defeat[0], 0}, {0x36ce8f, (void *)ir_defeat_1, &ir_next_defeat[1], 0},
    };
    enum { CALLS = sizeof call / sizeof *call };
    uint8_t old[CALLS][5], *to[CALLS];
    for (unsigned i = 0; i < CALLS; ++i) {
        to[i] = relay;
        memcpy(old[i], mm_base + call[i].site, 5);
        if (!rush_hook(call[i].site, call[i].hook, call[i].next, &relay, call[i].extra)) return;
    }
    _Static_assert(CALLS * 32 + 64 <= RELAYS, "relay pages");
    FlushInstructionCache(GetCurrentProcess(), page, RELAYS);
    rush_next_tick = (void (*)(void *))tick; rush_next_input = (void (*)(void *, void *))input;
    rush_next_bar = (void (*)(void *, int))bar; rush_next_menu = (void (*)(void *, int))menu;
    rush_next_rows = (uintptr_t (*)(uint8_t *, uint8_t *, unsigned, int, int, unsigned))rows;
    rush_next_roster = (void (*)(void *))roster;
    rush_next_result[0] = (void (*)(unsigned))result[0]; rush_next_result[1] = (void (*)(unsigned))result[1];
    int ok = 1;
    unsigned done = 0;
    for (; ok && done < CALLS; ++done) {
        /* Versus owns this call when Multiplayer is on; it asks us for the row. */
        if (call[done].site == 0x48c4c9 && (uint8_t *)rows != mm_base + 0x3ebcd0) { cv_extra_rows = rush_menu_rows; continue; }
        /* The editor's own fix for Dorgalua XL is on: it brings the file itself. */
        if (call[done].site == 0x31efb1 && (uint8_t *)vs_next_wait != mm_base + 0x295370) continue;
        ok = mm_speed_call(call[done].site, 5, to[done]);
    }
    MMDispatchFn dispatch = rush_dispatch;
    if (ok) {
        pd_install(config);
        rw_trials = tr_button; rw_heading = tr_heading;
        rush_next_dispatch = *(MMDispatchFn *)(mm_base + MM_IAT_DISPATCH);
        ok = rush_next_dispatch && mm_write(mm_base + MM_IAT_DISPATCH, &dispatch, sizeof dispatch);
    }
    if (ok && !be_auction(&relay)) { be_shut = 1; rush_log("Rush: the auction looks different in this version. Upgraded monsters cannot be sold there."); }
    if (ok && !rush_all_classes(&relay)) rush_log("Rush: the class window looks different in this version. Templars keep their class.");
    if (!ok) {
        while (done--) mm_write(mm_base + call[done].site, old[done], 5);
        rush_log("Rush: could not start. The game is unchanged.");
        return;
    }
    if (!gl_doors_ready()) rush_log("Rush: the game's list of objectives looks different in this version. Five of the bonus objectives will not be offered.");
    if (!gl_ready()) rush_log("Rush: the game's list of objectives looks different in this version. \"Win without using a ranged weapon attack\" may pay before the battle is won.");
    cl_keep_own = rush_keep_own;
    xl_spare = vs_run;
    InterlockedExchange(&rush.ready, 1);
    rl_start();                                 /* pictures, words and units, out of the game's own files */
    if (rush_beside(config, L"rush-options.ini", path)) { op_ready(path); ms_ready(path); }
    rush_log("Rush: ready. %u maps, %u starts. Rush is on the title menu.", rush_data.n_maps, rush_data.n_starts);
}
#include "rush_outfit.h"
