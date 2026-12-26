/* Draws the Chaos Gate: night, the ruin that floats in it with the glowing circle, the altar above the circle, the soldier
 * in it, two sheets of paper, and what happens when a trait changes its place. What lies where and when is in rush_circle.h.
 * The ruin is the game's own chamber under the Hanging Gardens, read from the player's files like the battlefields on the
 * cards; the pictures of the traits, runes, light and mist are the game's too.
 * Included by rush_render.h after rush_tarot.h. */
#ifndef RUSH_GLOW_H
#define RUSH_GLOW_H
#include "rush_circle.h"

enum { CG_MAP = 62,                                          /* the chamber, by the game's number */
       CG_LEFT = -40, CG_TOP = -20, CG_WIDE = 2000, CG_HIGH = 880, CG_FINE = 3, CG_COARSE = 2,               /* the part of the screen its picture covers, 3 dots for 2 */
       CG_ROOM = CA_ROOM, CG_SHEET = GC_W + 2 * CG_ROOM, CG_SHEETS_W = 2 * CG_SHEET, CG_SHEETS_H = GC_H + 2 * CG_ROOM,
       CG_WORDS_W = 1024, CG_WORDS_H = 492, CG_STEPS_W = RA_W, CG_STEPS_H = RA_CELL,
       CG_INFO_W = 1480 };                                   /* the line on top is shorter here: beside it stands what one can pay with */
static const float CG_UNIT = 58.f, CG_CX = 14.16f, CG_CY = 12.35f;                                              /* dots for one step of the map; the middle of the circle, from the corner of the map's box */
/* Everything written on the two sheets; they are painted again when one of these changes. */
typedef struct {
    uint8_t row[GC_ROWS], look[GC_ROWS], worn[3], note[3], hot[3], merge, merging, sex, leave;
    uint16_t top, count, job;
    int book;
    wchar_t name[32];
} CgSheet;
enum { CG_HOT = 1, CG_HELD = 2, CG_PICKED = 4, CG_OTHER = 8, CG_ASKED = 16 };                                 /* look; CG_PICKED: in the list for three become one */
typedef struct { uint8_t altar[3], sold, of; unsigned oberyth; wchar_t bye[32]; } CgWords;
typedef struct { uint32_t key; ID3D11ShaderResourceView *art; const RushBody *walk; } CgBody;
static struct {
    ID3D11PixelShader *sky, *ruin; ID3D11SamplerState *mirror;
    ID3D11ShaderResourceView *book, *sheets, *words;
    CgSheet sheet; CgWords word;
    CgBody body, before; uint64_t changed;
    ID3D11ShaderResourceView *back; uint64_t back_at;        /* somebody who leaves: six steps from behind, standing from behind, standing */
    uint64_t act_at; float from_x, from_y, warm[RUSH_UNITS]; uint64_t last;
    float orb[3];
} cg;
static void cg_forget(CgBody *b) { RR_RELEASE(b->art); memset(b, 0, sizeof *b); }
static void cg_release(void) {
    RR_RELEASE(cg.sky); RR_RELEASE(cg.ruin); RR_RELEASE(cg.mirror); RR_RELEASE(cg.book); RR_RELEASE(cg.sheets); RR_RELEASE(cg.words); RR_RELEASE(cg.back);
    cg_forget(&cg.body); cg_forget(&cg.before);
    memset(&cg, 0, sizeof cg);
}
/* sky: mist that drifts, stars that twinkle, a glow behind the circle. more: time, the drift. ruin: what is black in the
 * picture of the map is nothing, so its walls end in the night. */
static const char cg_shader[] =
    "cbuffer C:register(b0){float4 card,turn,roll,rect,spin,uv,tint,clp;} cbuffer F:register(b1){float4 more,glow;}"
    "Texture2D t:register(t0),n:register(t1); SamplerState s:register(s0),w:register(s1);"
    "struct O{float4 p:SV_Position;float2 u:T;float2 l:L;};"
    "float hash(float2 p){return frac(sin(dot(p,float2(127.1,311.7)))*43758.5453);}"
    "float star(float2 p,float size,float rare){float2 g=floor(p/size),q=frac(p/size)-.5;float r=hash(g);"
    "float2 o=float2(hash(g+7.3),hash(g+3.1))*.7-.35;float d=length(q-o)*size,big=hash(g+5.9);"
    "float tw=.62+.38*sin(more.x*(.7+2.2*hash(g+1.7))+r*40);"
    "return step(rare,r)*tw*((.35+.65*big)*exp(-d*d/(.7+1.6*big*big))+.10*big*exp(-d*d/26));}"
    "float4 sky(O i):SV_Target{clip(float4(i.l-clp.xy,clp.zw-i.l));float2 q=i.l;"
    "float f=n.Sample(w,q/float2(1500,900)+more.yz).a*.6+n.Sample(w,q/float2(720,470)-more.zy*1.7).a*.4;"
    "float2 e=(q-glow.xy)/float2(820,430);float h=exp(-dot(e,e));"
    "float3 c=float3(.006,.011,.034)+float3(.020,.050,.165)*f*f*(1.5+h)+float3(.02,.07,.22)*h*glow.z;"
    "float2 z=q+float2(more.x*1.5,0);c+=(star(z,46,.62)+star(z*1.0+19,83,.55)*1.3+star(q+float2(more.x*3.2,7),140,.5)*1.6)*float3(.78,.90,1.0)*(1-.55*h);"
    "return float4(c,1)*tint;}"
    "float4 ruin(O i):SV_Target{clip(float4(i.l-clp.xy,clp.zw-i.l));float4 c=t.Sample(s,i.u);float a=saturate(max(c.r,max(c.g,c.b))*9-.12)*c.a;"
    "float2 e=(i.l-glow.xy)/float2(330,180);float h=exp(-dot(e,e));"
    "c.rgb=c.rgb*(1.12+.5*h*glow.z)+float3(.02,.06,.16)*h*glow.z;return float4(c.rgb*tint.rgb,a*tint.a);}";
static void cg_init(ID3D11Device *d, __typeof__(&D3DCompile) compile) {
    static const char *const name[2] = {"sky", "ruin"};
    ID3D11PixelShader **const to[2] = {&cg.sky, &cg.ruin};
    D3D11_SAMPLER_DESC sd = {.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR, .AddressU = D3D11_TEXTURE_ADDRESS_MIRROR, .AddressV = D3D11_TEXTURE_ADDRESS_MIRROR,
        .AddressW = D3D11_TEXTURE_ADDRESS_MIRROR, .ComparisonFunc = D3D11_COMPARISON_NEVER, .MaxAnisotropy = 1, .MaxLOD = D3D11_FLOAT32_MAX};
    for (unsigned i = 0; i < 2; ++i) {
        ID3DBlob *p = NULL;
        if (SUCCEEDED(compile(cg_shader, sizeof cg_shader - 1, NULL, NULL, NULL, name[i], "ps_4_0", 0, 0, &p, NULL)))
            ID3D11Device_CreatePixelShader(d, p->lpVtbl->GetBufferPointer(p), p->lpVtbl->GetBufferSize(p), NULL, to[i]);
        RR_RELEASE(p);
    }
    ID3D11Device_CreateSamplerState(d, &sd, &cg.mirror);
}

/* ---- the two sheets of paper ---- */
static uint32_t cg_ink(unsigned rank) { return ch_colour(&(RushOffer){.kind = RG_GEAR, .tier = (uint8_t)rank}); }
static int cg_index(unsigned number) { const RushTrait *t = rush_trait(number); return t ? (int)(t - rush_traits) : -1; }
/* As much of a line as there is room for. */
static void cg_line(RcCanvas *c, unsigned font, int x, int y, int room, const wchar_t *s, uint32_t ink) {
    wchar_t cut[128];
    if (rc_fits(c, font, s, room)) { rc_text(c, font, x, y, s, ink, 0); return; }
    wcsncpy(cut, s, 120);
    cut[120] = 0;
    for (size_t n = wcslen(cut); n > 1; --n) {
        if (cut[n - 1] != L' ') continue;
        size_t k = n - 1;
        while (k && (cut[k - 1] == L',' || cut[k - 1] == L'.' || cut[k - 1] == L':')) --k;
        wcscpy(cut + k, L" ...");
        if (rc_fits(c, font, cut, room)) break;
    }
    rc_text(c, font, x, y, cut, ink, 0);
}
static void cg_paste(RiPic *to, const uint32_t *book, unsigned number, int x, int y, int side, int faint) {
    const int i = cg_index(number);
    uint32_t dots[HB_CELL * HB_CELL];
    RiPic cell = {HB_CELL, HB_CELL, dots};
    if (i < 0 || !book) return;
    for (int v = 0; v < HB_CELL; ++v) memcpy(dots + v * HB_CELL, book + (size_t)(i / HB_ACROSS * HB_CELL + v) * HB_W + i % HB_ACROSS * HB_CELL, HB_CELL * 4);
    if (faint) for (int k = 0; k < HB_CELL * HB_CELL; ++k) dots[k] = (dots[k] & 0xffffffu) | (dots[k] >> 24) * 70 / 255 << 24;
    ca_sized(to, &cell, x - side / 2, y - side / 2, side, side);
}
static void cg_paint_sheets(uint32_t *pixels, const CgSheet *k) {
    enum { ICON = (GC_ICON * HB_CELL + 34) / 68 };
    RiPic to = {CG_SHEETS_W, CG_SHEETS_H, pixels}, p;
    RcCanvas c;
    const uint32_t *book = ha_booked();
    const uint32_t soft = RC_RGB(118, 104, 94), pale = RC_RGB(156, 144, 134), brown = RC_RGB(150, 84, 16), red = RC_RGB(172, 60, 40);
    const int ox = CG_ROOM, oy = CG_ROOM, rx = CG_SHEET + CG_ROOM;
    wchar_t s[64];
    memset(pixels, 0, (size_t)CG_SHEETS_W * CG_SHEETS_H * 4);
    for (int i = 0; i < 2; ++i) ca_copy(&to, (RaPart){(short)(i * CG_SHEET), 0, CG_SHEET, CG_SHEETS_H}, "cg_paper");
    if (!rc_open(&c, pixels, CG_SHEETS_W, CG_SHEETS_H)) return;
    /* What nobody wears. */
    rc_text(&c, RF_HEAD, ox + 32, oy + 36, L"TRAITS", rc_bar, 0);
    swprintf(s, 64, L"%u", k->count);
    rc_text(&c, RF_HEAD, ox + GC_W - 32, oy + 36, s, rc_gold, RC_RIGHT_ALIGN);
    for (int i = 0; i < GC_ROWS; ++i) {
        const RushTrait *t = rush_trait(k->row[i]);
        const int y = oy + gc_row_y(i) - GC_TOP, look = k->look[i];
        if (!t) continue;
        if (look & CG_PICKED) ca_box(&to, ox + 12, y - 35, GC_W - 24, 70, 8, RI_INK(178, 120, 235, 110));
        if (look & (CG_HOT | CG_HELD)) ca_box(&to, ox + 12, y - 35, GC_W - 24, 70, 8, RI_INK(255, 208, 96, look & CG_HELD ? 190 : 140));
        cg_paste(&to, book, t->number, ox + GC_LIST_X - GC_LEFT, y, ICON, look & (CG_HELD | CG_OTHER));
        const int room = GC_W - 88 - 28 - (look & CG_PICKED ? 34 : 0);
        rc_text(&c, rc_fits(&c, RF_BODY, t->name, room) ? RF_BODY : RF_SMALL, ox + 88, y - 3, t->name, look & CG_OTHER ? pale : rc_ink, 0);
        cg_line(&c, RF_TINY, ox + 88, y + 23, room, t->line, look & CG_OTHER ? pale : soft);
        if (look & CG_PICKED) {
            swprintf(s, 64, L"%u", (unsigned)look >> 5);
            ca_box(&to, ox + GC_W - 56, y - 16, 32, 32, 16, RI_INK(120, 64, 190, 255));
            rc_text(&c, RF_SMALL, ox + GC_W - 40, y + 9, s, rc_white, RC_CENTRE);
        }
    }
    if (!k->count) {
        rc_text(&c, RF_BODY, ox + GC_W / 2, oy + 214, L"No trait is loose", rc_ink, RC_CENTRE);
        ca_centre(&c, RF_SMALL, ox + GC_W / 2, oy + 254, GC_W - 90, 29, 4, L"The altar sells them, and the Palace of the Dead pays with them.", soft);
    }
    if (k->count > GC_ROWS) {
        const int all = GC_ROWS * GC_ROW - 8, long_ = max(all * GC_ROWS / k->count, 24), at = (all - long_) * k->top / max(k->count - GC_ROWS, 1);
        ca_box(&to, ox + GC_W - 13, oy + GC_LIST - GC_TOP + 4, 6, all, 3, RI_INK(120, 104, 92, 90));
        ca_box(&to, ox + GC_W - 13, oy + GC_LIST - GC_TOP + 4 + at, 6, long_, 3, RI_INK(122, 82, 40, 255));
    }
    /* Three become one. */
    {
        const int y = oy + GC_MERGE - GC_TOP + 2, tall = GC_MERGE_H - 6, ready = k->merging == 4;
        ca_box(&to, ox + 16, y, GC_W - 32, tall, 9, ready ? RI_INK(150, 84, 200, 255) : RI_INK(150, 120, 84, 255));
        ca_box(&to, ox + 18, y + 2, GC_W - 36, tall - 4, 8, k->merge & CG_ASKED ? RI_INK(255, 196, 96, 255) : k->merge & CG_HOT ? RI_INK(250, 218, 140, 255) : RI_INK(233, 225, 212, 255));
        if (k->merging && !ready) swprintf(s, 64, L"%u of 3 picked", k->merging - 1u);
        else wcscpy(s, ready ? L"Make them one" : L"Three become one");
        rc_text(&c, RF_BODY, ox + GC_W / 2, y + 31, s, ready ? RC_RGB(96, 40, 150) : brown, RC_CENTRE);
    }
    /* The soldier in the circle. */
    if (*k->name) {
        const RushName *job = rush_data.names + k->job;
        wcsncpy(s, k->sex ? job->her : job->one, 63);
        s[63] = 0;
        CharUpperW(s);
        rc_text(&c, RF_HEAD, rx + 32, oy + 36, s, rc_bar, 0);
        rc_text(&c, rc_fits(&c, RF_FUNDS, k->name, GC_W - 40) ? RF_FUNDS : RF_GOTH, rx + GC_W / 2, oy + 90, k->name, rc_ink, RC_CENTRE);
        for (int i = 0; i < 3; ++i) {
            const RushTrait *t = rush_trait(k->worn[i]);
            const int y = oy + gc_slot_y(i) - GC_TOP, x = rx + GC_SLOT_X - GC_RIGHT, room = GC_W - 88 - 22;
            if (k->hot[i]) ca_box(&to, rx + 12, y - 38, GC_W - 24, 76, 8, k->hot[i] & CG_ASKED ? RI_INK(255, 176, 84, 200) : RI_INK(255, 208, 96, 140));
            if (t) {
                cg_paste(&to, book, t->number, x, y, ICON, 0);
                rc_text(&c, rc_fits(&c, RF_BODY, t->name, room) ? RF_BODY : RF_SMALL, rx + 88, y - 3, t->name, rc_ink, 0);
                cg_line(&c, RF_TINY, rx + 88, y + 23, room, k->note[i] == PG_WAITS && *t->needs ? t->needs : k->note[i] == PG_SAME ? L"Same as another: the better counts" : k->note[i] == PG_BODY ? L"Does not have the body for it" : t->line, k->note[i] ? red : soft);
            } else {
                ca_box(&to, x - 28, y - 28, 56, 56, 11, RI_INK(156, 142, 130, 255));
                ca_box(&to, x - 26, y - 26, 52, 52, 10, RI_INK(218, 210, 200, 255));
                rc_text(&c, RF_BODY, rx + 88, y - 3, L"Empty", pale, 0);
                rc_text(&c, RF_TINY, rx + 88, y + 23, L"Any trait fits", pale, 0);
            }
        }
        const int y = oy + GC_PLACES - GC_TOP + 3 * GC_PLACE + 10;
        ca_line(&to, rx + 26, y, GC_W - 52);
        rc_text(&c, RF_SMALL, rx + 28, y + 42, L"Take a trait back", rc_ink, 0);
        swprintf(s, 64, L"%u", PG_BACK);
        const int w = rc_text(&c, RF_BODY, rx + GC_W - 30, y + 42, s, rc_ink, RC_RIGHT_ALIGN);
        int x = rx + GC_W - 30 - w;
        if (ca_view(&p, "times")) { x -= p.w + 7; ri_over(&to, &p, x, y + 42 - p.h); }
        if (ca_view(&p, "it1149")) ca_sized(&to, &p, x - 46, y + 13, 42, 42);
        ca_line(&to, rx + 26, y + 66, GC_W - 52);
        ca_centre(&c, RF_TINY, rx + GC_W / 2, y + 90, GC_W - 56, 26, 2, L"Giving is free. A soldier who falls for good takes the traits along.", soft);
        /* Farewell. */
        const int by = oy + GC_MERGE - GC_TOP + 2, tall = GC_MERGE_H - 6, sure = k->leave & CG_ASKED;
        ca_box(&to, rx + 16, by, GC_W - 32, tall, 9, sure ? RI_INK(172, 60, 40, 255) : RI_INK(150, 120, 84, 255));
        ca_box(&to, rx + 18, by + 2, GC_W - 36, tall - 4, 8, k->leave & CG_HELD ? RI_INK(246, 150, 120, 255) : sure ? RI_INK(255, 196, 140, 255) : k->leave & CG_HOT ? RI_INK(250, 218, 140, 255) : RI_INK(233, 225, 212, 255));
        rc_text(&c, RF_BODY, rx + GC_W / 2, by + 31, k->leave & CG_HELD ? L"Farewell for good" : sure ? L"Really say farewell?" : L"Say farewell", k->leave & CG_OTHER ? pale : sure ? red : brown, RC_CENTRE);
    }
    rc_close(&c);
}
/* Names and prices above the circle, what one can pay with, and what is given just now. */
static RaPart cg_name(int k) { return (RaPart){(short)(340 * k), 0, 336, 64}; }
static RaPart cg_price(int k) { return (RaPart){(short)(340 * k), 64, 336, 64}; }
static const RaPart cg_coin = {344, 130, 52, 52}, cg_count = {0, 128, 336, 64}, cg_given = {0, 192, 1024, 64}, cg_does = {0, 256, 1024, 64}, cg_head = {0, 322, 1024, 100}, cg_bye = {0, 424, 1024, 64};
static void cg_paint_words(uint32_t *pixels, const CgWords *k) {
    RiPic to = {CG_WORDS_W, CG_WORDS_H, pixels};
    wchar_t s[32];
    memset(pixels, 0, (size_t)CG_WORDS_W * CG_WORDS_H * 4);
    for (int i = 0; i < 3; ++i) {
        const RushTrait *t = rush_trait(k->altar[i]);
        if (!t || k->sold >> i & 1) continue;
        ha_words_on(pixels, CG_WORDS_W, cg_name(i), RF_BODY, t->name, rc_white, RC_CENTRE);
        swprintf(s, 32, L"\x00d7 %u", 1u << t->rank);
        ha_words_on(pixels, CG_WORDS_W, cg_price(i), RF_BODY, s, rc_gold, 0);
    }
    swprintf(s, 32, L"\x00d7 %u", k->oberyth);
    ha_words_on(pixels, CG_WORDS_W, cg_count, RF_INFO, s, rc_gold, 0);
    const RushTrait *t = rush_trait(k->of);
    if (t) { ha_words_on(pixels, CG_WORDS_W, cg_given, RF_FUNDS, t->name, rc_white, RC_CENTRE); ha_words_on(pixels, CG_WORDS_W, cg_does, RF_PLACE, t->line, RC_RGB(206, 222, 240), RC_CENTRE); }
    if (*k->bye) { wchar_t line[64]; swprintf(line, 64, L"Farewell, %ls", k->bye); ha_words_on(pixels, CG_WORDS_W, cg_bye, RF_FUNDS, line, rc_white, RC_CENTRE); }
    ca_copy(&to, cg_coin, "it1149");
    ca_copy(&to, cg_head, "cg_head");
}

/* ---- render thread: what this moment needs ---- */
static int cg_awake(const RushGate *g, uint64_t now) { return !g->out && (int64_t)(now - g->at) >= GC_RISE / 2; }
static int cg_alone(const RushGate *g, uint64_t now) { return !g->out && (int64_t)(now - g->at) >= GC_RISE; }        /* nothing of the main screen shines through */
static void cg_ruin(uint64_t now) {
    static int at = -1;
    RrMap *m = rr_map + RS_GATE;
    if (!rr.view) return;
    if (at < 0) { for (unsigned i = 0; i < rush_data.n_maps; ++i) if (rush_data.maps[i].id == CG_MAP) at = (int)i; if (at < 0) return; }
    if (!m->known) {
        m->known = 1;
        m->card = (RushCard){.map = (uint16_t)at, .start = rush_data.maps[at].first};
        rs_ask(RS_GATE, &m->card);
    }
    RsScene *s = InterlockedExchangePointer((void *volatile *)&rs_mail.inbox[RS_GATE], NULL);
    if (s && s->seq == (unsigned)rs_mail.seq[RS_GATE] && s->n_vertices && !m->mesh) {
        const unsigned wide = CG_WIDE * CG_FINE / CG_COARSE, high = CG_HIGH * CG_FINE / CG_COARSE;
        const float fine = (float)CG_FINE / CG_COARSE, unit = CG_UNIT * fine;
        D3D11_TEXTURE2D_DESC td = {.Width = wide, .Height = high, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_D32_FLOAT, .SampleDesc = {1, 0}, .BindFlags = D3D11_BIND_DEPTH_STENCIL};
        ID3D11Texture2D *t = NULL;
        ID3D11DepthStencilView *depth = NULL;
        if (rr_map_make(rr.device, m, s, wide, high, 1) && SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, NULL, &t)) &&
            SUCCEEDED(ID3D11Device_CreateDepthStencilView(rr.device, (ID3D11Resource *)t, NULL, &depth))) {
            rr_map_run(rr.ctx, m, depth, (float)wide, (float)high, unit, m->box[0] + CG_CX, m->box[1] + CG_CY + ((float)(CG_TOP + CG_HIGH / 2) - GC_MID) / CG_UNIT, 0);
            m->drawn = 1;
            m->ready = now;
        }
        RR_RELEASE(depth); RR_RELEASE(t);
        for (unsigned i = 0; i <= RS_DECOR; ++i) RR_RELEASE(m->sheet[i]);                  /* one picture is enough; the vertices stay as the mark that it is done */
        if (!m->drawn) { RR_RELEASE(m->picture); RR_RELEASE(m->target); }
    }
    rs_free(s);
}
static CgSheet cg_wants(const RushFrame *f, uint64_t now) {
    const RushGate *g = &f->gate;
    CgSheet k;
    memset(&k, 0, sizeof k);
    const unsigned shown = gc_shown(g, now), who = min(g->who, RUSH_UNITS - 1u), pick = g->merging > 1 ? g->picked[0] - 1u : 0;
    const RushTrait *first = g->merging > 1 && pick < g->loose_count ? rush_trait(g->loose[pick]) : NULL;
    const int free_ = !g->forging && !g->out && !gc_rite(g);
    k.top = (uint16_t)g->top; k.count = (uint16_t)shown; k.merging = (uint8_t)g->merging;
    k.book = ha_booked() != NULL;
    for (unsigned i = 0; i < GC_ROWS && g->top + i < shown; ++i) {
        const unsigned at = g->top + i;
        const RushTrait *t = rush_trait(g->loose[at]);
        k.row[i] = g->loose[at];
        if (free_ && g->zone == RZ_LOOSE && g->row == at) k.look[i] |= CG_HOT;
        if (g->held == at + 1) k.look[i] |= CG_HELD;
        for (unsigned n = 0; n < 3 && g->merging; ++n) if (g->picked[n] == at + 1) k.look[i] |= (uint8_t)(CG_PICKED | (n + 1) << 5);
        if (g->merging && t && first && first->rank != t->rank) k.look[i] |= CG_OTHER;
    }
    if (free_ && g->zone == RZ_MERGE) k.merge = (uint8_t)(CG_HOT | (g->asked ? CG_ASKED : 0));
    if (g->who >= f->units || gc_left(g)) return k;                          /* nobody stands there: an empty sheet */
    if (free_ && g->zone == RZ_LEAVE) k.leave = (uint8_t)(CG_HOT | (g->asked ? CG_ASKED : 0) | (g->asked && (g->asked - 1u) % 128 ? CG_HELD : 0));
    if (!g->parting) k.leave |= CG_OTHER;
    for (unsigned i = 0; i < 3; ++i) {
        if (!gc_hides(g, now, i) && !(g->act == GA_LEAVE && (int64_t)(now - g->act_at) >= LV_LOOK + 200)) { k.worn[i] = g->worn[who][i]; k.note[i] = g->note[i]; }
        if (free_ && g->zone == RZ_WORN && g->row == i) k.hot[i] = (uint8_t)(CG_HOT | (g->asked ? CG_ASKED : 0));
    }
    k.job = f->unit[who].job; k.sex = f->unit[who].sex;
    wcsncpy(k.name, f->unit[who].name, 31);
    return k;
}
static ID3D11ShaderResourceView *cg_painted(ID3D11ShaderResourceView *old, unsigned w, unsigned h, const CgSheet *sheet, const CgWords *words) {
    uint32_t *pixels = malloc((size_t)w * h * 4);
    ID3D11ShaderResourceView *view = NULL;
    if (pixels) { if (sheet) cg_paint_sheets(pixels, sheet); else cg_paint_words(pixels, words); view = rr_texture(pixels, w, h); }
    free(pixels);
    if (!view) return old;
    RR_RELEASE(old);
    return view;
}
/* Somebody who goes, seen from behind. All pictures lie over the same foot. */
static void cg_behind(const RushGate *g) {
    const RushBody *w = rush_body(g->leaver.actor, g->leaver.family, g->leaver.palette, NULL);
    if (cg.back_at == g->act_at || !w || !w->steps) return;
    uint32_t *pixels = calloc((size_t)RA_W * (RA_CELLS + RA_CELL), 4);
    if (!pixels) return;
    const RushPose *first = w->pose + 1, *walk = w->back_steps ? w->back + 1 : w->pose + 1;
    const int x = RA_CELL / 2 - first->w / 2 - first->x, y = RA_FOOT - first->h - first->y;
    for (unsigned k = 0; k < 8; ++k) {
        const RushPose *s = k < 6 ? (k < (w->back_steps ? w->back_steps : w->steps) ? walk + k : NULL) : k == 6 && w->back_steps ? w->back : w->pose;
        if (s && s->px) ra_body(pixels, k, w, s, x + s->x, y + s->y);
    }
    ID3D11ShaderResourceView *view = rr_texture(pixels + (size_t)RA_CELLS * RA_W, CG_STEPS_W, CG_STEPS_H);
    free(pixels);
    if (!view) return;
    RR_RELEASE(cg.back);
    cg.back = view;
    cg.back_at = g->act_at;
}
/* The soldier's walk, enlarged later. The one before goes on until the new one is there. */
static void cg_walk(const RushFrame *f, uint64_t now) {
    if (f->gate.act == GA_LEAVE) { cg_behind(&f->gate); return; }
    const RushUnit *u = f->unit + min(f->gate.who, RUSH_UNITS - 1u);
    const uint32_t key = (uint32_t)u->actor << 16 | (uint32_t)u->family << 8 | u->palette;
    if (f->gate.who >= f->units || (cg.body.art && cg.body.key == key)) return;
    const RushBody *w = rush_body(u->actor, u->family, u->palette, NULL);
    if (!w || !w->steps) return;
    uint32_t *pixels = calloc((size_t)RA_W * (RA_CELLS + RA_CELL), 4);
    if (!pixels) return;
    for (unsigned k = 0; k < w->steps && k < 8; ++k) {
        const RushPose *first = w->pose + 1, *s = first + k;
        ra_body(pixels, k, w, s, RA_CELL / 2 - first->w / 2 - first->x + s->x, RA_FOOT - first->h - first->y + s->y);
    }
    ID3D11ShaderResourceView *view = rr_texture(pixels + (size_t)RA_CELLS * RA_W, CG_STEPS_W, CG_STEPS_H);
    free(pixels);
    if (!view) return;
    cg_forget(&cg.before);
    cg.before = cg.body;
    cg.body = (CgBody){key, view, w};
    cg.changed = now;
}
/* While the main screen lies still the ruin is got ready; in the place everything else as well. */
static void cg_update(const RushFrame *f, uint64_t now) {
    const RushGate *g = &f->gate;
    if (ha.gate) cg_ruin(now);
    if (!g->open) return;
    const uint32_t *book = ha_booked();
    if (!cg.book && book) cg.book = rr_texture(book, HB_W, HB_H);
    const CgSheet want = cg_wants(f, now);
    if (!cg.sheets || memcmp(&want, &cg.sheet, sizeof want)) { cg.sheets = cg_painted(cg.sheets, CG_SHEETS_W, CG_SHEETS_H, &want, NULL); cg.sheet = want; }
    CgWords word;
    memset(&word, 0, sizeof word);
    memcpy(word.altar, g->altar, 3);
    word.sold = g->sold; word.oberyth = g->oberyth; word.of = g->act == GA_GIVE ? g->act_of[0] : gc_left(g) ? g->act_of[g->act_third & 3] : cg.word.of;
    if (g->act == GA_LEAVE) wcsncpy(word.bye, g->leaver.name, 31);
    if (!cg.words || memcmp(&word, &cg.word, sizeof word)) { cg.words = cg_painted(cg.words, CG_WORDS_W, CG_WORDS_H, NULL, &word); cg.word = word; }
    cg_walk(f, now);
}

/* ---- the brush ---- */
/* A part of a texture that is w by h. */
static void cg_part(ChPen *p, ID3D11ShaderResourceView *view, float w, float h, RaPart from, float x, float y, float size, float a) {
    ha_view(p, view, (float)from.x / w, (float)from.y / h, (float)from.w / w, (float)from.h / h, x, y, (float)from.w * size, (float)from.h * size, 0, 0, ha_white(), a);
}
static void cg_say(ChPen *p, RaPart from, float x, float y, float size, float a) { cg_part(p, cg.words, CG_WORDS_W, CG_WORDS_H, from, x, y, size, a); }
/* A trait's picture with its rim, `size` dots without it. */
static void cg_trait(ChPen *p, unsigned number, float x, float y, float size, float spin, float a) {
    const int i = cg_index(number);
    if (i < 0) return;
    ha_view(p, cg.book, (float)(i % HB_ACROSS) / HB_ACROSS, (float)(i / HB_ACROSS) / HB_DOWN, 1.f / HB_ACROSS, 1.f / HB_DOWN, x, y, size * HB_CELL / 64, size * HB_CELL / 64, spin, 0, ha_white(), a);
}
/* A ring of runes around something. */
static void cg_runes(ChPen *p, float x, float y, float size, float spin, uint32_t ink, float a) {
    if (!cg.mirror) return;
    ID3D11DeviceContext_PSSetSamplers(p->dc, 0, 1, &cg.mirror);
    ha_pic(p, HA_RUNE, 0, 0, 2, 2, x, y, size, size, spin, 0, ink, a);
    ha_crisp(p, 0);
}
/* Light behind a trait that hangs in the air or flies. */
static void cg_shine(ChPen *p, float x, float y, float size, uint32_t ink, float a) {
    ch_blend(p, 1);
    ha_put(p, ca_flash, x, y, size, size, 0, 0, ink, a);
    ch_blend(p, 0);
}
static unsigned cg_rank(unsigned number) { const RushTrait *t = rush_trait(number); return t ? t->rank : 0; }
static int cg_gold(const RushGate *g, unsigned unit) { return cg_rank(g->worn[unit][0]) == 3 && cg_rank(g->worn[unit][1]) == 3 && cg_rank(g->worn[unit][2]) == 3; }
static float cg_all(const RushFrame *f, uint64_t now) {
    const RushGate *g = &f->gate;
    return (float)f->fade / 255.f * ro_ease(ch_part((int64_t)(now - g->at), 0, GC_RISE)) * (g->out ? 1 - ro_ease(ch_part((int64_t)(now - g->out), 0, GC_CLOSE)) : 1);
}
/* How far three become one has gone, or how dark it is for a farewell; the soldier and the altar make room for it. */
static float cg_merging(const RushGate *g, uint64_t now) {
    const int64_t t = (int64_t)(now - g->act_at);
    return g->act == GA_MERGE ? ro_ease(ch_part(t, 0, GM_RISE)) : g->act == GA_LEAVE ? ro_ease(ch_part(t, 0, 700)) * (1 - ro_ease(ch_part(t, gc_end(g) - 420, 420))) : 0;
}

/* ---- the place ---- */
static void cg_glow(ChPen *p, float x, float y, float light) {
    float v[8] = {p->q.card[0], 0, 0, 0, x, y, light, 0};
    v[0] = cg.last ? (float)(cg.last % 3600000) / 1000.f : 0;
    v[1] = v[0] * .0021f; v[2] = .3f + .02f * sinf(v[0] * .07f);
    ID3D11DeviceContext_UpdateSubresource(p->dc, (ID3D11Resource *)ha.fire, 0, NULL, v, 0, 0);
    ID3D11DeviceContext_PSSetConstantBuffers(p->dc, 1, 1, &ha.fire);
    ID3D11DeviceContext_PSSetShaderResources(p->dc, 1, 1, &ha.view[HA_NOISE]);
    ID3D11DeviceContext_PSSetSamplers(p->dc, 1, 1, &ha.round);
}
static void cg_soldier(ChPen *p, const CgBody *b, float dy, uint64_t t, float in, float a, float glow) {
    if (!b->art || !b->walk || a <= 0) return;
    const int tall = b->walk->pose[0].h;
    const float zoom = tall <= 136 ? 2 : tall <= 180 ? 1.5f : 1.25f, wide = RA_CELL * zoom, w = wide * (.55f + .45f * in), h = wide * (1.25f - .25f * in);
    const unsigned k = ro_step(b->walk, t);
    const float u = (float)k / 8, y = GC_FOOT + dy - ((float)RA_FOOT - RA_CELL / 2.f) * h / RA_CELL;
    ha_put(p, ca_flash, GC_X, GC_FOOT + dy - 9, 74 * zoom, 24 * zoom, 0, 0, 0, .9f * a);
    ha_crisp(p, zoom == 2 && in >= 1);
    ha_view(p, b->art, u, 0, 1.f / 8, 1, GC_X, y, w, h, 0, 0, ha_white(), a);
    if (glow > 0) { ch_blend(p, 1); ha_view(p, b->art, u, 0, 1.f / 8, 1, GC_X, y, w, h, 0, 0, ha_white(), glow * a); ch_blend(p, 0); }
    ha_crisp(p, 0);
}
static void cg_draw_place(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushGate *g = &f->gate;
    const RrMap *m = rr_map + RS_GATE;
    const float all = cg_all(f, now), s = (float)(now % 3600000) / 1000.f, dt = cg.last && now > cg.last && now - cg.last < 200 ? (float)(now - cg.last) : 16, near_ = 1 - expf(-dt / 80);
    const float sway = 4.5f * sinf(s * .62f), beat = .86f + .14f * sinf(s * 1.7f), merging = cg_merging(g, now);
    const float open = ro_ease(ch_part((int64_t)(now - g->at), 140, GC_RISE));
    const int64_t act = g->act ? (int64_t)(now - g->act_at) : -1;
    const uint32_t white = ha_white(), blue = RC_RGB(84, 150, 255);
    cg.last = now;
    ChPen pen = ha_begin(dc, all);
    ch_clip(&pen, 0, 0, RC_W, GC_STRIP);
    ha_put(&pen, ca_white, 960, 540, RC_W + 8, RC_H + 8, 0, 0, RC_RGB(3, 5, 13), 1);
    if (cg.sky && cg.ruin && ha.fire && ha.round && ha.atlas) {
        cg_glow(&pen, GC_X, GC_MID + sway, beat + (g->act == GA_LEAVE ? .5f : 1.4f) * merging);
        ID3D11DeviceContext_PSSetShader(dc, cg.sky, NULL, 0);
        ha_put(&pen, ca_white, 960, GC_STRIP / 2.f, RC_W, GC_STRIP, 0, 0, white, 1);
        if (m->drawn) {
            ID3D11DeviceContext_PSSetShader(dc, cg.ruin, NULL, 0);
            ha_view(&pen, m->picture, 0, 0, 1, 1, CG_LEFT + CG_WIDE / 2.f, CG_TOP + CG_HIGH / 2.f + sway + 26 * (1 - open), CG_WIDE, CG_HIGH, 0, 0, white, ro_ease((float)(now - m->ready) / 420.f));
        }
        ID3D11DeviceContext_PSSetShader(dc, ch.ps, NULL, 0);
    }
    /* Light over the circle, and what rises from it. */
    ch_blend(&pen, 1);
    ha_put(&pen, ca_flash, GC_X, GC_MID + sway, 900, 430, 0, 0, blue, (.34f + .3f * merging) * beat * open);
    ha_put(&pen, ca_flash, GC_X, GC_MID - 210 + sway, 420, 900, 0, 0, blue, (.17f + .25f * merging) * open);
    for (unsigned i = 0; i < 13; ++i) {
        const float a = rr_noise(i * 3 + 211), b = rr_noise(i * 3 + 212), c = rr_noise(i * 3 + 213), v = s / (3.2f + 3 * c) + b, w = v - (float)(int)v, at = a * 6.2832f;
        ha_all(&pen, HA_FALL, GC_X + 250 * cosf(at), GC_MID + 90 * sinf(at) - 40 - 400 * w, 60 + 60 * c, 250 + 160 * b, 0, 0, RC_RGB(140, 190, 255), sinf(w * 3.14159f) * .30f * open);
    }
    ha_sparks(&pen, 34, 71, s * 1000, GC_X, GC_MID - 170, 620, 480, blue, .8f * open, 11);
    ch_blend(&pen, 0);
    /* The soldier. */
    {
        const float in = ro_ease((float)(now - cg.changed) / GC_STEP), show = g->act == GA_LEAVE ? 0 : 1 - .92f * merging;
        const unsigned who = min(g->who, RUSH_UNITS - 1u);
        const float lit = g->act == GA_GIVE && act > GV_FLY ? 1 - ch_part(act, GV_FLY, g->act_third ? GV_THIRD - GV_FLY : 700) : 0;
        if (cg_gold(g, who) && !(g->act == GA_GIVE && act < GV_FLY)) {
            /* Gold laid over the blue: added to it, it would only be white. */
            ha_put(&pen, ca_flash, GC_X, GC_FOOT - 84 + sway, 560, 560, 0, 0, RC_RGB(236, 150, 30), (.80f + .12f * sinf(s * 2.1f)) * show);
            ha_put(&pen, ca_rays, GC_X, GC_FOOT - 84 + sway, 640, 640, s * .2f, 0, RC_RGB(255, 196, 80), .55f * show);
            ch_blend(&pen, 1);
            ha_put(&pen, ca_flash, GC_X, GC_FOOT - 84 + sway, 300, 340, 0, 0, RC_RGB(255, 170, 60), .30f * show);
            ch_blend(&pen, 0);
        }
        if (in < 1 && cg.before.art) cg_soldier(&pen, &cg.before, sway, now, 1, (1 - in * 2) * show, 0);
        if (in < 1) { ch_blend(&pen, 1); ha_put(&pen, ca_flash, GC_X, GC_FOOT - 80 + sway, 460, 560, 0, 0, blue, (1 - in) * .9f); ha_put(&pen, ca_ring, GC_X, GC_FOOT - 8 + sway, 90 + 420 * in, 34 + 160 * in, 0, 0, white, (1 - in) * .8f); ch_blend(&pen, 0); }
        cg_soldier(&pen, &cg.body, sway, now, in, in * show * open, max(.10f * (float)cg_gold(g, who), .85f * lit * lit));
    }
    /* The altar: three for sale. */
    for (int k = 0; k < 3; ++k) {
        const RushTrait *t = rush_trait(g->altar[k]);
        const int hot = g->zone == RZ_ALTAR && g->row == (unsigned)k && !g->forging && !g->out && !gc_rite(g), gone = g->sold >> k & 1, asked = hot && g->asked;
        const float x = gc_orb[k][0], y0 = gc_orb[k][1], bob = 5 * sinf(s * 1.15f + 2.1f * (float)k), rise = ro_ease(ch_part((int64_t)(now - g->at), 200 + 90 * k, 420)), y = y0 + bob + 40 * (1 - rise);
        cg.orb[k] += ((hot ? 1.f : 0.f) - cg.orb[k]) * near_;
        const float lift = cg.orb[k], a = rise * (1 - .75f * merging);
        if (!t || gone) {
            ch_blend(&pen, 1);
            cg_runes(&pen, x, y0, 170, s * .05f, RC_RGB(90, 120, 190), (.20f + .2f * lift) * a);
            ch_blend(&pen, 0);
            continue;
        }
        const uint32_t ink = cg_ink(t->rank);
        ch_blend(&pen, 1);
        ha_put(&pen, ca_flash, x, y, 330 + 60 * lift, 330 + 60 * lift, 0, 0, ink, (.42f + .28f * lift + (asked ? .25f * sinf(s * 14) : 0)) * a);
        if (t->rank == 3) ha_put(&pen, ca_rays, x, y, 330, 330, s * .25f, 0, ink, .5f * a);
        cg_runes(&pen, x, y, 184 + 22 * lift, (k & 1 ? -.16f : .16f) * s * (1 + .0f * lift), ink, (.62f + .38f * lift) * a);
        if (hot) ha_put(&pen, ca_glow, x, y, 150, 170, 0, 0, asked ? RC_RGB(255, 226, 150) : ink, .55f * lift * a);
        ch_blend(&pen, 0);
        cg_trait(&pen, t->number, x, y + 6, 82 + 12 * lift, 0, .35f * a);
        cg_trait(&pen, t->number, x, y, 82 + 12 * lift, 0, a);
        ch_blend(&pen, 1);
        ha_sparks(&pen, 4 + 3u * t->rank, 80 + (unsigned)k, s * 1000, x, y - 10, 120, 150, ink, .8f * a, 9);
        ch_blend(&pen, 0);
        cg_say(&pen, cg_name(k), x, y0 + 88, 1 + .05f * lift, a);
        cg_say(&pen, cg_coin, x - 20, y0 + 126, .74f, a);
        cg_say(&pen, cg_price(k), x + 170, y0 + 122, 1, a);
    }
    /* The paper slides in from both sides. */
    if (cg.sheets) {
        const float left = 46 * (1 - open);
        const RaPart one = {0, 0, CG_SHEET, CG_SHEETS_H}, two = {CG_SHEET, 0, CG_SHEET, CG_SHEETS_H};
        cg_part(&pen, cg.sheets, CG_SHEETS_W, CG_SHEETS_H, one, GC_LEFT + GC_W / 2.f - left, GC_TOP + GC_H / 2.f, 1, open);
        cg_part(&pen, cg.sheets, CG_SHEETS_W, CG_SHEETS_H, two, GC_RIGHT + GC_W / 2.f + left, GC_TOP + GC_H / 2.f, 1, open);
    }
    ch_free(&pen);
}

/* ---- ceremonies, and what is in hand ---- */
static void cg_spot(ChPen *p, float x, float y, float v, uint32_t ink, float big) {                         /* it arrives: v from 0 to 1 */
    if (v <= 0 || v >= 1) return;
    ch_blend(p, 1);
    ha_put(p, ca_flash, x, y, (180 + 260 * v) * big, (150 + 220 * v) * big, 0, 0, ink, (1 - v) * 1.2f);
    ha_put(p, ca_ring, x, y, (50 + 230 * v) * big, (50 + 230 * v) * big, 0, 0, ha_white(), (1 - v) * .9f);
    ch_blend(p, 0);
}
/* From one place to another in an arch, with a tail of light. */
static void cg_flight(ChPen *p, unsigned trait, float x0, float y0, float x1, float y1, float v, float arch, float size0, float size1) {
    const uint32_t ink = cg_ink(cg_rank(trait));
    for (int k = 7; k >= 0; --k) {
        const float w = v - .035f * (float)k;
        if (w <= 0 || (k && v >= 1)) continue;
        const float e = ro_ease(w), x = x0 + (x1 - x0) * e, y = y0 + (y1 - y0) * e - arch * 4 * e * (1 - e), size = size0 + (size1 - size0) * e;
        if (k) { ch_blend(p, 1); ha_put(p, ca_flash, x, y, size * 1.5f, size * 1.5f, 0, 0, ink, .30f * (1 - (float)k / 8)); ha_put(p, ca_glint, x + 12 * sinf((float)k * 2.1f + v * 9), y + 12 * cosf((float)k * 1.7f + v * 7), 15, 15, 0, 0, ha_white(), .8f * (1 - (float)k / 8)); ch_blend(p, 0); }
        else { cg_shine(p, x, y, size * 3.2f, ink, .75f); cg_trait(p, trait, x, y, size, 0, 1); }
    }
}
/* A trait goes into the soldier. */
static void cg_give(ChPen *p, const RushFrame *f, int64_t t) {
    const RushGate *g = &f->gate;
    const unsigned who = min(g->who, RUSH_UNITS - 1u);
    const uint32_t ink = cg_ink(cg_rank(g->act_of[0])), white = ha_white();
    const float chest = GC_FOOT - 92;
    if (t < GV_FLY) { cg_flight(p, g->act_of[0], cg.from_x, cg.from_y, GC_X, chest, (float)t / GV_FLY, 130, GC_ICON, 64); return; }
    const float since = (float)(t - GV_FLY), span = (float)(gc_end(g) - GV_FLY), v = since / span, burst = min(since / 420, 1.f), big = g->act_third ? 1.25f : 1, fade = 1 - ro_ease((v - .72f) / .28f);
    const float beam = (1 - ro_ease((v - .35f) / .55f)) * ro_ease(since / 110), low = GC_MID + 6;
    ch_clip(p, 0, 0, RC_W, GC_STRIP);
    /* The place grows dark, a pillar of light stands behind the soldier, rings run out over the ground. */
    ha_put(p, ca_white, 960, GC_STRIP / 2.f, RC_W, GC_STRIP, 0, 0, RC_RGB(2, 3, 14), .62f * fade * ro_ease(since / 160));
    ch_blend(p, 1);
    ha_put(p, ca_shine, GC_X, low - 420, (190 + 70 * burst) * big, 900, 0, 0, ink, .62f * beam);
    ha_put(p, ca_shine, GC_X, low - 420, 74 * big, 900, 0, 0, white, .42f * beam);
    ha_put(p, ca_flash, GC_X, low, 620 * big, 230 * big, 0, 0, ink, .62f * beam);
    if (g->act_third) ha_put(p, ca_rays, GC_X, chest, 860, 860, since / 2300, 0, RC_RGB(255, 196, 96), .62f * fade * ro_ease(since / 300));
    for (int k = 0; k < (g->act_third ? 4 : 2); ++k) {
        const float w = (since - 170.f * (float)k) / 640;
        if (w > 0 && w < 1) ha_put(p, ca_ring, GC_X, low, 120 + 900 * w * big, 46 + 350 * w * big, 0, 0, k & 1 ? white : ink, (1 - w) * .9f);
    }
    ch_blend(p, 0);
    cg_soldier(p, &cg.body, 0, cg.last, 1, fade, .75f * (1 - ro_ease(since / 900)) + .12f);
    ch_blend(p, 1);
    if (burst < 1) { const float w = (1 - burst) * (1 - burst); ha_put(p, ca_flash, GC_X, chest, 320 + 520 * burst * big, 320 + 520 * burst * big, 0, 0, white, .9f * w); ha_put(p, ca_rays, GC_X, chest, 620 * big, 620 * big, since / 900, 0, ink, .9f * w); }
    for (unsigned i = 0; i < (g->act_third ? 60u : 34u); ++i) {
        const float a = rr_noise(i * 3 + 401), b = rr_noise(i * 3 + 402), c = rr_noise(i * 3 + 403), w = (since - 380 * c) / (700 + 700 * b);
        if (w <= 0 || w >= 1) continue;
        const float size = (i % 4 ? 17 + 16 * c : 34 + 22 * c) * (1 - .6f * w);
        ha_put(p, i % 4 ? ca_glint : ca_spark, GC_X + (a - .5f) * 420 * big + 26 * sinf(w * 8 + a * 7), GC_MID + 40 - (260 + 320 * b) * w, size, i % 4 ? size : size * .62f, 0, 0, i & 1 ? ink : white, 1 - w * w);
    }
    ch_free(p);
    ch_blend(p, 0);
    if (g->act_third) {
        /* All three are there: they circle the soldier once and go in together. */
        const float w = (since - 240) / 1050;
        for (int k = 0; k < 3 && w > 0 && w < 1; ++k) {
            const unsigned id = g->worn[who][k];
            const float at = 6.2832f * ((float)k / 3 + .9f * w * w + .35f * w), r = 200 * sinf(min(w * 1.7f, 1.f) * 1.5708f) * (1 - ro_ease((w - .62f) / .38f)), x = GC_X + r * cosf(at), y = chest + 10 + r * .42f * sinf(at), size = 62 + 14 * sinf(at);
            cg_shine(p, x, y, 200, cg_ink(cg_rank(id)), .8f);
            cg_trait(p, id, x, y, size, 0, 1);
        }
        cg_spot(p, GC_X, chest, (since - 1290) / 620, RC_RGB(255, 190, 90), 1.9f);
    }
    /* What it is. */
    const float word = ro_ease((since - 60) / 280) * fade;
    ha_put(p, ca_flash, GC_X, 796, 1300, 170, 0, 0, 0, .8f * word);
    cg_say(p, cg_given, GC_X, 784 + 10 * (1 - word), 1.12f, word);
    cg_say(p, cg_does, GC_X, 824 + 10 * (1 - word), 1, word);
    cg_spot(p, (float)(RC_ROW + RC_CELL * (int)who + 46 + 26 * (int)g->act_slot), RC_STONE, since / 520, ink, .55f);
    cg_spot(p, GC_SLOT_X, (float)gc_slot_y((int)g->act_slot), since / 520, ink, .8f);
}
/* ---- farewell ---- */
static void cg_figure(ChPen *p, unsigned cell, float y, float zoom, float a, float white) {
    const float size = RA_CELL * zoom, at = y - ((float)RA_FOOT - RA_CELL / 2.f) * zoom, u = (float)cell / 8;
    ha_crisp(p, zoom == 2);
    ha_view(p, cg.back, u, 0, 1.f / 8, 1, GC_X, at, size, size, 0, 0, ha_white(), a);
    if (white > 0) { ch_blend(p, 1); for (int k = 0; k < 3; ++k) ha_view(p, cg.back, u, 0, 1.f / 8, 1, GC_X, at, size, size, 0, 0, ha_white(), a * min(white * 1.5f, 1.f)); ch_blend(p, 0); }
    ha_crisp(p, 0);
}
/* Where a trait that has come loose hangs until it flies: beside the soldier, the new one in the middle. */
static void cg_hangs(unsigned k, unsigned n, int64_t t, float *x, float *y) {
    static const short at[3][3] = {{-1, 0, 0}, {-1, 1, 0}, {-1, 1, -1}};
    const float bob = 6 * sinf((float)t / 420 + 2.2f * (float)k);
    if (k == n) { *x = GC_X; *y = 452 + bob; return; }
    *x = GC_X + 210.f * (float)at[min(n, 3u) - 1][k] - (n == 3 && k == 2 ? 95 : 0) * 1.f;
    *y = (n == 3 && k == 2 ? 400.f : 520.f) + bob;
}
/* The soldier turns, walks off, stops and looks back once, and goes into the light. The traits stay in the air. */
static void cg_farewell(ChPen *p, const RushFrame *f, int64_t t) {
    const RushGate *g = &f->gate;
    const RushBody *w = rush_body(g->leaver.actor, g->leaver.family, g->leaver.palette, NULL);
    const uint32_t white = ha_white(), sun = RC_RGB(255, 226, 168), blue = RC_RGB(150, 196, 255);
    const unsigned n = min(g->act_third, 3u), fresh = g->act_of[n];
    const float dark = ro_ease(ch_part(t, 0, 700)) * (1 - ro_ease(ch_part(t, gc_end(g) - 420, 420))), s = (float)t / 1000;
    const float open = ro_ease(ch_part(t, 260, 760)), shut = ro_ease(ch_part(t, LV_GONE + 60, LV_SHUT - LV_GONE)), wide = open * (1 - shut), high = min(open * 1.6f, 1.f), gone = gc_gone(t), burst = ch_part(t, LV_GONE - 60, 620);
    ch_clip(p, 0, 0, RC_W, GC_STRIP);
    ha_put(p, ca_white, 960, GC_STRIP / 2.f, RC_W, GC_STRIP, 0, 0, RC_RGB(2, 3, 14), .70f * dark);
    /* The gate of light: a line first, then a door, a line again. */
    if (open > 0 && shut < 1) {
        const float live = .92f + .08f * sinf(s * 9) * sinf(s * 3.1f), top = 470 * high, mid = LV_Y - top * .42f, grow = 1 + .5f * gone;
        ch_blend(p, 1);
        ha_put(p, ca_rays, GC_X, mid, (300 + 640 * wide) * grow, (300 + 640 * wide) * grow, s * .16f, 0, sun, .42f * wide * live);
        ha_put(p, ca_flash, GC_X, mid, (120 + 620 * wide) * grow, 760 * high, 0, 0, blue, .55f * high * (1 - shut) * live);
        cg_runes(p, GC_X, mid, 300 + 190 * wide, s * .25f, blue, .55f * wide);
        ha_put(p, ca_shine, GC_X, LV_Y - top / 2, 36 + 270 * wide, top, 0, 0, sun, .85f * high * live);
        ha_put(p, ca_shine, GC_X, LV_Y - top / 2, 14 + 150 * wide, top * .96f, 0, 0, white, high * live);
        ha_put(p, ca_flash, GC_X, LV_Y + 4, 90 + 520 * wide, 40 + 120 * wide, 0, 0, sun, .75f * high * (1 - shut) * live);
        /* Its light on the ground, towards us. */
        ha_put(p, ca_flash, GC_X, LV_Y + 90, 60 + 330 * wide, 330 * wide, 0, 0, sun, .34f * wide * live);
        ha_sparks(p, 26, 141, (float)t * .8f, GC_X, LV_Y - 150, 330, 420, sun, wide, 13);
        ch_blend(p, 0);
    }
    /* The soldier, smaller with every step, and brighter. */
    if (cg.back && w && w->steps && t < LV_GONE) {
        const int walks = (t >= LV_WALK && t < LV_HALT) || t >= LV_ON + 160, looks = t < LV_TURN || (t >= LV_LOOK && t < LV_ON);
        const unsigned steps = w->back_steps ? w->back_steps : w->steps, step = w->back_steps ? ro_pace(steps, w->back_loop, w->back_time, (uint64_t)t) : ro_step(w, (uint64_t)t);
        const int tall = w->pose[0].h;
        const float zoom = (tall <= 136 ? 2 : tall <= 180 ? 1.5f : 1.25f) * (1 - .30f * gone), y = GC_FOOT + (LV_Y - GC_FOOT) * gone;
        const float glow = ro_ease((gone - .62f) / .34f), a = 1 - ro_ease(ch_part(t, LV_GONE - 210, 210));
        ha_put(p, ca_flash, GC_X, y - 9 + 14 * open, 70 * zoom, (24 + 26 * open) * zoom, 0, 0, 0, .85f * a);
        cg_figure(p, looks ? 7 : walks ? step : 6, y, zoom, a, glow + .10f * open);
    }
    if (burst > 0 && burst < 1) {
        const float v = (1 - burst) * (1 - burst);
        ch_blend(p, 1);
        ha_put(p, ca_flash, GC_X, LV_Y - 120, 500 + 1500 * burst, 420 + 1100 * burst, 0, 0, white, .95f * v);
        ha_put(p, ca_ring, GC_X, LV_Y, 100 + 900 * burst, 38 + 340 * burst, 0, 0, sun, 1 - burst);
        ch_blend(p, 0);
    }
    /* What the soldier wore comes loose with the look back and stays in the air. */
    ch_free(p);
    for (unsigned k = 0; k <= n; ++k) {
        const unsigned id = g->act_of[k];
        const int64_t from = k == n ? LV_NEW : LV_LOOK + 200 + 150 * (int64_t)k, flies = LV_FLY + LV_NEXT * (int64_t)k;
        if (!id || t < from) continue;
        const uint32_t ink = cg_ink(cg_rank(id));
        const float line = (float)gc_row_y((int)min((unsigned)g->loose_count - min(g->top, (unsigned)g->loose_count), (unsigned)GC_ROWS) - 1 - (int)(n - k));
        float x, y;
        cg_hangs(k, n, min(t, flies), &x, &y);
        if (t >= flies) {
            if (t < gc_lands(k)) cg_flight(p, id, x, y, GC_LIST_X, line, (float)(t - flies) / LV_LAND, 90, k == n ? 92 : 64, GC_ICON);
            else cg_spot(p, GC_LIST_X, line, (float)(t - gc_lands(k)) / 320, ink, .8f);
            continue;
        }
        const float in = ro_ease((float)(t - from) / 620), out = GC_FOOT + (LV_Y - GC_FOOT) * .5f - 80, x0 = GC_X, y0 = k == n ? LV_Y - 120.f : out, size = (k == n ? 92 : 64) * (.35f + .65f * in);
        const float px = x0 + (x - x0) * in, py = y0 + (y - y0) * in - 46 * sinf(in * 3.14159f);
        if (k == n) {
            ch_blend(p, 1);
            ha_put(p, ca_rays, px, py, 520 * in, 520 * in, s * .3f, 0, ink, .75f * in);
            cg_runes(p, px, py, 230 * in, -s * .3f, ink, .8f * in);
            if (in < 1) ha_put(p, ca_flash, px, py, 700, 700, 0, 0, white, (1 - in) * .8f);
            ch_blend(p, 0);
        }
        cg_shine(p, px, py, size * 3.4f, ink, .8f * in);
        cg_trait(p, id, px, py, size, 0, min(in * 2, 1.f));
        ch_blend(p, 1);
        ha_sparks(p, 7, 150 + k, (float)t, px, py, 130, 130, ink, .8f * in, 10);
        ch_blend(p, 0);
    }
    /* The words. */
    const float bye = ro_ease(ch_part(t, LV_LOOK - 100, 420)) * (1 - ro_ease(ch_part(t, LV_GONE - 100, 420))), word = fresh ? ro_ease(ch_part(t, LV_NEW + 120, 380)) * (1 - ro_ease(ch_part(t, LV_FLY + 100, 380))) : 0;
    ha_put(p, ca_flash, GC_X, 796, 1300, 170, 0, 0, 0, .8f * max(bye, word));
    cg_say(p, cg_bye, GC_X, 800 + 10 * (1 - bye), 1.16f, bye);
    cg_say(p, cg_given, GC_X, 784 + 10 * (1 - word), 1.12f, word);
    cg_say(p, cg_does, GC_X, 824 + 10 * (1 - word), 1, word);
}
/* Three rise from the list, circle each other and become one light. */
static void cg_merge(ChPen *p, const RushFrame *f, int64_t t) {
    const RushGate *g = &f->gate;
    const uint32_t ink = cg_ink(cg_rank(g->act_of[0])), next = cg_ink(min(cg_rank(g->act_of[0]) + 1u, 3u)), white = ha_white();
    const float mid = GC_FOOT - 130, rise = ro_ease((float)t / GM_RISE), run = ch_part(t, GM_RISE / 2, GM_MEET - GM_RISE / 2), shut = ro_ease((run - .45f) / .55f), r = 215 * (1 - shut), after = ch_part(t, GM_MEET, GM_END - GM_MEET);
    ha_put(p, ca_white, 960, GC_STRIP / 2.f, RC_W, GC_STRIP, 0, 0, RC_RGB(2, 3, 14), .66f * rise);
    ch_blend(p, 1);
    ha_put(p, ca_rays, GC_X, mid, 700 + 500 * run, 700 + 500 * run, (float)t / 1500, 0, ink, .6f * run * (1 - after));
    ha_put(p, ca_flash, GC_X, mid, 260 + 420 * run, 260 + 420 * run, 0, 0, next, .6f * run);
    cg_runes(p, GC_X, mid, 620 - 330 * shut, -run * run * 5, next, .7f * rise * (1 - after));
    cg_runes(p, GC_X, mid, 440 - 260 * shut, run * run * 7, ink, .6f * rise * (1 - after));
    ch_blend(p, 0);
    for (int back = 1; back >= 0 && t < GM_MEET; --back)
        for (int k = 0; k < 3; ++k) {
            const unsigned line = g->act_from >> 8 * k & 255;
            const float at = 6.2832f * ((float)k / 3 + 3.1f * run * run + .12f * rise), x1 = GC_X + r * cosf(at), y1 = mid + r * .5f * sinf(at), depth = sinf(at);
            if ((depth < 0) != back) continue;
            const float x0 = GC_LIST_X, y0 = line < GC_ROWS ? (float)gc_row_y((int)line) : GC_MERGE, x = x0 + (x1 - x0) * rise, y = y0 + (y1 - y0) * rise - 90 * 4 * rise * (1 - rise) * .5f;
            for (int e = 4; e && run > .1f; --e) {
                const float b = at - .16f * (float)e * (1 + 2 * run);
                ch_blend(p, 1);
                ha_put(p, ca_flash, GC_X + r * cosf(b), mid + r * .5f * sinf(b), 110 - 14 * (float)e, 110 - 14 * (float)e, 0, 0, ink, .34f * run);
                ch_blend(p, 0);
            }
            cg_shine(p, x, y, 230, ink, .7f);
            cg_trait(p, g->act_of[k], x, y, (GC_ICON + 26 * rise + 14 * depth * rise) * (1 - .45f * shut), 0, 1);
        }
    ch_blend(p, 1);
    ha_sparks(p, 40, 91, (float)t * 1.8f, GC_X, mid + 40, 640, 560, next, run, 15);
    if (after > 0) { ha_put(p, ca_flash, GC_X, mid, 500 + 3600 * after, 500 + 3600 * after, 0, 0, white, 1); ha_put(p, ca_ring, GC_X, mid, 200 + 1900 * after, 200 + 1900 * after, 0, 0, next, 1 - after); ha_put(p, ca_white, 960, 540, RC_W, RC_H, 0, 0, white, after * after); }
    ch_blend(p, 0);
}
/* One of three from the next rank, or of three other Legendary ones: cards like the prize of the Palace. */
static void cg_choice(ChPen *p, const RushFrame *f, uint64_t now, float step) {
    const RushGate *g = &f->gate;
    const int64_t t = (int64_t)(now - g->forge_at), since = g->taken ? (int64_t)(now - g->taken_at) : -1;
    const int there = ha.atlas && ha.shows.won == HA_FORGED && !memcmp(ha.shows.prize, g->forge, 3), ready = !g->taken && t >= GM_READY;
    const uint32_t white = ha_white(), ink = cg_ink(cg_rank(g->forge[0]));
    const float near_ = 1 - expf(-step / 70), gone = ro_ease(ch_part(since, GM_GO * 2 / 3, GM_GO / 3 + GM_LAND));
    if (t < 0) return;
    ha_put(p, ca_white, 960, 540, RC_W, RC_H, 0, 0, RC_RGB(5, 6, 14), .88f * (1 - gone));
    ch_blend(p, 1);
    ha_put(p, ca_flash, 960, CH_Y, 1900, 1300, 0, 0, ink, .20f * (1 - gone));
    ha_sparks(p, 34, 93, (float)t * .7f, 960, 560, 1900, 1160, ink, .7f * (1 - gone), 12);
    if (t < 460) { const float v = 1 - (float)t / 460; ha_put(p, ca_white, 960, 540, RC_W, RC_H, 0, 0, white, v * v); }
    ch_blend(p, 0);
    const float word = ro_ease(ch_part(t, 200, 420)) * (1 - ro_ease(ch_part(since, 0, 260)));
    cg_say(p, cg_head, 960, 160 - 24 * (1 - word), 1.25f - .25f * word, word);
    if (!there) return;
    const int last = (int)(g->taken ? g->taken - 1 : g->over % 3);
    for (int n = 0; n < 3; ++n) {
        const int k = (last + 1 + n) % 3, hot = k == last, mine = g->taken && hot;
        const RushTrait *r = rush_trait(g->forge[k]);
        if (!r) continue;
        float to_yaw = 0, to_pitch = 0;
        if (ready && hot) {
            if (f->mouse) { to_yaw = (float)(f->pointer_x - ch_x(k)) / (CH_W / 2.f) * .15f; to_pitch = (float)(f->pointer_y - CH_Y) / (CH_H / 2.f) * .09f; }
            else { to_yaw = .075f * sinf((float)t / 900.f); to_pitch = .04f * sinf((float)t / 1300.f); }
            if (to_yaw > .17f || to_yaw < -.17f || to_pitch > .11f || to_pitch < -.11f) to_yaw = to_pitch = 0;
        }
        ha.lift[k] += ((ready && hot) || mine ? 1 - ha.lift[k] : -ha.lift[k]) * near_;
        ha.yaw[k] += (to_yaw - ha.yaw[k]) * near_; ha.pitch[k] += (to_pitch - ha.pitch[k]) * near_;
        const float fly = ch_part(t, GM_CARD * k, GM_CARD_FLY), left = (1 - fly) * (1 - fly) * (1 - fly), flip = ch_part(t, GM_TURN_AT + GM_TURN_NEXT * k, GM_TURN), lift = ha.lift[k], faced = (float)(t - GM_TURN_AT - GM_TURN_NEXT * k - GM_TURN / 2);
        if (fly <= 0) continue;
        /* They come out of the light in the middle. */
        float x = (float)ch_x(k) + (960 - (float)ch_x(k)) * left, y = CH_Y - 12 * lift, size = (1 - .9f * left) * (1 + .035f * lift) * (1 + .07f * sinf(flip * 3.14159f)), roll = (float)(k - 1) * 1.1f * left, shown = min(fly * 4, 1.f);
        if (mine) {
            const float v = ro_ease(ch_part(since, 0, GM_GO)), hx = GC_LIST_X, hy = (float)gc_row_y((int)min((unsigned)g->loose_count - g->top, (unsigned)GC_ROWS) - 1);
            x += (hx - x) * v; y += (hy - y) * v - 190 * v * (1 - v); size *= 1 - .9f * v; roll = -.5f * v; shown = 1 - ch_part(since, GM_GO - 90, 130);
        } else if (g->taken) { const float v = ch_part(since, 0, 430); y += 520 * v * v; roll = (float)(k - last) * .16f * v; size *= 1 - .12f * v; shown = 1 - v; }
        if (shown <= 0) continue;
        const float whole = p->all;
        p->all *= shown;
        ch_card(p, x, y, size, 0, 0, roll);
        ha_shadow(p, CH_W, CH_H, .6f);
        ch_blend(p, 1);
        if (faced > 0 && faced < 800) { const float v = faced / 800; ha_put(p, ca_flash, 0, 0, 760 + 800 * v, 900 + 800 * v, 0, 0, ink, (1 - v) * (1 - v)); }
        ha_put(p, ca_glow, 0, 0, ca_glow.w, ca_glow.h, 0, 0, ink, (flip < .5f ? .5f : lift) * (.72f + .28f * sinf((float)t / 300.f)));
        ch_blend(p, 0);
        p->dim = (1 - .45f * (ready || g->taken ? 1 - lift : 0)) * (.5f + .5f * fabsf(cosf(flip * 3.14159f)));
        if (flip < .5f) { ch_card(p, x, y, size, flip * 3.14159f, 0, roll); ha_put(p, ca_back, 0, 0, CA_WIDE, CA_TALL, 0, 0, white, 1); }
        else { ch_card(p, x, y, size, (flip - 1) * 3.14159f + ha.yaw[k], ha.pitch[k], roll); ha_treasure(p, k, r->rank, 0, (float)t, lift); }
        p->dim = 1;
        p->all = whole;
        ch_flat(p);
        if (mine) cg_spot(p, GC_LIST_X, (float)gc_row_y((int)min((unsigned)g->loose_count - g->top, (unsigned)GC_ROWS) - 1), ch_part(since, GM_GO - 60, GM_LAND + 60), ink, 1);
    }
    ch_flat(p);
}
/* Over the portrait and the row: flying traits, light, cards, the trait in hand, the band with what one can pay with. */
static void cg_draw_rite(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushGate *g = &f->gate;
    const float step = ha.last && now > ha.last && now - ha.last < 200 ? (float)(now - ha.last) : 16;
    const int64_t t = g->act ? (int64_t)(now - g->act_at) : -1;
    ha.last = now;
    if (!ha.atlas) return;
    ChPen pen = ha_begin(dc, cg_all(f, now));
    if (g->act && cg.act_at != g->act_at) {
        cg.act_at = g->act_at;
        cg.from_x = f->mouse ? (float)f->pointer_x + 40 : GC_LIST_X;
        cg.from_y = f->mouse ? (float)f->pointer_y + 34 : (float)gc_row_y((int)min(g->act_from, (unsigned)GC_ROWS - 1u));
    }
    const float last = (float)gc_row_y((int)min((unsigned)g->loose_count - min(g->top, (unsigned)g->loose_count), (unsigned)GC_ROWS) - 1);
    if (g->act == GA_GIVE) cg_give(&pen, f, t);
    if (g->act == GA_BACK || g->act == GA_BUY) {
        const uint32_t ink = cg_ink(cg_rank(g->act_of[0]));
        const int buys = g->act == GA_BUY, k = (int)(g->act_from % 3);
        const float x = buys ? gc_orb[k][0] : (float)GC_SLOT_X, y = buys ? gc_orb[k][1] : (float)gc_slot_y(k);
        cg_spot(&pen, x, y, (float)t / 460, ink, buys ? 1.5f : 1);
        if (t < GB_FLY) cg_flight(&pen, g->act_of[0], x, y, GC_LIST_X, last, (float)t / GB_FLY, buys ? 60 : 150, buys ? 82 : GC_ICON, GC_ICON);
        else cg_spot(&pen, GC_LIST_X, last, (float)(t - GB_FLY) / (GB_END - GB_FLY), ink, .9f);
    }
    if (g->act == GA_MERGE) cg_merge(&pen, f, t);
    if (g->act == GA_LEAVE) cg_farewell(&pen, f, t);
    if (g->forging) cg_choice(&pen, f, now, step);
    if (g->held && !g->act && !g->out && g->held <= g->loose_count) {
        /* In hand: beside the pointer, or over the soldier in the row. */
        const unsigned id = g->loose[g->held - 1];
        const float bob = 4 * sinf((float)(now % 100000) / 260.f);
        float x = (float)f->pointer_x + 40, y = (float)f->pointer_y + 34 + bob;
        if (!f->mouse) {
            x = GC_LIST_X + 330; y = g->zone == RZ_LOOSE ? (float)gc_row_y((int)(g->row - min(g->top, g->row))) : 0;
            if (g->zone == RZ_ARMY) { x = (float)(RC_ROW + RC_CELL * (int)g->row + 72); y = RC_BOX - 22; }
            else if (g->zone == RZ_WORN) { x = GC_RIGHT - 24; y = (float)gc_slot_y((int)g->row); }
            else if (g->zone == RZ_MERGE) y = GC_MERGE + 24;
            else if (g->zone == RZ_LEAVE) { x = GC_RIGHT - 24; y = GC_MERGE + 24; }
            else if (g->zone == RZ_ALTAR) { x = gc_orb[g->row % 3][0] + 70; y = gc_orb[g->row % 3][1] + 40; }
            y += bob;
        }
        cg_shine(&pen, x, y, 190, cg_ink(cg_rank(id)), .6f);
        ha_put(&pen, ca_flash, x + 5, y + 12, 110, 96, 0, 0, 0, .5f);
        cg_trait(&pen, id, x, y, GC_ICON, .05f * sinf((float)(now % 100000) / 430.f), 1);
    }
    ha_band(&pen, 1);
    cg_say(&pen, cg_coin, 1712, 80, .92f, 1);
    cg_say(&pen, cg_count, 1740 + 168 - 6, 80, 1, 1);
    if (g->act == GA_BUY || g->act == GA_BACK) cg_spot(&pen, 1712, 80, (float)t / 420, RC_RGB(255, 226, 150), .7f);
}
/* The wing of keys and pad. 0: there is nothing to point at just now. */
static int cg_wing(const RushFrame *f, uint64_t now, int *x, int *y) {
    const RushGate *g = &f->gate;
    if (gc_rite(g)) return 0;
    if (g->forging) { *x = ch_x((int)(g->over % 3)) - CH_W / 2 + 8; *y = CH_Y + 87; return !g->taken && (int64_t)(now - g->forge_at) >= GM_READY; }
    if (g->zone == RZ_LOOSE) { *x = GC_LEFT + 14; *y = gc_row_y((int)(g->row - min(g->top, g->row))); }
    else if (g->zone == RZ_MERGE) { *x = GC_LEFT + 18; *y = GC_MERGE + GC_MERGE_H / 2; }
    else if (g->zone == RZ_LEAVE) { *x = GC_RIGHT + 18; *y = GC_MERGE + GC_MERGE_H / 2; }
    else if (g->zone == RZ_ALTAR) { *x = gc_orb[g->row % 3][0] - 50; *y = gc_orb[g->row % 3][1] + 14; }
    else if (g->zone == RZ_WORN) { *x = GC_RIGHT + 14; *y = gc_slot_y((int)(g->row % 3)); }
    else { *x = RC_ROW + RC_CELL * (int)g->row + 22; *y = RC_BOX + 99; }
    return 1;
}

/* ---- on the main screen ---- */
static void cg_draw_desk(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    const RushGate *g = &f->gate;
    const float s = (float)(now % 3600000) / 1000.f;
    unsigned gold = 0;
    for (unsigned i = 0; i < f->units && i < RUSH_UNITS; ++i) if (cg_gold(g, i) && !(f->reel && i == f->reel_slot)) gold |= 1u << i;
    const int fresh = g->fresh && !g->open;
    if (!ha.atlas || (!gold && !fresh)) return;
    ChPen pen = ha_begin(dc, (float)f->fade / 255.f);
    ch_blend(&pen, 1);
    if (fresh) {
        /* A trait waits at the Chaos Gate. */
        const float x = RC_LEFT + RC_PLACE * 3 + 60, y = 694, beat = .62f + .38f * sinf(s * 2.4f + 1);
        ha_put(&pen, ca_flash, x, y, 330, 250, 0, 0, RC_RGB(255, 196, 96), .24f * beat);
        ha_put(&pen, ca_rays, x, y, 250, 250, -s * .3f, 0, RC_RGB(255, 214, 140), .30f * beat);
        ha_sparks(&pen, 9, 23, s * 1000, x, y - 10, 170, 150, RC_RGB(255, 206, 120), .9f, 13);
    }
    /* Three Legendary traits: a soldier who glows. */
    for (unsigned i = 0; i < RUSH_UNITS; ++i) {
        if (!(gold >> i & 1)) continue;
        const float x = (float)(RC_ROW + RC_CELL * (int)i + 72), y = RC_BOX + 82;
        ha_put(&pen, ca_flash, x, y, 210, 230, 0, 0, RC_RGB(255, 180, 60), .26f + .08f * sinf(s * 2 + (float)i));
        ha_sparks(&pen, 9, 120 + i, s * 1000, x, y, 110, 160, RC_RGB(255, 200, 90), 1, 11);
    }
    ch_blend(&pen, 0);
}
#endif
