/* Draws two small things of the Palace: the three battles that turn over when a sworn challenge changes them (their old faces
 * are kept for that), and the notice over a battle when a piece of the prize is gone. When what turns: rush_rite.h.
 * Included by rush_render.h after rush_tarot.h. Render thread only. */
#ifndef RUSH_FLIP_H
#define RUSH_FLIP_H
static struct {
    unsigned seen, live, drawn[RUSH_CARDS];                                                    /* the turning that was seen last; it is still going on; which old maps there are */
    ID3D11ShaderResourceView *old, *bare, *map[RUSH_CARDS];                                    /* the screen before, the same without battles */
    ID3D11ShaderResourceView *tell; unsigned told, left, tells; int wide;
} rt;
static void rt_drop(void) {
    RR_RELEASE(rt.old); RR_RELEASE(rt.bare);
    for (unsigned i = 0; i < RUSH_CARDS; ++i) RR_RELEASE(rt.map[i]);
    rt.live = 0;
}
static void rt_release(void) { rt_drop(); RR_RELEASE(rt.tell); memset(&rt, 0, sizeof rt); }
/* Before the new battles are painted: what is on the screen becomes the back that is left behind. */
static void rt_update(const RushFrame *f, uint64_t now) {
    static RushFrame none;
    const RushPalace *h = &f->hall;
    if (h->turn == rt.seen) { if (rt.live && !tn_busy(h, now)) rt_drop(); return; }
    rt_drop();
    rt.seen = h->turn;
    if (!h->turn || !tn_busy(h, now) || !rr.art) return;
    none = *f;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) none.card[i].map = 0xffff;                       /* such a card is not painted */
    uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)RC_W * RC_TOTAL * 4);
    if (pixels && rush_compose(pixels, &none)) rt.bare = rr_texture(pixels, RC_W, RC_TOTAL);
    if (pixels) HeapFree(GetProcessHeap(), 0, pixels);
    if (!rt.bare) return;
    rt.old = rr.art;
    rr.art = NULL;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        RrMap *m = rr_map + i;
        if (!m->picture || !m->drawn) continue;
        rt.map[i] = m->picture;
        m->picture = NULL;
        rr_forget(m);                                                                          /* it is asked for again, whether it has changed or not */
    }
    rt.live = 1;
}
static void rt_draw(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushPalace *h = &f->hall;
    const RushDare *d = rush_dare(h->sworn);
    const int64_t t = (int64_t)(now - h->turn_at);
    const uint32_t white = ha_white(), ink = ha_ink[d ? d->rank : 0];
    ChPen pen = ha_begin(dc, 1);
    const float whole = (float)f->fade / 255.f;
    pen.all = whole;
    for (unsigned n = 0; n < RUSH_CARDS; ++n) {
        const unsigned i = (f->selected + 1 + n) % RUSH_CARDS;                                 /* the large one last */
        const RECT art = rush_picture(f->selected, i);
        const float w = i == f->selected ? RC_BIG : RC_SMALL, tall = RC_TALL, x = (float)art.left - 14, cx = x + w / 2, cy = RC_TOP + tall / 2;
        const float v = ch_part(t, tn_at((int)i), TN_TURN), e = ro_ease(v), up = sinf(v * 3.14159f), after = ch_part(t, tn_at((int)i) + TN_TURN / 2, 620), before = ch_part(t, tn_at((int)i) - 420, 420);
        const int is_new = e >= .5f;
        const float yaw = -(is_new ? e - 1 : e) * 3.14159f, size = 1 + .07f * up;
        const RrMap *m = rr_map + i;
        ID3D11ShaderResourceView *from = is_new ? rr.art : rt.old, *map = is_new ? (m->drawn ? m->picture : NULL) : rt.map[i];
        ch_flat(&pen);
        ch_blend(&pen, 1);
        if (before > 0 && after < 1) ha_put(&pen, ca_flash, cx, cy, w * 1.7f, tall * 1.5f, 0, 0, ink, .55f * before * (1 - after));
        ch_blend(&pen, 0);
        ch_card(&pen, cx, cy - 16 * up, size, yaw, 0, 0);
        if (up > .01f) ha_put(&pen, ca_flash, 12, 30, w * 1.3f, tall * 1.25f, 0, 0, 0, .6f * up);
        pen.dim = .4f + .6f * fabsf(cosf(yaw));
        ch_clip(&pen, -w / 2, -tall / 2, w / 2, tall / 2);
        ha_view(&pen, from, x / RC_W, (float)RC_TOP / RC_TOTAL, w / RC_W, tall / RC_TOTAL, 0, 0, w, tall, 0, 0, white, 1);
        if (map) {                                                                             /* stored premultiplied, see rush_render.h */
            const float mw = (float)(art.right - art.left), mh = (float)(art.bottom - art.top), dim = pen.dim, age = is_new ? min((float)(GetTickCount64() - m->ready) / 200.f, 1.f) : 1;
            ID3D11DeviceContext_OMSetBlendState(dc, rr.over, NULL, 0xffffffff);
            pen.dim = dim * whole * age; pen.all = whole * age;
            ha_view(&pen, map, 0, 0, 4 * mw / RS_WIDE, 4 * mh / RS_HIGH, (float)art.left + mw / 2 - cx, (float)art.top + mh / 2 - cy, mw, mh, 0, 0, white, 1);
            pen.all = whole; pen.dim = dim;
            ch_blend(&pen, 0);
        }
        pen.dim = 1;
        ch_blend(&pen, 1);
        if (after > 0 && after < 1) {
            /* The light of the challenge goes over the new battle. */
            ha_put(&pen, ca_white, 0, 0, w, tall, 0, 1, ink, .5f * (1 - after) * (1 - after));
            ha_put(&pen, ca_shine, -w * .7f + w * 1.4f * after, 0, 150, tall * 1.6f, .42f, 1, white, .5f * (1 - after));
            ha_sparks(&pen, w > 400 ? 26 : 14, 50 + i, (float)t * 1.4f, 0, 0, w, tall, ink, 1 - after, 17);
        }
        ch_free(&pen);
        ch_flat(&pen);
        if (after > 0 && after < 1) ha_put(&pen, ca_ring, cx, cy, w * (.8f + .9f * after), tall * (.8f + .9f * after), 0, 0, ink, (1 - after) * (1 - after) * .8f);
        ch_blend(&pen, 0);
    }
}
/* ---- over the battle: so much of the prize is left ---- */
static void rt_tell(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    enum { W = 1000, H = 96 };
    const RushPalace *h = &f->hall;
    const RushDare *d = rush_dare(h->tell);
    const int64_t t = (int64_t)(now - h->tell_at);
    if ((!d && !h->tell_line[0]) || t < 0) return;
    const uint32_t ink = d ? ha_ink[d->rank] : RC_RGB(190, 208, 232);
    if (!rt.tell || rt.told != h->tell || rt.left != h->tell_left || rt.tells != h->tells) {
        uint32_t *pixels = calloc((size_t)W * H, 4);
        RcCanvas c;
        RR_RELEASE(rt.tell);
        if (pixels && rc_open(&c, pixels, W, H)) {
            RiPic to = {W, H, pixels}, p;
            wchar_t s[64];
            int x = h->tell_line[0] && !h->tell_thing.icon ? -10 : 24;
            const wchar_t *line = h->tell_line;
            if (h->tell_line[0]) { if (h->tell_thing.icon) { ca_small(&to, &h->tell_thing, 64, 8, 16); x = 74; } }
            else {
            const int rounds = d->feat == RX_GATE || d->feat == RX_SLEEPER;
            if (!rounds) ca_small(&to, h->sort + (d->gives == RP_ORBS ? 2 : 1), 64, 8, 16);
            if (!rounds && ca_view(&p, "times")) { ca_sized(&to, &p, 82, 42, 18, 18); for (int y = 42; y < 60; ++y) for (int x = 82; x < 100; ++x) pixels[y * W + x] |= 0xffffff; }
            swprintf(s, 64, L"%u", h->tell_left);
            x = rounds ? 24 : 106;
            if (h->tell_left || !rounds) x += rc_text(&c, RF_BIG, x, 66, s, rc_white, RC_GLOW); else if (rounds) x = -10;
            line = d->feat == RX_GATE ? h->tell_left > 1 ? L"rounds to hold the gate." : h->tell_left ? L"round to hold the gate." : L"The gate has held!" : d->feat == RX_SLEEPER ? h->tell_left > 1 ? L"rounds until the dragon wakes." : L"round until the dragon wakes." : d->gives == RP_ORBS ? h->tell_left ? L"An orb was thrown." : L"The last orb was thrown." : h->tell_left > 1 ? L"The prize melts." : L"One piece never melts.";
            }
            x += 22 + rc_text(&c, RF_NAME, x + 22, 62, line, rc_white, RC_GLOW);
            rc_close(&c);
            rt.wide = min(x + 12, (int)W);
            rt.tell = rr_texture(pixels, W, H);
        }
        free(pixels);
        rt.told = h->tell; rt.left = h->tell_left; rt.tells = h->tells;
    }
    if (!rt.tell || !rt.wide) return;
    const float in = ro_ease(ch_part(t, 0, PT_IN)), out = ro_ease(ch_part(t, PT_HOLD, PT_OUT)), a = in * (1 - out), w = (float)rt.wide, x = 960, y = 196 - 26 * (1 - in) - 18 * out;
    static const uint32_t dot = ~0u;
    if (!rr_ask.white) rr_ask.white = rr_texture(&dot, 1, 1);
    ChPen pen = ha_begin(dc, 1);
    ha_view(&pen, rr_ask.white, 0, 0, 1, 1, x, y, w + 40, 84, 0, 0, RC_RGB(12, 9, 10), .72f * a);
    ha_view(&pen, rr_ask.white, 0, 0, 1, 1, x, y - 42, w + 40, 2, 0, 0, ink, .9f * a);
    ha_view(&pen, rr_ask.white, 0, 0, 1, 1, x, y + 42, w + 40, 2, 0, 0, ink, .9f * a);
    ha_view(&pen, rt.tell, 0, 0, w / W, 1, x, y, w, H, 0, 0, ha_white(), a);
}
#endif
