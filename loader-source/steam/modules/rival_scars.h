/* Encounter-only evidence and one saved award. RVL1 keeps its old sizes.
 * Only actual commands, never equipment held by a spellcaster, identify a
 * weapon. Finisher schools use the effective proficiency table. */
static unsigned rv_attack_family(const RvCastScope *cmd,int *finisher){
    *finisher=0;
    if(!cmd->path)return 0;
    if(cmd->action==WEAPON_ACTION){
        const uint8_t *r=rv_weapon_row(es_table(0xd68308,152),cmd->id);
        return r?r[2]:0;
    }
    EsTable fx=es_table(0xd68348,180),skills=ssk_skills();
    unsigned id=cmd->action==3?cmd->id:cmd->effect;
    if(!id||id>=fx.count||!fx.rows||!skills.rows)return 0;
    const uint8_t *effect=fx.rows+id*fx.stride;
    unsigned school=effect[2];
    if(school<22||effect[0x82]>40)return 0;
    for(unsigned k=1;k<=21&&k<skills.count;k++){
        const uint8_t *s=skills.rows+k*skills.stride;
        if(s[6]==school&&s[7]&&s[7]<=21){*finisher=1;return s[7];}
    }
    return 0;
}
static int rv_take_scar(RvPerson *p,unsigned cause,unsigned pet,uint32_t *seed){
    if(rv_form(p)||rv_legend_body(p))return 0;
    RvPerson next=*p;
    unsigned id=0,chance=0;
    if(pet&&pet<=2&&!rv_has(p,RV_SADDLE)&&rv_rules.saddleChance){
        id=RV_SADDLE;chance=rv_rules.saddleChance;next.saddle=pet-1;
    }else switch(cause){
    case RV_FIRE:id=RV_EMBER;chance=rv_rules.fireChance;break;
    case RV_EARTH:id=RV_CAIRN;chance=rv_rules.earthChance;break;
    case RV_LIGHTNING:id=RV_LODESTAR;chance=rv_rules.lightningChance;break;
    case RV_ICE_SPELL:id=RV_ICE;chance=rv_rules.iceChance;break;
    case RV_LIGHT:
        id=RV_PILGRIM;chance=rv_rules.lightChance;
        if(!chance||!rv_best_book(p->row[6],p->last_level,140))return 0;
        next.row[0x98]=7;
        break;
    case RV_CHASM:{
        id=RV_STEP;chance=rv_rules.stepChance;
        EsTable people=es_table(0xd68340,84),jobs=es_table(0xd68338,144);
        unsigned tid=rv_u16(p->row+2),job=p->row[6];
        if(!chance||!people.rows||tid>=people.count||!jobs.rows||job>=jobs.count)return 0;
        unsigned base=people.rows[tid*people.stride+0x30];
        if(!base)base=jobs.rows[job*jobs.stride+0x4e];
        if(base>MM_MOVE_SLOW||rv_u16(p->row+0x5e)||!rv_kit(id,p,NULL))return 0;
        break;
    }
    default:
        if(cause<=RV_FINISH_BASE||cause>RV_LAST_CAUSE)return 0;
        id=RV_WOUND;chance=rv_rules.woundChance;next.wound=cause-RV_FINISH_BASE;
    }
    next.last_fate=(uint8_t)(RV_SCORCHED+id-RV_EMBER);
    if(!chance||!rv_offer(&next,&rv_rules,id)||!rv_roll(seed,chance))return 0;
    *p=next;
    return 1;
}
/* Native auto iterator contains fourteen 6-byte records and a count at
 * +54. Raise the chance only for the Pilgrim's own equipped Blessing. */
static void rv_bless(uint8_t *it,const RvPerson *p){
    unsigned n=rv_u32(it+0x54);
    if(n>14)return;
    for(unsigned i=0;i<n;i++){
        uint8_t *entry=it+i*6;
        unsigned id=rv_u16(entry+2);
        if(entry[0]==4&&((id==639&&rv_has(p,RV_PILGRIM))||
                         (id==767&&rv_has(p,RV_ICE)))){
            uint16_t guaranteed=100;
            memcpy(entry+4,&guaranteed,2);
        }
    }
}
static int rv_resisted_damage(const RvPerson *p,unsigned family,int amount){
    if(amount<=0||!family||!rv_has(p,RV_WOUND)||family!=p->wound)return amount;
    return (int)(((int64_t)amount*75+50)/100);
}
/* The battle holds its own intensity at +1a08. Follow the native change
 * at 3628a6..36292e. Never write the world map weather or locked stages. */
static int rv_outdoors(void){return rv_u32(mm_base+0xf22408)!=2;}
static void rv_weather(uint8_t *battle,const RvMember *m,uint8_t grade){
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e]||!rv_outdoors())return;
    const uint8_t *stage=rv_ptr(mm_base+0xe8f9c8);
    if(!stage||!mm_readable(stage,0x24)||stage[0x23]==1||battle[0x1a08]>5)return;
    battle[0x1a08]=grade;
    if(mm_base[0xf2240d]!=grade)
        ((uint8_t (*)(void *,unsigned,int))(mm_base+0x3219f0))(mm_base+0xf22408,grade,0);
    if(rv_trace_encounters)rv_log(grade==5?"Stormcaller weather":"Rehearsal clear skies",rv_pending.stage,m->who.id,grade);
}
static void rv_call_storm(uint8_t *battle,const RvMember *m){
    rv_weather(battle,m,5);
}
static int rv_alone(const uint8_t *actor){
    const uint8_t *pool=rv_primary();
    unsigned at=rv_u32(actor+0x14);
    if(!pool||(at&0xffe0ffe0u))return 0;
    for(unsigned i=0;i<battle_capacity_unit_count();i++){
        if(i==actor[VS_UNIT_SLOT])continue;
        const uint8_t *u=rv_field_unit(pool,i);
        if(u&&u[0x188]==actor[0x188]&&rv_range(at,rv_u32(u+0x14))==1)return 0;
    }
    return 1;
}
static int rv_duel_state(const RvMember *m){
    const uint8_t *u=rv_field_unit(rv_primary(),m->slot);
    return u&&rv_member(u+VS_CHARACTER)==m?rv_alone(u):-1;
}
/* The same calculation runs during attack previews, AI evaluation and
 * resolution. Sample each direction and state only once per encounter. */
static void rv_trace_duel(const RvMember *m,int dealt,int alone,int from,int to){
    if(!rv_trace_encounters)return;
    unsigned i=(unsigned)(m-rv_pending.members),bit=1u<<(2*dealt+alone);
    if(i>=RV_PARTY||(rv_duel_trace[i]&bit))return;
    rv_duel_trace[i]|=(uint8_t)bit;
    char msg[164];
    snprintf(msg,sizeof msg,"Rivals: Duelist, soldier %u, bonus %s, damage %s %d -> %d before other hit modifiers (includes previews).\r\n",
             m->who.id,alone?"on":"off",dealt?"dealt":"taken",from,to);
    mm_log(msg);
}
static int rv_legend_damage(const uint8_t *actor,const uint8_t *target,int amount){
    if(!actor||actor[0x188]==target[0x188])return amount;
    const RvMember *att=rv_member(actor+VS_CHARACTER),*def=rv_member(target+VS_CHARACTER);
    int boost=0;
    if(att&&rv_has(&att->who,RV_STORM)){
        const uint8_t *b=rv_ptr(mm_base+0xd6ad30);
        boost=b&&rv_outdoors()&&b[0x1a08]>=4&&b[0x1a08]<=5;
    }
    int duel=att&&rv_has(&att->who,RV_DUELIST);
    int alone=duel&&rv_alone(actor),before=amount;
    if(boost||alone)amount=(int)(((int64_t)amount*125+50)/100);
    if(duel)rv_trace_duel(att,1,alone,before,amount);
    if(def&&rv_has(&def->who,RV_DUELIST)){
        int isolated=rv_alone(target);
        before=amount;
        if(isolated)amount=(int)(((int64_t)amount*75+50)/100);
        rv_trace_duel(def,0,isolated,before,amount);
    }
    return amount;
}
/* Steam 1.0.8.0 dispatches HP damage (kind 1) at 44efb3. Its call at
 * 44d52c computes the hit before 44d531..44d59a populate the result and
 * HP delta used by the forecast, floating number and actual HP playback.
 * Match copied units by encounter identity so the two timelines agree.
 * This leaves PSP Sneak Attack's inner formula call at 451ccd intact. */
static int rv_hit_value(void *work,const uint8_t *actor,const uint8_t *target,
                        const uint8_t *block,const uint8_t *attack,uintptr_t extra){
    typedef int (*Value)(void *,const uint8_t *,const uint8_t *,const uint8_t *,const uint8_t *,uintptr_t);
    int raw=((Value)(mm_base+0x451c40))(work,actor,target,block,attack,extra);
    if(raw>0&&rv_rush&&actor&&target&&attack&&block&&block[0]==1&&actor!=target)
        raw=rv_rush->hit(actor,target,attack+0x10,raw);
    if(raw<=0||!rv_live||!rv_pending.arrived||rv_pending.settled||!target||!attack||
       !block||block[0]!=1||actor==target)return raw;
    raw=rv_legend_damage(actor,target,raw);
    const RvMember *m=rv_trait_source(target+VS_CHARACTER);
    if(!m||!m->who.wound||!rv_has(&m->who,RV_WOUND))return raw;
    const RvCastScope cmd=rv_spell_scope(attack+0x10,1);
    int finisher;
    unsigned family=rv_attack_family(&cmd,&finisher);
    if(!family)return raw;
    int amount=rv_resisted_damage(&m->who,family,raw);
    if(rv_trace_encounters&&family<=21&&!(rv_wound_trace&(1u<<family))){
        rv_wound_trace|=1u<<family;
        char msg[192];
        snprintf(msg,sizeof msg,"Rivals: Old Wound, soldier %u, learned %u, incoming %u, finisher %d, damage %d -> %d before other hit modifiers.\r\n",
                 m->who.id,(unsigned)m->who.wound,family,finisher,raw,amount);
        mm_log(msg);
    }
    return amount;
}
static int rv_return_status(uint8_t *unit,unsigned id,int duration,uint8_t *source){
    uint8_t *state=unit+VS_CONDITIONS;
    if(!rv_u16(unit+0x148)||starting_status_active(state,id))return 0;
    const uint8_t *row=starting_status_row(id);
    if(!row)return 0;
    for(unsigned j=1;j<89;j++)
        if(row[0x15+j]==1&&starting_status_active(state,j))return 0;
    ((uint8_t (*)(uint8_t *,unsigned,int,void *,void *))(mm_base+0x392d10))
        (state,id,duration>0?duration:row[6],unit,source);
    return starting_status_active(state,id);
}
static unsigned rv_chill_roll(const uint8_t *u,unsigned skill,unsigned rate){
    /* These secondary effects use a separate roll. The usual matching
     * resistance support reduces its chance, and Proof bars it. */
    for(unsigned i=0;i<es_slot_limit(u+VS_CHARACTER);i++){
        const uint8_t *s=loadout_skill_at(u+VS_CHARACTER,i);
        if(s&&rv_u16(s)==skill)return rate/2;
    }
    return rate;
}
static void rv_after_blow(uint8_t *target,uint8_t *actor,unsigned family){
    if(actor==target)return;
    unsigned a=actor[VS_UNIT_SLOT],b=target[VS_UNIT_SLOT];
    if(a>=62||b>=62)return;
    uint32_t seed=rv_cast.seed^rv_pending.signature^(a+1)*0x85ebca6bu^(b+1)*0x9e3779b9u^
            actor[0x1df]*0x27d4eb2du^rv_spell.effect*0x165667b1u^rv_spell.id;
    if((!family&&rv_spell.cause!=RV_LIGHTNING)||!rv_u16(target+0x148)||
        (rv_spell.stunned&(UINT64_C(1)<<b)))return;
    const RvMember *m=rv_trait_source(actor+VS_CHARACTER);
    if(!m||!rv_has(&m->who,RV_LODESTAR))return;
    rv_spell.stunned|=UINT64_C(1)<<b;
    if((family&&starting_status_active(actor+VS_CONDITIONS,68))||
       !rv_roll(&seed,rv_chill_roll(target,43,25)))return;
    rv_return_status(target,9,0,actor);
}
/* Skill-condition table 39. Index 49 normally starts with two blocks.
 * The live unit's four condition IDs at +25e have individual counters
 * in the following four bytes, preserved by the game's own saves. */
enum { RV_BANK=0x25e, RV_TOWER=49, RV_BLESS=9 };
static void rv_proc_limit(uint8_t *bank,unsigned id){
    if(id==RV_TOWER)for(unsigned j=0;j<4;j++)if(bank[j]==RV_TOWER)bank[4+j]=1;
}
static void rv_seed_proc(uint8_t *unit,const RvPerson *p){
    uint8_t *bank=unit+RV_BANK;
    if(rv_has(p,RV_ICE)){
        ((void (*)(uint8_t *,unsigned,unsigned))(mm_base+0x353fb0))(bank,RV_TOWER,1);
        rv_proc_limit(bank,RV_TOWER);
    }
    if(rv_has(p,RV_PILGRIM))
        ((void (*)(uint8_t *,unsigned,unsigned))(mm_base+0x353fb0))(bank,RV_BLESS,1);
}
static RvMember *rv_proc_owner(uint8_t *bank){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return NULL;
    uint8_t *unit=bank-RV_BANK;
    if(!rv_actual(rv_primary(),unit))return NULL;
    uint8_t *battle=rv_ptr(unit+0x728);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e])return NULL;
    return rv_trait_source(unit+VS_CHARACTER);
}
static void rv_grant_proc(uint8_t *bank,unsigned id,unsigned rank){
    ((void (*)(uint8_t *,unsigned,unsigned))(mm_base+0x353fb0))(bank,id,rank);
    if((uint8_t)id==RV_TOWER){
        const RvMember *m=rv_proc_owner(bank);
        if(m&&rv_has(&m->who,RV_ICE))rv_proc_limit(bank,RV_TOWER);
    }
}
static void rv_spend_proc(uint8_t *bank,unsigned id,uint8_t *attacker){
    const RvMember *m=(uint8_t)id==RV_TOWER?rv_proc_owner(bank):NULL;
    int shell=0;
    if(m&&rv_has(&m->who,RV_ICE)){
        for(unsigned j=0;j<4;j++)if(bank[j]==RV_TOWER&&bank[4+j])shell=1;
        rv_proc_limit(bank,RV_TOWER);
    }
    ((void (*)(uint8_t *,unsigned))(mm_base+0x354170))(bank,id);
    if(!shell||!rv_actual(rv_primary(),attacker)||attacker==bank-RV_BANK)return;
    int finisher;
    unsigned family=rv_attack_family(&rv_spell,&finisher);
    if(!family||family>=17)return;
    uint32_t seed=rv_cast.seed^rv_pending.signature^(m->who.id*0x85ebca6bu)^
                  attacker[VS_UNIT_SLOT]^attacker[0x1df]*0x27d4eb2du;
    if(rv_roll(&seed,rv_chill_roll(attacker,48,100)))
        rv_return_status(attacker,24,100,bank-RV_BANK);
}
static void rv_consume_cast(uint8_t *bank,unsigned id){
    if((uint8_t)id==RV_BLESS){
        const RvMember *m=rv_proc_owner(bank);
        if(m&&rv_has(&m->who,RV_PILGRIM))return;
    }
    ((void (*)(uint8_t *,unsigned))(mm_base+0x354130))(bank,id);
}
/* The two native fall landings charge HP without an attacker. No
 * inference from a missing actor, retreat or ordinary terrain damage. */
static _Thread_local const uint8_t *rv_landing;
static void *rv_land(uint8_t *unit,void *result,int amount,void *source){
    const uint8_t *old=rv_landing;
    rv_landing=unit;
    void *out=((void *(*)(uint8_t *,void *,int,void *))(mm_base+0x341eb0))(unit,result,amount,source);
    rv_landing=old;
    return out;
}
