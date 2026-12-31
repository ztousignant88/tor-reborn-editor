/* Rush mode. The game thread publishes one snapshot; the graphics
 * thread draws it and never follows an engine pointer. All artwork and text
 * lists come from a personal file beside the game (rush-mode.dat). */
#ifndef RUSH_FRAME_H
#define RUSH_FRAME_H
#include <windows.h>
#include <stdint.h>

enum { RUSH_ROLLS = 3, RUSH_ENDLESS = 255, RUSH_CARDS = 3, RUSH_UNITS = 12, RUSH_GOALS = 3, RUSH_FOES = 18, RUSH_LOOKS = 14, RUSH_GIFTS = 3, RUSH_SHADES = 8, RUSH_NAMED = 80, RUSH_LEADERS = 132, RUSH_PEOPLE = RUSH_NAMED + 160 - RUSH_LEADERS, RUSH_GOODS = 9 };
/* What the pointer, keys and pad can stand on. */
/* From RU_ICON on the round icons at the left, from the top. */
enum { RU_REPORT = 1, RU_RIVALS, RU_OPTIONS, RU_SAVE, RU_LOAD, RU_LEAVE, RU_ICONS = 6 };
enum { RU_NONE, RU_ICON = 1, RU_CARD = 10, RU_GO = 15, RU_ROLL = 16, RU_PLACE = 20, RU_UNIT = 30, RU_BACK = 60 };

enum { EV_NONE, EV_WAVES, EV_THREE, EV_GIANT, EV_HELP, EV_FALLEN, EV_LEADER, EV_KINDS };          /* rush_event.h */
typedef struct {
    uint16_t map, start;
    uint8_t foes, how, bring, what;                          /* how they stand (rush_troop.h), what else there is (EV_*); in saves of an earlier version both are 0 */
    uint8_t foe_tile[RUSH_FOES][2];
    uint16_t foe_row[RUSH_FOES];
    uint8_t goal[RUSH_GOALS], prize[RUSH_GOALS];
} RushCard;
typedef struct {
    uint16_t actor, face;
    uint8_t family, palette, element, level, job, sex;
    uint16_t place;                           /* in the game's own army list */
    wchar_t name[32];
} RushUnit;
typedef struct { uint16_t actor; uint8_t family, palette; } RushLook;
/* A reward after a victory. In the save: the kind, its tier (1 to 3, for a unit 1 to 4, 0 where there is none),
 * and what it holds. Goods: items and how many. Gear and spells: item[0], for the unit in army
 * place count[1] - 1, who has item[1] now. Money: item[0] Goth. Shop: goods of the new shelf. */
enum { RG_NONE, RG_PACK, RG_GEAR, RG_SPELL, RG_GOTH, RG_SHOP, RG_UNIT, RG_BOOKS, RG_SETS, RG_PAIR, RG_SCROLLS, RG_KINDS };       /* From books on: only Deneb has them.
 * RG_BOOKS: recipe books. item[0]: which pack + 1; count[0]: 1 = without books, only what is made from them; then the finished pieces (gold: one).
 * RG_SETS: a full set of gear. count[0]: army place + 1 of whom it fits; count[3]: the level of the gear; item[0]: the weapon.
 * RG_PAIR: a weapon and one more piece; count[]: army place + 1 of somebody who can wear it. Or a weapon and two accessories, or those alone.
 * RG_SCROLLS: two or three spells; count[]: army place + 1 of somebody who can cast it, 0: for later. */
typedef struct { uint8_t kind, tier; uint16_t item[4]; uint8_t count[4]; } RushGift;
_Static_assert(sizeof(RushGift) == 14, "a reward in the save");
/* The same for the screen: pictures by number, names, texts. An arcana has a picture of its own kind: tone and plate are RUSH_ARCANA. */
enum { RUSH_ARCANA = 255 };
typedef struct { uint16_t icon; uint8_t tone, plate; uint16_t attack, defence; wchar_t name[40]; } RushThing;
/* more: the text of the second of two spells or accessories. set, parts: every piece of a full set, the weapon first. shine: the colour of the covered card it was under + 1, whatever it is (Deneb). */
typedef struct { uint8_t kind, tier, things, element, count[4], shine; unsigned goth, before, after; RushThing thing[4], set[6]; uint8_t parts; wchar_t help[256], more[256]; } RushOffer;
/* The Palace of the Dead (rush_rite.h). Challenges and traits by number. */
typedef struct {
    unsigned open, over, taken, held, looked;                /* the hall: its number (0 = none), the card under the cursor, the one that is sworn + 1;
                                                              * held: one was sworn before and lies there alone; looked: they are not new, they lie open */
    unsigned asked; uint64_t asked_at;                       /* the first press on a card + 1: the second one swears it */
    uint64_t at, taken_at, out;                              /* when it opened, when one was sworn, when it closes */
    uint8_t card[3], prize[3];
    const wchar_t *word;                                     /* what the lich says, and since when */
    uint64_t word_at;
    unsigned sworn, fresh;                                   /* the challenge for the next battle; new cards lie in the hall */
    uint64_t sworn_at;
    unsigned won, prizes, over_prize, taken_prize;           /* a beaten challenge gives its prize: one, or one of three */
    uint64_t won_at, prize_at;
    unsigned banner, both;                                   /* over the battle: the rule before the first turn */
    uint64_t banner_at;
    unsigned all, goods; uint8_t count[RUSH_GOODS];          /* the prize is every trait on the challenge's list; or so many kinds of things for the bag */
    RushThing good[RUSH_GOODS], sort[4];                     /* sort: pictures for such prizes before they are won: songs, what melts, orbs, a forged weapon */
    unsigned turn; uint64_t turn_at;                         /* a challenge has changed the three battles: their cards turn over (its number, 0 = no) */
    unsigned tell, tell_left; uint64_t tell_at;              /* in the battle: the prize of this challenge has changed, so much is left */
    unsigned tells; RushThing tell_thing; wchar_t tell_line[64];     /* or: these words, with the picture of a thing (tells: how many times) */
    unsigned trade;                                          /* won: it is no prize, but what an even trade begins with */
    unsigned team;                                           /* Strangers: whom the Palace lends */
} RushPalace;
/* The Chaos Gate (rush_circle.h). Traits by number, soldiers by their place in the row. */
enum { RZ_LOOSE, RZ_MERGE, RZ_ALTAR, RZ_WORN, RZ_ARMY, RZ_LEAVE, RZ_MOST = 96 };         /* where the cursor is: the traits at the left, the button below them, the altar, the soldier's three places, the row, the farewell */
enum { GA_NONE, GA_GIVE, GA_BACK, GA_BUY, GA_MERGE, GA_PICK, GA_LEAVE };               /* what is going on in the circle */
typedef struct {
    unsigned open;                                           /* its number, 0 = closed */
    uint64_t at, out;
    unsigned zone, row, top;                                 /* the cursor, and the first trait of the list that is shown */
    unsigned who; uint64_t who_at;                           /* the soldier in the circle, and since when */
    unsigned held;                                           /* the trait in hand: its place in the list + 1 */
    unsigned merging; uint8_t picked[4];                     /* three become one: places in the list + 1 */
    unsigned asked; uint64_t asked_at;                       /* the first press on something that costs: 1 + zone * 128 + row */
    unsigned act, act_from, act_slot, act_third; uint8_t act_of[4]; uint64_t act_at;      /* the ceremony: which traits, from which line of the list or the altar, to which place */
    unsigned forging, over, taken; uint64_t forge_at, taken_at;                            /* the choice after a merge: like the prize of the Palace */
    uint8_t forge[4], loose_count, sold, spare, notes;       /* sold: one bit for each place of the altar */
    uint8_t altar[4], note[4];                               /* note: about what the soldier in the circle wears, see PG_ in rush_gate.h */
    uint8_t loose[RZ_MOST];
    uint8_t worn[RUSH_UNITS][4];                             /* for the stones in the row, on the main screen too */
    unsigned oberyth, fresh;                                 /* Platinum Oberyth in the bag; something new waits here */
    unsigned parting; RushUnit leaver;                       /* the rank of the trait for a farewell to the soldier in the circle, 0: not possible; who is leaving just now (act_third traits come loose, act_of has them and then the new one, once it is done) */
    wchar_t line[192];
} RushGate;
/* Iron Mode (rush_iron.h): a run that is kept by itself and never taken back. */
typedef struct {
    unsigned casual;                                         /* the panel tells of a casual run, 2: of one saved before the army was written there: battles is how many soldiers it has */
    unsigned on, left;                                       /* the run on the main screen is one; how many battles it was not fought to the end */
    unsigned panel; uint64_t panel_at, panel_out;            /* beside the title menu: its number (0 = none), since when, when it went */
    unsigned lives, ended;                                   /* there is a run to go on with; the last one has ended (neither: there was none) */
    unsigned end; uint64_t end_at, end_out;                  /* the farewell to a run over the whole screen: its number (0 = none) */
    unsigned won, battles, units, fallen, level, job, her;   /* what both tell of the run; level, job, her: of its first soldier */
    unsigned fell;                                           /* one bit for each soldier in look[] who did not come back from the last battle */
    wchar_t name[32], names[RUSH_UNITS][32], lost[256];      /* the first soldier, all of them, and those who fell before */
    RushLook look[RUSH_UNITS];
} RushIron;
enum { IT_IN = 320, IT_OUT = 160, IT_X = 1540, IT_Y = 752, IT_W = 660, IT_H = 404,       /* the panel: its middle and size */
       IE_WORD = 500, IE_UNITS = 1300, IE_NEXT = 130, IE_TOLD = 3000, IE_READY = 3500, IE_CLOSE = 900 };        /* the farewell: when what comes */
/* The book of rivals: switched off in the options, nobody in it yet, everything read, somebody new, something new about somebody. */
enum { RN_OFF, RN_NOBODY, RN_READ, RN_NEW, RN_CHANGED };
/* The options of Rush (rush_options.h): a page over the title menu. set: 1 is the word at the left. */
enum { OP_RIVALS, OP_WHERE, OP_THROW, OP_AI, OP_ARCHERS, OP_MORE, OP_MUSIC, OP_NIGHT, OP_LEGEND, OP_ROLLS, OP_SETS, OP_BACK = OP_SETS, OP_ROWS };
/* These count in casual runs only (user, 25 and 27 December 2026). */
static inline int op_casual(unsigned row) { return row == OP_NIGHT || row == OP_LEGEND || row == OP_ROLLS; }
enum { OPW_ON, OPW_OFF, OPW_BACK, OPW_WORDS };
typedef struct {
    unsigned open;                                           /* its number, 0 = not there */
    uint8_t set[OP_SETS], can[OP_SETS], over, iron;          /* can: this part of the loader is in place; iron: the page of the Iron Mode menu */
    uint64_t at, out;
    wchar_t word[OPW_WORDS][24];                             /* the game's own */
} RushOptions;
/* Deneb's Emporium (rush_stand.h): her room and three covered cards. Which one is under the cursor, pressed once
 * (asked), paid for (sold); from, hop_at: the card she jumps from, and when. */
typedef struct {
    unsigned open;                                           /* its number, 0 = none */
    unsigned over, from, asked, sold;                        /* asked, sold: card + 1 */
    uint64_t at, out, hop_at, asked_at, sold_at;
    uint8_t there, poor, other, none;                        /* one bit for each card: it is there; it costs more than there is. other: Deneb is in the army, somebody minds the shop. none: nothing left until the next victory */
    unsigned goth, left;                                     /* the war funds, and what is left of them after the purchase */
    uint64_t said_at;
    wchar_t say[128], recipes[24];                           /* what she says, since said_at; the game's word for recipe books */
} RushStand;
typedef struct {
    unsigned version, open, fade, selected, focus, mouse, battles, won, goth, units;
    unsigned rivals;                                         /* RN_OFF and so on: what the Rivals icon tells */
    int pointer_x, pointer_y;
    wchar_t message[128];
    RushCard card[RUSH_CARDS];
    RushUnit unit[RUSH_UNITS];
    /* The roll for a new unit, drawn over the screen: its number (0 = none), the
     * unit's place in the row, whether a reward card turns over into it, when it
     * began, when it was sent off, and the bodies that go by. look[0] is the unit itself. Times are rush_ms(). */
    unsigned reel, reel_slot, reel_card;
    uint64_t reel_at, reel_out;
    RushLook look[RUSH_LOOKS];
    /* The choice of a reward, drawn over the screen: its number (0 = none), the card under the
     * cursor, the card that was taken + 1, when it began and when one was taken. */
    unsigned choice, over, taken, offers;     /* offers: the number of what is in offer[], for the painted cards */
    uint64_t choice_at, taken_at;
    RushOffer offer[RUSH_GIFTS];
    RushLook shade[RUSH_SHADES];
    unsigned stall;                           /* Deneb's Emporium lies over the main screen: stand, what was bought and its roll */
    RushStand stand;
    /* night: black lies behind everything, for the map of the world. ask: the game's question before it closes, over
     * everything (0 = none), the line under the cursor (0 yes, 1 no), when it came and its words, lines apart by \n.
     * ended: when it was answered with Yes, all goes dark. */
    unsigned night, ask, no;
    uint64_t ask_at, ended;
    RushPalace hall;
    RushGate gate;
    RushIron iron;
    RushOptions opt;
    wchar_t question[256], title[32], answer[2][32];
    wchar_t lead[RUSH_CARDS][24];               /* somebody with a name leads the enemies of this card */
    wchar_t led[RUSH_CARDS][2][24];             /* the second and the third of those who lead together (rush_push.h) */
    uint8_t coins[RUSH_CARDS][RUSH_GOALS];                    /* how many, where a prize is coins */
    uint8_t rolls;                              /* how often other battles can still be asked for, RUSH_ENDLESS: as often as one likes; when that was done the last time */
    uint64_t rolled_at;
} RushFrame;

/* rush-mode.dat, and what is read from the game while it starts (rush_live.h) */
typedef struct { uint16_t id; uint8_t w, h, place, pad; uint16_t first, starts, open; wchar_t name[32], floor[40]; char file[24]; } RushMap;        /* pad: how steep, in percent; open: RUSH_OPEN ... */
/* size: 0 to 2, +3 surrounded, +6 with the enemies in the water; pad: RS_ bits; tile: room for a group close together; afar, close: one bit
 * for each number of soldiers this place is good for, with the enemies at the usual distance or only nearer. */
typedef struct { uint8_t size, side, x, y, gap, face, tiles, pad, tile[RUSH_FOES][2]; uint16_t afar, close; } RushStart;
typedef struct { uint16_t map; uint8_t kinds, people, who[16][3]; } RushArmy;                    /* an army of the story on its map: class, folk, how many of them */
typedef struct { uint8_t n, front, kind, role[4], zero, at[16]; } RushForm;                      /* a formation: fighters, bows, magic, healers; steps back * 16 + steps to the side + 8 */
enum { RUSH_OPEN = 1, RUSH_CORRIDOR = 2 };                       /* RushMap.open: under the sky; a dungeon, tower or temple; from bit 8 on the number of the place it belongs to */
enum { RUSH_LOW = 1, RUSH_CHASM = 2, RUSH_BRINK = 4, RUSH_DROP = 8 };           /* everybody is reached with steps of one; a chasm is close by; steps to fall down everywhere; ledges deep enough to be hurt */
typedef struct { uint8_t row[196]; uint32_t actor, sprite; uint8_t job, low, gear, pad, later, least, zero[2]; } RushFoe;      /* later: the upgraded class of an enemy; least: a leader who waits for this level of the army */
enum { RUSH_AURA_LEVEL = 40, RUSH_LAST_LEVEL = 50,               /* bosses with an aura belong to the late part of a run, the great Dorgalua to its end (the user's numbers) */
       RUSH_RODRICK_SHEET = 66, RUSH_OGRE = 77, RUSH_OGRE_SHEET = 139,                    /* him: the class and the sheet of the ogre he turns into in the story's last battle */
       RUSH_LEONAR = 46, RUSH_PHALANX_IV = 722 };               /* the undead one: too strong if he has it from the start (the user), see fk_phalanx */
/* Who can come out of the roll, one for each row of heroes[]. tier: 1 to 5. kind: 1 an ordinary soldier, 2 somebody with a
 * name (number: which one), 3 a pumpkinhead. Ordinary ones: first a group of the tier by its share, then a class, then a row.
 * weapon: the weapon skill before level 12 where the class has no other weapon yet. skill: what this unit knows from the start.
 * more: an upgraded class, only with the option Upgraded Generics; they stand behind the others, from n_roll on. Behind them, from n_more on,
 * the Mythical units (tier 5) and Nybeth the Lich: bosses of the story, who have other numbers from the moment they are ours.
 * share: with a boss the class of the sprite. */
typedef struct { uint16_t sheet; uint8_t job, tier, kind, group, share, number, weapon, more; uint16_t name, skill[4]; } RushWho;
/* A leader who was beaten may join. hero: the same person in the roll's list + 1; otherwise a tier of their own, and how much
 * lower their main stats are from then on. Both 0: never (an aura, or taken out of the roll by the user). */
typedef struct { uint16_t hero; uint8_t tier, less; } RushYield;
enum { RUSH_CLASSES = 1, RUSH_SHEETS = 5 };                                 /* RR_SHEET of rush_pool.h */
typedef struct { uint8_t table, column; uint16_t row, value, only; } RushRule;      /* a change in the game's lists while a run is played, see rush_pool.h; only: not before the person with this number is ours */
typedef struct { uint16_t sheet, skill; uint8_t level, pad; uint16_t zero; } RushLate;    /* a better form of a unit's own skill, from this level on; pad 1: a skill of a Mythical unit, which the class's list is not told of */
typedef struct { uint32_t at; uint8_t n[6]; uint16_t bytes; } RushSpot;               /* where rivals may stand in one starting layout, see rush_rival.h */
typedef struct { uint16_t file, row, sheet; uint8_t job, element; } RushDonor;        /* a row of a battle that a companion is made from */
_Static_assert(sizeof(RushSpot) == 12 && sizeof(RushDonor) == 8, "rush-mode.dat rivals");
_Static_assert(sizeof(RushWho) == 20 && sizeof(RushRule) == 8 && sizeof(RushLate) == 8, "rush-mode.dat units");
typedef struct { wchar_t one[24], her[24], help[288]; } RushName;
typedef struct { wchar_t text[192]; } RushText;
typedef struct { uint16_t type, zero, u, v, w, h; int16_t x, y; } RushObject;
typedef struct { uint8_t condition, tier, need, last; wchar_t text[96]; } RushGoal;             /* need: the class it takes, or one up to last */
/* level, top: from which level of the army on, and up to which one (0: always). count 0: a coin, as many as the battle is worth (rush_coins), goth: what one sells for.
 * door: 1 is not rolled by itself, 2 stands for one of those of its tier. */
enum { RP_NEVER = 1, RP_DOOR = 2 };
/* pool occupies the old padding byte. Existing prizes keep their item IDs and positions. */
enum { RP_SLOT = 3, RP_MARK = 4, RP_BOOK = 5, RP_ORB = 6, RP_ORIGINAL = 93, RP_BOOKS = 71, RP_ORB_COUNT = 9 };
typedef struct { uint8_t tier, kind; uint16_t item, count, goth; uint8_t level, top, door, pool; char icon[12]; wchar_t text[40]; } RushPrize;
typedef struct { char name[12]; uint16_t w, h; uint32_t bytes, at; } RushImage;
/* A unit sprite out of the game's files: standing, then the steps of walking in
 * place. x and y are a pose's corner seen from the foot point; times are 1/60 s. */
typedef struct { int16_t x, y; uint16_t w, h; const uint8_t *px; } RushPose;
typedef struct { uint16_t actor; uint8_t family, palette, steps, loop, time[6]; uint32_t colour[256]; RushPose pose[7];
               uint8_t back_steps, back_loop, back_time[6]; RushPose back[7];      /* seen from behind, back_steps 0: this one has no such pictures */
               RushPose whole; } RushBody;     /* as on the battlefield, only of somebody who has a smaller figure for the menus */
typedef struct { uint16_t actor; uint8_t family, palette, sex, pad; uint16_t zero; } RushSheet;
typedef struct { uint16_t male, female; uint8_t palette, family, own, face; } RushClass;       /* own: its look goes before the person's; face: number of the game's small face of it, 255 none */
_Static_assert(sizeof(RushMap) == 180 && sizeof(RushStart) == 48 && sizeof(RushArmy) == 52 && sizeof(RushForm) == 24 && sizeof(RushFoe) == 212 && sizeof(RushName) == 672 && sizeof(RushText) == 384 && sizeof(RushObject) == 16 &&
               sizeof(RushGoal) == 196 && sizeof(RushPrize) == 104 && sizeof(RushImage) == 24 &&
               sizeof(RushSheet) == 8 && sizeof(RushClass) == 8, "rush-mode.dat rows");
enum { FG_W = 2048, FG_H = 256, FG_LEFT = 199, FG_COLS = 112, FG_TOP = 12, FG_ROWS = 40 };      /* FIGHT!: size of the picture; the part that is not empty, in blocks of 4 by 4 */
typedef struct {
    const RushMap *maps; const RushStart *starts; const RushFoe *foes; const RushText *texts; const RushObject *objects;
    const uint8_t *groups; const RushName *names; const RushGoal *goals; const RushPrize *prizes;
    const RushImage *images; const uint8_t *pixels; const RushSheet *sheets; const RushClass *classes;
    const uint16_t (*shelf)[2];                /* the first town shop: item, stock level it needs */
    const RushWho *pool; const RushRule *rules; const RushLate *late;
    const RushFoe *heroes; const uint8_t *title, *badges, *fight;                              /* recruits; the five words for the title menu, BC7, 536x80 */
    const uint8_t *stand; const RushArmy *armies; const RushForm *forms;               /* 128 bytes for each map: a bit for each tile somebody can stand on */
    const uint8_t *rival_walk, *rival_groups, *rival_kinds; const RushSpot *rival_spots; const RushDonor *rival_donors;
    const uint8_t (*rival_rows)[196];
    const RushYield *yields; const RushFoe *crew; const RushWho *crew_who;             /* one for each leader; crew: the leader as somebody of ours */
    const RushFoe *leads; const RushArmy *lead_armies;                                  /* people of the story who lead a battle there, and the soldiers of that battle */
    unsigned n_rival_bytes, n_rival_kinds, n_rival_donors;
    RushFoe own[RUSH_UNITS]; unsigned n_own;                                           /* copies of the player's soldiers on the other side (rush_kin.h) */
    unsigned n_maps, n_starts, n_objects, n_foes, n_groups, n_goals, n_prizes, n_images, n_pixels, n_sheets, n_classes, n_heroes, n_roll, n_more, n_shelf, n_pool, n_rules, n_late, n_armies, n_forms, n_leads;
} RushData;

/* The game's own words, in the order of the WORD table. */
enum { RTX_BATTLE, RTX_FIELD, RTX_BONUS, RTX_PARTY, RTX_GO, RTX_GO_HELP, RTX_CARD_HELP, RTX_SCOUT_HELP, RTX_ROLL, RTX_ROLL_HELP, RTX_ICON, RTX_ICON_HELP = 15,
       RTX_PLACE = 20, RTX_PLACE_HELP = 24, RTX_BATTLES = 28, RTX_VICTORIES, RTX_FUNDS, RTX_GOTH, RTX_NO, RTX_VICTORY, RTX_NEW,
       RTX_KIND, RTX_SHELF = 41, RTX_ATK, RTX_DEF, RTX_EXIT, RTX_COUNT };          /* RTX_KIND: one word for each kind of reward, from RG_PACK on */

extern RushData rush_data;
/* An enemy by number: the story's own soldiers first, then the recruits (but for the upgraded ones, which stand in no save), then the leaders; far behind them copies of our own. */
enum { RUSH_OWN = 0xe000 };
static inline const RushFoe *rush_foe(unsigned i) {
    if (i >= RUSH_OWN) return i - RUSH_OWN < rush_data.n_own ? rush_data.own + (i - RUSH_OWN) : NULL;
    if (i < rush_data.n_foes) return rush_data.foes + i;
    i -= rush_data.n_foes;
    if (i < rush_data.n_roll) return rush_data.heroes + i;
    i -= rush_data.n_roll;
    return i < rush_data.n_leads ? rush_data.leads + i : NULL;
}
/* Does this one lead the enemies of the card? The first one does, and later in a run two or three bosses together (rush_push.h). */
static inline int rush_leads(const RushCard *c, unsigned i) {
    if (c->what != EV_LEADER || !i || i >= c->foes) return c->what == EV_LEADER && !i;
    const RushFoe *f = c->foe_row[i] >= rush_data.n_foes + rush_data.n_roll ? rush_foe(c->foe_row[i]) : NULL;
    return f && (f->least || (f->row[2] | f->row[3] << 8) == RUSH_RODRICK_SHEET);
}
static inline const wchar_t *rush_word(unsigned i) { return rush_data.texts[i].text; }
extern wchar_t rush_home[MAX_PATH * 2];    /* the game's folder, with a closing backslash */
/* Copies the snapshot; 0 when the screen is closed. */
int rush_snapshot(RushFrame *out);
/* The still for the game (rush_still.h): room for RC_W * RC_H dots, NULL: none is wanted; and that it is there. */
uint8_t *rush_still_wanted(void);
void rush_still_taken(int good);
unsigned rush_hit(const RushFrame *f, int x, int y);
int rush_compose(uint32_t *pixels, const RushFrame *f);
const RushBody *rush_body(unsigned actor, unsigned family, unsigned palette, int *ready);
void rush_head(const RushBody *b, int above, uint32_t *to);      /* a small face of 64 by 64 dots; above: how many of them over somebody's hair */
uint32_t *rush_poses(unsigned job, const uint8_t *frame, unsigned n, unsigned w, unsigned h, unsigned foot);
extern volatile LONG rush_bodies, rush_live;
/* An item's own icon, 64 by 64 dots, out of the game's files. 0: there is none. */
int rush_item(unsigned icon, unsigned tone, uint32_t *out);

enum { RC_W = 1920, RC_H = 1080, RC_HEADS = 1232, RC_TOTAL = RC_HEADS + 130, RC_LEAVE = 700,          /* in the strip below the picture: the icon to leave with, its name */
       RC_BIG = 690, RC_SMALL = 312, RC_GAP = 16, RC_LEFT = 212, RC_TOP = 124, RC_TALL = 500,
       RC_LINE_W = 4096, RC_LINE_H = 64, RC_INFO = 164, RC_INFO_W = 1660,           /* the help line on top; long texts scroll */
       RC_ROW = 244, RC_CELL = 139, RC_BOX = 860, RC_STONE = RC_BOX + 194, RC_PLACE = 330,                   /* unit row, highlight top, the stones for traits, places */
       RC_FACE_X = -54, RC_FACE_Y = 733, RC_FACE = 353, RC_FACE_RISE = 28,          /* portrait, how far it slides up */
       RC_COLUMN_X = 88, RC_COLUMN_Y = 116, RC_COLUMN_W = 96, RC_COLUMN_H = 470,     /* the round icons at the left with their shadows */
       RC_AGAIN_X = 1674, RC_AGAIN_Y = 330, RC_AGAIN = 45,                           /* middle and reach of the ring for other battles, above the card of a challenge (PS_X) */
       };                                /* in that strip too, from RC_HEADS on: the faces of the enemies (rush_heads.h) */
/* The game's question window, with the measures of its own (mn_commonwin_confirm): the paper grows upwards with the lines,
 * the small window with the two answers stays. RQ_*: the part of the screen that is painted for it, then a strip for the cursors. */
enum { RQ_X = 368, RQ_Y = 140, RQ_W = 1216, RQ_H = 640, RQ_ALL = 710, RQ_LEFT = 378, RQ_WIDE = 1164, RQ_TALL = 232, RQ_LINE = 44, RQ_LINES = 6, RQ_END = 640,
       RQ_PICK_X = 1266, RQ_PICK_Y = 578, RQ_PICK_W = 299, RQ_PICK_H = 182, RQ_ROW_X = 1292, RQ_ROW_Y = 617, RQ_ROW_W = 251, RQ_ROW_H = 50 };
static inline int rq_hit(int x, int y) {
    return x < RQ_ROW_X || x >= RQ_ROW_X + RQ_ROW_W || y < RQ_ROW_Y || y >= RQ_ROW_Y + 2 * RQ_ROW_H ? -1 : (y - RQ_ROW_Y) / RQ_ROW_H;
}
/* The page of options: the game's window again. OQ_*: the part of the screen that is painted, then a strip for the cursors. */
enum { OP_CLOSE = 130, OP_LEFT = 400, OP_TOP = 93, OP_WIDE = 1120, OP_FIRST = OP_TOP + 84, OP_STEP = 56, OP_GAP = 24, OP_BAR_X = OP_LEFT + 44, OP_BAR_W = OP_WIDE - 88, OP_BAR_H = 52,
       OP_WORD_1 = 1130, OP_WORD_0 = 1346, OP_HELP = 170, OQ_X = OP_LEFT - 10, OQ_Y = OP_TOP - 10, OQ_W = OP_WIDE + 20, OQ_H = 934, OQ_ALL = OQ_H + 70 };
static inline int op_row_top(unsigned row) { return OP_FIRST + OP_STEP * (int)row + (row == OP_BACK ? OP_GAP : 0); }
/* The row under a point, -1: none. */
static inline int op_hit(int x, int y) {
    if (x < OP_BAR_X || x >= OP_BAR_X + OP_BAR_W) return -1;
    for (int row = 0; row < OP_ROWS; ++row) if (y >= op_row_top((unsigned)row) && y < op_row_top((unsigned)row) + OP_STEP) return row;
    return -1;
}
static inline int op_side(int x) { return x < OP_WORD_1 - 110 ? -1 : x < (OP_WORD_1 + OP_WORD_0) / 2 ? 1 : 0; }
/* Iron Mode has no Load, and without rivals there is no icon for them: what is below moves up. */
static inline int rush_icon_there(const RushFrame *f, unsigned at) { return at >= RU_ICON && at < RU_ICON + RU_ICONS && !(at == RU_LOAD && f->iron.on) && !(at == RU_RIVALS && f->rivals == RN_OFF); }
static inline int rush_icon_row(const RushFrame *f, unsigned at) { int row = 0; for (unsigned i = RU_ICON; i < at; ++i) row += rush_icon_there(f, i); return row; }
/* Where a card shows its battlefield. */
static inline RECT rush_picture(unsigned selected, unsigned i) {
    int x = RC_LEFT;
    for (unsigned k = 0; k < i; ++k) x += (k == selected ? RC_BIG : RC_SMALL) + RC_GAP;
    return i == selected ? (RECT){x + 14, RC_TOP + 116, x + 364, RC_TOP + 320} : (RECT){x + 14, RC_TOP + 116, x + 298, RC_TOP + 280};
}
#endif
