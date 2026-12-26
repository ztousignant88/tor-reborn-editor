/* Deneb's Emporium while a run is played: three covered cards, green, blue and gold, for 10,000, 20,000 and 40,000 Goth. One
 * may be bought after every victory, and only then it is seen what it was. They help to catch up: somebody new, a level for
 * the shops, a pack of recipe books, gear or a spell. What lies where and when is in rush_stand.h, the picture in
 * rush_brew.h. Part of rush_mode.h, game thread only.
 *
 * It opens from the Rush screen and goes back to it, like the Palace and the Chaos Gate (RushFrame.stall and .stand). The
 * game's shop is not opened for it. Her lines are the game's, by their keys, and so are the recordings, which play by
 * themselves: 0x288700 with slot 1, as the units' pages do. */
enum { DN_VOICES = 0x2c, DN_CANCELLED = 1, DN_POOR = 2, DN_READING = 4000, DN_AHEAD = 2500 };   /* what the player did, for her to say something about; how long the pictures may take */
/* Lines of hers, by their number in the game. 1, 3, 12 and 13 are recorded. */
enum { DL_HELLO = 1, DL_BYE = 3, DL_POOR = 6, DL_RECRUIT = 11, DL_AGREED = 12, DL_TREAT = 13, DL_CHANGED = 14, DL_RECIPES = 36, DL_HERE = 39, DL_WHAT = 53, DL_SOLD_OUT = 60, DL_CARE = 63 };
static struct {
    uint64_t want;                                                                   /* her place was chosen: as soon as the pictures are there */
    unsigned stage, landed, lid, greeted, told, heard, asked, bored, did;
    unsigned line; int goth;                                                         /* what she says next, and the amount in it */
    uint64_t spoke, idle;
    uint32_t dice;                                                                   /* the usual dice, while hers are in use */
    int borrowed;
    RushGift gift[SD_CARDS];
} dn;
int rush_stand_load(void);                                                           /* rush_brew.h: asks for the pictures of the scene. 1: they are there */

static void dn_return_dice(void) { if (dn.borrowed) { rush_dice = dn.dice; dn.borrowed = 0; } }
/* Somebody else closed the scene. */
static void dn_forget(void) { dn_return_dice(); dn.want = 0; }
static unsigned dn_goth(void) { return ((unsigned (*)(void *))COOP_ENGINE(0x31de10))(mm_base + RUSH_PARTY); }
/* Who minds the shop: 1 she herself, 2 somebody else while she is in the army. The game asks the same before it opens it (0x30d1ac). */
static unsigned dn_keeper(void) {
    if (((unsigned (*)(void *))COOP_ENGINE(0x2cdea0))(mm_base + RUSH_PLAY) & 0xff) return 2;
    return ((void *(*)(void *, unsigned))COOP_ENGINE(0x31f7c0))(mm_base + RUSH_PARTY, 13) ? 2 : 1;
}

/* ---- her words ---- */
/* The game's own text by its name; the text's address is its name where there is none. */
static const char *dn_find(const char *key) {
    const char *text = ((const char *(*)(void *, const char *, unsigned))COOP_ENGINE(0x2b95d0))(rv_ptr(mm_base + 0xce4998), key, 0);
    return text && text != key && text[0] ? text : NULL;
}
static const char *dn_shop_key(char key[72], unsigned number, unsigned who) {
    snprintf(key, 72, "DIALOGUE_LC_SYSTEM_DIALOGUE_SHOP%02u%c_TEXT", number, who == 1 ? 'B' : 'C');
    return key;
}
/* The recording of a line, if the player hears voices at all. What is still being said ends for it, also when there is none. */
static void dn_voice(const char *key, unsigned who) {
    static uint32_t seed;                                                            /* the game draws one if a line has several */
    const uint8_t *set = rv_ptr(mm_base + 0xce4e30);
    if (!set || !set[DN_VOICES]) return;
    const uint16_t voice = ((uint16_t (*)(uint32_t *, const char *, unsigned))COOP_ENGINE(0x2bbf60))(&seed, key, who);
    if (voice) ((void (*)(unsigned, unsigned, unsigned, unsigned))COOP_ENGINE(0x288700))(1, voice, 0, 1);
    else if (((unsigned (*)(unsigned))COOP_ENGINE(0x287f50))(1) & 0xff) ((void (*)(unsigned, unsigned))COOP_ENGINE(0x2895b0))(1, 100);
}

/* The same line in plain letters, with the amount in its place. The marks for lip movement, slower letters and the like
 * go, a new line becomes a blank. */
static void dn_plain(wchar_t *out, unsigned room, const char *text, int goth) {
    char line[512];
    unsigned n = 0;
    while (*text && n + 16 < sizeof line) {
        if (memcmp(text, "\xef\xa3\xbf", 3) || !text[3]) { line[n++] = *text++; continue; }
        const uint8_t code = (uint8_t)text[3];
        if (code == 0x80) line[n++] = ' ';
        if (code == 0x84 && goth >= 0) n += (unsigned)(goth < 1000 ? snprintf(line + n, 16, "%d", goth) : snprintf(line + n, 16, "%d,%03d", goth / 1000, goth % 1000));
        for (unsigned skip = code == 0x81 ? 6 : code == 0xaa ? 5 : code == 0x84 ? 8 : 4; skip && *text; --skip) ++text;
    }
    line[n] = 0;
    rl_plain(out, room, line);
}
/* One line after another, the last one counts. */
static void dn_tell(unsigned line, int goth) { dn.line = line; dn.goth = goth; }
static void dn_speak(uint64_t now) {
    char key[72];
    if (!dn.line || now - dn.spoke < 160) return;
    const unsigned who = rush.ui.stand.other ? 2 : 1;
    const char *text = dn_find(dn_shop_key(key, dn.line, who));
    if (text) {
        wchar_t s[128];
        dn_voice(key, who);
        dn_plain(s, 128, text, dn.goth);
        if (dn.line == DL_TREAT) s[0] = 0;                                           /* only heard: the soldier is already on the way, and everything goes dark */
        AcquireSRWLockExclusive(&rush_lock);
        memcpy(rush.ui.stand.say, s, sizeof s);
        rush.ui.stand.said_at = now;
        if (dn.line == DL_BYE) rush_say(s);                                          /* she is still heard when our screen is back: it goes on in the line on top */
        ReleaseSRWLockExclusive(&rush_lock);
    }
    dn.line = 0;
    dn.spoke = now;
}

/* ---- recipe packs ---- */
typedef struct { uint16_t book, part[4]; } DnRecipe;
/* How something is made: the book it needs, and up to four things. */
static DnRecipe dn_recipe(unsigned id) {
    const uint8_t *arm = rg_arm(id), *row = arm ? arm : rg_good(id);
    DnRecipe r = {0};
    if (row && row[2] && row[2] != 0x25) memcpy(&r, row + (arm ? 0x78 : 0x1e), sizeof r);
    return r;
}
static int dn_in(const WaPack *w, unsigned book) { for (unsigned i = 0; i < WA_BOOKS; ++i) if (book && w->book[i] == book) return 1; return 0; }
/* A soldier can put this on, and handles such a weapon. */
static int dn_wears(const uint8_t *ch, unsigned id) {
    const uint8_t *row = rg_arm(id);
    return row && row[2] && (((unsigned (*)(unsigned, unsigned))COOP_ENGINE(0x336050))(id, ch[0x49]) & 0xff) && (!rd_is_weapon(row[2]) || rg_trained(ch, row[2]));
}
static int dn_worn_by_us(unsigned id) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) { const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER; if (soldier[0] && dn_wears(soldier + 0x40, id)) return 1; }
    return 0;
}
/* A pack of this colour that was not sold yet and has a book in it that is new: neither owned nor in the shops by now. */
static int dn_pack_there(const RushRecord *run, unsigned i, unsigned colour) {
    if (wa_pack[i].colour != colour || (pd.stand.packs >> i & 1)) return 0;
    for (unsigned k = 0; k < WA_BOOKS; ++k) { const unsigned b = wa_pack[i].book[k]; if (b && rg_good(b) && !rg_owned(b) && !rg_sold(run, b)) return 1; }
    return 0;
}
static int dn_packs(const RushRecord *run, unsigned colour) { for (unsigned i = 0; i < WA_PACKS; ++i) if (dn_pack_there(run, i, colour)) return 1; return 0; }
/* One of them, and two finished pieces out of its books, one only from the master books behind gold (the user's rule): what the card shows is what is in the bag (the materials were mistaken
 * for a worse prize: the Wand of Lightning starts as a Magus Staff +1). The first one is for somebody in the army, if there is such a piece. */
static int dn_pack(const RushRecord *run, RushGift *g, unsigned colour) {
    unsigned n = 0, pack = 0, mine = 0, any = 0, other = 0, m = 0, a = 0, b = 0;
    for (unsigned i = 0; i < WA_PACKS; ++i) if (dn_pack_there(run, i, colour) && !rush_spin(++n)) pack = i + 1;
    if (!pack) return 0;
    for (unsigned id = 1; id < 2000; ++id) {
        if (!dn_in(wa_pack + pack - 1, dn_recipe(id).book)) continue;
        if (id < 1000 && dn_worn_by_us(id) && !rush_spin(++m)) mine = id;
    }
    for (unsigned id = 1; id < 2000; ++id) {
        if (id == mine || !dn_in(wa_pack + pack - 1, dn_recipe(id).book)) continue;
        if (!rush_spin(++a)) any = id;
    }
    for (unsigned id = 1; !mine && id < 2000; ++id) {
        if (id == any || !dn_in(wa_pack + pack - 1, dn_recipe(id).book)) continue;
        if (!rush_spin(++b)) other = id;
    }
    if (!mine) { mine = any; any = other; }
    if (!mine) return 0;
    if (colour == 2) any = 0;
    *g = (RushGift){RG_BOOKS, 0, {(uint16_t)pack, (uint16_t)mine, (uint16_t)any}, {0}};
    return 1;
}
static void dn_unpack(const RushGift *g) {
    const WaPack *w = wa_pack + g->item[0] - 1;
    pd.stand.packs |= 1u << (g->item[0] - 1);
    for (unsigned i = 0; i < WA_BOOKS; ++i) if (w->book[i] && !rg_owned(w->book[i])) rg_give(w->book[i], 1);
    for (unsigned i = 1; i < 3; ++i) if (g->item[i]) rg_give(g->item[i], 1);
    rush_log("Rush: Deneb: pack %u, with %u and %u.", g->item[0], g->item[1], g->item[2]);
}

/* ---- what lies under the cards ---- */
/* A famous piece that no shop has, for somebody in the army, and not one that is there already. */
static int dn_famous(RushGift *g) {
    uint8_t order[RUSH_PLACES];
    const unsigned army = rg_shuffle(order);
    for (unsigned u = 0; u < army; ++u) {
        const uint8_t *ch = mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40;
        unsigned n = 0;
        for (unsigned i = 0; i < WA_VAULT; ++i)
            if (!rg_owned(wa_vault[i]) && dn_wears(ch, wa_vault[i]) && !rush_spin(++n)) *g = (RushGift){RG_GEAR, 3, {wa_vault[i]}, {1, (uint8_t)(order[u] + 1)}};
        if (n) return 1;
    }
    return 0;
}
/* The next level of the shops belongs to one colour alone. */
static unsigned dn_shade(unsigned level) { return level <= 4 ? 0 : level <= 8 ? 1 : 2; }
/* Soldiers, shop levels and packs come twice as often as gear and spells, and three times as often again where the player is
 * behind. What nobody has a use for does not come. 0: this colour has nothing. */
static int dn_draw(const RushRecord *run, unsigned colour, RushGift *g) {
    enum { BEHIND = 3, LUCK = 10 };
    unsigned often[RG_KINDS] = {0}, army = 0, packs = 0;
    const unsigned next = rush_stock(run) + 1, tier = colour + 1;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) army += mm_base[RUSH_ARMY + i * RUSH_SOLDIER] != 0;
    for (unsigned i = 0; i < WA_PACKS; ++i) packs += pd.stand.packs >> i & 1;
    if (army < RUSH_UNITS && !run->due && !run->show && rush_tier_left(colour + 2)) often[RG_UNIT] = army < rush_places(run->won) ? 2 * BEHIND : 2;
    if (next <= RUSH_SHELVES && dn_shade(next) == colour) often[RG_SHOP] = run->shelves < run->won / 8 ? 2 * BEHIND : 2;
    if (dn_packs(run, colour)) often[RG_BOOKS] = packs < run->won / 6u ? 2 * BEHIND : 2;
    often[RG_GEAR] = often[RG_SPELL] = 1;
    for (;;) {
        unsigned sum = 0, kind = 0;
        for (unsigned i = 0; i < RG_KINDS; ++i) sum += often[i];
        memset(g, 0, sizeof *g);
        if (!sum) return 0;
        unsigned at = rush_spin(sum);
        while (at >= often[kind]) at -= often[kind++];
        often[kind] = 0;
        const int luck = !rush_spin(LUCK);
        if (kind == RG_UNIT) { *g = (RushGift){RG_UNIT, (uint8_t)(colour + 2), {0}, {0}}; return 1; }
        if (kind == RG_SHOP && rg_shelf(g, next)) return 1;
        if (kind == RG_BOOKS && dn_pack(run, g, colour)) return 1;
        if (kind == RG_GEAR && (colour == 2 ? dn_famous(g) : (luck && rg_gear(g, tier + 1)) || rg_gear(g, tier))) return 1;
        if (kind == RG_SPELL && ((luck && tier < WA_TIERS && rg_spell(run, g, tier + 1)) || rg_spell(run, g, tier))) return 1;
    }
}
/* The dice of this run and this victory: after a reload the same cards lie there. */
static void dn_borrow_dice(const RushRecord *run, unsigned salt) {
    dn_return_dice();
    dn.dice = rush_dice;
    dn.borrowed = 1;
    rush_dice = (run->seed ^ 0xdeeb1e55u) + (run->won * 256u + salt + 1u) * 2654435761u;
    if (!rush_dice) rush_dice = 1;
    for (unsigned i = 0; i < 8; ++i) rush_spin(0);
}
static void dn_show(const RushGift *g, unsigned colour, RushOffer *o) {
    if (g->kind == RG_BOOKS) {
        const WaPack *w = wa_pack + g->item[0] - 1;
        memset(o, 0, sizeof *o);
        o->kind = RG_BOOKS;
        for (unsigned i = 0; i < WA_BOOKS; ++i) o->count[0] += w->book[i] != 0;
        o->thing[o->things++] = rg_thing(w->book[0]);
        for (unsigned i = 1; i < 3; ++i) if (g->item[i]) o->thing[o->things++] = rg_thing(g->item[i]);
        wcsncpy(o->help, w->name, 255);
    } else rg_show(g, o);
    o->shine = (uint8_t)(colour + 1);
}

/* ---- keys, pad and mouse. Under rush_lock ---- */
static int dn_mine(void) { return rush.ui.stand.open && !rush.ui.choice && !rush.ui.reel; }
static void dn_move(unsigned to) {
    RushStand *s = &rush.ui.stand;
    if (s->sold || s->out || to == s->over || !sd_there(s, (int)to)) return;
    s->from = s->over;
    s->over = to;
    s->hop_at = rush_ms();
    s->asked = 0;
}
/* Twice to buy, so that nobody does by pressing on. */
static void dn_press(void) {
    RushStand *s = &rush.ui.stand;
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - s->at);
    if (s->sold || s->out) return;
    if (s->none) { if (t >= SD_RISE) s->out = now; return; }
    if (t < SD_READY) { if (t >= SD_RISE) s->at = now - SD_READY; return; }                   /* it hurries on */
    if (t < SD_READY + SD_GUARD || !sd_there(s, (int)s->over)) return;
    if (s->poor >> s->over & 1) { s->asked = 0; dn.did |= DN_POOR; }
    else if (s->asked != s->over + 1) { s->asked = s->over + 1; s->asked_at = now; }
    else if (now - s->asked_at >= SD_GUARD) { s->sold = s->asked; s->sold_at = now; s->asked = 0; }
}
static void dn_leave(void) {
    RushStand *s = &rush.ui.stand;
    if (s->sold || s->out) return;
    if (s->asked) { s->asked = 0; dn.did |= DN_CANCELLED; }
    else if ((int64_t)(rush_ms() - s->at) >= SD_RISE) s->out = rush_ms();
}
static void dn_key(unsigned key, int repeated) {
    RushStand *s = &rush.ui.stand;
    rush.ui.mouse = 0;
    if (key == VK_LEFT || key == VK_RIGHT) { if ((int64_t)(rush_ms() - s->at) >= SD_READY) dn_move(sd_step(s, key == VK_LEFT ? -1 : 1)); }
    else if (repeated) return;
    else if (key == VK_RETURN) dn_press();
    else if (key == VK_ESCAPE) dn_leave();
}
static void dn_hover(void) {
    const RushStand *s = &rush.ui.stand;
    const int at = sd_hit(s, rush.mx, rush.my);
    if (at >= 0 && (int64_t)(rush_ms() - s->at) >= SD_READY) dn_move((unsigned)at);
}
static void dn_click(unsigned message) {
    RushStand *s = &rush.ui.stand;
    const int64_t t = (int64_t)(rush_ms() - s->at);
    rush.ui.mouse = 1;
    dn_hover();
    if (message == WM_RBUTTONDOWN) dn_leave();
    else if (sd_leaves(s, t) && px_hit(0, rush.mx, rush.my)) { s->asked = 0; s->out = rush_ms(); }
    else if (s->none || t < SD_READY || sd_hit(s, rush.mx, rush.my) == (int)s->over) dn_press();
    else if (s->asked) dn_leave();                                                   /* beside the cards */
}

/* ---- the steps ---- */
/* Was something bought since the last victory? */
static int dn_sold_out(const RushRecord *run) { return pd.stand.bought_at == run->won + 1u; }
static void dn_open(RushRecord *run) {
    RushOffer offer[SD_CARDS] = {0};
    RushStand *to = &rush.ui.stand;
    const unsigned goth = dn_goth(), who = dn_keeper();
    const int sold = dn_sold_out(run);
    unsigned there = 0, poor = 0;
    dn_return_dice();
    memset(&dn, 0, sizeof dn);
    if (!sold) {
        dn_borrow_dice(run, 0);
        for (unsigned k = 0; k < SD_CARDS; ++k) {
            if (dn_draw(run, k, dn.gift + k)) { there |= 1u << k; dn_show(dn.gift + k, k, offer + k); }
            if (goth < sd_price[k]) poor |= 1u << k;
            rush_log("Rush: Deneb, card %u: kind %u, tier %u, %u %u %u.", k + 1, dn.gift[k].kind, dn.gift[k].tier, dn.gift[k].item[0], dn.gift[k].item[1], dn.gift[k].item[2]);
        }
        rush_line_up_shades(dn.gift, SD_CARDS);
        dn_return_dice();
    }
    const char *word = dn_find("COMMAND_LC_COMMAND_NAME_ITMCAT06_NAME");
    AcquireSRWLockExclusive(&rush_lock);
    memset(to, 0, sizeof *to);
    if (word) rl_plain(to->recipes, 24, word); else wcscpy(to->recipes, L"Recipes");
    memcpy(rush.ui.offer, offer, sizeof offer);
    memcpy(rush.ui.shade, rush.shade, sizeof rush.shade);
    to->open = rush.ui.offers = ++rush.choices;
    to->at = rush_ms();
    to->there = (uint8_t)there;
    to->poor = (uint8_t)poor;
    to->none = !there;
    to->other = who != 1;
    to->goth = to->left = goth;
    /* She sits down on the dearest card that can be paid. */
    to->over = 1;
    for (unsigned k = 0; k < SD_CARDS; ++k) if ((there >> k & 1) && (!(poor >> k & 1) || !(there >> to->over & 1))) to->over = k;
    to->from = to->over;
    rush.ui.stall = 1;
    rush.ui.choice = rush.ui.reel = rush.ui.taken = 0;
    rush.act = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    dn.idle = rush_ms();
    dn.heard = rush.ui.stand.over;
    rush_log(there ? "Rush: Deneb's Emporium." : "Rush: Deneb's Emporium, nothing left.");
}
static void dn_buy(RushRecord *run, unsigned k) {
    const RushGift *g = dn.gift + k;
    dn_borrow_dice(run, 1 + k);                                                      /* kept until the scene is over: whoever comes is drawn with them */
    rg_money(-(int)sd_price[k]);
    if (run->bought < 255) ++run->bought;
    pd.stand.bought_at = (uint16_t)(run->won + 1u);
    if (g->kind == RG_BOOKS) dn_unpack(g); else rg_hand_over(run, g);
    if (g->kind == RG_UNIT) rush_line_up_shades(g, 1);
    const unsigned left = dn_goth();
    rush_log("Rush: Deneb sold card %u, her number %u: kind %u, tier %u, %u.", k + 1, run->bought, g->kind, g->tier, g->item[0]);
    AcquireSRWLockExclusive(&rush_lock);
    if (g->kind == RG_UNIT) memcpy(rush.ui.shade, rush.shade, sizeof rush.shade);
    rush.ui.stand.left = left;
    rush.ui.choice = rush.ui.offers;
    rush.ui.choice_at = rush.ui.stand.sold_at;
    rush.ui.over = k;
    rush.ui.taken = 0;
    ReleaseSRWLockExclusive(&rush_lock);
}
/* It is paid for: the coins, the pot, the card, and the roll if it was somebody. */
static void dn_step_sold(RushRecord *run, const RushStand *s, uint64_t now) {
    const unsigned k = s->sold - 1;
    const RushGift *g = dn.gift + k;
    const int64_t since = (int64_t)(now - s->sold_at);
    if (dn.stage < 1) { dn.stage = 1; dn_buy(run, k); rush_sound(2); }
    rush_counter(since >= SP_COINS && since < SP_PAID);
    if (dn.stage < 2 && since >= SP_PAID) { dn.stage = 2; rush_sound(9); }
    if (dn.stage < 3 && since >= CS_TURN - 420) { dn.stage = 3; rush_sound(0x3c); }
    if (dn.stage < 4 && since >= CS_TURN + CH_TURN / 2) {
        dn.stage = 4;
        rush_sound(k ? RS_BEAT : 9);
        dn_tell(g->kind == RG_UNIT ? DL_RECRUIT : g->kind == RG_BOOKS ? DL_RECIPES : g->kind == RG_SHOP ? DL_HERE : DL_CARE, -1);
    }
    if (rush.ui.choice) {
        if (!rush.ui.taken) return;
        if (dn.stage < 5) { dn.stage = 5; rush_sound(2); }
        if (g->kind == RG_UNIT ? rush_step_turn() : (int64_t)(now - rush.ui.taken_at) < ch_end(&rush.ui, rush.ui.offer + k)) return;
    } else if (rush.ui.reel) {
        rush_step_reel();
        if (!rush.ui.reel_out) return;
        dn_tell(DL_TREAT, -1);                                                       /* the soldier runs down to the row, and she goes */
    }
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.choice = 0;
    rush.ui.stand.out = rush.ui.reel ? rush.ui.reel_out : rush_ms();
    ReleaseSRWLockExclusive(&rush_lock);
}
/* Our screen appears behind her: it shows what is true now. */
static void dn_go(int reel) {
    rush_counter(0);
    if (!reel) dn_tell(DL_BYE, -1);
    AcquireSRWLockExclusive(&rush_lock);
    rush.ui.goth = re_u32(mm_base + RUSH_GOTH);
    ++rush.ui.version;
    ReleaseSRWLockExclusive(&rush_lock);
}
/* 1 while our scene is there. */
static int dn_step_stand(RushRecord *run) {
    AcquireSRWLockExclusive(&rush_lock);
    const RushStand s = rush.ui.stand;
    const unsigned did = dn.did;
    dn.did = 0;
    ReleaseSRWLockExclusive(&rush_lock);
    const uint64_t now = rush_ms();
    const int64_t t = (int64_t)(now - s.at);
    if (s.out) {
        if (dn.stage < 9) { if (!s.sold) rush_sound(3); dn_go(rush.ui.reel != 0); dn.stage = 9; }
        if (rush.ui.reel) rush_step_reel();
        dn_speak(now);
        if (now - s.out < (unsigned)sd_close(&s)) return 1;
        AcquireSRWLockExclusive(&rush_lock);
        rush.ui.stall = rush.ui.stand.open = 0;
        ReleaseSRWLockExclusive(&rush_lock);
        dn_return_dice();
        rush.shaded = 0;
        rush.heard = rush.ui.focus;
        return 1;
    }
    if (s.sold) { dn_step_sold(run, &s, now); dn_speak(now); return 1; }
    const unsigned landed = sd_landed(&s, t);
    if (!dn.greeted && t >= SD_HELLO) { dn.greeted = 1; dn_tell(DL_HELLO, -1); }
    if (s.none) { if (!dn.told && t >= SD_NOTHING) { dn.told = 1; dn_tell(DL_SOLD_OUT, -1); } dn_speak(now); return 1; }
    if (!dn.lid && t >= SD_LID) { dn.lid = 1; rush_sound(2); }
    if (landed > dn.landed) rush_sound(landed == sd_landed(&s, 99999) ? RS_BEAT : 1);
    else if (s.over != dn.heard) rush_sound(1);
    if (s.asked && s.asked != dn.asked) { rush_sound(2); dn_tell(DL_AGREED, sd_price[s.asked - 1]); }
    if (did & DN_CANCELLED) { rush_sound(3); dn_tell(DL_CHANGED, -1); }
    if (did & DN_POOR) { rush_sound(3); dn_tell(DL_POOR, -1); }
    if (did || s.over != dn.heard || s.asked != dn.asked || dn.line) dn.idle = now;
    else if (!dn.bored && now - dn.idle > 24000) { dn.bored = 1; dn_tell(DL_WHAT, -1); }
    dn.landed = landed; dn.heard = s.over; dn.asked = s.asked;
    dn_speak(now);
    return 1;
}
/* Her place on our screen was chosen. */
static void dn_visit(void) { dn.want = rush_ms(); }
/* Every step of the main screen in a run. 1: she has it to herself. */
static int dn_step(RushRecord *run) {
    const uint64_t now = rush_ms();
    if (rush.ui.stand.open) return dn_step_stand(run);
    dn_return_dice();
    if (!dn.want) {
        /* her pictures, once the player looks at her place or has been here for a while */
        if (rush.ui.focus == RU_PLACE + 1 || (!rush.ui.choice && !rush.ui.reel && GetTickCount64() - rush.opened > DN_AHEAD)) rush_stand_load();
        return 0;
    }
    if (!rush_stand_load() && now - dn.want < DN_READING) return 1;
    dn.want = 0;
    dn_open(run);
    return 1;
}
