/* Deneb's Emporium: what lies where at which moment. The Rush screen gives way to her room, she sits on the lid of her
 * cauldron and says hello, hops off, the lid flies away and three lights rise from the pot: green, blue and gold, each becomes
 * a covered card. She sits on the one that is chosen. One is paid for: the other two go back into the pot, the coins follow, it
 * boils over and the card turns. On the way out the cards go back into the pot, she sits down on it again, says goodbye, and
 * the Rush screen is there. Nothing left since the last victory: she stays where she is and says so.
 * Both threads ask these functions, so sounds and picture cannot drift apart. Times are milliseconds.
 * No engine access, no drawing. */
#ifndef RUSH_STAND_H
#define RUSH_STAND_H
#include "rush_deal.h"
enum { SD_CARDS = 3, SD_Y = 552, SD_PITCH = 476, SD_POT_X = RC_W / 2, SD_POT_Y = 934, SD_PURSE_X = 96, SD_PURSE_Y = 1006 };
/* The opening. */
enum { SD_COMES = 280, SD_HELLO = 320, SD_RISE = 620, SD_JUMP = 1050, SD_JUMPS = 900, SD_LID = 1170, SD_FIRST = 1250, SD_NEXT = 150, SD_FLY = 560, SD_FORM = 420,
       SD_READY = SD_FIRST + 2 * SD_NEXT + SD_FLY + SD_FORM + 60, SD_NOTHING = 3000, SD_HOP = 360, SD_GUARD = 220 };
/* The way out: the cards sink, she sits down, the room goes. */
enum { SD_SINK = 440, SD_GOES = 320 };
/* After the second press, counted from there. The card turns at CS_TURN (rush_deal.h). */
enum { SP_GATHER = 620, SP_COINS = 260, SP_PAID = 1500, SP_BOIL = 1300, SP_ALL = 16, SP_LEAP = CS_TURN - 150, SP_LANDS = CS_TURN + CH_TURN + 220 };
static const uint16_t sd_price[SD_CARDS] = {10000, 20000, 40000};                             /* Goth, always the same: green, blue, gold */
static inline float sd_size(void) { return .875f; }
static inline int sd_x(int k) { return RC_W / 2 + (k - 1) * SD_PITCH; }
static inline int sd_there(const RushStand *s, int k) { return k >= 0 && k < SD_CARDS && (s->there >> k & 1); }
static inline int sd_hit(const RushStand *s, int x, int y) {
    const int w = CH_W * 7 / 16 + 6, h = CH_H * 7 / 16 + 8;
    for (int k = 0; k < SD_CARDS; ++k) if (sd_there(s, k) && x >= sd_x(k) - w && x < sd_x(k) + w && y >= SD_Y - h && y < SD_Y + h) return k;
    return -1;
}
/* The next card in this direction, or the same one. */
static inline unsigned sd_step(const RushStand *s, int way) {
    for (int k = (int)s->over + way; k >= 0 && k < SD_CARDS; k += way) if (sd_there(s, k)) return (unsigned)k;
    return s->over;
}
static inline int sd_fly_at(int k) { return SD_FIRST + k * SD_NEXT; }
static inline float sd_formed(int64_t t, int k) { return ch_part(t, sd_fly_at(k) + SD_FLY, SD_FORM); }
static inline unsigned sd_landed(const RushStand *s, int64_t t) { unsigned n = 0; for (int k = 0; k < SD_CARDS; ++k) n += sd_there(s, k) && t >= sd_fly_at(k) + SD_FLY; return n; }
/* Leaving with the cards still there, or with nothing left to put away. */
static inline int sd_sinks(const RushStand *s) { return s->out && !s->sold && !s->none && (int64_t)(s->out - s->at) >= SD_READY; }
static inline int sd_close(const RushStand *s) { return (sd_sinks(s) ? SD_SINK - 60 : 0) + (s->sold ? RO_CLOSE : SD_GOES); }
/* How much of her room there is, 0 to 1. Below 1 the Rush screen is seen behind it. */
static inline float sd_whole(const RushStand *s, uint64_t now) {
    const int in = s->sold ? RO_CLOSE - 60 : SD_GOES;
    return ro_ease(ch_part((int64_t)(now - s->at), 0, SD_COMES)) * (s->out ? 1 - ro_ease(ch_part((int64_t)(now - s->out), sd_close(s) - in, in)) : 1);
}
/* The way out can be seen and pressed. */
static inline int sd_leaves(const RushStand *s, int64_t t) { return s->open && !s->sold && !s->out && t >= SD_RISE; }
/* The war funds while the coins are on their way. */
static inline unsigned sd_funds(const RushStand *s, int64_t since) {
    if (!s->sold) return s->goth;
    return s->goth - (unsigned)((float)(s->goth - s->left) * ro_ease(ch_part(since, SP_COINS, SP_PAID - SP_COINS)) + .5f);
}
#endif
