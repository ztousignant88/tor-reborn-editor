/* Two bonus objectives, held to what they say while a run is on. The story keeps the game's own ways.
 *
 * "Knock back an enemy.": the game counts every blow that hurts an enemy. Its question about the blow (0x4CA480, asked at
 * 0x46CD71) is whether the kind at +4 is 1 to 6. An ordinary blow has the kind 1. One that pushes has bit 0 set at +0x34
 * and the kind 2 to 6, which says how the enemy came down (0x44CF60 puts both there).
 *
 * "Win without using a ranged weapon attack or casting stones.": no battle of the game has it, so nobody saw that it stands
 * in the wrong list. The game has two of them, by the kind of condition: one is gone through after every action, the other
 * when the battle is over, and only if it was won. "Not so far" (kind 11) is in the first, and true with the first action.
 */
enum { GL_EARLY = 0xc9bb90, GL_LATE = 0xc9bc10, GL_NOT_USED = 11, GL_ANSWER = 0x34f6a0 };
typedef unsigned (*GlTest)(uint8_t *goal, unsigned condition, uint8_t *tally);
static void *gl_next_push;
static unsigned gl_push(uint8_t *blow) {
    const unsigned hurt = ((unsigned (*)(uint8_t *))gl_next_push)(blow) & 255;
    return hurt && rush_run() ? blow[0x34] & 1 && re_u32(blow + 4) > 1 : hurt;
}
static unsigned gl_answer(uint8_t *goal, unsigned condition, uint8_t *tally) { return ((GlTest)(void *)(mm_base + GL_ANSWER))(goal, condition, tally) & 255; }
static unsigned gl_early(uint8_t *goal, unsigned condition, uint8_t *tally) { return rush_run() ? 0 : gl_answer(goal, condition, tally); }
static unsigned gl_late(uint8_t *goal, unsigned condition, uint8_t *tally) { return rush_run() ? gl_answer(goal, condition, tally) : 0; }
/* Both lists hold the addresses of the answers, eight bytes each; an empty place is passed over. */
static int gl_ready(void) {
    uint8_t *early = mm_base + GL_EARLY + 8 * GL_NOT_USED, *late = mm_base + GL_LATE + 8 * GL_NOT_USED;
    GlTest first = gl_early, second = gl_late;
    if (rv_ptr(early) != mm_base + GL_ANSWER || rv_ptr(late)) return 0;
    return mm_write(late, &second, sizeof second) && mm_write(early, &first, sizeof first);
}
