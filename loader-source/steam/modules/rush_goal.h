/* Bonus objectives, held to what they say while a run is on. The story keeps the game's own ways.
 *
 * "Knock back an enemy.": the game counts every blow that hurts an enemy. Its question about the blow (0x4CA480, asked at
 * 0x46CD71) is whether the kind at +4 is 1 to 6. An ordinary blow has the kind 1. One that pushes has bit 0 set at +0x34
 * and the kind 2 to 6, which says how the enemy came down (0x44CF60 puts both there).
 *
 * "Win without using a ranged weapon attack or casting stones.": no battle of the game has it, so nobody saw that it stands
 * in the wrong list. The game has two of them, by the kind of condition: one is gone through after every action, the other
 * when the battle is over, and only if it was won. "Not so far" (kind 11) is in the first, and true with the first action.
 *
 * "Perform an action to debuff an enemy." / "... to restore an ally's MP." / "... HP." / "... to revive an incapacitated ally.": the
 * game does not look at what happened. Every action has up to four numbers of objectives in its row (battle data 16, +0x96), and
 * 0x46CB40 marks those. Many have none: Ardent Conga and Meditate restore MP, Celestial Song revives. A blow has none
 * either, whatever status the weapon or a "-bringer" adds. So what happened to each target counts too. The game keeps it: 30
 * targets of 0x2D8 from +0x28, each with up to four results of 0x88 from +0x20; +0x18 who, +0x50 whom, +0x59 what (the number of the
 * process: 2 HP, 5 MP, 17 exorcised, 18 a status, 51 and 75 up again), +0x5C how much or which. What missed has no number there.
 * Somebody who restores their own MP counts, as with a leaf; HP only of others, or every blow that drains would do.
 *
 * "Perform an action to buff an ally." and "Find a buried treasure on the battlefield." are ours (the user, 28 December 2026). They use two
 * rows of the game's list of conditions (15 and 12) that no battle has and that have no words. Such a row is met when the bit with its number is
 * set, and the game sets these two for cures and revivals: not in a run. A buff is what the game's own table of statuses calls one (+0x0A),
 * given to somebody else. A treasure is found when the game hands out what was in the ground (0x3B239D): one of ours ended a turn there.
 * The words of every objective come from one place (0x34ED30, asked at 0x4F42DA).
 *
 * Five more of ours (the user, 28 December 2026), in rows the story has for its doors (57, 61 to 64; kind 14, which asks the save for a door):
 *   "Hurt an enemy by knocking them off a ledge."   a push of kind 3: further down than they can jump. Into a pit counts, too.
 *   "Knock an enemy into a pit."             a push of kind 4 (hit + 0x54): over the edge and gone. Kind 5 is somebody who flies or teleports back.
 *                                            Thrown in by one of ours counts too.
 *   "Defeat an enemy with an attack from behind."   the side is asked for as the game does it (0x2D2F40), while the action is worked out: nobody
 *                                            has moved or turned yet. Whether it was the last blow is known when the HP go.
 *   "Defeat an enemy with a finishing move." the last blow too.
 *   "Have a single unit hold three buff cards."     looked up in the units whenever the game goes through its objectives.
 * Unlike the others these are asked once more when the battle is won: the blow that ends it may be the one.
 */
enum { GL_EARLY = 0xc9bb90, GL_LATE = 0xc9bc10, GL_NOT_USED = 11, GL_ANSWER = 0x34f6a0 };
typedef unsigned (*GlTest)(uint8_t *goal, unsigned condition, uint8_t *tally);
enum { GL_EXORCISE = 11, GL_TREASURE = 12, GL_BUFF = 15, GL_HP = 13, GL_MP = 14, GL_RISE = 17, GL_DEBUFF = 55, GL_TARGETS = 30, GL_RESULTS = 4, GL_STATUSES = 89,
       GL_DOORS = 14, GL_DOOR = 0x34f6c0, GL_HURT = 3, GL_GONE = 4, GL_BEHIND = 2, GL_HAND = 3, GL_ROOM = 64 };
static void *gl_next_push;
static unsigned gl_push(uint8_t *blow) {
    const unsigned hurt = ((unsigned (*)(uint8_t *))gl_next_push)(blow) & 255;
    return hurt && rush_run() ? blow[0x34] & 1 && re_u32(blow + 4) > 1 : hurt;
}
/* The game's own mark of a debuff is the one its cures go by (0x392890). It leaves out those no cure takes away. */
static int gl_debuff(unsigned status) {
    static const uint8_t more[] = {6, 7, 8, 12, 13, 16, 19, 20, 88};      /* Bewitched, Spendthrift, Paranoia, Bound, Shackled, Envenomed, Withered, Addled, Devolve */
    if (!status || status >= GL_STATUSES) return 0;
    return memchr(more, (int)status, sizeof more) || ((unsigned (*)(unsigned))(void *)(mm_base + 0x392890))(status) & 255;
}
static int gl_buff(unsigned status) { const uint8_t *row = status && status < GL_STATUSES ? re_row(0xd68368, 126, status) : NULL; return row && row[0x0a]; }
static uint8_t *gl_unit(void *battle, const uint8_t *id) {
    const int n = (int16_t)rv_u16(id);
    uint8_t *unit = n < 0 ? NULL : ((uint8_t *(*)(void *, int))(void *)(mm_base + 0x361c30))(battle, n);
    return unit && ((unsigned (*)(void *))rv_ptr(rv_ptr(unit) + 0x20))(unit) & 255 ? unit : NULL;
}
/* One of ours, not a guest on their own. */
static int gl_ours(const uint8_t *u) { return u && u[0x188] == 1 && !(u[0x18a] & 0x20); }
static int gl_against(void *battle, const uint8_t *a, const uint8_t *b) { return ((unsigned (*)(void *, const void *, const void *))(void *)(mm_base + 0x362d70))(battle, a, b) & 255; }
/* The tally of the battle that is fought, for what is not seen while an action is worked out. */
static uint8_t *gl_now(const uint8_t *u) {
    uint8_t *battle = u ? rv_ptr(u + 0x728) : NULL, *goals = battle && battle == rv_ptr(mm_base + 0xd6ad30) ? rv_ptr(battle + 0x1bb8) : NULL;
    return goals ? goals + 0x144 : NULL;
}
static void gl_mark(uint8_t *tally, unsigned goal) { tally[goal >> 3] |= (uint8_t)(1u << (goal & 7)); }
/* How a push ended, or a throw: hurt by the fall, or gone. Either is a ledge. */
static void gl_fell(uint8_t *tally, unsigned kind) {
    if (kind == GL_HURT || kind == GL_GONE) gl_mark(tally, RUSH_LEDGE);
    if (kind == GL_GONE) gl_mark(tally, RUSH_PIT);
}
/* Who is being attacked from behind, by whom: places in the battle. For this turn. */
static struct { int16_t who, whom; } gl_back[GL_ROOM];
static unsigned gl_backs;
static void gl_turn(void) { gl_backs = 0; }
static void gl_side(const uint8_t *who, const uint8_t *whom, const uint8_t *hit) {
    const unsigned side = ((unsigned (*)(uint32_t, uint32_t, unsigned))(void *)(mm_base + 0x2d2f40))(re_u32(whom + 0x14), re_u32(who + 0x14), whom[0x30]);
    if (side != GL_BEHIND || gl_backs >= GL_ROOM) return;
    memcpy(&gl_back[gl_backs].who, hit + 0x18, 2);
    memcpy(&gl_back[gl_backs++].whom, hit + 0x50, 2);
}
/* The last HP are gone, by this blow. A back is one for weapons and finishing moves only, as in the game. */
static void gl_slain(const uint8_t *target, const uint8_t *actor, const uint8_t *cmd) {
    uint8_t *tally = rush_run() && cmd && gl_ours(actor) ? gl_now(target) : NULL;
    if (!tally || rv_u16(target + 0x148) || !gl_against(rv_ptr(target + 0x728), actor, target)) return;
    const unsigned finisher = cmd[0] == WEAPON_ACTION ? 0 : pw_blow_kind(rv_u16(cmd + (cmd[0] == 3 ? 2 : 6)));
    if (finisher) gl_mark(tally, RUSH_FINISH);
    for (unsigned i = 0; i < gl_backs && (finisher || cmd[0] == WEAPON_ACTION); ++i)
        if (gl_back[i].who == (int16_t)actor[VS_UNIT_SLOT] && gl_back[i].whom == (int16_t)target[VS_UNIT_SLOT]) gl_mark(tally, RUSH_BACK);
}
/* Thrown into a pit or off a ledge (lift_rules.h). */
static void gl_thrown(const uint8_t *rider, const uint8_t *actor, unsigned kind) {
    uint8_t *tally = rush_run() && gl_ours(actor) ? gl_now(rider) : NULL;
    if (tally && gl_against(rv_ptr(rider + 0x728), actor, rider)) gl_fell(tally, kind);
}
/* The cards of a unit are a ring of five places at +0x252, four of them in use at most: the first at +10, the end at +11. */
static unsigned gl_cards(const uint8_t *u) { const uint8_t *ring = u + 0x252; return ring[10] < 5 && ring[11] < 5 ? (ring[11] + 5u - ring[10]) % 5 : 0; }
static int gl_hand(const uint8_t *tally) {
    uint8_t *battle = rv_ptr(mm_base + 0xd6ad30), *goals = battle ? rv_ptr(battle + 0x1bb8) : NULL;
    const uint8_t *pool = goals && goals + 0x144 == tally ? rv_units(battle) : NULL;
    for (unsigned i = 0; pool && i < battle_capacity_unit_count(); ++i) {
        const uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (u[0x10] && u[VS_UNIT_SLOT] == i && gl_ours(u) && gl_cards(u) >= GL_HAND) return 1;
    }
    return 0;
}
static void *gl_next_tally;
static void gl_tally(uint8_t *tally, void *battle, uint8_t *act, uint8_t *actor) {
    enum { OURS = 1u << (GL_TREASURE & 7) | 1u << (GL_BUFF & 7) };                  /* both are in the second byte */
    const uint8_t had = tally[1] & OURS;
    ((void (*)(uint8_t *, void *, uint8_t *, uint8_t *))gl_next_tally)(tally, battle, act, actor);
    if (!rush_run()) return;
    gl_backs = 0;
    tally[1] = (uint8_t)((tally[1] & ~OURS) | had);
    for (int i = 0; i < (int8_t)act[0x5578] && i < GL_TARGETS; ++i) {
        const uint8_t *target = act + 0x28 + 0x2d8 * i;
        for (int k = 0; k < (int8_t)target[0x1e] && k < GL_RESULTS; ++k) {
            const uint8_t *hit = target + 0x20 + 0x88 * k;
            const unsigned what = hit[0x59];
            unsigned goal = what == 2 ? GL_HP : what == 5 ? GL_MP : what == 51 || what == 75 ? GL_RISE : what == 18 && gl_debuff(re_u32(hit + 0x5c)) ? GL_DEBUFF : what == 18 && gl_buff(re_u32(hit + 0x5c)) ? GL_BUFF : what == 17 ? GL_EXORCISE : 0;
            if (!hit[0]) continue;
            const uint8_t *who = gl_unit(battle, hit + 0x18), *whom = gl_unit(battle, hit + 0x50);
            if (!whom || !gl_ours(who)) continue;
            const int against = gl_against(battle, who, whom);
            if (against && !k) gl_side(who, whom, hit);
            if (against && hit[0x84] & 1) gl_fell(tally, re_u32(hit + 0x54));
            if (!goal || ((goal == GL_HP || goal == GL_BUFF) && who == whom)) continue;
            if (!against == (goal != GL_DEBUFF && goal != GL_EXORCISE)) gl_mark(tally, goal);
        }
    }
}
static void *gl_next_dug, *gl_next_words;
static unsigned gl_dug(uint8_t *field, void *spot, uint8_t *unit, void *more) {
    const unsigned item = ((unsigned (*)(uint8_t *, void *, uint8_t *, void *))gl_next_dug)(field, spot, unit, more);
    uint8_t *battle = item & 0xffff && rush_run() ? rv_ptr(mm_base + 0xd6ad30) : NULL, *goals = battle && rv_ptr(battle + 0x1b60) == field ? rv_ptr(battle + 0x1bb8) : NULL;
    if (goals) goals[0x144 + (GL_TREASURE >> 3)] |= (uint8_t)(1u << (GL_TREASURE & 7));
    return item;
}
/* Cards and people. Of every place where a new card may fall the game asks what the ground is (0x470800), not whether somebody stands
 * there, so one can land under their feet. In a run it falls on free places. board: 24 bytes a place, who stands there comes first. */
static void *gl_next_shut, *gl_next_step;
static unsigned gl_shut(const uint8_t *board, uint32_t at) {
    const unsigned shut = ((unsigned (*)(const uint8_t *, uint32_t))gl_next_shut)(board, at) & 255, x = at & 0xffff, y = at >> 16;
    return shut || (x < 32 && y < 32 && rush_run() && rv_ptr(board + 24 * (32 * y + x)));
}
/* At the end of a turn (0x3B2A70) everybody picks up what lies under them, one thing a place, and then the treasure is dug up. What is
 * left, a card beside a bag for one, would lie on under the one who found it. In a run they look once more, with the game's own step. */
/* A card that is still there when somebody ends a turn on it should have been taken when the walk ended. Only for the log: which card, and whether the
 * look at the end of the turn took it. */
static void gl_missed(uint8_t *turn) {
    static uint8_t *last; static uint16_t mark;
    uint8_t *battle = rv_ptr(turn + 0x98), *actor = rv_ptr(turn + 0xa0), *list = battle ? rv_ptr(battle + 0x1b50) : NULL;
    const uint8_t *u = actor ? rv_ptr(actor) : NULL;
    if (!list || !u) return;
    if (last && last >= list && last < list + 60 * 0x160 && last[0x10] && re_u16(last + 0x120) == mark) rush_log("Rush: card %u still lies on %u,%u after the end of a turn.", mark, last[0x14], last[0x16]);
    last = NULL;
    for (unsigned i = 0; i < 60; ++i) {
        uint8_t *o = list + 0x160 * i;
        if (!o[0x10] || o[0x122] != 2 || rv_u32(o + 0x14) != rv_u32(u + 0x14)) continue;
        last = o; mark = re_u16(o + 0x120);
        rush_log("Rush: a turn ends on %u,%u and card %u (kind %u, place %u) was not taken there yet.", o[0x14], o[0x16], mark, o[0x123], i);
    }
}
static void gl_step(uint8_t *turn, uint8_t *dig) {
    if (rush_run()) gl_missed(turn);
    enum { SIZE = 0xd0, OWN = 0x98, PICK = 0x68c218 };
    const uint8_t *kind = mm_base + PICK;
    ((void (*)(uint8_t *, uint8_t *))gl_next_step)(turn, dig);
    const uint8_t *first = dig && rush_run() && re_u32(turn + 0x88) == 2 ? rv_ptr(turn + 8) : NULL;
    if (!first || rv_ptr(first) != kind) return;
    uint8_t *again = ((uint8_t *(*)(size_t, unsigned, unsigned, const void *, unsigned))(void *)(mm_base + 0x198c90))(SIZE, 16, 1, mm_base + 0x67fce8, 42);
    if (!again) return;
    ((void (*)(uint8_t *))(void *)(mm_base + 0x3aabb0))(again);
    memcpy(again, &kind, sizeof kind);
    memcpy(again + OWN, first + OWN, SIZE - OWN);
    ((void (*)(uint8_t *, uint8_t *))gl_next_step)(turn, again);
}
static unsigned gl_words(const uint8_t *row, char *out, int size) {
    const unsigned done = ((unsigned (*)(const uint8_t *, char *, int))gl_next_words)(row, out, size);
    const uint8_t *pair = rush_run() ? re_row(RE_PAIRS, 2, re_u16(row + 8)) : NULL;
    if (!pair || size < 1 || (pair[0] != GL_TREASURE && pair[0] != GL_BUFF && !rush_door(pair[0]))) return done;
    for (unsigned i = 0; i < rush_data.n_goals; ++i)
        if (rush_data.goals[i].condition == pair[0]) { if (!WideCharToMultiByte(CP_UTF8, 0, rush_data.goals[i].text, -1, out, size, NULL, NULL)) out[0] = 0; return 1; }
    return done;
}
static unsigned gl_answer(uint8_t *goal, unsigned condition, uint8_t *tally) { return ((GlTest)(void *)(mm_base + GL_ANSWER))(goal, condition, tally) & 255; }
static unsigned gl_early(uint8_t *goal, unsigned condition, uint8_t *tally) { return rush_run() ? 0 : gl_answer(goal, condition, tally); }
static unsigned gl_late(uint8_t *goal, unsigned condition, uint8_t *tally) { return rush_run() ? gl_answer(goal, condition, tally) : 0; }
/* The story asks its doors, a run what is ours. */
static unsigned gl_own(uint8_t *goal, unsigned condition, uint8_t *tally) {
    condition &= 255;
    if (!rush_run()) return ((GlTest)(void *)(mm_base + GL_DOOR))(goal, condition, tally) & 255;
    return rush_door(condition) && (condition == RUSH_HAND ? gl_hand(tally) : tally[condition >> 3] >> (condition & 7) & 1);
}
/* Both lists hold the addresses of the answers, eight bytes each; an empty place is passed over. */
static int gl_doors_ready(void) {
    uint8_t *early = mm_base + GL_EARLY + 8 * GL_DOORS, *late = mm_base + GL_LATE + 8 * GL_DOORS;
    GlTest own = gl_own;
    if (rv_ptr(early) != mm_base + GL_DOOR || rv_ptr(late) != mm_base + GL_DOOR) return 0;
    for (unsigned c = 0; c < 70; ++c) { const uint8_t *row = rush_door(c) ? re_row(RE_CONDITIONS, 8, c) : NULL; if (rush_door(c) && row && row[0] != GL_DOORS) return 0; }
    rush_doors = mm_write(late, &own, sizeof own) && mm_write(early, &own, sizeof own);
    lt_lost = gl_thrown;
    return rush_doors;
}
static int gl_ready(void) {
    uint8_t *early = mm_base + GL_EARLY + 8 * GL_NOT_USED, *late = mm_base + GL_LATE + 8 * GL_NOT_USED;
    GlTest first = gl_early, second = gl_late;
    if (rv_ptr(early) != mm_base + GL_ANSWER || rv_ptr(late)) return 0;
    return mm_write(late, &second, sizeof second) && mm_write(early, &first, sizeof first);
}
