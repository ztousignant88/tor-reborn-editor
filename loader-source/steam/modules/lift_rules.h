/* Steam 1.0.8. A lift is a reversible change to occupancy, not a walk.
 * The native movement snapshot must survive an entire pickup / put-down. */
static int lt_may_act(uint8_t *u) {
    if (!((uint8_t (*)(void *))LT_ENGINE(0x33e020))(u)) return 0;
    static const uint8_t locks[]={4,11,13,14}; /* sleep, petrify, shackle, stop */
    for (unsigned i=0;i<sizeof locks;i++)
        if (((uint8_t (*)(void *,unsigned))LT_ENGINE(0x342b60))(u,locks[i])) return 0;
    return 1;
}
static int lt_anchored(uint8_t *target) {
    if (((uint8_t (*)(void *,unsigned))LT_ENGINE(0x342b60))(target,18)) return 1;
    /* Same effective character and Steadfast test as knockback at 452c29. */
    _Alignas(16) uint8_t tmp[16]={0};
    uint8_t *ref=((uint8_t *(*)(void *,void *))LT_ENGINE(0x3418c0))(target,tmp);
    return ref && !ref[8] && rv_ptr(ref) &&
        ((int (*)(void *,unsigned))LT_ENGINE(0x333730))(rv_ptr(ref),191);
}
static int lt_after_walk(const LiftPair *p) {
    return !p->prior_move && lt_pos(p->carrier)!=p->picked_at &&
           !(rv_u32(lt.battle+0x1d20)&LT_MOVE_LOCK);
}
static void lt_put_down(LiftPair *p) {
    if (!lt_matches(p)) {lt_drop(p);return;}
    uint8_t *v=p->rider,*cell=lt_cell(p->home);
    if ((rv_ptr(cell) && rv_ptr(cell)!=v) || (rv_ptr(cell+8) && rv_ptr(cell+8)!=v)) {
        /* An irreversible trap or scripted displacement took the old tile. */
        lt_drop(p);return;
    }
    if (lt_pos(p->carrier)==p->picked_at) lt_set_facing(p->carrier,p->carrier_face);
    lt_set_facing(v,p->rider_face);
    ((void (*)(void *,uint32_t,void *))LT_ENGINE(0x3bf520))(lt.board,p->home,v);
    *p=(LiftPair){0};
}
static void lt_release_turn(void) {
    /* Forced control changes cannot carry a passenger into the next turn.
     * Riding uses the same pair storage, but lasts across turns. */
    for (unsigned i=0;i<LT_MAX;i++) {
        LiftPair *p=&lt.pair[i];
        if (p->carrier && p!=order_lt.clip) lt_put_down(p);
    }
}
static int lt_terrain(uint32_t pos) {
    int id=((int (*)(int,int))LT_ENGINE(0x2dc480))(pos&31,pos>>16);
    const uint8_t *row=mm_race_row(0xd68388,(unsigned)id,18);
    if (!row) return 0;
    return row[16]?LT_PIT:row[17]?0:LT_SAFE;
}
#include "lift_arc.h"
static int lt_forecast(LiftPair *p,uint32_t pos,LiftLanding *out) {
    /* 451890 resolves forced movement. Mode 1 is an open destination.
     * The only simulation state read is the live target's KO reason on a
     * pit. No collision, hit roll, damage roll or combat RNG is involved. */
    int16_t ids[2]={p->carrier[VS_UNIT_SLOT],p->rider[VS_UNIT_SLOT]};
    uint8_t *units=rv_ptr(lt.battle+0x1b40);
    if (!units || ids[0]>=LT_MAX || ids[1]>=LT_MAX ||
        rv_ptr(units+8*ids[0])!=p->carrier || rv_ptr(units+8*ids[1])!=p->rider) return 0;
    _Alignas(16) uint8_t state[12+72*LT_MAX]={0};
    void *ctx[]={lt.battle,NULL,state};
    int8_t index=0;
    *out=(LiftLanding){0};
    ((void (*)(void *,void *,void *,uint32_t,uint32_t,void *,unsigned))LT_ENGINE(0x451890))
        (ids,out,&index,pos,lt_pos(p->carrier),ctx,1);
    if (out->via!=pos) return 0;
    if (lt_terrain(pos)==LT_PIT) return out->kind==LT_PIT || out->kind==LT_RETURN;
    return out->kind==LT_SAFE || out->kind==LT_FALL;
}
static void lt_land(LiftOrder *q) {
    LiftPair *p=q->clip;
    if (!p) return;
    q->clip=NULL;
    if (!lt_matches(p)) {lt_drop(p);return;}
    uint8_t *v=p->rider;
    LiftLanding hit=q->landing;
    if (hit.kind==LT_RETURN) {
        /* The stock recovery tile is the launch square, still occupied.
         * Jump back to an open neighbour without taking over that square. */
        float from[3];memcpy(from,v+0x20,sizeof from);
        if (lt_drop(p)) {
            LiftLeap *leap=lt.leap+v[VS_UNIT_SLOT];
            memcpy(leap->from,from,sizeof from);leap->x=leap->y=0;
        }
        return;
    }
    *p=(LiftPair){0};
    if (hit.kind==LT_PIT) {
        ((void (*)(void *,unsigned,void *))LT_ENGINE(0x343350))(v,6,q->actor);
    } else if (hit.kind==LT_FALL && hit.damage) {
        _Alignas(16) uint8_t result[64]={0};
        void *impact=((void *(*)(void *,void *,int,void *))LT_ENGINE(0x341eb0))
            (v,result,(int)hit.damage,NULL);
        ((void (*)(void *,int))LT_ENGINE(0x33d770))(impact,1);
    } else return;
    unsigned reason=rv_u32(v+0x2f0);
    if (reason && reason<=8) {
        int mode=((int (*)(void *,unsigned))LT_ENGINE(0x331a00))(v+VS_CHARACTER,reason==2);
        ((void (*)(void *,void *,unsigned,int,int,int,unsigned))LT_ENGINE(0x33e240))
            (v,q->battle,reason,mode,0,1,0);
    }
}
