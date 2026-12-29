/* A heading of the Warren Report that the game does not have, put together from the letters of those it has.
 *
 * The headings (WARREN REPORT, TIDINGS, TITLES ...) are pictures, 248 dots wide and 44 high, one word each, slanted letters that end at
 * the right edge. A run has trials in the place of the titles (rush_trials.h), and there is no picture with that word. So its letters are
 * taken out of the player's own pictures while the game starts: a letter is what lies between two slanted lines. Its shadow
 * falls to the right, a few dots over that line, and is taken along; what the letter before it throws in from the left is left out. */
#ifndef RUSH_WORD_INCLUDED
#define RUSH_WORD_INCLUDED
#include "rush_pic.h"
enum { RL_WORD_W = 248, RL_WORD_H = 44, RL_WORD = 80 + RL_WORD_W * RL_WORD_H, RL_SOFT = 150, RL_WORDS = 9 };
typedef struct { uint8_t picture; uint8_t from, to; } RlLetter;       /* which of the game's headings, and between which lines, in the middle of its height */
static _Alignas(16) uint8_t rl_trials[RL_WORD];
static const RlLetter rl_trials_of[] = {{6, 154, 172}, {1, 69, 87}, {9, 198, 206}, {8, 162, 180}, {6, 194, 208}, {6, 225, 248}};       /* T(ITLES) (WAR)R(EN) (TACT)I(CS) (B)A(SICS) (TIT)L(ES) (TITLE)S */
/* The slanted line through this place in the middle: one dot to the left every five dots down. */
static int rl_line(int middle, int y) { const int v = 49 - 2 * y; return middle + (v >= 0 ? v / 10 : -((9 - v) / 10)); }
static int rl_deep(const RiPic *p, int x, int y) { return x >= 0 && x < p->w ? (int)(p->p[(size_t)y * p->w + x] >> 24) : 0; }
static RiPic rl_spell(const RiPic *game, const RlLetter *letter, unsigned n) {
    RiPic out = ri_new(RL_WORD_W, RL_WORD_H);
    int at = RL_WORD_W;
    for (unsigned i = 0; i < n; ++i) at -= letter[i].to - letter[i].from;
    for (unsigned i = 0; out.p && i < n; at += letter[i].to - letter[i].from, ++i) {
        const RiPic *p = game + letter[i].picture - 1;
        RiPic one = ri_new(RL_WORD_W, RL_WORD_H);
        if (!one.p || !p->p || p->h != RL_WORD_H) { ri_free(&one); ri_free(&out); return out; }
        for (int y = 0; y < RL_WORD_H; ++y) {
            int from = rl_line(letter[i].from, y), to = rl_line(letter[i].to, y);
            const int end = to + 4;
            while (from < to && rl_deep(p, from, y) && rl_deep(p, from, y) < RL_SOFT && rl_deep(p, from + 1, y) <= rl_deep(p, from, y)) ++from;
            while (to < end && rl_deep(p, to, y) && rl_deep(p, to, y) < RL_SOFT && rl_deep(p, to, y) < rl_deep(p, to - 1, y) - 8) ++to;
            for (int x = from; x < to; ++x) {
                const int own = x - letter[i].from + at;
                if (x >= 0 && x < p->w && own >= 0 && own < RL_WORD_W) one.p[(size_t)y * RL_WORD_W + own] = p->p[(size_t)y * p->w + x];
            }
        }
        ri_over(&out, &one, 0, 0);
        ri_free(&one);
    }
    return out;
}
/* words: the file with the headings. The picture says that it is there with its first byte, which is written last. */
static int rl_heading(RiFile words, uint8_t *to, const RlLetter *letter, unsigned n, const char *name) {
    RiPic game[RL_WORDS] = {{0}};
    RiFile head = {0};
    int ok = 1;
    for (unsigned i = 0; i < n; ++i) {
        char called[32];
        const unsigned k = letter[i].picture - 1u;
        if (k >= RL_WORDS || game[k].p) continue;
        snprintf(called, sizeof called, "wr_text_img_title_%02u", k + 1);
        const RiFile t = ri_named(ri_entry(words, 0), called);
        game[k] = ri_unpack(t, 0, 0, 0, 0);
        ok &= game[k].p && game[k].h == RL_WORD_H;
        if (ok && game[k].w == RL_WORD_W) head = t;
    }
    ok = ok && head.n >= 80 && rf_u32(head.p + 0x24) == 52 && rf_u32(head.p + 0x18) == 80;
    RiPic word = ok ? rl_spell(game, letter, n) : (RiPic){0};
    for (unsigned i = 0; i < RL_WORDS; ++i) ri_free(game + i);
    if (!word.p) return 0;
    for (unsigned y = 0; y < RL_WORD_H / 4; ++y)
        for (unsigned x = 0; x < RL_WORD_W / 4; ++x) rb_fit(to + 80 + (y * (RL_WORD_W / 4) + x) * 16, word.p + (size_t)y * 4 * RL_WORD_W + x * 4, RL_WORD_W, 200);
    ri_free(&word);
    memcpy(to + 1, head.p + 1, 51);
    memset(to + 52, 0, 28);
    strcpy((char *)to + 52, name);
    MemoryBarrier();
    to[0] = head.p[0];
    return 1;
}
#endif
