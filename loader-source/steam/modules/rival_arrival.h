/* Steam 1.0.8. Presentation only. The wave code owns placement and WT.
 * Capture a live placement independently of the caller advancing WT.
 * No saved flags, actor pointers, extra actions or spell casts. */
#ifndef TOR_RIVAL_ARRIVAL_H
#define TOR_RIVAL_ARRIVAL_H
enum { RV_EDGE_IN=1,RV_SMOKE_IN,RV_TELEPORT_IN };
enum { RV_CLOUD_CUE=20, RV_WARREN_SOUND=16, RV_WARREN_CUE=100 };
typedef struct {
    uint8_t slot,row;
    uint16_t template_id;
    uint32_t tile;
    int fx;
} RvLanding;
typedef struct {
    void **vtable;
    unsigned done,tick,style,count;
    uint8_t *battle;
    uint32_t id;
    RvLanding units[3];
} RvArrival;
/* A placement can precede the selector that starts the live turn. Keep
 * only a single pending presentation, never write this into the save. */
static RvArrival rv_waiting;
static void rv_clear_arrival(void){memset(&rv_waiting,0,sizeof rv_waiting);}
static void rv_arrival_trace(const RvArrival *a,const char *phase,unsigned value){
    if(rv_trace_encounters)rv_log(phase,rv_pending.stage,a->id,value);
}

static void rv_capture_arrival(unsigned style,const RvMember *m,uint8_t **actors,unsigned n){
    if(!n||n>3)return;
    RvArrival *a=&rv_waiting;
    rv_clear_arrival();
    a->battle=rv_ptr(mm_base+0xd6ad30);
    a->style=style;a->id=m->who.id;a->count=n;
    for(unsigned i=0;i<n;i++){
        uint8_t *u=actors[i],*ch=u+VS_CHARACTER;
        a->units[i]=(RvLanding){u[VS_UNIT_SLOT],ch[9],rv_u16(ch),rv_u32(u+0x14),0};
    }
    rv_arrival_trace(a,style==RV_SMOKE_IN?"smoke group placed":"teleport group placed",n);
}
static uint8_t *rv_landing_unit(const RvArrival *a,unsigned i){
    const RvLanding *p=a->units+i;
    if(rv_ptr(mm_base+0xd6ad30)!=a->battle)return NULL;
    uint8_t *pool=rv_primary();
    if(!pool||p->slot>=battle_capacity_unit_count())return NULL;
    uint8_t *u=pool+p->slot*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
    if(u[VS_UNIT_SLOT]!=p->slot||!u[0x10]||ch[9]!=p->row||rv_u16(ch)!=p->template_id)return NULL;
    return u;
}
/* C4_ST_146, 4_321. Warren's entrance uses 241(0,97,1), then
 * 256(0,5) and 248(0,5): actor 5 is both source and target. The
 * scene waits 16 ticks for sound 4371 and another 84 to show him.
 * Resolve live object IDs, which can differ from reinforcement slots. */
static int rv_warren_effect(const RvArrival *a,const uint8_t *actor,uint32_t tile){
    const uint8_t *objects=rv_ptr(a->battle+0x1b40);
    unsigned limit=0xf8+battle_capacity_unit_count()-30;
    if(!objects||!mm_readable(objects,limit*sizeof(void *)+4))return 0;
    unsigned count=rv_u32(objects+limit*sizeof(void *)),id=0;
    if(count>limit)return 0;
    while(id<count&&rv_ptr(objects+id*sizeof(void *))!=actor)id++;
    if(id==count)return 0;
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
static void rv_arrival_finish(RvArrival *a){
    if(a->done)return;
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
        if(!a->tick&&!(pos&0xffe0ffe0u))a->units[i].tile=pos;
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
    if(!a->tick&&ff_begin_reveal(a))return;
    unsigned t=a->tick++;
    int smoke=a->style==RV_SMOKE_IN;
    if(!t){
        rv_arrival_trace(a,"reveal native speed at start",mm_base[0xd6aea8]);
        unsigned created=0;
        if(!smoke){
            for(unsigned i=0;i<a->count;i++){
                RvLanding *p=a->units+i;
                p->fx=rv_warren_effect(a,actors[i],p->tile);
                created+=!!p->fx;
            }
            rv_arrival_trace(a,"Warren entrance handles started",created);
            if(!created){a->style=RV_SMOKE_IN;smoke=1;}
        }
        if(smoke){
            for(unsigned i=0;i<a->count;i++){
                RvLanding *p=a->units+i;
                p->fx=rv_arrival_cloud(p->tile);
                created+=!!p->fx;
            }
            rv_arrival_trace(a,"cloud handles started",created);
        }
        rv_arrival_trace(a,smoke?"Rampart Shadow entrance":"Teleport landing",a->count);
    }
    if(!smoke&&t==RV_WARREN_SOUND)
        ((void (*)(uint8_t *,unsigned))(mm_base+0x342fe0))(actors[0],4371);
    unsigned cue=smoke?RV_CLOUD_CUE:RV_WARREN_CUE;
    /* Warren appears on the flash. The smoke keeps its six-tick fade. */
    unsigned opacity=t<cue?0:!smoke||t>=cue+6?255:(t-cue)*255/6;
    unsigned active=0;
    for(unsigned i=0;i<a->count;i++){
        RvLanding *p=a->units+i;
        actors[i][0x657]=(uint8_t)opacity;
        if(p->fx&&t>0&&((uint8_t (*)(int))(mm_base+0x312330))(p->fx))rv_arrival_release(p);
        /* If only one effect failed, line its cloud up with the others. */
        if(!smoke&&t==RV_WARREN_CUE-RV_CLOUD_CUE&&!p->fx){
            p->fx=rv_arrival_cloud(p->tile);
            rv_arrival_trace(a,"Warren cloud fallback slot",p->slot);
        }
        if(p->fx)active++;
    }
    /* Bound even a looping or missing donor. Never hold up a turn. */
    if(!smoke&&t==cue)rv_arrival_trace(a,"Warren reveal active effects",active);
    if(t>=cue+34||(opacity==255&&!active))rv_arrival_finish(a);
}
static uint8_t rv_arrival_done(void *object){return (uint8_t)((RvArrival *)object)->done;}
static uint8_t rv_arrival_false(void *object){(void)object;return 0;}
static void rv_arrival_noop(void *object){(void)object;}
static void *rv_arrival_vt[]={rv_arrival_free,rv_arrival_update,rv_arrival_done,rv_arrival_false,
                              rv_arrival_noop,rv_arrival_noop,rv_arrival_noop};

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
    void *look=((void *(*)(uint8_t *,uint8_t *))(mm_base+0x35f5b0))(battle,actors[0]);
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
    uint8_t *selected=((uint8_t *(*)(uint8_t *))(mm_base+0x36bb40))(battle);
    if(rv_waiting.count&&battle==rv_waiting.battle&&selected&&
       !rv_queue_arrival(battle,parent,selected,1))
        rv_arrival_trace(&rv_waiting,"reveal deferred to live turn",selected[VS_UNIT_SLOT]);
    return selected;
}
#endif
