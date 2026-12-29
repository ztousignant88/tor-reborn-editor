/* The page of options (rush_options.h), painted: the window, the bar and the cursors of the game's own question, its typeface
 * and its words for on and off. It lies over the title menu. Part of rush_render.h, graphics thread. */
#ifndef RUSH_OPTPAGE_H
#define RUSH_OPTPAGE_H
static struct { unsigned open, over; uint8_t set[OP_SETS]; ID3D11ShaderResourceView *art; } oq;
static void oq_release(void) { RR_RELEASE(oq.art); oq.open = 0; }
static const wchar_t *oq_label(const RushOptions *o, unsigned row) {
    static const wchar_t *const label[OP_SETS] = {L"Rivals", L"Rival frequency", L"Throw units", L"AI Plus", L"Enemy archers shoot downhill", L"Upgraded Generics", L"Random Music", L"Palace: always a Nightmare", L"Legendary start", L"Unlimited battle rolls"};
    return row < OP_SETS ? label[row] : o->word[OPW_BACK];
}
static const wchar_t *oq_help(const RushOptions *o) {
    static const wchar_t *const help[OP_SETS][2] = {
        {L"No rivals come, and nobody new becomes one. The Warren Report keeps those you have met.", L"Enemies you have met can come back in later battles, with a name and a history."},
        {L"Rivals come to about six battles in ten, mostly one at a time.", L"Rivals come to about nine battles in ten, often two or three at once."},
        {L"Nobody can be lifted or thrown.", L"Your humanoids can lift another one beside them and throw it."},
        {L"As in the original game: the AI sees no use in spells and skills that cause conditions.", L"The AI gives spells and skills that cause conditions their full worth, and uses them."},
        {L"Enemy archers keep to their usual range.", L"Enemy archers also hit targets below them beyond their usual range, if the arrow gets there."},
        {L"Upgraded classes such as Gladiator, Night Crow or Titan are only met as enemies.", L"New units can also be of an upgraded class, from Gladiator and Night Crow to Phoenix and Titan."},
        {L"A new run begins with the usual song of the Rush Mode screen.", L"Every new run gets its own song at random. You can still change it in the Warren Report."},
        {L"The Palace of the Dead offers Dares and Ordeals, and a Nightmare one time in three.", L"In a casual run the Palace of the Dead always offers one of each: a Dare, an Ordeal and a Nightmare."},
        {L"The first unit of a new casual run is a true random roll.", L"The first unit of a new casual run is always a Legendary one."},
        {L"In a casual run you can ask for three new battles three times after each victory.", L"In a casual run you can ask for three new battles as often as you like."}};
    if (o->over >= OP_SETS) return L"Return to the menu.";
    return o->can[o->over] ? help[o->over][o->set[o->over] != 0] : L"This part of the mod could not be put in place. Check menu-mods.log.";
}
static int rush_compose_options(uint32_t *p, const RushOptions *o) {
    static const uint32_t ink = RC_RGB(56, 45, 38), faint = RC_RGB(158, 144, 128), light = RC_RGB(237, 232, 206);
    RcCanvas c;
    if (!rc_open(&c, p, OQ_W, OQ_ALL)) return 0;
    memset(p, 0, (size_t)OQ_W * OQ_ALL * 4);
    const int foot = op_row_top(OP_BACK) + OP_STEP;
#define OQ_PUT(name, x, y, w, h, frame) rq_put_on(p, OQ_W, OQ_ALL, name, (x) - OQ_X, (y) - OQ_Y, w, h, frame)
#define OQ_SAY(font, x, y, s, ink, flags) rc_text(&c, font, (x) - OQ_X, (y) - OQ_Y, s, ink, flags)
    OQ_PUT("ask_win", OP_LEFT, OP_TOP, OP_WIDE, foot + OP_HELP - OP_TOP, 1);
    OQ_PUT("opt_cap", OP_LEFT + 37, OP_TOP + 30, 0, 0, 0);
    OQ_SAY(RF_CAP, OP_LEFT + 37 + 24, OP_TOP + 51, L"Rush Options", light, 0);
    OQ_PUT("opt_bar", OP_BAR_X, op_row_top(o->over) + (OP_STEP - OP_BAR_H) / 2, 0, 0, 0);
    for (unsigned row = 0; row < OP_ROWS; ++row) {
        const int base = op_row_top(row) + OP_STEP / 2 + 10;
        const int idle = row < OP_SETS && (!o->can[row] || (row == OP_WHERE && !o->set[OP_RIVALS])), closed = o->iron && op_casual(row);
        OQ_SAY(RF_ASK, OP_BAR_X + 54, base, oq_label(o, row), idle || closed ? faint : ink, 0);
        if (row >= OP_SETS) continue;
        if (closed) { OQ_SAY(RF_ASK, (OP_WORD_0 + OP_WORD_1) / 2, base, L"Casual runs only", faint, RC_CENTRE); continue; }
        const wchar_t *const word[2] = {row == OP_WHERE ? L"Often" : o->word[OPW_OFF], row == OP_WHERE ? L"Everywhere" : o->word[OPW_ON]};
        const int at[2] = {OP_WORD_0, OP_WORD_1}, set = o->set[row] != 0;
        if (!idle) OQ_PUT("opt_on", at[set] - 98, op_row_top(row) + (OP_STEP - 42) / 2, 0, 0, 0);
        for (int k = 0; k < 2; ++k) OQ_SAY(RF_ASK, at[k], base, word[k], !idle && k == set ? light : faint, RC_CENTRE);
    }
    for (int i = 0; i < OP_BAR_W; ++i) {                      /* a line above the help, soft at both ends */
        const int near_ = min(i, OP_BAR_W - 1 - i);
        rc_over(p + (size_t)(foot + 12 - OQ_Y) * OQ_W + (OP_BAR_X - OQ_X) + i, RC_RGB(93, 76, 51), (unsigned)min(near_, 150));
    }
    rc_wrap(&c, RF_BODY, OP_BAR_X + 30 - OQ_X, foot + 50 - OQ_Y, OP_BAR_W - 60, 32, 2, oq_help(o), ink);
    OQ_SAY(RF_SMALL, OP_BAR_X + 30, foot + 114, L"These settings count for every Rush run, also for one that you continue.", RC_RGB(120, 104, 88), 0);
    rq_put_on(p, OQ_W, OQ_ALL, "wing", 10, OQ_H + 5, 0, 0, 0);
    rq_put_on(p, OQ_W, OQ_ALL, "hand", 110, OQ_H + 5, 0, 0, 0);
#undef OQ_PUT
#undef OQ_SAY
    rc_close(&c);
    return 1;
}
static void rr_options(ID3D11DeviceContext *dc, const RushFrame *f, uint64_t ms, uint64_t now) {
    static const uint32_t dot = 0xff000000u;
    const RushOptions *o = &f->opt;
    if (!rr_ask.black) rr_ask.black = rr_texture(&dot, 1, 1);
    if (!oq.art || oq.open != o->open || oq.over != o->over || memcmp(oq.set, o->set, sizeof oq.set)) {
        uint32_t *pixels = HeapAlloc(GetProcessHeap(), 0, (size_t)OQ_W * OQ_ALL * 4);
        RR_RELEASE(oq.art);
        if (pixels && rush_compose_options(pixels, o)) oq.art = rr_texture(pixels, OQ_W, OQ_ALL);
        if (pixels) HeapFree(GetProcessHeap(), 0, pixels);
        oq.open = o->open; oq.over = o->over;
        memcpy(oq.set, o->set, sizeof oq.set);
    }
    const float in = now > o->at ? ro_ease((float)(now - o->at) / 130.f) : 0, out = o->out && now > o->out ? ro_ease((float)(now - o->out) / OP_CLOSE) : 0, here = in * (1 - out);
    RrDraw draw = {.opacity = .5f * here};
    ID3D11DeviceContext_OMSetBlendState(dc, rr.blend, NULL, 0xffffffff);
    ID3D11DeviceContext_PSSetSamplers(dc, 0, 1, &rr.sampler);
    draw.quad[0] = (RrQuad){{-1, 1, 2, -2}, {0, 0, 1, 1}};
    if (rr_ask.black && draw.opacity > 0) rr_quads(dc, &draw, 1, rr_ask.black);
    if (!oq.art || here <= 0) return;
    const float size = .95f + .05f * here, w = OQ_W * size, h = OQ_H * size;
    draw.opacity = here;
    draw.quad[0] = (RrQuad){{(OQ_X + OQ_W / 2 - w / 2) / 960.f - 1, 1 - (OQ_Y + OQ_H / 2 - h / 2) / 540.f, w / 960.f, -h / 540.f}, {0, 0, 1, (float)OQ_H / OQ_ALL}};
    const unsigned wave = (unsigned)(ms / 33) % 32;
    if (f->mouse) draw.quad[1] = rr_quad(f->pointer_x - 5, f->pointer_y - 5, 110, OQ_H + 5, 48, 48, OQ_W, OQ_ALL, 1);
    else draw.quad[1] = rr_quad(OP_BAR_X + 14 - 82 + (int)(wave < 16 ? wave : 32 - wave) / 2, op_row_top(o->over) + OP_STEP / 2 - 27, 10, OQ_H + 5, 88, 55, OQ_W, OQ_ALL, 1);
    rr_quads(dc, &draw, f->ask ? 1 : 2, oq.art);
}
#endif
