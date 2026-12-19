/* Steam 1.0.8. The spell dispatcher would use the stage's own summon pool
 * or mirror the whole army. Invoke its one-actor constructors instead. */
#ifndef TOR_RIVAL_CALLS_H
#define TOR_RIVAL_CALLS_H
enum { RV_CALL_GROUPS=5, RV_CALL_TYPES=8, RV_CALL_PAIR=2, RV_CALL_ROWS=RV_CALL_TYPES*RV_PARTY };
_Static_assert(RV_CALL_ROWS<=32,"Summon roster mask is full");
static uint8_t rv_call_group[RV_CALL_ROWS],rv_call_kind[RV_CALL_ROWS];
static uint8_t rv_call_rows[RV_CALL_ROWS][RV_ROW],rv_call_owner[RV_CALL_ROWS];
static unsigned rv_call_count,rv_call_blocked;
static void rv_prepare_calls(void){
    rv_call_count=rv_called_turn=rv_call_blocked=0;
    if(!ra_ready||!rv_scene)return;
    unsigned owners[RV_PARTY],n=0;
    for(unsigned i=0;i<rv_pending.count;i++)
        if(rv_has(&rv_pending.members[i].who,RV_DARK_CALL))owners[n++]=i;
    if(!n)return;
    const unsigned dead[]={RV_SKEL,RV_GHOST,RV_Z_GUARD_WARRIOR};
    /* Keep the first five rows in their original order for existing
     * suspends. On crowded stages, extra variants yield to whole groups. */
    const unsigned kinds[RV_CALL_TYPES]={0,RV_GREMLIN,RV_JUGGERNAUT,RV_CYCLOPS,
        RV_BASILISK,RV_SPRIGGAN,RV_COCKATRICE,RV_RUKH};
    const uint8_t groups[RV_CALL_TYPES]={0,1,2,3,4,3,4,4};
    /* Give each caster private roster indices, round-robin in case a
     * crowded map has only a few spare rows. Rebuild in the same order
     * after suspend. No actor pointer or live-count cache is saved. */
    for(unsigned k=0;k<RV_CALL_TYPES;k++)for(unsigned j=0;j<n;j++){
        const RvPerson *owner=&rv_pending.members[owners[j]].who;
        unsigned offset=(rv_pending.signature^owner->id)%3;
        uint8_t *row=rv_call_rows[rv_call_count];
        unsigned kind=k?kinds[k]:dead[offset];
        if(!rv_donor(kind,row))continue;
        row[0x17]=owner->row[0x17];row[0x9a]=1;
        if(kind==RV_BASILISK)row[0x98]=8;
        uint16_t actor=0,sprite=0;
        vs_team_art(row,row[0x17],&actor,&sprite);
        if(!actor||!sprite)continue;
        int loaded=0;
        for(unsigned a=0;a<rv_call_count;a++)
            if(rv_u16(rv_call_rows[a]+2)==rv_u16(row+2)&&rv_call_rows[a][6]==row[6]&&
               rv_call_rows[a][0x17]==row[0x17])loaded=1;
        if(!loaded)((void (*)(void *,unsigned,unsigned))(mm_base+0x2efac0))((uint8_t *)rv_scene+0x1d820,sprite,actor);
        rv_call_group[rv_call_count]=groups[k];
        rv_call_kind[rv_call_count]=kind;
        rv_call_owner[rv_call_count++]=(uint8_t)owners[j];
    }
}
static unsigned rv_call_base(void){return rv_rows+rv_extra_count(&rv_pending);}
static int rv_called_unit(const uint8_t *ch){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled||!rv_call_count||ch[8]!=2)return 0;
    unsigned k=ch[9]-rv_call_base();
    return k<rv_call_count&&rv_u16(ch)==rv_u16(rv_call_rows[k]+2)&&ch[0x49]==rv_call_rows[k][6];
}
static unsigned rv_summoner_index(const uint8_t *ch){
    return rv_called_unit(ch)?rv_call_owner[ch[9]-rv_call_base()]:RV_PARTY;
}
static void rv_call_reserve(uint8_t *scene,uint8_t *rows,unsigned n){
    /* Preserve real roster IDs for death, suspend and Chariot. These
     * entries cannot spawn in the story's own Summon Darkness pool. */
    if(!rv_call_count||n>=RV_ORIGINAL_ROWS||n!=rv_call_base()){rv_call_count=0;return;}
    if(rv_call_count>RV_ORIGINAL_ROWS-n)rv_call_count=RV_ORIGINAL_ROWS-n;
    if(!mm_readable(rows,(n+rv_call_count)*RV_ROW)){rv_call_count=0;return;}
    for(unsigned k=0;k<rv_call_count;k++){
        uint8_t *row=rows+(n+k)*RV_ROW;
        memcpy(row,rv_call_rows[k],RV_ROW);
        row[13]=row[26]=0;
    }
    n+=rv_call_count;
    memcpy(scene+0x1da70,&n,4);
}
/* The battlefield itself supplies the count, including after Chariot.
 * Stilled troops still occupy their slots. Only a real removal (including
 * exorcism) frees the place. Ordinary stage enemies never spend a place. */
static unsigned rv_call_present(const uint8_t *pool,unsigned owner,unsigned *taken){
    unsigned count=0;
    *taken=0;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=pool+j*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
        if(!u[0x10]||u[VS_UNIT_SLOT]!=j||!rv_called_unit(ch))continue;
        unsigned k=ch[9]-rv_call_base();
        if(rv_call_owner[k]!=owner)continue;
        *taken|=1u<<k;
        count++;
    }
    return count;
}
/* Pick the family first, then one of its available templates. Keep
 * one member per family, even when replacing the other summon. */
static unsigned rv_dark_pick(unsigned owner,unsigned taken,unsigned skipped,uint32_t *seed){
    unsigned busy=0,groups[RV_CALL_GROUPS]={0},n=0;
    for(unsigned k=0;k<rv_call_count;k++)if(rv_call_owner[k]==owner){
        unsigned bit=1u<<k,g=rv_call_group[k];
        if(taken&bit)busy|=1u<<g;
        else if(!(skipped&bit))groups[g]|=bit;
    }
    unsigned options[RV_CALL_GROUPS];
    for(unsigned g=0;g<RV_CALL_GROUPS;g++)
        if(groups[g]&&!(busy&(1u<<g)))options[n++]=g;
    if(!n)return RV_CALL_ROWS;
    unsigned mask=groups[options[rv_next(seed)%n]],choices[RV_CALL_TYPES],count=0;
    for(unsigned k=0;k<rv_call_count;k++)if(mask&(1u<<k))choices[count++]=k;
    return count==1?choices[0]:choices[rv_next(seed)%count];
}
static int rv_call_tile(uint8_t *battle,uint8_t *pool,const uint8_t *caster,unsigned move,
                        uint32_t seed,uint32_t *out){
    RaField f;
    unsigned here=ra_cell(rv_u32(caster+0x14));
    if(!ra_ready||!ra.width||here>=1024||!ra_field(&f,battle,pool)||!f.players)return 0;
    for(unsigned d=1;d<=5;d++)for(unsigned j=0;j<1024;j++){
        unsigned c=(j+seed)&1023;
        if(ra_gap(here,c)!=d||!ra_allowed(&f,c,move,1,0))continue;
        *out=ra_xy(c);return 1;
    }
    return 0;
}
static int rv_dark_unit(uint8_t *battle,const RvMember *m,unsigned level,unsigned k,
                        uint32_t xy,uint32_t *seed){
    unsigned index=rv_call_base()+k,count=index+1;
    if(index>=RV_ORIGINAL_ROWS||k>=rv_call_count)return 0;
    /* 2eece0 reads the entry array, count and level from the manager.
     * Give it exactly one eligible row without swapping live scene data. */
    uint8_t *scratch=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,0x1da90+count*RV_ROW);
    if(!scratch)return 0;
    uint8_t *rows=scratch+0x1da90,*row=rows+index*RV_ROW;
    memcpy(scratch+0x1da68,&rows,sizeof rows);
    memcpy(scratch+0x1da70,&count,4);
    scratch[0x1da80]=(uint8_t)level;
    memcpy(row,rv_call_rows[k],RV_ROW);
    rv_fit_row(row,&m->who,(uint8_t)xy,(uint8_t)(xy>>16));
    row[8]=(uint8_t)level;row[9]=0;row[13]=2;row[26]=1;
    ((void (*)(void *,void *,uint32_t,uint32_t *))(mm_base+0x2eece0))(scratch,battle,xy,seed);
    HeapFree(GetProcessHeap(),0,scratch);
    return 1;
}
/* Keep a preference across fresh attempts, including reloads of the same
 * save. Only the choice made at entry participates in this battle. */
typedef struct { uint32_t owner,name;uint16_t origin;uint8_t army; } RvLastMirror;
static RvLastMirror rv_last_mirror[RV_CAST];
static void rv_call_entry(void){
    RvCallDraw *draw=&rv_pending.discovery.summons;
    *draw=(RvCallDraw){0};
    for(unsigned i=0;i<rv_pending.count;i++){
        const RvMember *m=rv_pending.members+i;
        int copy=rv_has(&m->who,RV_MIRROR);
        if(!copy&&!rv_has(&m->who,RV_DARK_CALL))continue;
        /* The rehearsal holds arrivals fixed, but both spells should vary. */
        if(!draw->roll)draw->roll=rv_seed()|1u;
        if(!copy||m->seat>=RV_CAST)continue;
        const RvLastMirror *last=rv_last_mirror+m->seat;
        if(last->owner==m->who.id&&last->origin==m->who.origin&&
           last->name==rv_sum(m->who.name,RV_NAME))draw->avoid[i]=last->army;
    }
}
static unsigned rv_mirror_source(const uint8_t *pool,unsigned i,uint32_t *seed){
    const RvCallDraw *draw=&rv_pending.discovery.summons;
    unsigned cap=battle_capacity_unit_count(),chosen=cap,previous=cap,n=0;
    *seed^=draw->roll;
    for(unsigned j=0;j<cap;j++){
        const uint8_t *u=rv_field_unit(pool,j);
        if(!u||!rv_identity(u)||u[VS_CHARACTER+8]==2||(u[0x18a]&0x20)||
           !((uint8_t (*)(const void *))(mm_base+0x342860))(u))continue;
        /* The deployment slot can change when the player rearranges units. */
        if(u[VS_CHARACTER+0x51]+1==draw->avoid[i]){previous=j;continue;}
        if(rv_next(seed)%++n==0)chosen=j;
    }
    return chosen<cap?chosen:previous;
}
static uint8_t *rv_call_one(uint8_t *battle,RvMember *m,uint8_t *unit,int copy,unsigned taken){
    unsigned i=(unsigned)(m-rv_pending.members);
    if(!rv_scene||!ra_ready||!rv_live||rv_pending.settled||!rv_pending.arrived||
       battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e]||rv_waiting.count||
       unit[0x188]!=2||rv_u16(unit+VS_CONDITIONS)&0x1e7||
       (m->turn_flags&(RV_SENT|RV_LEFT|RV_RUN|RV_STONE))||rv_escape_mode(m,unit))return NULL;
    uint8_t *pool=rv_primary();
    if(!rv_actual(pool,unit)||!rv_can_react(m,pool)||m->slot!=unit[VS_UNIT_SLOT])return NULL;
    const uint8_t *sheet=rv_ptr(rv_scene+0x1da78);
    if(!sheet)return NULL;
    unsigned cap=battle_capacity_unit_count(),free=0,slot=cap,source=cap;
    uint32_t seed=rv_pending.signature^rv_cast.seed^m->who.id^rv_u32(unit+0x14)^
                  ((1u+unit[0x1df])*0x9e3779b9u);
    for(unsigned j=0;j<cap;j++)if(!pool[j*VS_UNIT_STRIDE+0x10]){
        free++;if(slot==cap)slot=j;
    }
    /* The capacity mod expands 375090 to the same slot count. Keep
     * the stage script’s reserves available on both layouts. */
    if(slot>=cap||free<=(unsigned)sheet[20]+sheet[21])return NULL;
    uint32_t xy;
    if(copy){
        source=rv_mirror_source(pool,i,&seed);
        if(source>=cap)return NULL;
        unsigned move=pool[source*VS_UNIT_STRIDE+VS_CHARACTER+0x4b];
        if(!rv_call_tile(battle,pool,unit,move,seed,&xy))return NULL;
        ((void (*)(uint8_t *,uint32_t,unsigned,uint32_t *))(mm_base+0x361190))(battle,xy,source,&seed);
    }else{
        seed^=rv_pending.discovery.summons.roll;
        unsigned skipped=0;
        for(;;){
            unsigned k=rv_dark_pick(i,taken,skipped,&seed);
            if(k==RV_CALL_ROWS)return NULL;
            if(rv_call_tile(battle,pool,unit,ra_move(rv_call_rows[k]),seed,&xy)){
                if(!rv_dark_unit(battle,m,unit[VS_CHARACTER+0x4a],k,xy,&seed))return NULL;
                break;
            }
            skipped|=1u<<k;
        }
    }
    uint8_t *born=pool+slot*VS_UNIT_STRIDE;
    if(!born[0x10]||born[VS_UNIT_SLOT]!=slot||born[0x188]!=2||rv_u32(born+0x14)!=xy)return NULL;
    /* Both constructors pick their own facing. Align only the new actor
     * before reveal. A surviving companion keeps its current direction. */
    const uint8_t *vt=rv_ptr(born);
    if(unit[0x30]<4&&vt&&rv_ptr(vt+8))
        ((void (*)(void *,unsigned))rv_ptr(vt+8))(born,unit[0x30]);
    if(copy){
        rv_pending.plans[i].calls=1;
        if(rh_enabled&&vs_native_name)rh_named_deed(i,rv_pending.stage,RV_MIRROR,
            vs_native_name(pool+source*VS_UNIT_STRIDE+VS_CHARACTER),0);
        uint8_t army=pool[source*VS_UNIT_STRIDE+VS_CHARACTER+0x51]+1;
        if(m->seat<RV_CAST)rv_last_mirror[m->seat]=(RvLastMirror){
            m->who.id,rv_sum(m->who.name,RV_NAME),m->who.origin,army};
        if(rv_trace_encounters)rv_log("Doppelganger army number",rv_pending.stage,m->who.id,army);
    }
    if(rv_trace_encounters)rv_log(copy?"Doppelganger copied slot":"Summon Darkness job",
        rv_pending.stage,m->who.id,copy?source:born[VS_CHARACTER+0x49]);
    return born;
}
static unsigned rv_conjure(uint8_t *battle,RvMember *m,uint8_t *unit,uint8_t **born){
    unsigned i=(unsigned)(m-rv_pending.members),taken=0,n=0;
    int copy=rv_has(&m->who,RV_MIRROR);
    if(i>=rv_pending.count||!rv_live||!rv_pending.arrived||rv_pending.settled||
       ((rv_called_turn|rv_call_blocked)&(1u<<i))||(!copy&&(!rv_call_count||!rv_has(&m->who,RV_DARK_CALL))))return 0;
    uint8_t *pool=rv_primary();
    if(!pool||!rv_actual(pool,unit))return 0;
    unsigned present=copy?rv_pending.plans[i].calls:rv_call_present(pool,i,&taken);
    unsigned limit=copy?1:RV_CALL_PAIR;
    /* One simultaneous reveal for the opening pair or just the missing
     * companion(s). Recheck free slots and terrain after each placement. */
    while(present+n<limit){
        uint8_t *u=rv_call_one(battle,m,unit,copy,taken);
        if(!u)break;
        born[n++]=u;
        if(copy)break;
        if(rv_summoner_index(u+VS_CHARACTER)!=i){
            /* A modified constructor must never create an untracked army. */
            rv_call_blocked|=1u<<i;
            if(rv_trace_encounters)rv_log("summon row mismatch",rv_pending.stage,m->who.id,u[VS_CHARACTER+9]);
            break;
        }
        rv_cache_large_colour(u,m->who.id);
        unsigned k=u[VS_CHARACTER+9]-rv_call_base();
        rh_called(i,rv_pending.stage,rv_call_kind[k]);
        taken|=1u<<k;
    }
    if(n)rv_called_turn|=1u<<i;
    if(!copy&&present<limit&&rv_trace_encounters)
        rv_log(n?"darkness companions called":"darkness call deferred",rv_pending.stage,m->who.id,n);
    return n;
}
static int rv_try_call(uint8_t *battle,uint8_t *job,RvMember *m,uint8_t *unit){
    uint8_t *born[RV_CALL_PAIR];
    unsigned n=rv_conjure(battle,m,unit,born);
    if(!n)return 0;
    rv_capture_arrival(rv_has(&m->who,RV_MIRROR)?RV_COPY_IN:RV_DARK_IN,m,born,n);
    rv_waiting.caster=rv_visual_actor(unit);
    if(rv_queue_arrival(battle,job,born[0],0))return 1;
    rv_clear_arrival();return 0;
}
#endif
