/* Traits on the player's own soldiers: who wears which, and how they get into the game. A soldier has three places, any
 * trait fits anybody. Their skills go the way a rival's do (rush_hall.h hands the game's questions on), so they are the
 * game's own skills in every respect; Double Attack waits until there is a weapon in each hand, as it does for rivals.
 *
 * A soldier is known by its place in the army and its sheet: both stay for life, through every change of class. Whoever
 * falls for good takes the traits along (pd_count_fallen). Whoever leaves the army otherwise leaves them behind.
 * Part of rush_hall.h. The game thread writes; the computer's thinking only reads. */
#ifndef RUSH_WORN_H
#define RUSH_WORN_H
enum { PW_PLACES = 3, PW_HELP = 0x52c0, PW_BADGE = RD_RANKS };                /* PW_BADGE: the fourth of the words on a unit's panel */
static struct { int fresh; unsigned worn, holds, wait, auto_[2][2]; } pw;                   /* a battle was set up; what its first turn found */
static int pw_ours(const uint8_t *ch) { return ch >= mm_base + RUSH_ARMY && ch < mm_base + RUSH_ARMY + RUSH_PLACES * RUSH_SOLDIER; }      /* the army's own record, not a unit on the field */
static uint32_t pw_key(const uint8_t *ch) {
    const unsigned place = pw_ours(ch) ? (unsigned)(ch - mm_base - RUSH_ARMY) / RUSH_SOLDIER : ch[0x51];
    return place < RUSH_PLACES ? (place + 1u) << 24 | rv_u16(ch) : 0;
}
static const uint8_t *pw_soldier(unsigned place) { const uint8_t *s = mm_base + RUSH_ARMY + place * RUSH_SOLDIER; return place < RUSH_PLACES && s[0] ? s + 0x40 : NULL; }
static int pw_find(uint32_t key) {
    for (unsigned i = 0; key && i < RUSH_UNITS; ++i) if (pd.worn[i].who == key) return (int)i;
    return -1;
}
/* What this soldier wears, in the army or on the field. NULL: nothing, or not one of ours. */
static const uint8_t *pw_worn(const uint8_t *ch) {
    if (!ch || !rush_run() || (ch[0x50] != 1 && !pw_ours(ch))) return NULL;
    const int at = pw_find(pw_key(ch));
    return at < 0 ? NULL : pd.worn[at].trait;
}
/* What a trait gives: the rivals' own list, and behind it what only the Palace has. */
static const RvTrait *pw_trait(unsigned id) {
    static RvTrait own[RD_OWN];
    if (id < RD_OWN_FIRST) return rv_trait(id);
    const unsigned k = id - RD_OWN_FIRST;
    if (k >= RD_OWN) return NULL;
    own[k] = (RvTrait){(uint8_t)id, 15, 0, 0, {rush_own_skill[k], 0, 0}, L""};           /* always the same, whoever asks */
    return own + k;
}
static unsigned pw_finisher(unsigned id) { return id >= RD_OWN_FIRST && id < RD_OWN_FIRST + RD_OWN ? rush_own_finisher[id - RD_OWN_FIRST] : 0; }
/* A finishing move needs a body that can show it (beasts have no such movement, and the battle would wait for it for ever) and its
 * own kind of weapon in a hand, but no rank with it (the user, 26 December 2026). */
static unsigned rush_boss(unsigned sheet);                     /* rush_pool.h: one of the bosses who is ours */
static int pw_moves(const uint8_t *ch, unsigned finisher) {
    const EsTable fx = es_table(0xd68348, 0x84);
    return finisher && fx.rows && finisher < fx.count && es_figure_moves(re_u16(ch), ch[0x49], fx.rows[finisher * fx.stride + 0x83]);
}
/* The kind of weapon it belongs to, as the equipment counts them; the table of moves has 21 more. */
static unsigned pw_blow_kind(unsigned finisher) {
    const EsTable fx = es_table(0xd68348, 0x84);
    const unsigned kind = finisher && fx.rows && finisher < fx.count ? fx.rows[finisher * fx.stride + 2] : 0;
    return kind > 21 && kind < 21 + 32 ? kind - 21 : 0;
}
/* Is a weapon of this kind in one of the hands? Bare hands are none, as in the game: its moves for the fists need a weapon for them, too. */
static int pw_holds(const uint8_t *ch, unsigned kind) {
    void *manager = ((SskGearManager)(mm_base + 0x2e6f20))();
    for (int hand = 0; manager && kind && hand < 8; hand += 7) {                 /* 7: the weapon in the other hand, as the game asks for it */
        const uint8_t *gear = ((SskGearRow)(mm_base + 0x2e6ab0))(manager, ((uint16_t (*)(const uint8_t *, int))(mm_base + 0x331ed0))(ch, hand));
        if (gear && gear[2] == kind) return 1;
    }
    return 0;
}
static int pw_wields(unsigned finisher) {
    const unsigned kind = pw_blow_kind(finisher);
    for (unsigned i = 0; kind && i < RUSH_PLACES; ++i) { const uint8_t *ch = pw_soldier(i); if (ch && pw_moves(ch, finisher) && rd_learns(ch[0x49]) >> kind & 1) return 1; }
    return 0;
}
/* The traits that can lie on the altar, come out of a merge or be offered by the Palace: all that everybody can find, and the
 * finishing moves of the Dark Knights for an army that can use them. i: the place in rush_traits. */
static int pw_offered(unsigned i) { return i < RD_TRAITS || (i < RD_ALL && pw_finisher(rush_traits[i].number) && pw_wields(pw_finisher(rush_traits[i].number))); }
/* A trait that does nothing yet on this soldier. */
static int pw_waits(const uint8_t *ch, unsigned trait) {
    const unsigned move = pw_finisher(trait);
    return move ? pw_moves(ch, move) && !pw_holds(ch, pw_blow_kind(move)) : rv_pair_trait(trait) && !rv_dual_wielding(ch);
}
/* Of one family only the better skill counts. */
static int pd_join(uint16_t *out, int n, uint16_t id, EsTable skills) {
    const uint8_t *row = ssk_skill_row(skills, id);
    if (!ssk_grantable(row)) return n;
    for (int j = 0; j < n; ++j) {
        const uint8_t *other = ssk_skill_row(skills, out[j]);
        if (out[j] != id && (!other || !ssk_same_group(row, other))) continue;
        out[j] = max(out[j], id);
        return n;
    }
    if (n < SSK_ITEM_SKILLS) out[n++] = id;
    return n;
}
/* A soldier has three places, what the Palace lends for one battle eight (rush_kin.h). */
static unsigned pw_places(const uint8_t *worn) { return worn >= (const uint8_t *)&pf && worn < (const uint8_t *)(&pf + 1) ? PL_MOST : PW_PLACES; }
static int pw_skills(const uint8_t *ch, const uint8_t *worn, uint16_t *out, int n, EsTable skills) {
    for (unsigned i = 0; worn && i < pw_places(worn); ++i) {
        const RvTrait *t = worn[i] ? pw_trait(worn[i]) : NULL;
        if (!t || pw_waits(ch, t->id)) continue;
        for (unsigned k = 0; k < 3 && t->skills[k]; ++k) n = pd_join(out, n, t->skills[k], skills);
    }
    return n;
}
/* Is this one skill, which has no ranks and is not rolled for, there through a trait? */
static int pw_direct(const uint8_t *ch, const uint8_t *worn, uint16_t id) {
    for (unsigned i = 0; worn && i < pw_places(worn); ++i) {
        const RvTrait *t = worn[i] ? pw_trait(worn[i]) : NULL;
        for (unsigned k = 0; t && k < 3 && t->skills[k]; ++k) {
            const uint8_t *row = t->skills[k] == id ? ssk_skill_row(ssk_skills(), id) : NULL;
            if (row && ssk_grantable(row) && row[2] != 5 && !pw_waits(ch, t->id)) return 1;
        }
    }
    return 0;
}
/* The Palace's own are certain where the game would roll for them. */
static int pw_certain(const uint8_t *worn, const uint8_t *row, EsTable skills) {
    for (unsigned i = 0; worn && i < pw_places(worn); ++i) {
        const RvTrait *t = worn[i] >= RD_OWN_FIRST ? pw_trait(worn[i]) : NULL;
        const uint8_t *own = t && t->skills[0] ? ssk_skill_row(skills, t->skills[0]) : NULL;
        if (own && (own == row || ssk_same_group(row, own))) return 1;
    }
    return 0;
}
/* ---- finishing moves of the Dark Knights ---- */
/* The game makes the list of a unit's finishing moves out of all effects, for the weapon in each hand: the kind of weapon, the rank
 * in it, and the class for the few that belong to one (0x3BF850). Just before, it looks up the soldier's rank with the weapon
 * (0x3323A0); there we see who it is. What the traits add stands behind the moves of the weapon it belongs to, and so does the one
 * of a Dark Knight's own class: without that weapon it is not there, but no rank is asked for (the user, 26 December 2026). Any thread. */
static void *pw_next_rank, *pw_next_list, *pw_next_tab;
static const uint8_t *pl_lent(const uint8_t *ch);
static _Thread_local const uint8_t *pw_fighter; static _Thread_local unsigned pw_arm;      /* and the kind of weapon it was asked for */
static unsigned pw_given(const uint8_t *ch, unsigned kind, uint16_t out[RD_OWN]) {
    const EsTable fx = es_table(0xd68348, 0x84);
    const uint8_t *worn = pw_worn(ch), *lent = pl_lent(ch);
    const int ours = ch && rush_run() && (ch[0x50] == 1 || pw_ours(ch));
    unsigned n = 0;
    for (unsigned k = 0; fx.rows && kind && k < RD_OWN; ++k) {
        const unsigned id = rush_own_finisher[k];
        if (!id || id >= fx.count || pw_blow_kind(id) != kind) continue;
        int there = ours && re_u16(fx.rows + id * fx.stride + 0x7c) == ch[0x49];
        for (unsigned i = 0; worn && i < PW_PLACES; ++i) there |= worn[i] == RD_OWN_FIRST + k;
        for (unsigned i = 0; lent && i < PL_MOST; ++i) there |= lent[i] == RD_OWN_FIRST + k;
        if (there && pw_moves(ch, id)) out[n++] = (uint16_t)id;
    }
    return n;
}
static uint16_t *pw_rank_with(const uint8_t *ch, uint16_t *out, unsigned skill) {
    pw_fighter = ch; pw_arm = skill & 0xff;
    return ((uint16_t *(*)(const uint8_t *, uint16_t *, unsigned))pw_next_rank)(ch, out, skill);
}
static unsigned pw_finishers(uint16_t *out, unsigned most, unsigned job, const uint16_t *with) {
    unsigned n = ((unsigned (*)(uint16_t *, unsigned, unsigned, const uint16_t *))pw_next_list)(out, most, job, with);
    uint16_t given[RD_OWN];
    const unsigned more = pw_fighter ? pw_given(pw_fighter, pw_arm, given) : 0;
    if (pw_fighter && rush_run() && rush_boss(re_u16(pw_fighter))) {
        unsigned kept = 0;
        for (unsigned i = 0; i < n; ++i) if (pw_moves(pw_fighter, out[i])) out[kept++] = out[i];
        for (unsigned i = kept; i < n; ++i) out[i] = 0;                       /* with two weapons of one kind the game takes all eight, whatever the count */
        n = kept;
    }
    pw_fighter = NULL;
    for (unsigned i = 0; i < more; ++i) {
        int there = 0;
        for (unsigned j = 0; j < n && !there; ++j) there = out[j] == given[i];
        if (!there && n < most) out[n++] = given[i];
    }
    return n;
}
/* Rodrick and both Dorgaluas have pictures for the moves of the swords only (the user, 28 December 2026: denied like the ones the beasts cannot
 * show). One of the bosses who is ours never gets a move his figure cannot show; the battle would wait for it for ever. */
static int pw_poses(const uint8_t *ch, unsigned skill) {     /* any move of this kind of weapon that the figure can show */
    const EsTable fx = es_table(0xd68348, 0x84);
    if (!fx.rows || !rush_boss(re_u16(ch))) return 1;
    if (skill > 16) skill += 2;                              /* blowguns, bows, crossbows, fusils: the moves count two more kinds before them */
    for (unsigned id = 1; id < fx.count; ++id) if (pw_blow_kind(id) == skill && (!re_u16(fx.rows + id * fx.stride + 0x7c) || re_u16(fx.rows + id * fx.stride + 0x7c) == ch[0x49]) && pw_moves(ch, id)) return 1;
    return 0;
}
/* The page of a unit in the camp has one tab for each weapon whose rank is enough for a move; the lowest moves of the game need rank
 * 10. With a move of ours the weapon it belongs to has its tab in any case. */
static unsigned pw_tab_rank(const uint8_t *ch, unsigned skill) {
    const unsigned rank = ((unsigned (*)(const uint8_t *, unsigned))pw_next_tab)(ch, skill);
    uint16_t given[RD_OWN];
    if (ch && rush_run() && !pw_poses(ch, skill & 0xffff)) return 0;
    return (rank & 0xffff) < 10 && ch && pw_given(ch, skill & 0xffff, given) && pw_holds(ch, skill & 0xffff) ? 10 : rank;
}
/* The unit keeps its list, eight numbers at +0x34; the game makes it anew when the equipment changes. */
static void pw_learn_finishers(uint8_t *ch) { ((void (*)(void *))COOP_ENGINE(0x334d20))(ch); }
static int pw_has_finisher(const uint8_t *ch, unsigned id) {
    for (unsigned i = 0; i < 8; ++i) if (rv_u16(ch + 0x34 + 2 * i) == id) return 1;
    return 0;
}
/* Does the game answer that this skill is there? */
static int pd_there(const uint8_t *ch, uint16_t id, const uint16_t *list, int n, EsTable skills) {
    const uint8_t *row = ssk_skill_row(skills, id);
    int in = 0;
    for (int j = 0; j < n; ++j) in |= list[j] == id || (row && ssk_same_group(row, ssk_skill_row(skills, list[j])));
    return row && in && (row[2] == 5 || ((int (*)(const uint8_t *, uint16_t))(mm_base + 0x333730))(ch, id) > 0 || ssk_family_tier(ch, id) != 0);
}
/* ---- the army's list ---- */
static int pw_empty(const uint8_t *worn) { return !worn[0] && !worn[1] && !worn[2]; }
static void pw_drop(uint8_t trait) { if (rush_trait(trait) && pd.loose_count < PD_LOOSE) pd.loose[pd.loose_count++] = trait; }
/* The traits of somebody who is gone: with the soldier, or back to the others. */
static unsigned pw_strip(int at, int keep) {
    unsigned n = 0;
    for (unsigned i = 0; at >= 0 && i < PW_PLACES; ++i) if (pd.worn[at].trait[i]) { ++n; if (keep) pw_drop(pd.worn[at].trait[i]); }
    if (at >= 0) memset(pd.worn + at, 0, sizeof *pd.worn);
    return n;
}
/* A trait straight to the soldier it belongs to, if there is a place for it. */
static void pw_refresh(unsigned place);
static int pw_award(uint32_t who, uint8_t trait) {
    const uint8_t *ch = pw_soldier((who >> 24) - 1u);
    int at = pw_find(who);
    if (!who || !ch || pw_key(ch) != who || !rush_trait(trait)) return 0;
    for (unsigned i = 0; at < 0 && i < RUSH_UNITS; ++i) if (!pd.worn[i].who) { pd.worn[i].who = who; at = (int)i; }
    for (unsigned k = 0; at >= 0 && k < PW_PLACES; ++k)
        if (!pd.worn[at].trait[k]) { pd.worn[at].trait[k] = trait; pw_refresh((who >> 24) - 1u); return 1; }
    return 0;
}
/* With the army at rest on the map: whoever is not there any more, or somebody else in the same place. */
static void pw_tidy(void) {
    for (unsigned i = 0; i < RUSH_UNITS; ++i) {
        if (!pd.worn[i].who) continue;
        const uint8_t *ch = pw_soldier((pd.worn[i].who >> 24) - 1u);
        for (unsigned k = 0; k < PW_PLACES; ++k) if (pd.worn[i].trait[k] && !rush_trait(pd.worn[i].trait[k])) pd.worn[i].trait[k] = 0;
        if (ch && pw_key(ch) == pd.worn[i].who && !pw_empty(pd.worn[i].trait)) continue;
        const unsigned n = pw_strip((int)i, 1);
        if (n) rush_log("Rush: a soldier has left the army. %u traits lie at the gate again.", n);
    }
}
/* The numbers on the unit's page and in battle after a trait came or went. Never more HP than there is room for. */
static void pw_refresh(unsigned place) {
    uint8_t *ch = mm_base + RUSH_ARMY + place * RUSH_SOLDIER + 0x40;
    if (!pw_soldier(place)) return;
    ep_refresh_skill_stats(ch);
    pw_learn_finishers(ch);
    if (rv_u16(ch + 0x10) > rv_u16(ch + 0x12e)) memcpy(ch + 0x10, ch + 0x12e, 2);
}
/* ---- in battle ---- */
/* The traits of one unit before its first turn: some come with a card, some change its numbers. Then the game is asked whether
 * every skill has arrived. all, there: how many traits, how many of them in force. */
static void pw_arrive(uint8_t *u, const uint8_t *worn, unsigned *all, unsigned *there) {
    uint8_t *ch = u + VS_CHARACTER;
    const EsTable skills = ssk_skills();
    uint16_t list[SSK_ITEM_SKILLS];
    const int n = worn ? ssk_unit_item_skills(ch, list, skills) : 0;
    for (unsigned k = 0; worn && k < pw_places(worn); ++k) {
        const RvTrait *t = worn[k] ? pw_trait(worn[k]) : NULL;
        if (!t) continue;
        if (all) ++*all;
        if (t->card && all) enemy_card_append((EnemyCardRing *)(u + 0x252), (uint16_t)(t->card - 1));
        if (pw_waits(ch, t->id)) continue;
        if (pw_finisher(t->id)) {
            pw_learn_finishers(ch);
            if (there) *there += pw_has_finisher(ch, pw_finisher(t->id)) != 0;
            continue;
        }
        const uint8_t *row = ssk_skill_row(skills, t->skills[0]);
        if (row && row[2] != 5) ep_refresh_skill_stats(ch);
        int in = 1;
        for (unsigned j = 0; j < 3 && t->skills[j]; ++j) in &= pd_there(ch, t->skills[j], list, n, skills);
        if (in) { if (there) ++*there; }
        else rush_log("Rush: the trait %u of the unit in place %u of side %u is not in force.", t->id, ch[0x50] == 1 ? ch[0x51] : ch[9], ch[0x50]);
    }
}
/* ---- Automatic Skills: what the log says about them ---- */
/* The game goes through a unit's list before its turn (0x44C420) and stops at every skill that goes off; an empty answer
 * is the end of the list. Ours are named, with the trait they come from; of the others only the number is kept. */
static unsigned pw_source(const uint8_t *worn, unsigned skill) {
    const EsTable skills = ssk_skills();
    const uint8_t *row = ssk_skill_row(skills, skill);
    for (unsigned i = 0; worn && row && i < pw_places(worn); ++i) {
        const RvTrait *t = worn[i] ? pw_trait(worn[i]) : NULL;
        for (unsigned k = 0; t && k < 3 && t->skills[k]; ++k) {
            const uint8_t *own = ssk_skill_row(skills, t->skills[k]);
            if (own && own[2] == 5 && (own == row || ssk_same_group(row, own))) return t->id;
        }
    }
    return 0;
}
static void pw_rolled(const uint8_t *list, const uint8_t *unit, const uint8_t *result) {
    const uint8_t *ch = unit + VS_CHARACTER;
    const unsigned count = rv_u32(list + 0x54), at = rv_u32(list + 0x58), theirs = ch[0x50] != 1;
    if (!rush_run() || count > 14) return;
    if (!result[0]) { if (at >= count) pw.auto_[theirs][0] += count; return; }
    ++pw.auto_[theirs][1];
    if (theirs || result[0] != 4) return;
    const unsigned skill = rv_u16(result + 2), worn = pw_source(pw_worn(ch), skill), trait = worn ? worn : pw_source(pl_lent(ch), skill);
    const RushTrait *t = rush_trait(trait);
    if (t) rush_log("Rush: the Automatic Skill %u of the soldier in army place %u goes off (%u%%, from the trait %ls).", skill, ch[0x51], at && at <= count ? rv_u16(list + 6 * (at - 1) + 4) : 0, t->name);
    else rush_log("Rush: the Automatic Skill %u of the soldier in army place %u goes off (%u%%).", skill, ch[0x51], at && at <= count ? rv_u16(list + 6 * (at - 1) + 4) : 0);
}
static void pw_tell_rolls(void) {
    if (pw.auto_[0][0] + pw.auto_[1][0] + pw.auto_[0][1] + pw.auto_[1][1])
        rush_log("Rush: Automatic Skills in this battle: %u of %u rolls of ours went off, %u of %u of the others.", pw.auto_[0][1], pw.auto_[0][0], pw.auto_[1][1], pw.auto_[1][0]);
    memset(pw.auto_, 0, sizeof pw.auto_);
}
/* Before the first turn. */
static void pw_turn(uint8_t *battle) {
    if (battle && rush_run() && !rush_auto_skills()) rush_log("Rush: Automatic Skills were still shut in this battle. They are open now.");
    uint8_t *pool = pw.fresh && battle ? rv_units(battle) : NULL;
    if (!pool) return;
    pw.fresh = 0;
    pw.worn = pw.holds = pw.wait = 0;
    for (unsigned i = 0; i < battle_capacity_unit_count() && i < 256; ++i) {
        uint8_t *u = pool + i * VS_UNIT_STRIDE, *ch = u + VS_CHARACTER;
        if (!u[0x10] || u[VS_UNIT_SLOT] != i || !rv_u16(u + 0x148) || ch[0x50] != 1) continue;
        pw_arrive(u, pw_worn(ch), &pw.worn, &pw.holds);
    }
    pw.wait = pw.worn > pw.holds ? pw.worn - pw.holds : 0;
    if (pw.worn) rush_log("Rush: %u of %u traits of our soldiers are in force, %u wait for a weapon.", pw.holds, pw.worn, pw.wait);
}
/* What Help says when it points at the word TRAITS on a soldier's panel. */
static unsigned pw_help_key(const uint8_t *ch) { const uint8_t *worn = pw_worn(ch); return worn && !pw_empty(worn) ? PW_HELP + (pw_key(ch) >> 24) - 1u : 0; }
static void pw_describe(char *out, unsigned room, unsigned n, const uint8_t *worn) {
    for (unsigned i = 0; i < PW_PLACES; ++i) {
        const RushTrait *t = rush_trait(worn[i]);
        wchar_t line[192];
        unsigned at = 0;
        if (!t) continue;
        swprintf(line, 192, L"%ls  /  %ls", t->name, t->line);
        if (n) { memcpy(out + n, "\xef\xa3\xbf\x80", 4); n += 4; }
        for (const wchar_t *p = line; *p && n + 8 < room; ++p) {       /* about 65 letters a line */
            unsigned word = 0;
            while (p[word + 1] && p[word + 1] != L' ') ++word;
            if (*p == L' ' && at + word > 63) { memcpy(out + n, "\xef\xa3\xbf\x80", 4); n += 4; at = 0; continue; }
            out[n++] = (char)*p;
            ++at;
        }
    }
    out[n] = 0;
}
static const char *pw_help(unsigned key) {
    static char texts[RUSH_UNITS][640];                                         /* the window keeps the address while it is open */
    const uint8_t *ch = key >= PW_HELP && key < PW_HELP + RUSH_PLACES ? pw_soldier(key - PW_HELP) : NULL, *worn = ch ? pw_worn(ch) : NULL;
    if (!worn || pw_empty(worn)) return NULL;
    pw_describe(texts[(key - PW_HELP) % RUSH_UNITS], sizeof *texts, 0, worn);
    return texts[(key - PW_HELP) % RUSH_UNITS];
}
#endif
