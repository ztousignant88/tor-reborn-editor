/* The Palace of the Dead: what lies where at which moment. The lich lays down three cards, they turn over, one is sworn
 * and burns; it hangs beside the battles; before the first turn of its battle it is shown once more; after the victory
 * it turns over into its prize. Both threads ask these functions, so sounds and picture cannot drift apart. Times are
 * milliseconds. No engine access, no drawing. */
#ifndef RUSH_RITE_H
#define RUSH_RITE_H
#include "rush_deal.h"
#include "rush_dare.h"
/* ---- the hall ---- */
enum { PH_PITCH = 490, PH_Y = 474, PH_RISE = 420,                                               /* the row of cards; the hall comes out of the dark */
       PH_FIRST = 900, PH_NEXT = 420, PH_FLY = 560, PH_TURN_AT = 2500, PH_TURN_NEXT = 460, PH_TURN = 480,
       PH_READY = PH_TURN_AT + 2 * PH_TURN_NEXT + PH_TURN + 40, PH_CLOSE = 320,
       PH_AGAIN = 300, PH_AGAIN_NEXT = 90, PH_AGAIN_READY = PH_AGAIN + 2 * PH_AGAIN_NEXT + PH_FLY };  /* cards that were seen before lie there open */
enum { PO_GATHER = 640, PO_FIRE = 480, PO_NAME = 1250, PO_BURN = 1750, PO_BURNT = 3900, PO_LEAVE = 4050, PO_END = 4500, PO_HURRY = 1500, PO_FIRST_HAND = 260 };
static inline int ph_there(const RushPalace *p, int k) { return p->held ? k == 1 : rush_dare(p->card[k]) != NULL; }
static inline int ph_fly_at(const RushPalace *p, int k) { return p->looked ? PH_AGAIN + k * PH_AGAIN_NEXT : PH_FIRST + k * PH_NEXT; }
static inline int ph_turn_at(const RushPalace *p, int k) { return p->looked ? -PH_TURN : PH_TURN_AT + k * PH_TURN_NEXT; }
static inline int ph_ready_at(const RushPalace *p) { return p->looked ? PH_AGAIN_READY : PH_READY; }
static inline int ph_x(int k) { return RC_W / 2 + (k - 1) * PH_PITCH; }
static inline float ph_tilt(int k) { return (float)(k - 1) * .075f; }
static inline int ph_hit(const RushPalace *p, int x, int y) {
    for (int k = 0; k < RD_RANKS; ++k) if (ph_there(p, k) && x >= ph_x(k) - CH_W / 2 - 8 && x < ph_x(k) + CH_W / 2 + 8 && y >= PH_Y - CH_H / 2 - 10 && y < PH_Y + CH_H / 2 + 10) return k;
    return -1;
}
/* The lich below his cards, in the poses he has in battle: standing (three), speaking, gathering, both arms up, a wide throw (three), one hand up. */
enum { LY_STAND, LY_LEFT, LY_RIGHT, LY_SPEAK, LY_GATHER, LY_RAISE, LY_DEAL, LY_DEAL_2, LY_DEAL_3, LY_WARN, LY_POSES, LY_X = RC_W / 2, LY_Y = 990 };
/* said: since when he speaks, or negative; asked: since when a card is asked for twice; taken: since the oath. */
static inline unsigned ph_pose(const RushPalace *p, int64_t t, int64_t said, int speaks, int64_t asked, int64_t taken) {
    if (taken >= 0) return taken < PO_FIRST_HAND ? LY_GATHER : LY_RAISE;
    if (!p->out) {
        if (p->looked && t >= PH_AGAIN - 180 && t < PH_AGAIN_READY - 160) return t < PH_AGAIN ? LY_GATHER : t < PH_AGAIN + 260 ? LY_DEAL : LY_DEAL_3;
        for (int k = 0; k < 3 && !p->looked; ++k) {                                         /* one throw for each card */
            const int64_t d = t - ph_fly_at(p, k);
            if (ph_there(p, k) && d >= -170 && d < 250) return d < -20 ? LY_GATHER : d < 70 ? LY_DEAL : d < 160 ? LY_DEAL_2 : LY_DEAL_3;
        }
        if (!p->looked && t >= PH_TURN_AT - 240 && t < PH_READY - 60) return t < PH_TURN_AT - 40 ? LY_GATHER : LY_RAISE;
        if (p->asked && asked >= 0 && asked < 620) return LY_WARN;
        if (speaks && said >= 0) return (unsigned)(said / 140) & 1 ? LY_STAND : LY_SPEAK;
    }
    const int64_t s = t % 800;                                                              /* the game's own four steps */
    return s < 267 ? LY_RIGHT : s < 400 ? LY_STAND : s < 667 ? LY_LEFT : LY_STAND;
}
/* How much of his magic is in the air. */
static inline float ph_magic(const RushPalace *p, int64_t t, int64_t taken) {
    if (taken >= 0) return 1;
    const int64_t from = p->looked ? PH_AGAIN - 180 : PH_FIRST - 170, to = p->looked ? PH_AGAIN_READY - 160 : PH_READY - 60;
    const float in = ch_part(t, (int)from, 260), out = ch_part(t, (int)to, 520);
    return in * (1 - out);
}
/* A small picture to leave with, for the mouse: in the hall and in the Chaos Gate, whose army needs the corner. */
enum { PX_HALL_X = 1842, PX_HALL_Y = 1008, PX_GATE_X = 1824, PX_GATE_Y = 744, PX_R = 38 };
static inline int px_hit(int gate, int x, int y) { const int u = x - (gate ? PX_GATE_X : PX_HALL_X), v = y - (gate ? PX_GATE_Y : PX_HALL_Y); return u * u + v * v <= PX_R * PX_R || (u >= -292 && u < 0 && v >= -26 && v < 26); }        /* the icon, or the plate with its name */
static inline int px_hall(const RushPalace *p, int64_t t) { return p->open && !p->won && !p->taken && !p->out && t >= PH_RISE; }
/* What can be heard: cards that land, cards that turn. */
static inline unsigned ph_landed(const RushPalace *p, int64_t t) { unsigned n = 0; for (int k = 0; k < RD_RANKS; ++k) n += ph_there(p, k) && t >= ph_fly_at(p, k) + PH_FLY * 3 / 4; return n; }
static inline unsigned ph_turned(const RushPalace *p, int64_t t) { unsigned n = 0; for (int k = 0; k < RD_RANKS && !p->looked; ++k) n += ph_there(p, k) && t >= ph_turn_at(p, k) + PH_TURN / 2; return n; }
/* ---- a card is sworn: it comes forward, fire closes around it, its name, it burns from below, all is dark ---- */
/* ---- the card beside the battles ---- */
/* It burnt in the hall; here it comes back out of the embers, in its place: PS_WAIT the screen alone, PS_GLOW they gather,
 * then the fire runs over it the other way round. */
enum { PS_X = 1674, PS_Y = 536, PS_W = 118, PS_WAIT = 180, PS_GLOW = 420, PS_FORM = 1050, PS_IN = PS_WAIT + PS_GLOW + PS_FORM };
/* ---- the prize ---- */
enum { PP_FIRST = 260, PP_FLY = 520, PP_TURN_AT = 1250, PP_TURN = 620, PP_SPREAD = 460, PP_READY = PP_TURN_AT + PP_TURN + PP_SPREAD, PP_WAIT = 260, PP_Y = 566,
       PP_GATHER = 300, PP_GO = 760, PP_LAND = 460 };
static inline int pp_x(const RushPalace *p, int k) { return p->prizes > 2 ? ch_x(k) : p->prizes == 2 ? RC_W / 2 + (2 * k - 1) * CH_PITCH / 2 : RC_W / 2; }
static inline int pp_hit(const RushPalace *p, int x, int y) {
    for (int k = 0; k < (int)p->prizes; ++k) if (x >= pp_x(p, k) - CH_W / 2 && x < pp_x(p, k) + CH_W / 2 && y >= PP_Y - CH_H / 2 && y < PP_Y + CH_H / 2) return k;
    return -1;
}
static inline int pp_end(const RushPalace *p) { return (p->prizes > 1 ? PP_GATHER : 0) + PP_GO + PP_LAND; }
/* ---- before the first turn ---- */
enum { PB_WAIT = 450, PB_IN = 520, PB_BREAK = 3300, PB_LIGHT = 420, PB_END = PB_BREAK + PB_LIGHT };     /* PB_WAIT: its pictures are read */
/* ---- a challenge changes the battles: once its card hangs there, theirs turn over, the nearest one first ---- */
enum { TN_WAIT = 1500, TN_NEXT = 210, TN_TURN = 580, TN_END = TN_WAIT + 2 * TN_NEXT + TN_TURN + 260 };
static inline int tn_at(int k) { return TN_WAIT + (RUSH_CARDS - 1 - k) * TN_NEXT; }
static inline int tn_busy(const RushPalace *p, uint64_t now) { return p->turn && (int64_t)(now - p->turn_at) < TN_END; }
static inline unsigned tn_turned(int64_t t) { unsigned n = 0; for (int k = 0; k < RUSH_CARDS; ++k) n += t >= tn_at(k) + TN_TURN / 2; return n; }
/* ---- in the battle: a piece of the prize is gone ---- */
enum { PT_IN = 260, PT_HOLD = 2000, PT_OUT = 380, PT_END = PT_HOLD + PT_OUT };
/* The line on top while the hall or the prize is there. */
static inline const wchar_t *ph_hint(const RushPalace *h) {
    if (h->won && h->trade) return L"An even trade. Take the trait your whole army shall have. The Palace takes another one for theirs.";
    if (h->won && h->goods) return L"The Palace pays its debts. It goes into your bag.";
    if (h->won && h->all) return L"The Palace pays its debts. All of these traits wait at the Chaos Gate.";
    if (h->won && rush_dare(h->won) && rush_dare(h->won)->gives == RP_LONE) return L"The Palace pays its debts. Take one, for the soldier who stood alone.";
    if (h->won) return h->prizes > 1 ? L"The Palace pays its debts. Take one of these traits." : L"The Palace pays its debts. This trait waits at the Chaos Gate.";
    if (h->held) return L"This challenge goes with you into the next battle. It stays until you have won.";
    if (h->asked) return L"Press once more to swear it. It cannot be given back.";
    const RushDare *d = rush_dare(h->card[h->over % 3]);
    return d ? rush_dare_way(d, h->team) : L" ";
}
#endif
