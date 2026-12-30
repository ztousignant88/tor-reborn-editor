#ifndef TOR_RIVAL_GROWTH_H
#define TOR_RIVAL_GROWTH_H
#include "rival_campaign.h"
#include <wchar.h>
typedef struct {
    uint8_t id,roles,card,item;
    uint16_t skills[3];
    const wchar_t *name;
} RvTrait;
static const RvTrait rv_traits[]={
#include "rival_traits.inc"
};
#define RV_TRAIT_COUNT (sizeof rv_traits/sizeof *rv_traits)
static const RvTrait *rv_trait(unsigned id){
    /* Read the two retired IDs without offering them in new rolls. */
    static const RvTrait legacy[]={{111,15,0,93,{0,0},L"Orb Holder"},{112,15,0,94,{0,0},L"Orb Holder"}};
    if(id==111||id==112)return &legacy[id-111];
    for(unsigned k=0;k<RV_TRAIT_COUNT;k++)if(rv_traits[k].id==id)return rv_traits+k;
    return NULL;
}
/* Short combat descriptions are shared by battle Help and the report. */
static const char *const rv_effects[RV_MAX_TRAIT+1]={
#include "rival_effects.inc"
};
static const char *rv_wound_family(unsigned id){
    static const char *const family[]={"","Fists","Daggers","Swords (1H)","Swords (2H)","Axes","Blades","Spears","Hammers","Clubs","Katana (1H)","Katana (2H)","Cudgels","Staves","Whips","Spellbooks","Instruments","Blowguns","Bows","Crossbows","Fusils","Thrown"};
    return family[id<sizeof family/sizeof *family?id:0];
}
static unsigned rv_role(unsigned job){
    job=rv_base_job(job);
    if(job>=81&&job<=96)job-=80; /* Templar role only. Keep the actual job on the unit. */
    if(job==2||job==13)return 2;
    if(job==3||job==15||job==16||job==17||job==21)return 4;
    if(job==4||job==22||job==62)return 8;
    return 1;
}
/* A Rune Fencer or Vartan can build around either half of its kit.
 * This is a trait eligibility check only. Keep its original body, melee
 * reach, weapon scoring and transformation path. */
static int rv_trait_role(unsigned job,const RvTrait *t){
    unsigned role=rv_role(job),id=t->id;
    job=rv_base_job(job);
    if((job==5||job==58)&&((id>=49&&id<=56)||(id>=73&&id<=80)||(id>=149&&id<=153)))
        role|=12;
    return !!(role&t->roles);
}
/* Entry rows store consumables as 16-bit IDs. Traits use item table indices. */
enum { RV_ITEM_BASE=1000 };
static uint16_t rv_item_id(unsigned index){return (uint16_t)(RV_ITEM_BASE+index);}
static int rv_item_valid(unsigned id,unsigned count){
    return !id||(id>=RV_ITEM_BASE&&id<2000&&id-RV_ITEM_BASE<count);
}
static int rv_empty(const uint8_t *row,unsigned card){
    for(unsigned j=0;j<4;j++)
        if(card?!row[0xad+j]:!rv_u16(row+0x66+4*j))return (int)j;
    return -1;
}
/* Stable selections survive map changes, Chariot and a change of class. */
static unsigned rv_ninja_mark(unsigned owner,unsigned origin){
    uint32_t seed=owner*0x85ebca6bu^origin*0x9e3779b9u^0x3bc18a4du;
    return 67+rv_next(&seed)%3;
}
static const char *rv_ninja_effect(unsigned owner,unsigned origin){
    static const char *const effects[]={"Bridle (Silence)","Benumb (Stun)","Envenom (Poison)"};
    return effects[rv_ninja_mark(owner,origin)-67];
}
static unsigned rv_orb_item(unsigned id,uint32_t owner,unsigned origin,const char *name){
    if(id==111||id==112)return id-18;
    uint32_t seed=owner*0x85ebca6bu^origin*0x9e3779b9u^rv_sum(name,strlen(name))^0xaf107b89u;
    return 88+rv_next(&seed)%9;
}
static const char *rv_orb_name(unsigned id,uint32_t owner,unsigned origin,const char *name){
    static const char *const names[]={"Void Orb","Gale Orb","Dust Orb","Storm Orb","Cataract Orb",
        "Inferno Orb","Black Ice Orb","Radiant Orb","Gloom Orb"};
    return names[rv_orb_item(id,owner,origin,name)-88];
}
static unsigned rv_item_for(const RvPerson *p,const RvTrait *t){
    return rv_orb(t->id)?rv_orb_item(t->id,p->id,p->origin,p->name):t->item;
}
static void rv_bonus_kit(uint8_t *row,const RvPerson *p){
    for(unsigned k=0;k<rv_count(p);k++){
        const RvTrait *t=rv_trait(p->earned[k]);
        if(!t)continue;
        int slot;
        if(t->card&&(slot=rv_empty(row,1))>=0)row[0xad+slot]=t->card;
        if(t->item&&!rv_packed_orb(p,t->id)&&(slot=rv_empty(row,0))>=0){
            uint16_t id=rv_item_id(rv_item_for(p,t));
            memcpy(row+0x66+4*slot,&id,sizeof id);
        }
    }
}
static void rv_equip(uint8_t *row,const RvPerson *p){
    memcpy(row,p->row,RV_ROW);
    rv_bonus_kit(row,p);
}
/* Choose from eligible effects without retry loops. A low-health survivor tends
 * toward protection, a veteran toward improving an existing talent. */
typedef int (*RvAllows)(const RvPerson *,const RvTrait *,const void *);
static unsigned rv_progress(RvPerson *p,const RvRules *r,uint32_t *seed,
                            unsigned level,int hurt,RvAllows allows,const void *ctx){
    unsigned tier=!rv_count(p)?1:p->meetings>=5&&rv_roll(seed,r->legend)?3:
                  rv_roll(seed,r->intermediate)?2:1;
    unsigned order[3]={tier,tier==3?2:tier==2?1:2,1};
    for(unsigned round=0;round<(tier==3?3u:2u);round++){
        unsigned total=0,best=0;
        for(unsigned k=0;k<RV_TRAIT_COUNT;k++){
            const RvTrait *t=rv_traits+k;
            if(rv_cost(t->id)!=order[round]||!rv_trait_role(p->row[6],t))continue;
            if((t->item&&!rv_packed_orb(p,t->id)&&rv_empty(p->row,0)<0)||(t->card&&rv_empty(p->row,1)<0))continue;
            if(rv_orb(t->id)&&level<20)continue;
            if(t->id==40&&level<10)continue;
            RvPerson copy=*p;
            if(!rv_offer(&copy,r,t->id)||!allows(p,t,ctx))continue;
            unsigned weight=t->roles==15?2:5;
            if(hurt&&(t->id==1||t->id==68||t->id==69||t->id==137||t->id==159))weight+=18;
            if(rv_count(&copy)==rv_count(p))weight+=9;
            if(t->item)weight=2;
            total+=weight;
            if(rv_next(seed)%total<weight)best=t->id;
        }
        if(best&&rv_offer(p,r,best))return best;
    }
    return 0;
}
static int rv_survives(RvPerson *p,const RvRules *r,uint32_t *seed,int fallen){
    if(!fallen)return 1;
    unsigned chance=r->recovery;
    if(chance&&chance<100){
        unsigned bonus=p->meetings>=5?38:p->meetings>=2?24:p->meetings?12:0;
        if(bonus)chance=chance+bonus<96?chance+bonus:(chance<96?96:chance);
    }
    return r->test||rv_roll(seed,chance);
}
#endif
