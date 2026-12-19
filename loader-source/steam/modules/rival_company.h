/* A roster roll is provisional until victory. Select the family first,
 * then the class. Adding classes must never buy a family more chances. */
#ifndef TOR_RIVAL_COMPANY_H
#define TOR_RIVAL_COMPANY_H
static unsigned rv_undead_family(unsigned kind){
    if(rv_living(kind))return 3;
    unsigned family=rv_partner_kind(kind);
    return family==RV_SKEL?1:family==RV_GHOST?2:0;
}
static unsigned rv_dead_partner(uint32_t *seed,unsigned except){
    unsigned family=1+rv_next(seed)%(except?2:3);
    if(except&&family>=except)family++;
    if(family==1)return RV_BONE_WARRIOR+rv_next(seed)%4;
    if(family==2)return RV_SPIRIT_WIZARD+rv_next(seed)%2;
    /* One entry per career, including the four nonhuman careers. */
    return RV_Z_GUARD_WARRIOR+rv_next(seed)%(RV_Z_JUGGERNAUT-RV_Z_GUARD_WARRIOR+1);
}
static unsigned rv_base_beast(unsigned kind){
    switch(kind){
    case RV_HIPPOGRYPH:return RV_GRYPHON;
    case RV_RUKH:case RV_BASILISK:return RV_COCKATRICE;
    case RV_KRAKEN:case RV_DAGON:return RV_OCTOPUS;
    case RV_SPRIGGAN:return RV_CYCLOPS;
    default:return 0;
    }
}
static unsigned rv_better_beast(unsigned first,uint32_t *seed){
    switch(first){
    case RV_GRYPHON:return RV_HIPPOGRYPH;
    case RV_COCKATRICE:return rv_roll(seed,50)?RV_RUKH:RV_BASILISK;
    case RV_OCTOPUS:return rv_roll(seed,50)?RV_KRAKEN:RV_DAGON;
    case RV_CYCLOPS:return RV_SPRIGGAN;
    default:return 0;
    }
}
static unsigned rv_raised_kind(unsigned kind){
    if(!kind)return 0;
    for(unsigned i=RV_Z_GUARD_WARRIOR;i<=RV_LAST_ALLY;i++)
        if(rv_living(i)==kind)return i;
    return 0;
}
/* A cleared actor without a witnessed loss can still be the same named
 * partner. Never roll another identity for a spent oath. */
static int rv_same_partner(unsigned kind,unsigned outcome,unsigned name){
    return outcome==RV_TOGETHER||(rv_mortal_kin(kind)&&outcome==RV_MISSING&&name>1);
}
static void rv_order_bonds(RvPerson *p,RvSecond *other){
    if(!rv_mortal_kin(p->ally)||rv_same_partner(p->ally,p->bond,p->ally_name)||
       !other->kind||rv_mortal_kin(other->kind))return;
    /* The planner needs a first ally to field a second. Keep the spent
     * oath in the other slot so neither it nor its seat can be rerolled. */
    RvSecond oath={.kind=p->ally,.state=p->bond,.name=p->ally_name};
    p->ally=other->kind;p->bond=other->state;p->ally_name=other->name;
    if(rv_has(p,RV_SADDLE))p->saddle^=1;
    *other=oath;
}
/* Both seats belong to the company. Keep the surviving soldiers and
 * replace losses within their own family. Never convert a living follower. */
static unsigned rv_company_trait(const RvPerson *p){
    for(unsigned k=0;k<RV_SLOTS;k++){
        unsigned id=p->earned[k];
        if(rv_company_id(id))return id;
    }
    return 0;
}
static int rv_company_accepts(unsigned id,unsigned kind){
    if(!kind)return 1;
    if(id==RV_PACT)return rv_templar(kind);
    if(id==RV_PACKMASTER)return kind==RV_GRYPHON||(kind>=RV_COCKATRICE&&kind<=RV_SPRIGGAN);
    if(id==RV_DRAGONMASTER)return kind==RV_DRAGON||(kind>=RV_HYDRA&&kind<=RV_DARK_DRAGON);
    if(id==RV_GOLEMMASTER)return kind>=RV_CLAY&&kind<=RV_BALDUR;
    if(id==RV_GENERAL)return kind==RV_GUARD_WARRIOR||kind==RV_GUARD_ARCHER;
    return kind>=RV_GUARD_WARRIOR&&kind<=RV_GUARD_NECROMANCER;
}
static unsigned rv_replacement(const RvPerson *p,const RvRules *r,unsigned kind,
                               unsigned outcome,unsigned name,unsigned slot){
    if(rv_same_partner(kind,outcome,name))return kind;
    if(rv_mortal_kin(kind))return 0;
    if(kind==RV_SHADE)return RV_SHADE;
    if(kind==RV_LICH)return RV_SKEL;
    if(kind==RV_ANGEL)return RV_FAERIE;
    if(rv_company_trait(p))return kind;
    if(rv_base_beast(kind))return rv_base_beast(kind);
    /* No second resurrection. A new recruit in the same role can replace
     * a zombie. Necromancers replenish their undead retinue instead. */
    if(rv_living(kind)){
        if((p->row[6]==16||p->row[6]==17)&&kind<=RV_Z_JUGGERNAUT)return kind;
        return rv_living(kind);
    }
    if(r->catalog<2||outcome!=RV_SLAIN)return kind;
    /* Stable for this loss across map previews, retries and skipped visits.
     * Recruitment and an unresolved disappearance never qualify. */
    uint32_t seed=p->id*0x85ebca6bu^p->last*0x165667b1u^name*0xb5297a4du^
                  (slot+1)*0x27d4eb2du^kind;
    if((p->row[6]==14||rv_original_job(p)==14)&&rv_roll(&seed,r->beastUpgrade)){
        unsigned rare=rv_better_beast(kind,&seed);
        if(rare)return rare;
    }
    if(rv_has(p,RV_SADDLE)&&p->saddle==slot&&rv_partner_kind(kind)==RV_GRYPHON)return kind;
    if(name>1&&rv_roll(&seed,r->raiseCompanion)){
        unsigned raised=rv_raised_kind(kind);
        if(raised)return raised;
    }
    return kind;
}
static unsigned rv_beast_pick(uint32_t *seed){
    static const uint8_t beasts[]={RV_GRYPHON,RV_COCKATRICE,RV_OCTOPUS,RV_CYCLOPS};
    return beasts[rv_next(seed)%4];
}
static unsigned rv_dragon_pick(uint32_t *seed,unsigned level){
    if(level>=25&&rv_roll(seed,10))return RV_HYDRA;
    return RV_CLOUD_DRAGON+rv_next(seed)%8;
}
static unsigned rv_comrade(unsigned job,uint32_t *seed){
    unsigned a,b;
    switch(job){
    case 2:case 13:a=RV_GUARD_ARCHER;b=RV_VARTAN;break;
    case 3:case 4:a=RV_GUARD_KNIGHT;b=RV_HOPLITE;break;
    case 5:case 58:a=RV_VARTAN;b=RV_GUARD_CLERIC;break;
    case 6:a=RV_GUARD_CLERIC;b=RV_GUARD_ARCHER;break;
    case 7:a=RV_GUARD_TERROR_KNIGHT;b=RV_JUGGERNAUT;break;
    case 8:case 20:a=RV_JUGGERNAUT;b=RV_GUARD_SWORDMASTER;break;
    case 9:a=RV_GUARD_SWORDMASTER;b=RV_GUARD_NINJA;break;
    case 10:a=RV_GUARD_DRAGOON;b=RV_GUARD_ARCHER;break;
    case 11:case 12:a=RV_GUARD_NINJA;b=RV_GUARD_ROGUE;break;
    case 19:case 21:a=RV_HOPLITE;b=RV_MATRIARCH;break;
    default:a=RV_GUARD_KNIGHT;b=RV_GUARD_CLERIC;break;
    }
    return rv_roll(seed,50)?a:b;
}
static unsigned rv_company_pick(unsigned job,unsigned level,uint32_t *seed){
    if(job==11&&rv_roll(seed,33))return RV_COCKATRICE;
    if(job==7&&level>=25&&rv_roll(seed,12))return RV_HYDRA;
    return rv_comrade(job,seed);
}
#endif
