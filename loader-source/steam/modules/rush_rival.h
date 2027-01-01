/* Rivals of Valeria in a run. The mod itself (rivals.c) does the work: who comes back, with which traits, companions,
 * late arrivals and escapes. Rush gives it what the editor otherwise prepares for one project's battles:
 * - the places in the starting layout that was rolled (rush-mode.dat; the heights come from the player's map),
 * - the rows companions are made from (out of the game's own battles),
 * - the RIVAL badge, the mod's own picture.
 * The chances are those of "Rivals Everywhere" in the editor, whatever the story uses. A run's rivals are kept in
 * its own saves. Part of rush_run.h; game thread only. */
#ifndef RUSH_RIVAL_H
#define RUSH_RIVAL_H
enum { RUSH_CALM = 3 };                                      /* battles against one or two: an enemy may be remembered, nobody returns */
static struct {
    int ready, on, story;                                    /* the mod is in place; a run uses it; the story does too */
    RvRules usual, run;
    unsigned site;                                           /* where this battle is, as the report counts */
    unsigned height_of;                                      /* map id + 1 */
    uint8_t height[1024];
    CoopTexture badge;
    uint8_t (*donors)[RV_ROW];                               /* the companions' rows, armed for this battle */
} rr;
static int rush_lend_picture(uint8_t *image, int id, int owned);
static CoopTexture *rush_load_image(CoopTexture *art, uint8_t *btx);
static void bx_start(void);
static const RushSpot *rr_spot(unsigned stage) {
    if (stage != RUSH_STAGE || !rush.phase || rush.battle.start >= rush_data.n_starts || rush.battle.map >= rush_data.n_maps) return NULL;
    const RushSpot *s = rush_data.rival_spots + rush.battle.start;
    return s->n[0] ? s : NULL;
}
/* A group in few bytes: the leader's tile (10 bits), how many others (3), the step it takes to get there (2), whether pairs
 * follow (1); the others as distances from the leader; the pairs. */
static unsigned rr_unpack(const RushSpot *s, RvGroup *out) {
    const uint8_t *p = rush_data.rival_groups + s->at, *end = p + s->bytes;
    unsigned all = 0;
    for (unsigned i = 0; i < RA_MODES; ++i) all += s->n[i];
    if (!all || all > RA_LIMIT || (size_t)s->at + s->bytes > rush_data.n_rival_bytes) return 0;
    memset(out, 0, all * sizeof *out);
    for (unsigned i = 0; i < all; ++i) {
        if (end - p < 2) return 0;
        const unsigned head = p[0] | p[1] << 8, more = head >> 10 & 7, x = head & 31, y = head >> 5 & 31;
        RvGroup *g = out + i;
        p += 2;
        if (end - p < (ptrdiff_t)(more + (head >> 15))) return 0;
        g->cells[0] = head & 1023;
        g->count = (uint8_t)(more + 1);
        g->step = head >> 13 & 3;
        for (unsigned k = 1; k <= more; ++k, ++p) {
            const int a = (int)x + (*p & 15) - 8, b = (int)y + (*p >> 4) - 8;
            if (a < 0 || a > 31 || b < 0 || b > 31) return 0;
            g->cells[k] = (uint16_t)(a + 32 * b);
        }
        if (!(head >> 15)) continue;
        g->pairs = *p++;
        if (g->pairs > 8 || end - p < g->pairs) return 0;
        memcpy(g->choice, p, g->pairs);
        p += g->pairs;
    }
    return p == end ? all : 0;
}
/* The places were worked out with nobody else there. The enemies of a card stand anywhere, so the groups in their way are left out; n: how
 * many of each kind are left. If that is not one to begin with, there is no place for rivals in this battle. */
static int ev_spot(const RushCard *card);
/* A free leader stays eligible even if one optional flank is occupied.
 * Append the recovered groups after the old ones so the saved group and
 * partner indices keep their meaning. No late/wave placements here. */
/* Require both the Rush standing mask and the Rival compiler's dry,
 * obstacle/event/door-free ground. Keep off all twelve deployment slots
 * and their approach. rr_spread only takes connected, single-height steps
 * from a verified opening position. ra_allowed checks live lanes again. */
static int rr_flank(const RushCard *card, unsigned c) {
    const RushStart *st = rush_data.starts + card->start;
    const unsigned bit = 1u << (c & 7);
    if (!(rush_data.stand[128*card->map+(c>>3)] & bit) ||
        !(rush_data.rival_walk[256*card->map+(c>>3)] & bit) ||
        ra_gap(c, st->x + 32u*st->y) < 6) return 0;
    for (unsigned i = 0; i < 12; ++i) {
        uint8_t pos[2];
        ry_place(st, i, pos);
        if (pos[0] < 32 && pos[1] < 32 && ra_gap(c,pos[0] + 32u*pos[1]) < 4) return 0;
    }
    return 1;
}
static void rr_spread(RvGroup *g, const uint8_t *safe, const uint8_t *height) {
    uint16_t q[32] = {g->cells[0]};
    unsigned from = 0, end = 1;
    for (unsigned step = 1; step <= 3 && g->count < 8; ++step) {
        for (unsigned stop = end; from < stop && g->count < 8; ++from) {
            unsigned c = q[from];
            for (unsigned dir = 0; dir < 4 && g->count < 8; ++dir) {
                unsigned t = c + ra_delta[dir];
                if (t >= 1024 || !safe[t] || ra_gap(c,t) != 1 ||
                    abs((int)height[t] - (int)height[c]) > 1) continue;
                unsigned k = 0;
                while (k < end && q[k] != t) ++k;
                if (k < end || end == 32) continue;
                q[end++] = (uint16_t)t;
                for (k = 1; k < g->count && g->cells[k] != t; ++k) {}
                if (k == g->count) g->cells[g->count++] = (uint16_t)t;
            }
        }
    }
    for (unsigned b = 2; b < g->count && g->pairs < 8; ++b)
        for (unsigned a = 1; a < b && g->pairs < 8; ++a) {
            unsigned u = a-1 + 16*(b-1), v = b-1 + 16*(a-1), i = 0;
            while (i < g->pairs && g->choice[i] != u && g->choice[i] != v) ++i;
            if (i == g->pairs) g->choice[g->pairs++] = (uint8_t)u;
        }
}
static unsigned rr_groups_for(const RushCard *card, const RushSpot *s, RvGroup *out, uint8_t n[RA_MODES], int reunion) {
    const unsigned all = rr_unpack(s, out);
    const int third = ev_spot(card);
    unsigned from = 0, to = 0, extra = 0;
    uint8_t busy[1024] = {0}, safe[1024] = {0};
    RvGroup spare[8];
    memset(n, 0, RA_MODES);
    if (!all || s->n[0] > 8) return 0;
    if ((unsigned)third < 1024) busy[third] = 1;
    for (unsigned i = 0; i < card->foes; ++i) {
        unsigned c = card->foe_tile[i][0] + 32u * card->foe_tile[i][1];
        if (c < 1024) busy[c] = 1;
    }
    for (unsigned k = 0; k < RA_MODES; ++k) {
        for (const unsigned stop = from + s->n[k]; from < stop; ++from) {
            const RvGroup *g = out + from;
            int free_ = 1;
            for (unsigned c = 0; c < g->count; ++c) {
                if (busy[g->cells[c]]) free_ = 0;
                else if (reunion && !k) safe[g->cells[c]] = 1;
            }
            if (!free_) {
                if (reunion && !k && !busy[g->cells[0]]) {
                    RvGroup *t = spare + extra++;
                    *t = (RvGroup){.step=g->step};
                    for (unsigned c = 0; c < g->count; ++c)
                        if (!busy[g->cells[c]]) t->cells[t->count++] = g->cells[c];
                }
                continue;
            }
            if (to != from) out[to] = *g;
            ++to; ++n[k];
        }
        if (k || !reunion) continue;
        const uint8_t *height = rr_height_of(rush_data.maps + card->map);
        if (!height) return 0;
        if (to && rush_data.stand && rush_data.rival_walk)
            for (unsigned c = 0; c < 1024; ++c)
                if (!busy[c] && !safe[c] && height[c] < 127 && rr_flank(card,c)) safe[c] = 1;
        for (unsigned i = 0; i < to; ++i) out[i].pad = (uint8_t)(out[i].count + 16*out[i].pairs);
        for (unsigned i = 0; i < extra; ++i) out[to++] = spare[i];
        for (unsigned i = 0; i < to; ++i) rr_spread(out+i, safe, height);
        /* A flank can also take the leader when the original leader cell
         * is in an enemy's lane. Reuse only connected safe positions. The
         * eight original group numbers always take precedence. */
        const unsigned original = to;
        const unsigned cap = min(8u,from + RA_LIMIT - all);
        if (cap > from) {
            memmove(out+cap,out+from,(all-from)*sizeof *out);
            from = cap;
        }
        for (unsigned j = 1; j < 8 && to < cap; ++j) {
            for (unsigned i = 0; i < original && to < cap; ++i) {
                if (j >= out[i].count) continue;
                const unsigned c = out[i].cells[j];
                unsigned a = 0;
                while (a < to && out[a].cells[0] != c) ++a;
                if (a < to || !safe[c]) continue;
                out[to] = (RvGroup){.cells={(uint16_t)c},.count=1,.step=out[i].step};
                rr_spread(out+to,safe,height);
                ++to;
            }
        }
        n[0] = (uint8_t)to;
    }
    return n[RA_OPEN] ? to : 0;
}
static unsigned rr_groups(const RushSpot *s, RvGroup *out, uint8_t n[RA_MODES]) {
    return rr_groups_for(&rush.battle, s, out, n, ra_leaders_first());
}
static unsigned ev_half(const RushCard *card);
/* Before the companion roll, reserve a little room for each returning
 * rival. Try complete groups jointly, just as the opening pass does. */
static int rr_fits(const RvGroup *g, unsigned n, unsigned want, unsigned width, uint8_t *busy, unsigned *budget) {
    if (!want) return 1;
    for (; n >= want; --n, ++g) {
        if (busy[g->cells[0]]) continue;
        unsigned count = width == 3 ? g->pairs : g->count-1;
        for (unsigned i = 0; i < count; ++i) {
            unsigned c[3];
            if (!*budget) return 0;
            --*budget;
            if (!ra_group(g,width,width == 3 ? i*2 : i,c) || busy[c[1]] || (width == 3 && busy[c[2]])) continue;
            for (unsigned j = 0; j < width; ++j) busy[c[j]] = 1;
            int ok = rr_fits(g+1, n-1, want-1, width, busy, budget);
            for (unsigned j = 0; j < width; ++j) busy[c[j]] = 0;
            if (ok) return 1;
        }
    }
    return 0;
}
static unsigned rr_space(const RushCard *card, const uint8_t (*party)[2], unsigned come, unsigned want, unsigned width) {
    static RvGroup g[RA_LIMIT];
    if (card->start >= rush_data.n_starts || card->map >= rush_data.n_maps || !rush_data.rival_spots) return 0;
    const RushSpot *s = rush_data.rival_spots + card->start;
    uint8_t have[RA_MODES], normal[12][2], busy[1024] = {0};
    if (!s->n[0] || !rr_groups_for(card, s, g, have, 1)) return 0;
    if (!party) { come = ry_party(NULL, card, normal); party = (const uint8_t (*)[2])normal; }
    const RushStart *st = rush_data.starts + card->start;
    const int third = ev_spot(card);
    for (unsigned j = 0; j < have[0]; ++j) for (unsigned v = 0; v < g[j].count; ++v) {
        const unsigned c = g[j].cells[v];
        if (busy[c]) continue;
        int free_ = third < 0 || ra_gap(c, (unsigned)third) >= 2;
        for (unsigned k = 0; k < come && free_; ++k)
            free_ = ra_gap(c, party[k][0] + 32u * party[k][1]) >= 2;
        for (unsigned k = 0; k < card->foes && free_; ++k) {
            if (card->what == EV_WAVES && k >= ev_half(card)) break;
            const uint8_t *at = card->foe_tile[k];
            const unsigned pos = at[0] + 32u * at[1];
            if (ra_gap(c, pos) != 1) continue;
            if (card->what == EV_THREE && k >= ev_half(card)) { free_ = 0; break; }
            unsigned axis = ry_toward(at[0], at[1], party, come, st->face) & 1 ? 32 : 1;
            free_ = c + axis != pos && pos + axis != c;
        }
        busy[c] = (uint8_t)!free_;
    }
    unsigned room = 0;
    for (unsigned j = 0; j < have[0] && room < want; ++j) {
        unsigned k = 0, c = g[j].cells[0];
        while (k < j && g[k].cells[0] != c) ++k;
        if (!busy[c] && k == j) ++room;
    }
    if (!room || width == 1) return room;
    unsigned score = 3 * room;
    for (unsigned size = 2; size <= width; ++size) {
        unsigned budget = 4096;
        if (!rr_fits(g,have[0],room,size,busy,&budget)) break;
        ++score;
    }
    return score;
}
static unsigned rr_heads(const RushCard *card, const uint8_t (*party)[2], unsigned come) {
    return rr_space(card, party, come, RV_PARTY, 1);
}
static unsigned rr_room(void) { return rr_heads(&rush.battle, NULL, 0); }
static unsigned rr_tiles(unsigned stage, uint8_t *tiles) {
    static RvGroup g[RA_LIMIT];
    const RushSpot *s = rr_spot(stage);
    unsigned n = 0;
    uint8_t have[RA_MODES];
    if (!s || !rr_groups(s, g, have)) return 0;
    for (unsigned k = 0; k < 8 && n < RV_PLACES; ++k)
        for (unsigned i = 0; i < have[RA_OPEN] && n < RV_PLACES; ++i) {
            if (k >= g[i].count) continue;
            const uint8_t at[2] = {g[i].cells[k] & 31, (uint8_t)(g[i].cells[k] >> 5)};
            unsigned j = 0;
            while (j < n && memcmp(tiles + 2 * j, at, 2)) ++j;
            if (j == n) memcpy(tiles + 2 * n++, at, 2);
        }
    return n;
}
/* How high each tile of the map is, from the map file itself. */
static int rr_heights_of(const RushMap *map, size_t most) {      /* most: they are at the front of the file, the pictures after them take the time */
    wchar_t path[64];
    swprintf(path, 64, L"Data\\bg\\%.23hs.dat", map->file);
    RiFile file, s = {0};
    file.p = rf_open_to(path, &file.n, most);
    if (file.p && file.n > 16 && !memcmp(file.p, "pakd", 4) && rf_u32(file.p + 8) < file.n) s = (RiFile){file.p + rf_u32(file.p + 8), min(file.n, max((size_t)rf_u32(file.p + 12), (size_t)rf_u32(file.p + 8))) - rf_u32(file.p + 8)};
    int ok = s.n > 0x60 && map->w <= 32 && map->h <= 32 && rf_u16(s.p + 0x56) == map->w && rf_u16(s.p + 0x58) == map->h;
    size_t at = ok ? (size_t)rf_u32(s.p + 0x28) + 16 : 0;
    memset(rr.height, 255, sizeof rr.height);
    for (unsigned y = 0; ok && y < map->h; ++y)
        for (unsigned x = 0; ok && x < map->w; ++x) {
            ok = at + 76 <= s.n && rf_u32(s.p + at) >= 76 && rf_u32(s.p + at) <= s.n - at;
            if (!ok) break;
            const unsigned z = rf_u16(s.p + at + 70);
            rr.height[x + 32 * y] = z < 127 ? (uint8_t)z : 255;
            at += rf_u32(s.p + at);
        }
    free(file.p);
    rr.height_of = ok ? map->id + 1u : 0;
    return ok;
}
static int rr_heights(const RushMap *map) { return rr.height_of == map->id + 1u || rr_heights_of(map, 256 << 10) || rr_heights_of(map, 0); }
static const uint8_t *rr_height_of(const RushMap *map) { return rr_heights(map) ? rr.height : NULL; }
static int rr_places(RvAtlas *out, unsigned stage, uint32_t sig, const uint8_t *rows, unsigned n) {
    const RushSpot *s = rr_spot(stage);
    if (!s || !rows || !n || n > 50) return 0;               /* no rows: a save from the middle of a battle that this session never set up */
    const RushMap *map = rush_data.maps + rush.battle.map;
    const uint8_t *walk = rush_data.rival_walk + 256 * rush.battle.map, *exits = walk + 128;
    if (!rr_heights(map)) { rush_log("Rush: the heights of map %u could not be read. No rivals here.", map->id); return 0; }
    uint8_t face[50];
    for (unsigned i = 0; i < n; ++i) face[i] = rows[i * RV_ROW + 12];
    out->magic = 0x31415652;
    out->stage = stage; out->sig = sig; out->face = rv_sum(face, n);
    out->map = out->alternate = map->id;
    out->width = map->w; out->height = map->h;
    for (unsigned c = 0; c < 1024; ++c)
        out->ground[c] = !(walk[c >> 3] >> (c & 7) & 1) || rr.height[c] == 255 ? 255 : (uint8_t)(rr.height[c] | (exits[c >> 3] >> (c & 7) & 1) << 7);
    return rr_groups(s, out->groups, out->n) != 0;
}
static int rr_donor(unsigned kind, uint8_t *row) {
    const unsigned at = kind < rush_data.n_rival_kinds ? rush_data.rival_kinds[kind] : 255;
    if (at >= rush_data.n_rival_donors || !rush_data.rival_rows || !rush_data.rival_rows[at][5]) return 0;
    memcpy(row, rr.donors ? rr.donors[at] : rush_data.rival_rows[at], RV_ROW);
    return 1;
}
static int rr_badge(uint8_t *widget) {
    enum { W = 128, H = 44, BYTES = (80 + W * H + 63) & ~63, RIVAL = 5 };
    static _Alignas(16) uint8_t btx[BYTES];
    if (!rush_data.badges) return 0;                         /* drawn while playing: rl_lettering */
    if (!rr.badge.ready) {
        const uint32_t header[] = {0x00787462, 0x103, W | H << 16, W * 4, 0x0100000d, 0x501, 80, 255, BYTES, 52, 1, 68, 0};
        memcpy(btx, header, sizeof header);
        strcpy((char *)btx + 52, "rush_rival");
        memcpy(btx + 80, rush_data.badges + RIVAL * W * H, W * H);
    }
    CoopTexture *art = rush_load_image(&rr.badge, btx);
    return art && rush_lend_picture(rv_ptr(widget + 8), art->id, 1);
}
static const RvOwn rr_own = {rr_tiles, rr_places, rr_donor, rr_badge};
/* For the Warren Report: a run fights every battle on the same stage, so its book counts the maps instead. The place is
 * written down when the battle begins; the card for the next one may be chosen before the last sighting is filed. */
static unsigned rr_site_of(unsigned map) {                   /* the book has numbers for maps 0 to 269; the four later ones use those of maps where nobody ever fights */
    static const uint16_t later[] = {281, 309, 311, 312};
    if (map < 270) return RV_SITE + map;
    for (unsigned i = 0; i < 4; ++i) if (later[i] == map) return RV_SITE + 90 + i;
    return RUSH_STAGE;
}
static unsigned rr_map_site(void) { return rush.phase && rush.battle.map < rush_data.n_maps ? rr_site_of(rush_data.maps[rush.battle.map].id) : RUSH_STAGE; }
static void rr_enter(int battle) { rr.site = battle ? rr_map_site() : 0; }
static unsigned rr_here(void) {
    if (!rr.site) {                                          /* a save from the middle of a battle */
        const unsigned at = rr_map_site();
        if (at == RUSH_STAGE) return at;
        rr.site = at;
    }
    return rr.site;
}
static const char *rr_place(unsigned n) {
    static char names[256][96];
    for (unsigned i = 0; n >= RV_SITE && i < rush_data.n_maps && i < 256; ++i) {
        const RushMap *m = rush_data.maps + i;
        if (rr_site_of(m->id) != n) continue;
        if (!names[i][0] && m->name[0] && !WideCharToMultiByte(CP_UTF8, 0, m->name, -1, names[i], sizeof names[i], NULL, NULL)) names[i][0] = 0;
        if (names[i][0]) return names[i];
    }
    return "an unrecorded battlefield";                      /* beaten before the book was kept */
}
static const RhSites rr_sites = {rr_enter, rr_here, rr_place};
/* Once, after every module is in place. Rivals can be off for the story: then the mod only wakes up for a run. */
static void rush_rivals_ready(int story) {
    bx_start();                              /* the faces of the Warren Report */
    rr.story = story != 0;
    rr.ready = rv_live && rush.ready && rush_data.rival_spots != NULL;
    rr.usual = rr.run = rv_rules;
    if (!rr.story) rv_live = 0;
    if (rush.ready) op_log();
    if (!rr.ready) return;
    /* Values nobody has set in a project: the editor's defaults (backend/rivals.py). */
    static const wchar_t *const key[] = {L"hiddenChance", L"pairStart", L"trioStart"};
    unsigned *const value[] = {&rr.run.hiddenChance, &rr.run.pairStart, &rr.run.trioStart};
    static const unsigned usual[] = {35, 8, 10};
    for (unsigned i = 0; i < 3; ++i) if (GetPrivateProfileIntW(L"Rivals", key[i], -1, rv_config) == (UINT)-1) *value[i] = usual[i];
    /* "Rivals Everywhere", as in web/js/app/rivals.js. */
    rr.run.story = rr.run.scaled = rr.run.returnChance = 95;
    rr.run.random = 100;
    rr.run.cast = RV_CAST; rr.run.extras = RV_PARTY;
    rr.run.doubleChance = 40; rr.run.thirdChance = 25;
    rr.run.gap = 0; rr.run.rest = 1; rr.run.recovery = 85;
    rr.run.catalog = 2; rr.run.test = 0;
    rush_log("Rush: rivals are ready for runs. For the story they are %s.", rr.story ? "on" : "off");
}
static int op_rivals_ready(void) { return rr.ready; }
/* What the player has chosen on the page of options (rush_options.h). "Often" stays a step below "Everywhere": somebody
 * comes to about six battles in ten instead of nine, seldom with others, and is not back at once. Off: nobody is met and
 * nobody new becomes a rival, but the mod stays awake, or the next save of the run would forget those it knows.
 * A run begins with few rivals and gets more of them (output/rush-mode/rivals-plan.md): how many it remembers at once, and
 * how many come together, go by the battles won. */
static const RvLoot lb_rivals;                              /* what they carry: rush_loot.h */
static void lb_reset(void), lb_turn(uint8_t *battle);
static unsigned rr_limit(unsigned won) {
    const unsigned k = won < 10 ? 0 : won < 25 ? 1 : 2;
    static const uint8_t most[2][3] = {{2, 3, 4}, {3, 5, 6}};
    return most[op.set[OP_WHERE] != 0][k];
}
static unsigned rr_together(unsigned won) { return op.set[OP_WHERE] ? won < 6 ? 1 : won < 20 ? 2 : RV_PARTY : won < 30 ? 1 : 2; }
static RvRules rr_rules(void) {
    RvRules r = rr.run;
    const unsigned won = rush.won;
    if (!op.set[OP_WHERE]) {
        r.story = r.scaled = r.random = 75;
        r.returnChance = 87;
        r.doubleChance = won < 30 ? 0 : won < 75 ? 15 : 25; r.thirdChance = 0;
        r.rest = 2; r.recovery = 75;
    } else {
        r.returnChance = 92;
        r.doubleChance = won < 10 ? 20 : won < 40 ? 45 : 60; r.thirdChance = 30;
    }
    rv_most = rr_limit(won);
    rv_solo = won < 10;
    if (!op.set[OP_RIVALS]) r.story = r.scaled = r.random = r.extras = r.returnChance = 0;
    return r;
}
static void rr_follow(void) { if (rr.on) rv_rules = rr_rules(); }
/* What the icon on the main screen tells of the book. Somebody new goes before news of somebody known. */
static unsigned rr_news(void) {
    unsigned mark = RN_NOBODY;
    if (!rr.on || !rh_enabled || !op.set[OP_RIVALS]) return RN_OFF;
    rh_file_sightings();                                     /* as the Warren Report does when it opens the book: whoever got away is in it */
    for (unsigned i = 0; i < rh_count; ++i) {
        if (!rh_entries[i].seen) return RN_NEW;
        mark = max(mark, rh_entries[i].seen == 2 ? (unsigned)RN_CHANGED : (unsigned)RN_READ);
    }
    return mark;
}
/* When the save files change over: a run's rivals and the story's never meet. */
static void rush_rivals_on(int on) {
    if (!rr.ready || rr.on == (on != 0)) return;
    rr.on = on != 0;
    rv_own = rr.on ? &rr_own : NULL;
    rh_sites = rr.on ? &rr_sites : NULL;
    rr.site = 0;
    rv_most = rv_solo = 0;
    rv_loot = rr.on ? &lb_rivals : NULL;
    lb_reset();
    rv_rules = rr.on ? rr_rules() : rr.usual;
    rv_live = rr.on || rr.story;
    rv_reset();
}
/* Nobody comes without a weapon skill: companions out of early battles, and enemies remembered before 23 December's fix. And nobody
 * waits for the player's orders: pumpkinheads remembered from Harvest Festival before 26 December's fix. */
static void rr_arm(void) {
    unsigned level = 1;
    for (unsigned i = 0; i < RUSH_PLACES; ++i) if (mm_base[RUSH_ARMY + i * RUSH_SOLDIER]) level = max(level, (unsigned)mm_base[RUSH_ARMY + i * RUSH_SOLDIER + 0x8a]);
    level = min(level, 50u);
    if (!rr.donors) rr.donors = malloc(rush_data.n_rival_donors * sizeof *rr.donors);
    for (unsigned i = 0; rr.donors && rush_data.rival_rows && i < rush_data.n_rival_donors; ++i) {
        uint8_t *row = rr.donors[i];
        memcpy(row, rush_data.rival_rows[i], RV_ROW);
        if (!row[5]) continue;
        rush_think(row, level);
        rd_arm(row, level);
        rd_ranks(row, level, 0);
    }
    for (unsigned i = 0; i < RV_CAST; ++i) {
        RvPerson *p = rv_cast.cast + i;
        if (!p->id) continue;
        rush_think(p->row, level);
        if (rd_skills(p->row) || !rd_learns(p->row[6])) continue;
        rd_arm(p->row, level);
        rd_ranks(p->row, level, 0);
    }
}
/* Whether anybody can leave this map on foot. */
static int rr_exits(const RushCard *card) {
    const uint8_t *edge = card->map < rush_data.n_maps ? rush_data.rival_walk + 256 * card->map + 128 : NULL;
    for (unsigned i = 0; edge && i < 128; ++i) if (edge[i]) return 1;
    return 0;
}
/* Before a battle: one rival at most on the smallest maps, two on the middle ones, three on the large ones. Where there is a way out,
 * two in three of those who can choose take it instead of their Shift Stone. */
static void rush_rivals(const RushCard *card) {
    if (!rr.on) return;
    rv_rules = rr_rules();
    lb_reset();
    if (!card) return;
    rr_arm();
    if (rush.won < RUSH_CALM || !op.set[OP_RIVALS]) rv_rules.extras = rv_rules.returnChance = 0;
    else rv_rules.extras = min(rush_data.starts[card->start].size % 3u + 1u, rr_together(rush.won));
    if (rv_rules.shiftChance && rr_exits(card)) rv_rules.shiftChance = 33;
}
#endif
