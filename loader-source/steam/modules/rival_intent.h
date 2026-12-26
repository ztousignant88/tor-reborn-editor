/* 3c7297 scores a single legal target before the game caches its gain
 * and loss for this action. AI+ runs inside 3c5020. Never modify a unit,
 * command, other candidate, random stream or the real allegiance. */
static unsigned rv_ai_seen[RV_PARTY];
/* A bounded, test-only comparison of the same spell across candidates.
 * Gain and loss are planner utility, not predicted HP damage. */
typedef struct { unsigned actor,turn,effect,slot; int base,adjusted,loss; } RvComparison;
static RvComparison rv_comparison[128];
static unsigned rv_comparisons;
static void rv_compare_spell(unsigned id,const uint8_t *actor,const uint8_t *target,
                             const uint8_t *cmd,int base,int gain,int loss){
    if(!cmd||cmd[0]!=3||rv_comparisons>=128)return;
    RvComparison v={id,actor[0x1df],rv_u16(cmd+6),target[VS_UNIT_SLOT],base,gain,loss};
    for(unsigned j=0;j<rv_comparisons;j++)
        if(!memcmp(rv_comparison+j,&v,sizeof v))return;
    rv_comparison[rv_comparisons++]=v;
    char line[200];
    snprintf(line,sizeof line,"Rivals: spell score soldier %u, turn %u, effect %u, slot %u, template %u, gain %d -> %d, loss %d.\r\n",
             id,v.turn,v.effect,v.slot,rv_u16(target+VS_CHARACTER),base,gain,loss);
    mm_log(line);
}
static const char *rv_safe_name(const char *name){
    if(!name||!*name)return NULL;
    for(unsigned i=0;i<=18;i++){
        unsigned c=(unsigned char)name[i];
        if(!c)return name;
        if(c<32||c==0xef||c=='%'||c=='\n')return NULL;
    }
    return NULL;
}
static const char *rv_mark_name(const RvPursuit *p){
    const uint8_t *u=rv_find_mark(rv_primary(),p->goal.mark);
    return u?rv_safe_name(vs_native_name(u+VS_CHARACTER)):NULL;
}
/* Help can still identify a downed mark. Keep this separate from AI
 * target selection, which requires a living opponent on the field. */
static const char *rv_contract_label(const RvPursuit *p,char *out,size_t n){
    if(p->fulfilled)return "fulfilled";
    RvPursuit preview=*p;
    const uint8_t *pool=rv_primary();
    rv_contract(&preview,pool);
    unsigned key=preview.goal.mark;
    if(!preview.assigned||!key)return "awaiting a target";
    const char *name=rv_mark_name(&preview);
    if(name)return name;
    const char *status="absent";
    if(pool)for(unsigned i=0;i<battle_capacity_unit_count();i++){
        const uint8_t *u=pool+i*VS_UNIT_STRIDE;
        if(u[VS_UNIT_SLOT]!=i||rv_identity(u)!=key)continue;
        if(!rv_u16(u+0x148))status="down";
        if(u[0x10])name=rv_safe_name(vs_native_name(u+VS_CHARACTER));
        break;
    }
    /* The party slot survives removal of the combat actor. Verify its
     * template and serial before asking Reborn for the localized name. */
    unsigned slot=key==1?0:(key>>24)-1u;
    if(!name&&slot<100){
        const uint8_t *party=mm_base+0xed3960,*row=party+0x1acf8+slot*0x7e0;
        if(row[0]&&rv_u16(row+0x40)==(key&65535u)&&
           (key==1||(rv_u16(row+0x44)*37u&255u)==((key>>16)&255u)))
            name=rv_safe_name(((const char *(*)(const void *,unsigned))(mm_base+0x31e550))(party,slot));
    }
    if(!name)return "target unavailable";
    if(rv_find_mark(pool,key))return name;
    snprintf(out,n,"%s (%s)",name,status);
    return out;
}
static void rv_goal_label(const RvPursuit *p,char *out,size_t n){
    const RvMemory *a=&p->goal;
    *out=0;
    if(a->mode==RV_MAD)snprintf(out,n,"Madness");
    if(a->mode==RV_HUNT){
        char mark[40];
        snprintf(out,n,"Contract: %s",rv_contract_label(p,mark,sizeof mark));
    }
    if(a->mode==RV_GRUDGE){
        const char *name=a->mark?rv_mark_name(p):NULL;
        snprintf(out,n,"Vendetta: %s",name?name:"foe absent");
    }
    if(a->fear){
        size_t used=strlen(out);
        snprintf(out+used,n-used,"%sFears %s",used?" / ":"",rv_fear_name(a->fear));
    }
}
static int rv_mad_target(const uint8_t *actor,const uint8_t *target){
    if(actor==target||target[VS_UNIT_SLOT]==actor[VS_UNIT_SLOT]||
       target[0x188]!=2||target[VS_CHARACTER+8]!=2||target[VS_CHARACTER+9]>=50||
       !target[0x10]||!rv_u16(target+0x148)||target[VS_CHARACTER+10])return 0;
    /* Only unprotected generics, never leaders, guests, other rivals,
     * their companions or a scripted ally. */
    const uint8_t *ch=target+VS_CHARACTER;
    if(rv_member(ch)||rv_pet_key(&rv_pending,ch)<RV_PETS)return 0;
    const uint8_t *row=((const uint8_t *(*)(const uint8_t *))(mm_base+0x333c00))(ch);
    return row&&rv_u16(row+2)==rv_u16(ch)&&rv_ordinary(row)&&!row[8]&&!row[9];
}
static int rv_mad_opening(const RvPursuit *p,const uint8_t *actor){
    return p->goal.mode==RV_MAD&&!p->event&&actor[0x1df]<=2&&rv_feud_trial()&&rv_cast.seq==7;
}
/* A bond is identified by its actual joined entry. A fresh beast in
 * the other slot and a recruited former ally are never valid substitutes. */
static const uint8_t *rv_protected_beast(const RvEncounter *e,const RvMember *m){
    if(!rv_has(&m->who,RV_SADDLE)||!e->arrived||e->settled)return NULL;
    unsigned i=(unsigned)(m-e->members),k=i+m->who.saddle*RV_PARTY;
    if(i>=e->count||!rv_pet_joined(e,k))return NULL;
    unsigned kind=rv_pet_kind(e,k);
    if(rv_linked(kind)||rv_living(kind)||rv_partner_kind(kind)!=RV_GRYPHON)return NULL;
    const RvPack *pack=e->packs+i;
    unsigned flags=m->who.saddle?pack->second.state:pack->flags;
    if(flags&(RV_PET_SENT|RV_PET_LEFT|RV_PET_LOST|RV_REACTED))return NULL;
    const uint8_t *pool=rv_primary();
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=rv_field_unit(pool,j);
        if(u&&u[0x188]==2&&u[VS_CHARACTER+8]==2&&rv_pet_key(e,u+VS_CHARACTER)==k)return u;
    }
    return NULL;
}
static unsigned rv_support_priority(const RvMember *m,const uint8_t *target,const uint8_t *cmd){
    if(!cmd||!rv_u16(target+0x148)||target[0x188]!=2||
       (m->turn_flags&(RV_RUN|RV_STONE|RV_LEFT|RV_SENT))||
       (!rv_has(&m->who,RV_SADDLE)&&!rv_has(&m->who,RV_PILGRIM)))return 0;
    unsigned id=rv_u16(cmd+6);
    EsTable fx=es_table(0xd68348,180);
    if(!id||!fx.rows||id>=fx.count)return 0;
    const uint8_t *a=fx.rows+id*fx.stride;
    unsigned hp=rv_u16(target+0x148),max=rv_u16(target+VS_CHARACTER+0x12e);
    int heal=0,buff=0;
    for(unsigned at=42;at<=94;at+=26){
        /* Heal and Major Heal have a separate damage branch against undead.
         * Only raise an already positive native score on the healing branch. */
        if(a[at]==1&&!(at==68&&a[42]==2&&id>=140&&id<=146))return 0;
        if(a[at]==2&&hp<max)heal=1;
        if(a[at]==18&&a[at+2]&&a[at+2]<89&&!starting_status_active(target+VS_CONDITIONS,a[at+2]))buff=1;
    }
    const uint8_t *pet=rv_protected_beast(&rv_pending,m);
    if(pet&&target[VS_UNIT_SLOT]==pet[VS_UNIT_SLOT]&&target[VS_CHARACTER+9]==pet[VS_CHARACTER+9])
        return heal?(hp*2<max?12:6):buff?4:0;
    if(heal&&rv_has(&m->who,RV_PILGRIM))return hp*2<max?6:3;
    return 0;
}
/* 3c5e50 adds the third output of each scored effect before its lethal
 * check at 3c5efa. Observe that same damage, never the utility score.
 * Scope it to the original target's contiguous effect list. A counter or
 * secondary simulation can reuse the context and restart the list. */
typedef struct {
    const uint8_t *ctx;
    const void *record;
    uintptr_t next;
    int64_t damage;
    int done;
} RvForecast;
static _Thread_local RvForecast *rv_forecast;
static int *rv_score_blow(uint8_t *ctx,int *out,void *record,const uint8_t *effect){
    typedef int *(*ScoreBlow)(uint8_t *,int *,void *,const uint8_t *);
    int *ret=((ScoreBlow)(mm_base+0x3c6450))(ctx,out,record,effect);
    RvForecast *f=rv_forecast;
    if(f&&!f->done&&f->ctx==ctx&&f->record==record){
        if(out[1]<0){f->damage=0;f->done=1;}
        else if(f->next&&f->next!=(uintptr_t)effect)f->done=1;
        else{
            f->damage+=out[2];
            f->next=(uintptr_t)effect+0x88;
        }
    }
    return ret;
}
static int *rv_score_rival(uint8_t *ctx,int *out,void *record){
    typedef int *(*Score)(uint8_t *,int *,void *);
    Score native=(Score)(mm_base+0x3c5020);
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return native(ctx,out,record);
    const uint8_t *actor,*target,*cmd;
    memcpy(&actor,ctx+0x30,sizeof actor);memcpy(&target,ctx+0x38,sizeof target);
    memcpy(&cmd,ctx+0x28,sizeof cmd);
    if(!actor||!target||actor==target||actor[0x188]!=2||
       (rv_u16(actor+VS_CONDITIONS)&(psp_owns_planner?0x1e0:0x20)))return native(ctx,out,record);
    const RvMember *m=rv_member(actor+VS_CHARACTER);
    if(!m||m->slot!=actor[VS_UNIT_SLOT]||m->slot>=battle_capacity_unit_count())return native(ctx,out,record);
    unsigned i=(unsigned)(m-rv_pending.members);
    /* 3c2190 makes one paired weapon action (byte 1 set at 3c21f4)
     * when the engine accepts Double Attack. Sample the actual AI list,
     * without substituting a new action or altering its score. */
    if(rv_trace_encounters&&cmd&&cmd[0]==WEAPON_ACTION&&rv_pair_trait(rv_weapon_trait(&m->who))){
        unsigned paired=cmd[1]==1,flag=paired?0x20:0x10;
        if(!(rv_duel_trace[i]&flag)){
            rv_duel_trace[i]|=(uint8_t)flag;
            rv_log(paired?"Rival AI evaluating Double Attack":"Rival AI evaluating single strike",
                   rv_pending.stage,m->who.id,rv_u16(cmd+2));
        }
    }
    const RvPursuit *p=rv_pending.plans+i;
    const RvMemory *a=&p->goal;
    if(!p->fulfilled&&rv_u32(ctx+0x40)==0){
        unsigned priority=rv_support_priority(m,target,cmd);
        if(priority){
            int *ret=native(ctx,out,record);
            if(out[0]>0&&out[0]<0x1ffffff&&out[1]>=0)out[0]*=(int)priority;
            return ret;
        }
    }
    int witch=rv_has(&m->who,RV_WITCH_HUNTER)&&target[0x188]==1&&
        (rv_role(target[VS_CHARACTER+0x49])&12);
    /* Hunting a mark and madness keep their own target priorities. A fear
     * is still respected below. Type 5 is an item, never a direct strike. */
    int reap=cmd&&cmd[0]>=WEAPON_ACTION&&cmd[0]<=4&&a->mode==RV_CALM&&rv_has(&m->who,RV_REAPER);
    if((!a->mode&&!a->fear&&!witch&&!reap)||p->fulfilled||a->owner!=m->who.id)return native(ctx,out,record);
    unsigned relation=rv_u32(ctx+0x40);
    uint32_t seed=rv_pending.signature^a->owner*0x9e3779b9u^actor[0x1df]*0x85ebca6bu^
                  target[VS_UNIT_SLOT]*0x27d4eb2du;
    /* 2f7050 skips action 1 entirely. Use the same weapon action as
     * archer_range.c. Don't change the scoring of items, spells or skills. */
    int mad=relation==0&&a->mode==RV_MAD&&cmd&&cmd[0]==WEAPON_ACTION&&
            rv_mad_target(actor,target)&&(rv_mad_opening(p,actor)||rv_next(&seed)%100<45);
    if(!mad&&(relation!=1||target[0x188]!=1||!rv_u16(target+0x148)))return native(ctx,out,record);
    /* Treat the chosen friendly as hostile only for this simulated strike.
     * The local relation belongs to this target and this scorer call. */
    if(mad)ctx[0x40]=1;
    RvForecast prediction={.ctx=ctx,.record=record};
    RvForecast *previous=rv_forecast;
    if(reap)rv_forecast=&prediction;
    int *ret=native(ctx,out,record);
    if(reap)rv_forecast=previous;
    if(mad)ctx[0x40]=0;
    if(mad&&rv_rules.test&&!(rv_ai_seen[i]&32)){
        rv_ai_seen[i]|=32;
        rv_log("Madness weapon forecast against ally",rv_pending.stage,m->who.id,target[VS_UNIT_SLOT]);
    }
    int trace=rv_rules.test&&a->mode==RV_GRUDGE&&cmd&&cmd[0]==3;
    if(out[0]<=0||out[1]<0||out[0]>0x1ffffff){
        if(trace)rv_compare_spell(m->who.id,actor,target,cmd,out[0],out[0],out[1]);
        return ret;
    }
    unsigned percent=100,flag=0;
    if(mad){percent=480;flag=1;}
    else if(a->fear&&rv_tribe(target)==a->fear){percent=7;flag=2;}
    else if(a->mode==RV_MAD){percent=55+rv_next(&seed)%171;flag=4;}
    else if(a->mark&&rv_identity(target)==a->mark){percent=a->mode==RV_HUNT?950:480;flag=8;}
    else if(reap&&prediction.damage>=rv_u16(target+0x148)){
        /* Stronger preference when the entire 25% recovery fits. Keep
         * native losses, including friendly fire and counterattacks. */
        unsigned hp=rv_u16(actor+0x148),max=rv_u16(actor+VS_CHARACTER+0x12e);
        percent=max&&hp*4<=max*3?600:400;flag=128;
    }
    else if(witch&&relation==1){percent=400;flag=64;}
    int base=out[0];
    if(flag)out[0]=(int)(((int64_t)base*percent+50)/100);
    if(trace)rv_compare_spell(m->who.id,actor,target,cmd,base,out[0],out[1]);
    if(!flag)return ret;
    if(flag==128){
        if(rv_trace_encounters&&!(rv_ai_seen[i]&flag)){
            rv_ai_seen[i]|=flag;
            char line[192];
            snprintf(line,sizeof line,"Rivals: Reaper %u, lethal candidate vs slot %u, action %u, forecast %d vs %u HP, gain %d -> %d, loss %d.\r\n",
                m->who.id,target[VS_UNIT_SLOT],cmd[0],(int)prediction.damage,rv_u16(target+0x148),base,out[0],out[1]);
            mm_log(line);
        }
        return ret;
    }
    if(rv_rules.test&&!(rv_ai_seen[i]&flag)){
        rv_ai_seen[i]|=flag;
        char line[192];
        snprintf(line,sizeof line,"Rivals: AI candidate soldier %u, %s, slot %u, template %u, gain %d -> %d, loss %d.\r\n",
            m->who.id,mad?"friendly strike":flag==2?"fear":flag==4?"madness":flag==64?"caster":"mark",
            target[VS_UNIT_SLOT],rv_u16(target+VS_CHARACTER),base,out[0],out[1]);
        mm_log(line);
    }
    return ret;
}
/* A challenge of Rush can make a whole side look for something of its own. */
static int *rv_score_target(uint8_t *ctx,int *out,void *record){
    const uint8_t *actor,*target,*cmd;
    memcpy(&actor,ctx+0x30,sizeof actor);memcpy(&target,ctx+0x38,sizeof target);
    memcpy(&cmd,ctx+0x28,sizeof cmd);
    if(!rv_rush||!actor||!target||!cmd||actor==target||rv_u32(ctx+0x40)!=1||!rv_rush->scores(actor))
        return rv_score_rival(ctx,out,record);
    RvForecast prediction={.ctx=ctx,.record=record};
    RvForecast *previous=rv_forecast;
    rv_forecast=&prediction;
    int *ret=rv_score_rival(ctx,out,record);
    rv_forecast=previous;
    if(out[0]<=0||out[1]<0||out[0]>0x1ffffff)return ret;
    unsigned percent=rv_rush->score(actor,target,cmd,prediction.damage>=rv_u16(target+0x148));
    int64_t gain=((int64_t)out[0]*percent+50)/100;
    out[0]=gain>0x1fffffe?0x1fffffe:(int)gain;
    return ret;
}
/* 2f6900 walks the engine's reachable tiles. 3cea20 stores the thinking
 * combatant at +8. 3ceb50 returns that tile's gain/loss pair. Keep the
 * engine's terrain, route, danger and occupied-tile checks intact. */
static unsigned rv_range(uint32_t a,uint32_t b){
    int x=(int)(a&65535)-(int)(b&65535),y=(int)(a>>16)-(int)(b>>16);
    return (unsigned)((x<0?-x:x)+(y<0?-y:y));
}
static int *rv_position(uint8_t *ctx,int *out,const uint32_t *position){
    int *ret=((int *(*)(uint8_t *,int *,const uint32_t *))(mm_base+0x3ceb50))(ctx,out,position);
    if(!rv_live||!rv_pending.arrived||rv_pending.settled||out[1]<0||out[1]>0x1ffffff||out[0]<0||
       out[0]>0x1ffffff||(*position&0xffe0ffe0u))return ret;
    const uint8_t *u;
    memcpy(&u,ctx+8,sizeof u);
    if(!u||u[0x188]!=2||(rv_u16(u+VS_CONDITIONS)&(psp_owns_planner?0x1e0:0x20)))return ret;
    const RvMember *m=rv_member(u+VS_CHARACTER);
    if(!m||u[VS_UNIT_SLOT]!=m->slot||m->slot>=battle_capacity_unit_count())return ret;
    unsigned i=(unsigned)(m-rv_pending.members);
    const RvPursuit *p=rv_pending.plans+i;
    const RvMemory *a=&p->goal;
    const uint8_t *pet=rv_protected_beast(&rv_pending,m);
    if(pet&&!p->fulfilled&&!(m->turn_flags&(RV_RUN|RV_STONE|RV_LEFT|RV_SENT))){
        unsigned d=rv_range(*position,rv_u32(pet+0x14));
        if(d<=2)out[0]+=d==1?8500:6000;
        else if(d<64)out[1]+=(int)(d-2)*1200;
    }
    /* Reward holding a contested tile, never camping far from the fight.
     * Compare to the live actor, since the planner moves a simulated copy. */
    if(rv_has(&m->who,RV_IMMOVABLE)&&!a->fear&&a->mode==RV_CALM&&
       !(m->turn_flags&(RV_RUN|RV_STONE|RV_LEFT|RV_SENT))){
        const uint8_t *field=rv_primary();
        const uint8_t *real=field?rv_field_unit(field,m->slot):NULL;
        if(real&&rv_u32(real+0x14)==*position){
            for(unsigned j=0;j<battle_capacity_unit_count();j++){
                const uint8_t *enemy=rv_field_unit(field,j);
                if(enemy&&enemy[0x188]==1&&rv_range(*position,rv_u32(enemy+0x14))==1){
                    out[0]+=6000;break;
                }
            }
        }
    }
    int opening=rv_mad_opening(p,u);
    if((!a->mark&&!a->fear&&!opening)||p->fulfilled||m->who.id!=a->owner)return ret;
    const uint8_t *pool=rv_primary();
    const uint8_t *actor=rv_field_unit(pool,m->slot);
    if(!actor||!rv_matches(m,actor+VS_CHARACTER))return ret;
    const uint8_t *foe=rv_find_mark(pool,a->mark);
    /* Only in the controlled rematch, encourage an opening approach to
     * a nearby soldier. The game still has to find a legal strike. */
    if(opening){
        unsigned nearest=7;
        for(unsigned j=0;j<battle_capacity_unit_count();j++){
            const uint8_t *other=rv_field_unit(pool,j);
            if(!other||other[0x188]!=2)continue;
            unsigned d=rv_range(rv_u32(actor+0x14),rv_u32(other+0x14));
            if(d<nearest&&rv_mad_target(actor,other)){nearest=d;foe=other;}
        }
    }
    unsigned bonus=0;
    if(foe&&(!a->fear||rv_tribe(foe)!=a->fear)){
        unsigned aim=rv_u32(foe+0x14),from=rv_range(rv_u32(actor+0x14),aim),to=rv_range(*position,aim);
        /* Leave room for an archer's minimum range and a caster's back line. */
        unsigned reach=rv_role(m->who.row[6])==1?1:4;
        if(to<reach)to=reach;
        if(from>to&&from<64)bonus=(from-to)*(a->mode==RV_HUNT?6000u:3500u);
    }
    if(a->fear){
        unsigned closest=6;
        for(unsigned j=0;j<battle_capacity_unit_count();j++){
            const uint8_t *other=rv_field_unit(pool,j);
            if(!other||!rv_identity(other))continue;
            unsigned d=rv_range(*position,rv_u32(other+0x14));
            if(d<closest&&rv_tribe(other)==a->fear)closest=d;
        }
        if(closest<6)out[1]+=(int)((6-closest)*2400u);
    }
    out[0]+=(int)bonus;
    if(rv_rules.test&&bonus&&!(rv_ai_seen[i]&16)){
        rv_ai_seen[i]|=16;
        rv_log("pursuit move scored",rv_pending.stage,m->who.id,bonus);
    }
    return ret;
}
