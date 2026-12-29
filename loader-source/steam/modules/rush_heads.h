/* The small faces of the enemies on the card of a battle. The game shows such faces beside the names of classes; large
 * monsters use that picture. Everybody else is cut out of their own standing sprite the way the game's faces were made (and the
 * way the editor makes them for new classes), so people with a name and upgraded classes have one too, in their own colours.
 * One tile for each kind of enemy with how many there are, a leader first and in gold. The finished tiles also lie in the strip
 * below the picture: rush_render.h draws them again for the light behind a leader and for the one under the pointer.
 * Included by rush_compose.h. */
#ifndef RUSH_HEADS_H
#define RUSH_HEADS_H
enum { HD_CELL = 64, HD_ACROSS = 30, HD_LIGHT = RC_W - 64, HD_TALL = 128, HD_GAP = 4 };       /* HD_LIGHT: a soft golden light, in the second row */
typedef struct { uint16_t row; uint8_t n, lead; short x, y; } HdKind;
typedef struct { unsigned n; int size; HdKind kind[RUSH_FOES]; } HdRow;
static inline RECT hd_cell(unsigned card, unsigned k) { const int i = (int)(card * RUSH_FOES + k), x = i % HD_ACROSS * HD_CELL, y = RC_HEADS + i / HD_ACROSS * HD_CELL; return (RECT){x, y, x + HD_CELL, y + HD_CELL}; }
static unsigned hd_sheet(const RushFoe *foe) { const unsigned sheet = foe->row[2] | foe->row[3] << 8; return sheet < rush_data.n_sheets ? sheet : 0; }
/* The same rule as rush_look() of the game thread: the person's sprite, or that of the class. */
static RushLook hd_look(const RushFoe *foe, int *own) {
    const RushSheet *s = rush_data.sheets + hd_sheet(foe);
    const RushClass *k = rush_data.classes + (foe->job < rush_data.n_classes ? foe->job : 1);
    *own = s->actor && !k->own;
    if (*own) return (RushLook){s->actor, s->family, s->palette == 255 ? 0 : s->palette};
    return (RushLook){s->sex == 1 && k->female ? k->female : k->male, k->family, k->palette == 255 ? 0 : k->palette};
}
/* Who stands on the card and where: as large as they all fit. */
static void hd_lay(const RushFrame *f, unsigned i, HdRow *to) {
    static const uint8_t sizes[] = {60, 53, 44, 40};
    const RushCard *card = f->card + i;
    const RECT art = rush_picture(f->selected, i);
    const int wide = art.right - art.left, top = art.bottom + 8;
    int own, across = 1, down = 1;
    memset(to, 0, sizeof *to);
    for (unsigned at = 0; at < card->foes && at < RUSH_FOES; ++at) {
        const RushFoe *foe = rush_foe(card->foe_row[at]);
        const int lead = rush_leads(card, at);
        unsigned k = 0;
        if (!foe) continue;
        const RushLook look = hd_look(foe, &own);
        for (; k < to->n; ++k) {
            const RushFoe *o = rush_foe(to->kind[k].row);
            if (lead || to->kind[k].lead || o->job != foe->job) continue;
            const RushLook other = hd_look(o, &own);
            if (other.actor == look.actor && other.palette == look.palette) break;
        }
        if (k == to->n) to->kind[to->n++] = (HdKind){.row = card->foe_row[at], .lead = (uint8_t)lead};
        ++to->kind[k].n;
    }
    for (unsigned s = 0; s < sizeof sizes; ++s) {
        to->size = sizes[s];
        across = (wide + HD_GAP) / (to->size + HD_GAP); down = (HD_TALL + HD_GAP) / (to->size + HD_GAP);
        if (across * down >= (int)to->n) break;
    }
    const int rows = max(((int)to->n + across - 1) / across, 1), in = ((int)to->n + rows - 1) / rows, step = to->size + HD_GAP;
    for (unsigned k = 0; k < to->n; ++k) {
        const int row = (int)k / max(in, 1), here = min(in, (int)to->n - row * in);
        to->kind[k].x = (short)(art.left + (wide - here * step + HD_GAP) / 2 + ((int)k - row * in) * step);
        to->kind[k].y = (short)(top + (HD_TALL - rows * step + HD_GAP) / 2 + row * step);
    }
}
/* 64 by 64 dots. 0: the sprite is still on its way. */
static int hd_face(const RushFoe *foe, uint32_t *to) {
    int own;
    const RushLook look = hd_look(foe, &own);
    const RushClass *k = rush_data.classes + (foe->job < rush_data.n_classes ? foe->job : 1);
    memset(to, 0, HD_CELL * HD_CELL * 4);
    if (!own && look.family && k->face != 255) {
        char name[12];
        snprintf(name, sizeof name, "fc%u", k->face);
        const RushImage *im = rc_image(name);
        if (im && im->bytes == 4 && im->w == HD_CELL && im->h == HD_CELL && (uint64_t)im->at + HD_CELL * HD_CELL * 4u <= rush_data.n_pixels) { memcpy(to, rush_data.pixels + im->at, HD_CELL * HD_CELL * 4); return 1; }
    }
    const RushBody *b = rush_body(look.actor, look.family, look.palette, NULL);
    if (!b) return 0;
    rush_head(b, 4, to);
    return 1;
}
/* How much of a dot lies in a box with round corners. */
static unsigned hd_round(int x, int y, int size, float r) {
    const float half = (float)size / 2, u = fabsf((float)x + .5f - half) - half + r, v = fabsf((float)y + .5f - half) - half + r;
    const float d = .5f + r - sqrtf((u > 0 ? u * u : 0) + (v > 0 ? v * v : 0)) - (u > r ? u - r : 0) - (v > r ? v - r : 0);
    return d <= 0 ? 0 : d >= 1 ? 255 : (unsigned)(d * 255);
}
static uint32_t hd_mix(uint32_t a, uint32_t b, unsigned v, unsigned of) {
    uint32_t out = 0;
    for (unsigned s = 0; s < 24; s += 8) out |= (((a >> s & 255) * (of - v) + (b >> s & 255) * v) / of) << s;
    return out;
}
static void hd_tile(RcCanvas *c, RECT at, const HdRow *row, unsigned k) {
    const HdKind *who = row->kind + k;
    const int size = row->size, rim = who->lead ? 3 : 2, x = at.left + (HD_CELL - size) / 2, y = at.top + (HD_CELL - size) / 2, small = size < 50;
    static uint32_t face[HD_CELL * HD_CELL];                      /* one thread paints */
    hd_face(rush_foe(who->row), face);
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            const unsigned out = hd_round(i, j, size, 9), in = hd_round(i - rim, j - rim, size - 2 * rim, 7);
            if (!out) continue;
            uint32_t *d = c->p + (y + j) * c->w + x + i;
            uint32_t v = who->lead ? hd_mix(RC_RGB(255, 222, 124), RC_RGB(178, 112, 26), (unsigned)j, (unsigned)size) : RC_RGB(104, 90, 78);
            const uint32_t back = who->lead ? hd_mix(RC_RGB(132, 40, 36), RC_RGB(52, 16, 20), (unsigned)j, (unsigned)size) : hd_mix(RC_RGB(206, 197, 181), RC_RGB(172, 160, 142), (unsigned)j, (unsigned)size);
            rc_over(&v, back, in);
            /* A dot of the drawing is four of the screen; in a small tile three, so they stay even. */
            const int u = small ? (i + (48 - size) / 2) / 3 * 4 + 2 : i + (HD_CELL - size) / 2, w = small ? (j + (48 - size) / 2) / 3 * 4 + 2 : j + (HD_CELL - size) / 2;
            const uint32_t dot = face[w * HD_CELL + u];
            if (in && dot >> 24) rc_over(&v, dot & 0xffffff, (dot >> 24) * in / 255);
            *d = (v & 0xffffff) | out << 24;
        }
    if (who->n > 1) {
        wchar_t s[8];
        swprintf(s, 8, L"\u00d7%u", who->n);
        rc_text(c, small ? RF_TINY : RF_SMALL, x + size - 5, y + size - 6, s, rc_white, RC_RIGHT_ALIGN | RC_GLOW);
    }
}
static void hd_card(RcCanvas *c, const RushFrame *f, unsigned i) {
    HdRow row;
    hd_lay(f, i, &row);
    for (unsigned k = 0; k < row.n; ++k) {
        const RECT at = hd_cell(i, k);
        const int off = (HD_CELL - row.size) / 2;
        hd_tile(c, at, &row, k);
        rc_box(c->p, row.kind[k].x, row.kind[k].y + 2, row.size, row.size, 9, 0, 60);
        for (int y = 0; y < row.size; ++y)
            for (int x = 0; x < row.size; ++x) {
                const uint32_t v = c->p[(at.top + off + y) * c->w + at.left + off + x];
                if (v >> 24) rc_over(c->p + (row.kind[k].y + y) * c->w + row.kind[k].x + x, v & 0xffffff, v >> 24);
            }
    }
}
/* The light behind a leader and behind the one under the pointer: only once for everybody. */
static void hd_light(RcCanvas *c) {
    for (int y = 0; y < HD_CELL; ++y)
        for (int x = 0; x < HD_CELL; ++x) {
            const float u = ((float)x - 31.5f) / 31.5f, v = ((float)y - 31.5f) / 31.5f, r = 1 - sqrtf(u * u + v * v);
            if (r > 0) c->p[(RC_HEADS + HD_CELL + y) * c->w + HD_LIGHT + x] = (uint32_t)(255 * r * r * (3 - 2 * r)) << 24 | RC_RGB(255, 178, 36);
        }
}
/* The name of the one under the pointer: a leader's own with the class behind it, for all others the class. Returns its width. */
enum { HD_NAME_W = 620, HD_NAME_H = 58 };
static int hd_name(uint32_t *pixels, const RushFrame *f, unsigned i, const HdKind *who) {
    const RushFoe *foe = rush_foe(who->row);
    const RushName *job = rush_data.names + foe->job;
    const wchar_t *class_ = rush_data.sheets[hd_sheet(foe)].sex == 1 && job->her[0] ? job->her : job->one, *name = NULL;
    for (unsigned at = 0, n = 0; who->lead && at < f->card[i].foes && n < 3; ++at)
        if (rush_leads(f->card + i, at)) { const wchar_t *s = n ? f->led[i][n - 1] : f->lead[i]; ++n; if (s[0] && who->row == f->card[i].foe_row[at]) name = s; }
    wchar_t many[8] = L"";
    RcCanvas c;
    memset(pixels, 0, (size_t)HD_NAME_W * HD_NAME_H * 4);
    if (!rc_open(&c, pixels, HD_NAME_W, HD_NAME_H)) return 0;
    if (who->n > 1) swprintf(many, 8, L"\u00d7%u", who->n);
    if (name && !wcscmp(name, class_)) name = NULL;
    const int first = rc_width(&c, RF_NAME, name ? name : class_, (int)wcslen(name ? name : class_)), more = rc_width(&c, RF_NAME, name ? class_ : many, (int)wcslen(name ? class_ : many));
    const int w = min(first + (more ? more + 16 : 0) + 36, HD_NAME_W - 12);
    for (int y = 0; y < HD_NAME_H; ++y)
        for (int x = 0; x < w + 12; ++x) {                         /* the game's paper with a shade round it, as below a soldier of ours */
            const int dx = x < 14 ? 14 - x : x > w - 3 ? x - w + 3 : 0, dy = y < 14 ? 14 - y : y > 42 ? y - 42 : 0;
            const float d = sqrtf((float)(dx * dx + dy * dy));
            pixels[y * HD_NAME_W + x] = d <= 8 ? 0xff000000u | RC_RGB(222, 217, 207) : d < 14 ? (uint32_t)(150 * (14 - d) / 6) << 24 : 0;
        }
    rc_text(&c, RF_NAME, 6 + 18, 41, name ? name : class_, rc_ink, 0);
    if (more) rc_text(&c, RF_NAME, 6 + 34 + first, 41, name ? class_ : many, RC_RGB(128, 112, 100), 0);
    rc_close(&c);
    return w + 12;
}
#endif
