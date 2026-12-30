/* Lift and Throw, Steam 1.0.8. All mutable state is battle-local.
 * The selector borrows Reborn's Move cursor, never its path or Move record. */
#ifndef LT_ENGINE
#define LT_ENGINE(x) (mm_base+(x))
#endif
#ifndef LT_NOW
#define LT_NOW() GetTickCount64()
#endif
typedef struct {uint16_t ms; uint8_t a,b; int16_t x,y,dx,dy; uint8_t first;} LiftSample;
#include "lift_motion.inc"

enum { LT_NONE,LT_LIFT,LT_THROW,LT_MAX=64,LT_MOVE=1,LT_ACTION=2,LT_SKILL=4,
       LT_MOVE_LOCK=0x400,LT_REOPEN=0x800,LT_UNDOING=0x4000,
       LT_MENU_MOVE=2,LT_MENU_UNDO=3,LT_MENU_WAIT=4,LT_MENU_ACTION=23,
       LT_MENU_AI=14,LT_MENU_INFO=15,LT_MENU_SKILL=5,LT_MENU_PRIVATE=0x7e };
typedef struct {
    uint8_t *carrier,*rider,*abank,*bbank;
    uint64_t akey,bkey;
    uint32_t home,picked_at;
    unsigned prior_move,carrier_face,rider_face;
    unsigned facing;
    uint64_t walk,moving;
    float last[3];
} LiftPair;
typedef struct {
    uint8_t *unit;
    uint64_t key,start;
    float from[3];
    int x,y;
} LiftLeap;
typedef struct {
    uint8_t *battle,*pool,*board;
    unsigned stage;
    /* A committed walk outlives the carry pair when the throw lands. */
    uint8_t *walk_actor;
    uint64_t walk_key;
    unsigned committed;
    uint8_t *returning;
    LiftPair pair[LT_MAX];
    LiftLeap leap[LT_MAX];
} LiftField;
typedef struct {
    int16_t index,pad;
    uint32_t kind,damage,via,final_tile;
} LiftLanding;
/* Somebody on the way down into a pit, or back out of it (lift_rules.h). */
typedef struct {
    uint8_t *unit;
    uint64_t key,start;
    uint32_t spot;
    float from[3],to[3],low;
    int lost;
} LiftEscape;
typedef struct {
    uint8_t *battle,*actor;
    uint64_t key;
    unsigned what;
    int armed,selecting,captured,in_cursor,landed;
    uint32_t tile;
    uint64_t started;
    LiftPair *clip;
    LiftLanding landing;
    LiftEscape escape;
} LiftOrder;
static LiftField lt;
static LiftOrder order_lt;
static CoopTexture lt_tex[2],lt_put_down_tex;
static int lt_ready;
static int lift_enabled=1;
static unsigned lt_range(const uint8_t *actor) {
    (void)actor; /* The per-unit stat will replace this test value. */
    return 3;
}
static int lt_inside(uint32_t pos) {
    return !(pos&0xffe0ffe0u) && (pos&31)<lt.board[0x6000] && (pos>>16)<lt.board[0x6001];
}
static unsigned lt_distance(uint32_t a,uint32_t b) {
    int x=(int)(a&31)-(int)(b&31),y=(int)(a>>16)-(int)(b>>16);
    return (unsigned)((x<0?-x:x)+(y<0?-y:y));
}
static unsigned lt_direction(uint32_t a,uint32_t b) {
    int x=(int)(b&31)-(int)(a&31),y=(int)(b>>16)-(int)(a>>16);
    return (x<0?-x:x)>=(y<0?-y:y)?(x>0?0:2):(y>0?1:3);
}
static uint8_t *lt_cell(uint32_t pos) {return lt.board+24*ra_cell(pos);}
static uint32_t lt_pos(const uint8_t *u) {return rv_u32(u+0x14);}
static int lt_live(const uint8_t *u) {
    return rv_actual(lt.pool,u) && u[0x10] && rv_ptr(u+0x728)==lt.battle &&
        !u[VS_CHARACTER+10] && rv_u16(u+0x148) && lt_inside(lt_pos(u));
}
static int lt_human(const uint8_t *u) {
    unsigned k=u[VS_CHARACTER+0x49],t=rv_u16(u+VS_CHARACTER);
    /* Large ones neither lift nor are lifted. The game's class row says who
     * that is: 1 at +0x55 for whoever goes on two legs, 2 for a large beast,
     * 3 for the great Dorgalua. A list of classes missed those of the upgraded
     * dragons and golems. Their sheets are excluded independently. */
    const uint8_t *row=k?mm_race_row(0xd68338,k,0x56):NULL;
    return row && t && row[0x55]<2 &&
           !(t>=211&&t<=238) && !(t>=400&&t<=427);
}
/* Which set of figures a body has: its place in the game's table, -1 if it is
 * not in there. Everybody on two legs shares set 0, which has all that lifting
 * takes. Rodrick and Dorgalua have one of their own (23), in which nobody
 * struggles in the air. They could lift but not be lifted, so they do neither. */
enum {LT_SETS=0xd69dd0, LT_SET_COUNT=32};
static int lt_set(const uint8_t *u) {
    uintptr_t at=(uintptr_t)rv_ptr(u+0x40)-(uintptr_t)(mm_base+LT_SETS);
    return at<8*LT_SET_COUNT && !(at&7)?(int)(at/8):-1;
}
static int lt_fit(const uint8_t *u) {return lt_human(u) && lt_set(u)<1;}
static int lt_poses(const uint8_t *u,unsigned count) {
    uint8_t *asset=rv_ptr(u+0x40);
    if (!asset || !mm_readable(asset,8)) return 0;
    uint8_t *bank=rv_ptr(asset);
    if (!bank || !mm_readable(bank,12) || memcmp(bank,"SAS3",4) || !bank[4]) return 0;
    unsigned off=rv_u32(bank+8);
    if (off>0x100000 || !mm_readable(bank+off,4+count*4) || rv_u32(bank+off)<count) return 0;
    for (unsigned i=0;i<count;i++) {
        unsigned frame=rv_u32(bank+off+4+i*4);
        if (frame>0x100000 || !mm_readable(bank+frame,6) || bank[frame]>1 || !bank[frame+1] ||
            !mm_readable(bank+frame,6+12*bank[frame+1])) return 0;
    }
    return 1;
}
static int lt_bank(const uint8_t *u) {return lt_poses(u,21);}
static LiftPair *lt_link(const uint8_t *u) {
    if (!u) return NULL;
    for (unsigned i=0;i<LT_MAX;i++) {
        LiftPair *p=lt.pair+i;
        if (p->carrier==u || p->rider==u) return p;
    }
    return NULL;
}
static int lt_matches(LiftPair *p) {
    return p && lt_live(p->carrier) && lt_live(p->rider) &&
        coop_key(p->carrier)==p->akey && coop_key(p->rider)==p->bkey && lt_pos(p->rider)==p->home;
}
static int lt_field(uint8_t *b) {
    if (!lt_ready || !b || b!=rv_ptr(mm_base+0xd6ad30) || !mm_readable(b,0x3908) || b[0x2e4e]) return 0;
    uint8_t *board=rv_ptr(b+0x1b70),*pool=rv_units(b);
    if (!board || !pool || !mm_readable(board,0x6002) || !board[0x6000] ||
        !board[0x6001] || board[0x6000]>32 || board[0x6001]>32 ||
        battle_capacity_unit_count()>LT_MAX) return 0;
    unsigned stage=rv_u16(mm_base+0xd525e8);
    if (lt.battle!=b || lt.pool!=pool || lt.board!=board || lt.stage!=stage) {
        lt=(LiftField){.battle=b,.board=board,.pool=pool,.stage=stage};
        order_lt=(LiftOrder){0};
    }
    return 1;
}
static void lt_set_facing(uint8_t *u,unsigned dir) {
    ((void (*)(void *,unsigned))rv_ptr(rv_ptr(u)+8))(u,dir&3);
}
enum {LT_SAFE=2, LT_FALL=3, LT_PIT=4, LT_RETURN=5};
/* Told when somebody was thrown into a pit, or fell and was hurt; empty unless another mod asks. */
static void (*lt_lost)(const uint8_t *rider,const uint8_t *actor,unsigned kind);
static int lt_terrain(uint32_t pos);
static int lt_ground(uint8_t *rider,uint32_t pos) {
    if (!lt_inside(pos)) return 0;
    uint8_t *cell=lt_cell(pos);
    if (rv_ptr(cell) || rv_ptr(cell+8) || cell[0x11]>=54) return 0;
    /* Same stop-cost lookup used by the movement planner at 3bd755.
     * Do not require a walkable route between the two endpoints. */
    return ((int8_t (*)(void *,unsigned,uint8_t))LT_ENGINE(0x341350))(rider,cell[0x11],0)>=0;
}
static void lt_clear(uint8_t *u) {
    uint32_t pos=lt_pos(u);
    if (!lt_inside(pos)) return;
    uint8_t *c=lt_cell(pos);
    if (rv_ptr(c)==u && (!rv_ptr(c+8)||rv_ptr(c+8)==u))
        ((void (*)(void *,uint32_t))LT_ENGINE(0x3bd8e0))(lt.board,pos);
}
static int lt_place(uint8_t *u,uint32_t pos) {
    if (!lt_ground(u,pos)) return 0;
    /* Use the actor's own position setter, as in 36bace / 35ed2d.
     * Its visual pivot and elevation must move along with the grid slot. */
    ((void (*)(void *,uint32_t))rv_ptr(rv_ptr(u)))(u,pos);
    if (lt_pos(u)!=pos) return 0;
    ((void (*)(void *,uint32_t,void *))LT_ENGINE(0x3bf520))(lt.board,pos,u);
    return 1;
}
/* Separate presentation RNG. Never advance Reborn's combat RNG for a landing. */
static unsigned lt_random(unsigned n) {
    static uint32_t seed;
    if (!seed) seed=(uint32_t)LT_NOW()|1u;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    return (unsigned)(((uint64_t)seed*n)>>32);
}
static int lt_drop(LiftPair *p) {
    uint8_t *u=p->rider;
    if (lt_live(u) && coop_key(u)==p->bkey && lt_pos(u)==p->home) {
        /* A board rebuild during the KO may have re-registered the
         * passenger. Release only its own cell before searching. */
        lt_clear(u);
        uint32_t center=p->home,spot=~0u;
        if (rv_actual(lt.pool,p->carrier) && lt_inside(lt_pos(p->carrier)) &&
            coop_key(p->carrier)==p->akey) center=lt_pos(p->carrier);
        unsigned best=65,ties=0;
        for (unsigned i=0;i<1024;i++) {
            uint32_t pos=ra_xy(i);
            unsigned d=lt_distance(center,pos);
            if (!d || d>best || !lt_ground(u,pos) || lt_terrain(pos)!=LT_SAFE) continue;
            if (d<best) {best=d;ties=0;}
            if (!lt_random(++ties)) spot=pos;
        }
        if (spot==~0u && lt_ground(u,center) && lt_terrain(center)==LT_SAFE) spot=center;
        if (spot==~0u || !lt_place(u,spot)) return 0;
        if (rv_actual(lt.pool,p->carrier) && coop_key(p->carrier)==p->akey) {
            LiftLeap *j=lt.leap+u[VS_UNIT_SLOT];
            *j=(LiftLeap){.unit=u,.key=p->bkey,.start=LT_NOW(),.x=0,.y=-54};
            memcpy(j->from,p->carrier+0x20,12);
            lt_set_facing(u,lt_direction(center,spot));
            mm_log("Carry: passenger jumped to nearest open tile.\r\n");
        }
    }
    *p=(LiftPair){0};
    return 1;
}
static void lt_reconcile(void) {
    for (unsigned i=0;i<LT_MAX;i++) {
        LiftPair *p=lt.pair+i;
        if (!p->carrier || p==order_lt.clip) continue;
        if (!lt_matches(p)) lt_drop(p);
        else lt_clear(p->rider);
    }
}
#include "lift_rules.h"
static int lt_can_throw(uint8_t *u,LiftPair *p) {
    return p && p->carrier==u && lt_matches(p) && lt_may_act(u);
}
static int lt_check(uint8_t *u,unsigned what,uint32_t pos,LiftTrace *path,LiftLanding *hit) {
    if (!lift_enabled || !lt_live(u) || !lt_inside(pos) || (lt.battle[0x1d20]&LT_ACTION)) return 0;
    unsigned d=lt_distance(lt_pos(u),pos);
    LiftPair *p=lt_link(u);
    if (what==LT_THROW) return d && lt_can_throw(u,p) && lt_bank(p->rider) &&
        lt_destination(p,pos,path) && lt_forecast(p,pos,hit);
    if (what!=LT_LIFT || p || d!=1 || !lt_fit(u) || !lt_may_act(u) || !lt_level(lt_pos(u),pos)) return 0;
    uint8_t *other=rv_ptr(lt_cell(pos));
    return lt_live(other) && lt_pos(other)==pos && !lt_link(other) &&
        other==rv_ptr(lt_cell(pos)+8) && lt_fit(other) && lt_bank(other) && !lt_anchored(other);
}
static int lt_target(uint8_t *u,unsigned what,uint32_t pos) {
    LiftTrace path={0};
    LiftLanding hit;
    return lt_check(u,what,pos,&path,&hit);
}
static unsigned lt_choices(uint8_t *u,unsigned what,uint8_t *mask) {
    unsigned count=0;
    if (mask) memset(mask,0,128);
    if (!lift_enabled || !lt_live(u) || (lt.battle[0x1d20]&LT_ACTION)) return 0;
    LiftPair *p=lt_link(u);
    if (what==LT_THROW && !lt_can_throw(u,p)) return 0;
    if (what==LT_LIFT && (p || !lt_may_act(u))) return 0;
    /* The gold area describes normal range, even on blocked squares. */
    int x=lt_pos(u)&31,y=lt_pos(u)>>16;
    int max=what==LT_LIFT?1:(int)lt_range(u);
    for (int d=1;d<=max;d++) {
        int low=d>y?0:y-d, high=y+d;
        if (high>=lt.board[0x6001]) high=lt.board[0x6001]-1;
        for (int j=low;j<=high;j++) {
            int dx=d-(j>y?j-y:y-j);
            for (int side=0;side<=(dx>0);side++) {
                int i=side?x+dx:x-dx;
                if ((unsigned)i>=lt.board[0x6000]) continue;
                if (what==LT_LIFT && !lt_level(lt_pos(u),(uint32_t)i|(uint32_t)j<<16)) continue;
                if (!mask) return 1;
                mask[4*j+i/8]|=1u<<(i%8);
                ++count;
            }
        }
    }
    return count;
}
static int lt_locked(uint8_t *b,uint8_t *u) {
    return lt.committed && b && b==lt.battle && b==rv_ptr(mm_base+0xd6ad30) &&
        u==lt.walk_actor && rv_ptr(b+0x48)==u && !b[0x2e4e] &&
        lt_live(u) && coop_key(u)==lt.walk_key;
}
static void lt_finish_move(uint8_t *b,uint8_t *u,unsigned what) {
    uint32_t flags=rv_u32(b+0x1d20);
    if (flags&LT_MOVE || lt_locked(b,u)) {
        /* Mirror 3613d8..36142b. A completed action discards the saved
         * pre-walk position, facing, pickup and trap rollback data.
         * Keep the actual walk in the turn record at 2e10. */
        uint8_t *undo=b+0x1a68;
        memset(undo,0,0x15);
        memset(undo+0x0c,0xff,4);
        uint32_t no_pickup=0x10;
        memcpy(undo+0x18,&no_pickup,4);
        memset(undo+0x1c,0xff,4);
        undo[0x20]=undo[0x22]=0;
        ((void (*)(void *))LT_ENGINE(0x4713e0))(undo+0x2c);
        ((void (*)(void *))LT_ENGINE(0x331200))(undo+0x34);
        lt.walk_actor=u;lt.walk_key=coop_key(u);lt.committed=what;
        flags=(flags&~LT_UNDOING)|LT_MOVE|LT_MOVE_LOCK;
    }
    /* Picking up spends no action. A throw before moving leaves the
     * one normal Move (and that subsequent Move's own undo) available. */
    if (what==LT_THROW) flags|=LT_ACTION|LT_SKILL|LT_REOPEN;
    memcpy(b+0x1d20,&flags,4);
}
/* Undo can also come from backing out of the automatic facing prompt.
 * That path does not check the menu lock and unconditionally refunds
 * Move, even when the saved starting tile was already discarded. */
static void lt_undo(uint8_t *b) {
    if (b && b==lt.battle && lt_locked(b,rv_ptr(b+0x48))) {
        uint32_t flags=(rv_u32(b+0x1d20)&~LT_UNDOING)|LT_MOVE|LT_MOVE_LOCK;
        if (lt.committed==LT_THROW) flags|=LT_ACTION|LT_SKILL;
        memcpy(b+0x1d20,&flags,4);
        mm_log("LiftThrow: kept committed movement on Back.\r\n");
        return;
    }
    ((void (*)(void *))LT_ENGINE(0x35ece0))(b);
}
static int lt_start(LiftOrder *q) {
    uint8_t *u=q->actor;
    LiftTrace path={0};
    if (!lt_bank(u) || !lt_check(u,q->what,q->tile,&path,&q->landing)) return 0;
    unsigned facing=lt_direction(lt_pos(u),q->tile);
    LiftPair *p=lt.pair+u[VS_UNIT_SLOT];
    if (q->what==LT_LIFT) {
        uint8_t *v=rv_ptr(lt_cell(q->tile));
        *p=(LiftPair){.carrier=u,.rider=v,.akey=coop_key(u),.bkey=coop_key(v),.home=q->tile,
            .picked_at=lt_pos(u),.prior_move=q->battle[0x1d20]&LT_MOVE,
            .carrier_face=u[0x30]&3,.rider_face=v[0x30]&3,
            .abank=rv_ptr(rv_ptr(u+0x40)),.bbank=rv_ptr(rv_ptr(v+0x40))};
        lt_clear(v);
        lt_set_facing(v,facing^2u);
    } else {
        if (p->carrier!=u) return 0;
        if (q->landing.kind>=LT_PIT) {
            /* Move the visual pivot but never register an occupant in the void. */
            ((void (*)(void *,uint32_t))rv_ptr(rv_ptr(p->rider)))(p->rider,q->tile);
            if (lt_pos(p->rider)!=q->tile) return 0;
        } else if (!lt_place(p->rider,q->tile)) return 0;
        p->home=q->tile;
        lt_set_facing(p->rider,facing^2u);
    }
    /* Nothing is committed while aiming or when validation fails. */
    if (q->what==LT_THROW) lt_finish_move(q->battle,u,q->what);
    p->facing=facing;
    memcpy(p->last,u+0x20,sizeof p->last);
    lt_set_facing(u,facing);
    q->clip=p;q->started=LT_NOW();
    char msg[120];
    snprintf(msg,sizeof msg,"LiftThrow: %s slot %u at (%u,%u) with %u at (%u,%u), turn flags %x.\r\n",
        q->what==LT_LIFT?"Lift":"Throw",u[VS_UNIT_SLOT],lt_pos(u)&31,lt_pos(u)>>16,p->rider[VS_UNIT_SLOT],q->tile&31,q->tile>>16,rv_u32(lt.battle+0x1d20));
    mm_log(msg);
    return 1;
}


/* Only follow the live pair. Forecast copies can have the same slot and
 * character ID, but are distinct actors with their own clocks. */
static LiftPair *lt_rider_link(uint8_t *u) {
    if (!lt.battle || !u || rv_ptr(u+0x728)!=lt.battle ||
        rv_ptr(mm_base+0xd6ad30)!=lt.battle || rv_ptr(lt.battle+0x1b48)!=lt.pool) return NULL;
    LiftPair *p=lt_link(u);
    return p && p->rider==u ? p : NULL;
}
/* 376850 takes min(actor WT, next status expiry). A passenger at zero
 * used to stop the whole clock because 36ba2d could never select them.
 * Exclude only their WT deadline. Keep the actor in the list so Reborn
 * still advances both their wait time and their status effects. */
static uint8_t lt_clock(uint8_t *u) {
    LiftPair *p=lt_rider_link(u);
    if (p && lt_matches(p)) return 0;
    return ((uint8_t (*)(void *))LT_ENGINE(0x33e020))(u);
}
/* 34462e subtracts the full time step from a 16-bit WT. The next actor
 * can now be farther away than the rider's remaining time. At the first
 * status query after the tick, saturate only that rider's WT at zero.
 * A carrier can fall during the same tick, so check the rider's own key.
 * Do not change the status result, the elapsed time or another unit's WT. */
static uint8_t lt_after_tick(uint8_t *u,unsigned status) {
    if (rv_u16(u+0x144)>INT16_MAX) {
        LiftPair *p=lt_rider_link(u);
        if (p && coop_key(u)==p->bkey) memset(u+0x144,0,2);
    }
    return ((uint8_t (*)(void *,unsigned))LT_ENGINE(0x342b60))(u,status);
}
static uint8_t lt_turn(uint8_t *u) {
    LiftPair *p=lt_rider_link(u);
    if (p) {
        if (lt_matches(p)) return 0;
        lt_drop(p);
    }
    return ((uint8_t (*)(void *))LT_ENGINE(0x33dd70))(u);
}
static uint8_t lt_occupied(uint8_t *u) {
    LiftPair *p=lt_link(u);
    if (p && p->rider==u && (p!=order_lt.clip || order_lt.what==LT_LIFT) && lt_matches(p)) return 0;
    return ((uint8_t (*)(void *))LT_ENGINE(0x342860))(u);
}
static void lt_new_turn(uint8_t *b,uint8_t *u) {
    ((void (*)(void *,void *))LT_ENGINE(0x36c050))(b,u);
    if (!lt_field(b)) return;
    if (order_lt.clip && order_lt.what==LT_THROW) lt_land(&order_lt,0);
    order_lt.escape.start=0;
    lt_escaping(&order_lt);
    order_lt=(LiftOrder){0};
    lt.returning=NULL;
    lt_release_turn();
    lt.walk_actor=NULL;lt.walk_key=0;lt.committed=0;
    lt_reconcile();
    /* Don't let automatic orders attack while carrying. Set the rider
     * down on a free tile if control has actually passed to the AI. */
    LiftPair *p=lt_link(u);
    if (p && p->carrier==u && b[0x60] && !b[0x62]) lt_drop(p);
}
static void lt_reset(void *obj) {
    if (!lt.battle || obj==lt.battle+0x2e10) {
        lt=(LiftField){0};
        order_lt=(LiftOrder){0};
    }
    ((void (*)(void *))LT_ENGINE(0x3c1f10))(obj);
}

/* The command array is borrowed only during 4d8410. It makes its own copy.
 * Keep the original row order and use private ID 126 only in the UI.
 * No attack, effect or inventory record is replaced. */
static int lt_blocked(unsigned id) {
    return id==LT_MENU_ACTION || id==LT_MENU_SKILL || id==LT_MENU_AI;
}
static unsigned lt_button(const uint8_t *item) {
    if (!item || rv_u16(item+0x6c)!=LT_MENU_PRIVATE) return 0;
    for (unsigned i=0;i<2;i++)
        if (rv_ptr(item+0x40)==lt_tex[i].ref) return i+1;
    return 0;
}
static void lt_button_row(uint8_t *item,unsigned what,int available,CoopTexture *texture) {
    static const char *const names[]={"Lift","Throw"};
    const char *hint=what==LT_LIFT?
        (available?"Lift an adjacent ally or enemy without using your action.":"No adjacent tile is within 1 height."):
        (available?"Throw the unit along a clear blue arc. Uses your action.":"No landing tile in range. Undo the lift to put the unit down.");
    uint8_t *ref=texture->ref;
    memset(item,0,128);
    memcpy(item+0x40,&ref,8);memcpy(item+0x48,&names[what-1],8);
    memset(item+0x50,0xff,6);memcpy(item+0x58,&hint,8);memcpy(item+0x60,&hint,8);
    item[0x6c]=LT_MENU_PRIVATE;item[0x6e]=available!=0;item[0x7c]=1;
    memset(item+0x70,0xff,2);memset(item+0x74,0xff,4);
}
static void lt_undo_row(uint8_t *item) {
    const char *name="Put Down",*hint="Put the unit back on its original tile. Keeps your action.";
    CoopTexture *icon=coop_load_image(&lt_put_down_tex,lt_put_down_icon);
    lt_button_row(item,LT_LIFT,1,icon?icon:lt_tex);
    item[0x6c]=LT_MENU_UNDO;
    memcpy(item+0x48,&name,8);memcpy(item+0x58,&hint,8);memcpy(item+0x60,&hint,8);
}
/* Route shortcut commands as well as mouse clicks. Only the active carrier's
 * root command row is ours. A real walk after pickup uses native Undo first. */
static void lt_poll_carry(uint8_t *cmd) {
    uint8_t *b=lt.battle;
    if (!lift_enabled || !b || b!=rv_ptr(mm_base+0xd6ad30) || b[0x2e4e] ||
        order_lt.selecting || (b[0x1d20]&0x80)) return;
    uint8_t *u=rv_ptr(b+0x48);
    LiftPair *p=lt_link(u);
    if (!p || p->carrier!=u || !lt_matches(p)) return;
    unsigned id=rv_u16(cmd);
    if (id==1 || id==49 || id==LT_MENU_UNDO) {
        if (lt_after_walk(p)) {memset(cmd,0,4);cmd[0]=LT_MENU_UNDO;return;}
        lt_put_down(p);
    } else if (id==LT_MENU_WAIT) {
        if (lt_choices(u,LT_THROW,NULL)) {
            order_lt=(LiftOrder){.battle=b,.actor=u,.key=coop_key(u),.what=LT_THROW,.armed=1};
            memset(cmd,0,4);cmd[0]=LT_MENU_MOVE;return;
        }
    } else if (!lt_blocked(id) && !(id>=6 && id<=9) && id!=12 &&
               !(id>=19 && id<=22) && id!=26 && id!=27 &&
               !(id==LT_MENU_MOVE && (b[0x1d20]&LT_MOVE) && !order_lt.armed)) return;
    order_lt=(LiftOrder){0};
    lt.returning=u;memcpy(b+0x58,&u,8);
    memset(cmd,0,4);cmd[0]=48;
}
typedef uintptr_t (*LiftMenu)(uint8_t *,CpAiVector *);
static uint8_t lt_poll(uint8_t *cmd) {
#ifndef LT_TEST
    uint8_t result=coop_hud_live ? coop_poll_command(cmd) :
#else
    uint8_t result=
#endif
        ((uint8_t (*)(uint8_t *))LT_ENGINE(0x45f3b0))(cmd);
    if (!result || !lt.battle || cmd!=lt.battle+0x30) return result;
    lt_poll_carry(cmd);
    return result;
}
/* A cancelled lift returns to the active commands, preserving the move. */
static void lt_return_active(uint8_t *b,void *result) {
    uint8_t *carrier=(b==lt.battle && lt.returning==rv_ptr(b+0x48))?lt.returning:NULL;
    lt.returning=NULL;
    if (!carrier || rv_u16(b+0x30)!=48) {
        ((void (*)(void *,void *))LT_ENGINE(0x36ae10))(b,result);
        return;
    }
    ((void (*)(void *))LT_ENGINE(0x36cf10))(b);
    uint32_t mode=1,flags=rv_u32(b+0x1d20)&~(0x80u|0x200u);
    memcpy(b+0x1a50,&mode,4);
    memcpy(b+0x1d20,&flags,4);
    ((void (*)(void *,void *,void *,uint16_t,uint8_t,uint64_t))LT_ENGINE(0x36c7b0))
        (b+0x48,carrier,b+0x1d20,0,0,UINT64_C(0xbf800000bf800000));
}
static uintptr_t lt_menu(uint8_t *m,CpAiVector *src) {
    LiftMenu build=(LiftMenu)LT_ENGINE(0x4d8410);
    uint8_t *b=rv_ptr(mm_base+0xd6ad30);
    if (rv_ptr(m)!=mm_base+0x698cd8 || m[0x4c9] || !lt_field(b))
        return build(m,src);
    uint8_t *u=rv_ptr(m+0x4c0);
    if (!lt_live(u)) return build(m,src);
    if (rv_ptr(b+0x48)!=u) return build(m,src);
    lt_reconcile();
    LiftPair *p=lt_link(u);
    if (!lift_enabled || (!p && (!lt_fit(u)||!lt_bank(u))) || (p&&p->carrier!=u) || (b[0x1d20]&LT_ACTION))
        return build(m,src);
    if (cp_ai_count(src->first,src->end,24,2)!=1) return build(m,src);
    CpAiVector *row=src->first;
    uint8_t *items=row->first;
    unsigned n=cp_ai_count(items,row->end,128,8),at=n;
    for (unsigned i=0;i<n;i++) if (rv_u16(items+i*128+0x6c)==LT_MENU_WAIT) at=i;
    if (at==n) return build(m,src);
    if (!p) {
        if (!lt_may_act(u)) return build(m,src);
        for (unsigned i=0;i<n;i++)
            if (rv_u16(items+i*128+0x6c)==LT_MENU_ACTION && !items[i*128+0x6e]) return build(m,src);
    }
    unsigned what=p?LT_THROW:LT_LIFT;
    CoopTexture *texture=coop_load_image(lt_tex+what-1,p?lt_throw_icon:lt_lift_icon);
    if (!texture && !p) return build(m,src);
    if (!p && !coop_load_image(lt_tex+1,lt_throw_icon)) return build(m,src);
    _Alignas(16) uint8_t out[10*128];
    unsigned k=0,available=lt_choices(u,what,NULL);
    int locked=lt_locked(b,u);
    for (unsigned i=0;i<n;i++) {
        unsigned id=rv_u16(items+128*i+0x6c);
        if (p && id!=LT_MENU_MOVE && id!=LT_MENU_UNDO && id!=LT_MENU_INFO && id!=LT_MENU_WAIT) continue;
        if (p && id==LT_MENU_UNDO && !lt_after_walk(p)) continue;
        if (i==at) {
            if (p && !lt_after_walk(p)) lt_undo_row(out+128*k++);
            if (texture) lt_button_row(out+128*k++,what,available,texture);
            if (p) continue;
        }
        memcpy(out+128*k,items+128*i,128);
        if ((locked && (id==LT_MENU_MOVE || id==LT_MENU_UNDO)) ||
            (p && id==LT_MENU_MOVE && (b[0x1d20]&LT_MOVE))) out[k*128+0x6e]=0;
        ++k;
    }
    if (p) {
        /* Private selection borrows Move. Never let the previous index replay
         * on the shorter row (or auto-confirm Throw on cancel). */
        m[0x30c]=m[0x4cf]=m[0x2f5]=0;
        unsigned focus=rv_u32(m+0x300);
        if (focus>=k || !out[focus*128+0x6e]) {
            for (focus=0;focus<k && !out[focus*128+0x6e];focus++) {}
            if (focus<k) {memset(m+0x2fc,0,4);memcpy(m+0x300,&focus,4);}
        }
    }
    static int reported;
    if (!reported) {mm_log("LiftThrow: added a command to the acting unit's menu.\r\n");reported=1;}
    CpAiVector choices=cp_ai_view(out,k*128),panel=cp_ai_view(&choices,sizeof choices);
    return build(m,&panel);
}
static uint8_t lt_confirm(uint8_t *m,uint8_t *item,unsigned group) {
    CpAiSelect native=(CpAiSelect)LT_ENGINE(0x4d9f70);
    unsigned what=lt_button(item);
    uint8_t *u=rv_ptr(m+0x4c0);
    if (!what) {
        unsigned id=item?rv_u16(item+0x6c):0;
        if ((id==LT_MENU_MOVE || id==LT_MENU_UNDO) && lt_locked(lt.battle,u)) return 0;
        LiftPair *p=lt_link(u);
        if (p && p->carrier==u && item &&
            (lt_blocked(id) || id==LT_MENU_WAIT || (id==LT_MENU_MOVE && (lt.battle[0x1d20]&LT_MOVE))) &&
            rv_ptr(mm_base+0xd6ad30)==lt.battle && lt_matches(p)) return 0;
        return native(m,item,group);
    }
    if (!item[0x6e] || !lt_field(rv_ptr(mm_base+0xd6ad30)) || rv_ptr(lt.battle+0x48)!=u ||
        !lt_live(u) || !lt_choices(u,what,NULL)) return 0;
    order_lt=(LiftOrder){.battle=lt.battle,.actor=u,.key=coop_key(u),.what=what,.armed=1};
    _Alignas(16) uint8_t move[128];
    memcpy(move,item,sizeof move);move[0x6c]=LT_MENU_MOVE;
    uint8_t result=native(m,move,group);
    if (!result) order_lt=(LiftOrder){0};
    return result;
}
static int lt_bound(uint8_t *b) {
    return order_lt.what && order_lt.battle==b && lt.battle==b && b==rv_ptr(mm_base+0xd6ad30) &&
        rv_ptr(b+0x48)==order_lt.actor && lt_live(order_lt.actor) && coop_key(order_lt.actor)==order_lt.key;
}
static void lt_highlight(uint8_t *b,uint8_t *u) {
    ((void (*)(void *,void *))LT_ENGINE(0x368280))(b,u);
    if (!order_lt.armed || !lt_bound(b) || order_lt.actor!=u) return;
    order_lt.armed=0;
    order_lt.selecting=1;
    /* Native 32x32 selection bits and the corresponding field overlay. */
    unsigned n=lt_choices(u,order_lt.what,b+0x3708);
    ((void (*)(void *,void *))LT_ENGINE(0x3672e0))(b+0x1d40,b+0x3708);
    char line[96];snprintf(line,sizeof line,"LiftThrow: %s cursor, %u range tiles.\r\n",
        order_lt.what==LT_LIFT?"Lift":"Throw",n);mm_log(line);
}
static int lt_aiming_at(LiftPair *p,uint32_t *pos) {
    if (!p || !order_lt.selecting || order_lt.what!=LT_THROW ||
        order_lt.landed || order_lt.clip || order_lt.actor!=p->carrier ||
        !lt_bound(lt.battle) || !lt_matches(p)) return 0;
    *pos=rv_u32(lt.battle+0x1cc0);
    return lt_inside(*pos) && *pos!=lt_pos(p->carrier);
}
static int lt_selecting(uint8_t *b) {
    return order_lt.selecting && !order_lt.clip && !order_lt.landed && lt_bound(b);
}
/* Both the cursor tint and the actual confirmation consult the aimed
 * square independently of the range stencil. Never enlarge the stencil. */
static uint8_t lt_can_select(uint8_t *bits,uint32_t pos) {
    uint8_t *b=order_lt.battle;
    if (b && bits==b+0x3708 && lt_selecting(b))
        return (uint8_t)lt_target(order_lt.actor,order_lt.what,pos);
    return ((uint8_t (*)(void *,uint32_t))LT_ENGINE(0x39eb60))(bits,pos);
}
static void lt_reject(uint8_t *b,unsigned style,const char *text,int delay,uint8_t visible) {
    if (lt_selecting(b)) {
        uint32_t pos=rv_u32(b+0x1cc0);
        if (order_lt.what==LT_THROW) text="The unit cannot land on this tile.";
        else if (!lt_inside(pos) || lt_distance(lt_pos(order_lt.actor),pos)!=1)
            text="Select an adjacent unit.";
        else if (!lt_level(lt_pos(order_lt.actor),pos)) text="Too high or too low to reach.";
        else if (!rv_ptr(lt_cell(pos)) && !rv_ptr(lt_cell(pos)+8)) text="There is no unit here.";
        else text="This unit cannot be lifted";
    }
    ((void (*)(void *,unsigned,const char *,int,uint8_t))LT_ENGINE(0x2ea9e0))(b,style,text,delay,visible);
}
typedef struct { uint8_t *battle; uint32_t reserved,count,tiles[1024]; } LiftArea;
static void lt_draw_area(uint8_t *list,void *scene,uint8_t *actor) {
    uint8_t *b=order_lt.battle;
    if (b && list==b+0x1d40 && lt_selecting(b)) {
        unsigned count=rv_u32(list+0x1000);
        if (count && count<=1024) {
            LiftArea area;
            area.battle=b;area.reserved=0;area.count=count;
            memcpy(area.tiles,list,4*count);
            ((void (*)(void *,void *))LT_ENGINE(0x3cff50))(&area,scene);
        }
        return;
    }
    ((void (*)(void *,void *,void *))LT_ENGINE(0x35fef0))(list,scene,actor);
}
static void lt_draw_trace(uint8_t *original,void *scene,void *tint) {
    typedef void (*Draw)(void *,void *,void *);
    Draw draw=(Draw)LT_ENGINE(0x3a3d40);
    if (!order_lt.selecting || order_lt.what!=LT_THROW || !lt_selecting(order_lt.battle)) {
        draw(original,scene,tint);return;
    }
    uint32_t pos;
    if (!lt_aiming_at(lt_link(order_lt.actor),&pos)) return;
    LiftTrace path={0};
    LiftLanding hit;
    int ok=lt_check(order_lt.actor,LT_THROW,pos,&path,&hit);
    /* Empty ground is normally a red miss for a weapon. For Throw, blue
     * means an exact landing. Keep the native endpoint marker on misses. */
    path.bytes[0xc0]=(path.bytes[0xc0]&0x7f)|(ok?0x80:0);
    path.bytes[0xc1]&=~4u;
    draw(path.bytes,scene,tint);
}
static const char *lt_throw_hint(void) {
    static char feedback[96];
    LiftPair *p=lt_link(order_lt.actor);
    uint32_t pos;
    LiftLanding hit;
    LiftTrace path={0};
    if (!lt_aiming_at(p,&pos) || !lt_check(p->carrier,LT_THROW,pos,&path,&hit))
        return "Throw";
    if (hit.kind==LT_PIT) return "Throw into the pit. This unit will fall into the chasm!";
    if (hit.kind==LT_RETURN) return "This unit can escape the pit and return to open ground.";
    if (hit.kind==LT_FALL && hit.damage) {
        snprintf(feedback,sizeof feedback,"Throw here. The fall will cost %u HP.%s",hit.damage,
            hit.damage>=rv_u16(p->rider+0x148)?" Lethal drop!":"");
        return feedback;
    }
    return "Throw here. The unit will land safely.";
}
static uintptr_t lt_prompt(void *text,const char *format,unsigned arg,unsigned visible) {
    if (order_lt.selecting) {
        text=(void *)(order_lt.what==LT_LIFT?"Lift":lt_throw_hint());
    }
    return ((uintptr_t (*)(void *,const char *,unsigned,unsigned))LT_ENGINE(0x46d7e0))(text,format,arg,visible);
}
/* The native cursor already handles confirm/cancel, input edges, cursor
 * movement, camera rotation and invalid tiles. Divert only its success
 * path before the pathfinder can write an undo record or charge Move. */
typedef void (*LiftPath)(void *,void *,void *,void *,void *,void *,uint32_t,void *,void *,void *);
static void lt_path(void *b,void *board,void *grid,void *cost,void *u,void *path,
                    uint32_t pos,void *step,void *to,void *ctx) {
    if (order_lt.in_cursor && order_lt.selecting && b==order_lt.battle && u==order_lt.actor) {
        order_lt.captured=1;order_lt.tile=pos;return;
    }
    ((LiftPath)LT_ENGINE(0x3614b0))(b,board,grid,cost,u,path,pos,step,to,ctx);
}
static int lt_selector(uint8_t *b,void *path,void *to) {
    typedef int (*Select)(uint8_t *,void *,void *);
    Select native=(Select)LT_ENGINE(0x3697d0);
    LiftOrder *q=&order_lt;
    if (!q->selecting) return native(b,path,to);
    if (!lt_bound(b)) { *q=(LiftOrder){0};return 5; }
    if (!q->clip && !q->landed) {
        q->captured=0;
        q->in_cursor=1;
        int code=native(b,path,to);
        q->in_cursor=0;
        if (code==5) {*q=(LiftOrder){0};return code;}
        if (code!=7) return code;
        if (q->captured && lt_start(q)) {
            memset(b+0x3708,0,128);
            ((void (*)(void *,void *))LT_ENGINE(0x3672e0))(b+0x1d40,b+0x3708);
            return 29;
        }
        mm_log("LiftThrow: target changed, command cancelled.\r\n");
    } else {
        uint64_t elapsed=LT_NOW()-q->started;
        /* A fall resolves on contact, even when frames skip over landing.
         * Never draw a standing unit in a pit during the recovery beat. */
        if (q->what==LT_THROW && !q->landed && elapsed>=LT_CONTACT_MS && q->landing.kind!=LT_SAFE) {
            q->landed=1;
            lt_land(q,1);
        }
        int returning=lt_escaping(q);
        elapsed=LT_NOW()-q->started;
        if (returning || elapsed<(q->what==LT_LIFT?1570u:1960u)) return 29;
        if (q->what==LT_THROW && !q->landed) lt_land(q,1);
    }
    uint8_t *actor=q->actor;
    *q=(LiftOrder){0};
    uint32_t pos=lt_pos(actor);
    memcpy(b+0x1cc0,&pos,4);memcpy(b+0x1ccc,&pos,4);
    memset(b+0x1d10,0,8);
    b[0x1a33]=1;
    ((void (*)(void *))LT_ENGINE(0x35ebc0))(b);
    ((void (*)(void *,void *))LT_ENGINE(0x368280))(b,actor);
    return 5; /* Return from selection without enqueuing a normal Move. */
}

/* Render a pair through the original actor draw, retaining its own palette,
 * outlines, lighting, zoom and projection. Only presentation fields change
 * during each synchronous submission. The reference path is never a move. */
typedef void (*LiftDraw)(uint8_t *,void *,const float *);
static const LiftSample *lt_sample(unsigned ms,int back) {
    const LiftSample *s=back?lt_back:lt_front;
    unsigned n=back?sizeof lt_back/sizeof *s:sizeof lt_front/sizeof *s;
    while (n>1 && s[1].ms<=ms) {s++;n--;}
    return s;
}
static void lt_submit(uint8_t *u,void *scene,const float *origin,unsigned frame,int flip,
                      float x,float y,const float *where) {
    uint8_t *body=u+0x40;
    uint8_t *bank=rv_ptr(rv_ptr(body));
    uint8_t old=body[8],mirrored=body[0x1e],page=body[0x1b];
    float world[3],offset[2],shift[2];
    memcpy(world,u+0x20,sizeof world);
    memcpy(offset,body+0x20,sizeof offset);
    /* 2e1833 and 2e29ca convert body offsets into bank pixels. */
    float scale=1.0f/bank[4];
    shift[0]=offset[0]+scale*x;shift[1]=offset[1]+scale*y;
    if (where) memcpy(u+0x20,where,sizeof world);
    /* The special poses live on page 1. Read the page like Reborn's pose player. */
    body[0x1b]=bank[rv_u32(bank+rv_u32(bank+8)+4+frame*4)];
    body[8]=(uint8_t)frame;body[0x1e]=(uint8_t)flip;
    memcpy(body+0x20,shift,sizeof shift);
    ((LiftDraw)LT_ENGINE(0x33e6c0))(u,scene,origin);
    memcpy(body+0x20,offset,sizeof offset);
    body[0x1b]=page;body[8]=old;body[0x1e]=mirrored;
    if (where) memcpy(u+0x20,world,sizeof world);
}
enum { LT_SUBMERGED=0x02, LT_LIFTOFF_MS=680, LT_THROW_MS=3210, LT_LANDING_MS=4300 };
/* A throw starts at 3210 on the handoff timeline. Use the same airborne
 * interval for the waterline, ground ripple and shadow. */
static int lt_airborne(unsigned t) {
    return t>=LT_LIFTOFF_MS && t<LT_LANDING_MS;
}
static unsigned lt_clip_time(void) {
    uint64_t elapsed=LT_NOW()-order_lt.started;
    if (order_lt.what==LT_THROW) return LT_THROW_MS+(unsigned)(elapsed>1960?1960:elapsed);
    return (unsigned)(elapsed>1570?1570:elapsed);
}
static void lt_surface(const uint8_t *u,float *pivot) {
    if (!(u[0x6ec]&LT_SUBMERGED)) return;
    /* Same surface query as 33e913. The unit's floor can be below it.
     * Only raise our local animation endpoint, never the actor or tile. */
    uint32_t pos=lt_pos(u);
    float water=((float (*)(int,int))LT_ENGINE(0x2dc3c0))(pos&31,pos>>16);
    if (water>pivot[1]) pivot[1]=water;
}
static void lt_passenger(uint8_t *u,void *scene,const float *origin,unsigned frame,int flip,
                         float x,float y,const float *where,int airborne) {
    /* 33e91b and 33e9c3 use bit 1 for body clipping and the underwater
     * palette. Hide it only for this draw, including the in-flight frames
     * after the rider's logical tile has already changed to the destination. */
    uint8_t submerged=airborne?(u[0x6ec]&LT_SUBMERGED):0;
    uint32_t old_depth=rv_u32(u+0x90);
    if (submerged) u[0x6ec]&=~LT_SUBMERGED;
    lt_submit(u,scene,origin,frame,flip,x,y,where);
    if (submerged) {
        u[0x6ec]|=submerged;
        memcpy(u+0x90,&old_depth,sizeof old_depth);
    }
}
enum { LT_LEAP_MS=560 };
static LiftLeap *lt_leap(uint8_t *u) {
    if (!u || !lt.battle || lt.battle!=rv_ptr(mm_base+0xd6ad30) ||
        !rv_actual(lt.pool,u) || u[VS_UNIT_SLOT]>=LT_MAX) return NULL;
    LiftLeap *j=lt.leap+u[VS_UNIT_SLOT];
    if (j->unit!=u) return NULL;
    if (LT_NOW()-j->start>=LT_LEAP_MS || !lt_live(u) || coop_key(u)!=j->key) {
        j->unit=NULL;return NULL;
    }
    return j;
}
static void lt_jump_draw(uint8_t *u,void *scene,const float *origin,LiftLeap *j) {
    float f=(float)(LT_NOW()-j->start)/LT_LEAP_MS;
    if (f>1) f=1;
    float at[3];
    memcpy(at,u+0x20,sizeof at);
    lt_surface(u,at);
    for (int k=0;k<3;k++) at[k]=j->from[k]+f*(at[k]-j->from[k]);
    int back=u[0x48]<=6 ? u[0x48]>=4 : !!(u[0x30]&2);
    unsigned pose=f<0.8f?(back?6:2):(back?11:9);
    lt_passenger(u,scene,origin,pose,!!u[0x5e],j->x*(1-f),
                 j->y*(1-f)-4*38*f*(1-f),at,1);
}
static void lt_shadow(uint8_t *u,void *layer) {
    if (lt_leap(u)) return;
    LiftPair *p=lt.battle?lt_link(u):NULL;
    if (p && p->rider==u && lt.battle==rv_ptr(mm_base+0xd6ad30) && lt_matches(p)) {
        if (p!=order_lt.clip) return;
        if (lt_airborne(lt_clip_time())) return;
    }
    ((void (*)(void *,void *))LT_ENGINE(0x3402a0))(u,layer);
}
static void lt_draw(uint8_t *u,void *scene,const float *origin) {
    LiftLeap *j=lt_leap(u);
    if (j && !lt_link(u)) {lt_jump_draw(u,scene,origin,j);return;}
    LiftPair *p=lt.battle?lt_link(u):NULL;
    if (!p || lt.battle!=rv_ptr(mm_base+0xd6ad30) || !lt_matches(p) ||
        !rv_ptr(p->carrier+0x40) || !rv_ptr(p->rider+0x40) ||
        rv_ptr(rv_ptr(p->carrier+0x40))!=p->abank || rv_ptr(rv_ptr(p->rider+0x40))!=p->bbank) {
        ((LiftDraw)LT_ENGINE(0x33e6c0))(u,scene,origin);
        return;
    }
    if (u!=p->carrier) return; /* submitted with the carrier, in pose order */
    uint64_t now=LT_NOW();
    float a[3],b[3],point[3];
    memcpy(a,u+0x20,sizeof a);memcpy(b,p->rider+0x20,sizeof b);
    unsigned t=1570;
    if (order_lt.clip==p) {
        t=lt_clip_time();
        p->walk=0;
    } else {
        if (memcmp(a,p->last,sizeof a)) {
            if (!p->walk) p->walk=now;
            p->moving=now;
        }
        if (p->walk && now-p->moving<=65) t=1770+(unsigned)((now-p->walk)%480);
        else p->walk=0;
    }
    memcpy(p->last,a,sizeof a);
    /* Let Reborn's camera-relative walking frames choose front/back and
     * mirror. Fall back to the map direction while a pose is changing. */
    int back=u[0x48]<=6 ? u[0x48]>=4 : (u[0x30]&2)!=0;
    int flip=u[0x48]<=6 ? !!u[0x5e] : (u[0x30]&1)!=0;
    const LiftSample *s=lt_sample(t,back);
    float blend=0;
    /* Keep the passenger on its actual ground pivot through the grip.
     * Use the same smooth weight for elevation and reference projection. */
    if (t<880) {
        float grip=t<=LT_LIFTOFF_MS?0.0f:(t-LT_LIFTOFF_MS)/200.0f;
        blend=1.0f-grip*grip*(3.0f-2.0f*grip);
    }
    if (t>=3700) blend=t>=LT_LANDING_MS?1.0f:(s->ms-3700)/600.0f;
    int airborne=lt_airborne(t);
    if (airborne) {
        if (blend<1.0f) lt_surface(u,a);
        if (blend>0.0f) lt_surface(p->rider,b);
    }
    for (unsigned k=0;k<3;k++) point[k]=a[k]+(b[k]-a[k])*blend;
    float px=s->dx+s->x,py=s->dy+s->y;
    if (t<880) {px-=blend*(back?-56:56);py-=blend*(back?-28:28);}
    if (t>=3700) {px-=blend*(back?-168:168);py-=blend*(back?-84:84);}
    /* Once settled, follow this actor's live idle cycle. The native
     * front and back tracks use 0/1/2 and 4/5/6 with different timing
     * per body. Keep the passenger tucked and track the raised steps. */
    unsigned holder=s->a;
    if (order_lt.clip!=p && !p->walk && u[0x48]<=6 && u[0x48]!=3) {
        holder=u[0x48];
        if (holder!=(back?4u:0u)) py-=4.0f;
    }
    if (flip) px=-px;
    if (s->first) lt_submit(u,scene,origin,holder,flip,flip?-s->x:s->x,s->y,NULL);
    lt_passenger(p->rider,scene,origin,s->b,flip,px,py,point,airborne);
    if (!s->first) lt_submit(u,scene,origin,holder,flip,flip?-s->x:s->x,s->y,NULL);
}
#ifndef LT_TEST
static int lt_install(void) {
    static const struct {unsigned site,original;void *hook;} calls[]={
        {0x4db628,0x4d8410,(void *)lt_menu},
        {0x3699d1,0x39eb60,(void *)lt_can_select},
        {0x35fb7f,0x39eb60,(void *)lt_can_select},
        {0x369ade,0x2ea9e0,(void *)lt_reject},
        {0x3603fa,0x35fef0,(void *)lt_draw_area},
        {0x2ecd42,0x3a3d40,(void *)lt_draw_trace},
        {0x36903d,0x368280,(void *)lt_highlight},
        {0x3698ff,0x46d7e0,(void *)lt_prompt},
        {0x369a45,0x3614b0,(void *)lt_path},
        {0x3b71bc,0x3697d0,(void *)lt_selector},
        {0x3b6f69,0x35ece0,(void *)lt_undo},
        {0x3b769c,0x35ece0,(void *)lt_undo},
        {0x454a8e,0x342860,(void *)lt_occupied},
        {0x376889,0x33e020,(void *)lt_clock},
        {0x344660,0x342b60,(void *)lt_after_tick},
        {0x3b1bfb,0x36c050,(void *)lt_new_turn},
        {0x3b1c64,0x36c050,(void *)lt_new_turn},
        {0x364cec,0x3c1f10,(void *)lt_reset},
        {0x368dc3,0x45f3b0,(void *)lt_poll},
        {0x369330,0x36ae10,(void *)lt_return_active},
        /* With Rivals active its existing hook owns this last call. */
        {0x36ba2d,0x33dd70,(void *)lt_turn}
    };
    static const struct {unsigned site,original;void *hook;} methods[]={
        {0x698d20,0x4d9f70,(void *)lt_confirm},
        {0x686950,0x33e6c0,(void *)lt_draw},
        {0x687ea0,0x33e6c0,(void *)lt_draw},
        {0x686958,0x3402a0,(void *)lt_shadow},
        {0x687ea8,0x3402a0,(void *)lt_shadow}
    };
    enum {N=sizeof calls/sizeof *calls,V=sizeof methods/sizeof *methods};
    unsigned count=rv_live?N-1:N;
    uint8_t old[N][5];
    for(unsigned i=0;i<count;i++) {
        memcpy(old[i],mm_base+calls[i].site,5);
        if(old[i][0]!=0xe8 || calls[i].site+5+rv_u32(old[i]+1)!=calls[i].original) return 0;
    }
    for(unsigned j=0;j<V;j++) if(rv_ptr(mm_base+methods[j].site)!=mm_base+methods[j].original) return 0;
    uint8_t *page=mm_near_page();
    if (!page) return 0;
    for(unsigned i=0;i<count;i++) mm_abs_jump(page+32*i,calls[i].hook);
    FlushInstructionCache(GetCurrentProcess(),page,32*N);
    unsigned a=0,v=0;
    for(;a<count;a++) if(!mm_speed_call(calls[a].site,5,page+32*a)) goto undo;
    for(;v<V;v++) if(!mm_write(mm_base+methods[v].site,&methods[v].hook,8)) goto undo;
    if(rv_live) rv_lift_ready=lt_turn;
    lt_owns_poll=1;
    lt_ready=1;
    if (lift_enabled) mm_log("LiftThrow: Steam active. Native targeting and exact landings.\r\n");
    return 1;
undo:
    while(v) {--v;void *original=mm_base+methods[v].original;mm_write(mm_base+methods[v].site,&original,8);}
    while(a) {--a;mm_write(mm_base+calls[a].site,old[a],5);}
    return 0;
}
#endif
