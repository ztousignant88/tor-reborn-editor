/* Standalone rules for a local local co-op trial. No engine calls or game writes. */
#ifndef TOR_MP_OWNERSHIP_H
#define TOR_MP_OWNERSHIP_H
#include <stdint.h>

enum MpOwner { MP_NATIVE, MP_P1, MP_P2, MP_P3, MP_P4 };
enum MpMode { MP_OFF, MP_COOP, MP_OPPOSITION, MP_DUEL };
enum { MP_SQUARES = 12 };
typedef struct {
    uint64_t actor; /* Nonzero, battle-local stable key. Zero marks an empty square. */
    enum MpOwner owner;
} MpSeat;

/* Bit 0 is the first local deployment square, irrespective of map rotation.
 * Replace the mask with the measured shade pattern if it differs in game. */
static unsigned mp_checkerboard(void) {
    unsigned mask = 0;
    for (unsigned i = 0; i < MP_SQUARES; ++i)
        if (((i % 4 + i / 4) & 1) == 0) mask |= 1u << i;
    return mask;
}

/* Store manual assignments by actor before committing the tile rule. Rebuild
 * from the final formation on every confirmation, never from marching order. */
static int mp_freeze(MpSeat out[MP_SQUARES], const uint64_t squares[MP_SQUARES],
                     unsigned p1_mask, const MpSeat *overrides, unsigned count) {
    MpSeat next[MP_SQUARES] = {0};
    if (count > MP_SQUARES || (count && !overrides) || p1_mask >> MP_SQUARES) return 0;
    for (unsigned j = 0; j < count; ++j) {
        if (!overrides[j].actor || (overrides[j].owner != MP_P1 && overrides[j].owner != MP_P2))
            return 0;
        for (unsigned k = 0; k < j; ++k)
            if (overrides[k].actor == overrides[j].actor) return 0;
    }
    for (unsigned i = 0; i < MP_SQUARES; ++i) {
        if (!squares[i]) continue;
        for (unsigned k = 0; k < i; ++k)
            if (squares[k] == squares[i]) return 0;
        next[i].actor = squares[i];
        next[i].owner = p1_mask & (1u << i) ? MP_P1 : MP_P2;
        for (unsigned j = 0; j < count; ++j)
            if (squares[i] == overrides[j].actor) next[i].owner = overrides[j].owner;
    }
    for (unsigned i = 0; i < MP_SQUARES; ++i) out[i] = next[i];
    return 1;
}

/* The adapter must positively identify regular, controllable fighters.
 * Never pass a preview, scripted turn, Charmed actor, spectator, or unknown
 * faction through as eligible. A mode describes one battle, not a global flag. */
static enum MpOwner mp_turn(enum MpMode mode, const MpSeat *seats, uint64_t actor,
                            unsigned side, int eligible) {
    if (!eligible || !actor || (side != 1 && side != 2)) return MP_NATIVE;
    if (mode == MP_OPPOSITION || mode == MP_DUEL) return side == 1 ? MP_P1 : MP_P2;
    if (mode == MP_COOP && seats && side == 1)
        for (unsigned i = 0; i < MP_SQUARES; ++i)
            if (seats[i].actor == actor) return seats[i].owner;
    return MP_NATIVE;
}

enum MpInput { MP_PASS, MP_DISCONNECTED, MP_WAIT_RELEASE, MP_USE_P1, MP_USE_P2, MP_USE_P3, MP_USE_P4 };
typedef struct { enum MpOwner owner; int ready; } MpGate;

/* Feed device status as two bit masks, P1 in bit 0. The adapter supplies
 * neutral after applying the game's stick and trigger dead zones. Keep the
 * selected pad connected while waiting, but pass no buttons or axes. */
static enum MpInput mp_route(MpGate *gate, enum MpOwner owner, unsigned connected,
                             unsigned neutral) {
    if (owner != gate->owner) *gate = (MpGate){owner, 0};
    if (owner < MP_P1 || owner > MP_P4) return MP_PASS;
    unsigned bit = 1u << (owner-1);
    if (!(connected & bit)) {
        gate->ready = 0;
        return MP_DISCONNECTED;
    }
    if (!gate->ready) {
        if (!(neutral & bit)) return MP_WAIT_RELEASE;
        gate->ready = 1;
    }
    return (enum MpInput)(MP_USE_P1 + owner - MP_P1);
}

/* Logical sample only. Do not cast an engine buffer to this type.
 * Leave connection metadata and device identity outside the copied payload.
 * All controllers share one battle command stream. */
typedef struct { uint32_t buttons; int32_t lx, ly, rx, ry; } MpSample;
static enum MpInput mp_command(MpGate *gate, enum MpOwner owner, unsigned connected,
                               unsigned neutral, const MpSample *players, MpSample *command) {
    enum MpInput result = mp_route(gate, owner, connected, neutral);
    if (result >= MP_USE_P1 && result <= MP_USE_P4)
        *command = players[result - MP_USE_P1];
    else if (result != MP_PASS)
        *command = (MpSample){0};
    return result;
}
/* Native placement order starts at the left corner (0,2). The far
 * corner is (0,0). A map rotation does not rotate this preview. */
static inline unsigned mp_square(unsigned x, unsigned y) {
    return x<4 && y<3 ? 1+x+4*(2-y) : 0;
}
static inline enum MpOwner mp_tile(unsigned square,unsigned count,unsigned rotate) {
    if (!square || square>MP_SQUARES || count<2 || count>4) return MP_NATIVE;
    unsigned index=square-1;
    unsigned group=count==4 ? index%4 : count==3 ? 2-index/4 : !(mp_checkerboard() & (1u<<index));
    return (enum MpOwner)(1+(group+rotate)%count);
}
#endif
