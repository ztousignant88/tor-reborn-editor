#ifndef TOR_RIVAL_MARKER_H
#define TOR_RIVAL_MARKER_H
#include <stdio.h>
#include "rival_growth.h"

/* Help link 193 is shared by Unit Details and both battle panels. Its parameter
 * is a 16-bit value copied into the active Select Help descriptor. */
enum { RV_HELP_LINK=193, RV_HELP_GROUP=11, RV_HELP_BASE=0x5230, RV_PET=RV_PARTY,
       RV_SUMMON_HELP=RV_PET+RV_PETS, RV_HELP_COUNT=RV_SUMMON_HELP+RV_PARTY };
#define RV_BREAK "\xef\xa3\xbf\x80"
static unsigned rv_marker_key(const uint8_t *ch){
    if(!rv_live||!rv_pending.count||rv_pending.settled||!ch||ch[8]!=2||ch[0x50]!=2)return 0;
    RvMember *m=rv_member(ch);
    if(m)return RV_HELP_BASE+(unsigned)(m-rv_pending.members);
    unsigned k=rv_pet_key(&rv_pending,ch);
    if(k<RV_PETS&&rv_partner(ch))return RV_HELP_BASE+RV_PET+k;
    unsigned owner=rv_summoner_index(ch);
    if(owner<rv_pending.count)return RV_HELP_BASE+RV_SUMMON_HELP+owner;
    return 0;
}
static int rv_duel_state(const RvMember *m);
static const char *rv_marker_text(unsigned key){
    unsigned pos=key-RV_HELP_BASE;
    if(!rv_live||rv_pending.settled||pos>=RV_HELP_COUNT)return NULL;
    if(pos>=RV_SUMMON_HELP){
        unsigned owner=pos-RV_SUMMON_HELP;
        static char text[RV_PARTY][256];
        if(owner>=rv_pending.count||!rv_has(&rv_pending.members[owner].who,RV_DARK_CALL))return NULL;
        snprintf(text[owner],sizeof text[owner],"Summoned by %s. Cannot be recruited." RV_BREAK
                 "The summoner can replace fallen companions." RV_BREAK
                 "Stilled undead keep their place until exorcised.",rv_pending.members[owner].who.name);
        return text[owner];
    }
    int pet=pos>=RV_PET;
    unsigned owner=pos%RV_PARTY;
    if(pet&&!rv_pet_joined(&rv_pending,pos-RV_PET))return NULL;
    if(owner>=rv_pending.count)return NULL;
    const RvPerson *p=&rv_pending.members[owner].who;
    /* Select Help keeps a pointer per hotspot for as long as Help is open. */
    static char lines[RV_PARTY+RV_PETS][512];
    char *out=lines[pos];
    const size_t cap=sizeof lines[0];
    unsigned n=rv_count(p);
    if(pet){
        unsigned kind=rv_pet_kind(&rv_pending,pos-RV_PET);
        const char *title=rv_living(kind)?"Zombie companion":rv_base_beast(kind)?"Rare companion":"Companion";
        if(rv_linked(kind))
            snprintf(out,cap,"%s of %s. Cannot be recruited." RV_BREAK "Shared traits",
                     kind==RV_SHADE?"Shadow Copy":rv_beast_kin(kind)?(rv_living(kind)?"Zombie Beast Kin":"Beast Kin"):"Sworn Kin",p->name);
        else snprintf(out,cap,"%s of %s. Can be recruited." RV_BREAK "Owner's traits",title,p->name);
    }
    else if(!p->meetings)
        return "Rival  /  First encounter" RV_BREAK
               "This foe may return with new traits after the battle." RV_BREAK
               "No traits earned yet.";
    else if(rv_legend_body(p)){
        const unsigned id=rv_legend_body(p);
        snprintf(out,cap,"%s  /  Encounter %u.%s" RV_BREAK "Traits",
                 id==RV_RING?"The Unburied":id==RV_ROOD?"The Twice-Sworn":"The Hollow Man",
                 (unsigned)p->meetings+1,rv_weapon_tier(p)?" Drops weapon on defeat.":"");
    }else if(rv_form(p))
        snprintf(out,cap,"%s rival  /  Encounter %u. %s" RV_BREAK "Traits",
            rv_form(p)==RV_SKEL?"Skeleton":"Ghost",(unsigned)p->meetings+1,
            rv_weapon_tier(p)?"Exorcise for weapon.":"Returns until exorcised.");
    else if(rv_weapon_tier(p))
        snprintf(out,cap,"Rival  /  Encounter %u. Drops weapon on defeat." RV_BREAK "Traits",
                 (unsigned)p->meetings+1);
    else
        snprintf(out,cap,"Rival  /  Encounter %u. Survivors can return with new traits." RV_BREAK
                 "Traits",(unsigned)p->meetings+1);
    if(!pet){
        char goal[96];
        rv_goal_label(rv_pending.plans+owner,goal,sizeof goal);
        if(*goal){
            char *sep=strstr(out,RV_BREAK);
            if(sep){
                *sep=0;
                if(strlen(out)+strlen(goal)>60)
                    snprintf(out,cap,"%s%s  /  %s" RV_BREAK "Traits",
                             rv_legend_body(p)==RV_RING?"The Unburied":rv_legend_body(p)==RV_ROOD?"The Twice-Sworn":
                             rv_legend_body(p)==RV_HOLLOW?"The Hollow Man":rv_form(p)?"Undead rival":"Rival",
                             rv_weapon_tier(p)?" (weapon drop)":"",goal);
                else{size_t len=strlen(out);snprintf(out+len,cap-len,"  /  %s" RV_BREAK "Traits",goal);}
            }
        }
    }
    if(!n){strcat(out,"  None yet.");return out;}
    if(n==1&&p->earned[0]==97){
        strcat(out,"  Bitter Blood grants Poison-bringer.");
        if(!pet)strcat(out,RV_BREAK "Starts battle with poisoned attacks. Still vulnerable to poison.");
        return out;
    }
    if(n==1&&p->earned[0]==3){
        strcat(out,"  Gatekeeper grants Rampart Aura I.");
        if(!pet)strcat(out,RV_BREAK "Foes who move alongside this unit must stop.");
        return out;
    }
    size_t col=pet?14:6;
    for(unsigned i=0;i<n;i++){
        unsigned id=p->earned[i];
        const char *effect=id<=RV_MAX_TRAIT?rv_effects[id]:NULL;
        char defense[56];
        if(rv_orb(id)){
            snprintf(defense,sizeof defense,"Orb Holder (%s)",rv_orb_name(id,p->id,p->origin,p->name));
            effect=defense;
        }
        if(id==RV_NINJA){
            snprintf(defense,sizeof defense,"Ninja (Waterwalk, Nimble, %s)",rv_ninja_effect(p->id,p->origin));
            effect=defense;
        }
        if(!pet&&id==RV_DUELIST){
            int state=rv_duel_state(rv_pending.members+owner);
            if(state>=0)effect=state?"Duelist (Double Attack, bonus ON: +25% dealt, -25% taken)":
                                     "Duelist (Double Attack, bonus OFF: ally alongside)";
            if(n==1){
                size_t used=strlen(out);
                snprintf(out+used,cap-used,"  %s" RV_BREAK "Only allies one tile north, south, east or west count.",effect);
                return out;
            }
        }
        if(id==RV_WOUND){
            snprintf(defense,sizeof defense,"Old Wound (%s -25%%)",rv_wound_family(p->wound));
            effect=defense;
        }
        if(id==RV_KIN||id==RV_BEAST_KIN){
            const RvSecond *other=rv_cast.seconds+rv_pending.members[owner].seat;
            if((rv_mortal_kin(p->ally)&&!rv_same_partner(p->ally,p->bond,p->ally_name))||
               (rv_mortal_kin(other->kind)&&!rv_same_partner(other->kind,other->state,other->name)))
                effect=id==RV_KIN?"Sworn Kin (lost)":"Beast Kin (lost)";
        }
        if(!effect)effect="Unknown";
        const char *sep=i?", ":"  ";
        if(i&&col+2+strlen(effect)>65){sep=RV_BREAK;col=0;}
        size_t used=strlen(out);
        snprintf(out+used,cap-used,"%s%s",sep,effect);
        col+=strlen(effect)+(col?2:0);
    }
    return out;
}
#undef RV_BREAK
#endif
