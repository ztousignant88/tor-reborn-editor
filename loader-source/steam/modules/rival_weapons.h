/* Weapon traits act on the generated combatant. Never put a fixed weapon
 * in a saved rival's entry or change the character's actual level. */
#ifndef TOR_RIVAL_WEAPONS_H
#define TOR_RIVAL_WEAPONS_H
#include <limits.h>
/* Zero for an unchanged loadout, otherwise the hand we improved plus one. */
static _Thread_local int rv_armed;

static const uint8_t *rv_weapon_row(EsTable gear,unsigned id){
    if(!id||!gear.rows||gear.stride<152||id>=gear.count||id>=EQUIPMENT_FIRST+EQUIPMENT_COUNT||
       (id>=EQUIPMENT_FIRST&&!equipment_has_added_definition((uint16_t)id)))return NULL;
    const uint8_t *row=gear.rows+gear.stride*id;
    return row[2]&&row[2]<=21?row:NULL;
}
static unsigned rv_weapon_trait(const RvPerson *p){
    for(unsigned i=0;i<rv_count(p);i++)if(rv_group(p->earned[i])==45)return p->earned[i];
    return 0;
}
static int rv_weapon_tier(const RvPerson *p){
    unsigned id=rv_weapon_trait(p);
    return id==RV_SMITH||(id>=45&&id<=48)||(id>=93&&id<=96);
}
/* A ranged unit may carry a dagger in the other hand. Prefer the weapon
 * matching the role, then its actual proficiency, then the main hand. */
static int rv_weapon_hand(const uint8_t *ch,EsTable gear){
    EsTable skills=ssk_skills();
    int best=-1,score=-1;
    unsigned role=rv_role(ch[0x49]);
    for(int h=0;h<2;h++){
        const uint8_t *r=rv_weapon_row(gear,rv_u16(ch+0x54+2*h));
        if(!r)continue;
        unsigned kind=r[2];
        int rank=0;
        for(unsigned j=0;j<es_slot_limit(ch);j++){
            const uint8_t *rec=loadout_skill_at(ch,j);
            const uint8_t *s=rec?ssk_skill_row(skills,rv_u16(rec)):NULL;
            if(s&&s[7]==kind)rank=2;
        }
        if((role==2&&kind>=17)||((role&12)&&(kind==12||kind==15)))rank+=4;
        if(rank>score){score=rank;best=h;}
    }
    return best;
}
static int rv_magic_weapon(const uint8_t *row){
    return row[2]==15||(row[2]==12&&row[25]<=1);
}
static int rv_weapon_score(const uint8_t *row,unsigned job){
    if(!rv_magic_weapon(row))return row[25];
    int intel=(int8_t)row[34],mind=(int8_t)row[35];
    return 8*(rv_role(job)==8?mind:intel)+2*(intel+mind)+row[28]+12*(int8_t)row[132];
}
static int rv_stronger(const uint8_t *old,const uint8_t *r,unsigned job){
    if(r[2]!=old[2]||r[13]!=old[13]||r[25]<old[25]||rv_magic_weapon(old)!=rv_magic_weapon(r))return 0;
    if(r[7]<old[7]||r[8]>old[8]||(int8_t)r[132]<(int8_t)old[132])return 0;
    if(rv_magic_weapon(old)){
        unsigned stat=rv_role(job)==8?35:34;
        if((int8_t)r[stat]<(int8_t)old[stat])return 0;
    }
    return rv_weapon_score(r,job)>rv_weapon_score(old,job);
}
static int rv_legal_gear(const uint8_t *ch,const uint8_t *r,unsigned id,unsigned hand,unsigned limit){
    if(id==385||(id>=610&&id<=685)||r[80]||r[81]||!ee_pool_member(r,id,(int)limit,1))return 0;
    EsTable jobs=es_table(0xd68338,0x90);
    if(!jobs.rows||ch[0x49]>=jobs.count)return 0;
    const uint8_t *job=jobs.rows+jobs.stride*ch[0x49];
    if(job[96]>=64)return 0;
    /* Same native slot/class/sex test used by the enemy auto-loadout. */
    const struct { const uint8_t *ch;const void *pool;uint32_t slot,flags;const uint8_t *job; }
        req={ch,NULL,hand,0,job};
    return ((uint8_t (*)(const void *,const uint8_t *,uint16_t))(mm_base+0x4446c0))(&req,r,(uint16_t)id);
}
/* A single generated armor slot. Keep scripted equipment, exclusions,
 * unique gear, set pieces and empty slots intact. Score before writing. */
static int rv_armor(const uint8_t *ch,const RvPerson *p,unsigned trait,uint8_t *out){
    if(!ch||!ch[0x4a]||(trait!=41&&trait!=43&&trait!=44&&trait!=89&&trait!=RV_SMITH))return 0;
    EsTable gear=es_table(0xd68308,152);
    if(!gear.rows||gear.stride<152)return 0;
    unsigned chosen=0,slot=0;
    int high=INT_MIN;
    for(unsigned s=2;s<=5;s++){
        unsigned old=rv_u16(ch+0x54+2*s);
        if(!old||old>=gear.count||old>=610||rv_u16(p->row+0x4a+s*4))continue;
        const uint8_t *a=gear.rows+old*gear.stride;
        if(a[2]<23||a[2]>28||a[80]||a[81]||a[119])continue;
        for(unsigned k=1;k<gear.count&&k<610;k++){
            const uint8_t *b=gear.rows+k*gear.stride;
            if(k==old||b[2]!=a[2]||b[96]>ch[0x4a]||b[80]||b[81])continue;
            int def=(int)b[26]-a[26],weight=(int)b[38]-a[38],value;
            if(trait==RV_SMITH){
                if(!b[14]||def<=0||b[96]<a[96])continue;
                value=def*100-weight;
            }else if(trait==41){
                if(a[14]||!b[14]||k!=old+1||a[96]!=b[96]||def<=0)continue;
                value=def;
            }else if(trait==89){
                /* Repeatable high-end helms, mail, coats, robes and sleeves.
                 * Prefer matching elemental armor within the same grade. */
                if(!(k==437||k==438||k==459||(k>=461&&k<=484)||k==504)||def<=0)continue;
                value=def*10+(k>=461&&k<=484&&1+(k-461)%8==ch[0x4d]?5:0);
            }else if(trait==43){
                if(weight>=0||def < -4||b[96]+10<a[96])continue;
                value=def-10*weight;
            }else{
                if(def<=0||weight<=0||b[96]<a[96])continue;
                value=10*def-weight;
            }
            if(value>high&&rv_legal_gear(ch,b,k,s,ch[0x4a])){
                high=value;chosen=k;slot=s;
            }
        }
    }
    if(chosen&&out){
        uint16_t id=(uint16_t)chosen;
        memcpy(out+0x54+2*slot,&id,2);
    }
    return chosen!=0;
}
static unsigned rv_best_weapon(const uint8_t *ch,EsTable gear,unsigned hand,unsigned steps){
    unsigned current=rv_u16(ch+0x54+2*hand);
    const uint8_t *old=rv_weapon_row(gear,current);
    if(!old||!ch[0x4a]||old[80]||old[81])return 0;
    unsigned cap=ch[0x4a]+5*steps;
    if(cap>50)cap=50;
    /* Start from the highest permitted gear tier that beats the roll.
     * Never step backwards in equipment level just to gain a point of ATK.
     * Within the top tier, take one or two distinct stronger grades. */
    unsigned first=0,second=0,best=0,tier=ee_minimum(old,current);
    int low=INT_MAX,next=INT_MAX,top=INT_MIN;
    for(unsigned id=1;id<gear.count&&id<EQUIPMENT_FIRST+EQUIPMENT_COUNT;id++){
        const uint8_t *r=rv_weapon_row(gear,id);
        if(!r||!rv_stronger(old,r,ch[0x49]))continue;
        unsigned level=ee_minimum(r,id);
        if(level<tier||!rv_legal_gear(ch,r,id,hand,cap))continue;
        if(level>tier){
            tier=level;first=second=best=0;low=next=INT_MAX;top=INT_MIN;
        }
        int score=rv_weapon_score(r,ch[0x49]);
        if(score>top){top=score;best=id;}
        if(score<low){next=low;second=first;low=score;first=id;}
        else if(score>low&&score<next){next=score;second=id;}
    }
    return tier<50?best:steps>1&&second?second:first;
}
/* All three paired-weapon traits use the same loadout. Only the Duelist
 * gets isolation bonuses. Preserve compatible scripted weapons in place. */
enum { RV_TWIN_BLADES=66, RV_TWO_MOONS=120 };
static int rv_pair_trait(unsigned id){
    return id==RV_TWIN_BLADES||id==RV_TWO_MOONS||id==RV_DUELIST;
}
static int rv_twin_ready(const uint8_t *ch,const RvPerson *p,EsTable gear){
    unsigned id=rv_u16(ch+0x54),off=rv_u16(ch+0x56);
    const uint8_t *main=rv_weapon_row(gear,id),*other=rv_weapon_row(gear,off);
    if(!main||main[13]||main[2]>=17||rv_magic_weapon(main))return 0;
    if(off)return other&&!other[13]&&other[2]<17&&!rv_magic_weapon(other);
    return !rv_u16(p->row+0x4e)&&rv_legal_gear(ch,main,id,1,ch[0x4a]);
}
static int rv_dual_wielding(const uint8_t *ch){
    EsTable gear=es_table(0xd68308,152);
    for(unsigned hand=0;hand<2;hand++){
        const uint8_t *r=rv_weapon_row(gear,rv_u16(ch+0x54+2*hand));
        if(!r||r[13]||r[2]>=17||rv_magic_weapon(r))return 0;
    }
    return 1;
}
/* A paired-weapon trait can trade an automatically rolled shield or two-hander,
 * never a scripted weapon. Keep its proficiency family wherever possible. */
static unsigned rv_duel_pair(const uint8_t *ch,const RvPerson *p,EsTable gear){
    if(!ch[0x4a]||rv_u16(p->row+0x4a)||rv_u16(p->row+0x4e))return 0;
    const uint8_t *old=rv_weapon_row(gear,rv_u16(ch+0x54));
    unsigned best=0;int score=INT_MIN;
    for(unsigned i=1;i<gear.count&&i<610;i++){
        const uint8_t *r=rv_weapon_row(gear,i);
        if(!r||r[13]||r[2]>=17||rv_magic_weapon(r)||!r[25]||r[96]>ch[0x4a])continue;
        int rank=(old&&r[2]==old[2]?100000:0)+r[96]*256+r[25];
        if(rank>score&&rv_legal_gear(ch,r,i,0,ch[0x4a])&&rv_legal_gear(ch,r,i,1,ch[0x4a])){
            best=i;score=rank;
        }
    }
    return best;
}
/* Take the strongest compatible crafted improvement. At high levels a
 * normal blade can already beat every +1, so never force a downgrade. */
static unsigned rv_forged_weapon(const uint8_t *ch,EsTable gear,unsigned hand){
    const uint8_t *old=rv_weapon_row(gear,rv_u16(ch+0x54+2*hand));
    unsigned cap=ch[0x4a]<35?ch[0x4a]+15:50,best=0;
    int score=INT_MIN;
    if(!old||old[80]||old[81])return 0;
    for(unsigned i=1;i<gear.count&&i<610;i++){
        const uint8_t *r=rv_weapon_row(gear,i);
        if(!r||!r[14]||r[96]<old[96]||!rv_stronger(old,r,ch[0x49]))continue;
        int value=rv_weapon_score(r,ch[0x49]);
        if(value>score&&rv_legal_gear(ch,r,i,hand,cap)){best=i;score=value;}
    }
    return best?best:rv_best_weapon(ch,gear,hand,3);
}
static int rv_weapon_offer(const uint8_t *ch,const RvPerson *p,unsigned id){
    if(!ch)return 0;
    EsTable gear=es_table(0xd68308,152);
    if(rv_pair_trait(id))return rv_duel_pair(ch,p,gear)!=0||rv_twin_ready(ch,p,gear);
    int hand=rv_weapon_hand(ch,gear);
    if(hand<0)return 0;
    const uint8_t *r=rv_weapon_row(gear,rv_u16(ch+0x54+hand*2));
    if(id==RV_SMITH)return !rv_u16(p->row+0x4a+4*hand)&&
        (rv_forged_weapon(ch,gear,hand)||rv_armor(ch,p,RV_SMITH,NULL));
    if(id==42){
        if(p->meetings<2)return 0;
        EsTable skills=ssk_skills();
        for(unsigned k=0;k<4;k++){
            const uint8_t *s=ssk_skill_row(skills,rv_u16(p->row+0x22+4*k));
            if(s&&s[7]==r[2])return !!rv_best_weapon(ch,gear,hand,0);
        }
        return 0;
    }
    unsigned role=rv_role(ch[0x49]),steps=rv_cost(id);
    unsigned match=steps==1?(role==2?47:(role&12)?48:r[13]?46:45):
                             (role==2?94:role==8?93:role==4?96:95);
    return id==match&&rv_best_weapon(ch,gear,(unsigned)hand,steps)!=0;
}
static int rv_improve_weapon(uint8_t *ch,const RvPerson *p){
    unsigned trait=rv_weapon_trait(p);
    if(!trait||!ch[0x4a])return 0;
    EsTable gear=es_table(0xd68308,152);
    if(rv_pair_trait(trait)){
        uint16_t blade=(uint16_t)rv_duel_pair(ch,p,gear);
        if(blade){
            memcpy(ch+0x54,&blade,2);memcpy(ch+0x56,&blade,2);
        }else{
            if(!rv_twin_ready(ch,p,gear))return 0;
            if(!rv_u16(ch+0x56))memcpy(ch+0x56,ch+0x54,2);
        }
        return 1;
    }
    int hand=rv_weapon_hand(ch,gear);
    if(hand<0)return 0;
    if(trait==RV_SMITH&&rv_u16(p->row+0x4a+4*hand))return 0;
    if(trait==42&&!rv_weapon_offer(ch,p,42))return 0;
    unsigned steps=trait==42?0:rv_cost(trait);
    uint8_t *at=ch+0x54+2*hand;
    uint16_t old=rv_u16(at),better=(uint16_t)(trait==RV_SMITH?
        rv_forged_weapon(ch,gear,(unsigned)hand):rv_best_weapon(ch,gear,(unsigned)hand,steps));
    if(better)memcpy(at,&better,2);
    if(rv_rules.test||rv_trace_encounters){
        char line[180];
        snprintf(line,sizeof line,"Rivals: soldier %u weapon trait %u, level %u, hand %d, baseline %u, equipped %u, offhand %u.\r\n",
                 p->id,trait,ch[0x4a],hand,old,rv_u16(at),rv_u16(ch+0x56));
        mm_log(line);
    }
    return better?hand+1:0;
}
/* Enemy Equipment calls here while constructing the combatant. If that
 * mod is off, the deployed copy gets the same pass exactly once. */
static void rv_autoload(uint8_t *ch){
    if(!rv_building||rv_armed||ch[0x50]!=2||!rv_building->who.meetings||
       !rv_build_match(ch))return;
    rv_armed=rv_improve_weapon(ch,&rv_building->who);
}
/* Changing from a two-handed weapon may require a new proficiency.
 * Resolve the actual weapon family before rebuilding stats and finishers. */
static EcProfile *rv_partner_profile(const uint8_t *ch);
static int rv_duel_training(uint8_t *ch,EsTable skills,unsigned rank){
    if(!rv_u16(ch+0x54)||rv_u16(ch+0x54)!=rv_u16(ch+0x56))return 0;
    const uint8_t *w=rv_weapon_row(es_table(0xd68308,152),rv_u16(ch+0x54));
    if(!w||w[13]||w[2]>=17)return 0;
    unsigned n=es_slot_limit(ch),wrong=n,empty=n;
    for(unsigned i=0;i<n;i++){
        const uint8_t *rec=loadout_skill_at(ch,i);
        if(!rec||!rv_u16(rec)){if(empty==n)empty=i;continue;}
        const uint8_t *s=ssk_skill_row(skills,rv_u16(rec));
        if(!s||!s[7]||s[7]>21)continue;
        if(s[7]==w[2])return 0;
        if(wrong==n)wrong=i;
    }
    unsigned slot=wrong<n?wrong:empty;
    if(slot>=n)return 0;
    for(uint16_t id=1;id<=21;id++){
        const uint8_t *s=ssk_skill_row(skills,id);
        if(!s||s[7]!=w[2])continue;
        EcProfile *career=rv_partner_profile(ch);
        uint8_t rec[LOADOUT_SKILL_SIZE]={0,0,(uint8_t)rank};
        memcpy(rec,&id,2);
        if(!loadout_set_skill(ch,slot,rec))return 0;
        if(career){
            career->slots[slot]=id;career->origin[slot]=0;career->group[slot]=rv_u16(s+0x58);
            career->generated&=(uint8_t)~(1u<<slot);
        }
        return 1;
    }
    return 0;
}
enum { RV_DOUBLE_ATTACK=192 };
/* The native attack check sees the trait through rv_direct_skill. Free
 * a duplicate from the deployment copy before the class system fills
 * slots. The original rival record and any saved loadout stay intact. */
static void rv_hide_double_attack(uint8_t *row,const RvPerson *p){
    if(!rv_pair_trait(rv_weapon_trait(p)))return;
    for(unsigned i=0;i<LOADOUT_STOCK;i++){
        uint8_t *rec=row+0x22+4*i;
        if(rv_u16(rec)==RV_DOUBLE_ATTACK)memset(rec,0,4);
    }
}
/* A NULL owner denotes an ordinary companion. Only the equipped
 * proficiency records and the native finisher list are shared. */
static void rv_mastery(uint8_t *ch,const RvPerson *p,int refresh){
    unsigned rank=ch[0x4a]<EP_RANK_CAP?ch[0x4a]:EP_RANK_CAP;
    if(!rank)return;
    EsTable skills=ssk_skills();
    if(refresh&&p&&rv_pair_trait(rv_weapon_trait(p)))rv_duel_training(ch,skills,rank);
    for(unsigned i=0;i<es_slot_limit(ch);i++){
        const uint8_t *rec=loadout_skill_at(ch,i);
        if(!rec||!rv_u16(rec))continue;
        const uint8_t *s=ssk_skill_row(skills,rv_u16(rec));
        if(!s||!s[7]||s[7]>21||rec[2]>=rank)continue;
        uint8_t updated[6];memcpy(updated,rec,sizeof updated);
        updated[2]=(uint8_t)rank;updated[4]=updated[5]=0;
        if(loadout_set_skill(ch,i,updated))refresh=1;
    }
    if(refresh)ep_refresh_skill_stats(ch);
    ef_add_finishers(ch);
    if(rv_rules.test||rv_trace_encounters){
        unsigned actual[2]={0};
        EsTable gear=es_table(0xd68308,152);
        for(unsigned hand=0;hand<2;hand++){
            const uint8_t *r=rv_weapon_row(gear,rv_u16(ch+0x54+2*hand));
            if(!r)continue;
            for(unsigned i=0;i<es_slot_limit(ch);i++){
                const uint8_t *rec=loadout_skill_at(ch,i);
                const uint8_t *s=rec?ssk_skill_row(skills,rv_u16(rec)):NULL;
                if(s&&s[7]==r[2]&&actual[hand]<rec[2])actual[hand]=rec[2];
            }
        }
        char line[208];
        snprintf(line,sizeof line,"Rivals: %s %u level %u, hands %u/%u, equipped ranks %u/%u, finishers %u,%u,%u,%u,%u,%u,%u,%u.\r\n",
            p?"soldier":"companion entry",p?p->id:ch[9],ch[0x4a],rv_u16(ch+0x54),rv_u16(ch+0x56),actual[0],actual[1],rv_u16(ch+0x34),rv_u16(ch+0x36),
            rv_u16(ch+0x38),rv_u16(ch+0x3a),rv_u16(ch+0x3c),rv_u16(ch+0x3e),rv_u16(ch+0x40),rv_u16(ch+0x42));
        mm_log(line);
    }
}
/* Select the weapon from the actor that actually fell. A suspend load
 * can construct a level 5 placeholder before restoring level 50 gear.
 * Never commit that placeholder's roll to the roster or the save. */
static void rv_weapon_drop(const uint8_t *ch,const RvPerson *p,uint8_t *row){
    if(!rv_weapon_tier(p))return;
    EsTable gear=es_table(0xd68308,152);
    int hand=rv_weapon_hand(ch,gear);
    if(hand<0||hand>1)return;
    uint16_t id=rv_u16(ch+0x54+2*hand);
    const uint8_t *item=rv_weapon_row(gear,id);
    if(!item||id==999||id==385||id==386||id==394||(id>=610&&id<=685)||item[81])return;
    uint8_t *slot=row+0x4a+4*hand;
    memcpy(slot,&id,sizeof id);
    slot[2]=255;
    if(rv_rules.test||rv_trace_encounters){
        char line[128];
        snprintf(line,sizeof line,"Rivals: soldier %u guaranteed weapon drop %u, hand %d, on %s.\r\n",
                 p->id,id,hand,rv_form(p)?"exorcism":"defeat");
        mm_log(line);
    }
}
static void rv_arm_member(uint8_t *ch,RvMember *m,uint8_t *row,unsigned kind){
    if(!m->who.meetings)return;
    /* An undead donor may allow loot at victory while Stilled.
     * Only exorcism should resolve its drops. */
    if(rv_form(&m->who))row[0xc3]=0;
    rv_signature_magic(ch,&m->who);
    int adjusted=rv_armed?rv_armed:rv_improve_weapon(ch,&m->who);
    int armored=0;
    for(unsigned i=0;i<rv_count(&m->who)&&!armored;i++)
        armored=rv_armor(ch,&m->who,m->who.earned[i],ch);
    if(rv_has(&m->who,RV_SMITH)){
        /* Auto-generated armor only. A slot can reach its best grade once. */
        for(unsigned k=0;armored&&k<3;k++)if(!rv_armor(ch,&m->who,RV_SMITH,ch))break;
    }
    rv_mastery(ch,&m->who,adjusted!=0||armored);
    if(rv_has(&m->who,RV_WIND))mm_float_walker(ch);
    if(kind==RV_SHADE){
        /* The native actor already has its equipment. Disable the automatic
         * death roll (39fae9) on its battle entry only. A zero drop rate
         * alone still rolls the live gear when an entry slot is automatic. */
        row[0x1c]=0;
        if(rv_trace_encounters)rv_log("Shadow Copy loot disabled, entry",rv_pending.stage,m->who.id,ch[9]);
    }
}
static void rv_scaled_mastery(uint8_t *unit){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return;
    uint8_t *ch=unit+VS_CHARACTER;
    const RvMember *m=rv_member(ch);
    if(m&&m->who.meetings&&m->slot==unit[VS_UNIT_SLOT])rv_mastery(ch,&m->who,0);
    else if(!m&&rv_partner(ch))rv_mastery(ch,NULL,0);
}
#endif
