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
/* The book for each thing, read once: a card looks through all of them several times over. */
static const uint16_t *dn_books(void) {
    static uint16_t book[2000];
    static const uint8_t *arms, *goods;
    const uint8_t *arm = rg_arm(1), *good = rg_good(1001);
    if (arm != arms || good != goods) {
        for (unsigned id = 1; id < 2000; ++id) book[id] = dn_recipe(id).book;
        arms = arm; goods = good;
    }
    return book;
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
/* Whom a weapon is for (the user, 28 December 2026: "it doesnt feel random", "i just kept getting good 2 hand weapon one after the next"; every
 * weapon was one somebody in the army is trained in, for a lone knight always the same kind). 0: for somebody who is trained in it. 1: somebody's
 * class can hold it. 2: any, for whoever comes later. Each one time in three. */
enum { DN_TRAINED, DN_HOLDS, DN_ANY, DN_WAYS };
static int dn_suits(unsigned id, unsigned way) {
    if (way == DN_ANY) return 1;
    if (way == DN_TRAINED) return dn_worn_by_us(id);
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER;
        if (soldier[0] && (((unsigned (*)(unsigned, unsigned))COOP_ENGINE(0x336050))(id, soldier[0x40 + 0x49]) & 0xff)) return 1;
    }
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
 * for a worse prize: the Wand of Lightning starts as a Magus Staff +1). The first one by dn_suits, the second one is any. */
static int dn_pack(const RushRecord *run, RushGift *g, unsigned colour) {
    const uint16_t *const book_of = dn_books();
    unsigned n = 0, pack = 0, mine = 0, any = 0, other = 0, m = 0, a = 0, b = 0;
    for (unsigned i = 0; i < WA_PACKS; ++i) if (dn_pack_there(run, i, colour) && !rush_spin(++n)) pack = i + 1;
    if (!pack) return 0;
    for (unsigned way = rush_spin(DN_WAYS); way < DN_WAYS && !mine; ++way) for (unsigned id = 1; id < (way == DN_ANY ? 2000u : 1000u); ++id) {
        if (dn_in(wa_pack + pack - 1, book_of[id]) && dn_suits(id, way) && !rush_spin(++m)) mine = id;
    }
    for (unsigned id = 1; id < 2000; ++id) {
        if (id == mine || !dn_in(wa_pack + pack - 1, book_of[id])) continue;
        if (!rush_spin(++a)) any = id;
    }
    for (unsigned id = 1; !mine && id < 2000; ++id) {
        if (id == any || !dn_in(wa_pack + pack - 1, book_of[id])) continue;
        if (!rush_spin(++b)) other = id;
    }
    if (!mine) { mine = any; any = other; }
    if (!mine) return 0;
    if (colour == 2) any = 0;
    *g = (RushGift){RG_BOOKS, 0, {(uint16_t)pack, (uint16_t)mine, (uint16_t)any}, {0}};
    return 1;
}
/* Every pack of this colour has gone: a bundle of finished pieces out of one of them, three, or two from the master books behind gold (user, 27 December 2026). The
 * first one is for somebody in the army where there is such a piece, the others by dn_suits. */
static int dn_bundle(RushGift *g, unsigned colour) {
    const uint16_t *const book_of = dn_books();
    const unsigned want = colour == 2 ? 2 : 3;
    uint8_t made[WA_PACKS] = {0};
    unsigned n = 0, pack = 0;
    for (unsigned id = 1; id < 2000; ++id) {
        const unsigned book = book_of[id];
        for (unsigned i = 0; book && i < WA_PACKS; ++i) if (made[i] < want && dn_in(wa_pack + i, book)) ++made[i];
    }
    for (unsigned i = 0; i < WA_PACKS; ++i) if (wa_pack[i].colour == colour && made[i] == want && !rush_spin(++n)) pack = i + 1;
    if (!pack) return 0;
    *g = (RushGift){RG_BOOKS, 0, {(uint16_t)pack}, {1}};
    for (unsigned k = 1; k <= want; ++k) for (unsigned way = k > 1 ? rush_spin(DN_WAYS) : DN_TRAINED; way < DN_WAYS && !g->item[k]; ++way) {
        unsigned m = 0, one = 0;
        for (unsigned id = 1; id < (way == DN_ANY ? 2000u : 1000u); ++id) {
            if (id == g->item[1] || id == g->item[2] || !dn_in(wa_pack + pack - 1, book_of[id])) continue;
            if (dn_suits(id, way) && !rush_spin(++m)) one = id;
        }
        g->item[k] = (uint16_t)one;
    }
    return g->item[want] != 0;
}
static void dn_unpack(const RushGift *g) {
    const WaPack *w = wa_pack + g->item[0] - 1;
    if (!g->count[0]) {
        pd.stand.packs |= 1u << (g->item[0] - 1);
        for (unsigned i = 0; i < WA_BOOKS; ++i) if (w->book[i] && !rg_owned(w->book[i])) rg_give(w->book[i], 1);
    }
    for (unsigned i = 1; i < 4; ++i) if (g->item[i]) rg_give(g->item[i], 1);
    rush_log("Rush: Deneb: %s %u, with %u, %u and %u.", g->count[0] ? "bundle" : "pack", g->item[0], g->item[1], g->item[2], g->item[3]);
}

/* ---- what lies under the cards ---- */
/* Green: full sets. What one soldier puts on by themselves at this level, a +1 where there is one the class can wear: weapon and shield, head, body,
 * arms, legs. No accessories, and nothing at all for the large ones. At a level at which the class has nothing for its weapon skill yet
 * it is the weapon of the level before. Returns how many pieces, the weapon first. */
static unsigned dn_set(const uint8_t *ch, unsigned level, uint16_t set[RG_SLOTS]) {
    static _Alignas(16) uint8_t copy[RG_CORE];
    unsigned n = 0, armed = 0;
    uint16_t cloth[RG_SLOTS];
    unsigned cloths = 0;
    for (unsigned at = level; at && !armed; --at) {
        memcpy(copy, ch, RG_CORE);
        memset(copy + 0x54, 0, 14);
        copy[0x4a] = (uint8_t)at;
        copy[0x115] = 0;
        ((void (*)(void *, const void *))COOP_ENGINE(0x4444d0))(copy, NULL);
        for (unsigned slot = 0; slot < 2; ++slot) { const uint8_t *row = rg_arm(re_u16(copy + 0x54 + 2 * slot)); armed |= row && rd_is_weapon(row[2]) && rg_trained(ch, row[2]); }
        for (unsigned slot = 0; slot < RG_SLOTS; ++slot) {
            const unsigned id = re_u16(copy + 0x54 + 2 * slot), plus = rg_better(id);
            const uint8_t *row = rg_arm(id);
            if (!row || !row[2] || row[2] >= 29 || (slot < 2 ? !armed || (rd_is_weapon(row[2]) && !rg_trained(ch, row[2])) : at != level)) continue;
            const uint16_t best = (uint16_t)(plus && (((unsigned (*)(unsigned, unsigned))COOP_ENGINE(0x336050))(plus, ch[0x49]) & 0xff) ? plus : id);
            if (slot > 1) cloth[cloths++] = best;
            else if (n && !rd_is_weapon(rg_arm(set[0])[2])) { set[n++] = set[0]; set[0] = best; }
            else set[n++] = best;
        }
        if (at == level && !cloths && !armed) return 0;                              /* a beast: the levels below give it nothing either */
    }
    for (unsigned i = 0; i < cloths && n < RG_SLOTS; ++i) set[n++] = cloth[i];
    return armed ? n : 0;
}
/* The level of the best gear in the shops at this stock. */
static unsigned dn_gear_level(unsigned stock) {
    unsigned best = 0;
    for (unsigned i = 0; i < rush_data.n_shelf; ++i) {
        const uint8_t *row = rush_data.shelf[i][1] <= stock ? rg_arm(rush_data.shelf[i][0]) : NULL;
        if (row && row[2] && row[2] < 29) best = max(best, (unsigned)row[0x60]);
    }
    return best;
}
/* The level of a piece; a +1 has the level of its plain form, so that nobody is behind for want of a +1 alone. */
static unsigned dn_level(unsigned id) { const uint8_t *row = rg_arm(id > 1 && rg_better(id - 1) == id ? id - 1 : id); return row ? row[0x60] : 0; }
/* How far behind these pieces somebody is: levels, for every piece that is above what they wear in its kind of place and does not lie in the bag. */
static unsigned dn_behind(const uint8_t *ch, const uint16_t *set, unsigned n, unsigned *pieces) {
    unsigned sum = 0;
    *pieces = 0;
    for (unsigned i = 0; i < n; ++i) {
        const uint8_t *row = rg_arm(set[i]);
        const unsigned level = dn_level(set[i]);
        unsigned has = 0;
        for (unsigned k = 0; k < 7; ++k) {
            const unsigned id = re_u16(ch + 0x54 + 2 * k);
            const uint8_t *worn = rg_arm(id);
            if (worn && (worn[2] == row[2] || (rd_is_weapon(worn[2]) && rd_is_weapon(row[2])))) has = max(has, dn_level(id) + 1u);
        }
        if (level < has || rg_owned(set[i]) > rg_in_use(set[i])) continue;
        sum += level + 1u - has;
        ++*pieces;
    }
    return sum;
}
/* One full set (the user, 28 December 2026), for whoever is furthest behind the shops, or the next level where nobody is. It is never worth less than
 * the price of the card: early on, when the shops have nothing as dear, it is gear of the levels after that. With luck one step up. */
static int dn_sets(const RushRecord *run, RushGift *g, int luck) {
    enum { WORTH = 10000 };
    uint8_t order[RUSH_PLACES];
    uint16_t set[RG_SLOTS];
    const unsigned army = rg_shuffle(order);
    for (unsigned stock = rush_stock(run), was = 0; stock <= RUSH_SHELVES; ++stock) {
        const unsigned level = dn_gear_level(stock);
        unsigned most = 0, who = 0, pieces;
        if (level <= was) continue;
        was = level;
        for (unsigned u = 0; u < army; ++u) {
            const uint8_t *ch = mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40;
            const unsigned sum = dn_behind(ch, set, dn_set(ch, level, set), &pieces);
            if (pieces > 1 && sum > most) { most = sum; who = order[u] + 1u; }
        }
        if (!who) continue;
        for (unsigned more = stock, had = 0, up = luck != 0; more <= RUSH_SHELVES; ++more) {
            const unsigned at = dn_gear_level(more);
            unsigned worth = 0;
            if (at <= had) continue;
            had = at;
            for (unsigned i = dn_set(mm_base + RUSH_ARMY + (who - 1) * RUSH_SOLDIER + 0x40, at, set); i--;) worth += re_u16(rg_arm(set[i]) + 0x64);
            if (worth < WORTH) continue;
            if (up) { up = 0; continue; }
            *g = (RushGift){RG_SETS, luck ? 2 : 1, {set[0]}, {(uint8_t)who, 0, 0, (uint8_t)at}};
            return 1;
        }
        return 0;
    }
    return 0;
}
/* Such a set as it was drawn: nothing changes in the army while she waits. */
static unsigned dn_set_of(const RushGift *g, uint16_t set[RG_SLOTS]) { return dn_set(mm_base + RUSH_ARMY + (g->count[0] - 1u) * RUSH_SOLDIER + 0x40, g->count[3], set); }
/* A weapon out of one of her lists, not one that is there already and not of the kind of `but`. First the kind, each as often as the next, then
 * the piece. A trained soldier who has a weapon of hers needs no other of that kind. who: somebody trained in it, 0 if there is nobody. */
static unsigned dn_weapon(unsigned list, uint8_t *who, unsigned but) {
    unsigned hers[32] = {0};
    for (unsigned l = WA_GOLD_ARMS; l <= WA_GENERALS; ++l) for (unsigned i = 0; i < wa_gear[l].n; ++i) {
        const uint8_t *row = rg_arm(wa_gear[l].item[i]);
        if (row) hers[row[2] & 31] += rg_owned(wa_gear[l].item[i]);
    }
    const uint8_t *beside = but ? rg_arm(but) : NULL;
    for (unsigned way = rush_spin(DN_WAYS); way < DN_WAYS; ++way) {
        unsigned of[32] = {0}, one[32], kinds = 0, kind = 0;
        for (unsigned i = 0; i < wa_gear[list].n; ++i) {
            const unsigned id = wa_gear[list].item[i];
            const uint8_t *row = rg_arm(id);
            if (!row || rg_owned(id) || (beside && beside[2] == row[2]) || !dn_suits(id, way)) continue;
            const unsigned k = row[2] & 31;
            if (way == DN_TRAINED) {
                unsigned hands = 0;
                for (unsigned u = 0; u < RUSH_PLACES; ++u) { const uint8_t *soldier = mm_base + RUSH_ARMY + u * RUSH_SOLDIER; hands += soldier[0] && dn_wears(soldier + 0x40, id); }
                if (hands <= hers[k]) continue;
            }
            if (!rush_spin(++of[k])) one[k] = id;
        }
        for (unsigned k = 0; k < 32; ++k) if (of[k] && !rush_spin(++kinds)) kind = k;
        if (!kinds) continue;
        uint8_t order[RUSH_PLACES];
        const unsigned army = rg_shuffle(order);
        *who = 0;
        for (unsigned u = 0; u < army && !*who; ++u) if (dn_wears(mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40, one[kind])) *who = (uint8_t)(order[u] + 1);
        return one[kind];
    }
    return 0;
}
/* A piece out of one of her lists for somebody in the army, and not one that is there already nor `but`; 0: there is none. First the kind of piece, each as
 * often as the next, then the piece: otherwise it would be one more shield, or a robe for one more element. */
static unsigned dn_pick(unsigned list, uint8_t *who, unsigned but) {
    if (list == WA_GOLD_ARMS || list == WA_BLUE_ARMS || list == WA_GENERALS) return dn_weapon(list, who, but);
    uint8_t order[RUSH_PLACES];
    const unsigned army = rg_shuffle(order);
    for (unsigned u = 0; u < army; ++u) {
        const uint8_t *ch = mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40;
        unsigned of[32] = {0}, one[32], kinds = 0, kind = 0;
        for (unsigned i = 0; i < wa_gear[list].n; ++i) {
            const unsigned id = wa_gear[list].item[i];
            if (id == but || rg_owned(id) || !dn_wears(ch, id)) continue;
            const unsigned k = rg_arm(id)[2] & 31;
            if (!rush_spin(++of[k])) one[k] = id;
        }
        for (unsigned k = 0; k < 32; ++k) if (of[k] && !rush_spin(++kinds)) kind = k;
        if (kinds) { *who = (uint8_t)(order[u] + 1); return one[kind]; }
    }
    return 0;
}
/* Is this earring for a kind of weapon somebody in the army uses? */
static int dn_uses(unsigned id) {
    for (unsigned i = 0; i < RUSH_PLACES; ++i) {
        const uint8_t *soldier = mm_base + RUSH_ARMY + i * RUSH_SOLDIER;
        for (unsigned k = 0; soldier[0] && k < 4; ++k) if (re_u16(soldier + 0x40 + 0xc0 + 6 * k) == rg_arm(id)[0x4c]) return 1;
    }
    return 0;
}
/* Any accessory of this list that is neither owned nor among these; earrings for the army's own weapons first. Everybody can wear every one. */
static unsigned dn_charm(unsigned list, const uint16_t *have, unsigned n) {
    for (unsigned ours = list == WA_EARRINGS ? 2 : 1; ours--;) {
        unsigned many = 0, one = 0;
        for (unsigned i = 0; i < wa_gear[list].n; ++i) {
            const unsigned id = wa_gear[list].item[i];
            int there = rg_owned(id) != 0 || (ours && !dn_uses(id));
            for (unsigned k = 0; k < n; ++k) there |= have[k] == id;
            if (!there && !rush_spin(++many)) one = id;
        }
        if (one) return one;
    }
    return 0;
}
static unsigned dn_plain_charm(const uint16_t *have, unsigned n) {
    const unsigned first = rush_spin(2) ? WA_RINGS : WA_CHOKERS, id = dn_charm(first, have, n);
    return id ? id : dn_charm(first == WA_RINGS ? WA_CHOKERS : WA_RINGS, have, n);
}
/* Two accessories, written from piece[0] on; 0: there are none. Rings and chokers; one ring that lets its wearer float, fly or teleport and one of
 * those; or two earrings, each of which makes one kind of weapon stronger. */
enum { DN_PLAIN, DN_GREAT, DN_EARRINGS };
static int dn_two_charms(uint16_t piece[2], unsigned what) {
    piece[0] = (uint16_t)(what == DN_PLAIN ? dn_plain_charm(NULL, 0) : dn_charm(what == DN_GREAT ? WA_WINGS : WA_EARRINGS, NULL, 0));
    piece[1] = (uint16_t)(what == DN_EARRINGS ? dn_charm(WA_EARRINGS, piece, 1) : dn_plain_charm(piece, 1));
    if (piece[0] && piece[1]) return 1;
    piece[0] = piece[1] = 0;
    return 0;
}
/* The loose pieces of a card. */
static unsigned dn_pieces(const RushGift *g, uint16_t piece[4]) {
    unsigned n = 0;
    for (unsigned i = 0; i < 4; ++i) if (g->item[i]) piece[n++] = g->item[i];
    return n;
}
/* Blue: a weapon from just below the legendaries, and with it, each for itself, a piece of armor, one time in four another weapon, or, rarely, two
 * accessories, one of which lets its wearer float, fly or teleport. With luck a weapon or the armor is a legendary. */
static int dn_pair(RushGift *g, int luck) {
    uint16_t two[2] = {0};
    const unsigned what = rush_spin(20), charms = what < 2 && dn_two_charms(two, DN_GREAT), arms = what >= 2 && what < 7, great = !luck ? 2 : charms ? 0 : rush_spin(2);
    *g = (RushGift){RG_PAIR, luck ? 3 : 2, {0}, {0}};
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned cloth = i && !arms, but = g->item[0];
        if (i && charms) {
            g->item[1] = two[0];
            g->item[2] = two[1];
            return 1;
        }
        if (i == great) g->item[i] = (uint16_t)dn_pick(cloth ? WA_GOLD_CLOTHES : WA_GOLD_ARMS, g->count + i, but);
        if (!g->item[i]) g->item[i] = (uint16_t)dn_pick(cloth ? WA_BLUE_CLOTHES : WA_BLUE_ARMS, g->count + i, but);
        if (!g->item[i] && i) g->item[i] = (uint16_t)dn_pick(cloth ? WA_BLUE_ARMS : WA_BLUE_CLOTHES, g->count + i, but);
        if (!g->item[i]) return 0;
    }
    return 1;
}
/* Gold: a legendary, three times out of four a weapon. One time in five it is the best of the accessories instead: the Crest of Fire (one of three,
 * as long as nobody has it) or two earrings. With luck the arms of one of the Twelve Heavenly Generals. */
static int dn_famous(RushGift *g, int luck) {
    const unsigned first = rush_spin(4) ? WA_GOLD_ARMS : WA_GOLD_CLOTHES;
    *g = (RushGift){RG_GEAR, 3, {0}, {1}};
    if (luck) g->item[0] = (uint16_t)dn_pick(WA_GENERALS, g->count + 1, 0);
    else if (!rush_spin(5)) {
        if (!rush_spin(3)) g->item[0] = (uint16_t)dn_pick(WA_CREST, g->count + 1, 0);
        if (!g->item[0]) {
            RushGift two = {RG_PAIR, 3, {0}, {0}};
            if (dn_two_charms(two.item, DN_EARRINGS)) { *g = two; return 1; }
        }
    }
    if (!g->item[0]) g->item[0] = (uint16_t)dn_pick(first, g->count + 1, 0);
    if (!g->item[0]) g->item[0] = (uint16_t)dn_pick(first == WA_GOLD_ARMS ? WA_GOLD_CLOTHES : WA_GOLD_ARMS, g->count + 1, 0);
    return g->item[0] != 0;
}
/* What a spell is: the school (one of the eight elements, draconic, necromancy, ninjutsu, dances, songs) and its family, which is the same for
 * Deadshot III and Vulcan Lance III. */
static unsigned dn_school(unsigned id, unsigned *family) {
    const EsTable fx = es_table(0xd68348, 0x92);
    const uint8_t *book = rg_good(id), *e = book && fx.rows && re_u16(book + 4) < fx.count ? fx.rows + re_u16(book + 4) * fx.stride : NULL;
    *family = e ? re_u16(e + 0x90) : 0;
    return e ? e[2] : 0;
}
/* The spells of a colour: good ones; strong ones and the lower end of the great ones; the greatest. */
static unsigned dn_scrolls_of(unsigned colour, uint16_t pool[128]) {
    unsigned n = 0;
    for (unsigned i = 0; i < wa_spell[colour + 1].n; ++i) {
        int fine = 0;
        for (unsigned k = 0; colour == 2 && k < sizeof wa_fine / sizeof *wa_fine; ++k) fine |= wa_fine[k] == wa_spell[3].item[i];
        if (!fine && n < 128) pool[n++] = wa_spell[colour + 1].item[i];
    }
    for (unsigned k = 0; colour == 1 && k < sizeof wa_fine / sizeof *wa_fine; ++k) if (n < 128) pool[n++] = wa_fine[k];
    return n;
}
/* One of them that nobody has, no shop sells and that is of another school and another family than those already on the card. now: for somebody in
 * the army; otherwise one that none of them can cast, for whoever joins later. who: army place + 1; level: at which that class learns it. */
static unsigned dn_scroll(const RushRecord *run, const RushGift *g, unsigned colour, int now, uint8_t *who, uint8_t *level) {
    const EsTable jobs = es_table(0xd68338, 0x52), fx = es_table(0xd68348, 0x92), sets = es_table(0xd68350, 1);
    uint16_t pool[128];
    uint8_t order[RUSH_PLACES];
    const unsigned army = rg_shuffle(order), n = dn_scrolls_of(colour, pool);
    if (!jobs.rows || !fx.rows || !sets.rows) return 0;
    unsigned kept = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned family, other;
        const unsigned school = dn_school(pool[i], &family);
        int out = !school || rg_owned(pool[i]) || rg_sold(run, pool[i]);
        for (unsigned k = 0; k < 4 && !out; ++k) if (g->item[k]) out = dn_school(g->item[k], &other) == school || other == family;
        if (!out) pool[kept++] = pool[i];
    }
    unsigned many = 0, one = 0;
    for (unsigned i = 0; i < kept && !now; ++i) {
        int cast = 0;
        for (unsigned u = 0; u < army && !cast; ++u) cast = rg_spell_level((mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40)[0x49], rg_good(pool[i]), &jobs, &fx, &sets) != 0;
        if (!cast && !rush_spin(++many)) one = pool[i];
    }
    for (unsigned u = 0; u < army && now && !one; ++u)
        for (unsigned i = 0; i < kept; ++i) {
            const unsigned at = rg_spell_level((mm_base + RUSH_ARMY + order[u] * RUSH_SOLDIER + 0x40)[0x49], rg_good(pool[i]), &jobs, &fx, &sets);
            if (at && !rush_spin(++many)) { one = pool[i]; *who = (uint8_t)(order[u] + 1); *level = (uint8_t)at; }
        }
    return one;
}
/* Spells (the user, 28 December 2026: "keep spells to two or rarely three or a legendary one off", and no three ninjutsu for a lone ninja). Green
 * and blue: two, one time in eight three, each of another kind. The first one is for somebody in the army, the second one as often as not, the third
 * one for later. With luck the first one is from the next colour. Gold: one of the greatest, for somebody in the army. */
static int dn_scrolls(const RushRecord *run, RushGift *g, unsigned colour, int luck) {
    uint8_t who = 0, level = 0;
    const unsigned want = rush_spin(8) ? 2 : 3;
    *g = (RushGift){RG_SCROLLS, (uint8_t)(colour + 1), {0}, {0}};
    unsigned id = luck && colour < 2 ? dn_scroll(run, g, colour + 1, 1, &who, &level) : 0;
    if (id) ++g->tier; else id = dn_scroll(run, g, colour, 1, &who, &level);
    if (!id) return 0;
    if (colour == 2) { *g = (RushGift){RG_SPELL, 3, {(uint16_t)id}, {1, who, level}}; return 1; }
    g->item[0] = (uint16_t)id;
    g->count[0] = who;
    for (unsigned i = 1; i < want; ++i) {
        const int now = i == 1 && rush_spin(2);
        for (unsigned turn = 0; turn < 2 && !g->item[i]; ++turn) {
            who = 0;
            g->item[i] = (uint16_t)dn_scroll(run, g, colour, now ^ (int)turn, &who, &level);
            g->count[i] = who;
        }
        if (!g->item[i]) return i > 1;
    }
    return 1;
}
/* The next level of the shops belongs to one colour alone. */
static unsigned dn_shade(unsigned level) { return level <= 4 ? 0 : level <= 8 ? 1 : 2; }
/* The user's own table, for gold since 27 December 2026 and for all three since the 28th: one row while the next level of the shops has another
 * colour, one where it has this one. What nobody has a use for does not come, the rest share its part. 0: this colour has nothing. */
/* Green: a full set of gear, one time in four two accessories. */
static int dn_green(const RushRecord *run, RushGift *g, int luck) {
    const int charms = !rush_spin(4);
    if (!charms && ((luck && dn_sets(run, g, 1)) || dn_sets(run, g, 0))) return 1;
    *g = (RushGift){RG_PAIR, luck ? 2 : 1, {0}, {0}};
    if (luck && dn_two_charms(g->item, DN_GREAT)) return 1;
    g->tier = 1;
    return dn_two_charms(g->item, DN_PLAIN) || (charms && dn_sets(run, g, 0));
}
static int dn_draw(const RushRecord *run, unsigned colour, RushGift *g) {
    enum { LUCK = 10 };
    unsigned often[RG_KINDS] = {0}, army = 0;
    static const uint8_t share[2][RG_KINDS] = {{[RG_UNIT] = 10, [RG_GEAR] = 30, [RG_SPELL] = 30, [RG_BOOKS] = 30}, {[RG_UNIT] = 10, [RG_GEAR] = 30, [RG_SPELL] = 25, [RG_BOOKS] = 25, [RG_SHOP] = 20}};
    const unsigned next = rush_stock(run) + 1;
    const int fresh = dn_packs(run, colour);
    for (unsigned i = 0; i < RUSH_PLACES; ++i) army += mm_base[RUSH_ARMY + i * RUSH_SOLDIER] != 0;
    const uint8_t *row = share[next <= RUSH_SHELVES && dn_shade(next) == colour];
    for (unsigned i = 0; i < RG_KINDS; ++i) often[i] = row[i];
    if (army >= RUSH_UNITS || run->due || run->show || !rush_tier_left(colour + 2)) often[RG_UNIT] = 0;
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
        if (kind == RG_BOOKS && (fresh ? dn_pack(run, g, colour) : dn_bundle(g, colour))) return 1;
        if (kind == RG_GEAR && (colour == 2 ? dn_famous(g, luck) : colour ? dn_pair(g, luck) : dn_green(run, g, luck))) return 1;
        if (kind == RG_SPELL && dn_scrolls(run, g, colour, luck)) return 1;
    }
}
/* The dice of this run and this victory: the same cards lie there however often she is visited. After a load a casual run gets others (rush_day);
 * in Iron Mode, with its one save, they stay. */
static void dn_borrow_dice(const RushRecord *run, unsigned salt) {
    dn_return_dice();
    dn.dice = rush_dice;
    dn.borrowed = 1;
    rush_dice = (run->seed ^ 0xdeeb1e55u ^ (ir_on() ? 0 : rush_day)) + (run->won * 256u + salt + 1u) * 2654435761u;
    if (!rush_dice) rush_dice = 1;
    for (unsigned i = 0; i < 8; ++i) rush_spin(0);
}
/* What the game says about the first two. */
static void dn_told(const RushGift *g, RushOffer *o) {
    for (unsigned i = 0; i < 2; ++i) {
        const char *help = ((const char *(*)(unsigned))COOP_ENGINE(0x336750))(g->item[i]);
        if (help && mm_readable(help, 1)) rl_plain(i ? o->more : o->help, 256, help);
    }
}
static void dn_show(const RushGift *g, unsigned colour, RushOffer *o) {
    if (g->kind == RG_BOOKS) {
        const WaPack *w = wa_pack + g->item[0] - 1;
        memset(o, 0, sizeof *o);
        o->kind = RG_BOOKS;
        for (unsigned i = 0; i < WA_BOOKS && !g->count[0]; ++i) o->count[0] += w->book[i] != 0;
        if (!g->count[0]) o->thing[o->things++] = rg_thing(w->book[0]);
        for (unsigned i = 1; i < 4; ++i) if (g->item[i]) o->thing[o->things++] = rg_thing(g->item[i]);
        wcsncpy(o->help, w->name, 255);
    } else if (g->kind == RG_SETS) {
        memset(o, 0, sizeof *o);
        uint16_t set[RG_SLOTS];
        o->kind = RG_SETS; o->tier = g->tier; o->things = 1;
        o->parts = (uint8_t)dn_set_of(g, set);
        for (unsigned i = 0; i < o->parts; ++i) o->set[i] = rg_thing(set[i]);
        o->thing[0] = o->set[0];
    } else if (g->kind == RG_PAIR) {
        const uint8_t *first = rg_arm(g->item[0]);
        memset(o, 0, sizeof *o);
        o->kind = RG_PAIR; o->tier = g->tier;
        if (first && first[2] == 29) dn_told(g, o);
        for (unsigned i = 0; i < 4 && g->item[i]; ++i) o->thing[o->things++] = rg_thing(g->item[i]);
    } else if (g->kind == RG_SCROLLS) {
        memset(o, 0, sizeof *o);
        o->kind = RG_SCROLLS; o->tier = g->tier;
        dn_told(g, o);
        for (unsigned i = 0; i < 4 && g->item[i]; ++i) o->thing[o->things++] = rg_thing(g->item[i]);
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
/* Everything the card shows goes into the bag. */
static void dn_dress(const RushGift *g) {
    uint16_t set[RG_SLOTS] = {0};
    const unsigned n = g->kind == RG_SETS ? dn_set_of(g, set) : dn_pieces(g, set);
    for (unsigned i = 0; i < n; ++i) rg_give(set[i], 1);
    rush_log("Rush: Deneb: in the bag: %u %u %u %u %u %u.", set[0], n > 1 ? set[1] : 0, n > 2 ? set[2] : 0, n > 3 ? set[3] : 0, n > 4 ? set[4] : 0, n > 5 ? set[5] : 0);
}
static void dn_buy(RushRecord *run, unsigned k) {
    const RushGift *g = dn.gift + k;
    dn_borrow_dice(run, 1 + k);                                                      /* kept until the scene is over: whoever comes is drawn with them */
    rg_money(-(int)sd_price[k]);
    if (run->bought < 255) ++run->bought;
    pd.stand.bought_at = (uint16_t)(run->won + 1u);
    if (g->kind == RG_BOOKS) dn_unpack(g); else if (g->kind > RG_BOOKS) dn_dress(g); else rg_hand_over(run, g);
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
    if (dn.stage < 3 && since >= CS_TURN - 420) { dn.stage = 3; if (!k) rush_sound(RS_AWARD); }
    if (dn.stage < 4 && since >= CS_TURN + CH_TURN / 2) {
        dn.stage = 4;
        rush_sound(k ? RS_AWARD : 9);
        dn_tell(g->kind == RG_UNIT ? DL_RECRUIT : g->kind == RG_BOOKS && !g->count[0] ? DL_RECIPES : g->kind == RG_SHOP ? DL_HERE : DL_CARE, -1);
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
    if (landed > dn.landed || s.over != dn.heard) rush_sound(1);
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
