/* What everybody is worth in a fight, and how strong an army is at which victory. The user's design of 29 December 2026: a run goes on until it is
 * lost, the number of victories is the score. Up to level 50 both sides grow; from then on the enemies stay at 50 too, and their armies change from
 * soldiers into bosses, "from bosses being bosses to them being regular enemies". Slowly and evenly, so that nobody meets a wall that stops all
 * runs. The plan: output/rush-mode/endless-run-plan.md. Part of rush_crowd.h; game thread. */
#ifndef RUSH_SCALE_H
#define RUSH_SCALE_H
enum { PS_FROM = 76, PS_PUSH = 106, PS_GROWS = 7, PS_TOP = 5400, PS_BASE = 1725 };   /* the victory it begins with (level 40), the one level 50 comes with; so much more with each one, in thousands; the
    strongest army there can be against twelve and the first one, an ordinary soldier of the same level being 100 */
enum { PS_SOLDIER = 1, PS_NAMED, PS_BOSS, PS_HIGH, PS_GENERAL, PS_OGRE, PS_RANKS };   /* the user's order: the Heavenly Generals and the great Dorgalua above all, Rodrick and Dorgalua just below, then the others. The
    six great beasts have a little more HP than the Generals, so they stand with those two. Their numbers are measured: HP and stats at level 50 */
static unsigned ps_lead(unsigned row) { return row >= rush_data.n_foes + rush_data.n_roll && row < RUSH_OWN && row - rush_data.n_foes - rush_data.n_roll < rush_data.n_leads ? row - rush_data.n_foes - rush_data.n_roll : ~0u; }
static unsigned ps_rank(unsigned k) {                         /* of a leader */
    const RushFoe *f = rush_data.leads + k;
    const unsigned sheet = re_u16(f->row + 2);
    if (sheet == RUSH_OGRE_SHEET) return PS_OGRE;
    if (sheet >= 490 && sheet <= 501) return PS_GENERAL;
    if ((sheet >= 505 && sheet <= 510) || sheet == 59 || sheet == RUSH_RODRICK_SHEET) return PS_HIGH;
    return f->least ? PS_BOSS : PS_NAMED;
}
/* From this level of the army on. */
static unsigned ps_least(unsigned k) {
    static const uint8_t from[PS_RANKS] = {0, 0, 0, RUSH_AURA_LEVEL, 45, 50, RUSH_LAST_LEVEL};
    return max((unsigned)rush_data.leads[k].least, (unsigned)from[ps_rank(k)]);
}
static int ps_boss(unsigned row) { const unsigned k = ps_lead(row); return k != ~0u && ps_rank(k) >= PS_BOSS; }
static unsigned ps_weight(unsigned row) {
    const RushFoe *f = rush_foe(row);
    const unsigned k = ps_lead(row), rank = k == ~0u ? PS_SOLDIER : ps_rank(k);
    const int beast = tr_role(f ? f->job : 1) == TR_BEAST;
    switch (rank) {
    case PS_SOLDIER: return beast ? 210 : 105;
    case PS_NAMED: return beast ? 220 : 125;
    case PS_BOSS: return 155;
    case PS_HIGH: return beast || (f && f->job > 234) ? 260 : 200;                    /* the great beasts; Rodrick and Dorgalua */
    case PS_GENERAL: return 300;
    default: return 500;
    }
}
static unsigned ps_strength(const RushCard *c) { unsigned n = 0; for (unsigned i = 0; i < c->foes && i < RUSH_FOES; ++i) n += ps_weight(c->foe_row[i]); return n; }
/* Of the army that belongs to this victory, against twelve of ours. */
static unsigned ps_line(unsigned victory) {
    unsigned s = PS_BASE << 8;
    for (unsigned v = PS_FROM; v < victory && s < PS_TOP << 8; ++v) s += s * PS_GROWS / 1000;
    return min(s >> 8, (unsigned)PS_TOP);
}
static int ps_on(void) { return rush.won + 1 >= PS_FROM; }
/* What the objectives pay follows it: 100 up to the first of these battles. */
static unsigned ps_pay(unsigned victory) { return victory <= PS_FROM ? 100 : ps_line(victory) * 100 / PS_BASE; }
/* How much stronger than usual for this victory, in percent. */
static unsigned ps_share(const RushCard *c, unsigned won) { return ps_strength(c) * 1200 / (ps_line(won + 1) * max((unsigned)c->bring, 1u)); }
/* Nobody is there twice, not even in another shape (Dorgalua, Nybeth, Leonar). */
static int ps_same(unsigned a, unsigned b) { return a == b || (re_u16(rush_data.leads[a].row) > 1 && re_u16(rush_data.leads[a].row) == re_u16(rush_data.leads[b].row)); }
/* So many of them against this many of ours: 14 to 16 against twelve, and only much later up to 18. More of them at once is the harshest step there is. */
static unsigned ps_number(unsigned bring) {
    const unsigned v = rush.won + 1, lo = v < 150 ? 14 : v < 200 ? 15 : v < 230 ? 16 : 18, hi = min(lo + 2, 18u);       /* against twelve */
    const unsigned a = max(bring, (bring * lo + 6) / 12), b = max(a, (bring * hi + 11) / 12);
    return min(a + rush_random(b - a + 1), (unsigned)RUSH_FOES);
}
/* They stand in formation more and more often. In a hundred. */
static unsigned ps_formed(unsigned usual) { return ps_on() ? min(usual + (rush.won + 1 - PS_FROM) / 3, 85u) : usual; }
#endif
