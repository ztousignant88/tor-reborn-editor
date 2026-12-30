/* "Which classes can use this?": the pages of small faces in the game's window about an item, a spell or a skill.
 * The game lists the classes 1 to 79 that have been in the army, each with a face of its own. It has no such face for the classes
 * of its bosses, and none of the classes from 80 on is ever listed: Templars, the dark humans, the upgraded monsters.
 * But it has a small face of every one of these units, for its lists of units, and both sets are loaded together when the
 * game starts. So in a run (the user, 26 December 2026: "there needs to be one for each"):
 * - every class somebody of the army is in, or could change to with a mark in the bag, is on the list as well;
 * - a class without a face of its own shows that of the one who is in it, asked for by name like any other picture of the game;
 * - the list is cut into as many pages as it takes. That part is the Special Class Change mod's (info_pages_core.h).
 * Who can use a thing is still the game's own answer. Outside a run every call goes straight on.
 * One person has no small face in the game in two of his colours: Leonar. His is cut out of his sprite, see el_unit_face.
 * Part of rush_mode.h; game thread only. */
#ifndef RUSH_ELIGIBLE_H
#define RUSH_ELIGIBLE_H
enum { EL_WINDOW = 0xc78, EL_ROWS = 0x790, EL_COUNT = 0xa9e, EL_ROOM = 0xa9c, EL_LARGE = 0xaa1, EL_MODE = 0xaa4, EL_PAGE = 0xaa5, EL_PAGES = 0xaa6, EL_TYPES = 0xaa7,
       EL_KEEP = 500, EL_FACES = 8, EL_DOTS = 64 };
static struct {
    uint64_t at;                                             /* when the list was made; the pages are asked for several times in a row */
    const void *run, *window;
    unsigned n;
    uint16_t usual;                                          /* how many of them are the game's own */
    uint8_t large;
    uint8_t row[255][8];                                     /* face as a man, as a woman, class, 0, place in the order */
    uint8_t in[256], may[256];                               /* place in the army + 1 of somebody who is in this class, or can change to it */
} el;
static void *el_next_count, *el_next_pages, *el_next_rows, *el_next_room, *el_next_style, *el_next_name, *el_next_unit;

/* Has the game no face for this class? */
static int el_bare(unsigned job) { return job && job < rush_data.n_classes && (job >= 80 || rush_data.classes[job].face == 255); }     /* its list ends with class 79; Aym and Allocer have a number of a face, but nobody ever read it */
static const uint8_t *el_soldier(unsigned place) {
    const uint8_t *soldier = mm_base + RUSH_ARMY + (place - 1) * RUSH_SOLDIER;
    return place && place <= RUSH_PLACES && soldier[0] && !(soldier[0x40 + 0x4e] & 0x40) ? soldier + 0x40 : NULL;
}
static void el_army(void) {
    const unsigned was = rm_who;
    const EsTable jobs = es_table(0xd68338, 0xc5), sheets = es_table(0xd68340, 0x39);
    uint8_t mark[2][256] = {{0}};                            /* is there one in the bag: 1 no, 2 yes. The upgraded ones use other marks */
    memset(el.in, 0, sizeof el.in);
    memset(el.may, 0, sizeof el.may);
    if (!jobs.rows || !sheets.rows) return;
    for (unsigned p = 1; p <= RUSH_PLACES; ++p) {
        const uint8_t *ch = el_soldier(p);
        if (!ch) continue;
        if (!el.in[ch[0x49]]) el.in[ch[0x49]] = (uint8_t)p;
        const unsigned sheet = re_u16(ch), own = rm_upgraded(sheet), set = sheet < sheets.count ? sheets.rows[sheet * sheets.stride + 0x38] : 0;
        rm_who = own;
        for (unsigned job = 80; job < 256 && job < jobs.count; ++job) {
            if (el.may[job] || job == ch[0x49]) continue;
            /* first the quick questions: rm_fits() and the bag take a hundred times as long, and there can be a hundred soldiers */
            if (own ? !rm_may(own, job, ch[0x49]) || (job != own && !(rm_dark_folk(own) && rm_dark(job))) : rm_templar(ch[0x49]) ? !rm_templar(job) :
                rm_templar(job) || !set || set > 63 || !(jobs.rows[job * jobs.stride + 0x88 + (set >> 3)] >> (set & 7) & 1)) continue;
            uint8_t *has = &mark[own != 0][job];
            if (!*has) *has = rg_owned(rush_mark(job) & 0xffff) ? 2 : 1;
            if (*has == 2 && rm_fits(mm_base + 0xce5b00, (int)job, ch) >= 0) el.may[job] = (uint8_t)p;
        }
    }
    rm_who = was;
}
/* All classes of the list, in the game's order. The window's own rows are used for it and hold the game's list afterwards. */
static void el_list(uint8_t *window) {
    if (el.run != rush_run() || el.window != window || !el.at || GetTickCount64() - el.at >= EL_KEEP) {
        const EsTable jobs = es_table(0xd68338, 0xc5);
        uint8_t found[256] = {0};
        window[EL_LARGE] = 255;
        ((void (*)(void *))COOP_ENGINE(0x3f3310))(window);
        el.usual = re_u16(window + EL_COUNT);
        if (el.usual > MPI_NATIVE_ROWS) el.usual = 0;
        el.large = window[EL_LARGE];
        el.n = el.usual;
        memcpy(el.row, window + EL_ROWS, (size_t)el.n * 8);
        for (unsigned i = 0; i < el.n; ++i) found[el.row[i][2]] = 1;
        el_army();
        for (unsigned job = 1; job < 256 && el.n < 255; ++job) {
            if (found[job] || (!el.in[job] && !el.may[job]) || job >= jobs.count || !jobs.rows[job * jobs.stride + 0x55]) continue;
            memset(el.row[el.n], 0, 8);
            el.row[el.n][2] = (uint8_t)job;
            el.row[el.n++][4] = jobs.rows[job * jobs.stride + 0xa8];
        }
        for (unsigned i = 1; i < el.n; ++i) {
            uint8_t one[8];
            unsigned to = i;
            memcpy(one, el.row[i], 8);
            for (; to && el.row[to - 1][4] > one[4]; --to) memcpy(el.row[to], el.row[to - 1], 8);
            memcpy(el.row[to], one, 8);
        }
        el.run = rush_run(); el.window = window; el.at = GetTickCount64();
    }
    memcpy(window + EL_COUNT, &el.usual, 2);
}
/* The pages. Leaves the window as it was. */
static int el_plan(uint8_t *window, MP_InfoPlan *plan) {
    uint8_t types[MPI_MAX_PAGES], rows[MPI_NATIVE_ROWS * 8], large;
    uint16_t count;
    if (!rush_run() || !mm_readable(window, EL_WINDOW) || !window[EL_MODE] || window[EL_MODE] > 6) return 0;
    memcpy(rows, window + EL_ROWS, sizeof rows); memcpy(&count, window + EL_COUNT, 2); large = window[EL_LARGE];
    el_list(window);
    const int usual = ((int (*)(void *))COOP_ENGINE(0x3f1000))(window);
    const int ok = el.n && usual > 0 && usual <= MPI_MAX_PAGES && mpi_native_types(window, types, (unsigned)usual) && mpi_plan(plan, types, (unsigned)usual, el.n, min(re_u16(window + EL_ROOM), (unsigned)MPI_NATIVE_ROWS));
    memcpy(window + EL_ROWS, rows, sizeof rows); memcpy(window + EL_COUNT, &count, 2); window[EL_LARGE] = large;
    return ok;
}
static int el_count(uint8_t *window) {
    MP_InfoPlan plan;
    return el_plan(window, &plan) ? (int)plan.count : ((int (*)(void *))el_next_count)(window);
}
static void el_pages(uint8_t *window) {
    MP_InfoPlan plan;
    ((void (*)(void *))el_next_pages)(window);
    if (!el_plan(window, &plan)) return;
    memset(window + EL_TYPES, 0, MPI_MAX_PAGES);
    memcpy(window + EL_TYPES, plan.type, plan.count);
    window[EL_PAGES] = (uint8_t)plan.count;
    if (window[EL_PAGE] >= plan.count) window[EL_PAGE] = (uint8_t)(plan.count - 1);
    if (plan.item_page >= 0) memcpy(window + 0xc70, &plan.item_page, 4);
}
/* The rows of the page on the screen. The game then asks for each of them whether the class can use the thing. */
static void el_rows(uint8_t *window) {
    MP_InfoPlan plan;
    unsigned from, n;
    if (!el_plan(window, &plan)) { ((void (*)(void *))el_next_rows)(window); return; }
    if (!mpi_slice(&plan, window[EL_PAGE], el.n, &from, &n)) return;
    const EsTable jobs = es_table(0xd68338, 0xc5);
    const uint16_t count = (uint16_t)n;
    memset(window + EL_ROWS, 0, MPI_NATIVE_ROWS * 8);
    memcpy(window + EL_ROWS, el.row + from, (size_t)n * 8);
    memcpy(window + EL_COUNT, &count, 2);
    window[EL_LARGE] = 255;
    for (unsigned i = 0; i < n; ++i) if (jobs.rows[el.row[from + i][2] * jobs.stride + 0x55] == 2) { window[EL_LARGE] = (uint8_t)i; break; }
}
/* How many cells are drawn: not those behind the last class. */
static int el_room(void *grid, const void *window) {
    return rush_run() || mpi_installed ? mpi_render_count(grid, window) : ((int (*)(void *))el_next_room)(grid);
}
/* Who stands for a class: somebody in it, somebody who could be, or whoever comes with it (they have left the army). */
static int el_who(unsigned job, uint8_t ch[RG_CORE]) {
    const uint8_t *one = el_soldier(el.in[job]);
    if (one && one[0x49] != job) one = NULL;
    if (!one) one = el_soldier(el.may[job]);
    if (one) memcpy(ch, one, RG_CORE);
    else {
        unsigned i = 0, p = 1;
        while (i < rush_data.n_pool && rush_data.pool[i].job != job) ++i;
        while (p <= RUSH_PLACES && !el_soldier(p)) ++p;
        if (i == rush_data.n_pool || p > RUSH_PLACES) return 0;
        memcpy(ch, el_soldier(p), RG_CORE);                      /* on our side */
        memcpy(ch, &rush_data.pool[i].sheet, 2);
    }
    ch[0x49] = (uint8_t)job;
    return 1;
}
/* 1: the class is drawn and named as a woman's. */
static int el_style(unsigned job) {
    uint8_t ch[RG_CORE];
    job &= 0xffff;
    if (!rush_run()) return ((int (*)(unsigned))el_next_style)(job);
    if (job < 80 && !el_bare(job)) return ((int (*)(unsigned))COOP_ENGINE(0x492480))(job);
    return job < 256 && el_who(job, ch) && ((int (*)(const void *))COOP_ENGINE(0x333440))(ch) == 1;
}
/* The game's word for a sprite, as in the names of its small faces. */
static const char *el_actor(unsigned actor) {
    const uint8_t *list = rv_ptr(mm_base + 0xd68290 + 0x1c0);
    if (!list || !mm_readable(list, 16)) return NULL;
    const uint8_t *row = ((const uint8_t *(*)(const void *, unsigned))COOP_ENGINE(0x2d4720))(mm_base + 0xd68290, actor);
    const char *name = row && mm_readable(row, 8) ? (const char *)rv_ptr(row) : NULL;
    return name && mm_readable(name, 24) && name[0] && strnlen(name, 24) < 24 ? name : NULL;
}
/* The name of the picture, made from the class and its number. state: the class, and + 256 for a woman. */
static int el_name(char *out, const char *format, unsigned number, unsigned state) {
    int (*print)(char *, const char *, ...) = (int (*)(char *, const char *, ...))COOP_ENGINE(0x5c7f0);
    uint8_t ch[RG_CORE];
    if (!rush_run()) return mpi_installed ? mpi_face_name(out, format, number, state) : ((int (*)(char *, const char *, unsigned, unsigned))el_next_name)(out, format, number, 0);
    if (el_bare(state & 255) && el_who(state & 255, ch)) {
        const char *name = el_actor(((unsigned (*)(const void *))COOP_ENGINE(0x332680))(ch) & 0xffff);
        if (name) return print(out, "com_unit_face_%s_%02d", name, ((int (*)(const void *))COOP_ENGINE(0x331920))(ch));
    }
    return print(out, format, number, 0u);
}
/* A unit in one of the game's lists, whose small face is not in the game: cut out of the sprite, the way the others were made. */
static struct { unsigned n; struct { char name[32]; uint32_t look; CoopTexture art; } one[EL_FACES]; } el_faces;
static uint32_t el_look(const char *name) {
    const char *who = strncmp(name, "com_unit_face_", 14) ? NULL : name + 14, *end = who ? strrchr(who, '_') : NULL;
    if (!end) return 0;
    for (unsigned i = 1; i < rush_data.n_sheets; ++i) {
        const RushSheet *s = rush_data.sheets + i;
        const char *actor = s->actor ? el_actor(s->actor) : NULL;
        if (actor && strlen(actor) == (size_t)(end - who) && !_strnicmp(actor, who, (size_t)(end - who))) return s->actor | (uint32_t)s->family << 16 | (uint32_t)(atoi(end + 1) & 255) << 24;
    }
    return 0;
}
/* Which one of them it is; EL_FACES: there is no sprite of that name. */
static unsigned el_known(const char *name) {
    unsigned i = 0;
    while (i < el_faces.n && strcmp(el_faces.one[i].name, name)) ++i;
    if (i == EL_FACES || strlen(name) >= sizeof el_faces.one[0].name) return EL_FACES;
    if (i == el_faces.n) {
        strcpy(el_faces.one[i].name, name);
        el_faces.one[i].look = el_look(name);
        ++el_faces.n;
        rush_log("Rush: the game has no picture %s. %s", name, el_faces.one[i].look ? "It is made from the sprite." : "There is no sprite of that name either.");
    }
    return el_faces.one[i].look ? i : EL_FACES;
}
static int el_pixels(const char *name, uint32_t *px) {
    const unsigned i = el_known(name);
    if (i == EL_FACES) return 0;
    const uint32_t look = el_faces.one[i].look;
    const RushBody *b = NULL;
    int ready = 0;
    for (unsigned wait = 0; wait < 30 && !ready; ++wait) { if (wait) Sleep(10); b = rush_body(look & 0xffff, look >> 16 & 255, look >> 24, &ready); }
    if (!b) return 0;
    rush_head(b, 0, px);                                    /* as in the faces the game has of him */
    return 1;
}
static CoopTexture *el_face(const char *name) {
    enum { BYTES = (80 + EL_DOTS * EL_DOTS + 63) & ~63 };
    static _Alignas(16) uint8_t btx[EL_FACES][BYTES];
    const unsigned i = el_known(name);
    if (i == EL_FACES) return NULL;
    CoopTexture *art = &el_faces.one[i].art;
    if (!art->ready) {
        static uint32_t px[EL_DOTS * EL_DOTS];
        if (!el_pixels(name, px)) return NULL;
        const uint32_t header[] = {0x00787462, 0x103, EL_DOTS | EL_DOTS << 16, EL_DOTS * 4, 0x0100000d, 0x501, 80, 255, BYTES, 52, 1, 68, 0};
        memcpy(btx[i], header, sizeof header);
        snprintf((char *)btx[i] + 52, 16, "rush_face%02u", i);
        for (unsigned j = 0; j < EL_DOTS / 4; ++j) for (unsigned k = 0; k < EL_DOTS / 4; ++k) rb_encode(btx[i] + 80 + (j * (EL_DOTS / 4) + k) * 16, px + (size_t)j * 4 * EL_DOTS + k * 4, EL_DOTS);
    }
    return rush_load_image(art, btx[i]);
}
static int el_unit_face(uint8_t *widget, const char *name) {
    const int there = ((int (*)(uint8_t *, const char *))el_next_unit)(widget, name) & 255;
    if (there || !rush_run() || !widget || !mm_readable(widget, 16) || !rv_ptr(widget + 8)) return there;
    const CoopTexture *art = el_face(name);
    return art && rush_lend_picture(rv_ptr(widget + 8), art->id, 1);
}
/* The same for the names in the Warren Report, if there is no box for it (rush_box.h). */
static int el_little(uint8_t *node, const char *name) {
    if (((int (*)(uint8_t *, const char *))COOP_ENGINE(0x2698b0))(node, name) & 255) return 1;
    const CoopTexture *art = rush_run() ? el_face(name) : NULL;
    return art && rush_lend_picture(rv_ptr(node + 8), art->id, 1);
}
#endif
