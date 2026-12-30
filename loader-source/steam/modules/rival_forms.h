/* Legendary returns keep their RVL1 soldier ID. The original job stays in
 * former. The legend and the new template together identify the new body.
 * rv_form remains the native Stilling check for Skeletons and Ghosts only. */
static int rv_legal_body(unsigned tid,unsigned job){
    EsTable actors=es_table(0xd68340,84),jobs=es_table(0xd68338,144);
    if(!actors.rows||!jobs.rows||tid>=actors.count||job>=jobs.count)return 0;
    const uint8_t *a=actors.rows+actors.stride*tid;
    unsigned group=a[56];
    return !a[6]&&group<64&&(jobs.rows[job*jobs.stride+136+group/8]&(1u<<(group%8)));
}
static unsigned rv_instrument(unsigned level){
    EsTable gear=es_table(0xd68308,152),jobs=es_table(0xd68338,144);
    if(!gear.rows||!jobs.rows||jobs.count<=62)return 0;
    unsigned col=jobs.rows[62*jobs.stride+96],pick=0;
    if(col>=64)return 0;
    for(unsigned i=293;i<=298;i++){
        const uint8_t *r=rv_weapon_row(gear,i);
        if(r&&r[2]==16&&!r[80]&&!r[81]&&r[96]<=level&&ee_pool_member(r,i,level,1)&&
           (r[88+col/8]&(1u<<(col%8))))pick=i;
    }
    return pick;
}
static int rv_pumpkin_job(uint8_t *row,const RvPerson *p,unsigned job){
    if(!rv_legal_body(rv_u16(row+2),job))return 0;
    if(job==22)return row[6]==22;
    if(job!=8&&job!=62)return 0;
    unsigned skill=job==8?5:16;
    EsTable jobs=es_table(0xd68338,144),skills=ssk_skills();
    const uint8_t *prof=ssk_skill_row(skills,skill);
    unsigned group=jobs.rows[job*jobs.stride+83];
    if(!prof||prof[7]!=skill||16+group>=skills.stride||!prof[16+group]||
       prof[16+group]>p->last_level)return 0;
    if(job==62){
        uint16_t item=(uint16_t)rv_instrument(p->last_level);
        if(!item||!rv_book(job,p->last_level,258))return 0;
        memcpy(row+0x4a,&item,2);
        if(rv_weapon_row(es_table(0xd68308,152),item)[13]){
            uint16_t off=999;memcpy(row+0x4e,&off,2);
        }
    }
    /* Replace the Familiar's specials and spell profile. Keep its race,
     * voice and name bank. A singer receives only legal songs. */
    row[6]=(uint8_t)job;
    memset(row+0x22,0,40);row[0x22]=(uint8_t)skill;row[0x24]=1;
    memset(row+0x86,0,8);row[0x1b]=0;row[0x94]=job==8?8:113;
    return 1;
}
static int rv_transform(RvPerson *p,unsigned legend,unsigned pumpkinJob){
    if(!rv_legend_id(legend)||rv_legend_body(p)||!p->meetings||!p->last_level)return 0;
    unsigned tid=rv_base_body(rv_u16(p->row+2)),old=rv_original_job(p);
    if(legend==RV_ROOD){
        if(!rv_form(p)||p->last_fate!=RV_STILLED)return 0;
    }else if(tid<159||tid>166||(legend==RV_RING&&!(rv_role(old)&12)))return 0;
    RvPerson next=*p;
    if(!rv_offer(&next,&rv_rules,legend))return 0;
    const RvTrait *trait=rv_trait(legend);
    EsTable skills=ssk_skills();
    if(!trait||!skills.rows)return 0;
    for(unsigned j=0;j<3&&trait->skills[j];j++)
        if(!ssk_grantable(ssk_skill_row(skills,trait->skills[j])))return 0;
    unsigned kind=legend==RV_RING?RV_LICH:legend==RV_ROOD?RV_ANGEL:RV_PUMPKIN;
    uint8_t *row=next.row;
    if(!rv_donor(kind,row))return 0;
    if(kind==RV_PUMPKIN){
        if(rv_u16(row+2)<207||rv_u16(row+2)>210||row[6]!=22)return 0;
        row[2]=(uint8_t)(207+(tid-159)%4);
        if(!rv_pumpkin_job(row,p,pumpkinJob)&&!rv_pumpkin_job(row,p,22))return 0;
        next.last_fate=RV_HOLLOWED;
    }else{
        if(row[6]!=(kind==RV_LICH?17:18)||rv_u16(row+2)<159||rv_u16(row+2)>166)return 0;
        /* Human, Skeleton and Ghost have the same eight art variants. */
        row[2]=(uint8_t)(159+(tid-159)%8);
        next.last_fate=kind==RV_LICH?RV_UNBURIED:RV_REDEEMED;
    }
    rv_fit_row(row,p,p->row[10],p->row[11]);
    row[12]=p->row[12];row[0x9a]=1;row[0x1e]=0;row[0xc3]=0;
    next.former=(uint8_t)old;
    if(!rv_can_deploy(&next))return 0;
    uint16_t actor=0,sprite=0;
    vs_team_art(row,row[0x17],&actor,&sprite);
    if(!actor||!sprite)return 0;
    *p=next;
    if(rv_rules.test)rv_log("legendary return",rv_pending.stage,p->id,legend);
    return 1;
}
/* One roll per qualifying victory. A Dark spell and a caster can qualify
 * together. Give each story a distinct interval, with no second roll. */
static unsigned rv_rare_return(RvPerson *p,unsigned cause,uint32_t *seed){
    if(p->meetings<2||rv_legend_body(p))return 0;
    unsigned body=rv_form(p),tid=rv_base_body(rv_u16(p->row+2));
    if(!body&&(tid<159||tid>166))return 0;
    unsigned pumpkin=!body&&cause==RV_DARK?rv_rules.pumpkinChance:0;
    unsigned lich=!body&&(rv_role(p->row[6])&12)?rv_rules.lichChance:0;
    unsigned divine=body&&p->last_fate==RV_STILLED?rv_rules.divineChance:0;
    if(!pumpkin&&!lich&&!divine)return 0;
    unsigned roll=rv_next(seed)%100;
    unsigned legend=roll<pumpkin?RV_HOLLOW:roll<pumpkin+lich?RV_RING:roll<divine?RV_ROOD:0;
    if(!legend)return 0;
    unsigned job=22;
    if(legend==RV_HOLLOW){
        if(p->last_level>=41&&(rv_role(p->row[6])==8||rv_job(p)==15))job=62;
        else if(rv_role(p->row[6])==1)job=8;
    }
    return rv_transform(p,legend,job)?legend:0;
}

#ifdef RV_OFFLINE_FIXTURES
/* Private combined rehearsal. Only the specific old Tynemouth branch with
 * a Stilled Skeleton and the original living caster qualifies. All three
 * placements must succeed or the regular plan remains untouched. */
static void rv_forms_trial(const uint8_t *sheet,unsigned n,const uint8_t *tiles,unsigned nt){
    RvEncounter *e=&rv_pending;
    if(!rv_rules.test||!rv_rules.formsTest||e->stage!=220||!e->ready||e->count!=2||
       rv_cast.seq!=6||rv_rules.cast<3||rv_rules.extras<3||rv_rules.slots<6||rv_rules.points<12||
       nt<3||rv_space(sheet,battle_capacity_unit_count(),n)<3||rv_cast.cast[2].id||
       e->members[0].seat!=0||e->members[1].seat!=1)return;
    RvEncounter trial=*e;
    RvPerson *knight=&trial.members[0].who,*mage=&trial.members[1].who;
    if(rv_form(knight)!=RV_SKEL||knight->meetings!=6||mage->meetings!=5||
       mage->row[6]!=3||!rv_has(knight,45)||!rv_has(knight,83))return;
    if(!rv_transform(knight,RV_ROOD,0)||!rv_transform(mage,RV_RING,0))return;
    RvMember *third=trial.members+2;
    *third=(RvMember){.index=(uint8_t)(n+2),.seat=2,.slot=255};
    RvPerson *p=&third->who;
    *p=(RvPerson){.id=rv_cast.serial+1,.origin=220,.meetings=5,.personality=2,
                  .last_level=knight->last_level,.earned={8,14,29,65,25}};
    /* Leave the new generic's name to the native name generator. */
    p->row[2]=159;p->row[6]=8;p->row[0x17]=knight->row[0x17];
    p->row[10]=tiles[4];p->row[11]=tiles[5];
    if(!rv_transform(p,RV_HOLLOW,8)||p->row[6]!=8)return;
    trial.count=3;memset(trial.packs,0,sizeof trial.packs);
    *e=trial;
    rv_log("three legendary forms ready",e->stage,knight->id,trial.count);
}
#endif
