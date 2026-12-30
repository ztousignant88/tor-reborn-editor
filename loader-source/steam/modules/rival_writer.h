/* Compose accounts from known facts. The public ledger contains no survival
 * roll, queued adversaries, or rewards won at the last victory. */
#include <stdarg.h>
#include "rival_places.inc"
#include "rival_accounts.inc"
#include "rival_legend_text.h"
#define RH_LEN(a) (sizeof(a)/sizeof((a)[0]))
_Static_assert(RH_LEN(rh_ends)==RH_SMOKE,"Every recorded outcome needs an account row");
typedef struct {
    char label[144],name[RV_NAME],account[4096];
} RwAccount;
static RwAccount rw_book[RH_CAP];
static unsigned rw_total;
typedef struct {char *out;size_t left;const char *slot[128];uint32_t seed;} RhWriter;
static const char *rh_place(unsigned n){
    if(rh_sites)return rh_sites->place(n);
    return n<RH_LEN(rh_places)&&rh_places[n]?rh_places[n]:"an unrecorded battlefield";
}
static int rh_female(unsigned tid){
    tid=rv_base_body(tid);
    return (tid>=163&&tid<=166)||(tid>=175&&tid<=178)||(tid>=199&&tid<=202)||
           (tid>=183&&tid<=198&&(tid-183)%8>=4);
}
static const char *rh_job(RhLook a){
    unsigned j=2*a.job+rh_female(a.tid);
    return a.job&&j<RH_LEN(rh_jobs)&&rh_jobs[j]?rh_jobs[j]:"Soldier";
}
static const char *rh_kind(unsigned kind){
    return kind<RH_LEN(rh_partners)&&rh_partners[kind]?rh_partners[kind]:"Companion";
}
static void rh_add(RhWriter *w,const char *fmt,...){
    if(w->left<2)return;
    va_list ap;va_start(ap,fmt);
    int n=vsnprintf(w->out,w->left,fmt,ap);
    va_end(ap);
    if(n<0||(size_t)n>=w->left){*w->out=0;w->left=0;return;}
    w->out+=n;w->left-=n;
}
static unsigned rh_roll(const RhWriter *w,unsigned salt,unsigned n){
    uint32_t x=w->seed+salt*0x9e3779b9u;
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return x%n;
}
static void rh_line(RhWriter *w,const char *sep,const char *const *lines,unsigned n,unsigned salt){
    while(n&&!lines[n-1])n--;
    if(!n)return;
    const char *s=lines[rh_roll(w,salt,n)];
    rh_add(w,"%s",sep);
    while(*s){
        if(s[0]=='{'&&s[1]&&s[2]=='}'&&(unsigned char)s[1]<128){
            const char *v=w->slot[(unsigned char)s[1]];
            rh_add(w,"%s",v?v:"");s+=3;
        }else{
            const char *p=s++;
            while(*s&&*s!='{')s++;
            rh_add(w,"%.*s",(int)(s-p),p);
        }
    }
}
#define RH_LINE(sep,row,salt) rh_line(&w,sep,row,RH_LEN(row),salt)
static const char *rh_result(unsigned n){
    static const char *const labels[]={"","Standing at victory","Escaped on foot","Used a Shift Stone","Fell in battle","Stilled","Exorcised","Fell to poison","Sighted","Escaped by Black Plume","Vanished in smoke"};
    return n<RH_LEN(labels)?labels[n]:"";
}
static unsigned rh_race_index(unsigned t){
    t=rv_base_body(t);
    if(t>=183&&t<=198)return 7+(t-183)/8;
    if(t>=171&&t<=182)return (t-171)/4;
    if(t>=167&&t<=170)return 3;
    if(t>=199&&t<=210)return 4+(t-199)/4;
    return 99;
}
static const char *rh_beast(unsigned k){
    const char *s=rh_kind(k);
    return rv_beast_kin(k)&&!strncmp(s,"Beast Kin - ",12)?s+12:s;
}
static void rh_introduce(RhWriter *w,const RhPet *pet,const char *next){
    char kind[64];
    rh_copy(kind,sizeof kind,rh_beast(pet->kind));
    if(!pet->name[0]||!kind[0]||pet->kind==RV_SHADE)return;
    if(next)rh_add(w,RW_P "When next we met at %s, ",next);
    else rh_add(w," ");
    if(pet->kind==RV_SWORN){
        rh_add(w,"%s fought beside %s.",pet->name,w->slot['n']);
        return;
    }
    if(kind[0]>='A'&&kind[0]<='Z'&&!strchr(kind,' '))kind[0]+='a'-'A';
    rh_add(w,"%s, %s %s, fought beside %s.",pet->name,
        strchr("aeiouAEIOU",kind[0])?"an":"a",kind,w->slot['n']);
}
static void rh_companion(RhWriter *a,const RhEntry *r,const RhPet *pet,unsigned stage,unsigned salt){
    RhWriter w=*a;
    unsigned kind=pet->kind;
    w.slot['b']=pet->name[0]?pet->name:rh_kind(kind);
    w.slot['l']=rh_place(stage);
    w.slot['k']=pet->slayer;
    if(pet->name[0]&&kind==RV_SWORN)
        rh_add(&w,RW_P "%s and %s entered the fray together.",r->name,pet->name);
    else if(kind!=RV_SHADE)rh_introduce(&w,pet,NULL);
    if(kind==RV_SHADE){
        rh_add(&w,RW_P "The likeness of %s was dispersed at %s.",r->name,rh_place(stage));
    }else{
        if(rv_mortal_kin(kind)&&pet->name[0]){
            if(kind==RV_SWORN)RH_LINE(RW_P,rh_companions[3],salt);
            else RH_LINE(RW_P,rh_companions[4],salt);
        }
        const char *sep=rv_mortal_kin(kind)&&pet->name[0]?" ":RW_P;
        unsigned line=pet->state==RV_RECRUITED?2:pet->slayer[0]?0:1;
        RH_LINE(sep,rh_companions[line],salt+1);
    }
    *a=w;
}
/* Give witnessed acts precedence over descriptions of what a trait
 * could do. An incapacitation is not proof that a soldier died. */
static int rh_deed_line(RhWriter *w,const RhEntry *r,unsigned trait,const RhDeed *d){
    if(d->trait!=trait||!rh_deed_ok(d))return 0;
    const char *place=rh_place(d->stage);
    unsigned alt=rh_roll(w,d->stage+trait,2);
    if(trait==RV_MIRROR){
        rh_add(w,alt?RW_P "At %s, %s called forth the very image of %s to fight against the Order.":
                      RW_P "At %s, %s conjured a double of %s. Friend and foe wore the same face that day.",
                      place,r->name,d->name);
    }else if(trait==RV_DARK_CALL){
        const char *other=rh_summon_name(d->kind[1]);
        rh_add(w,alt?RW_P "At %s, %s called %s%s%s out of the darkness.":
                      RW_P "During the fighting at %s, %s summoned %s%s%s to the aid of the enemy.",
                      place,r->name,rh_summon_name(d->kind[0]),other?" and ":"",other?other:"");
    }else if(trait==RV_REAPER){
        if(r->victim_at==d->stage&&!strcmp(d->name,r->victim)){
            if(!d->healed)return 0;
            rh_add(w,RW_P "The blow that brought down %s also restored a measure of strength to %s.",d->name,r->name);
        }else if(d->healed){
            if(alt)rh_add(w,RW_P "At %s, %s struck down %s. In that very instant the wounds of our adversary began to close.",place,r->name,d->name);
            else rh_add(w,RW_P "When %s fell to %s at %s, the victor seemed to draw new strength from the blow.",d->name,r->name,place);
        }else rh_add(w,RW_P "In the fighting at %s, %s struck down %s.",place,r->name,d->name);
    }else return 0;
    return 1;
}
/* Keep the whole trait row (name and effect) on one line. Battle Help has
 * more space. check_report.py measures the finished rows, including variants. */
static const char *rh_trait_detail(unsigned id){
    switch(id){
    case RV_GENERAL:return "2 guards, Velocity Shift, Reflection";
    case RV_PACKMASTER:return "2 beasts, Empower IV";
    case RV_DRAGONMASTER:return "2 dragons, Empower IV";
    case RV_GOLEMMASTER:return "2 golems, Empower IV";
    case RV_REAPER:return "Recovers 25% HP per foe felled";
    case RV_DUELIST:return "Double Attack, +25%/-25% alone";
    case RV_IMMOVABLE:return "Steadfast, Phalanx I if still";
    case RV_DARK_CALL:return "Calls and replaces two allies";
    case RV_MIRROR:return "Copies a unit from your party";
    case RV_BATTLE_MASTER:return "Counter IV, Parry IV, Pincer IV";
    case RV_INVINCIBLE:return "Strong physical and magic defense";
    default:return NULL;
    }
}
/* Project the ledger into two groups without moving any saved records.
 * The last witnessed fate is authoritative, never the private living cast. */
static unsigned rh_order[RH_CAP];
static unsigned rh_latest(const RhEntry *r){
    return r->length?r->visits[r->length-1].fate:0;
}
static int rh_downed(const RhEntry *r){
    unsigned f=rh_latest(r);
    return f==RH_DOWN||f==RH_POISON||f==RH_BANISH||f==RH_STILL;
}
static const char *rh_status(const RhEntry *r){
    if(!r->length)return "Unknown";
    if(rh_latest(r)==RH_STILL)return "Stilled";
    if(rh_latest(r)==RH_BANISH)return "Exorcised";
    return rh_downed(r)?"Dead":"Alive";
}
static void rh_write(unsigned i){
    RwAccount *dst=rw_book+i;
    unsigned ix=rh_order[i];
    const RhEntry *r=rh_entries+ix;
    memset(dst,0,sizeof *dst);
    if(i>=rh_count){
        strcpy(dst->label,"No rivals recorded");
        strcpy(dst->name,"Rivals");
        strcpy(dst->account,"No account has yet been entered in the rolls of the Order.");
        return;
    }
    const char *job=rh_job(r->look);
    rh_copy(dst->name,sizeof dst->name,r->name);
    int duplicate=0;
    for(unsigned j=0;j<rh_count;j++)if(j!=ix&&!strcmp(r->name,rh_entries[j].name)&&
            !strcmp(job,rh_job(rh_entries[j].look)))duplicate=1;
    snprintf(dst->label,sizeof dst->label,"%s, %s",r->name,job);
    if(duplicate)snprintf(dst->label,sizeof dst->label,"%s, %s (%03u)",r->name,job,ix+1);
    if(rh_downed(r)){
        size_t n=strlen(dst->label);
        snprintf(dst->label+n,sizeof dst->label-n,"   (%s)",rh_status(r));
    }
    RhWriter w={.out=dst->account,.left=sizeof dst->account,
                .seed=r->id*0x45d9f3bu^((uint32_t)r->origin<<16)^rv_sum(r->name,strlen(r->name))};
    unsigned race=rh_race_index(r->look.tid);
    const RhVisit *last=r->length?r->visits+r->length-1:NULL;
    unsigned origin=r->origin,first=r->visits[0].stage;
    w.slot['n']=r->name;w.slot['o']=rh_place(origin);w.slot['r']=rh_place(first);
    unsigned paired=last&&r->visits[0].number==2;
    if(last&&r->meetings==1){
        if(last->fate==RH_STONE)
            rh_add(&w,"%s faced the Order at %s. Though sorely wounded, the soldier broke a Shift Stone and escaped.",r->name,rh_place(origin));
        else
            rh_add(&w,"At %s, %s fell before the Order. Those who stood near enough to hear the soldier speak carried word of the death back to camp.",rh_place(origin),r->name);
    }else{
    RH_LINE("",rh_origins[paired],1);
    if(paired){
        unsigned same=!strcmp(rh_place(origin),rh_place(first));
        RH_LINE(" ",rh_origins[same?3:2],2);
    }else if(!last)RH_LINE(" ",rh_origins[5],3);
    else if(r->meetings>=5)RH_LINE(" ",rh_origins[4],4);
    if(last){
        unsigned mode=r->mode,legend=rv_legend_trait(r->traits);
        if(r->return_kind>=RV_RISEN&&r->return_kind<=RV_BEREAVED)
            RH_LINE(RW_P,rh_returns[r->return_kind-RV_RISEN],11+r->return_kind);
        else if(race<RH_LEN(rh_race))RH_LINE(RW_P,rh_race[race],5);
        else if(!r->lost.kind&&rv_base_job(r->look.job)<RH_LEN(rh_classes))RH_LINE(RW_P,rh_classes[rv_base_job(r->look.job)],6);
        if(mode==RV_MAD)RH_LINE(" ",rh_actions[3],7);
        else if(race==7||race==8)RH_LINE(" ",rh_actions[6],8);
        else if(mode==RV_GRUDGE)RH_LINE(" ",rh_actions[4],9);
        else if(mode==RV_HUNT&&!r->victim[0])RH_LINE(" ",rh_actions[5],10);
        else if(!r->lost.kind&&r->voice<RH_LEN(rh_voices))RH_LINE(" ",rh_voices[r->voice],12);
        if(!r->return_kind&&r->length>1&&!r->lost.kind){
            unsigned group=r->previous==RH_DOWN||r->previous==RH_POISON?0:
                r->previous==RH_FOOT||r->previous==RH_STONE||r->previous==RH_PLUME||r->previous==RH_SMOKE?1:r->previous==RH_STILL?2:3;
            if(group<3)RH_LINE(RW_P,rh_reprise[group],27+last->number);
        }
        if(r->victim[0]){
            w.slot['m']=r->victim;w.slot['v']=rh_place(r->victim_at);
            RH_LINE(RW_P,rh_actions[1],32+r->victim_at);
        }
        unsigned losses=0,company=0;
        const RhPet *mate=NULL;
        for(unsigned j=0;j<2;j++){
            const RhPet *b=r->pets+j;
            if(!b->kind)continue;
            if(b->state==RV_SLAIN||b->state==RV_RECRUITED){
                rh_companion(&w,r,b,b->at,40+b->kind);
                if(b->kind==r->lost.kind&&b->number==r->lost.number)losses++;
            }else if(b->state==RV_TOGETHER){
                company++;mate=b;
            }
        }
        if(!losses&&r->lost.kind)rh_companion(&w,r,&r->lost,r->lost_at,40+r->lost.kind);
        if(r->lost.kind&&r->lost.number<last->number){
            for(unsigned j=0;j<r->length;j++){
                const RhVisit *v=r->visits+j;
                if(v->number==r->lost.number&&(v->fate==RH_FOOT||v->fate==RH_STONE||v->fate==RH_PLUME||v->fate==RH_SMOKE))
                    RH_LINE(" ",rh_ends[v->fate-1],80+v->number);
            }
            if(mate&&mate->name[0]&&strcmp(mate->name,r->lost.name)&&mate->kind!=RV_SHADE){
                w.slot['c']=mate->name;
                if(mate->number==r->lost.number+1)
                    rh_introduce(&w,mate,rh_place(last->stage));
                else RH_LINE(RW_P,rh_companions[5],55+mate->kind);
            }
        }
        int kin=legend==RV_KIN||legend==RV_BEAST_KIN||legend==RV_SHADOW;
        if(!r->lost.kind&&mate){
            if(!rv_mortal_kin(mate->kind)&&company==1)rh_introduce(&w,mate,NULL);
            unsigned kind=mate->kind,group=rv_partner_kind(kind);
            if(kind==RV_SHADE){if(!kin)RH_LINE(RW_P,rh_companions[6],56);}
            else if(company==2){
                if(rv_company_id(legend)&&r->pets[0].name[0]&&r->pets[1].name[0])
                    rh_add(&w,RW_P "%s and %s took the field beside %s.",r->pets[0].name,r->pets[1].name,r->name);
                else RH_LINE(RW_P,rh_reprise[7],57);
            }
            else if(mate->name[0]&&rv_mortal_kin(kind)){
                w.slot['b']=mate->name;
                rh_add(&w,RW_P "%s took the field beside %s.",mate->name,r->name);
                if(!kin)RH_LINE(" ",rh_companions[kind==RV_SWORN?3:4],58);
            }else if(mate->name[0]){ /* Already named in the account. */ }
            else if(rv_living(kind)||group==RV_SKEL||group==RV_GHOST)RH_LINE(RW_P,rh_reprise[3],59);
            else if(group==RV_GOLEM)RH_LINE(RW_P,rh_reprise[5],60);
            else if(group==RV_DRAGON)RH_LINE(RW_P,rh_reprise[6],61);
            else if(group==RV_GRYPHON)RH_LINE(RW_P,rh_reprise[4],62);
        }
        /* A transformation or an oath already described above gets one
         * paragraph. Do not recite the same incident a second time. */
        int deed=0;
        if(legend){
            int told=(kin&&r->lost.kind&&rv_link_trait(r->lost.kind)==legend&&rv_linked(r->lost.kind))||
                (legend==RV_RING&&r->return_kind==RV_UNBURIED)||
                (legend==RV_ROOD&&r->return_kind==RV_REDEEMED)||
                (legend==RV_HOLLOW&&r->return_kind==RV_HOLLOWED);
            deed=rh_deed_line(&w,r,legend,rh_deeds+ix);
            if(!told&&!deed)
                RH_LINE(RW_P,rv_legend_text[legend].account,107+legend);
        }else if(!r->return_kind&&!r->lost.kind){
            for(unsigned j=0;j<RV_SLOTS;j++){
                unsigned id=r->traits[j];
                if(id<RH_LEN(rh_traits)&&rh_traits[id][0]){
                    RH_LINE(RW_P,rh_traits[id],67+id);break;
                }
            }
        }
        if(last->wave)RH_LINE(RW_P,rh_actions[2],71+last->number);
        if(r->slayer[0]&&r->slain_at==last->stage&&(last->fate==RH_DOWN||last->fate==RH_STILL)){
            w.slot['k']=r->slayer;w.slot['s']=rh_place(r->slain_at);
            RH_LINE(RW_P,rh_actions[0],75+last->number);
            if(last->fate==RH_STILL)RH_LINE(" ",rh_ends[RH_STILL-1],79);
        }else if(last->fate==RH_SIGHT){
            if((!paired||last->number!=2)&&(!deed||rh_deeds[ix].stage!=last->stage))
                rh_add(&w,RW_P "Our most recent encounter with %s was at %s.",r->name,rh_place(last->stage));
        }else RH_LINE(RW_P,rh_ends[last->fate-1],80+last->number);
    }
    }
    rh_add(&w,RW_P "%s",job);
    if(r->level)rh_add(&w,"   Lv. %u",r->level);
    rh_add(&w,"   %s",rh_status(r));
    rh_add(&w,RW_P "Traits");
    unsigned listed=0;
    for(unsigned j=0;j<RV_SLOTS;j++){
        const RvTrait *t=rv_trait(r->traits[j]);
        if(!t)continue;
        char label[96]={0};
        for(unsigned x=0;x<95&&t->name[x];x++)label[x]=t->name[x]<128?(char)t->name[x]:39;
        rh_add(&w,RW_BR "%s",label);
        listed++;
        const char *effect=rv_orb(t->id)?rv_orb_name(t->id,r->id,r->origin,r->name):rv_effects[t->id];
        const char *brief=rh_trait_detail(t->id);
        if(brief){
            rh_add(&w," (%s)",brief);
        }else if(t->id==RV_NINJA){
            const char *mark=rv_ninja_effect(r->id,r->origin);
            rh_add(&w," (Waterwalk, Nimble, %.*s)",(int)strcspn(mark," "),mark);
        }else if(t->id==RV_WOUND){
            const char *family=rv_wound_family(r->wound);
            if(*family)rh_add(&w," (%s, -25%% damage)",family);
        }else if(effect&&strcmp(label,effect)){
            const char *detail=strstr(effect," (");
            if(detail)rh_add(&w,"%s",detail);
            else rh_add(&w," (%s)",effect);
        }
    }
    if(!listed)rh_add(&w,RW_BR "%s",last?"None observed.":"None yet recorded.");
    if(r->pets[0].kind||r->pets[1].kind){
        rh_add(&w,RW_P "Companions");
        for(unsigned j=0;j<2;j++){
            const RhPet *b=r->pets+j;
            if(!b->kind)continue;
            rh_add(&w,RW_BR "%s%s%s%s",b->name,b->name[0]?", ":"",rh_kind(b->kind),
                   b->state==RV_SLAIN?(b->kind==RV_SHADE?" (dispersed)":" (slain)"):
                   b->state==RV_RECRUITED?" (joined the Order)":b->state==RV_MISSING?" (whereabouts unknown)":"");
        }
    }
    rh_add(&w,RW_P "Encounters   %u",r->meetings);
    if(!r->length||r->visits[0].number!=1)rh_add(&w,RW_BR "1. %s",rh_place(origin));
    for(unsigned j=0;j<r->length;j++){
        const RhVisit *v=r->visits+j;
        rh_add(&w,RW_BR "%u. %s   %s",v->number,rh_place(v->stage),rh_result(v->fate));
    }
}
static void rh_prepare(void){
    rw_total=rh_count?rh_count:1;
    unsigned n=0;
    for(int down=0;down<=1;down++)for(unsigned j=0;j<rh_count;j++)
        if(rh_downed(rh_entries+j)==down)rh_order[n++]=j;
    for(unsigned i=0;i<rw_total;i++)rh_write(i);
}
#undef RH_LINE
