/* Class changes in a run. The game's own window does the work, with the game's own marks:
 * - The lists in rush-mode.dat open the human classes to every human with a name, and to each of
 *   them the class they came with (rush_rules). Classes below 80 need nothing else.
 * - Templars are classes 81 to 96, the sixteen human classes 1 to 16 in the Order's dress. They change
 *   among themselves with the ordinary marks, as in the Special Class Change mod.
 * - The upgraded soldiers (the user, 26 December 2026) are part of it like anybody else. The dark humans are the same
 *   sixteen classes once more, 111 to 126, and change among themselves with the ordinary marks. But for the Crimson Uhlan (120):
 *   no dark human but one of a kind, who takes the ordinary human classes and stays red in all of them. Everybody else of them
 *   has the classes of their people and beside these the one they came with. For that one: a mark the shops sell, of a class
 *   of their people. No shop has the marks of dragons and golems, so these are treated like people with a name.
 * - Since 29 December 2026 all upgraded soldiers stay what they are (the user): Change Class is grey for them, as the game has it for a
 *   dragon, with its own message. Everybody with a name goes on changing. The rules above for them are kept for the switch in
 *   rush-options.ini that brings it back: UpgradedClassChange=1 under [RushOptions], read when the game starts.
 * - The game hides a class that has no mark. A former boss's class uses the mark of the one it is most like.
 * - No shop sells those marks. Whoever has left a class of their own is given the one that leads back.
 * Outside a run every call goes straight on. Part of rush_mode.h; game thread only. */
#ifndef RUSH_MARKS_H
#define RUSH_MARKS_H
#include "rush_bc7.h"
enum { RM_FIRST = 81, RM_TEMPLARS = 16, RM_OWN = 51, RM_LICH = 17 };       /* classes 51 to 78: those of single people */
static int (*rush_next_fits)(const void *, int, const uint8_t *);
static void *rush_next_mark;
static int rm_templar(unsigned job) { return job - RM_FIRST < RM_TEMPLARS; }
/* The class whose mark also leads to this one. */
static unsigned rm_like(unsigned job) {
    if (rm_templar(job)) return job - 80;
    switch (job) {
    case 65: case 66: case 67: case 68: case 69: case 71: case 72: return 70;      /* Knight Commanders, Death Templar: the mark of the Knight Commander */
    case 73: return 54;                                                            /* Dark Bishop: Dark Priest */
    case 74: case 102: return 52;                                                  /* Assassin, Hanged Man: Ranger, all three are Vyce */
    case 75: return 59;                                                            /* Death Knight: White Knight */
    case RM_LICH: return 54;                                                       /* Nybeth: the Dark Priest's. The game has none for a Lich */
    case 97: case 126: return 61;                                                  /* Sorcerer, Witch King: Wicce */
    }
    return job;
}
/* The upgraded class somebody with this sheet belongs to, 0 for all others. The game has sheets of their own for each of these classes, so
 * the sheet tells it, whatever class they are in now. */
enum { RM_DARK = 111, RM_UHLAN = 120, RM_LICH_KING = 130, RM_VISION = 131, RM_LARGE = 151, RM_SHEETS = 512 };
static int rm_dark(unsigned job) { return job - RM_DARK < RM_TEMPLARS && job != RM_UHLAN; }
static int rm_dark_folk(unsigned own) { return rm_dark(own) || own == RM_LICH_KING || own == RM_VISION; }
static unsigned rm_upgraded(unsigned sheet) {
    static uint8_t of[RM_SHEETS];
    static const RushWho *made;
    if (made != rush_data.pool) {
        memset(of, 0, sizeof of);
        for (unsigned i = 0; i < rush_data.n_pool; ++i) if (!rush_data.pool[i].number && rush_data.pool[i].job >= RM_DARK && rush_data.pool[i].sheet < RM_SHEETS) of[rush_data.pool[i].sheet] = rush_data.pool[i].job;
        made = rush_data.pool;
    }
    return sheet < RM_SHEETS ? of[sheet] : 0;
}
/* The same for them. */
static unsigned rm_kin(unsigned job) {
    static const uint8_t folk[] = {1, RM_LICH_KING, 3, RM_VISION, 6, 129, 2, 132, 2, 133, 8, 134, 3, 135, 8, 136, 7, 137, 3, 138, 14, 139, 1, 140, 8, 151, 33, 152, 34, 155, 39, 156, 36};
    if (job - RM_DARK < RM_TEMPLARS) return job - RM_DARK + 1;
    for (unsigned i = 1; i < sizeof folk; i += 2) if (folk[i] == job) return folk[i + 1];
    return job;
}
/* May somebody of the upgraded class own, who is in the class now, take this one? Only their own again, if they left it before. */
static int rm_may(unsigned own, unsigned job, unsigned now) { return op.changes || job == own || job == now; }
/* The game asks this before it opens the class window, and for the menu: 0, or the number of the message why not. */
enum { RM_STAYS = 0x13d7 };                                  /* the game's own for those who have no other class */
static int (*rush_next_change)(const uint8_t *);
static int rush_change(const uint8_t *unit) {
    const int no = rush_next_change(unit);
    if (no || op.changes || !unit || !rush_run()) return no;
    const unsigned own = rm_upgraded(re_u16(unit));
    return own && unit[0x49] == own ? RM_STAYS : 0;
}
static unsigned rm_who;                                      /* the upgraded class of the one in the window */
static unsigned rush_mark(unsigned job) {
    unsigned (*mark)(unsigned) = (unsigned (*)(unsigned))rush_next_mark;
    if (!rush_run()) return mark(job);
    const unsigned like = rm_who ? rm_kin(job) : rm_like(job), id = mark(like) & 0xffff;
    return id || like != 12 || job == 12 ? id : mark(11);     /* the game has no mark for Rogues any more: that of the Ninjas */
}
/* The class this person joined with. It is always on their list: the game forgets it otherwise, see below. */
static int rm_came_as(unsigned sheet, unsigned job) {
    for (unsigned i = 0; i < rush_data.n_pool; ++i)
        if (rush_data.pool[i].job == job && rush_data.pool[i].sheet == sheet && rush_was_met(rush_data.pool[i].number)) return 1;
    return 0;
}
/* The figure beside a class in the window. The game has one for each class of its list, and none for a former boss's class.
 * Somebody with a sprite of their own keeps it in every class, so beside a class that belongs to single people stands that
 * very sprite: Vyce as the Hanged Man looks like Vyce as the Hanged Man. The same for Templars, and for the dark humans in
 * their own colours beside every class. An upgraded soldier who takes the ordinary classes (the Crimson Uhlan, the beast people) is
 * like somebody with a name (the user, 28 December 2026): the class's own figure beside each of them, although they keep their look. It is read from the player's game (rush_body.h) and
 * cut the way the game has cut its own figures: 68 by 128 dots, 32 left of the foot and 108 above it. Whoever is wider has 96 dots,
 * and the large beasts are made smaller until they fit.
 * The window keeps the number of a picture in one byte, and the game's end at 110. Those from RM_FIGURES on are ours. */
enum { RM_FIGURES = 112, RM_KEPT = 140, RM_SLIM = 68, RM_WIDE = 96, RM_HIGH = 128 };
static struct { unsigned n; struct { uint32_t look; uint8_t plain; CoopTexture art; } one[RM_KEPT]; } rm_figures;      /* plain: the picture to fall back on */
static int (*rush_next_figure)(uint8_t *, const char *);
static int rm_figure(unsigned job, const uint8_t *unit, int picture) {
    const unsigned sheet = re_u16(unit), upgraded = rm_upgraded(sheet);
    if (picture < 0 || job >= rush_data.n_classes || sheet >= rush_data.n_sheets || (!upgraded && (job < RM_OWN || rush_own_look(job)))) return picture;
    const RushSheet *s = rush_data.sheets + sheet;
    const RushClass *k = rush_data.classes + job;
    const int common = upgraded && s->actor && job != upgraded;
    if (common && picture) return picture;                   /* 0: the game has none, for a dragon */
    unsigned actor = common ? 0 : s->actor, family = s->family, palette = s->palette;
    if (!actor) {                                            /* the look of the class, as on the field */
        if (!upgraded && !rm_templar(job)) return picture;
        actor = ((int (*)(const void *))COOP_ENGINE(0x333440))(unit) == 1 && k->female ? k->female : k->male;
        family = k->family;
        palette = k->palette;
        if (!actor) return picture;
    } else if (rm_templar(job)) return picture;
    if (palette == 255) palette = 0;
    const uint32_t look = actor | (uint32_t)family << 16 | (uint32_t)palette << 24;
    unsigned i = 0;
    while (i < rm_figures.n && rm_figures.one[i].look != look) ++i;
    if (i == RM_KEPT) return picture;
    if (i == rm_figures.n) rm_figures.one[rm_figures.n++].look = look;
    rm_figures.one[i].plain = (uint8_t)picture;
    rush_body(actor, family, palette, NULL);                 /* it is there already if the Rush screen shows this unit */
    return RM_FIGURES + (int)i;
}
/* px: room for RM_WIDE by RM_HIGH. Returns the width, 0 if there is no such sprite. */
static unsigned rm_figure_cut(uint32_t look, uint32_t *px) {
    const RushBody *b = NULL;
    int ready = 0;
    for (unsigned wait = 0; wait < 30 && !ready; ++wait) {
        if (wait) Sleep(10);
        b = rush_body(look & 0xffff, look >> 16 & 255, look >> 24, &ready);
    }
    if (!b) return 0;
    const RushPose *s = b->pose;
    const int wide = s->w > RM_SLIM - 4 ? RM_WIDE : RM_SLIM;
    memset(px, 0, (size_t)wide * RM_HIGH * sizeof *px);
    if (s->w <= RM_WIDE - 8 && s->h <= RM_HIGH - 8) {
        const int foot = wide == RM_WIDE ? 48 : 32;
        for (int y = 0; y < RM_HIGH; ++y)
            for (int x = 0; x < wide; ++x) {
                const int u = x - foot - s->x, v = y - 108 - s->y;
                if (u >= 0 && u < s->w && v >= 0 && v < s->h) px[y * wide + x] = b->colour[s->px[v * s->w + u]];
            }
        return (unsigned)wide;
    }
    /* each dot is the mean of what lies under it */
    const float by = max((float)s->w / (RM_WIDE - 8), (float)s->h / (RM_HIGH - 8));
    const int w = (int)((float)s->w / by), h = (int)((float)s->h / by), left = (RM_WIDE - w) / 2, top = 124 - h;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float x0 = (float)x * by, x1 = min(x0 + by, (float)s->w), y0 = (float)y * by, y1 = min(y0 + by, (float)s->h);
            float sum[4] = {0}, all = 0;
            for (int v = (int)y0; v < s->h && (float)v < y1; ++v)
                for (int u = (int)x0; u < s->w && (float)u < x1; ++u) {
                    const float part = (min((float)u + 1, x1) - max((float)u, x0)) * (min((float)v + 1, y1) - max((float)v, y0));
                    const uint32_t c = b->colour[s->px[v * s->w + u]];
                    const float ink = part * (float)(c >> 24);
                    for (int k = 0; k < 3; ++k) sum[k] += ink * (float)(c >> 8 * k & 255);
                    sum[3] += ink;
                    all += part;
                }
            if (sum[3] < 128 * all) continue;
            uint32_t out = 0xff000000u;
            for (int k = 0; k < 3; ++k) out |= (uint32_t)(sum[k] / sum[3] + 0.5f) << 8 * k;
            px[(top + y) * RM_WIDE + left + x] = out;
        }
    return RM_WIDE;
}
static CoopTexture *rm_figure_art(unsigned i) {
    enum { BYTES = (80 + RM_WIDE * RM_HIGH + 63) & ~63 };
    static _Alignas(16) uint8_t btx[RM_KEPT][BYTES];
    CoopTexture *art = &rm_figures.one[i].art;
    if (!art->ready) {
        static uint32_t px[RM_WIDE * RM_HIGH];
        const unsigned wide = rm_figure_cut(rm_figures.one[i].look, px);
        if (!wide) return NULL;
        const uint32_t header[] = {0x00787462, 0x103, wide | RM_HIGH << 16, wide * 4, 0x0100000d, 0x501, 80, 255, (80 + wide * RM_HIGH + 63) & ~63u, 52, 1, 68, 0};
        memcpy(btx[i], header, sizeof header);
        snprintf((char *)btx[i] + 52, 16, "rush_figure%02u", i);
        for (unsigned j = 0; j < RM_HIGH / 4; ++j) for (unsigned k = 0; k < wide / 4; ++k) rb_encode(btx[i] + 80 + (j * (wide / 4) + k) * 16, px + (size_t)j * 4 * wide + k * 4, wide);
    }
    return rush_load_image(art, btx[i]);
}
/* The window sets the figure of one row by its name, com_class00_unit and the number. */
static int rush_figure(uint8_t *widget, const char *name) {
    char plain[32];
    const unsigned n = rush_run() && !strncmp(name, "com_class00_unit", 16) ? (unsigned)atoi(name + 16) - RM_FIGURES : RM_KEPT;
    if (n < rm_figures.n) {
        const CoopTexture *art = rm_figure_art(n);
        if (art && rush_lend_picture(rv_ptr(widget + 8), art->id, 1)) return 1;
        snprintf(plain, sizeof plain, "com_class00_unit%04u_00", rm_figures.one[n].plain);
        name = plain;
    }
    return rush_next_figure(widget, name);
}
/* The game's own picture of a class for somebody of this race. */
static int rm_plain(unsigned job, const uint8_t *unit) {
    const EsTable jobs = es_table(0xd68338, 0xa5), sheets = es_table(0xd68340, 0x39);
    const unsigned sheet = re_u16(unit);
    if (!jobs.rows || !sheets.rows || job >= jobs.count || sheet >= sheets.count) return 0;
    const unsigned race = sheets.rows[sheet * sheets.stride + 0x39];
    const uint8_t picture = jobs.rows[job * jobs.stride + 0x98 + (race > 1 && race < 13 ? race : ((int (*)(const void *))COOP_ENGINE(0x333440))(unit) == 1)];
    return picture == 255 ? 0 : picture;
}
/* Is this class on the unit's list, and with which picture? -1: no. The game only lists classes that have been seen in
 * the army (0xCE5B00); it keeps no such note for Templars, nor one it would find again for a former boss's class. */
static int rm_fits(const void *seen, int job, const uint8_t *unit) {
    int (*fits)(const void *, int, const uint8_t *) = (void *)COOP_ENGINE(0x2c8140);
    if (job <= 0 || job > 255) return -1;
    static uint64_t every[80][2], single[80][2];                 /* seen as a man or woman of the ordinary list; as one person's class */
    if (!every[1][0]) for (unsigned i = 0; i < 80; ++i) { every[i][0] = 3; single[i][0] = ~0xffffull; }
    const unsigned own = unit[0x4e] & 0x40 ? 0 : rm_upgraded(re_u16(unit));
    if (own) {
        if (!rm_may(own, (unsigned)job, unit[0x49])) return -1;
        if ((unsigned)job == own || (rm_dark_folk(own) && rm_dark((unsigned)job))) return rm_plain(rm_kin((unsigned)job), unit);
        if (rm_dark_folk(own) || job >= 80) return -1;
        return fits(job < RM_OWN ? (const void *)every : seen, job, unit);
    }
    if (rm_templar((unsigned)job)) return rm_templar(unit[0x49]) ? rm_plain((unsigned)job - 80, unit) : -1;
    if (rm_templar(unit[0x49])) return -1;
    if (job == RM_LICH) return rm_came_as(re_u16(unit), RM_LICH) ? fits(every, job, unit) : -1;     /* it has a mark now, but only for him */
    if (job < 80) {
        const int usual = fits(seen, job, unit);
        return usual < 0 && job >= RM_OWN && rm_came_as(re_u16(unit), (unsigned)job) ? fits(single, job, unit) : usual;
    }
    const EsTable jobs = es_table(0xd68338, 0x9a), sheets = es_table(0xd68340, 0x39);
    const unsigned sheet = re_u16(unit);
    if (!jobs.rows || !sheets.rows || (unsigned)job >= jobs.count || sheet >= sheets.count || unit[0x4e] & 0x40) return -1;
    const uint8_t *row = jobs.rows + (size_t)job * jobs.stride;
    const unsigned set = sheets.rows[sheet * sheets.stride + 0x38];
    uint64_t may;
    memcpy(&may, row + 0x88, 8);
    if (!row[0x55] || !set || set > 63 || !(may >> set & 1)) return -1;
    const uint8_t picture = row[((int (*)(const void *))COOP_ENGINE(0x333440))(unit) == 1 ? 0x99 : 0x98];
    return picture == 255 ? 0 : picture;
}
static int rush_fits(const void *seen, int job, const uint8_t *unit) {
    rm_who = rush_run() ? rm_upgraded(re_u16(unit)) : 0;
    return rush_run() ? rm_figure((unsigned)job, unit, rm_fits(seen, job, unit)) : rush_next_fits(seen, job, unit);
}
/* The marks that lead back: one for everybody who is not in the class they came with. */
typedef struct { unsigned mark, n; } RmNeed;
static unsigned rm_need(RmNeed need[24], unsigned kinds, unsigned mark) {
    unsigned at = 0;
    while (at < kinds && need[at].mark != mark) ++at;
    if (!mark || at == 24) return kinds;
    if (at == kinds) { need[kinds].mark = mark; need[kinds++].n = 0; }
    ++need[at].n;
    return kinds;
}
static void rush_marks_back(void) {
    RmNeed need[24];
    unsigned kinds = 0;
    rm_who = 0;
    for (unsigned i = 0; i <= rush_data.n_pool; ++i) {
        const RushWho *w = i < rush_data.n_pool ? rush_data.pool + i : NULL;       /* the last turn: Punkinstopheles, the singing pumpkinhead */
        if (w && !rush_was_met(w->number)) continue;
        const unsigned job = w ? w->job : 62, like = rm_like(job);
        if (like < RM_OWN) continue;                           /* its mark is in the shops */
        if (!w && !(rush_met()->punkin >> (RUSH_SONG - RUSH_PUNKIN) & 1)) continue;
        int away = 0, there = 0;
        for (unsigned p = 0; p < RUSH_PLACES; ++p) {
            const uint8_t *soldier = mm_base + RUSH_ARMY + p * RUSH_SOLDIER, *ch = soldier + 0x40;
            const unsigned sheet = re_u16(ch);
            if (!soldier[0] || (w ? sheet != w->sheet : sheet < 207 || sheet > 210)) continue;
            int other = 0;                                     /* another version of the same person, in the class that one came with */
            for (unsigned k = 0; w && k < rush_data.n_pool; ++k) other |= rush_data.pool[k].sheet == sheet && rush_was_met(rush_data.pool[k].number) && rush_data.pool[k].job == ch[0x49];
            if (ch[0x49] == job) there = 1;
            else if (!other) away = 1;
        }
        kinds = rm_need(need, kinds, away && !there ? rush_mark(job) & 0xffff : 0);
    }
    for (unsigned p = 0; p < RUSH_PLACES; ++p) {               /* dragons and golems of the upgraded kind */
        const uint8_t *soldier = mm_base + RUSH_ARMY + p * RUSH_SOLDIER, *ch = soldier + 0x40;
        const unsigned own = soldier[0] ? rm_upgraded(re_u16(ch)) : 0;
        if (own < RM_LARGE || ch[0x49] == own || rm_kin(own) == own) continue;
        rm_who = own;
        kinds = rm_need(need, kinds, rush_mark(own) & 0xffff);
        rm_who = 0;
    }
    for (unsigned i = 0; i < kinds; ++i) {
        const unsigned have = rg_owned(need[i].mark);
        if (have >= need[i].n) continue;
        rg_give(need[i].mark, need[i].n - have);
        rush_log("Rush: %u of mark %u given, so that somebody can return to a class of their own.", need[i].n - have, need[i].mark);
    }
}
/* The window goes through classes 1 to 79. Now 1 to 255; what does not fit is left out as before. The list has room for
 * 81 rows, and nobody has more than two dozen. Nothing to do where the Special Class Change mod has done it already. */
static int rush_all_classes(uint8_t **relay) {
    static const uint8_t before[9] = {0x83, 0xfe, 0x50, 0x0f, 0x8c, 0x6e, 0xff, 0xff, 0xff};
    uint8_t *site = mm_base + 0x521ac9, *r = *relay, patch[9] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
    if (mpm_installed) return 1;
    if (memcmp(site, before, 9)) return 0;
    const uint8_t code[17] = {0x81, 0xfe, 0, 1, 0, 0, 0x0f, 0x8c, 0, 0, 0, 0, 0xe9, 0, 0, 0, 0};      /* cmp esi, 256; jl back; jmp on */
    memcpy(r, code, sizeof code);
    mpm_rel32(r + 8, mm_base + 0x521a40);
    mpm_rel32(r + 13, mm_base + 0x521ad2);

    const intptr_t jump = r - (site + 5);
    if (jump < INT32_MIN || jump > INT32_MAX) return 0;
    const int32_t delta = (int32_t)jump;
    memcpy(patch + 1, &delta, 4);
    *relay = r + 32;
    FlushInstructionCache(GetCurrentProcess(), r, 32);
    return mm_write(site, patch, 9);
}
#endif
