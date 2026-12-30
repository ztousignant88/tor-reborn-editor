/* Steam 1.0.8. A lift is a reversible change to occupancy, not a walk.
 * The native movement snapshot must survive an entire pickup / put-down. */
#include <math.h>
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
/* Within reach of the arms: at most one step up or down. */
static int lt_level(uint32_t a,uint32_t b) {
    int (*height)(int,int)=(int (*)(int,int))LT_ENGINE(0x2dc3e0);
    int d=height(a&31,a>>16)-height(b&31,b>>16);
    return d>=-1 && d<=1;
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
/* Whoever flies or teleports is not lost in a pit. The game has a way back
 * for them after a blow that pushes them over the edge, reaction 5 (454bf0,
 * 4554b0): they sink, turn round and fly up in the pose their body moves
 * in, or vanish and appear on the ground. It takes them back to the tile
 * they are registered on, so they get the open one nearest to the pit. */
enum {LT_REACTION=3, LT_ESCAPE_MS=9000, LT_CONTACT_MS=1090};
#define LT_LAST_LEG 0.95f
static int lt_escape(LiftOrder *q,LiftPair *p) {
    uint8_t *v=p->rider;
    uint32_t pit=p->home,spot=~0u;
    int best=INT32_MAX;
    lt_clear(v);
    for (unsigned i=0;i<1024;i++) {
        uint32_t pos=ra_xy(i);
        if (!lt_ground(v,pos) || lt_terrain(pos)!=LT_SAFE) continue;
        int x=(int)(pos&31)-(int)(pit&31),y=(int)(pos>>16)-(int)(pit>>16);
        int away=64*(x*x+y*y)+(int)lt_distance(lt_pos(p->carrier),pos);
        if (away<best) {best=away;spot=pos;}
    }
    LiftEscape e={.unit=v,.key=p->bkey,.start=LT_NOW(),.spot=spot};
    memcpy(e.from,v+0x20,sizeof e.from);
    if (spot==~0u || !lt_place(v,spot)) return 0;
    memcpy(e.to,v+0x20,sizeof e.to);
    *p=(LiftPair){0};
    memcpy(v+0x20,e.from,sizeof e.from);
    _Alignas(16) uint8_t args[0x30]={5};
    args[8]=(uint8_t)lt_direction(spot,pit);
    memcpy(args+0x10,&q->actor,8);
    memcpy(args+0x24,&pit,4);
    ((void (*)(void *,int,void *))LT_ENGINE(0x343660))(v,LT_REACTION,args);
    /* It sinks to 3.0 below the edge. A pit can lie deeper than that. */
    memcpy(&e.low,v+0x324,4);
    if (e.low>e.from[1]-1.5f) {
        e.low=e.from[1]-1.5f;
        memcpy(v+0x324,&e.low,4);
    }
    q->escape=e;
    mm_log("LiftThrow: the unit comes back out of the pit.\r\n");
    return 1;
}
/* What becomes of somebody whose HP or ground are gone (0 to 8, see 454b70). */
static void lt_perish(uint8_t *v,uint8_t *battle) {
    unsigned reason=rv_u32(v+0x2f0);
    if (reason && reason<=8) {
        int mode=((int (*)(void *,unsigned))LT_ENGINE(0x331a00))(v+VS_CHARACTER,reason==2);
        ((void (*)(void *,void *,unsigned,int,int,int,unsigned))LT_ENGINE(0x33e240))
            (v,battle,reason,mode,0,1,0);
    }
}
/* Whoever is pushed over the edge falls 3.0 below the tile (reaction 4) and is
 * lost down there, at the end of it (454bbb). A thrown one does the same from
 * where the arc meets the pit. The arc has done the way there and the start of
 * the fall: leave out the slide and the eight frames of standing in the air. */
static int lt_plunge(LiftOrder *q,uint8_t *v) {
    uint32_t pit=lt_pos(v),damage=rv_u16(v+0x148);
    if (v[0x6ec]&1) return 0;
    _Alignas(16) uint8_t args[0x30]={4};
    memcpy(args+4,&damage,4);
    args[8]=(uint8_t)lt_direction(lt_pos(q->actor),pit);
    memcpy(args+0x10,&q->actor,8);
    memcpy(args+0x24,&pit,4);
    ((void (*)(void *,int,void *))LT_ENGINE(0x343660))(v,LT_REACTION,args);
    if (v[0x310]!=1 || rv_u32(v+0x314)!=4) return 0;
    const float speed=-0.1f;
    const uint32_t frame=8;
    v[0x33c]=1;v[0x34c]=0;v[0x34d]=1;
    memcpy(v+0x338,&speed,4);memcpy(v+0x348,&frame,4);
    q->escape=(LiftEscape){.unit=v,.key=coop_key(v),.start=LT_NOW(),.spot=pit,.lost=1};
    mm_log("LiftThrow: the unit falls into the pit.\r\n");
    return 1;
}
/* 1 while somebody is on the way. The game's flight covers one tile after
 * the rise. Over a wider pit the rest of the way is made while rising. */
static int lt_escaping(LiftOrder *q) {
    LiftEscape *e=&q->escape;
    uint8_t *v=e->unit;
    if (!v) return 0;
    if (!rv_actual(lt.pool,v) || !v[0x10] || coop_key(v)!=e->key) {e->unit=NULL;return 0;}
    int busy=v[0x310]==1 && rv_u32(v+0x314)==(e->lost?4u:5u) && (v[0x6ec]&1) &&
        rv_ptr(v+0x308)==rv_ptr(mm_base+0xc9e0a0+8*LT_REACTION);
    if (busy && LT_NOW()-e->start<LT_ESCAPE_MS) {
        if (e->lost) return 1;
        float x=e->to[0]-e->from[0],z=e->to[2]-e->from[2],away=sqrtf(x*x+z*z),y;
        if ((v[0x33c]==4 || v[0x33c]==5) && away>LT_LAST_LEG) {
            memcpy(&y,v+0x24,4);
            float f=(y-e->low)/(e->to[1]-e->low);
            f=(f<0?0:f>1?1:f)*(away-LT_LAST_LEG)/away;
            x=e->from[0]+x*f;z=e->from[2]+z*f;
            memcpy(v+0x20,&x,4);memcpy(v+0x28,&z,4);
        }
        return 1;
    }
    if (busy) {
        v[0x6ec]&=(uint8_t)~1u;
        v[0x657]=255;
        ((void (*)(void *,int,void *))LT_ENGINE(0x343660))(v,0,NULL);
        if (e->lost) lt_perish(v,lt.battle);
    }
    if (e->lost) {
        /* The turn waits as long after the end of somebody as it always did. */
        e->unit=NULL;q->started=LT_NOW()-LT_CONTACT_MS;
        return 0;
    }
    ((void (*)(void *,uint32_t))rv_ptr(rv_ptr(v)))(v,e->spot);
    e->unit=NULL;
    return 0;
}
/* show: there is time for the way down into a pit, and back out of it. */
static void lt_land(LiftOrder *q,int show) {
    LiftPair *p=q->clip;
    if (!p) return;
    q->clip=NULL;
    if (!lt_matches(p)) {lt_drop(p);return;}
    uint8_t *v=p->rider;
    LiftLanding hit=q->landing;
    if (hit.kind==LT_RETURN) {
        if (show && lt_escape(q,p)) return;
        /* The turn is over. A short jump to an open neighbour. */
        float from[3];memcpy(from,v+0x20,sizeof from);
        if (lt_drop(p)) {
            LiftLeap *leap=lt.leap+v[VS_UNIT_SLOT];
            memcpy(leap->from,from,sizeof from);leap->x=leap->y=0;
        }
        return;
    }
    *p=(LiftPair){0};
    if (lt_lost && q->actor && (hit.kind==LT_PIT || (hit.kind==LT_FALL && hit.damage))) lt_lost(v,q->actor,hit.kind);
    if (hit.kind==LT_PIT) {
        ((void (*)(void *,unsigned,void *))LT_ENGINE(0x343350))(v,6,q->actor);
        if (show && lt_plunge(q,v)) return;
    } else if (hit.kind==LT_FALL && hit.damage) {
        _Alignas(16) uint8_t result[64]={0};
        void *impact=((void *(*)(void *,void *,int,void *))LT_ENGINE(0x341eb0))
            (v,result,(int)hit.damage,NULL);
        ((void (*)(void *,int))LT_ENGINE(0x33d770))(impact,1);
    } else return;
    lt_perish(v,q->battle);
}
