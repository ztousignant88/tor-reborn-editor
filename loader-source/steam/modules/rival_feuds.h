/* Per-soldier memories are independent of equipment, bodies and trait slots.
 * Never use a tactical slot or a translated name as a persistent target. */
static uint32_t rv_identity(const uint8_t *unit){
    const uint8_t *ch=unit+VS_CHARACTER;
    unsigned tid=rv_u16(ch);
    if(ch[0x50]!=1||ch[0x51]>=100||!tid)return 0;
    if(tid==1)return 1; /* protagonist, including a renamed Denam */
    /* Army index plus template and serial fingerprint. The army index
     * survives formation order and class changes. Guard a vacated seat. */
    return ((uint32_t)(ch[0x51]+1)<<24)|((rv_u16(ch+4)*37u&255u)<<16)|tid;
}
static unsigned rv_tribe(const uint8_t *unit){
    EsTable people=es_table(0xd68340,84);
    unsigned tid=rv_u16(unit+VS_CHARACTER);
    if(!tid||!people.rows||tid>=people.count)return 0;
    unsigned type=people.rows[tid*people.stride+2];
    return type<=9?type:0;
}
static const char *rv_fear_name(unsigned id){
    static const char *names[]={"","humans","beasts","reptiles","dragons","divine foes",
                                "umbra","faeries","phantoms","golems"};
    return id<=9?names[id]:"";
}
static const uint8_t *rv_field_unit(const uint8_t *pool,unsigned slot){
    if(!pool||slot>=battle_capacity_unit_count())return NULL;
    const uint8_t *u=pool+slot*VS_UNIT_STRIDE;
    return u[VS_UNIT_SLOT]==slot&&u[0x10]&&!u[VS_CHARACTER+10]&&rv_u16(u+0x148)?u:NULL;
}
static const uint8_t *rv_find_mark(const uint8_t *pool,uint32_t key){
    if(!key)return NULL;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=rv_field_unit(pool,j);
        if(u&&rv_identity(u)==key)return u;
    }
    return NULL;
}
static int rv_actual(const uint8_t *pool,const uint8_t *u){
    uintptr_t d=(uintptr_t)u-(uintptr_t)pool;
    return pool&&u&&d<(size_t)battle_capacity_unit_count()*VS_UNIT_STRIDE&&
           !(d%VS_UNIT_STRIDE)&&u[VS_UNIT_SLOT]==d/VS_UNIT_STRIDE;
}
/* Slot 27 branch. The three saved soldiers return as themselves, and the
 * original slot 24 rehearsal remains replayable. No fabricated killer. */
static int rv_feud_trial(void){
    RvEncounter *e=&rv_pending;
    return rv_rules.test&&rv_rules.formsTest&&e->stage==220&&e->count==3&&rv_cast.seq>=7&&
        rv_legend_body(&e->members[0].who)==RV_ROOD&&rv_legend_body(&e->members[1].who)==RV_RING&&
        rv_legend_body(&e->members[2].who)==RV_HOLLOW&&e->members[2].who.origin==220;
}
static void rv_rematch(const uint8_t *sheet,unsigned n,const uint8_t *tiles,unsigned nt){
    RvEncounter *e=&rv_pending;
    if(!rv_rules.test||!rv_rules.formsTest||rv_cast.seq<7||e->stage!=220||!e->ready||
       e->count!=2||nt<3||rv_rules.cast<3||rv_rules.extras<3||n>47||
       rv_space(sheet,battle_capacity_unit_count(),n)<3||e->members[0].seat!=0||
       e->members[1].seat!=1||rv_legend_body(&e->members[0].who)!=RV_ROOD||
       rv_legend_body(&e->members[1].who)!=RV_RING)return;
    const RvPerson *third=&rv_cast.cast[2];
    if(!third->id||third->origin!=220||rv_legend_body(third)!=RV_HOLLOW||!rv_can_deploy(third))return;
    e->members[2]=(RvMember){.who=*third,.index=(uint8_t)(n+2),.seat=2,.slot=255};
    e->members[2].who.row[10]=tiles[4];e->members[2].who.row[11]=tiles[5];
    e->count=3;memset(e->packs,0,sizeof e->packs);
}
static void rv_open_feuds(void){
    for(unsigned i=0;i<rv_pending.count;i++){
        const RvMember *m=rv_pending.members+i;
        RvMemory a=rv_cast.memory[m->seat];
        if(a.owner!=m->who.id)a=(RvMemory){.owner=m->who.id};
        if(rv_feud_trial()&&rv_cast.seq==7){
            a.mode=i==0?RV_GRUDGE:i==1?RV_HUNT:RV_MAD;
            a.mark=i==0?1:0;
        }
        rv_pending.plans[i].goal=a;
    }
}
/* Assign once from real deployed members. A downed mark cannot be
 * silently replaced. Prefer Deneb for the controlled replay only. */
static void rv_contract(RvPursuit *p,const uint8_t *pool){
    if(p->assigned||p->goal.mode!=RV_HUNT||p->fulfilled||!pool)return;
    if(rv_find_mark(pool,p->goal.mark)){p->assigned=1;return;}
    unsigned best=0,chosen=0;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=rv_field_unit(pool,j);
        if(!u)continue;
        unsigned key=rv_identity(u);
        if(!key)continue;
        unsigned score=key==1?1:70000u-rv_u16(u+VS_CHARACTER+0x12e);
        if(rv_feud_trial()&&rv_cast.seq==7&&(key&65535u)==13)score=100000;
        if(score>best){chosen=key;best=score;}
    }
    if(chosen){p->goal.mark=chosen;p->assigned=1;}
}
static void rv_bind_feuds(const uint8_t *pool){
    for(unsigned i=0;i<rv_pending.count;i++){
        RvPursuit *p=rv_pending.plans+i;
        rv_contract(p,pool);
        if((rv_rules.test||rv_trace_encounters)&&p->goal.mode){
            char text[168];
            snprintf(text,sizeof text,"Rivals: motive %u, soldier %u, mark template %u, fear %u, completed %u.\r\n",
                p->goal.mode,p->goal.owner,p->goal.mark&65535u,p->goal.fear,p->fulfilled);
            mm_log(text);
        }
    }
}
/* Damage forecasts run on copies. Neither the source nor the target may
 * be a copy. Indirect KOs carry no guessed credit. */
static void rv_witness(uint8_t *ch,const uint8_t *source,int lost){
    const uint8_t *pool=rv_primary();
    const uint8_t *target=ch-VS_CHARACTER;
    if(!rv_actual(pool,target)||!rv_actual(pool,source)||target==source)return;
    RvMember *m=rv_member(source+VS_CHARACTER);
    if(m&&m->slot==source[VS_UNIT_SLOT]&&rv_rules.test&&rv_pending.plans[m-rv_pending.members].goal.mode){
        RvPursuit *p=rv_pending.plans+(m-rv_pending.members);
        if(p->goal.mode==RV_MAD&&target[0x188]==2&&lost>0&&!p->event)p->event=RV_LASHED;
        char line[176];
        snprintf(line,sizeof line,"Rivals: resolved hit, soldier %u, %s, slot %u, template %u, lost %d, HP %u, spell effect %u.\r\n",
            m->who.id,target[0x188]==2?"own side":p->goal.mark&&p->goal.mark==rv_identity(target)?"mark":"other",
            target[VS_UNIT_SLOT],rv_u16(ch),lost,rv_u16(ch+0x10),rv_spell.effect);
        mm_log(line);
    }
    if(rv_u16(ch+0x10))return;
    RvMember *victim=rv_member(ch);
    uint32_t key=rv_identity(source);
    if(rh_enabled&&ch[8]==2){
        unsigned k=rv_pet_key(&rv_pending,ch);
        unsigned index=victim&&victim->slot==target[VS_UNIT_SLOT]?
            (unsigned)(victim-rv_pending.members):RV_PARTY+k;
        if(index<RV_PLACES){
            RhBlow *blow=rh_pending.blows+index;
            *blow=(RhBlow){.key=key};
            if(key)rh_copy(blow->name,sizeof blow->name,vs_native_name(source+VS_CHARACTER));
        }
    }
    if(victim&&victim->slot==target[VS_UNIT_SLOT]&&key){
        RvPursuit *p=rv_pending.plans+(victim-rv_pending.members);
        p->bane=key;p->tribe=(uint8_t)rv_tribe(source);
        if(rv_rules.test)rv_log("defeated by template",rv_pending.stage,victim->who.id,key&65535u);
    }
    if(!m||m->slot!=source[VS_UNIT_SLOT]||!(key=rv_identity(target)))return;
    RvPursuit *p=rv_pending.plans+(m-rv_pending.members);
    if(p->goal.mark!=key||p->fulfilled||p->goal.mode!=RV_HUNT)return;
    if(rv_u16(source+VS_CONDITIONS)&(psp_owns_planner?0x1e0:0x20))return;
    p->fulfilled=1;
    if(rh_enabled){
        RhBlow *mark=rh_pending.marks+(m-rv_pending.members);
        mark->key=key;
        rh_copy(mark->name,sizeof mark->name,vs_native_name(ch));
    }
    rv_log("contract fulfilled",rv_pending.stage,m->who.id,key&65535u);
}
/* At victory, evolve only the survivors. A separate, reproducible draw
 * avoids moving the equipment, growth and encounter random stream. */
static void rv_memory_for(unsigned seat,const RvPerson *who,const RvPursuit *plan,int fell){
    RvMemory a=plan->goal;
    if(a.owner!=who->id)a=(RvMemory){.owner=who->id};
    uint32_t seed=rv_cast.seed^(who->id*0x9e3779b9u)^(rv_cast.seq*0x846ca68bu);
    if(plan->fulfilled){
        if(a.claims<255)a.claims++;
        a.mark=0; /* a new contract on the next visit */
    }
    if(fell&&plan->bane){
        a.foe=plan->bane;
        if(a.losses<255)a.losses++;
        if(plan->tribe>=2&&rv_roll(&seed,rv_rules.fearChance))a.fear=plan->tribe;
        if(a.mode==RV_CALM){
            if(rv_roll(&seed,rv_rules.madnessChance))a.mode=RV_MAD;
            else if(rv_roll(&seed,rv_rules.assassinChance))a.mode=RV_HUNT;
            else if(rv_roll(&seed,rv_rules.grudgeChance))a.mode=RV_GRUDGE;
        }
        if(a.mode==RV_GRUDGE||(a.mode==RV_HUNT&&!plan->fulfilled))a.mark=a.foe;
        if(a.fear&&a.fear==plan->tribe&&a.mode==RV_GRUDGE)a.mark=1;
        if(rv_rules.test)rv_log("remembered attacker",rv_pending.stage,who->id,a.foe&65535u);
    }
    rv_cast.memory[seat]=a;
}
static void rv_remember(unsigned i,const RvPerson *who,int fell){
    rv_memory_for(rv_pending.members[i].seat,who,rv_pending.plans+i,fell);
}
