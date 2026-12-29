/* What an iron run (rush_iron.h) shows by itself: the panel beside the title menu, which says what there is to go on
 * with, and the farewell when it has ended. Units, letters and lights are the game's own, as on the other screens.
 * Part of rush_render.h, graphics thread. */
#ifndef RUSH_STEEL_H
#define RUSH_STEEL_H
enum { IS_W = 1024, IS_ROWS = 14, IS_H = IS_ROWS * RC_LINE_H, IS_CELL = 256, IS_ARMY_W = 8 * RA_CELL, IS_ARMY_H = RUSH_UNITS * RA_CELL };
enum { IS_HEAD, IS_NAME, IS_LABEL, IS_VALUE, IS_RULE, IS_LAST = IS_RULE + 4, IS_LOST, IS_BACK, IS_NAMES };      /* the lines of the words' picture; IS_NAMES: three lines of four */
_Static_assert(IS_NAMES + 3 == IS_ROWS, "lines");
static struct {
    ID3D11ShaderResourceView *words, *army, *head;
    RushIron of;                                             /* what they show */
    RushLook look[RUSH_UNITS];
    unsigned units, there;                                   /* one bit for each unit whose picture is in army */
    const RushBody *body[RUSH_UNITS];
    uint64_t asked;
} is;
static void is_release(void) { RR_RELEASE(is.words); RR_RELEASE(is.army); RR_RELEASE(is.head); memset(&is, 0, sizeof is); }
static RaPart is_row(unsigned r) { return (RaPart){0, (short)(r * RC_LINE_H), IS_W, RC_LINE_H}; }
static RaPart is_cell(unsigned r, unsigned k) { return (RaPart){(short)(k * IS_CELL), (short)(r * RC_LINE_H), IS_CELL, RC_LINE_H}; }
static const uint32_t is_steel = RC_RGB(190, 208, 232), is_warm = RC_RGB(230, 212, 176);                /* an iron run, a casual one */

static const wchar_t *is_class(const RushIron *r) { return r->job < rush_data.n_classes ? r->her ? rush_data.names[r->job].her : rush_data.names[r->job].one : L""; }
static void is_paint(uint32_t *p, const RushIron *r) {
    static const wchar_t *const rule[4] = {L"The run is saved by itself as you play.", L"Earlier saves cannot be loaded.", L"The three battles stay until one of them is won.", L"A lost battle ends the run for good."};
    const wchar_t *const label[4] = {rush_word(RTX_VICTORIES), r->casual == 2 ? L"Soldiers" : rush_word(RTX_BATTLES), L"Retreats", L"Fallen"};
    const uint32_t ink = r->casual ? is_warm : is_steel;
    const unsigned value[4] = {r->won, r->battles, r->left, r->fallen};
    wchar_t s[128];
    ha_words_on(p, IS_W, is_row(IS_HEAD), RF_FUNDS, r->casual ? L"Casual" : L"Iron Mode", ink, RC_CENTRE);
    if (r->level) swprintf(s, 128, L"%ls, %ls  Lv. %u", r->name, is_class(r), r->level); else wcscpy(s, r->name);
    ha_words_on(p, IS_W, is_row(IS_NAME), RF_INFO, s, rc_white, RC_CENTRE);
    for (unsigned k = 0; k < 4; ++k) {
        ha_words_on(p, IS_W, is_cell(IS_LABEL, k), RF_LABEL, label[k], ink, RC_CENTRE);
        rc_number(s, 128, value[k]);
        ha_words_on(p, IS_W, is_cell(IS_VALUE, k), RF_FUNDS, s, rc_gold, RC_CENTRE);
        ha_words_on(p, IS_W, is_row(IS_RULE + k), RF_NAME, rule[k], rc_white, RC_CENTRE);
    }
    if (r->ended && r->name[0]) {
        swprintf(s, 128, r->won == 1 ? L"The last run: %ls, %u victory in %u battles" : L"The last run: %ls, %u victories in %u battles", r->name, r->won, r->battles);
        ha_words_on(p, IS_W, is_row(IS_LAST), RF_NAME, s, rc_gold, RC_CENTRE);
    }
    if (r->lost[0]) ha_words_on(p, IS_W, is_row(IS_LOST), RF_NAME, r->lost, RC_RGB(168, 184, 214), RC_CENTRE);
    ha_words_on(p, IS_W, is_row(IS_BACK), RF_NAME, L"Return to the title screen", rc_white, RC_CENTRE);
    for (unsigned i = 0; i < RUSH_UNITS && i < r->units; ++i)
        if (r->names[i][0]) ha_words_on(p, IS_W, is_cell(IS_NAMES + i / 4, i % 4), RF_NAME, r->names[i], r->fell >> i & 1 ? RC_RGB(150, 172, 214) : rc_white, RC_CENTRE);
}
/* All of them walking, one row for each. They are read from the game one after another: wait a moment for the last. */
static void is_muster(const RushIron *r, uint64_t now) {
    const unsigned n = min(r->units, RUSH_UNITS + 0u);
    if (is.units != n || memcmp(is.look, r->look, sizeof is.look)) {
        RR_RELEASE(is.army);
        memcpy(is.look, r->look, sizeof is.look);
        is.units = n;
        is.there = 0;
        is.asked = now;
    }
    if (is.army || !n) return;
    unsigned there = 0;
    for (unsigned i = 0; i < n; ++i) {
        is.body[i] = rush_body(r->look[i].actor, r->look[i].family, r->look[i].palette, NULL);
        if (is.body[i] && is.body[i]->steps) there |= 1u << i;
    }
    if (there != (1u << n) - 1 && now - is.asked < 2500) return;
    uint32_t *pixels = there ? calloc((size_t)RA_W * (RA_CELLS + IS_ARMY_H), 4) : NULL;
    if (!pixels) return;
    for (unsigned i = 0; i < n; ++i)
        for (unsigned k = 0; there >> i & 1 && k < is.body[i]->steps && k < 8; ++k) {
            const RushPose *first = is.body[i]->pose + 1, *s = first + k;
            ra_body(pixels, 8 * i + k, is.body[i], s, RA_CELL / 2 - first->w / 2 - first->x + s->x, RA_FOOT - first->h - first->y + s->y);
        }
    is.army = rr_texture(pixels + (size_t)RA_CELLS * RA_W, IS_ARMY_W, IS_ARMY_H);
    is.there = is.army ? there : 0;
    free(pixels);
}
static void is_update(const RushFrame *f, uint64_t now) {
    RushIron r = f->iron;
    if (!r.panel && !r.end) { if (is.words) is_release(); return; }
    r.panel_at = r.panel_out = r.end_at = r.end_out = 0;
    r.on = r.panel = r.end = 0;
    if (!is.words || memcmp(&r, &is.of, sizeof r)) {
        uint32_t *p = calloc((size_t)IS_W * IS_H, 4);
        if (p) {
            is_paint(p, &r);
            RR_RELEASE(is.words);
            is.words = rr_texture(p, IS_W, IS_H);
            is.of = r;
            free(p);
        }
    }
    RiPic head;
    if (f->iron.end && !is.head && ca_view(&head, "ie_head")) is.head = rr_texture(head.p, (unsigned)head.w, (unsigned)head.h);
    is_muster(&r, now);
}

/* ---- the brush ---- */
static void is_say(ChPen *p, RaPart from, float x, float y, float size, float a) {
    ha_view(p, is.words, (float)from.x / IS_W, (float)from.y / IS_H, (float)from.w / IS_W, (float)from.h / IS_H, x, y, (float)from.w * size, (float)from.h * size, 0, 0, ha_white(), a);
}
/* A soldier with the feet at this point. ghost: one who did not come back. */
static void is_soldier(ChPen *p, unsigned i, float x, float foot, float zoom, uint64_t t, float a, int ghost) {
    if (!is.army || !(is.there >> i & 1) || a <= 0) return;
    const float size = RA_CELL * zoom, u = (float)ro_step(is.body[i], ghost ? 0 : t) / 8, v = (float)i / RUSH_UNITS, y = foot - ((float)RA_FOOT - RA_CELL / 2.f) * zoom;
    if (!ghost) ha_put(p, ca_flash, x, foot - 8 * zoom, 78 * zoom, 26 * zoom, 0, 0, 0, .85f * a);
    ha_crisp(p, zoom == 1 || zoom == 2);
    ha_view(p, is.army, u, v, 1.f / 8, 1.f / RUSH_UNITS, x, y, size, size, 0, 0, ghost ? RC_RGB(120, 156, 232) : ha_white(), ghost ? .5f * a : a);
    if (ghost) { ch_blend(p, 1); ha_view(p, is.army, u, v, 1.f / 8, 1.f / RUSH_UNITS, x, y, size, size, 0, 0, RC_RGB(70, 110, 220), .35f * a); ch_blend(p, 0); }
    ha_crisp(p, 0);
}
/* The first one stands in the middle, the others beside it in turn. */
static float is_place(unsigned k, unsigned n) {
    const int side = k & 1 ? -(int)(k + 1) / 2 : (int)k / 2;
    return (float)side + (n & 1 ? 0 : .5f);
}
static void is_rule(ChPen *p, float x, float y, float w, uint32_t ink, float a) { ha_put(p, ca_shine, x, y, w, 2, 0, 0, ink, a); }
/* Beside the title menu. */
static void is_draw_panel(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushIron *r = &f->iron;
    const float in = ro_ease(ch_part((int64_t)(now - r->panel_at), 0, IT_IN)), out = r->panel_out ? ro_ease(ch_part((int64_t)(now - r->panel_out), 0, IT_OUT)) : 0, all = in * (1 - out);
    const float x = IT_X + 30 * (1 - in), top = IT_Y - IT_H / 2.f;
    const uint32_t line = r->casual ? is_warm : is_steel, dark = r->casual ? RC_RGB(18, 14, 10) : RC_RGB(10, 13, 20);
    if (!is.words || all <= 0) return;
    ChPen pen = ha_begin(dc, all);
    /* dark all over, soft at both ends */
    const RaPart rise = {ca_shine.x, ca_shine.y, 32, 64}, full = {(short)(ca_shine.x + 31), ca_shine.y, 2, 64}, fall = {(short)(ca_shine.x + 32), ca_shine.y, 32, 64};
    ha_put(&pen, rise, x - IT_W / 2.f, IT_Y, 100, IT_H, 0, 0, dark, .8f);
    ha_put(&pen, full, x, IT_Y, IT_W - 100, IT_H, 0, 0, dark, .8f);
    ha_put(&pen, fall, x + IT_W / 2.f, IT_Y, 100, IT_H, 0, 0, dark, .8f);
    is_rule(&pen, x, top, IT_W * 1.2f, line, .9f);
    is_rule(&pen, x, top + IT_H, IT_W * 1.2f, line, .9f);
    is_say(&pen, is_row(IS_HEAD), x, top + 34, 1, 1);
    is_rule(&pen, x, top + 62, IT_W * .62f, line, .45f);
    if (!r->lives) {
        for (unsigned k = 0; k < 4; ++k) is_say(&pen, is_row(IS_RULE + k), x, top + 112 + 46 * (float)k, .92f, .95f);
        if (r->ended) { is_rule(&pen, x, top + 312, IT_W * .4f, line, .35f); is_say(&pen, is_row(IS_LAST), x, top + 350, .92f, 1); }
        return;
    }
    if (r->casual == 2) {                                    /* the save knows no more than this */
        is_say(&pen, is_row(IS_NAME), x, top + 160, 1, 1);
        for (unsigned k = 0; k < 2; ++k) {
            const float at = x + 180 * ((float)k - .5f);
            is_say(&pen, is_cell(IS_LABEL, k), at, top + 232, .8f, 1);
            is_say(&pen, is_cell(IS_VALUE, k), at, top + 270, .9f, 1);
        }
        return;
    }
    /* Whoever is in the army, six to a row, the later ones behind. */
    const unsigned n = min(is.units, RUSH_UNITS + 0u), front = min(n, 6u);
    ch_blend(&pen, 1);
    ha_put(&pen, ca_flash, x, top + 170, IT_W * .95f, 230, 0, 0, r->casual ? RC_RGB(128, 98, 56) : RC_RGB(70, 96, 140), .42f + .05f * sinf((float)(now % 100000) / 900.f));
    ch_blend(&pen, 0);
    for (unsigned k = n; k-- > front;) is_soldier(&pen, k, x + 96 * is_place(k - front, n - front), top + 188, 1, now + 137 * k, .72f, 0);
    for (unsigned k = front; k--;) is_soldier(&pen, k, x + 100 * is_place(k, front), top + (n > 6 ? 232.f : 218.f), 1, now + 137 * k, 1, 0);
    is_say(&pen, is_row(IS_NAME), x, top + 272, 1, 1);
    for (unsigned k = 0; k < 4; ++k) {
        const float at = x + 154 * ((float)k - 1.5f);
        is_say(&pen, is_cell(IS_LABEL, k), at, top + 324, .8f, 1);
        is_say(&pen, is_cell(IS_VALUE, k), at, top + 362, .9f, 1);
    }
}
/* The farewell to a run that has ended. Everything else is black by then. */
static void is_draw_end(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushIron *r = &f->iron;
    const int64_t t = (int64_t)(now - r->end_at);
    const float out = r->end_out ? ro_ease(ch_part((int64_t)(now - r->end_out), 0, IE_CLOSE)) : 0, all = 1 - out, s = (float)(t > 0 ? t : 0) / 1000;
    if (!is.words || t < 0 || all <= 0) return;
    ChPen pen = ha_begin(dc, all);
    const unsigned n = min(is.units, RUSH_UNITS + 0u), front = min(n, 6u);
    const float glow = ro_ease(ch_part(t, 200, 1800)), told = ro_ease(ch_part(t, IE_TOLD, 500)), word = ro_ease(ch_part(t, IE_WORD, 900));
    const float zoom = n > 6 ? 1.5f : 2, low = n > 6 ? 700 : 640, high = 462;
    ch_blend(&pen, 1);
    ha_put(&pen, ca_flash, 960, 1100, 2700, 900, 0, 0, RC_RGB(150, 52, 18), (.5f + .06f * sinf(s * 1.9f)) * glow);
    ha_put(&pen, ca_flash, 960, low - 130, 2000, 900, 0, 0, RC_RGB(58, 74, 116), .5f * glow);
    ha_sparks(&pen, 46, 211, (float)t, 960, 620, 1900, 1000, RC_RGB(255, 140, 56), .75f * glow, 15);
    ch_blend(&pen, 0);
    if (is.head) {
        const float size = 1.18f - .18f * word;
        ha_view(&pen, is.head, 0, 0, 1, 1, 960, 150, 1024 * size, 100 * size, 0, 0, ha_white(), word);
        is_rule(&pen, 960, 216, 900 * word, is_steel, .7f * word);
    }
    for (int back = 1; back >= 0; --back) {
        const unsigned from = back ? front : 0, end = back ? n : front;
        for (unsigned k = from; k < end; ++k) {
            const int ghost = r->fell >> k & 1;
            const float v = ro_ease(ch_part(t, IE_UNITS + IE_NEXT * (int)k, 420)), x = 960 + 250 * is_place(k - from, end - from), foot = back ? high : low, lift = ghost ? 10 + 8 * sinf(s * 1.3f + (float)k) : 0;
            is_soldier(&pen, k, x, foot + 16 * (1 - v) - lift, zoom, (uint64_t)t + 137 * k, v, ghost);
            if (ghost && v > 0) { ch_blend(&pen, 1); ha_sparks(&pen, 6, 230 + k, (float)t, x, foot - 80, 100, 210, RC_RGB(120, 164, 255), .8f * v, 11); ch_blend(&pen, 0); }
            is_say(&pen, is_cell(IS_NAMES + k / 4, k % 4), x, foot + 28, .92f, v);
        }
    }
    is_rule(&pen, 960, 768, 1100 * told, is_steel, .5f * told);
    for (unsigned k = 0; k < 4; ++k) {
        const float at = 960 + 270 * ((float)k - 1.5f);
        is_say(&pen, is_cell(IS_LABEL, k), at, 806, 1, told);
        is_say(&pen, is_cell(IS_VALUE, k), at, 850, 1.1f, told);
    }
    if (r->lost[0]) is_say(&pen, is_row(IS_LOST), 960, 914, 1, .9f * told);
    if (t >= IE_READY && !r->end_out) is_say(&pen, is_row(IS_BACK), 960, 1004, .95f, ro_ease(ch_part(t, IE_READY, 400)) * (.72f + .28f * sinf(s * 3.2f)));
}
#endif
