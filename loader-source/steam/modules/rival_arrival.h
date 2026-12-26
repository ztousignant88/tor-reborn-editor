/* Steam 1.0.8. Presentation only. The wave code owns placement and WT.
 * Capture a live placement independently of the caller advancing WT.
 * No saved flags, actor pointers, extra actions or spell casts. */
#ifndef TOR_RIVAL_ARRIVAL_H
#define TOR_RIVAL_ARRIVAL_H
enum { RV_EDGE_IN=1,RV_SMOKE_IN,RV_TELEPORT_IN,RV_DARK_IN,RV_COPY_IN };
enum { RV_CAST_MOTION=23, RV_CAST_TICKS=108 };
enum { RV_CLOUD_CUE=20, RV_SUMMON_CUE=110, RV_SUMMON_FADE=16, RV_WARREN_SOUND=16, RV_WARREN_CUE=100 };
typedef struct {
    uint8_t slot,row;
    uint16_t template_id;
    uint32_t tile;
    int fx;
} RvLanding;
typedef struct {
    void **vtable;
    unsigned done,tick,style,count;
    unsigned loading,missing;
    uint8_t *battle;
    uint32_t id;
    RvLanding units[3],caster;
    unsigned cast_tick;
    uint16_t resting_motion;
} RvArrival;
/* A placement can precede the selector that starts the live turn. Keep
 * only a single pending presentation, never write this into the save. */
static RvArrival rv_waiting;
static void rv_clear_arrival(void){memset(&rv_waiting,0,sizeof rv_waiting);}
static void rv_arrival_trace(const RvArrival *a,const char *phase,unsigned value){
    if(rv_trace_encounters)rv_log(phase,rv_pending.stage,a->id,value);
}

static RvLanding rv_visual_actor(const uint8_t *u){
    const uint8_t *ch=u+VS_CHARACTER;
    return (RvLanding){u[VS_UNIT_SLOT],ch[9],rv_u16(ch),rv_u32(u+0x14),0};
}
static void rv_capture_arrival(unsigned style,const RvMember *m,uint8_t **actors,unsigned n){
    if(!n||n>3)return;
    RvArrival *a=&rv_waiting;
    rv_clear_arrival();
    a->battle=rv_ptr(mm_base+0xd6ad30);
    a->style=style;a->id=m->who.id;a->count=n;
    for(unsigned i=0;i<n;i++)a->units[i]=rv_visual_actor(actors[i]);
    rv_arrival_trace(a,style==RV_SMOKE_IN?"smoke group placed":style==RV_DARK_IN?"darkness group placed":style==RV_COPY_IN?"mirror placed":"teleport group placed",n);
}
static uint8_t *rv_visual_unit(const RvArrival *a,const RvLanding *p){
    if(rv_ptr(mm_base+0xd6ad30)!=a->battle)return NULL;
    uint8_t *pool=rv_primary();
    if(!pool||p->slot>=battle_capacity_unit_count())return NULL;
    uint8_t *u=pool+p->slot*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
    if(u[VS_UNIT_SLOT]!=p->slot||!u[0x10]||ch[9]!=p->row||rv_u16(ch)!=p->template_id)return NULL;
    return u;
}
static uint8_t *rv_landing_unit(const RvArrival *a,unsigned i){
    return rv_visual_unit(a,a->units+i);
}
/* Live scene object IDs can differ from reinforcement slots. */
static int rv_effect_id(const RvArrival *a,const uint8_t *actor,unsigned *out){
    const uint8_t *objects=rv_ptr(a->battle+0x1b40);
    unsigned limit=0xf8+battle_capacity_unit_count()-30;
    if(!objects||!mm_readable(objects,limit*sizeof(void *)+4))return 0;
    unsigned count=rv_u32(objects+limit*sizeof(void *)),id=0;
    if(count>limit)return 0;
    while(id<count&&rv_ptr(objects+id*sizeof(void *))!=actor)id++;
    if(id==count)return 0;
    *out=id;return 1;
}
/* C4_ST_146, 4_321. Warren's entrance uses 241(0,97,1), then
 * 256(0,5) and 248(0,5): actor 5 is both source and target. The
 * scene waits 16 ticks for sound 4371 and another 84 to show him. */
static int rv_play_actor_effect(const RvArrival *a,const uint8_t *actor,uint32_t tile){
    unsigned id;
    if(!rv_effect_id(a,actor,&id))return 0;
    int handle=((int (*)(int,uint8_t))(mm_base+0x3124d0))(97,1);
    if(!handle)return 0;
    /* Mirror the single-target visual packet at 35bda0. Its target
     * record is copied at start (4136a4). Leave both default vectors
     * alone as in the cutscene. No scene slots or script state used. */
    _Alignas(16) uint8_t params[0x50]={0},target[0x20]={0};
    const uint8_t *record=target;
    const uint16_t object=(uint16_t)id;
    const uint32_t stride=sizeof target,one=1;
    memcpy(target,&tile,4);
    memcpy(target+0x18,&object,2);
    memcpy(target+0x1a,&object,2);
    ((void (*)(void *,int,int))(mm_base+0x311690))(params,handle,1);
    memcpy(params,&id,4);
    memcpy(params+8,&record,sizeof record);
    memcpy(params+0x10,&stride,4);
    memcpy(params+0x14,&one,4);
    ((void (*)(void *))(mm_base+0x312540))(params);
    return handle;
}
/* Ground burst, same native one-shot path as Rogue's trap visuals.
 * Rampart Shadow 618, 113/2, root 527. Its second cue fires on tick 20.
 * No shadow actor, damage, status, cast or follow-up event dispatch. */
static int rv_arrival_cloud(uint32_t tile){
    int handle=((int (*)(int,uint8_t))(mm_base+0x3124d0))(113,2);
    if(!handle)return 0;
    _Alignas(16) float point[4]={0};
    _Alignas(16) uint8_t params[0x50]={0};
    ((void *(*)(void *,int,int))(mm_base+0x2dc4a0))(point,tile&65535,tile>>16);
    ((void (*)(void *,int,int))(mm_base+0x311690))(params,handle,4);
    memcpy(params+0x20,point,sizeof point);
    ((void (*)(void *))(mm_base+0x312540))(params);
    ((void (*)(int,const void *))(mm_base+0x312a30))(handle,point);
    return handle;
}
static void rv_arrival_release(RvLanding *p){
    if(p->fx)((void (*)(int))(mm_base+0x311780))(p->fx);
    p->fx=0;
}
/* Nybeth, C1_ST_320 (1_101 and 1_102): 210(61,23), wait 108,
 * 73(61), then the landing effects. The idle job at 4cb4c0 reselects
 * +6e4 every frame. Temporarily set that pose and refresh the body
 * track as in 3263a3, without replacing the battle action or its WT. */
static int rv_has_motion(const uint8_t *u,unsigned motion){
    const uint8_t *bank=rv_ptr(u+0x40);
    if(!bank||!mm_readable(bank,sizeof(void *))||u[0x30]>=4||motion>=128)return 0;
    const uint8_t *data=rv_ptr(bank);
    /* SAS3 indexes four directions per motion. Bit 0 mirrors the frames. */
    unsigned index=motion*4+u[0x30];
    if(!data||!mm_readable(data,0x10+4*(index+1))||index>=rv_u32(data+12))return 0;
    unsigned offset=rv_u32(data+0x10+4*index)>>1;
    return offset&&mm_readable(data+offset,1)&&(int8_t)data[offset]>0;
}
static void rv_body_motion(uint8_t *u,uint16_t motion){
    memcpy(u+0x6e4,&motion,2);
    ((void (*)(void *,unsigned,unsigned,uint8_t))(mm_base+0x2e2820))(u+0x40,motion,u[0x30],1);
}
static void rv_end_cast(RvArrival *a){
    if(!a->cast_tick||a->cast_tick>RV_CAST_TICKS)return;
    uint8_t *u=rv_visual_unit(a,&a->caster);
    a->cast_tick=RV_CAST_TICKS+1;
    if(!u||rv_u16(u+0x6e4)!=RV_CAST_MOTION)return;
    /* Leave a newer action alone, including a hit or a death pose. */
    if(u[0x49]==RV_CAST_MOTION&&rv_has_motion(u,a->resting_motion))
        rv_body_motion(u,a->resting_motion);
    else memcpy(u+0x6e4,&a->resting_motion,2);
}
static int rv_casting(RvArrival *a){
    if(!a->caster.template_id||a->cast_tick>RV_CAST_TICKS)return 0;
    uint8_t *u=rv_visual_unit(a,&a->caster);
    if(!u||rv_u32(u+0x14)!=a->caster.tile||u[VS_CHARACTER+10]||!rv_u16(u+0x148)){
        rv_end_cast(a);return 0;
    }
    if(!a->cast_tick){
        uint16_t idle=rv_u16(u+0x6e4);
        if(idle==RV_CAST_MOTION||u[0x49]!=idle||!rv_has_motion(u,idle)||!rv_has_motion(u,RV_CAST_MOTION)){
            rv_arrival_trace(a,"summon pose unavailable",idle<<8|u[0x49]);
            a->cast_tick=RV_CAST_TICKS+1;return 0;
        }
        a->resting_motion=idle;
        rv_body_motion(u,RV_CAST_MOTION);
        rv_arrival_trace(a,"summon casting motion",a->caster.slot);
    }
    if(a->cast_tick==RV_CAST_TICKS||rv_u16(u+0x6e4)!=RV_CAST_MOTION||u[0x49]!=RV_CAST_MOTION){
        rv_end_cast(a);return 0;
    }
    a->cast_tick++;
    return 1;
}
/* C1_ST_320, 1_101 and 1_102. Each landing gets a fresh instance
 * of Nybeth's 98/1 cue. The action variants 98/0 and 98/2 expect a
 * separate combat result. Neither cast should resolve a second time.
 * Wait for the handles (246) before starting the party's common clock. */
static int rv_summon_ready(RvArrival *a){
    int waiting=0;
    for(unsigned i=0;i<a->count;i++){
        RvLanding *p=a->units+i;
        if(!a->loading)p->fx=((int (*)(int,uint8_t))(mm_base+0x3124d0))(98,1);
        if(!p->fx)continue;
        int state=((int (*)(int))(mm_base+0x311b00))(p->fx);
        if(state==1&&a->loading<60)waiting=1;
        else if(state!=2)rv_arrival_release(p);
    }
    if(waiting){a->loading++;return 0;}
    return 1;
}
/* Scene commands 257 and 250 (35c050). A map point, no source or
 * actor targets. 251 repositions a reused effect, which we never share. */
static void rv_summon_start(const RvLanding *p){
    _Alignas(16) uint8_t params[0x50]={0};
    _Alignas(16) float point[4]={0};
    ((void (*)(int,uint8_t))(mm_base+0x3119a0))(p->fx,0);
    ((void *(*)(void *,int,int))(mm_base+0x2dc4a0))(point,p->tile&65535,p->tile>>16);
    ((void (*)(void *,int,int))(mm_base+0x311690))(params,p->fx,1);
    memcpy(params+0x20,point,sizeof point);
    ((void (*)(void *))(mm_base+0x312540))(params);
}
static void rv_arrival_finish(RvArrival *a){
    if(a->done)return;
    rv_end_cast(a);
    rv_arrival_trace(a,a->tick?"reveal ended at tick":"reveal interrupted before playback",a->tick);
    for(unsigned i=0;i<a->count;i++){
        uint8_t *u=rv_landing_unit(a,i);
        if(u)u[0x657]=255;
        rv_arrival_release(a->units+i);
    }
    a->done=1;
    ff_end_reveal(a);
}
static void *rv_arrival_free(void *object,unsigned flags){
    rv_arrival_finish(object);
    if(flags&1u)HeapFree(GetProcessHeap(),0,object);
    return object;
}
static void rv_arrival_update(void *object){
    RvArrival *a=object;
    if(a->done)return;
    uint8_t *actors[3];
    for(unsigned i=0;i<a->count;i++){
        actors[i]=rv_landing_unit(a,i);
        if(!actors[i]||actors[i][VS_CHARACTER+10]){
            rv_arrival_trace(a,"reveal actor no longer present",a->units[i].slot);
            rv_arrival_finish(a);return;
        }
        /* The native placement setter can finish binding an actor's tile
         * after activation. Anchor the visual to the live landing point. */
        uint32_t pos=rv_u32(actors[i]+0x14);
        if(!a->tick&&!a->loading&&!(pos&0xffe0ffe0u))a->units[i].tile=pos;
        if(pos!=a->units[i].tile||(pos&0xffe0ffe0u)){
            rv_arrival_trace(a,"reveal actor moved",a->units[i].slot);
            rv_arrival_finish(a);return;
        }
    }
    /* Native movement's short-animation flag is not a scene exit. A
     * mid-map arrival still needs its cue when battle speed is raised. */
    if(!rv_live||rv_pending.settled||a->battle[0x2e4e]){
        rv_arrival_finish(a);return;
    }
    /* Pause both the native short-effect mode and imported fast clocks
     * for playback only. The camera and the following dialogue run free. */
    if(!a->tick&&!a->loading&&ff_begin_reveal(a))return;
    int summon=a->style==RV_DARK_IN||a->style==RV_COPY_IN;
    if(summon&&!a->tick){
        if(!a->loading&&rv_casting(a))return;
        if(!rv_summon_ready(a))return;
    }
    unsigned t=a->tick++;
    int smoke=a->style==RV_SMOKE_IN;
    if(!t){
        rv_arrival_trace(a,"reveal native speed at start",mm_base[0xd6aea8]);
        unsigned created=0;
        if(!smoke){
            for(unsigned i=0;i<a->count;i++){
                RvLanding *p=a->units+i;
                if(!summon)p->fx=rv_play_actor_effect(a,actors[i],p->tile);
                else if(p->fx)rv_summon_start(p);
                if(p->fx)created++;
                else a->missing|=1u<<i;
            }
            rv_arrival_trace(a,summon?"summon tile effects started":"actor entrance handles started",created);
            if(!created){a->style=RV_SMOKE_IN;smoke=1;summon=0;}
        }
        if(smoke){
            for(unsigned i=0;i<a->count;i++){
                RvLanding *p=a->units+i;
                p->fx=rv_arrival_cloud(p->tile);
                created+=!!p->fx;
            }
            rv_arrival_trace(a,"cloud handles started",created);
        }
        rv_arrival_trace(a,smoke?"Rampart Shadow entrance":a->style==RV_DARK_IN?"Summon Darkness companions":a->style==RV_COPY_IN?"Doppelganger entrance":"Teleport landing",a->count);
    }
    if(a->style==RV_TELEPORT_IN&&t==RV_WARREN_SOUND)
        ((void (*)(uint8_t *,unsigned))(mm_base+0x342fe0))(actors[0],4371);
    unsigned cue=smoke?RV_CLOUD_CUE:a->style==RV_TELEPORT_IN?RV_WARREN_CUE:RV_SUMMON_CUE;
    /* Nybeth waits 110 ticks for the pillar to collapse, then 164(255,16).
     * Warren appears on the flash. Smoke keeps its six-tick fade. */
    unsigned fade=smoke?6:summon?RV_SUMMON_FADE:0;
    unsigned opacity=t<cue?0:t>=cue+fade?255:(t-cue)*255/fade;
    unsigned active=0;
    for(unsigned i=0;i<a->count;i++){
        RvLanding *p=a->units+i;
        actors[i][0x657]=(uint8_t)opacity;
        if(p->fx&&t>0&&((uint8_t (*)(int))(mm_base+0x312330))(p->fx))rv_arrival_release(p);
        /* If only one effect failed, line its cloud up with the others. */
        if(!smoke&&t==cue-RV_CLOUD_CUE&&(a->missing&(1u<<i))){
            p->fx=rv_arrival_cloud(p->tile);
            rv_arrival_trace(a,"actor cloud fallback slot",p->slot);
        }
        if(p->fx)active++;
    }
    /* Bound even a looping or missing donor. Never hold up a turn. */
    if(!smoke&&t==cue)rv_arrival_trace(a,"reveal active effects",active);
    if(t>=cue+(summon?70:34)||(opacity==255&&!active))rv_arrival_finish(a);
}
static uint8_t rv_arrival_done(void *object){return (uint8_t)((RvArrival *)object)->done;}
static uint8_t rv_arrival_false(void *object){(void)object;return 0;}
static void rv_arrival_noop(void *object){(void)object;}
static void *rv_arrival_vt[]={rv_arrival_free,rv_arrival_update,rv_arrival_done,rv_arrival_false,
                              rv_arrival_noop,rv_arrival_noop,rv_arrival_noop};

/* A spell command in the Shift Stone action can leave WaitActionEndJob
 * polling for a combat result after the bird has already flown. Play only
 * the actor visual here. PERFORM_FADE is the same exit used at a map edge.
 * Its native update removes the actor and the usual end event confirms it. */
typedef struct { RvArrival cue;unsigned fading; } RvEscape;
enum { RV_PLUME_CUE=30, RV_ESCAPE_LOAD=60, RV_PLUME_MIN=130, RV_PLUME_LIMIT=260, RV_SMOKE_LIMIT=100 };
/* C1_ST_320, 1_110. Nybeth's 243(0,10,0) loads 619/0. His 256(0,61)
 * adds him as a target, then 250(0,x,y) plays the burst at his tile.
 * Unlike Warren, he is NOT the source. Command 137 removes him after
 * 30 ticks. The scene waits 100 more ticks, but deleting our private
 * effect at that point cuts the flight short. Let it finish. Do not
 * apply Summon Darkness's command 257 or wait on a combat result. */
static int rv_plume_burst(const RvArrival *a,const uint8_t *actor,const RvLanding *p){
    unsigned id;
    if(!rv_effect_id(a,actor,&id)||(p->tile&0xffe0ffe0u))return 0;
    /* The native tile player consumes one 44-byte scene slot synchronously.
     * Keep the handle and target list private to this escape. */
    uint32_t slot[11]={(uint32_t)p->fx,id,[9]=1};
    ((void (*)(void *,int,int,int,uint8_t))(mm_base+0x35c050))
        (slot,0,p->tile&65535,p->tile>>16,0);
    return 1;
}
static void rv_escape_finish(RvEscape *job){
    RvArrival *a=&job->cue;
    if(a->done)return;
    a->done=1;
    rv_arrival_release(a->units);
    ff_end_reveal(a);
    rv_arrival_trace(a,"escape visual released at tick",a->tick);
}
static void *rv_escape_free(void *object,unsigned flags){
    rv_escape_finish(object);
    if(flags&1u)HeapFree(GetProcessHeap(),0,object);
    return object;
}
static void rv_escape_update(void *object){
    RvEscape *job=object;
    RvArrival *a=&job->cue;
    if(a->done)return;
    RvLanding *p=a->units;
    if(!rv_live||rv_pending.settled||rv_ptr(mm_base+0xd6ad30)!=a->battle||
       a->battle[0x2e4e]||!rv_pending.arrived){
        rv_escape_finish(job);return;
    }
    uint8_t *u=rv_landing_unit(a,0);
    if(!job->fading&&(!u||u!=rv_ptr(a->battle+0x50)||rv_u32(u+0x14)!=p->tile||
       !rv_u16(u+0x148)||u[VS_CHARACTER+10]||(u[0x6ec]&1))){
        rv_escape_finish(job);return;
    }
    int plume=a->style==RH_PLUME;
    if(!a->tick){
        if(!a->loading&&ff_begin_reveal(a))return;
        if(plume){
            /* 619/0 lives outside the resident common effects. Do not
             * submit it until loaded, or reuse a scripted effect slot. */
            if(!a->loading)p->fx=((int (*)(int,uint8_t))(mm_base+0x3124d0))(619,0);
            if(p->fx){
                int state=((int (*)(int))(mm_base+0x311b00))(p->fx);
                if(state==1&&a->loading++<RV_ESCAPE_LOAD)return;
                if(state!=2||!rv_plume_burst(a,u,p))rv_arrival_release(p);
            }
        }else p->fx=rv_arrival_cloud(p->tile);
        rv_arrival_trace(a,p->fx?(plume?"Black Plume tile burst":"smoke escape visual"):"escape fallback fade",p->slot);
    }
    unsigned t=a->tick++,cue=plume?RV_PLUME_CUE:RV_CLOUD_CUE;
    if(t&&p->fx&&(!plume||t>=RV_PLUME_MIN)&&((uint8_t (*)(int))(mm_base+0x312330))(p->fx))
        rv_arrival_release(p);
    if(!job->fading&&(t>=cue||!p->fx)){
        job->fading=1;
        ((void (*)(void *,unsigned,void *))(mm_base+0x343660))(u,8,NULL);
        /* 4cf210 deactivates the actor and resets its action at tick 60.
         * Start our own fade near the end, under the burst. The game owns
         * the remaining frames and opacity even if this job is cancelled. */
        if(rv_ptr(u+0x308)==mm_base+0xc9e080&&!u[0x310])u[0x310]=54;
        rv_arrival_trace(a,"escape fade started",t);
    }
    if(job->fading&&!u&&!p->fx){rv_escape_finish(job);return;}
    if(t>=(plume?RV_PLUME_LIMIT:RV_SMOKE_LIMIT)){
        rv_arrival_trace(a,"escape visual reached limit",!!u);
        rv_escape_finish(job);
    }
}
static void *rv_escape_vt[]={rv_escape_free,rv_escape_update,rv_arrival_done,rv_arrival_false,
                             rv_arrival_noop,rv_arrival_noop,rv_arrival_noop};
static void *rv_escape_visual(uint8_t *battle,uint8_t *unit,unsigned id,unsigned style){
    RvEscape *job=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *job);
    if(!job)return NULL;
    RvArrival *a=&job->cue;
    a->vtable=rv_escape_vt;a->battle=battle;a->id=id;a->style=style;a->count=1;
    const uint8_t *ch=unit+VS_CHARACTER;
    a->units[0]=(RvLanding){unit[VS_UNIT_SLOT],ch[9],rv_u16(ch),rv_u32(unit+0x14),0};
    return job;
}

/* The normal path runs before the Chariot snapshot. If the selector
 * cannot take two child jobs, the first live auto-skill pass can queue
 * the reveal ahead of the same dialogue the player already sees. */
static int rv_queue_arrival(uint8_t *battle,uint8_t *parent,uint8_t *leader,int early){
    RvArrival *a=&rv_waiting;
    if(!a->count||!leader||rv_ptr(mm_base+0xd6ad30)!=battle||a->battle!=battle||
       !rv_live||rv_pending.settled||battle[0x2e4e]||rv_ptr(parent+0x98)!=battle)return 0;
    if(leader!=rv_landing_unit(a,0))return 0;
    /* 15 usable cells, at most 12 more stock children at 3b5600.
     * On the late path leave space for a CommentJob as well. */
    unsigned tail=rv_u32(parent+0x8c),head=rv_u32(parent+0x88);
    if(tail>=16||head>=16||((tail-head)&15)>(early?1u:0u)){
        rv_arrival_trace(a,"reveal queue busy",((tail-head)&15));return 0;
    }
    uint8_t *actors[3];
    for(unsigned i=0;i<a->count;i++){
        actors[i]=rv_landing_unit(a,i);
        if(!actors[i]||actors[i][VS_CHARACTER+10]){
            rv_arrival_trace(a,"waiting on reveal slot",a->units[i].slot);return 0;
        }
    }
    RvArrival *job=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *job);
    if(!job){rv_arrival_trace(a,"reveal allocation failed",a->count);return 0;}
    *job=*a;
    job->vtable=rv_arrival_vt;
    void (*append)(void *,void *)=(void (*)(void *,void *))(mm_base+0x3ab5f0);
    /* Conjured units land next to their caster. Keep the visible speaker
     * in frame during the gesture instead of centering an empty tile. */
    uint8_t *caster=a->caster.template_id?rv_visual_unit(a,&a->caster):NULL;
    void *look=((void *(*)(uint8_t *,uint8_t *))(mm_base+0x35f5b0))(battle,caster?caster:actors[0]);
    if(look)append(parent,look);
    unsigned slot=rv_u32(parent+0x8c);
    append(parent,job);
    if(rv_u32(parent+0x8c)!=((slot+1)&15)){
        HeapFree(GetProcessHeap(),0,job);
        rv_arrival_trace(a,"reveal queue rejected",slot);return 0;
    }
    for(unsigned i=0;i<a->count;i++)actors[i][0x657]=0;
    rv_arrival_trace(a,early?"reveal queued at selection":"reveal queued before dialogue",mm_base[0xd6aea8]);
    rv_clear_arrival();
    return 1;
}
static uint8_t *rv_select_turn(uint8_t *battle,uint8_t *parent){
    if(rv_rush)rv_rush->turn(battle);
    uint8_t *selected=((uint8_t *(*)(uint8_t *))(mm_base+0x36bb40))(battle);
    if(rv_rush)rv_rush->picked(battle,selected);
    if(selected)rv_begin_stance(battle,selected);
    if(rv_waiting.count&&battle==rv_waiting.battle&&selected&&
       !rv_queue_arrival(battle,parent,selected,1))
        rv_arrival_trace(&rv_waiting,"reveal deferred to live turn",selected[VS_UNIT_SLOT]);
    return selected;
}
#endif
