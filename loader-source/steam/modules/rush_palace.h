/* The Palace of the Dead on the screen of a run: the hall with its three cards, the oath, and the prize after the victory.
 * What lies where and when is in rush_rite.h, the picture in rush_tarot.h, what a challenge does in rush_hall.h.
 * Game thread; everything in rush.ui is written under rush_lock. Included by rush_mode.h. */
#ifndef RUSH_PALACE_H
#define RUSH_PALACE_H
static struct { unsigned visits, stage, asked, heard, landed, turned, turns, flipped; } ph;       /* what was heard and done already */

/* ---- bonus objectives ---- */
/* Nobody could meet this one while the challenge is in force, or only by luck. */
static int pd_bars(const RushDare *d, unsigned condition) {
    enum { ACCURATE = 3, CARD = 2, AREA = 4, KNOCK = 5, HEAL_MAGIC = 9, CURE_MAGIC = 10, DEBUFF = 55, RECRUIT = 8, HEAL = 13, GIVE_MP = 14, REVIVE = 17, EXORCISE = 11, BUFF = 15, TREASURE = 12,
           HAND = RUSH_HAND, PIT = RUSH_PIT, LEDGE = RUSH_LEDGE, FINISH = RUSH_FINISH, BACK = RUSH_BACK };
    static const uint8_t never[][2] = {{4, CARD}, {13, KNOCK}, {25, HEAL_MAGIC}, {25, CURE_MAGIC}, {25, DEBUFF}, {25, AREA}, {31, KNOCK}, {38, DEBUFF}, {38, AREA},
                                       {39, ACCURATE}, {39, AREA}, {39, KNOCK}, {46, DEBUFF}, {46, AREA},
                                       {36, KNOCK}, {37, KNOCK}, {68, KNOCK}, {43, CURE_MAGIC}, {75, CURE_MAGIC},
                                       {48, RECRUIT}, {73, RECRUIT}, {73, HEAL_MAGIC}, {73, CURE_MAGIC}, {73, HEAL}, {73, REVIVE}, {80, RECRUIT}, {33, RECRUIT}, {56, RECRUIT}, {56, CURE_MAGIC}, {56, GIVE_MP}, {56, REVIVE}, {63, HEAL}, {63, GIVE_MP}, {63, REVIVE},
                                       {25, EXORCISE}, {38, EXORCISE}, {46, EXORCISE}, {56, EXORCISE},
                                       {25, BUFF}, {56, BUFF}, {63, BUFF}, {56, TREASURE}, {63, TREASURE}, {40, KNOCK},
                                       /* everybody teleports out of it; nobody can be pushed; the challenge itself */
                                       {9, PIT}, {13, PIT}, {31, PIT}, {36, PIT}, {37, PIT}, {39, PIT}, {40, PIT}, {56, PIT}, {68, PIT}, {34, PIT},
                                       {9, LEDGE}, {13, LEDGE}, {31, LEDGE}, {36, LEDGE}, {37, LEDGE}, {39, LEDGE}, {40, LEDGE}, {56, LEDGE}, {68, LEDGE}, {34, LEDGE},
                                       {15, BACK}, {34, BACK}, {39, BACK}, {56, BACK}, {66, BACK}, {34, FINISH}, {39, FINISH}, {56, FINISH}, {4, HAND}, {56, HAND}};
    for (unsigned i = 0; d && i < sizeof never / sizeof *never; ++i) if (never[i][0] == d->number && never[i][1] == condition) return 1;
    return 0;
}
/* Takes such objectives off the three battles. No dice: after a load the same ones stand there. */
static void rush_other_goal(RushCard *card, unsigned i, unsigned k, const uint8_t jobs[256]) {       /* card number i; the same one every time */
    const RushDare *d = rush_dare(pd.sworn);
    uint8_t good[256];
    unsigned n = 0;
    for (unsigned tier = k;; --tier) {
        for (unsigned j = 0; j < rush_data.n_goals; ++j)
            if (rush_data.goals[j].tier == tier && rush_goal_may(card, k, j, jobs) && !(d && pd_bars(d, rush_data.goals[j].condition))) good[n++] = (uint8_t)j;
        if (n || k != 2 || tier == 1) break;                 /* in the last place one of the middle ones, if there is no hard one */
    }
    if (n) card->goal[k] = good[(card->map * 31u + card->start * 7u + i) % n];
}
static int pd_all_undead(void) { const RushDare *d = rush_dare(pd.sworn); return d && (d->feat == RX_UNDEAD || d->feat == RX_DEAD); }
/* Undead among the enemies, and somebody who can send them off for good: then that is the hard one of the three (the user, 28 December 2026). No dice. */
static void rush_undead_goals(RushCard *card, const uint8_t jobs[256]) {
    unsigned goal = 0;
    while (goal < rush_data.n_goals && rush_data.goals[goal].condition != RUSH_BY_EXORCISM) ++goal;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) if (rush_goal_may(card + i, 2, goal, jobs)) card[i].goal[2] = (uint8_t)goal;
}
static void rush_fit_goals(RushCard *card, const uint8_t jobs[256]) {
    const RushDare *d = rush_dare(pd.sworn);
    static const uint8_t nobody[256];
    const int lent = d && d->feat == RX_STRANGERS;           /* other soldiers fight: nothing that takes a class or a spell of ours */
    const unsigned casts = rush_casts;
    if (lent) rush_casts = 0;
    if (d) rush_undead_goals(card, lent ? nobody : jobs);     /* others may stand there now */
    for (unsigned i = 0; i < RUSH_CARDS; ++i)               /* without one too: a leader or strangers may have come, and with them other enemies */
        for (unsigned k = 0; k < RUSH_GOALS; ++k)
            if (card[i].goal[k] < rush_data.n_goals && (pd_bars(d, rush_data.goals[card[i].goal[k]].condition) || !rush_goal_may(card + i, k, card[i].goal[k], lent ? nobody : jobs))) rush_other_goal(card + i, i, k, lent ? nobody : jobs);
    rush_casts = casts;
}

/* A forged sword stands for the forged weapons. */
static unsigned ph_forged(void) {
    for (unsigned i = 1; i < 610; ++i) { const uint8_t *row = rg_arm(i); if (row && row[2] == 3 && row[14]) return i; }
    return 1;
}
/* ---- the lich ---- */
static const wchar_t *ph_line(int held, int again) {
    static const wchar_t *const fresh[] = {
        L"Fresh cards for warm hands.", L"Three cards. Take one, or take nothing. The dead can wait.", L"You again. Still breathing, I see.",
        L"I laid them out myself. No two of them are kind.", L"Choose well. I have shelves to fill.", L"The living are always in a hurry. Look first.",
        L"One of these will suit you. One of them suited the last fellow, too.", L"Do sit down. No? They never do."};
    static const wchar_t *const same[] = {L"The same three. They do not grow sweeter with age.", L"Still thinking? I have centuries.", L"Look all you like. Looking is free."};
    static const wchar_t *const sworn[] = {L"Sworn is sworn. Come back when it is done, or when you are.", L"No, you may not give it back.", L"It suits you already. Off you go."};
    const unsigned n = pd.sworn_count * 5u + pd.offer_at * 3u + ph.visits;
    if (held) return sworn[n % 3];
    if (again) return same[n % 3];
    return pd.sworn_count || pd.offer_at > 1 || ph.visits > 1 ? fresh[n % 8] : L"Visitors. Living ones, even. Swear a card, and your next battle obeys it.";
}
static void ph_say(const wchar_t *line) { rush.ui.hall.word = line; rush.ui.hall.word_at = rush_ms(); }

/* ---- what the main screen shows of it. Under rush_lock ---- */
static void ph_publish(void) {
    RushPalace *h = &rush.ui.hall;
    if (h->sworn != pd.sworn) { h->sworn = pd.sworn; h->sworn_at = rush_ms(); }
    h->fresh = !pd.sworn && pd.offer_at && !pd.looked;
    h->team = le_team();
    /* The drawing gets their pictures ready before anybody walks in. */
    if (!h->open && !pd.sworn) memcpy(h->card, pd.offer, sizeof h->card);
    if (!h->sort[0].icon) { h->sort[0] = rg_thing(FD_MARK_SINGER); h->sort[1] = rg_thing(PG_OBERYTH); h->sort[2] = rg_thing(FD_ORB + 3); h->sort[3] = rg_thing(ph_forged()); }
}
static void ph_forget(void) { memset(&rush.ui.hall, 0, sizeof rush.ui.hall); ph.stage = 0; rk_after(); pf.on = NULL; pf.tame = 0; le_keep.on = 0; }
/* A beaten challenge pays before anything else is seen to. */
static void ph_win(void) {
    RushPalace *h = &rush.ui.hall;
    const int trade = pd_trading();                          /* sworn, but the trait for our army was not picked yet: also after a load */
    if ((!pd.due && !trade) || h->won) return;
    if (trade && !rush_trait(pd.pick[0])) pd_minor();
    h->won = trade ? pd.sworn : pd.due;
    h->trade = (unsigned)trade;
    h->prizes = 0;
    h->all = h->goods = 0;
    if (!trade && pd.set == PS_BOTH) { memcpy(h->prize, pd.pick, sizeof h->prize); h->prizes = h->all = 1; }
    else if (trade || pd.set == PS_PICK) while (h->prizes < 3 && pd.pick[h->prizes]) { h->prize[h->prizes] = pd.pick[h->prizes]; ++h->prizes; }
    else {                                                   /* one card for all of it */
        h->prizes = h->all = pd.set == PS_ALL;
        h->prize[0] = h->all ? rush_dare(pd.due)->list[0] : 0;
        for (unsigned k = 0; k < PD_GOODS && pd.set == PS_GOODS; ++k) if (pd.goods[k].item) { h->good[h->goods] = rg_thing(pd.goods[k].item); h->count[h->goods++] = pd.goods[k].count; }
        h->prizes = 1;
    }
    h->over_prize = h->prizes > 2;
    h->taken_prize = 0;
    h->won_at = rush_ms() + 160;
    h->open = 0;
    ph.stage = ph.landed = ph.turned = 0;
    ph.heard = h->over_prize;
}
static void ph_open(void) {
    pd_deal(rush_run());
    pd_mend();
    AcquireSRWLockExclusive(&rush_lock);
    RushPalace *h = &rush.ui.hall;
    h->held = pd.sworn != 0;
    h->looked = pd.looked || h->held;
    h->open = ++ph.visits;
    h->at = rush_ms();
    h->out = h->taken = h->asked = 0;
    h->over = 1;
    for (unsigned k = 0; k < RD_RANKS; ++k) h->card[k] = h->held ? (k == 1 ? pd.sworn : 0) : pd.offer[k];
    ph_say(ph_line(h->held != 0, h->looked != 0));
    ReleaseSRWLockExclusive(&rush_lock);
    ph.stage = ph.asked = ph.landed = ph.turned = 0;
    ph.heard = 1;
    if (!pd.sworn) pd.looked = 1;
}

/* ---- keys, pad and mouse. Under rush_lock ---- */
static int ph_mine(void) { return rush.ui.hall.won || rush.ui.hall.open; }
static void ph_prize_press(void) {
    RushPalace *h = &rush.ui.hall;
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - h->won_at);
    if (h->taken_prize || t < PP_FIRST) return;
    if (t < PP_TURN_AT) h->won_at = now - PP_TURN_AT;                          /* it is seen to turn over */
    else if (t < PP_READY) return;
    else if (t >= PP_READY + PP_WAIT) { h->taken_prize = h->over_prize + 1; h->prize_at = now; }
}
/* Twice for an oath: it cannot be taken back. */
static void ph_press(unsigned k) {
    static const wchar_t *const sure[RD_RANKS] = {L"That one? Say it again, and it is sworn.", L"Bold. Say it once more, and there is no way back.", L"Oh. That one. Say it again. Please."};
    RushPalace *h = &rush.ui.hall;
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - h->at);
    if (h->out) return;
    if (h->taken) {
        const int64_t since = (int64_t)(now - h->taken_at);
        if (since >= PO_HURRY && since < PO_BURNT) h->taken_at = now - PO_BURNT;
        return;
    }
    if (t < ph_ready_at(h)) { if (t >= PH_AGAIN) h->at = now - ph_ready_at(h); return; }
    if (t < ph_ready_at(h) + CH_GUARD) return;
    if (h->held) { h->out = now; return; }
    if (k >= RD_RANKS || !ph_there(h, (int)k)) return;
    if (h->asked != k + 1) { h->asked = k + 1; h->asked_at = now; ph_say(sure[rush_dare(h->card[k]) ? rush_dare(h->card[k])->rank : 0]); }
    else if (now - h->asked_at >= CH_GUARD) { h->taken = k + 1; h->taken_at = now; h->word = NULL; }
}
static void ph_leave(void) {
    RushPalace *h = &rush.ui.hall;
    if (h->taken) { ph_press(h->over); return; }
    if (h->asked) { h->asked = 0; ph_say(L"As you like."); }
    else if (!h->out) h->out = rush_ms();
}
static void ph_key(unsigned key, int repeated) {
    RushPalace *h = &rush.ui.hall;
    const unsigned turn = key == VK_LEFT ? 2 : key == VK_RIGHT ? 1 : 0;
    rush.ui.mouse = 0;
    if (h->won) {
        if (key == VK_RETURN && !repeated) ph_prize_press();
        else if (turn && h->prizes > 1 && !h->taken_prize) h->over_prize = (h->over_prize + (turn == 1 ? 1 : h->prizes - 1)) % h->prizes;
    } else if (turn) {
        if (!h->held && !h->taken && !h->out) { h->over = (h->over + turn) % RD_RANKS; h->asked = 0; }
    } else if (repeated) return;
    else if (key == VK_RETURN) ph_press(h->over);
    else if (key == VK_ESCAPE) ph_leave();
}
static void ph_hover(void) {
    RushPalace *h = &rush.ui.hall;
    const int at = h->won ? pp_hit(h, rush.mx, rush.my) : ph_hit(h, rush.mx, rush.my);
    if (at < 0) return;
    if (h->won) { if (!h->taken_prize) h->over_prize = (unsigned)at; }
    else if (!h->taken && !h->out && h->over != (unsigned)at) { h->over = (unsigned)at; h->asked = 0; }
}
static void ph_click(unsigned message) {
    RushPalace *h = &rush.ui.hall;
    rush.ui.mouse = 1;
    ph_hover();
    if (h->won) {
        const int in = pp_hit(h, rush.mx, rush.my) >= 0 || h->prizes < 2 || (int64_t)(rush_ms() - h->won_at) < PP_READY;
        if (message != WM_RBUTTONDOWN && in) ph_prize_press();
    } else if (message == WM_RBUTTONDOWN) ph_leave();
    else if (px_hall(h, (int64_t)(rush_ms() - h->at)) && px_hit(0, rush.mx, rush.my)) { h->asked = 0; h->out = rush_ms(); }
    else if (h->taken || (int64_t)(rush_ms() - h->at) < ph_ready_at(h)) ph_press(h->over);
    else {
        const int at = ph_hit(h, rush.mx, rush.my);
        if (at >= 0) ph_press((unsigned)at);
        else if (h->asked) ph_leave();
    }
}

/* ---- each step ---- */
/* The prize of a beaten challenge. 1: it is still shown. */
static int ph_step_prize(void) {
    AcquireSRWLockShared(&rush_lock);
    const RushPalace h = rush.ui.hall;
    ReleaseSRWLockShared(&rush_lock);
    if (!h.won) return 0;
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - h.won_at), since = (int64_t)(now - h.prize_at);
    if (!h.taken_prize) {
        if (!ph.landed && t >= PP_FIRST + PP_FLY * 3 / 4) { ph.landed = 1; rush_sound(1); }
        if (!ph.turned && t >= PP_TURN_AT + PP_TURN / 2) { ph.turned = 1; rush_sound(RS_BEAT); }
        if (h.over_prize != ph.heard && t >= PP_READY) rush_sound(1);
        ph.heard = h.over_prize;
        return 1;
    }
    if (ph.stage < 1) { ph.stage = 1; rush_sound(2); if (h.trade) pd_trade(h.taken_prize - 1); else pd_take(h.taken_prize - 1); }
    if (since < pp_end(&h)) return 1;
    rush_sound(9);
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.hall.won = 0;
    if (h.trade && rush_trait(pd.trade[0]) && rush_trait(pd.trade[1])) {
        static wchar_t line[128];
        swprintf(line, 128, L"Your army has %ls for the next battle. The enemies have %ls.", rush_trait(pd.trade[0])->name, rush_trait(pd.trade[1])->name);
        rush_say(line);
    }
    rush.ui.hall.trade = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    ph.stage = 0;
    return 1;
}
/* The battles turn over under the challenge that was just sworn. 1: they still do. Any key ends it at once. */
static int ph_turning(void) { return tn_busy(&rush.ui.hall, rush_ms()); }
static void ph_hurry(void) { rush.ui.hall.turn_at = rush_ms() - TN_END; }                   /* under rush_lock */
static int ph_step_turn(void) {
    if (!rush.ui.hall.turn || ph.flipped >= RUSH_CARDS) return 0;
    const unsigned n = tn_turned((int64_t)(rush_ms() - rush.ui.hall.turn_at));
    if (n > ph.flipped) { ph.flipped = n; rush_sound(1); }
    rush.heard = rush.ui.focus;
    return ph_turning();
}
/* The hall. 1: it is open. */
static int ph_step(void) {
    AcquireSRWLockShared(&rush_lock);
    const RushPalace h = rush.ui.hall;
    ReleaseSRWLockShared(&rush_lock);
    if (!h.open) return 0;
    const uint64_t now = rush_ms();
    if (h.taken) {
        const int64_t since = (int64_t)(now - h.taken_at);
        if (ph.stage < 1) {
            ph.stage = 1;
            rush_sound(2);
            if (pd_swear(h.taken - 1) && !fd_changes(rush_dare(pd.sworn))) {          /* one that changes the battles does so later, before the player's eyes */
                RushUnit unit[RUSH_UNITS];
                uint8_t jobs[256];
                unsigned shown, level;
                rush_read_army(unit, &shown, &level, jobs);
                AcquireSRWLockExclusive(&rush_lock);
                rush_fit_goals(rush.ui.card, jobs);
                ++rush.ui.version;
                ReleaseSRWLockExclusive(&rush_lock);
            }
        }
        if (ph.stage < 2 && since >= PO_NAME) { ph.stage = 2; rush_sound(RS_AWARD); }         /* its name: the sound a battle begins with */
        if (since < PO_END) return 1;
        const RushDare *d = rush_dare(pd.sworn);
        wchar_t line[128] = L"";
        if (d) swprintf(line, 128, L"%ls is sworn. It goes with you into any of these battles.", d->name);
        RushCard card[RUSH_CARDS];
        const int turns = fd_changes(d);
        memcpy(card, rush.ui.card, sizeof card);
        if (turns) {
            RushUnit unit[RUSH_UNITS];
            uint8_t jobs[256];
            unsigned shown, level;
            rush_read_army(unit, &shown, &level, jobs);
            fd_fit(card, level);
            rush_fit_goals(card, jobs);
        }
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.hall.open = rush.ui.hall.taken = 0;
        if (turns && memcmp(card, rush.ui.card, sizeof card)) {
            memcpy(rush.ui.card, card, sizeof card);
            rush.ui.hall.turn = ++ph.turns;
            rush.ui.hall.turn_at = rush_ms();
            ph.flipped = 0;
        }
        ph_publish();
        rush_focus(RU_CARD + rush.ui.selected);
        rush_say(line);
        if (pd_trading()) ph_win();                              /* three traits lie there right away */
        ReleaseSRWLockExclusive(&rush_lock);
        rush.heard = rush.ui.focus;
        return 1;
    }
    if (h.out) {
        if (ph.stage < 9) { ph.stage = 9; rush_sound(3); }
        if (now - h.out < PH_CLOSE) return 1;
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.hall.open = 0;
        ph_publish();
        ReleaseSRWLockExclusive(&rush_lock);
        rush.heard = rush.ui.focus;
        return 1;
    }
    const int64_t t = (int64_t)(now - h.at);
    const unsigned landed = ph_landed(&h, t), turned = ph_turned(&h, t);
    if (landed > ph.landed || turned > ph.turned) rush_sound(1);
    else if (t >= ph_ready_at(&h) && h.over != ph.heard) rush_sound(1);
    if (h.asked && h.asked != ph.asked) rush_sound(2);
    ph.landed = landed; ph.turned = turned; ph.heard = h.over; ph.asked = h.asked;
    return 1;
}
#endif
