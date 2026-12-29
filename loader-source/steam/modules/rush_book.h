/* The book of the player's own army, for People in the Warren Report: who has ever been in it, what they have done, and how it ended
 * (the user, 27 December 2026). People looks like the page of the rivals then (rival_report.h, rw_muster).
 *
 * A soldier has one page from the day they join, known by pw_key() as long as they are with the army; the page stays when they have
 * fallen or gone. Slain means what the game's own records mean by it: the blow that takes the last HP. Whoever goes down through poison or
 * a fall was not slain by anybody. Strangers whom the Palace lends for a battle have no page.
 *
 * In the save: at the end of PdHall. A save from before has no book; it begins with the army it finds, and with the graves.
 * Part of rush_hall.h, behind everything the pages ask for. Game thread only. */
#ifndef RUSH_BOOK_H
#define RUSH_BOOK_H
enum { PB_HERE, PB_FELL, PB_LEFT };                          /* what became of them */
enum { PB_FOUGHT = 1, PB_DOWN = 2, PB_OLD = 4 };             /* counted for this battle; lies on the ground; was there before the book */
#define PB_BR "\xef\xa3\xbf\x80"
static PbPage *pb_page(uint32_t who) {
    for (unsigned i = 0; who && i < PB_PAGES; ++i) if (pd.book.page[i].who == who && pd.book.page[i].fate == PB_HERE) return pd.book.page + i;
    return NULL;
}
/* The page of a unit in the battle. */
static PbPage *pb_unit(const uint8_t *u) {
    const uint8_t *ch = u + VS_CHARACTER;
    return ch[0x50] == 1 && le_guest(ch) < 0 ? pb_page(pw_key(ch)) : NULL;
}
/* An empty page. When all are used, the one of whoever has been gone the longest. */
static PbPage *pb_new(void) {
    unsigned at = PB_PAGES;
    for (unsigned i = 0; i < PB_PAGES && at == PB_PAGES; ++i) if (!pd.book.page[i].who) at = i;
    if (at == PB_PAGES) {
        for (at = 0; at < PB_PAGES && pd.book.page[at].fate == PB_HERE; ++at) {}
        if (at == PB_PAGES) return NULL;
        memmove(pd.book.page + at, pd.book.page + at + 1, (PB_PAGES - 1 - at) * sizeof *pd.book.page);
        at = PB_PAGES - 1;
    }
    memset(pd.book.page + at, 0, sizeof *pd.book.page);
    return pd.book.page + at;
}
static void pb_more(uint16_t *n) { if (*n < 9999) ++*n; }
static void pb_name(char out[32], const wchar_t *name) { if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, out, 32, NULL, NULL)) out[31] = 0; }
static unsigned pb_battle(unsigned more) { return min(rush.battles + more, 9999u); }
static void pb_close(PbPage *p, unsigned fate, unsigned battle) {
    p->fate = (uint8_t)fate;
    p->ended = (uint16_t)battle;
    p->ended_site = pd.book.site;
    if (fate != PB_FELL) p->by[0] = 0;
}
/* Those who had fallen before there was a book: what the graves know. */
static void pb_graves(void) {
    for (unsigned i = 0; i < min(pd.graves, PD_GRAVES); ++i) {
        const PdGrave *g = pd.grave + i;
        PbPage *p = g->what == PD_SOLDIER && g->job && g->job < rush_data.n_classes && g->sheet < rush_data.n_sheets ? pb_new() : NULL;
        if (!p) continue;
        const RushSheet *s = rush_data.sheets + g->sheet;
        const RushClass *k = rush_data.classes + g->job;
        const int own = s->actor && !rush_own_look(g->job);
        p->who = g->who; p->job = g->job; p->level = g->level; p->element = g->element; p->sex = g->sex == 1;
        p->actor = own ? s->actor : p->sex && k->female ? k->female : k->male;
        p->family = own ? s->family : k->family;
        p->palette = own ? s->palette : k->palette;
        if (p->palette == 255) p->palette = 0;
        memcpy(p->name, g->name, 31);
        memcpy(p->trait, g->trait, PW_PLACES);
        p->flags = PB_OLD;
        p->fate = PB_FELL;
        p->ended = g->battle;
    }
}
/* The army as it is now goes into the book. lost: a battle is over, and whoever is missing has fallen in it. */
static void pb_sync(int lost) {
    RushUnit unit[RUSH_UNITS];
    uint8_t jobs[256];
    unsigned shown, level;
    uint32_t here[RUSH_UNITS] = {0};
    if (!rush_run() || le_keep.on || !rush_read_army(unit, &shown, &level, jobs) || !shown) return;
    const int begins = !pd.book.kept, old = begins && rush.battles;
    if (begins) {
        memset(&pd.book, 0, sizeof pd.book);
        pd.book.kept = (uint16_t)(pb_battle(1));
        if (old) pb_graves();
    }
    for (unsigned i = 0; i < shown; ++i) {
        const RushUnit *u = unit + i;
        const uint8_t *ch = pw_soldier(u->place);
        if (!ch || le_guest(ch) >= 0) continue;
        here[i] = pw_key(ch);
        PbPage *p = pb_page(here[i]);
        if (!p) {
            p = pb_new();
            if (!p) continue;
            p->who = here[i];
            p->joined = (uint16_t)pb_battle(0);
            p->joined_site = p->joined ? pd.book.site : 0;
            if (old) p->flags = PB_OLD;
        }
        p->actor = u->actor; p->family = u->family; p->palette = u->palette; p->face = u->face;
        p->job = u->job; p->level = u->level; p->sex = u->sex; p->element = u->element;
        pb_name(p->name, u->name);
        const uint8_t *worn = pw_worn(ch);
        for (unsigned k = 0; k < PW_PLACES; ++k) p->trait[k] = worn ? worn[k] : 0;
    }
    for (unsigned i = 0; i < PB_PAGES; ++i) {
        PbPage *p = pd.book.page + i;
        if (!p->who || p->fate != PB_HERE) continue;
        int stays = 0;
        for (unsigned k = 0; k < shown; ++k) stays |= here[k] == p->who;
        if (!stays) pb_close(p, lost ? PB_FELL : PB_LEFT, pb_battle(lost != 0));
    }
    if (begins) rush_log("Rush: the book of the army is kept from battle %u on.", pd.book.kept);
}
static void pb_leave(uint32_t who) { PbPage *p = pb_page(who); if (p) pb_close(p, PB_LEFT, pb_battle(0)); }
/* Around a battle, and before each of its turns. */
static void pb_begin(void) {
    if (!rush_run()) return;
    pb_sync(0);
    memset(pd.book.down, 0, sizeof pd.book.down);
    for (unsigned i = 0; i < PB_PAGES; ++i) { pd.book.page[i].now = 0; pd.book.page[i].flags &= PB_OLD; if (!pd.book.page[i].fate) pd.book.page[i].by[0] = 0; }
}
static void pb_turn(uint8_t *battle) {
    const uint8_t *pool = battle && rush_run() ? rv_units(battle) : NULL;
    if (!pool) return;
    if (!pd.book.kept) pb_sync(0);                           /* a battle out of a save from before the book */
    pd.book.site = (uint16_t)rr_map_site();
    for (unsigned i = 0; i < battle_capacity_unit_count() && i < 256; ++i) {
        const uint8_t *u = pool + i * VS_UNIT_STRIDE;
        if (!u[0x10] || u[VS_UNIT_SLOT] != i) continue;
        const int stands = rv_u16(u + 0x148) != 0;
        PbPage *p = pb_unit(u);
        if (stands) pd.book.down[i / 32] &= ~(1u << (i & 31));     /* somebody new in this place, or back on their feet */
        if (!p) continue;
        if (!(p->flags & PB_FOUGHT)) { p->flags |= PB_FOUGHT; pb_more(&p->battles); }
        if (stands) { p->flags &= (uint8_t)~PB_DOWN; continue; }
        if (p->flags & PB_DOWN) continue;
        p->flags |= PB_DOWN;                                 /* not by anybody's hand */
        p->by[0] = 0;
        pb_more(&p->downed);
    }
}
/* HP were lost in the real battle, by the hand of somebody else. */
static void pb_blow(const uint8_t *target, const uint8_t *actor) {
    if (!rush_run() || rv_u16(target + 0x148)) return;
    PbPage *hit = pb_unit(target), *by = pb_unit(actor);
    if (hit) {
        if (hit->flags & PB_DOWN) return;
        hit->flags |= PB_DOWN;
        pb_more(&hit->downed);
        const char *name = ((const char *(*)(const void *))COOP_ENGINE(0x332e10))(actor + VS_CHARACTER);
        hit->by[0] = 0;
        if (name && mm_readable(name, 1)) rh_copy(hit->by, sizeof hit->by, name);
        return;
    }
    const unsigned slot = target[VS_UNIT_SLOT];
    if (!by || target[VS_CHARACTER + 0x50] == 1 || pd.book.down[slot / 32] >> (slot & 31) & 1) return;
    pd.book.down[slot / 32] |= 1u << (slot & 31);
    pb_more(&by->slain);
    pb_more(&by->now);
    by->best = max(by->best, by->now);
    if (rv_member(target + VS_CHARACTER)) pb_more(&by->rivals);
}
static void pb_over(void) {
    pb_sync(1);
    unsigned here = 0, gone = 0, slain = 0;
    for (unsigned i = 0; i < PB_PAGES; ++i) {
        PbPage *p = pd.book.page + i;
        if (!p->who) continue;
        here += p->fate == PB_HERE; gone += p->fate != PB_HERE; slain += p->now;
        p->now = 0;
        p->flags &= PB_OLD;
    }
    if (rush_run()) rush_log("Rush: the book of the army: %u with us, %u gone, %u enemies slain in this battle.", here, gone, slain);
}

/* ---- the page ---- */
static void pb_words(char *out, size_t size, const wchar_t *text) {
    size_t n = 0;
    for (; text && text[n] && n + 1 < size; ++n) out[n] = text[n] < 128 ? (char)text[n] : 39;
    out[n] = 0;
}
/* Where and when, as far as it is known. */
static void pb_where(RhWriter *w, const char *site, unsigned at, const char *when, unsigned battle) {
    if (at >= RV_SITE) rh_add(w, " %s %s,", site, rr_place(at));
    if (battle) rh_add(w, " %s battle %u", when, battle);
}
static void pb_write(RwAccount *a, const PbPage *p) {
    static const char *const status[] = {"With the Order", "Deceased", "Departed"};
    static const char *const few[] = {"Three", "Four", "Five", "Six", "Seven", "Eight", "Nine"};
    char job[48], label[96], line[128];
    const int here = p->fate == PB_HERE;
    memset(a, 0, sizeof *a);
    pb_words(job, sizeof job, p->sex ? rush_data.names[p->job].her : rush_data.names[p->job].one);
    snprintf(a->name, sizeof a->name, "%s", p->name);
    snprintf(a->label, sizeof a->label, here ? "%s, %s" : "%s, %s   (%s)", p->name, job, status[p->fate]);
    RhWriter w = {.out = a->account, .left = sizeof a->account};
    /* How they came. */
    if (p->flags & PB_OLD) rh_add(&w, here ? "%s was with the Order before these rolls were begun." : "%s was with the Order in the days before these rolls.", p->name);
    else if (!p->joined) rh_add(&w, here ? "%s has marched with the Order since the first day." : "%s marched with the Order from the first day.", p->name);
    else { rh_add(&w, "%s joined the Order", p->name); pb_where(&w, "at", p->joined_site, "after", p->joined); rh_add(&w, "."); }
    /* What they have done that others will speak of. */
    if (p->best >= 3 && p->best < 10) rh_add(&w, " %s of our enemies fell to %s in a single battle.", few[p->best - 3], p->name);
    else if (p->best >= 10) rh_add(&w, " As many as %u of our enemies fell to %s in a single battle.", p->best, p->name);
    else if (here && !p->battles) rh_add(&w, " %s has yet to take the field.", p->name);
    /* How it ended. */
    if (p->fate == PB_FELL) {
        rh_add(&w, PB_BR PB_BR "%s fell", p->name);
        pb_where(&w, "at", p->ended_site, "in", p->ended);
        if (p->by[0]) rh_add(&w, ", struck down by %s", p->by);
        rh_add(&w, ". Such was the price of our cause.");
    } else if (p->fate == PB_LEFT) {
        rh_add(&w, PB_BR PB_BR "%s took leave of the Order", p->name);
        if (p->ended) rh_add(&w, " after battle %u", p->ended);
        rh_add(&w, ".");
    }
    rh_add(&w, PB_BR PB_BR "%s   Lv. %u   %s", job, p->level, status[p->fate]);
    if (p->flags & PB_OLD && !here && !p->battles) rh_add(&w, PB_BR PB_BR "No record was kept of the battles fought.");
    else {
        rh_add(&w, PB_BR PB_BR "Battles   %u" PB_BR "Enemies slain   %u", p->battles, p->slain);
        if (p->rivals || rv_rules.random) rh_add(&w, PB_BR "Rivals slain   %u", p->rivals);
        rh_add(&w, PB_BR "Most slain in one battle   %u" PB_BR "Incapacitated   %u", p->best, p->downed);
        if (p->flags & PB_OLD) rh_add(&w, PB_BR "(counted from battle %u on)", pd.book.kept);
    }
    if (p->fate == PB_LEFT) return;                          /* their traits stayed with us */
    unsigned n = 0;
    rh_add(&w, PB_BR PB_BR "Traits");
    for (unsigned k = 0; k < PW_PLACES; ++k) {
        const RushTrait *t = rush_trait(p->trait[k]);
        if (!t) continue;
        pb_words(label, sizeof label, t->name);
        pb_words(line, sizeof line, t->line);
        rh_add(&w, PB_BR "%s (%s)", label, line);
        ++n;
    }
    if (!n) rh_add(&w, PB_BR "None");
}
/* rival_report.h asks for the whole list: the army in its order, then whoever left, and the fallen last. */
static unsigned pb_muster(RwAccount *book, RwBody *who, unsigned most) {
    unsigned n = 0;
    if (!rush_run() || !rr.on) return 0;
    pb_sync(0);
    for (unsigned k = 0; k < 3; ++k) {
        static const uint8_t order[] = {PB_HERE, PB_LEFT, PB_FELL};
        for (unsigned place = 0; place < (k ? 1u : RUSH_PLACES); ++place)
            for (unsigned i = 0; i < PB_PAGES && n < most; ++i) {
                const PbPage *p = pd.book.page + i;
                if (!p->who || p->fate != order[k] || (!k && p->who >> 24 != place + 1) || p->job >= rush_data.n_classes) continue;
                pb_write(book + n, p);
                who[n++] = (RwBody){.actor = p->actor, .portrait = p->face, .family = p->family, .colour = p->palette, .down = p->fate == PB_FELL};
            }
    }
    return n;
}
static void pb_install(void) { rw_muster = pb_muster; }
#undef PB_BR
#endif
