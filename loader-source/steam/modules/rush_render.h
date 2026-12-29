/* Shows the Rush screen over the finished frame. Included by
 * versus_round_card.c, which owns the Present wrapper. */
#include "rush_compose.h"
#include "rush_scene.h"
#include "rush_face.h"
typedef struct { float rect[4], uv[4]; } RrQuad;
typedef struct { RrQuad quad[10]; float opacity, padding[3]; } RrDraw;
static struct {
    ID3D11Device *device; ID3D11DeviceContext *ctx; ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11BlendState *blend, *add;
    ID3D11SamplerState *sampler; ID3D11Buffer *quads; ID3D11ShaderResourceView *art, *line; unsigned version; LONG bodies; uint64_t composed;
    /* battlefield pictures */
    ID3D11VertexShader *map_vs; ID3D11PixelShader *map_ps, *mark_ps, *show_ps; ID3D11InputLayout *layout; ID3D11BlendState *over; ID3D11RasterizerState *raster;
    ID3D11DepthStencilState *near_first; ID3D11DepthStencilView *depth; ID3D11SamplerState *nearest, *smooth; ID3D11Buffer *view;
    int line_width; uint64_t line_ms; wchar_t hint[288];
} rr;
typedef struct {
    int known, drawn; RushCard card; uint64_t ready; unsigned parts, first[RS_DECOR + 1], count[RS_DECOR + 1], marks, vertices; float box[4];
    ID3D11Buffer *mesh; ID3D11ShaderResourceView *sheet[RS_DECOR + 1], *picture; ID3D11RenderTargetView *target;
} RrMap;
static RrMap rr_map[RS_SLOTS];
static struct { int asked; uint16_t id[RUSH_UNITS]; ID3D11ShaderResourceView *art[RUSH_UNITS]; uint64_t came[RUSH_UNITS]; unsigned shown; uint64_t since; } rr_face;
static struct { unsigned reel; ID3D11ShaderResourceView *art; const RushBody *walk; } rr_roll;
static struct { unsigned ask, no; ID3D11ShaderResourceView *art, *black, *white; } rr_ask;      /* the game's question; black, white: one dot */
static const char rr_map_shader[] =
    "cbuffer V:register(b0){float4 ax,ay,az;} Texture2D t:register(t0); SamplerState s:register(s0);"
    "struct I{float3 p:P;float4 c:C;float2 u:T;}; struct O{float4 p:SV_Position;float4 c:C;float2 u:T;};"
    "O map(I i){O o;float4 q=float4(i.p,1);o.p=float4(dot(ax,q),dot(ay,q),dot(az,q),1);o.c=i.c;o.u=i.u;return o;}"
    "float4 ground(O i):SV_Target{float4 c=t.Sample(s,i.u);clip(c.a-.5);return float4(saturate(c.rgb*i.c.rgb*2),1);}"
    "float4 mark(O i):SV_Target{return float4(i.c.rgb*i.c.a,i.c.a);}";
/* The picture is stored premultiplied, so it fades as a whole. */
static const char rr_show_shader[] =
    "Texture2D t:register(t0); SamplerState s:register(s0); cbuffer F:register(b1){float4 fade;}"
    "float4 show(float4 p:SV_Position,float2 u:TEXCOORD0):SV_Target{return t.Sample(s,u)*fade.x;}";
static void ch_release(void);
static void ha_release(void);
static void rt_release(void);
static void wb_release(void);
static void cg_release(void);
static void is_release(void);
static void oq_release(void);
static void cg_init(ID3D11Device *d, __typeof__(&D3DCompile) compile);
static void ha_init(ID3D11Device *d, __typeof__(&D3DCompile) compile);
static void ch_init(ID3D11Device *d, __typeof__(&D3DCompile) compile);
#define RR_RELEASE(o) do { if (o) { (o)->lpVtbl->Release(o); (o) = NULL; } } while (0)
static void rr_forget(RrMap *m) {
    for (unsigned i = 0; i <= RS_DECOR; ++i) RR_RELEASE(m->sheet[i]);
    RR_RELEASE(m->mesh); RR_RELEASE(m->picture); RR_RELEASE(m->target);
    memset(m, 0, sizeof *m);
}
static void rr_forget_faces(void) {
    for (unsigned i = 0; i < RUSH_UNITS; ++i) RR_RELEASE(rr_face.art[i]);
    memset(&rr_face, 0, sizeof rr_face);
}
static void rr_forget_name(void);
static void rr_release(void) {
    rr_forget_faces();
    rr_forget_name();
    oq_release();
    ch_release();
    ha_release();
    wb_release();
    rt_release();
    cg_release();
    is_release();
    InterlockedIncrement(&rf_mail.seq);
    for (unsigned i = 0; i < RUSH_UNITS; ++i) rf_drop(InterlockedExchangePointer((void *volatile *)&rf_mail.inbox[i], NULL));
    for (unsigned i = 0; i < RS_SLOTS; ++i) {
        rr_forget(rr_map + i);
        InterlockedIncrement(&rs_mail.seq[i]);
        rs_free(InterlockedExchangePointer((void *volatile *)&rs_mail.inbox[i], NULL));
    }
    RR_RELEASE(rr.map_vs); RR_RELEASE(rr.map_ps); RR_RELEASE(rr.mark_ps); RR_RELEASE(rr.show_ps); RR_RELEASE(rr.layout); RR_RELEASE(rr.over); RR_RELEASE(rr.raster);
    RR_RELEASE(rr.near_first); RR_RELEASE(rr.depth); RR_RELEASE(rr.nearest); RR_RELEASE(rr.smooth); RR_RELEASE(rr.view); RR_RELEASE(rr.line);
    rr.hint[0] = 0; rr.line_width = 0;
    RR_RELEASE(rr_roll.art); rr_roll.reel = 0;
    RR_RELEASE(rr_ask.art); RR_RELEASE(rr_ask.black); RR_RELEASE(rr_ask.white); rr_ask.ask = 0;
    RR_RELEASE(rr.ctx); RR_RELEASE(rr.vs); RR_RELEASE(rr.ps); RR_RELEASE(rr.blend); RR_RELEASE(rr.add);
    RR_RELEASE(rr.sampler); RR_RELEASE(rr.quads); RR_RELEASE(rr.art); RR_RELEASE(rr.device);
}
/* Everything the battlefield pictures need. Without it the cards simply have no picture. */
static void rr_map_init(ID3D11Device *d, __typeof__(&D3DCompile) compile) {
    static const struct { const char *name, *kind; } part[4] = {{"map", "vs_4_0"}, {"ground", "ps_4_0"}, {"mark", "ps_4_0"}, {"show", "ps_4_0"}};
    ID3DBlob *b[4] = {0};
    int ok = 1;
    for (unsigned i = 0; i < 4 && ok; ++i)
        ok = SUCCEEDED(compile(i < 3 ? rr_map_shader : rr_show_shader, i < 3 ? sizeof rr_map_shader - 1 : sizeof rr_show_shader - 1, NULL, NULL, NULL, part[i].name, part[i].kind, 0, 0, b + i, NULL));
    const void *code[4] = {0};
    SIZE_T size[4] = {0};
    for (unsigned i = 0; i < 4 && ok; ++i) { code[i] = b[i]->lpVtbl->GetBufferPointer(b[i]); size[i] = b[i]->lpVtbl->GetBufferSize(b[i]); }
    static const D3D11_INPUT_ELEMENT_DESC in[3] = {{"P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"C", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"T", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    D3D11_BLEND_DESC blend = {0};
    blend.RenderTarget[0] = (D3D11_RENDER_TARGET_BLEND_DESC){TRUE, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
        D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL};
    D3D11_RASTERIZER_DESC raster = {.FillMode = D3D11_FILL_SOLID, .CullMode = D3D11_CULL_NONE, .DepthClipEnable = TRUE};
    D3D11_DEPTH_STENCIL_DESC near_first = {.DepthEnable = TRUE, .DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL, .DepthFunc = D3D11_COMPARISON_LESS_EQUAL};
    D3D11_SAMPLER_DESC sampler = {.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT, .AddressU = D3D11_TEXTURE_ADDRESS_CLAMP, .AddressV = D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressW = D3D11_TEXTURE_ADDRESS_CLAMP, .ComparisonFunc = D3D11_COMPARISON_NEVER, .MaxAnisotropy = 1, .MaxLOD = D3D11_FLOAT32_MAX};
    D3D11_BUFFER_DESC view = {48, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    D3D11_TEXTURE2D_DESC depth = {.Width = RS_WIDE, .Height = RS_HIGH, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_D32_FLOAT, .SampleDesc = {1, 0}, .BindFlags = D3D11_BIND_DEPTH_STENCIL};
    ID3D11Texture2D *t = NULL;
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(d, code[0], size[0], NULL, &rr.map_vs)) && SUCCEEDED(ID3D11Device_CreatePixelShader(d, code[1], size[1], NULL, &rr.map_ps)) &&
         SUCCEEDED(ID3D11Device_CreatePixelShader(d, code[2], size[2], NULL, &rr.mark_ps)) && SUCCEEDED(ID3D11Device_CreatePixelShader(d, code[3], size[3], NULL, &rr.show_ps)) &&
         SUCCEEDED(ID3D11Device_CreateInputLayout(d, in, 3, code[0], size[0], &rr.layout)) && SUCCEEDED(ID3D11Device_CreateBlendState(d, &blend, &rr.over)) &&
         SUCCEEDED(ID3D11Device_CreateRasterizerState(d, &raster, &rr.raster)) && SUCCEEDED(ID3D11Device_CreateDepthStencilState(d, &near_first, &rr.near_first)) &&
         SUCCEEDED(ID3D11Device_CreateSamplerState(d, &sampler, &rr.nearest)) && SUCCEEDED(ID3D11Device_CreateBuffer(d, &view, NULL, &rr.view)) &&
         SUCCEEDED(ID3D11Device_CreateTexture2D(d, &depth, NULL, &t)) && SUCCEEDED(ID3D11Device_CreateDepthStencilView(d, (ID3D11Resource *)t, NULL, &rr.depth));
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    ok = ok && SUCCEEDED(ID3D11Device_CreateSamplerState(d, &sampler, &rr.smooth));
    RR_RELEASE(t);
    for (unsigned i = 0; i < 4; ++i) RR_RELEASE(b[i]);
    if (!ok) RR_RELEASE(rr.view);           /* marks "no pictures" */
}
/* What was read from the file onto the graphics card, and an empty picture of this size for it. */
static int rr_map_make(ID3D11Device *d, RrMap *m, const RsScene *s, unsigned wide, unsigned high, unsigned levels) {
    D3D11_BUFFER_DESC bd = {s->n_vertices * (unsigned)sizeof(RsVertex), D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0};
    D3D11_SUBRESOURCE_DATA data = {s->vertex, 0, 0};
    if (FAILED(ID3D11Device_CreateBuffer(d, &bd, &data, &m->mesh))) return 0;
    for (unsigned i = 0; i < s->n_parts; ++i) {
        const RsPart *p = s->part + i;
        D3D11_TEXTURE2D_DESC td = {.Width = p->w, .Height = p->h, .MipLevels = 1, .ArraySize = 1, .Format = p->bc1 ? DXGI_FORMAT_BC1_UNORM : DXGI_FORMAT_BC7_UNORM,
            .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
        D3D11_SUBRESOURCE_DATA px = {p->data, p->row, 0};
        ID3D11Texture2D *t = NULL;
        const int ok = SUCCEEDED(ID3D11Device_CreateTexture2D(d, &td, &px, &t)) && SUCCEEDED(ID3D11Device_CreateShaderResourceView(d, (ID3D11Resource *)t, NULL, m->sheet + i));
        RR_RELEASE(t);
        if (!ok && !i) return 0;
        m->first[i] = p->first; m->count[i] = ok ? p->count : 0;
    }
    D3D11_TEXTURE2D_DESC td = {.Width = wide, .Height = high, .MipLevels = levels, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0},
        .BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, .MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS};
    ID3D11Texture2D *t = NULL;
    const int ok = SUCCEEDED(ID3D11Device_CreateTexture2D(d, &td, NULL, &t)) && SUCCEEDED(ID3D11Device_CreateShaderResourceView(d, (ID3D11Resource *)t, NULL, &m->picture)) &&
        SUCCEEDED(ID3D11Device_CreateRenderTargetView(d, (ID3D11Resource *)t, NULL, &m->target));
    RR_RELEASE(t);
    m->parts = s->n_parts; m->marks = s->n_marks; m->vertices = s->n_vertices;
    memcpy(m->box, s->box, sizeof m->box);
    return ok;
}
static int rr_map_take(ID3D11Device *d, RrMap *m, const RsScene *s) { return rr_map_make(d, m, s, RS_WIDE, RS_HIGH, 5); }
/* Draws the map: k dots for each step of the picture plane, its point cx cy in the middle. */
static void rr_map_run(ID3D11DeviceContext *dc, RrMap *m, ID3D11DepthStencilView *depth, float W, float H, float k, float cx, float cy, int marks) {
    const float x = 2 * k / W, y = -2 * k / H, z = -1 / 400.f;
    const float view[12] = {RS_SIDE * x, 0, -RS_SIDE * x, -cx * x, RS_SIDE * RS_SIN * y, -RS_COS * y, RS_SIDE * RS_SIN * y, -cy * y,
                            RS_SIDE * RS_COS * z, RS_SIN * z, RS_SIDE * RS_COS * z, .5f};
    const float clear[4] = {0};
    const UINT stride = sizeof(RsVertex), offset = 0;
    D3D11_VIEWPORT vp = {0, 0, W, H, 0, 1};
    ID3D11DeviceContext_UpdateSubresource(dc, (ID3D11Resource *)rr.view, 0, NULL, view, 0, 0);
    ID3D11DeviceContext_ClearRenderTargetView(dc, m->target, clear);
    ID3D11DeviceContext_ClearDepthStencilView(dc, depth, D3D11_CLEAR_DEPTH, 1, 0);
    ID3D11DeviceContext_OMSetRenderTargets(dc, 1, &m->target, depth);
    ID3D11DeviceContext_OMSetDepthStencilState(dc, rr.near_first, 0);
    ID3D11DeviceContext_OMSetBlendState(dc, rr.over, NULL, 0xffffffff);
    ID3D11DeviceContext_RSSetState(dc, rr.raster);
    ID3D11DeviceContext_RSSetViewports(dc, 1, &vp);
    ID3D11DeviceContext_IASetInputLayout(dc, rr.layout);
    ID3D11DeviceContext_IASetVertexBuffers(dc, 0, 1, &m->mesh, &stride, &offset);
    ID3D11DeviceContext_IASetPrimitiveTopology(dc, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(dc, rr.map_vs, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(dc, 0, 1, &rr.view);
    ID3D11DeviceContext_PSSetShader(dc, rr.map_ps, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.nearest);
    for (unsigned i = 0; i < m->parts; ++i) {
        if (i == 1 && marks) {
            /* The start panels lie on the ground; plants and rocks stand over them. */
            ID3D11DeviceContext_PSSetShader(dc, rr.mark_ps, NULL, 0);
            ID3D11DeviceContext_Draw(dc, m->marks, m->vertices - m->marks);
            ID3D11DeviceContext_PSSetShader(dc, rr.map_ps, NULL, 0);
        }
        if (!m->count[i]) continue;
        ID3D11DeviceContext_PSSetShaderResources(dc, 0, 1, m->sheet + i);
        ID3D11DeviceContext_Draw(dc, m->count[i], m->first[i]);
    }
    if (m->parts == 1 && marks) {
        ID3D11DeviceContext_PSSetShader(dc, rr.mark_ps, NULL, 0);
        ID3D11DeviceContext_Draw(dc, m->marks, m->vertices - m->marks);
    }
    ID3D11RenderTargetView *none = NULL;
    ID3D11DeviceContext_OMSetRenderTargets(dc, 1, &none, NULL);
    ID3D11DeviceContext_OMSetDepthStencilState(dc, NULL, 0);
    ID3D11DeviceContext_RSSetState(dc, NULL);
    ID3D11DeviceContext_IASetInputLayout(dc, NULL);
    ID3D11DeviceContext_GenerateMips(dc, m->picture);
}
static void rr_map_paint(ID3D11DeviceContext *dc, RrMap *m, int w, int h) {
    const float bw = m->box[2] - m->box[0] + .6f, bh = m->box[3] - m->box[1] + .6f, W = 4.f * (float)w, H = 4.f * (float)h;
    rr_map_run(dc, m, rr.depth, W, H, W / bw < H / bh ? W / bw : H / bh, (m->box[0] + m->box[2]) / 2, (m->box[1] + m->box[3]) / 2, 1);
}
/* Asks for, receives and draws whatever the three cards need now. */
static void rr_maps(ID3D11Device *d, const RushFrame *f, uint64_t ms) {
    if (!rr.view) return;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        RrMap *m = rr_map + i;
        if (!m->known || memcmp(&m->card, f->card + i, sizeof m->card)) {
            rr_forget(m);
            m->known = 1; m->card = f->card[i];
            rs_ask(i, &m->card);
        }
        RsScene *s = InterlockedExchangePointer((void *volatile *)&rs_mail.inbox[i], NULL);
        if (s && s->seq == (unsigned)rs_mail.seq[i] && s->n_vertices && !m->mesh) {
            if (rr_map_take(d, m, s)) m->ready = ms;
            else { RR_RELEASE(m->picture); RR_RELEASE(m->target); }
        }
        rs_free(s);
        const RECT r = rush_picture(f->selected, i);
        if (m->target && m->drawn != r.right - r.left) { rr_map_paint(rr.ctx, m, r.right - r.left, r.bottom - r.top); m->drawn = r.right - r.left; }
    }
}
/* The highlighted unit's portrait, or the first unit's. A new one slides up from the edge. */
static ID3D11ShaderResourceView *rr_faces(ID3D11Device *d, const RushFrame *f, uint64_t ms, int *drop, float *shown) {
    uint16_t id[RUSH_UNITS] = {0}, want[RUSH_UNITS];
    for (unsigned i = 0; i < f->units && i < RUSH_UNITS; ++i) id[i] = f->unit[i].face;
    if (!rr_face.asked || memcmp(id, rr_face.id, sizeof id)) {
        for (unsigned i = 0; i < RUSH_UNITS; ++i) { if (id[i] != rr_face.id[i]) RR_RELEASE(rr_face.art[i]); want[i] = rr_face.art[i] ? 0 : id[i]; }
        rr_face.asked = 1;
        memcpy(rr_face.id, id, sizeof id);
        rf_ask(want);
    }
    for (unsigned i = 0; i < RUSH_UNITS; ++i) {
        RfFace *p = InterlockedExchangePointer((void *volatile *)&rf_mail.inbox[i], NULL);
        if (p && p->seq == (unsigned)rf_mail.seq && p->id == id[i] && !rr_face.art[i]) {
            D3D11_TEXTURE2D_DESC td = {.Width = p->w, .Height = p->h, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_BC7_UNORM,
                .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
            D3D11_SUBRESOURCE_DATA px = {p->data, p->row, 0};
            ID3D11Texture2D *t = NULL;
            if (SUCCEEDED(ID3D11Device_CreateTexture2D(d, &td, &px, &t))) ID3D11Device_CreateShaderResourceView(d, (ID3D11Resource *)t, NULL, rr_face.art + i);
            rr_face.came[i] = ms;
            RR_RELEASE(t);
        }
        rf_drop(p);
    }
    const unsigned at = f->gate.open && f->gate.who < f->units ? f->gate.who : f->focus >= RU_UNIT && f->focus < RU_UNIT + f->units ? f->focus - RU_UNIT : 0;
    if (!rr_face.art[at] || (f->reel && at == f->reel_slot)) { rr_face.shown = 0; return NULL; }
    if (rr_face.shown != at + 1) { rr_face.shown = at + 1; rr_face.since = ms; }
    const uint64_t age = ms - rr_face.since;
    const float left = age < 180 ? 1.f - (float)age / 180.f : 0.f;
    *drop = (int)(left * left * RC_FACE_RISE + .5f);
    *shown = 1.f - left * left;
    return rr_face.art[at];
}
static int rr_init(ID3D11Device *d) {
    rr_release();
    HMODULE lib = LoadLibraryExW(L"d3dcompiler_47.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib) return 0;
    __typeof__(&D3DCompile) compile = (__typeof__(&D3DCompile))(void *)GetProcAddress(lib, "D3DCompile");
    ID3DBlob *v = NULL, *p = NULL;
    const int ok = compile && SUCCEEDED(compile(cp_shader, sizeof cp_shader - 1, NULL, NULL, NULL, "vert", "vs_4_0", 0, 0, &v, NULL)) &&
        SUCCEEDED(compile(cp_shader, sizeof cp_shader - 1, NULL, NULL, NULL, "frag", "ps_4_0", 0, 0, &p, NULL)) &&
        SUCCEEDED(ID3D11Device_CreateVertexShader(d, v->lpVtbl->GetBufferPointer(v), v->lpVtbl->GetBufferSize(v), NULL, &rr.vs)) &&
        SUCCEEDED(ID3D11Device_CreatePixelShader(d, p->lpVtbl->GetBufferPointer(p), p->lpVtbl->GetBufferSize(p), NULL, &rr.ps));
    RR_RELEASE(v); RR_RELEASE(p);
    if (ok) { rr_map_init(d, compile); ch_init(d, compile); ha_init(d, compile); cg_init(d, compile); }
    FreeLibrary(lib);
    D3D11_BLEND_DESC blend = {0};
    blend.RenderTarget[0] = (D3D11_RENDER_TARGET_BLEND_DESC){TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
        D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL};
    D3D11_BLEND_DESC add = blend;
    add.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    D3D11_BUFFER_DESC bd = {sizeof(RrDraw), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    D3D11_SAMPLER_DESC sd = {.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT, .AddressU = D3D11_TEXTURE_ADDRESS_CLAMP, .AddressV = D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressW = D3D11_TEXTURE_ADDRESS_CLAMP, .ComparisonFunc = D3D11_COMPARISON_NEVER, .MaxAnisotropy = 1, .MaxLOD = D3D11_FLOAT32_MAX};
    if (!ok || FAILED(ID3D11Device_CreateDeferredContext(d, 0, &rr.ctx)) || FAILED(ID3D11Device_CreateBuffer(d, &bd, NULL, &rr.quads)) ||
        FAILED(ID3D11Device_CreateBlendState(d, &blend, &rr.blend)) || FAILED(ID3D11Device_CreateBlendState(d, &add, &rr.add)) || FAILED(ID3D11Device_CreateSamplerState(d, &sd, &rr.sampler))) {
        rr_release();
        return 0;
    }
    rr.device = d;
    ID3D11Device_AddRef(d);
    return 1;
}
static int rr_upload(const RushFrame *f, uint64_t ms) {
    /* Sprites arrive from the game's files a moment after they are first needed. */
    const LONG bodies = rush_bodies;
    if (rr.art && rr.version == f->version && (rr.bodies == bodies || ms - rr.composed < 60)) return 1;
    uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)RC_W * RC_TOTAL * 4);
    if (!pixels) return 0;
    ID3D11Texture2D *t = NULL;
    ID3D11ShaderResourceView *view = NULL;
    D3D11_TEXTURE2D_DESC td = {.Width = RC_W, .Height = RC_TOTAL, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data = {pixels, RC_W * 4, 0};
    const int ok = rush_compose(pixels, f) && SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, &data, &t)) &&
        SUCCEEDED(ID3D11Device_CreateShaderResourceView(rr.device, (ID3D11Resource *)t, NULL, &view));
    HeapFree(GetProcessHeap(), 0, pixels);
    RR_RELEASE(t);
    if (ok) { RR_RELEASE(rr.art); rr.art = view; rr.version = f->version; rr.bodies = bodies; rr.composed = ms; }
    return ok;
}
/* The help line: a texture of its own, so a long one can scroll like the game's. */
static void rr_line(const RushFrame *f, uint64_t ms) {
    const wchar_t *hint = rush_hint(f);
    if (rr.line && !wcsncmp(rr.hint, hint, 287)) return;
    uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)RC_LINE_W * RC_LINE_H * 4);
    if (!pixels) return;
    D3D11_TEXTURE2D_DESC td = {.Width = RC_LINE_W, .Height = RC_LINE_H, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data = {pixels, RC_LINE_W * 4, 0};
    ID3D11Texture2D *t = NULL;
    ID3D11ShaderResourceView *view = NULL;
    const int w = rush_compose_line(pixels, f);
    if (w && SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, &data, &t)) && SUCCEEDED(ID3D11Device_CreateShaderResourceView(rr.device, (ID3D11Resource *)t, NULL, &view))) {
        RR_RELEASE(rr.line);
        rr.line = view; rr.line_width = w + 14; rr.line_ms = ms;
        wcsncpy(rr.hint, hint, 287);
    }
    HeapFree(GetProcessHeap(), 0, pixels);
    RR_RELEASE(t);
}
static float rr_scroll(uint64_t ms, int wide) {
    const uint64_t over = rr.line_width > wide ? (uint64_t)(rr.line_width - wide) : 0, run = over * 1000 / 110, t = (ms - rr.line_ms) % (run + 4000);
    return !over || t < 2000 ? 0.f : t - 2000 >= run ? (float)over : (float)(t - 2000) * .11f;
}
/* Screen place and size, then the part of a texture of the given size. */
static RrQuad rr_quad(int x, int y, float u, float v, int w, int h, float tw, float th, float step) {
    return (RrQuad){{(float)x / 960.f - 1, 1 - (float)y / 540.f, (float)w / 960.f, -(float)h / 540.f}, {u / tw, v / th, (float)w * step / tw, (float)h * step / th}};
}
/* Tip of the wing cursor for keys and pads. */
static void rr_wing(const RushFrame *f, int *x, int *y) {
    if (f->focus >= RU_UNIT) { *x = RC_ROW + RC_CELL * (int)(f->focus - RU_UNIT) + 22; *y = RC_BOX + 99; }
    else if (f->focus >= RU_PLACE) { *x = RC_LEFT + 10 + RC_PLACE * (int)(f->focus - RU_PLACE); *y = 712; }
    else if (f->focus == RU_ROLL) { *x = RC_AGAIN_X - RC_AGAIN + 4; *y = RC_AGAIN_Y + 8; }
    else if (f->focus >= RU_CARD) { *x = rush_picture(f->selected, f->selected).left + 380; *y = RC_TOP + 462; }
    else { *x = 106; *y = 163 + 74 * rush_icon_row(f, f->focus); }
}
static void rr_quads(ID3D11DeviceContext *dc, RrDraw *draw, unsigned n, ID3D11ShaderResourceView *from) {
    ID3D11DeviceContext_UpdateSubresource(dc, (ID3D11Resource *)rr.quads, 0, NULL, draw, 0, 0);
    ID3D11DeviceContext_PSSetShaderResources(dc, 0, 1, &from);
    ID3D11DeviceContext_Draw(dc, 6 * n, 0);
}
/* On the picture of each battle: who leads the enemies. */
static void rr_tags(ID3D11DeviceContext *dc, RrDraw *draw, const RushFrame *f) {
    unsigned n = 0;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        const RECT r = rush_picture(f->selected, i);
        if (f->lead[i][0]) draw->quad[n++] = rr_quad(r.left - 6, r.bottom - RC_LEAD_H + 6, (float)(RC_LEAD + RC_LEAD_W * (int)i), RC_H + 10, min(RC_LEAD_W, (int)(r.right - r.left)), RC_LEAD_H, RC_W, RC_TOTAL, 1);
    }
    if (n) rr_quads(dc, draw, n, rr.art);
}
/* The faces of the enemies: a leader stands in a light that comes and goes; the one under the pointer steps forward and says who it is. */
static struct { ID3D11ShaderResourceView *name; unsigned at, version; int wide; uint64_t since; } rr_head;
static void rr_forget_name(void) { RR_RELEASE(rr_head.name); rr_head.at = 0; }
static ID3D11ShaderResourceView *rr_texture(const uint32_t *pixels, unsigned w, unsigned h);
static RrQuad rr_tile(unsigned card, unsigned k, float x, float y, float side) {          /* x, y: its middle; side: of the whole cell */
    const RECT at = hd_cell(card, k);
    return (RrQuad){{(x - side / 2) / 960.f - 1, 1 - (y - side / 2) / 540.f, side / 960.f, -side / 540.f}, {(float)at.left / RC_W, (float)at.top / RC_TOTAL, (float)HD_CELL / RC_W, (float)HD_CELL / RC_TOTAL}};
}
static RrQuad rr_light(float x, float y, float side) {
    return (RrQuad){{(x - side / 2) / 960.f - 1, 1 - (y - side / 2) / 540.f, side / 960.f, -side / 540.f}, {(HD_LIGHT + .5f) / RC_W, (RC_HEADS + HD_CELL + .5f) / RC_TOTAL, (HD_CELL - 1.f) / RC_W, (HD_CELL - 1.f) / RC_TOTAL}};
}
static void rr_heads(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t ms, int free_) {
    HdRow row;
    RrDraw draw = {.opacity = 0};
    const float whole = (float)f->fade / 255.f, beat = .5f + .5f * sinf((float)(ms % 100000) / 420.f);
    unsigned at = 0;
    HdKind who = {0};
    int size = 0, top = 0;
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        hd_lay(f, i, &row);
        const float half = (float)row.size / 2;
        for (unsigned k = 0; free_ && f->mouse && k < row.n; ++k) {
            const int u = f->pointer_x - row.kind[k].x, v = f->pointer_y - row.kind[k].y;
            if (u >= -1 && u <= row.size && v >= -1 && v <= row.size) { at = 1 + i * RUSH_FOES + k; who = row.kind[k]; size = row.size; top = row.kind[0].y; }
        }
        if (!row.n || !row.kind[0].lead) continue;
        const float x = row.kind[0].x + half, y = row.kind[0].y + half;
        draw.opacity = whole * (.62f + .38f * beat);
        draw.quad[0] = draw.quad[1] = rr_light(x, y, (float)row.size * (2.05f + .2f * beat));
        rr_quads(dc, &draw, 2, rr.art);
        draw.opacity = whole;                                                            /* the light lies behind all of them */
        unsigned n = 0;
        for (unsigned k = 0; k < row.n; ++k) {
            draw.quad[n++] = rr_tile(i, k, row.kind[k].x + half, row.kind[k].y + half, HD_CELL);
            if (n == 10 || k + 1 == row.n) { rr_quads(dc, &draw, n, rr.art); n = 0; }
        }
    }
    if (!at) { rr_forget_name(); return; }
    if (at != rr_head.at || rr_head.version != f->version) {
        uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)HD_NAME_W * HD_NAME_H * 4);
        if (at != rr_head.at) rr_head.since = ms;
        RR_RELEASE(rr_head.name);
        rr_head.at = at; rr_head.version = f->version;
        rr_head.wide = pixels ? hd_name(pixels, f, (at - 1) / RUSH_FOES, &who) : 0;
        if (rr_head.wide) rr_head.name = rr_texture(pixels, HD_NAME_W, HD_NAME_H);
        if (pixels) HeapFree(GetProcessHeap(), 0, pixels);
    }
    const float up = ro_ease((float)(ms - rr_head.since) / 130.f), big = 1 + .28f * up, half = (float)size / 2, x = who.x + half, y = who.y + half - 5 * up;
    draw.opacity = whole * up;
    draw.quad[0] = draw.quad[1] = rr_light(x, y, (float)size * 2.3f);
    rr_quads(dc, &draw, 2, rr.art);
    draw.opacity = whole;
    draw.quad[0] = rr_tile((at - 1) / RUSH_FOES, (at - 1) % RUSH_FOES, x, y, HD_CELL * big);
    rr_quads(dc, &draw, 1, rr.art);
    ID3D11DeviceContext_OMSetBlendState(dc, rr.add, NULL, 0xffffffff);
    draw.opacity = .22f * whole * up;
    rr_quads(dc, &draw, 1, rr.art);
    ID3D11DeviceContext_OMSetBlendState(dc, rr.blend, NULL, 0xffffffff);
    if (!rr_head.name) return;
    /* Above all faces of the card, so it hides none of them, and within the card if there is room. */
    const RECT art = rush_picture(f->selected, (at - 1) / RUSH_FOES);
    const int left = max(min((int)x - rr_head.wide / 2, (int)art.right + 12 - rr_head.wide), (int)art.left - 12);
    draw.opacity = whole * up;
    draw.quad[0] = rr_quad(left, top - HD_NAME_H - 10 + (int)(8 * (1 - up)), 0, 0, rr_head.wide, HD_NAME_H, HD_NAME_W, HD_NAME_H, 1);
    rr_quads(dc, &draw, 1, rr_head.name);
}
/* ---- the roll for a new unit ---- */
typedef struct { ID3D11DeviceContext *dc; RrDraw draw; float all, wide; } RrPen;          /* wide: how far everything is drawn apart from the middle line, 1 = as it is */
/* One part of the roll's picture at a place on the 1920x1080 screen, cut off above `top` and below `end`. */
static void rr_part_in(RrPen *pen, RaPart from, float x, float y, float w, float h, float opacity, float top, float end) {
    float v0 = from.y, v1 = (float)from.y + from.h;
    if (h <= 0 || y >= end || y + h <= top || opacity <= .004f) return;
    if (y + h > end) { v1 -= (y + h - end) / h * from.h; h = end - y; }
    if (y < top) { v0 = v1 - (y + h - top) * (v1 - v0) / h; h = y + h - top; y = top; }
    x = 960 + (x - 960) * pen->wide; w *= pen->wide;
    pen->draw.opacity = opacity * pen->all;
    pen->draw.quad[0] = (RrQuad){{x / 960.f - 1, 1 - y / 540.f, w / 960.f, -h / 540.f}, {(float)from.x / RA_W, v0 / RA_H, (float)from.w / RA_W, (v1 - v0) / RA_H}};
    rr_quads(pen->dc, &pen->draw, 1, rr_roll.art);
}
static void rr_part(RrPen *pen, RaPart from, float x, float y, float w, float h, float opacity) { rr_part_in(pen, from, x, y, w, h, opacity, -4000, 4000); }
static void rr_blend(RrPen *pen, int add) { ID3D11DeviceContext_OMSetBlendState(pen->dc, add ? rr.add : rr.blend, NULL, 0xffffffff); }
static void rr_crisp(RrPen *pen, int on) { ID3D11DeviceContext_PSSetSamplers(pen->dc, 0, 1, on && rr.nearest ? &rr.nearest : &rr.sampler); }
static float rr_noise(unsigned i) { i = i * 747796405u + 2891336453u; i = (i >> (i >> 28) ^ i) * 277803737u; return (float)(i >> 16) / 65536.f; }
/* sin and cos of a turn given as 0..1, near enough for sparks. */
static float rr_wave(float v) { v -= (float)(int)v; const float s = v < .5f ? 16 * v * (.5f - v) : -16 * (v - .5f) * (1 - v); return s; }
static int rr_roll_ready(const RushFrame *f) {
    if (rr_roll.reel == f->reel) return rr_roll.art != NULL;
    RR_RELEASE(rr_roll.art);
    rr_roll.reel = f->reel;
    if (!f->reel || f->reel_slot >= RUSH_UNITS) return 0;
    uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)RA_W * RA_H * 4);
    if (!pixels) return 0;
    D3D11_TEXTURE2D_DESC td = {.Width = RA_W, .Height = RA_H, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data = {pixels, RA_W * 4, 0};
    ID3D11Texture2D *t = NULL;
    if (rush_compose_roll(pixels, f) && SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, &data, &t)))
        ID3D11Device_CreateShaderResourceView(rr.device, (ID3D11Resource *)t, NULL, &rr_roll.art);
    HeapFree(GetProcessHeap(), 0, pixels);
    RR_RELEASE(t);
    const RushUnit *u = f->unit + f->reel_slot;
    rr_roll.walk = rush_body(u->actor, u->family, u->palette, NULL);
    return rr_roll.art != NULL;
}
/* A picture made here, for the graphics card. */
static ID3D11ShaderResourceView *rr_texture(const uint32_t *pixels, unsigned w, unsigned h) {
    D3D11_TEXTURE2D_DESC td = {.Width = w, .Height = h, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data = {pixels, w * 4, 0};
    ID3D11Texture2D *t = NULL;
    ID3D11ShaderResourceView *view = NULL;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(rr.device, &td, &data, &t))) ID3D11Device_CreateShaderResourceView(rr.device, (ID3D11Resource *)t, NULL, &view);
    RR_RELEASE(t);
    return view;
}
/* The game's question before it closes: over all of it, which darkens behind. After a Yes everything goes black. */
static void rr_question(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t ms, uint64_t now) {
    static const uint32_t dot = 0xff000000u;
    if (!rr_ask.black) rr_ask.black = rr_texture(&dot, 1, 1);
    if (f->ask && (rr_ask.ask != f->ask || rr_ask.no != f->no)) {
        uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)RQ_W * RQ_ALL * 4);
        RR_RELEASE(rr_ask.art);
        if (pixels && rush_compose_ask(pixels, f)) rr_ask.art = rr_texture(pixels, RQ_W, RQ_ALL);
        if (pixels) HeapFree(GetProcessHeap(), 0, pixels);
        rr_ask.ask = f->ask; rr_ask.no = f->no;
    }
    const float here = f->ask && now > f->ask_at ? ro_ease((float)(now - f->ask_at) / 130.f) : 0;
    const float dark = f->ended && now > f->ended ? min((float)(now - f->ended) / 200.f, 1.f) : 0;
    RrDraw draw = {.opacity = max(dark, .5f * here)};
    ID3D11DeviceContext_OMSetBlendState(dc, rr.blend, NULL, 0xffffffff);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.sampler);
    draw.quad[0] = (RrQuad){{-1, 1, 2, -2}, {0, 0, 1, 1}};
    if (rr_ask.black && draw.opacity > 0) rr_quads(dc, &draw, 1, rr_ask.black);
    if (!f->ask || !rr_ask.art) return;
    const float size = .95f + .05f * here, w = RQ_W * size, h = RQ_H * size;
    draw.opacity = here;
    draw.quad[0] = (RrQuad){{(RQ_X + RQ_W / 2 - w / 2) / 960.f - 1, 1 - (RQ_Y + RQ_H / 2 - h / 2) / 540.f, w / 960.f, -h / 540.f}, {0, 0, 1, (float)RQ_H / RQ_ALL}};
    const unsigned wave = (unsigned)(ms / 33) % 32;
    if (f->mouse) draw.quad[1] = rr_quad(f->pointer_x - 5, f->pointer_y - 5, 110, RQ_H + 5, 48, 48, RQ_W, RQ_ALL, 1);
    else draw.quad[1] = rr_quad(RQ_ROW_X + 14 - 82 + (int)(wave < 16 ? wave : 32 - wave) / 2, RQ_ROW_Y + (f->no ? RQ_ROW_H : 0) + RQ_ROW_H / 2 - 27, 10, RQ_H + 5, 88, 55, RQ_W, RQ_ALL, 1);
    rr_quads(dc, &draw, 2, rr_ask.art);
}
#include "rush_optpage.h"
static const RaPart ra_plain = {1404, 4, 8, 8};                        /* the middle of RA_DARK: at its rim the enlarged dots would fade out */
static void rr_reel(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now) {
    if (!rr_roll_ready(f)) return;
    RrPen pen = {.dc = dc, .all = (float)f->fade / 255.f, .wide = 1};
    const int64_t t = (int64_t)(now - f->reel_at), since = t - RO_SETTLE;
    const float gone = f->reel_out ? ro_ease((float)(now - f->reel_out) / RO_CLOSE) : 0;
    const float open = ro_ease((float)t / RO_OPEN), here = open * (1 - gone), mid = RO_BAND_Y + RO_BAND_H / 2.f;
    /* A reward card has just turned onto its edge: the window is its other side and opens from there. */
    const float turn = f->reel_card ? (float)t / RO_WIDEN : 1, v0 = (turn < 0 ? 0 : turn > 1 ? 1 : turn) - 1, apart = f->reel_card ? 1 + v0 * v0 * (1.7f * v0 + .7f) : 1;
    const int window = (f->reel_card ? t >= 0 : open >= 1) && !f->reel_out;
    rr_part(&pen, ra_plain, 0, 0, RC_W, RC_H, (f->reel_card ? .9f - .16f * open : .74f * open) * (1 - gone));
    const float tall = RO_BAND_H * here;
    rr_part(&pen, ra_part[RA_BAND], 0, mid - tall / 2, RC_W, tall, here);
    pen.wide = apart;
    if (window) {
        /* The window: a dark drum with the bodies running down through it. */
        rr_part(&pen, ra_plain, RO_SLOT_X + 14, RO_IN_TOP, RO_SLOT_W - 28, RO_IN_END - RO_IN_TOP, .5f);
        rr_part(&pen, ra_part[RA_TILE], 960 - 128, RO_FOOT - 82, 256, 154, since < 0 ? .45f : 1);
    }
    const int side = RA_CELL * RO_ZOOM, up = RA_FOOT * RO_ZOOM;
    if (since < 0 && (f->reel_card ? window : open >= .6f)) {
        const float p = ro_position(t), speed = (p - ro_position(t - 16)) * RO_PITCH;
        const int first = (int)p, ghosts = speed > 60 ? 7 : speed > 18 ? 4 : 1;
        rr_crisp(&pen, ghosts == 1);
        for (int k = first - 1; k <= first + 2; ++k) {
            if (k < 0 || k > RO_STEPS) continue;
            for (int g = 0; g < ghosts; ++g)
                rr_part_in(&pen, ra_cell(ro_look(k)), 960 - side / 2, RO_FOOT - up + (p - (float)k) * RO_PITCH - speed * (float)g / (float)ghosts, (float)side, (float)side,
                           ghosts == 1 ? 1 : ghosts == 4 ? .55f - .1f * (float)g : .36f - .025f * (float)g, RO_IN_TOP, RO_IN_END);
        }
        rr_crisp(&pen, 0);
        const RaPart shade = ra_part[RA_SHADE], flipped = {shade.x, (short)(shade.y + shade.h), shade.w, (short)-shade.h};
        rr_part(&pen, shade, RO_SLOT_X + 14, RO_IN_TOP, RO_SLOT_W - 28, 96, 1);
        rr_part(&pen, flipped, RO_SLOT_X + 14, RO_IN_END - 96, RO_SLOT_W - 28, 96, 1);
    }
    if (window) {
        const float beat = since < 0 ? 0 : .28f * (1 + rr_wave((float)(since % 1400) / 1400.f));
        rr_part(&pen, ra_part[RA_SLOT], RO_SLOT_X, RO_SLOT_Y, RO_SLOT_W, RO_SLOT_H, 1);
        rr_blend(&pen, 1);
        if (since >= 0) rr_part(&pen, ra_part[RA_SLOT], RO_SLOT_X, RO_SLOT_Y, RO_SLOT_W, RO_SLOT_H, beat);
        rr_blend(&pen, 0);
    }
    pen.wide = 1;
    if (f->reel_card && t >= 0 && t < 420) {
        const float v = (float)t / 420.f, r = 520 + 260 * v;
        rr_blend(&pen, 1);
        rr_part(&pen, ra_part[RA_FLASH], 960 - r, RO_SLOT_Y + RO_SLOT_H / 2 - r, 2 * r, 2 * r, (1 - v) * (1 - v));
        rr_blend(&pen, 0);
    }
    if (since < 0) return;
    /* The unit walks in place; on the way out it runs down to its own spot in the row. */
    const float age = (float)since, back = age < 620 ? 1 - age / 620.f : 0;
    rr_blend(&pen, 1);
    if (back > 0 && !f->reel_out) rr_part(&pen, ra_part[RA_FLASH], 960 - 520 * (1.25f - back), mid - 520 * (1.25f - back), 1040 * (1.25f - back), 1040 * (1.25f - back), back * back);
    rr_blend(&pen, 0);
    const float run = gone, pop = age < 220 ? 1 + .16f * rr_wave(age / 440.f) : 1, zoom = (RO_ZOOM + (1 - RO_ZOOM) * run) * pop, wide = RA_CELL * zoom;
    const float hop = -150.f * 4 * run * (1 - run) * .5f;
    const float cx = 960 + ((float)(RC_ROW + RC_CELL * (int)f->reel_slot + 72) - 960) * run, foot = RO_FOOT + ((float)(RC_BOX + 127) - RO_FOOT) * run + hop;
    const unsigned cell = rr_roll.walk ? RUSH_LOOKS + ro_step(rr_roll.walk, (uint64_t)since) : 0;
    rr_crisp(&pen, 1);
    rr_part(&pen, ra_cell(cell), cx - wide / 2, foot - RA_FOOT * zoom, wide, wide, 1);
    rr_crisp(&pen, 0);
    if (f->reel_out) {
        /* It is there: the light and the ring every reward ends with. */
        const float v = ((float)(now - f->reel_out) - RO_CLOSE + 90) / (RO_LAND + 90), r = 60 + 170 * v;
        if (v <= 0 || v >= 1) return;
        rr_blend(&pen, 1);
        rr_part(&pen, ra_part[RA_FLASH], cx - 150, foot - 60 - 150, 300, 300, (1 - v) * (1 - v));
        rr_part(&pen, ra_part[RA_RING], cx - r, foot - 14 - r * .5f, 2 * r, r, (1 - v) * .9f);
        rr_blend(&pen, 0);
        return;
    }
    rr_blend(&pen, 1);
    if (age < 520) {
        const float v = age / 520.f, r = 60 + 620 * v * (2 - v);
        rr_part(&pen, ra_part[RA_RING], 960 - r, RO_FOOT - 20 - r * .5f, 2 * r, r, (1 - v) * .9f);
        rr_part(&pen, ra_part[RA_FLASH], 960 - 150 - 260 * v, mid - 150 - 260 * v, 300 + 520 * v, 300 + 520 * v, (1 - v) * (1 - v));
    }
    /* Sparks: a burst, then a few that keep rising. */
    for (unsigned i = 0; i < 44; ++i) {
        const float a = rr_noise(i * 3 + 1), b = rr_noise(i * 3 + 2), c = rr_noise(i * 3 + 3);
        if (i < 28) {
            const float life = 620 + 620 * c, v = age / life;
            if (v >= 1) continue;
            const float out = (170 + 420 * b) * v * (2 - v), size = (i % 3 ? 12.f + 16 * c : 26.f + 18 * c) * (1 - v * .6f);
            const RaPart from = ra_part[i % 3 ? RA_GLINT : RA_SPARK];
            rr_part(&pen, from, 960 + rr_wave(a + .25f) * out - size, mid + rr_wave(a) * out * .72f + 190 * v * v - size * .6f, 2 * size, 2 * size * (float)from.h / (float)from.w, 1 - v * v);
        } else {
            const float life = 1500 + 1300 * c, v = (age - 300 - 1200 * b) / life;
            if (v < 0) continue;
            const float w = v - (float)(int)v, size = 8 + 9 * c;
            rr_part(&pen, ra_part[RA_GLINT], 960 + (a - .5f) * 420 + 14 * rr_wave(w * 2 + a), RO_FOOT + 26 - 300 * w - size, 2 * size, 2 * size, rr_wave(w * .5f) * .85f);
        }
    }
    rr_blend(&pen, 0);
    const float word = ro_ease((age - 90) / 380.f), lines = ro_ease((age - 420) / 320.f);
    const float ww = 1024 * (1.45f - .45f * word) * 1.12f, wh = 112;
    rr_part(&pen, ra_part[RA_WORD], 960 - ww / 2, 158, ww, wh, word);
    if (word > 0 && age < 900) { rr_blend(&pen, 1); rr_part(&pen, ra_part[RA_WORD], 960 - ww / 2, 158, ww, wh, (1 - ro_ease((age - 300) / 600.f)) * word * .8f); rr_blend(&pen, 0); }
    rr_part(&pen, ra_part[RA_LINE], 960 - 600, 704 + 10 * (1 - lines), 1200, 64, lines);
    rr_part(&pen, ra_part[RA_NAME], 960 - 600, 756 + 10 * (1 - lines), 1200, 64, lines);
}
#include "rush_choice.h"
#include "rush_tarot.h"
#include "rush_glow.h"
#include "rush_flip.h"
#include "rush_brew.h"
#include "rush_steel.h"
/* Back to the simple parts, for the cursor and for words. */
static void rr_plain(ID3D11DeviceContext *dc) {
    ID3D11DeviceContext_VSSetConstantBuffers(dc, 0, 1, &rr.quads);
    ID3D11DeviceContext_VSSetShader(dc, rr.vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(dc, rr.ps, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.sampler);
    ID3D11DeviceContext_OMSetBlendState(dc, rr.blend, NULL, 0xffffffff);
}
/* The way out of the hall and of the Chaos Gate, as the shops have it: their icon, and Exit beside it. */
static void rr_leave(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t now, int gate, float shown) {
    const int x = gate ? PX_GATE_X : PX_HALL_X, y = gate ? PX_GATE_Y : PX_HALL_Y, hot = f->mouse && px_hit(gate, f->pointer_x, f->pointer_y);
    if (shown <= 0) return;
    ChPen pen = ha_begin(dc, shown);
    ha_put(&pen, ca_flash, (float)x, (float)y + 2, 130, 130, 0, 0, 0, .7f);
    ch_blend(&pen, 1);
    if (hot) ha_put(&pen, ca_flash, (float)x, (float)y, 170, 170, 0, 0, RC_RGB(255, 206, 110), .8f + .2f * sinf((float)(now % 100000) / 260.f));
    rr_plain(dc);
    RrDraw draw = {.opacity = shown};
    draw.quad[0] = rr_quad(x - 32, y - 32, RC_LEAVE, RC_H + 10, 64, 64, RC_W, RC_TOTAL, 1);
    draw.quad[1] = rr_quad(x - 44 - 248, y - 26, RC_LEAVE + 80, RC_H + 10, 248, 52, RC_W, RC_TOTAL, 1);
    rr_quads(dc, &draw, 2, rr.art);
}
static int rr_draw(ID3D11Texture2D *buffer, ID3D11Device *device, const RushFrame *f, uint64_t ms, uint64_t now) {
    D3D11_TEXTURE2D_DESC desc;
    ID3D11Texture2D_GetDesc(buffer, &desc);
    const int ends = f->iron.end != 0;                           /* a run is over: nothing of the main screen any more */
    const int bare = !f->fade || ends;                           /* nothing but black yet, or the question */
    if (desc.Width < 640 || desc.Height < 360 || (device != rr.device && !rr_init(device))) return 0;
    if (!bare) { rt_update(f, now); if (!rr_upload(f, ms)) return 0; }
    ha_update(f, now);
    if (!bare) cg_update(f, now);
    wb_update(f->stall != 0);
    const int hers = f->stall && !bare && f->stand.open && wb.art, full = hers && sd_whole(&f->stand, now) >= 1;      /* Deneb's room, and nothing to be seen behind it */
    is_update(f, now);
    /* The hall of the Palace, or the prize for a beaten challenge, lies over the main screen. */
    const RushPalace *hall = &f->hall;
    const int in = !bare && hall->open, gate = !bare && !in && f->gate.open, pays = !bare && !in && !gate && hall->won, over = in || pays || gate, tells = gate ? CG_INFO_W : RC_INFO_W,
        awake = in ? !hall->taken && !hall->out && (int64_t)(now - hall->at) >= ph_ready_at(hall) : gate ? cg_awake(&f->gate, now) : pays && !hall->taken_prize && (int64_t)(now - hall->won_at) >= PP_READY;
    ID3D11RenderTargetView *target = NULL;
    if (FAILED(ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)buffer, NULL, &target))) return 0;
    ID3D11DeviceContext *dc = rr.ctx;
    const float w = (float)desc.Width, h = (float)desc.Height, s = w / RC_W < h / RC_H ? w / RC_W : h / RC_H;
    D3D11_VIEWPORT vp = {(w - RC_W * s) * .5f, (h - RC_H * s) * .5f, RC_W * s, RC_H * s, 0, 1};
    if (!bare) { rr_line(f, ms); rr_maps(device, f, ms); }
    RrDraw draw = {.opacity = (float)f->fade / 255.f};
    ID3D11DeviceContext_VSSetConstantBuffers(dc, 0, 1, &rr.quads);
    ID3D11DeviceContext_OMSetRenderTargets(dc, 1, &target, NULL);
    ID3D11DeviceContext_OMSetBlendState(dc, rr.blend, NULL, 0xffffffff);
    ID3D11DeviceContext_RSSetViewports(dc, 1, &vp);
    ID3D11DeviceContext_VSSetShader(dc, rr.vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(dc, rr.ps, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.sampler);
    ID3D11DeviceContext_IASetPrimitiveTopology(dc, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    unsigned n = 0;
    if (f->night) {                                              /* also beside our picture, on a wide screen */
        static const float black[4] = {0, 0, 0, 1};
        ID3D11DeviceContext_ClearRenderTargetView(dc, target, black);
    }
    if (bare) goto over;
    if (full) goto cards;
    draw.quad[0] = rr_quad(0, 0, 0, 0, RC_W, RC_H, RC_W, RC_TOTAL, 1);
    const int turns = rt.live && !over;                          /* the battles turn over: rush_flip.h draws them */
    rr_quads(dc, &draw, 1, turns ? rt.bare : rr.art);
    if (rr.line && (!f->choice || hers) && !over) {
        draw.quad[0] = rr_quad(RC_INFO - 6, 46, rr_scroll(ms, RC_INFO_W), 0, RC_INFO_W, RC_LINE_H, RC_LINE_W, RC_LINE_H, 1);
        rr_quads(dc, &draw, 1, rr.line);
    }
    for (unsigned i = 0; i < RUSH_CARDS; ++i) {
        RrMap *m = rr_map + i;
        if (!m->drawn || turns || (gate && cg_alone(&f->gate, now))) continue;
        const RECT r = rush_picture(f->selected, i);
        const uint64_t age = ms - m->ready;
        const float shown[12] = {draw.opacity * (age < 200 ? (float)age / 200.f : 1.f)};
        ID3D11DeviceContext_UpdateSubresource(dc, (ID3D11Resource *)rr.view, 0, NULL, shown, 0, 0);
        ID3D11DeviceContext_PSSetConstantBuffers(dc, 1, 1, &rr.view);
        ID3D11DeviceContext_PSSetShader(dc, rr.show_ps, NULL, 0);
        ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.smooth);
        ID3D11DeviceContext_OMSetBlendState(dc, rr.over, NULL, 0xffffffff);
        draw.quad[0] = rr_quad(r.left, r.top, 0, 0, r.right - r.left, r.bottom - r.top, RS_WIDE, RS_HIGH, 4);
        rr_quads(dc, &draw, 1, m->picture);
    }
    ID3D11DeviceContext_PSSetShader(dc, rr.ps, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.sampler);
    ID3D11DeviceContext_OMSetBlendState(dc, rr.blend, NULL, 0xffffffff);
    if (turns) { rt_draw(dc, f, now); rr_plain(dc); }
    if (gate) { cg_draw_place(dc, f, now); rr_plain(dc); }       /* down to the row of the army; the portrait stands before it */
    int drop = 0;
    float shown = 0;
    ID3D11ShaderResourceView *face = rr_faces(device, f, ms, &drop, &shown);
    if (!turns && !gate) { rr_tags(dc, &draw, f); rr_heads(dc, f, ms, !over && !f->choice && !f->stall && !f->reel && !f->ask && !f->ended && !f->opt.open && !f->iron.panel); }
    if (face) {
        const float whole = draw.opacity;
        draw.opacity *= shown;
        draw.quad[0] = rr_quad(RC_FACE_X, RC_FACE_Y + drop, 0, 0, RC_FACE, RC_FACE, RC_FACE, RC_FACE, 1);
        rr_quads(dc, &draw, 1, face);
        draw.opacity = whole;
    }
    if (hers) { if (f->mouse && !f->reel) draw.quad[n++] = rr_quad(f->pointer_x - 5, f->pointer_y - 5, 210, RC_H + 10, 48, 48, RC_W, RC_TOTAL, 1); goto cards; }
    if (f->focus >= RU_ICON && f->focus < RU_ICON + RU_ICONS && !f->choice && !over) draw.quad[n++] = rr_quad(166, 163 + 74 * rush_icon_row(f, f->focus) - 26, 410, RC_H + 10, 248, 52, RC_W, RC_TOTAL, 1);
    if (over && !awake && !(in && !hall->taken && f->mouse) && !(gate && f->mouse)) ;           /* nothing to point at */
    else if (f->mouse) draw.quad[n++] = rr_quad(f->pointer_x - 5, f->pointer_y - 5, 210, RC_H + 10, 48, 48, RC_W, RC_TOTAL, 1);
    else if (gate) {
        int x, y;
        const unsigned wave = (unsigned)(ms / 33) % 32;
        if (cg_wing(f, now, &x, &y)) draw.quad[n++] = rr_quad(x - 82 + (int)(wave < 16 ? wave : 32 - wave) / 2, y - 27, 10, RC_H + 10, 88, 55, RC_W, RC_TOTAL, 1);
    } else if (over) {
        const unsigned wave = (unsigned)(ms / 33) % 32;
        draw.quad[n++] = rr_quad((in ? ph_x((int)hall->over) : pp_x(hall, (int)hall->over_prize)) - CH_W / 2 - 74 + (int)(wave < 16 ? wave : 32 - wave) / 2, (in ? PH_Y : PP_Y) - CH_H / 2 + 60, 10, RC_H + 10, 88, 55, RC_W, RC_TOTAL, 1);
    } else if (f->choice && !f->taken && now >= f->choice_at + CH_READY) {
        const unsigned wave = (unsigned)(ms / 33) % 32;
        draw.quad[n++] = rr_quad(ch_x((int)f->over) - CH_W / 2 - 74 + (int)(wave < 16 ? wave : 32 - wave) / 2, CH_Y + 60, 10, RC_H + 10, 88, 55, RC_W, RC_TOTAL, 1);
    } else if (f->focus && !f->choice) {
        int x = 0, y = 0;
        const unsigned wave = (unsigned)(ms / 33) % 32;
        rr_wing(f, &x, &y);
        draw.quad[n++] = rr_quad(x - 82 + (int)(wave < 16 ? wave : 32 - wave) / 2, y - 27, 10, RC_H + 10, 88, 55, RC_W, RC_TOTAL, 1);
    }
cards:;
    /* The card of a new unit hands over to the roll the moment it stands on its edge. */
    const int rolls = f->reel && (!f->choice || now >= f->reel_at);
    if (!full && !in && !gate) { ha_draw_rolls(dc, f, now); ha_draw_desk(dc, f, now); }
    if (!full && !in) cg_draw_desk(dc, f, now);
    if (hers) wb_draw(dc, f, ms, now, !rolls);
    else if (f->choice && !f->stall && !rolls) ch_draw(dc, f, now);
    else if (!f->choice && ch.art) ch_forget();
    if (in) ha_draw_hall(dc, f, now);
    if (pays) ha_draw_prize(dc, f, now);
    if (gate) cg_draw_rite(dc, f, now);
    rr_plain(dc);
    if (in && px_hall(hall, (int64_t)(now - hall->at))) rr_leave(dc, f, now, 0, draw.opacity * ch_part((int64_t)(now - hall->at), PH_RISE, 260));
    if (gate && gc_free(&f->gate) && awake) rr_leave(dc, f, now, 1, draw.opacity);
    rr_plain(dc);
    if (awake && rr.line) {
        RrDraw line = {.opacity = draw.opacity};
        line.quad[0] = rr_quad(RC_INFO - 6, 46, rr_scroll(ms, tells), 0, tells, RC_LINE_H, RC_LINE_W, RC_LINE_H, 1);
        rr_quads(dc, &line, 1, rr.line);
    }
    if (n && !f->reel) rr_quads(dc, &draw, n, rr.art);
    if (rolls) rr_reel(dc, f, now);
    else if (f->reel) rr_roll_ready(f);                          /* its pictures, while the card still lies there */
    else if (rr_roll.reel) { RR_RELEASE(rr_roll.art); rr_roll.reel = 0; }
over:
    if (ends) { is_draw_end(dc, f, now); rr_plain(dc); }
    else if (f->iron.panel) { is_draw_panel(dc, f, now); rr_plain(dc); }
    if (hall->tell && !hall->banner && !hers) { rt_tell(dc, f, now); rr_plain(dc); }
    if (hall->banner && !hers) { ha_draw_banner(dc, f, now); rr_plain(dc); }
    if (f->opt.open) rr_options(dc, f, ms, now);
    else if (oq.art) oq_release();
    if (f->ask || f->ended) rr_question(dc, f, ms, now);
    else if (rr_ask.ask) { RR_RELEASE(rr_ask.art); rr_ask.ask = 0; }
    ID3D11CommandList *commands = NULL;
    const int ok = SUCCEEDED(ID3D11DeviceContext_FinishCommandList(dc, FALSE, &commands));
    if (ok) {
        ID3D11DeviceContext *immediate = NULL;
        ID3D11Device_GetImmediateContext(device, &immediate);
        ID3D11DeviceContext_ExecuteCommandList(immediate, commands, TRUE);
        RR_RELEASE(immediate); RR_RELEASE(commands);
    }
    RR_RELEASE(target);
    return ok;
}
/* Our screen once more, without the pointer, as dots in memory. */
static void rr_still(ID3D11Device *device, RushFrame *f, uint64_t ms, uint64_t now) {
    uint8_t *to = rush_still_wanted();
    if (!to) return;
    D3D11_TEXTURE2D_DESC desc = {.Width = RC_W, .Height = RC_H, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_DEFAULT, .BindFlags = D3D11_BIND_RENDER_TARGET};
    ID3D11Texture2D *picture = NULL, *copy = NULL;
    ID3D11DeviceContext *dc = NULL;
    D3D11_MAPPED_SUBRESOURCE from;
    int good = 0;
    f->fade = 255;
    f->night = f->mouse = 1;
    f->pointer_x = f->pointer_y = -4000;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(device, &desc, NULL, &picture)) && rr_draw(picture, device, f, ms, now)) {
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ID3D11Device_GetImmediateContext(device, &dc);
        if (SUCCEEDED(ID3D11Device_CreateTexture2D(device, &desc, NULL, &copy))) {
            ID3D11DeviceContext_CopyResource(dc, (ID3D11Resource *)copy, (ID3D11Resource *)picture);
            if (SUCCEEDED(ID3D11DeviceContext_Map(dc, (ID3D11Resource *)copy, 0, D3D11_MAP_READ, 0, &from))) {
                for (unsigned y = 0; y < RC_H; ++y) {
                    const uint32_t *line = (const uint32_t *)(const void *)((const uint8_t *)from.pData + (size_t)y * from.RowPitch);
                    uint32_t *out = (uint32_t *)(void *)(to + (size_t)y * RC_W * 4);
                    for (unsigned x = 0; x < RC_W; ++x) out[x] = line[x] | 0xff000000u;
                }
                ID3D11DeviceContext_Unmap(dc, (ID3D11Resource *)copy, 0);
                good = 1;
            }
        }
    }
    RR_RELEASE(copy); RR_RELEASE(picture); RR_RELEASE(dc);
    rush_still_taken(good);
}
static void rush_render(IDXGISwapChain *chain) {
    RushFrame f;
    if (!rush_snapshot(&f)) { if (rr.device) rr_release(); return; }
    ID3D11Texture2D *buffer = NULL;
    if (FAILED(IDXGISwapChain_GetBuffer(chain, 0, &vs_texture_iid, (void **)&buffer))) return;
    ID3D11Device *device = NULL;
    ID3D11Texture2D_GetDevice(buffer, &device);
    const uint64_t ms = GetTickCount64(), now = rush_ms();
    if (rr_draw(buffer, device, &f, ms, now)) rr_still(device, &f, ms, now);
    RR_RELEASE(device); RR_RELEASE(buffer);
}
