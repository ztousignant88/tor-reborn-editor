/* Item, expected native category, equipment position and two-handed flag. */
typedef struct { uint16_t id;uint8_t type,slot,two; } RvGear;
/* Weapon tiers use the live roll. The Winter Standard is a specific
 * four-piece Dragoon loadout and needs two free hands. */
static const RvGear rv_kits[120][4]={
    [90]={{459,24,3,0},{504,25,4,0},{527,27,5,0}},
    [91]={{525,27,5,0}},[92]={{526,27,5,0}},
    [119]={{459,24,3,0},{504,25,4,0},{527,27,5,0},{163,7,0,1}}
};
static int rv_has_kit(unsigned id){return id<120&&rv_kits[id][0].id;}
static int rv_kit(unsigned id,const RvPerson *p,uint8_t *out){
    if(id==RV_STEP)id=91;
    if(!rv_has_kit(id)||!p->last_level)return 0;
    if((id==90||id==119)&&p->row[6]!=10)return 0;
    if(id==119&&(p->last_level<50||rv_u16(p->row+0x4a)||rv_u16(p->row+0x4e)))return 0;
    EsTable gear=es_table(0xd68308,152),jobs=es_table(0xd68338,0x90);
    if(!gear.rows||!jobs.rows||p->row[6]>=jobs.count)return 0;
    unsigned col=jobs.rows[jobs.stride*p->row[6]+96];
    if(col>=64)return 0;
    for(unsigned j=0;j<4&&rv_kits[id][j].id;j++){
        const RvGear slot=rv_kits[id][j];
        if(slot.id>=gear.count||rv_u16(p->row+0x4a+4*slot.slot)==999)return 0;
        const uint8_t *item=gear.rows+gear.stride*slot.id;
        unsigned override=ee_override(slot.id);
        if((override&EE_HAS_ALLOWED)&&!(override&EE_ALLOW))return 0;
        if(item[2]!=slot.type||item[13]!=slot.two||item[80]||item[81]||item[96]>p->last_level||
            ee_minimum(item,slot.id)>p->last_level||!(item[88+col/8]&(1u<<(col%8))))return 0;
    }
    if(out){
        for(unsigned j=0;j<4&&rv_kits[id][j].id;j++){
            RvGear slot=rv_kits[id][j];
            memcpy(out+0x4a+slot.slot*4,&slot.id,2);
            if(slot.two){uint16_t empty=999;memcpy(out+0x4e,&empty,2);}
        }
    }
    return 1;
}
static unsigned rv_mark(unsigned id){
    switch(id){
    case RV_RENEWAL:return 33;
    case RV_NINJA:return 26; /* Leaping Monkey. Waterwalk uses the equipment check. */
    case RV_CAIRN:return 45;
    case RV_PILGRIM:return 76; /* Light Attuned */
    case RV_TIDE:return 38; /* Aquaveil, the status applied by skill 543. */
    case 16:return 26;
    case 29:return 45;
    case 30:return 47;
    case 31:return 51;
    case 32:return 53;
    case 57:return 35;
    case 58:return 36;
    case 59:return 49;
    case 60:return 43;
    case 61:return 55;
    case 62:return 57;
    case 102:return 34;
    case 107:return 23;
    case 97:return 69;
    case 98:return 68;
    case 99:return 67;
    case 100:return 63;
    case 101:return 62;
    case 103:return 39;
    case 104:return 41;
    default:return 0;
    }
}
/* Compare actual self-applied statuses, including those inside auto skills.
 * Other processes use the same argument byte for unrelated skill conditions.
 * An attack applying poison to its target must not count as a self buff. */
typedef struct { uint8_t id[8];unsigned count; } RvStatuses;
static void rv_self_statuses(RvStatuses *out,const uint8_t *skill,EsTable effects){
    if(!skill||skill[2]!=5||!effects.rows||effects.stride<180)return;
    unsigned effect=rv_u16(skill+4);
    if(!effect||effect>=effects.count)return;
    const uint8_t *e=effects.rows+effect*effects.stride;
    if(e[13]!=6)return; /* self */
    for(unsigned at=42;at<=94;at+=26)
        if(e[at]==18&&e[at+2]&&e[at+2]<89&&out->count<sizeof out->id)
            out->id[out->count++]=e[at+2];
}
static RvStatuses rv_direct_statuses(const RvPerson *p,unsigned id){
    RvStatuses out={0};
    unsigned first=rv_mark(id);
    if(first)out.id[out.count++]=(uint8_t)first;
    if(id==RV_NINJA)out.id[out.count++]=(uint8_t)rv_ninja_mark(p->id,p->origin);
    if(id==100||id==101)out.id[out.count++]=id==100?83:80;
    return out;
}
static RvStatuses rv_trait_statuses(const RvPerson *p,unsigned id,EsTable skills,EsTable effects){
    RvStatuses out=rv_direct_statuses(p,id);
    const RvTrait *t=rv_trait(id);
    if(t&&skills.rows)for(unsigned i=0;i<3&&t->skills[i];i++)
        rv_self_statuses(&out,ssk_skill_row(skills,t->skills[i]),effects);
    return out;
}
static int rv_status_clash(RvStatuses a,RvStatuses b){
    for(unsigned i=0;i<a.count;i++)for(unsigned j=0;j<b.count;j++){
        unsigned x=a.id[i],y=b.id[j];
        const uint8_t *one=starting_status_row(x),*two=starting_status_row(y);
        if(x==y||(one&&one[0x15+y]==1)||(two&&two[0x15+x]==1))return 1;
    }
    return 0;
}
static int rv_trait_clash(const RvPerson *p,RvStatuses next,EsTable skills,EsTable effects){
    if(!next.count)return 0;
    for(unsigned i=0;i<rv_count(p);i++)
        if(rv_status_clash(next,rv_trait_statuses(p,p->earned[i],skills,effects)))return 1;
    return 0;
}
static int rv_apply_mark(uint8_t *unit,unsigned id){
    if(!id||!rv_u16(unit+0x148))return 0;
    uint8_t *state=unit+0x1a8;
    if(starting_status_active(state,id))return 1;
    const uint8_t *row=starting_status_row(id);
    if(!row)return 0;
    for(unsigned j=1;j<89;j++)
        if(row[0x15+j]==1&&starting_status_active(state,j))return 0;
    ((uint8_t (*)(uint8_t *,unsigned,int,void *,void *))(mm_base+0x392d10))
        (state,id,row[6],unit,NULL);
    return starting_status_active(state,id);
}
static void rv_marks(uint8_t *unit,const RvPerson *p){
    /* Apply compatible traits before pinning shared native timers. Ordinary
     * casts, auto skills and test poison never pass through this list. */
    unsigned granted[2*RV_SLOTS],count=0;
    for(unsigned i=0;i<rv_count(p);i++){
        RvStatuses marks=rv_direct_statuses(p,p->earned[i]);
        for(unsigned k=0;k<marks.count;k++)
            if(rv_apply_mark(unit,marks.id[k]))granted[count++]=marks.id[k];
    }
    for(unsigned i=0;i<count;i++)
        starting_status_pin(unit+0x1a8,granted[i],starting_status_row(granted[i]));
}
