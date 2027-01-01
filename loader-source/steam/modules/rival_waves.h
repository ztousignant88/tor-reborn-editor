/* Steam 1.0.8. Reserve the actual roster actor at construction. Reborn
 * owns its wait time, turn order, rewind state, slot and arrival notice. */
#ifndef TOR_RIVAL_WAVES_H
#define TOR_RIVAL_WAVES_H
/* Battle entry byte 12 uses 0 east, 1 south, 2 west, 3 north.
 * Use the party's current centre, including when an occupied entry
 * sends a reinforcement to a different flank. */
static uint8_t rv_face_army(const uint8_t *pool,unsigned x,unsigned y,unsigned fallback){
    int dx=0,dy=0;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=rv_field_unit(pool,j);
        if(!u||!rv_identity(u))continue;
        unsigned pos=rv_u32(u+0x14);
        if(pos&0xffe0ffe0u)continue;
        dx+=(int)(pos&65535)-(int)x;
        dy+=(int)(pos>>16)-(int)y;
    }
    if(!dx&&!dy&&rv_width&&rv_height){
        dx=(int)rv_width-1-2*(int)x;
        dy=(int)rv_height-1-2*(int)y;
    }
    if(!dx&&!dy)return fallback&3u;
    if((dx<0?-dx:dx)>=(dy<0?-dy:dy))return dx>0?0:2;
    return dy>0?1:3;
}
static int rv_wave_candidate(unsigned i){
    const RvEncounter *e=&rv_pending;
    return i<e->count&&e->members[i].who.meetings;
}
static int rv_summon_drill(void){
    unsigned mask=0;
    if(!rv_trial_legend||rv_pending.count!=3)return 0;
    for(unsigned i=0;i<3;i++){
        const RvPerson *p=&rv_pending.members[i].who;
        if(p->meetings!=5)return 0;
        if(rv_has(p,RV_LOBBER)&&rv_has(p,RV_ORB))mask|=1;
        if(rv_has(p,RV_DARK_CALL))mask|=2;
        if(rv_has(p,RV_MIRROR))mask|=4;
    }
    return mask==7;
}
static unsigned rv_wave_delay(unsigned index){
    const RvEncounter *e=&rv_pending;
    if(!rv_width||!rv_height||!rv_wave_candidate(index))return 0;
    if(!ra_ready&&!ra_legacy())return 0;
    if(ra_ready){
        const RvPack *pack=e->packs+index;
        unsigned n=1+!!pack->ally+!!pack->second.kind;
        if(!ra.n[RA_INSIDE]&&!ra.n[RA_EDGE]&&!ra.n[RA_LATE]&&
           !(n==1&&ra.n[RA_SOLO])&&!(n==2&&ra.n[RA_DUO]))return 0;
    }
#ifdef RV_OFFLINE_FIXTURES
    if(rv_rules.test)
        return e->stage==220&&index==1&&e->count==2&&rv_pair_trial()&&
            e->members[0].who.meetings==4&&e->members[1].who.meetings==4;
#endif
    /* The first roll is shared by the field, not repeated per actor.
     * Recompute from the fresh attempt nonce. A resume owns its flags
     * and native wait counters, even if the editor settings changed. */
    uint32_t seed=rv_arrival_roll^rv_cast.seed^e->signature^((rv_cast.seq+1u)*0xb5297a4du)^0xa3eff239u;
    unsigned first=0;
    if(ra_resume){
        if(!(e->members[index].turn_flags&RV_WAVE))return 0;
        while(first<index&&!(e->members[first].turn_flags&RV_WAVE))first++;
    }else if(rv_summon_drill()){
        return rv_has(&e->members[index].who,RV_DARK_CALL)?1:0;
    }else if(rv_legend_drill()){
        return rv_has(&e->members[index].who,RV_STORM)?2:0;
    }else if(e->count==1){
        if(!rv_roll(&seed,rv_rules.waveChance))return 0;
    }else if(!rv_roll(&seed,rv_rules.hiddenChance)){
        first=1;
        if(rv_roll(&seed,rv_rules.pairStart)){
            first=2;
            if(e->count>=3&&rv_roll(&seed,rv_rules.trioStart))first=3;
        }
    }
    if(index<first)return 0;
    unsigned delay=rv_rules.waveWait;
    for(unsigned i=first;i<index;i++)if(rv_wave_candidate(i))delay++;
    return delay;
}
/* One choice per delayed party. Keep its preferred location and its
 * fallback effect on the pending battle, including through a suspend.
 * Actual tile safety is checked at arrival, not at the time of the roll. */
enum { RV_PREF_INSIDE=1, RV_PREF_SMOKE=2, RV_PREF_ROLLED=4 };
static unsigned rv_entry_preference(const RvMember *m,unsigned index){
    uint32_t seed=rv_arrival_roll^rv_cast.seed^rv_pending.signature^
        (rv_cast.seq*0xa511e9b3u)^0x94d049bbu^(m->who.id*0x85ebca6bu)^((index+1)*0x9e3779b9u);
    if(rv_summon_drill()&&rv_has(&m->who,RV_DARK_CALL))return RV_PREF_ROLLED|RV_PREF_INSIDE;
    unsigned choice=RV_PREF_ROLLED;
    if(rv_roll(&seed,rv_rules.interiorChance))choice|=RV_PREF_INSIDE;
    if(rv_roll(&seed,rv_rules.smokeChance))choice|=RV_PREF_SMOKE;
    return choice;
}
static void rv_reserve(uint8_t *unit,RvMember *m,unsigned index){
    unsigned delay=rv_wave_delay(index);
    uint8_t *ch=unit+VS_CHARACTER;
    if(!delay||ch[10]||!rv_u16(ch+0x10))return;
    ((void (*)(uint8_t *,unsigned,unsigned,void *))(mm_base+0x334f10))(ch,delay,delay,NULL);
    if(ch[10]==1){
        m->turn_flags|=RV_WAVE;
        if(!ra_resume)rv_pending.plans[index].entrance=rv_entry_preference(m,index);
        if(rv_rules.test||rv_trace_encounters)rv_log("in reserve, wait",rv_pending.stage,m->who.id,delay);
    }
}
/* The normal timeline collector filters out *all* hidden units before it
 * asks whether their WT can tick. Admit only our waiting actors at this
 * first gate. Leave its second (status timer) check and all visibility,
 * targeting and victory predicates alone. Both real and forecast timelines
 * use this loop, including the Battle Capacity extension's extra slots. */
static uint8_t rv_wave_clock(const uint8_t *unit){
    uint8_t listed=((uint8_t (*)(const void *))(mm_base+0x342860))(unit);
    if(listed||!unit[0x10]||unit[VS_CHARACTER+10]!=1||!rv_u16(unit+0x148)||
       unit[VS_UNIT_SLOT]>=battle_capacity_unit_count())return listed;
    if(rv_rush&&rv_rush->reserve&&rv_rush->reserve(unit))return 1;
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return 0;
    const RvMember *m=rv_member(unit+VS_CHARACTER);
    return m&&(m->turn_flags&RV_WAVE)&&m->slot==unit[VS_UNIT_SLOT];
}
/* Only the leader's clock advances. Find followers in the supplied
 * battle, including forecast copies, by the saved roster relationship.
 * No pointers or extra timers survive an entry, rewind or suspend. */
static unsigned rv_wave_group(uint8_t *pool,RvMember *m,uint8_t **actors){
    unsigned i=(unsigned)(m-rv_pending.members),n=1;
    actors[0]=pool+m->slot*VS_UNIT_STRIDE;
    for(unsigned k=i;k<RV_PETS;k+=RV_PARTY){
        if(!rv_pet_joined(&rv_pending,k))continue;
        uint8_t *found=NULL;
        for(unsigned slot=0;slot<battle_capacity_unit_count();slot++){
            uint8_t *u=pool+slot*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
            if(u[VS_UNIT_SLOT]!=slot||!u[0x10]||ch[10]!=1||!rv_u16(u+0x148))continue;
            if(rv_pet_key(&rv_pending,ch)==k&&rv_partner(ch)==m){found=u;break;}
        }
        if(!found)return 0;
        actors[n++]=found;
    }
    return n;
}
static int ra_wave_zone(RaField *field,const RvMember *m,uint8_t *const *actors,
                        unsigned needed,uint32_t chosen[3],unsigned mode){
    const RvGroup *pool=ra_pool(mode);
    unsigned count=ra.n[mode];
    uint32_t seed=ra_seed(m,mode);
    uint8_t order[64];
    ra_order(order,count,&seed);
    for(unsigned i=0;i<count;i++){
        const RvGroup *g=pool+order[i];
        unsigned options=needed==3?g->pairs*2:needed==2?g->count-1:1;
        if(!options)continue;
        unsigned start=rv_next(&seed)%options;
        for(unsigned j=0;j<options;j++){
            unsigned cells[3],a=0;
            if(!ra_group(g,needed,(j+start)%options,cells))continue;
            for(;a<needed;a++){
                const uint8_t *ch=actors[a]+VS_CHARACTER;
                if(!ra_allowed(field,cells[a],ch[0x4b],g->step,mode==RA_LATE))break;
            }
            if(a==needed){
                for(a=0;a<needed;a++)chosen[a]=ra_xy(cells[a]);
                return 1;
            }
        }
    }
    return 0;
}
/* Plan the whole arrival before touching any actor. Never split a group
 * across different flanks, even when several original tiles are blocked. */
static int rv_wave_zone(uint8_t *battle,const uint8_t *pool,const RvMember *m,
                         unsigned needed,uint32_t chosen[3],const uint8_t *middle,unsigned interior_count){
    enum { LIMIT=RV_PLACES+RV_EXTRA_TILES };
    uint8_t tiles[2*LIMIT],*board=rv_ptr(battle+0x1b70);
    if(!board||!rv_width||!rv_height||!needed||needed>3)return 0;
    unsigned stage=rv_pending.stage,sig=rv_pending.signature;
    unsigned count;
    if(middle){
        count=interior_count;
        memcpy(tiles,middle,2*count);
    }else{
        count=rv_tiles(stage,sig,tiles);
        if(interior_count||needed>1)count+=rv_read_tiles(stage,sig,tiles+2*count,1);
    }
    uint32_t available[LIMIT];
    unsigned open=0;
    for(unsigned i=0;i<count;i++){
        unsigned x=tiles[2*i],y=tiles[2*i+1];
        uint32_t pos=x|(y<<16);
        if(x>=board[0x6000]||y>=board[0x6001]||rv_edge_distance(pos)==UINT32_MAX)continue;
        if(middle&&rv_edge_distance(pos)<2)continue;
        if(((void *(*)(void *,uint32_t))(mm_base+0x361c40))(battle,pos))continue;
        int occupied=0;
        for(unsigned j=0;j<open;j++)if(available[j]==pos)occupied=1;
        for(unsigned j=0;!occupied&&j<battle_capacity_unit_count();j++){
            const uint8_t *u=pool+j*VS_UNIT_STRIDE;
            if(!u[0x10]||u[VS_CHARACTER+10]==1)continue;
            if(rv_u32(u+0x14)==pos)occupied=1;
            /* Never materialise on top of a frontline unit or next to a
             * member of the player's army, even if they moved this turn. */
            if(middle&&rv_identity(u)&&rv_distance(rv_u32(u+0x14),pos)<2)occupied=1;
        }
        if(!occupied)available[open++]=pos;
    }
    if(open<needed)return 0;
    uint32_t best=UINT32_MAX,home=m->who.row[10]|((uint32_t)m->who.row[11]<<16);
    for(unsigned i=0;i<open;i++){
        uint32_t entry[3]={available[i]};
        if(!middle&&interior_count&&rv_edge_distance(entry[0])!=0)continue;
        unsigned score=middle?i:rv_edge_distance(entry[0])*128;
        if(!middle&&needed>1)score+=rv_distance(entry[0],home);
        unsigned n=1;
        while(n<needed){
            unsigned closest=5;
            for(unsigned j=0;j<open;j++){
                unsigned d=rv_distance(entry[0],available[j]);
                if(!d||d>=closest||(n==2&&entry[1]==available[j]))continue;
                closest=d;entry[n]=available[j];
            }
            if(closest>4)break;
            score+=closest*64;n++;
        }
        if(n==needed&&score<best){
            best=score;
            memcpy(chosen,entry,needed*sizeof *entry);
        }
    }
    return best!=UINT32_MAX;
}
static unsigned rv_wave_tiles(uint8_t *battle,const uint8_t *pool,const RvMember *m,
                              uint8_t *const *actors,unsigned needed,uint32_t chosen[3]){
    if(!needed||needed>3)return 0;
    /* Ninja and Kunoichi share job 11. Keep the travelling party together,
     * including a Ninja companion. Only the visual changes at a map edge. */
    int ninja=0;
    for(unsigned i=0;i<needed;i++){
        unsigned job=actors[i][VS_CHARACTER+0x49];
        if(job==11||job==91)ninja=1;
    }
    unsigned index=(unsigned)(m-rv_pending.members);
    if(index>=rv_pending.count)return 0;
    unsigned pref=rv_pending.plans[index].entrance;
    if(!pref)pref=rv_entry_preference(m,index);
    int inside=!!(pref&RV_PREF_INSIDE);
    unsigned style=(ninja||(pref&RV_PREF_SMOKE))?RV_SMOKE_IN:RV_TELEPORT_IN;
    if(ra_ready){
        RaField field;
        if(!ra_field(&field,battle,pool)||!ra.width)return 0;
        if(inside&&ra_wave_zone(&field,m,actors,needed,chosen,RA_INSIDE))return style;
        if(ra_wave_zone(&field,m,actors,needed,chosen,RA_EDGE)||
            (needed<3&&ra_wave_zone(&field,m,actors,needed,chosen,needed==2?RA_DUO:RA_SOLO)))
            return ninja?RV_SMOKE_IN:RV_EDGE_IN;
        if(!inside&&ra_wave_zone(&field,m,actors,needed,chosen,RA_INSIDE))return style;
        return ra_wave_zone(&field,m,actors,needed,chosen,RA_LATE)?style:0;
    }
    if(!ra_legacy())return 0;
    uint8_t middle[RV_EXTRA_TILES*2];
    unsigned count=rv_read_tiles(rv_pending.stage,rv_pending.signature,middle,2);
    /* Legacy INIs have no interior index. Keep their old nearest-flank
     * fallback. With both sets present, wait if neither fits the party. */
    int prefer_inside=count&&inside;
    if(prefer_inside&&rv_wave_zone(battle,pool,m,needed,chosen,middle,count))return style;
    if(rv_wave_zone(battle,pool,m,needed,chosen,NULL,count))return ninja?RV_SMOKE_IN:RV_EDGE_IN;
    if(count&&!prefer_inside&&rv_wave_zone(battle,pool,m,needed,chosen,middle,count))return style;
    return 0;
}
/* 36b9f0 also runs on prediction copies. Only touch the actor in the
 * supplied battle. Reproduce 36baa5..36baea with a verified entry tile
 * instead of borrowing or rewriting the six story reinforcement points.
 * The rest of the stock routine selects this actor and announces arrival. */
static uint8_t (*rv_lift_ready)(uint8_t *);
static uint8_t rv_ready_actor(uint8_t *unit,uint8_t *result,uint8_t *battle){
    uint8_t ready=rv_lift_ready?rv_lift_ready(unit):((uint8_t (*)(void *))(mm_base+0x33dd70))(unit);
    if(!ready||!rv_live||!rv_pending.arrived||rv_pending.settled)return ready;
    uint8_t *ch=unit+VS_CHARACTER;
    /* Wait for the native battlefield to be initialized, including its
     * outdoor effects. Never advance weather on the deployment preview. */
    if(rv_opening_calm&&rv_opening_calm<=rv_pending.count&&battle==rv_ptr(mm_base+0xd6ad30)&&
       !battle[0x2e4e]&&rv_actual(rv_primary(),unit)){
        unsigned i=rv_opening_calm-1;rv_opening_calm=0;
        rv_weather(battle,rv_pending.members+i,1);
    }
    if(rv_opening_storm&&rv_opening_storm<=rv_pending.count&&battle==rv_ptr(mm_base+0xd6ad30)&&
       !battle[0x2e4e]&&rv_actual(rv_primary(),unit)){
        unsigned i=rv_opening_storm-1;rv_opening_storm=0;
        rv_call_storm(battle,rv_pending.members+i);
    }
    if(ch[10]!=1)return ready;
    RvMember *m=rv_member(ch);
    if(!m){
        /* A faster companion must never claim an independent native
         * reinforcement point, even on a forecast with zero WT. */
        const RvMember *owner=rv_partner(ch);
        return owner&&(owner->turn_flags&RV_WAVE)?0:ready;
    }
    if(!(m->turn_flags&RV_WAVE))return ready;
    uint8_t *pool=rv_units(battle);
    if(!pool||m->slot>=battle_capacity_unit_count()||unit!=pool+m->slot*VS_UNIT_STRIDE||
       m->slot!=unit[VS_UNIT_SLOT])return ready;
    if(ch[0x16]){
        if((rv_rules.test||rv_trace_encounters)&&pool==rv_primary())
            rv_log("reserve turn skipped",rv_pending.stage,m->who.id,ch[0x16]);
        return ready; /* 36ba61 resets WT and 36baf6 spends the turn. */
    }
    uint8_t *actors[3];
    uint32_t points[3];
    unsigned n=rv_wave_group(pool,m,actors);
    unsigned style=rv_wave_tiles(battle,pool,m,actors,n,points);
    if(!style){
        /* Same short retry as the native no-space branch at 36ba85. */
        ((void (*)(void *))(mm_base+0x3351d0))(ch);
        if((rv_rules.test||rv_trace_encounters)&&pool==rv_primary())rv_log("entry blocked",rv_pending.stage,m->who.id,m->slot);
        return 0;
    }
    /* Position each follower before handing the leader back to the
     * native announcement. They keep their own WT and ordinary turns. */
    for(unsigned i=n;i--;){
        uint8_t *actor=actors[i];
        uint32_t pos=points[i];
        const uint8_t *vt=rv_ptr(actor);
        ((void (*)(void *,uint32_t))rv_ptr(vt))(actor,pos);
        unsigned facing=rv_face_army(pool,pos&65535u,pos>>16,m->who.row[12]);
        ((void (*)(void *,unsigned))rv_ptr(vt+8))(actor,facing);
        ((void (*)(void *,unsigned))(mm_base+0x335110))(actor+VS_CHARACTER,0);
        if(i&&pool==rv_primary()){
            uint8_t *partner=actor+VS_CHARACTER;
            unsigned k=rv_pet_key(&rv_pending,partner);
            if(k<RV_PETS&&rv_partner(partner)==m){
                EcProfile *career=rv_partner_profile(partner);
                int restored=career&&rv_restore_partner_roll(partner,career,ssk_skills(),es_slot_limit(partner));
                /* The constructor and final level pass can precede a
                 * restored skill bank. Recheck after activating the wave. */
                rv_mastery(partner,NULL,restored);
                rv_trace_partner("entered",partner,rv_pet_kind(&rv_pending,k));
            }
        }
        if((rv_rules.test||rv_trace_encounters)&&pool==rv_primary())
            rv_log(i?"companion entered (x + 100*y)":"reinforcement entered (x + 100*y)",
                   rv_pending.stage,m->who.id,(pos&65535u)+100u*(pos>>16));
    }
    /* WT advancement may use a different context. The live actor pool
     * determines whether the placement happened on the field. Only the
     * primary battle can consume it. Forecasts have a separate pool. */
    if(pool==rv_primary()&&ch[10]!=1&&rv_has(&m->who,RV_STORM)){
        rv_opening_calm=0;
        rv_call_storm(rv_ptr(mm_base+0xd6ad30),m);
    }
    if(pool==rv_primary()&&ch[10]!=1)rh_reveal((unsigned)(m-rv_pending.members),ch[0x4a]);
    if(style!=RV_EDGE_IN&&pool==rv_primary()){
        if(rv_trace_encounters&&battle!=rv_ptr(mm_base+0xd6ad30))
            rv_log("live placement outside turn context",rv_pending.stage,m->who.id,n);
        rv_capture_arrival(style,m,actors,n);
    }
    result[8]=1;
    return ready;
}
#endif
