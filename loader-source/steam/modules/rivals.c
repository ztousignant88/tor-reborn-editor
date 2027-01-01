/* Steam 1.0.8.0. Use the engine's roster builder, soldier initializer, turn
 * clock and save writer. No extra game objects are retained across scenes. */
#include "rival_growth.h"
#include "rival_gear.h"
#include "rival_records.h"
static void rh_legacy(void);
static void rh_file_sightings(void);
#include <stdio.h>

static RvCampaign rv_cast;
static RvEncounter rv_pending;
static RvRules rv_rules;
static int rv_trace_encounters;
static int rv_live;
static const uint8_t *rv_scene;
static wchar_t rv_config[32768];
static unsigned rv_rows;
static unsigned rv_width,rv_height;
static uint32_t rv_arrival_roll;
static uint32_t rv_entry_again;        /* not 0: the draw of an entry that was left before the battle began */
static void rv_bounds(void);
static void rv_clear_arrival(void);
/* Non-owning, valid only between a Shift Stone and its turn-end event.
 * Never persisted in a save or a Chariot stamp. */
static struct {void *event;uint8_t *battle;} rv_stone_wait;
static void rv_cancel_stone_wait(void){rv_stone_wait.event=NULL;rv_stone_wait.battle=NULL;}
static int ra_ready,ra_resume;
static int ra_read(unsigned stage,uint32_t sig,const uint8_t *rows,unsigned n);
static uint8_t rv_companions[RV_PETS][RV_ROW];
static uint16_t rv_resume_names[RV_PETS];
static unsigned rv_recruit_trace,rv_wound_trace;
static uint8_t rv_duel_trace[RV_PARTY];
static unsigned rv_trait_turns[RV_PARTY];
static unsigned rv_opening_storm,rv_opening_calm;
static struct {unsigned id,pos,turn,hold;} rv_stance;
static int rv_trial_legend;
static int rv_legend_drill(void){
    /* Private rehearsal only. No test flags or extra fields in the save. */
    if(!rv_trial_legend||rv_pending.count!=3)return 0;
    unsigned mask=0;
    for(unsigned i=0;i<rv_pending.count;i++){
        const RvPerson *p=&rv_pending.members[i].who;
        if(p->meetings!=5||rv_count(p)!=1)return 0;
        if(p->earned[0]==RV_DUELIST&&p->row[6]==1)mask|=1;
        if(p->earned[0]==RV_STORM)mask|=2;
        if(p->earned[0]==RV_IMMOVABLE)mask|=4;
    }
    return mask==7;
}
/* A suspended battle can resume in a new process. The timers are already
 * in Reborn's actor snapshots. Rebuild only the set of eligible IDs. */
static void rv_status_index(const RvEncounter *e){
    ff_end_reveal(ff_reveal_owner);
    rv_clear_arrival();
    rv_cancel_stone_wait();
    rv_opening_storm=rv_opening_calm=0;
    rv_stance.id=0;
    memset(rv_trait_turns,0,sizeof rv_trait_turns);
    memset(starting_status_trait_id,0,sizeof starting_status_trait_id);
    if(!e||!e->ready||e->settled)return;
    for(unsigned j=0;j<e->count;j++){
        const RvPerson *p=&e->members[j].who;
        for(unsigned i=0;i<rv_count(p);i++){
            RvStatuses marks=rv_direct_statuses(p,p->earned[i]);
            for(unsigned k=0;k<marks.count;k++)starting_status_trait_id[marks.id[k]]=1;
        }
    }
}
static int rv_donor(unsigned kind,uint8_t *row);
static void rv_prepare_calls(void);
static void rv_call_entry(void);
static int rv_called_unit(const uint8_t *ch);
static unsigned rv_summoner_index(const uint8_t *ch);
static unsigned rv_called_turn;
static int rv_partner_row(unsigned kind,const RvPerson *owner,uint8_t *row);
/* Chariot copies units into a separate fixed-size native buffer. Keep the
 * cause alongside its actor snapshot, without writing to game history. */
typedef struct {
    uint32_t actors;uint8_t finishes,valid,turns[RV_PARTY],partner_flags[RV_PETS];
    RvPursuit plans[RV_PARTY];
    RvDiscovery discovery;
    RhPending report;
} RvRewind;
static RvRewind rv_rewinds[RV_HISTORY];
static RvLines rv_lines;
static int rv_resume_pending;
static uint32_t rv_seed(void){
    LARGE_INTEGER counter;QueryPerformanceCounter(&counter);
    return counter.LowPart^(uint32_t)counter.HighPart^0x6097c1d9u;
}
static struct {uint32_t from;uint8_t slot,live;} rv_step;      /* the move out of the unit whose turn it is */
static struct {uint32_t at;uint8_t live;} rv_saved[RV_PARTY];  /* the stone out of a lethal blow, until its actor is gone */
static void rv_reset(void){
    rv_step.live=0;
    memset(rv_saved,0,sizeof rv_saved);
    rh_reset();
    ra_ready=ra_resume=0;
    rv_status_index(NULL);
    rv_recruit_trace=0;
    memset(rv_companions,0,sizeof rv_companions);
    memset(rv_resume_names,0,sizeof rv_resume_names);
    memset(&rv_cast,0,sizeof rv_cast);
    rv_cast.seed=rv_seed();
    memset(&rv_pending,0,sizeof rv_pending);
    memset(rv_rewinds,0,sizeof rv_rewinds);
    memset(&rv_lines,0,sizeof rv_lines);
    rv_resume_pending=0;
    rv_scene=NULL;rv_rows=rv_width=rv_height=0;
}
static void rv_log(const char *what,unsigned stage,unsigned id,unsigned detail){
    char text[192];
    snprintf(text,sizeof text,"Rivals: %s, stage %u, soldier %u, value %u.\r\n",what,stage,id,detail);
    mm_log(text);
}
static int rv_matches(const RvMember *m,const uint8_t *ch){
    return ch&&ch[8]==2&&ch[9]==m->index&&rv_u16(ch)==rv_u16(m->who.row+2)&&ch[0x49]==m->who.row[6];
}
static RvMember *rv_member(const uint8_t *ch){
    if(!rv_live||!rv_pending.count||rv_pending.settled||!ch||ch[8]!=2||ch[0x50]!=2)return NULL;
    for(unsigned i=0;i<rv_pending.count;i++){
        RvMember *m=rv_pending.members+i;
#ifndef RV_OFFLINE_FIXTURES
        if(!m->who.meetings)continue; /* unpromoted soldier in an old suspend */
#endif
        if(rv_matches(m,ch))return m;
    }
    return NULL;
}
/* Share the combat build, never the rival identity. Death, welcome,
 * objectives, retreats and the cast ledger still use rv_member only. */
static RvMember *rv_partner(const uint8_t *ch);
static RvMember *rv_sworn_owner(const uint8_t *ch){
    if(!rv_live||!ch||ch[8]!=2||ch[0x50]!=2||!rv_pending.arrived||rv_pending.settled)return NULL;
    unsigned k=rv_pet_key(&rv_pending,ch);
    if(k>=RV_PETS||!rv_linked(rv_pet_kind(&rv_pending,k)))return NULL;
    RvMember *owner=rv_partner(ch);
    return owner&&rv_has(&owner->who,rv_link_trait(rv_pet_kind(&rv_pending,k)))?owner:NULL;
}
static RvMember *rv_trait_source(const uint8_t *ch){
    RvMember *m=rv_member(ch);
    return m?m:rv_sworn_owner(ch);
}
/* Rush mode lays the rule of a challenge over a whole side and keeps a block
 * of its own in its saves (rush_hall.h). NULL without it. */
typedef struct {
    int (*active)(const uint8_t *ch);
    int (*extra)(const uint8_t *ch,uint16_t *out,int n,EsTable skills);
    void (*direct)(const uint8_t *ch,uint16_t id,uint8_t *result);
    void (*bless)(uint8_t *iterator,const uint8_t *unit);
    void (*spawned)(unsigned side);
    void (*turn)(uint8_t *battle);
    void (*picked)(const uint8_t *battle,const uint8_t *unit);
    unsigned (*key)(const uint8_t *ch);
    const char *(*help)(unsigned key);
    int (*badge)(uint8_t *widget,unsigned key);
    size_t (*save)(uint8_t *base,size_t length,size_t capacity,int suspended);
    void (*load)(const uint8_t *data,size_t size);
    /* Rules of its own in the battle (rush_rules.h). hit: HP damage, also in
     * previews and in the AI's thinking; the others only for the real thing. */
    int (*hit)(const uint8_t *actor,const uint8_t *target,const uint8_t *cmd,int amount);
    void (*blow)(uint8_t *target,uint8_t *actor,const uint8_t *cmd);
    void (*end)(uint8_t *battle,uint8_t *unit,uint8_t *job); /* job: what still happens before the next turn */
    unsigned (*throws)(const uint8_t *unit,unsigned rank);
    int (*scores)(const uint8_t *actor);
    unsigned (*score)(const uint8_t *actor,const uint8_t *target,const uint8_t *cmd,int lethal);
    int (*walks)(const uint8_t *ch);
    const char *(*name)(const uint8_t *ch); /* a name lent for this battle: a copy, or somebody raised. Never a rival to be */
    int (*colour)(const uint8_t *ch); /* colours lent for this battle, or -1 */
    void (*rolled)(const uint8_t *iterator,const uint8_t *unit,const uint8_t *result); /* one automatic skill that goes off, or the end of the list */
    int (*reserve)(const uint8_t *unit); /* let a stage reinforcement spend its waiting time */
    int (*leaders_first)(void); /* Everyone You Let Go reserves space for the returning rivals */
} RvRush;
static const RvRush *rv_rush;
/* In a run rivals and their companions carry loot of their own (rush_loot.h). who: 0 to 2 a rival, 3 to 8 their companions. NULL in
 * the story. */
typedef struct {
    void (*ran)(uint8_t *battle,unsigned who,uint32_t from);              /* moved off this tile on the way out */
    void (*vanished)(uint8_t *battle,unsigned who,uint32_t at,int saved); /* gone by magic; saved: out of a lethal blow */
    void (*fell)(unsigned who,const uint8_t *ch,uint8_t *row);            /* what the row gives is still to be rolled. The game works a blow
                                                                             out before it shows it, puts everything back and asks again */
    void (*receipt)(uint8_t *job,int flight);                            /* only for a direct pickup after a confirmed drop */
} RvLoot;
enum {RV_CARRIERS=RV_PLACES};
static const RvLoot *rv_loot;
static unsigned rv_carrier(const uint8_t *u);
static void rv_stepped(uint8_t *battle);
/* The command whose results are being applied on this thread, for Rush alone. */
static _Thread_local const uint8_t *rv_rush_cmd;
static uint8_t *rv_ptr(const void *p);
static int rv_actual(const uint8_t *pool,const uint8_t *u);
static uint8_t *rv_primary(void);
static int rv_rush_real(const uint8_t *u){
    if(!rv_actual(rv_primary(),u))return 0;
    const uint8_t *battle=rv_ptr(u+0x728);
    return battle&&battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e];
}
static int rv_active(const uint8_t *ch){return rv_trait_source(ch)!=NULL||(rv_rush&&rv_rush->active(ch));}
static int rv_pair_trial(void){
    return rv_rules.test&&(rv_phorampa_trial(rv_pending.stage)||rv_return_trial(&rv_cast,&rv_rules,rv_pending.stage));
}
/* Enemy loadouts may run inside the native constructor, before its actor
 * has a roster index. Only the current constructor can use this fallback. */
static _Thread_local RvMember *rv_building;
static _Thread_local uint16_t rv_build_tid,rv_build_sprite;
static _Thread_local unsigned rv_shadow_index;
static int rv_build_match(const uint8_t *ch){
    return rv_building&&rv_u16(ch)==rv_build_tid&&ch[0x49]==rv_building->who.row[6];
}
/* Only during the shadow's native constructor. The logical class,
 * faction, skill table and ordinary sprite lookup all remain intact. */
static uint16_t rv_construct_sprite(uint16_t tid,unsigned job,unsigned background,unsigned side,unsigned team){
    if(rv_build_sprite&&rv_building&&team==2&&tid==rv_build_tid&&job==rv_building->who.row[6])
        return rv_build_sprite;
    return ((uint16_t (*)(uint16_t,unsigned,unsigned,unsigned,unsigned))(mm_base+0x330910))
        (tid,job,background,side,team);
}
#include "rival_magic.h"
#include "rival_weapons.h"
static const RvPerson *rv_trainee(const uint8_t *ch){
    if(!rv_live||!ch||ch[0x50]!=2||rv_pending.settled)return NULL;
    const RvMember *m=rv_trait_source(ch);
    if(!m&&rv_build_match(ch))
        m=rv_building;
    return m?&m->who:NULL;
}
static int rv_windbound(const uint8_t *ch){
    const RvPerson *p=rv_trainee(ch);
    return p&&rv_has(p,RV_WIND);
}
/* Reborn puts Waterstep and Leaping Monkey on the same timer. Use the
 * equipment Waterwalk query for the former so Nimble stays intact. */
static uint8_t rv_waterwalk(uint8_t *equipment,unsigned kind){
    if(kind==9&&equipment&&rv_rush&&rv_rush->walks(equipment-0x54))return 1;
    if(kind==9&&equipment){
        const RvPerson *p=rv_trainee(equipment-0x54);
        if(p&&rv_has(p,RV_NINJA))return 1;
    }
    return ((uint8_t (*)(uint8_t *,unsigned))(mm_base+0x3a1d30))(equipment,kind);
}
static int rv_skill_clash(const uint8_t *ch,const uint8_t *skill,EsTable skills,EsTable effects){
    if(!rv_live)return 0;
    /* Leave every class slot available for a different skill when the
     * trait is already supplying Double Attack, including on a Ninja. */
    if(skill==ssk_skill_row(skills,RV_DOUBLE_ATTACK)){
        const RvPerson *p=rv_trainee(ch);
        return p&&rv_pair_trait(rv_weapon_trait(p));
    }
    const RvPerson *p=rv_trainee(ch);
    if(!p||!rv_count(p))return 0;
    /* Keep class slots free when the signature already supplies this family. */
    if(rv_has(p,RV_BATTLE_MASTER)&&(rv_u16(skill+88)==86||rv_u16(skill+88)==423||rv_u16(skill+88)==787))return 1;
    if(rv_has(p,RV_FLEET)&&rv_u16(skill+88)==671)return 1;
    if((rv_has(p,RV_FLEET)||rv_has(p,RV_SWIFT_II))&&rv_u16(skill+88)==181)return 1;
    if(skill[2]!=5)return 0;
    if(rv_trial_legend&&rv_legend_drill()&&rv_has(p,RV_IMMOVABLE))
        for(unsigned i=719;i<=722;i++)if(skill==ssk_skill_row(skills,i))return 1;
    RvStatuses next={0};
    rv_self_statuses(&next,skill,effects);
    return rv_trait_clash(p,next,skills,effects);
}
static void rv_reconcile(RvPerson *p);
/* Class ratings still own levels and the number of secondary jobs. Rank
 * the eligible jobs by a stable key so changing maps or deployment slots
 * doesn't reroll an individual. No added class ever grants spell access. */
static int rv_build_career(EcProfile *career,const uint8_t *ch,unsigned rating,uint8_t *pool,unsigned n){
    const RvPerson *p=rv_trainee(ch);
    if(!p||rating>10||n>255)return 0;
    uint32_t seed=p->id*0x9e3779b9u^p->origin*0x85ebca6bu^
                  ((uint32_t)rv_u16(p->row+2)<<16)^((uint32_t)p->personality<<8)^p->row[6];
    career->seed=seed?seed:1;
    uint8_t choices[256];
    memcpy(choices,pool,n);
    ec_assign(career,ch[0x49],ch[0x4a],rating,pool,n);
    int knight=rv_pair_trial()&&p->row[6]==3;
    for(unsigned i=1;i<career->count;i++){
        unsigned best=0;
        uint32_t highest=0;
        for(unsigned j=0;j<n;j++){
            if(knight&&choices[j]==6){best=j;break;}
            uint32_t key=seed^(choices[j]*0x27d4eb2du);
            if(rv_next(&key)>highest){highest=key;best=j;}
        }
        career->classes[i]=choices[best];
        choices[best]=choices[--n];
    }
    return 1;
}
/* Select only from the live learnable scan, after family deduplication,
 * exclusion rules and occupied slots. Preserve the normal random draw
 * for every other vacancy, including a caster without Knight access. */
static unsigned rv_skill_pick(const EcProfile *career,const uint16_t *ids,unsigned n,const uint8_t *origin){
    if(career->versus)return n;
    const RvPerson *p=rv_trainee(career->source);
    if(!p)return n;
    unsigned empower[2]={0};
    for(unsigned i=0;i<rv_pending.count;i++)if(p->id==rv_pending.members[i].who.id){
        for(unsigned j=0;j<2;j++){
            unsigned ally=rv_partner_kind(rv_pet_kind(&rv_pending,i+j*RV_PARTY));
            if(rv_job(p)==14)empower[j]=ally==RV_GRYPHON?435:ally==RV_DRAGON?431:0;
            if(rv_job(p)==15&&(ally==RV_GOLEM||ally==RV_PUMPKIN))empower[j]=427;
        }
    }
    int caster=p->row[6]==3&&rv_pair_trial();
    for(unsigned i=0;i<n&&(empower[0]||empower[1]||caster);i++){
        unsigned id=ids[i],from=origin[id];
        if(from>=career->count)continue;
        for(unsigned j=0;j<2;j++)
            if(empower[j]&&id>=empower[j]&&id<empower[j]+4&&career->classes[from]==p->row[6])return i;
        if(caster&&id>=719&&id<=722&&career->classes[from]==6)return i;
    }
    return n;
}
static void rv_goal_label(const RvPursuit *p,char *out,size_t n);
#include "rival_marker.h"
static const char *rv_name(const uint8_t *ch){
    const char *own=rv_rush&&ch?rv_rush->name(ch):NULL;
    if(own)return own;
    RvMember *m=rv_member(ch);
    if(m&&m->who.name[0])return m->who.name;
    if(rv_live&&ch&&rv_pending.arrived&&!rv_pending.settled){
        unsigned k=rv_pet_key(&rv_pending,ch);
        if(k<RV_PETS&&rv_pet_kind(&rv_pending,k)==RV_SHADE&&(m=rv_partner(ch))!=NULL){
            static char title[RV_PETS][RV_NAME+16];
            snprintf(title[k],sizeof title[k],"%s's Shadow",m->who.name);
            return title[k];
        }
    }
    return NULL;
}
static int rv_trait_skills(const uint8_t *ch,uint16_t *out,int n,EsTable skills){
    RvMember *m=rv_trait_source(ch);
    if(!m)return n;
    for(unsigned k=0;k<rv_count(&m->who);k++){
        const RvTrait *t=rv_trait(m->who.earned[k]);
        if(!t)continue;
        if(rv_pair_trait(t->id)&&!rv_dual_wielding(ch))continue;
        for(unsigned j=0;j<3;j++){
            const uint16_t id=t->skills[j];
            if(!id)break;
            const uint8_t *row=ssk_skill_row(skills,id);
            if(!ssk_grantable(row))continue;
            int same=0;
            for(int l=0;l<n;l++){
                const uint8_t *other=ssk_skill_row(skills,out[l]);
                if(out[l]==id||(other&&ssk_same_group(row,other))){
                    if(id>out[l])out[l]=id;
                    same=1;break;
                }
            }
            if(!same&&n<SSK_ITEM_SKILLS)out[n++]=id;
        }
    }
    return n;
}
static int rv_extra_skills(const uint8_t *ch,uint16_t *out,int n,EsTable skills){
    n=rv_trait_skills(ch,out,n,skills);
    return rv_rush?rv_rush->extra(ch,out,n,skills):n;
}
/* Native rank lookup also asks for skills by exact ID, separately from
 * family tiers, passive sums and the auto list. Only fill a missing
 * unranked support/passive. Never add a rank or create an auto trigger. */
static int rv_lava_walker(const uint8_t *ch){
    /* Six classes walk on lava. The game knows one such way at a time, and
     * a Wade would take its place (0x332D60). */
    const unsigned char *job=mm_race_row(0xd68338,ch[0x49],0x50);
    return job&&job[0x4f]>8;
}
static void rv_direct_skill(const uint8_t *ch,uint16_t id,uint8_t *result){
    if((id==185||id==186)&&ch&&rv_lava_walker(ch))return;
    if(rv_rush&&id&&ch)rv_rush->direct(ch,id,result);
    if(!rv_live||!id||result[2]||!ch||ch[8]!=2||ch[0x50]!=2||
       !rv_pending.arrived||rv_pending.settled)return;
    /* Set bonuses have no grantable skill row. Both the damage and
     * accuracy calculations test the same native rank here before
     * scanning equipment. Never change the unit's actual set or gear. */
    if(id==195||id==200){
        const RvMember *m=rv_trait_source(ch);
        if(m&&rv_has(&m->who,id==195?RV_INVINCIBLE:RV_EAGLE_II)){
            result[0]=1;result[1]=0;result[2]=1;
        }
        return;
    }
    EsTable skills=ssk_skills();
    const uint8_t *row=ssk_skill_row(skills,id);
    if(!ssk_grantable(row)||row[2]==5)return;
    uint16_t granted[SSK_ITEM_SKILLS];
    int n=rv_extra_skills(ch,granted,0,skills);
    for(int i=0;i<n;i++){
        if(granted[i]!=id)continue;
        result[0]=1;result[1]=0;result[2]=1;
        return;
    }
}
/* Read back what the engine can see on the spawned character. Automatic
 * skills use their own list and random roll; never roll one for the log. */
static void rv_check_grants(const uint8_t *ch,const RvPerson *p){
    if(!rv_trace_encounters)return;
    typedef int (*Rank)(const uint8_t *,uint16_t);
    Rank rank=(Rank)(mm_base+0x333730);
    EsTable skills=ssk_skills();
    uint16_t list[SSK_ITEM_SKILLS];
    int n=rv_extra_skills(ch,list,0,skills);
    if(rv_has(p,RV_INVINCIBLE)||rv_has(p,RV_EAGLE_II)){
        unsigned bonus=rv_has(p,RV_INVINCIBLE)?195:200;
        rv_log(rank(ch,(uint16_t)bonus)>0?"equipment bonus active":"missing equipment bonus",
               rv_pending.stage,p->id,bonus);
    }
    if(rv_pair_trait(rv_weapon_trait(p))&&!rv_dual_wielding(ch))
        rv_log("No compatible weapon pair",rv_pending.stage,p->id,rv_weapon_trait(p));
    for(int i=0;i<n;i++){
        uint16_t id=list[i];
        const uint8_t *row=ssk_skill_row(skills,id);
        if(!row||row[2]==5)continue;
        int value=rank(ch,id);
        if(id==RV_DOUBLE_ATTACK){
            unsigned visible=0;
            for(unsigned j=0;j<es_slot_limit(ch);j++){
                const uint8_t *record=loadout_skill_at(ch,j);
                if(record&&rv_u16(record)==id)visible++;
            }
            rv_log("Double Attack visible slots",rv_pending.stage,p->id,visible);
        }
        char line[148];
        snprintf(line,sizeof line,"Rivals: trait check, soldier %u, skill %u, native rank %d%s.\r\n",
                 p->id,(unsigned)id,value,value>0?"":" (missing)");
        mm_log(line);
    }
}
/* Save only logical state. Normal saves never serialize provisional arrivals. */
static size_t rv_append_own(uint8_t *base,size_t length,size_t capacity,int suspended){
    if(!rv_live)return length;
    if(!suspended)rh_file_sightings();
    size_t size=rv_append(base,length,capacity,&rv_cast,
        suspended&&rv_pending.ready&&!rv_pending.settled?&rv_pending:NULL,&rv_lines);
    if(!size)mm_log("Rivals: save has no space or unsupported framing. Native payload preserved.\r\n");
    else if(rv_rules.test||rv_trace_encounters)rv_log(suspended?"suspend save":"campaign save",rv_pending.stage,rv_cast.serial,rv_cast.seq);
    if(size&&rh_enabled)size=rh_append(base,size,capacity,suspended&&rv_pending.ready&&!rv_pending.settled&&rv_pending.arrived,&rv_cast);
    return size?size:length;
}
size_t rivals_append_save(uint8_t *base,size_t length,size_t capacity,int suspended){
    length=rv_append_own(base,length,capacity,suspended);
    return rv_rush?rv_rush->save(base,length,capacity,suspended):length;
}
void rivals_load_save(const uint8_t *data,size_t size){
    if(rv_rush)rv_rush->load(data,size);
    if(!rv_live)return;
    RvArchive archive;rv_reset();
    if(rh_sites)rh_sites->enter(0);
    int found=rv_decode(data,size,&archive);
    if(rv_rules.test||rv_trace_encounters){
        /* The native load routine at 32a30c records the selected file here.
         * A resume can retain the last file number, so log a hint only. */
        const uint8_t *menu;
        memcpy(&menu,mm_base+0xce4e30,sizeof menu);
        char line[160];
        int file=mm_readable(menu,0x286)?(int)rv_u16(menu+0x284):-1;
        snprintf(line,sizeof line,"Rivals: party load, file hint %d, %u bytes, history %s.\r\n",
                 file,(unsigned)size,found==1?"present":found==0?"absent":"invalid");
        mm_log(line);
    }
    if(found==1){
        rv_cast=archive.campaign;rv_pending=archive.pending;
        rv_resume_pending=rv_pending.ready&&!rv_pending.settled;
        rv_lines=archive.lines;
        if(rh_enabled){
            int history=rh_restore(data,size,&rv_cast,rv_resume_pending);
            if(history<0){rh_reset();mm_log("Rivals: invalid report ignored.\r\n");}
            rh_legacy(); /* Also repair preview 4 entries with no witnessed visits. */
        }
        rv_status_index(&rv_pending);
        if(rv_pending.ready){rv_bounds();ra_read(rv_pending.stage,rv_pending.signature,NULL,0);}
        for(unsigned k=0;k<RV_PETS;k++)if(rv_pet_joined(&rv_pending,k)){
            if(!rv_partner_row(rv_pet_kind(&rv_pending,k),&rv_pending.members[k%RV_PARTY].who,rv_companions[k]))
                memset(rv_companions[k],0,RV_ROW);
            else if(ra_ready&&!(rv_pending.legacy[k%RV_PARTY]&128)&&rv_pet_kind(&rv_pending,k)==RV_SWORN)
                memcpy(rv_companions[k]+2,rv_pending.members[k%RV_PARTY].who.row+2,2);
        }
        if(rv_rules.test||rv_trace_encounters)rv_log("loaded",rv_pending.stage,rv_cast.serial,rv_cast.seq);
    }else if(found<0)mm_log("Rivals: unsupported or damaged history. Ignoring rival records.\r\n");
}
static void rv_close(void *ctx,int suspended){
    ((void (*)(void *))(mm_base+0x378f30))(ctx);
    uint8_t *start,*end;
    memcpy(&start,(uint8_t *)ctx+8,sizeof start);memcpy(&end,(uint8_t *)ctx+16,sizeof end);
    if(!start||(uintptr_t)end-(uintptr_t)start>0x2f0000)return;
    size_t len=(uintptr_t)end-(uintptr_t)start;
    end=start+rivals_append_save(start,len,0x2f0000,suspended);
    memcpy((uint8_t *)ctx+16,&end,sizeof end);
}
static void rv_normal(void *ctx){rv_close(ctx,0);}
static void rv_suspend(void *ctx){rv_close(ctx,1);}
/* 424dff copies the opened main block, 424e0b frees the original and
 * 424f23 binds the copy (capacity zero) for 424f2a to read. Remember
 * the validated length and contents, never dereference the old address.
 * The equipment expansion owns the same calls when it is installed. */
static struct {
    uintptr_t address;
    uint32_t length,sum;
} rv_source;
void mm_note_party_archive(const uint8_t *data,uint32_t len){
    memset(&rv_source,0,sizeof rv_source);
    if(len<80||len>0x2f0000||len%4||!mm_readable(data,len))return;
    rv_source.address=(uintptr_t)data;
    rv_source.length=len;
    rv_source.sum=rv_sum(data,len);
}
/* The copy the game keeps for "Restart Battle" is as long as 3790b0 says, and
 * that counts the end mark twice: 16 bytes behind it are not of the save. Every
 * reader here wants the mark at the very end, so hand out the true length. */
static uint32_t rv_true_length(const uint8_t *p,uint32_t len){
    for(size_t at=64;at+16<=len;){
        uint32_t tag=rv_u32(p+at),size=rv_u32(p+at+4);
        if(tag==0xffff)return !size&&rv_u32(p+at+8)==0xdeadbeef&&at+32==len?len-16:len;
        if(size<4||size>len-at-16)return len;
        at=(at+16+size+3)&~(size_t)3;
    }
    return len;
}
const uint8_t *mm_party_archive(const void *ctx,uint32_t *len){
    const uint8_t *base;
    size_t capacity;
    memcpy(&capacity,ctx,sizeof capacity);
    memcpy(&base,(const uint8_t *)ctx+8,sizeof base);
    *len=rv_source.length;
    rv_source.length=0;
    if(!*len||(capacity&&capacity!=*len)||!mm_readable(base,*len)||
       rv_sum(base,*len)!=rv_source.sum){
        mm_log("Save: party archive missing or changed since open. Discarding extension state.\r\n");
        *len=0;
        return NULL;
    }
    if(rv_live&&rv_rules.test)
        mm_log(!capacity||(uintptr_t)base!=rv_source.address?
               "Rivals: verified copied party archive.\r\n":"Rivals: verified direct party archive.\r\n");
    *len=rv_true_length(base,*len);
    return base;
}
static void rv_open(void *ctx,void *data,uint32_t len){
    ((void (*)(void *,void *,uint32_t))(mm_base+0x3791b0))(ctx,data,len);
    if(ctx==mm_base+0xc9c280)mm_note_party_archive(data,len);
}
static void rv_read_party(void *party,uint32_t version,void *cursor){
    uint32_t length=0;
    int main_party=party==mm_base+0xed3960;
    const uint8_t *base=main_party?mm_party_archive(mm_base+0xc9c280,&length):NULL;
    ((void (*)(void *,uint32_t,void *))(mm_base+0x31c150))(party,version,cursor);
    if(main_party)rivals_load_save(base,length);
}

static int rv_nibble(wchar_t x){
    if(x>=L'0'&&x<=L'9')return x-L'0';
    return x>=L'a'&&x<=L'f'?x-L'a'+10:-1;
}
/* Bounds come from the project's map header, keyed like deployment. Don't
 * treat the end of the unit's reachable area as the edge of the map. */
#include "rival_atlas.h"
static void rv_bounds(void){
    wchar_t section[32],key[40],raw[8];
    unsigned stage=rv_pending.stage;
    rv_width=rv_height=0;
    if(rv_own){if(ra_ready&&ra.stage==stage){rv_width=ra.width;rv_height=ra.height;}return;}
    swprintf(section,32,L"RivalBounds%u",stage/32);
    swprintf(key,40,L"%u_%08x",stage,rv_pending.signature);
    if(GetPrivateProfileStringW(section,key,L"",raw,8,rv_config)!=4)return;
    unsigned dims=0;
    for(unsigned j=0;j<4;j++){
        int k=rv_nibble(raw[j]);if(k<0)return;
        dims=dims*16u+(unsigned)k;
    }
    unsigned w=dims>>8,h=dims&255;
    if(w>1&&h>1&&w<=32&&h<=32){rv_width=w;rv_height=h;}
}
enum { RV_EXTRA_TILES=18 };
static unsigned rv_read_tiles(unsigned stage,unsigned signature,uint8_t *tiles,int extra){
    if(rv_own)return extra?0:rv_own->tiles(stage,tiles);
    wchar_t section[32],key[40],raw[4*RV_EXTRA_TILES+2];
    unsigned limit=extra==3||!extra?RV_PLACES:RV_EXTRA_TILES;
    swprintf(section,32,extra==3?L"RivalPrevious%u":extra==2?L"RivalInterior%u":extra?L"RivalEntries%u":L"RivalTiles%u",stage/32);
    swprintf(key,40,L"%u_%08x",stage,signature);
    unsigned n=GetPrivateProfileStringW(section,key,L"",raw,4*limit+2,rv_config);
    if(!n||n>4*limit||n%4)return 0;
    for(unsigned j=0;j<n;j+=2){
        int a=rv_nibble(raw[j]),b=rv_nibble(raw[j+1]);
        if(a<0||a>=8||b<0)return 0;
        tiles[j/2]=(uint8_t)(a*16+b);
    }
    for(unsigned i=0;i<n/4;i++)for(unsigned j=0;j<i;j++)
        if(!memcmp(tiles+2*i,tiles+2*j,2))return 0;
    return n/4;
}
static unsigned rv_tiles(unsigned stage,unsigned signature,uint8_t tiles[RV_PLACES*2]){
    return rv_read_tiles(stage,signature,tiles,0);
}
static int rv_legal_body(unsigned tid,unsigned job);
static int rv_can_deploy(const RvPerson *p){
    const EsTable jobs=es_table(0xd68338,0x90),people=es_table(0xd68340,0x54);
    const unsigned tid=rv_u16(p->row+2),job=p->row[6];
    if(!rv_person_ok(p)||!jobs.rows||job>=jobs.count||!people.rows||tid>=people.count)return 0;
    if(rv_form(p)&&!people.rows[tid*people.stride+6])return 0;
    if(rv_legend_body(p)&&!rv_legal_body(tid,job))return 0;
    /* Reject stale saves after a class or gear table has been shortened. */
    const EsTable gear=es_table(0xd68308,152),items=es_table(0xd68318,6);
    for(unsigned i=0;i<7;i++){
        unsigned id=rv_u16(p->row+0x4a+i*4);
        if(id&&id!=999&&(!gear.rows||id>=gear.count||id==385)){
            rv_log("rejected gear ID",rv_pending.stage,p->id,id);return 0;
        }
    }
    uint8_t equipped[RV_ROW];
    rv_equip(equipped,p);
    for(unsigned i=0;i<4;i++){
        unsigned id=rv_u16(equipped+0x66+4*i);
        if(!rv_item_valid(id,items.rows?items.count:0)){
            rv_log("rejected item ID",rv_pending.stage,p->id,id);return 0;
        }
    }
    return 1;
}
static int rv_donor(unsigned kind,uint8_t *row){
    if(!kind||kind>RV_LAST_ALLY)return 0;
    const RvCompanion *def=rv_kinds+kind;
    wchar_t raw[RV_ROW*2+2];
    if(rv_own){if(!rv_own->donor(kind,row))return 0;}
    else if(GetPrivateProfileStringW(L"RivalCompanions",def->key,L"",raw,RV_ROW*2+2,rv_config)!=RV_ROW*2)return 0;
    for(unsigned i=0;!rv_own&&i<RV_ROW;i++){
        int a=rv_nibble(raw[2*i]),b=rv_nibble(raw[2*i+1]);
        if(a<0||b<0)return 0;
        row[i]=(uint8_t)(16*a+b);
    }
    unsigned tid=rv_u16(row+2),job=row[6];
    if(tid<def->tid||tid>=def->tid+def->span||(def->job&&job!=def->job))return 0;
    if(kind==RV_GOLEM&&(job<36||job>39))return 0;
    if((kind==RV_DRAGON||kind==RV_Z_DRAGON)&&(job<27||job>34))return 0;
    if(rv_u16(row)||!job||!row[5]||row[30]||row[31]||row[4]||row[13]!=1||row[16]!=2||
        row[17]||row[18]||row[19]||row[25]||row[26]||row[0x9a]||row[0x9b])return 0;
    if(tid>=es_table(0xd68340,0x54).count||job>=es_table(0xd68338,0x90).count)return 0;
    if(kind==RV_SKEL||kind==RV_GHOST)
        return rv_undead_row(row)&&(kind==RV_SKEL)==(tid<=190);
    if(def->living)row[0x1e]=1; /* Reborn's own Zombie entry flag. */
    return 1;
}
static void rv_fit_row(uint8_t *row,const RvPerson *owner,uint8_t x,uint8_t y){
    row[10]=x;row[11]=y;row[0x17]=owner->row[0x17];
    for(unsigned i=0;i<4;i++){
        unsigned at=0x24+i*4;
        if(row[at]>owner->last_level)row[at]=owner->last_level;
    }
}
static int rv_pumpkin_job(uint8_t *row,const RvPerson *p,unsigned job);
static unsigned rv_bond_id(unsigned kind,unsigned job){
    if(rv_linked(kind))return 0;
    if(rv_living(kind))return 182;
    if(kind>=RV_GUARD_WARRIOR&&kind<=RV_JUGGERNAUT)return 181;
    switch(rv_partner_kind(kind)){
    case RV_GRYPHON:return 179;
    case RV_DRAGON:return 180;
    case RV_FAERIE:return 122;
    case RV_GREMLIN:return 123;
    case RV_PUMPKIN:return 124;
    case RV_GOLEM:return job>=36&&job<=39?125+job-36:0;
    case RV_SKEL:return 129;
    case RV_GHOST:return 130;
    case RV_ANGEL:return 131;
    case RV_LICH:return 132;
    default:return 0;
    }
}
/* The bond lives on the owner. Only the spawned partner gets the card.
 * Never overwrite starting cards set by the project or another mod. */
/* Template families with their own native bodies can use a shared
 * rival job without unlocking it in the normal class-change screen. */
static unsigned rv_kin_body(unsigned t){
    if(t>=256&&t<=319)return t^2; /* The upgraded classes of the other peoples have one figure each: their kin has the same body. */
    if(t>=159&&t<=166)return t<163?t+4:t-4;
    if(t>=167&&t<=170)return t+32;
    if(t>=199&&t<=202)return t-32;
    if(t>=171&&t<=178)return t<175?t+4:t-4;
    if(t>=179&&t<=182)return t+24;
    if(t>=203&&t<=206)return t-24;
    if(t>=183&&t<=198)return t<191?t+8:t-8;
    return t;
}
/* Palace advanced soldier classes 111..126 and upgraded race bodies
 * 132..140 have dedicated sprite sheets. Select art, never their stats. */
static unsigned rv_shadow_art(const RvPerson *p,uint8_t *palette){
    unsigned tid=rv_u16(p->row+2),job=p->row[6],art=0;
    EsTable actors=es_table(0xd68340,84),jobs=es_table(0xd68338,0x90);
    if(!actors.rows||!jobs.rows||tid>=actors.count)return 0;
    const uint8_t *body=actors.rows+actors.stride*tid;
    if(tid>=159&&tid<=166&&job>=1&&job<=16)art=110+job;
    else if(tid>=167&&tid<=182)art=132+(tid-167)/4;
    else if(tid>=183&&tid<=198)art=136+(tid-183)/8;
    else if(tid>=199&&tid<=210)art=138+(tid-199)/4;
    else if(rv_elite(tid,job))art=job;
    if(!art||art>=jobs.count||jobs.stride<150)return 0;
    const uint8_t *elite=jobs.rows+jobs.stride*art;
    unsigned sprite=rv_u16(elite+(body[3]?118:104));
    if(!sprite||sprite==65535||elite[148]==255)return 0;
    if(palette)*palette=elite[148];
    return sprite;
}
static unsigned rv_shadow_sprite(const RvPerson *p){return rv_shadow_art(p,NULL);}
/* Large bodies share sheets across different species. The fixed class
 * colour identifies the variant (actor 24: Cockatrice 1, Basilisk 2,
 * Rukh 5). Read the effective tables so a project's own art still wins.
 * Never change allegiance to select a colour. */
static int rv_large_colour(const uint8_t *ch){
    unsigned job=ch[0x49],tid=rv_u16(ch);
    if(!((job>=27&&job<=43)||(job>=157&&job<=163)))return -1;
    if(!((tid>=211&&tid<=238)||(tid>=400&&tid<=427)))return -1;
    EsTable jobs=es_table(0xd68338,149),people=es_table(0xd68340,84);
    if(!jobs.rows||job>=jobs.count||!people.rows||tid>=people.count)return -1;
    const uint8_t *career=jobs.rows+jobs.stride*job,*body=people.rows+people.stride*tid;
    unsigned colour=career[0x94];
    if(career[0x59]!=1&&rv_u16(body+0x3a)&&body[0x3d]!=255)colour=body[0x3d];
    return colour<65?(int)colour:-1;
}
/* A summon can reuse the actor slot of an entirely different creature.
 * Refresh the cached colour before reveal as well as the redraw lookup. */
static void rv_cache_large_colour(uint8_t *u,unsigned owner){
    uint8_t *ch=u+VS_CHARACTER;
    int colour=rv_large_colour(ch);
    if(colour<0||ch[8]!=2||ch[0x50]!=2)return;
    unsigned prior=u[0x2fd];
    u[0x2fd]=(uint8_t)colour;
    if(rv_trace_encounters){
        rv_log("large unit class",rv_pending.stage,owner,ch[0x49]);
        rv_log("large unit palette before",rv_pending.stage,owner,prior);
        rv_log("large unit palette applied",rv_pending.stage,owner,colour);
    }
}
/* Reborn looks up the portrait and the walking palette independently.
 * During construction the partner is not joined yet. Afterward insist on
 * the matching roster entry, class, template, name and enemy allegiance. */
static int rv_battle_palette(const uint8_t *ch){
    int lent=rv_rush&&ch?rv_rush->colour(ch):-1;
    if(lent>=0)return lent;
    if(rv_live&&ch&&ch[8]==2&&ch[0x50]==2){
        const RvMember *owner=NULL;
        if(rv_build_sprite&&ch[9]==rv_shadow_index&&rv_build_match(ch))owner=rv_building;
        else{
            unsigned key=rv_pet_key(&rv_pending,ch);
            if(key<RV_PETS&&rv_pet_kind(&rv_pending,key)==RV_SHADE)owner=rv_partner(ch);
        }
        uint8_t palette;
        if(owner&&rv_shadow_art(&owner->who,&palette))return palette;
        int fixed=rv_large_colour(ch);
        if(fixed>=0&&(rv_called_unit(ch)||rv_partner(ch)||rv_member(ch)))return fixed;
    }
    return ((int (*)(const uint8_t *))(mm_base+0x331920))(ch);
}
static int rv_partner_row(unsigned kind,const RvPerson *owner,uint8_t *row){
    if(kind==RV_SWORN||kind==RV_SHADE){
        /* Build from the sanitized saved entry, never the live combatant.
         * This grants the same class, trait kits, cards and consumables
         * with the same recruitment lock but no event or leader flags. */
        if(!rv_has(owner,rv_link_trait(kind))||!rv_can_deploy(owner))return 0;
        if(kind==RV_SHADE&&!rv_shadow_sprite(owner))return 0;
        rv_equip(row,owner);
        for(unsigned j=0;j<rv_count(owner);j++)rv_kit(owner->earned[j],owner,row);
        /* Strip inherited treasure and carried-item rates before the game
         * copies them to the actor. Automatic equipment must still run. */
        if(kind==RV_SHADE)rv_clear_loot(row);
        if(kind==RV_SWORN){
            unsigned tid=rv_kin_body(rv_u16(row+2));
            if(tid>=es_table(0xd68340,84).count)return 0;
            rv_set_body(row,tid);
        }
        row[0x9a]=1;
        return 1;
    }
    unsigned gourd=kind==RV_GOURD_AXE||kind==RV_GOURD_SONG;
    if(!rv_donor(gourd?RV_PUMPKIN:kind,row))return 0;
    if(kind>=RV_GUARD_WARRIOR&&kind<=RV_Z_JUGGERNAUT&&!rv_legal_body(rv_u16(row+2),row[6]))return 0;
    if(rv_has(owner,RV_GENERAL)&&rv_company_accepts(RV_GENERAL,kind)){
        /* Fixed-sprite races keep the General's body family and the
         * soldier's career. Human donors already supply both sexes. */
        unsigned body=rv_base_body(rv_u16(owner->row+2));
        if(body>=167&&body<=210){
            uint16_t tid=(uint16_t)(159+((body-159)/4)*4+((body-159+1+(kind==RV_GUARD_WARRIOR))%4));
            memcpy(row+2,&tid,2);
        }
    }
    if(gourd&&!rv_pumpkin_job(row,owner,kind==RV_GOURD_AXE?8:62))return 0;
    /* Some native generic rows carry the other Familiar's version of
     * Selfless Kiss. Check the actual race restriction before spawning. */
    EsTable skills=ssk_skills(),people=es_table(0xd68340,84);
    if(!skills.rows||!people.rows||rv_u16(row+2)>=people.count)return 0;
    unsigned group=people.rows[rv_u16(row+2)*people.stride+83];
    for(unsigned k=0;k<4;k++){
        uint8_t *rec=row+0x22+4*k;
        const uint8_t *s=ssk_skill_row(skills,rv_u16(rec));
        if(!s||(s[101]&&s[101]!=group))memset(rec,0,4);
    }
    if(rv_beast_kin(kind)){
        if(!rv_has(owner,RV_BEAST_KIN))return 0;
        rv_bonus_kit(row,owner);
        row[0x9a]=1;
        return 1;
    }
    if(rv_has(owner,RV_BATTALION)&&!starting_cards[2].count){
        row[0xad]=(rv_role(row[6])&12)?13:3;
        row[0xae]=15;
        return 1;
    }
    unsigned id=rv_bond_id(kind,row[6]);
    if(!id||starting_cards[2].count)return 1;
    if(!rv_has(owner,id)&&!(id==122&&rv_has(owner,131))&&!(id==129&&rv_has(owner,132)))return 1;
    static const uint8_t cards[RV_MAX_TRAIT+1]={
        [122]=13,[123]=15,[124]=15,[125]=1,[126]=15,[127]=3,[128]=13,[129]=1,
        [130]=2,[131]=15,[132]=2,[179]=3,[180]=15,[181]=13,[182]=1
    };
    row[0xad]=kind==RV_GOURD_SONG?13:cards[id];
    if(id==131||id==132)row[0xae]=13;
    return 1;
}
/* A projected four-slot page must match the whole bank before Reborn
 * will look up the job that taught a borrowed tier. Keep the final
 * partner loadout in the same career used by Help and recruitment. */
static EcProfile *rv_partner_profile(const uint8_t *ch){
    EcProfile *p=ec_match(ch,0);
    return p&&p->source==ch&&p->levels[0]==ch[0x4a]&&ch[0x50]==2?p:NULL;
}
static int rv_partner_same_skill(EsTable skills,unsigned id,unsigned old){
    const uint8_t *a=ssk_skill_row(skills,id),*b=ssk_skill_row(skills,old);
    return id==old||(a&&b&&(ssk_same_group(a,b)||
           es_choice_family(&skills,id,1)==es_choice_family(&skills,old,1)));
}
/* Restore only a missing entry from this very actor's generated roll.
 * Never reroll its jobs or overwrite a filled or hand-authored slot. */
static unsigned rv_restore_partner_roll(uint8_t *ch,EcProfile *p,EsTable skills,unsigned n){
    if(!p||p->source!=ch||ch[0x50]!=2||!skills.rows)return 0;
    unsigned restored=0;
    for(unsigned i=0;i<n;i++){
        unsigned id=p->slots[i];
        const uint8_t *rec=loadout_skill_at(ch,i);
        if(!(p->generated&(1u<<i))||(rec&&rv_u16(rec))||!id||id>=skills.count||
           id>=ES_BITMAP_CAPACITY||es_skill_rules[id]==2||p->origin[i]>=p->count)continue;
        unsigned j=0;
        for(;j<n;j++){
            const uint8_t *other=loadout_skill_at(ch,j);
            if(other&&rv_partner_same_skill(skills,id,rv_u16(other)))break;
        }
        if(j<n)continue;
        uint8_t value[LOADOUT_SKILL_SIZE]={0,0,1};
        memcpy(value,&p->slots[i],2);
        if(loadout_set_skill(ch,i,value))restored++;
    }
    return restored;
}
static void rv_trace_partner(const char *phase,const uint8_t *ch,unsigned kind){
    if(!rv_trace_encounters)return;
    uint16_t ids[LOADOUT_SLOTS]={0};
    unsigned n=es_slot_limit(ch),used=0;
    for(unsigned i=0;i<n;i++){
        const uint8_t *rec=loadout_skill_at(ch,i);
        if(rec&&(ids[i]=rv_u16(rec)))used++;
    }
    char line[216];
    snprintf(line,sizeof line,"Rivals: %s, stage %u, entry %u, companion %u, class %u, skills %u/%u [%u,%u,%u,%u,%u,%u,%u,%u].\r\n",
        phase,rv_pending.stage,ch[9],kind,ch[0x49],used,n,ids[0],ids[1],ids[2],ids[3],ids[4],ids[5],ids[6],ids[7]);
    mm_log(line);
}
/* These are normal, recruitable skills in ordinary slots. Use the spawned
 * level and the active project's learn table. Preserve proficiencies,
 * fixed skills and the stronger rank of a family already equipped. */
static void rv_partner_training(uint8_t *ch,unsigned kind,const uint8_t *row){
    if(!kind||kind>RV_LAST_ALLY||!ch[0x4a]||ch[0x50]!=2||ch[0x49]!=row[6])return;
    if(kind==RV_GOLEM&&row[6]>=36&&row[6]<=39)kind=RV_CLAY+row[6]-36;
    const uint16_t *wanted=rv_kinds[kind].skills;
    static const uint16_t knight[]={719,583},terror[]={667,501};
    if(kind==RV_SKEL&&row[6]==6)wanted=knight;
    if(kind==RV_SKEL&&row[6]==7)wanted=terror;
    EsTable people=es_table(0xd68340,84),jobs=es_table(0xd68338,144),skills=ssk_skills();
    if(!people.rows||!jobs.rows||!skills.rows||rv_u16(ch)>=people.count||ch[0x49]>=jobs.count)return;
    unsigned col=16+jobs.rows[ch[0x49]*jobs.stride+83],group=people.rows[rv_u16(ch)*people.stride+83];
    if(col>=skills.stride)return;
    EcProfile *career=rv_partner_profile(ch);
    unsigned keep=0,n=es_slot_limit(ch);
    unsigned changed=rv_restore_partner_roll(ch,career,skills,n);
    for(unsigned k=0;k<2;k++){
        uint16_t id=wanted[k];
        const uint8_t *s=ssk_skill_row(skills,id);
        if(!s||!s[2]||!s[col]||s[col]==255||s[col]>ch[0x4a]||(s[101]&&s[101]!=group)||
           (career&&id<ES_BITMAP_CAPACITY&&es_skill_rules[id]==2))continue;
        unsigned empty=n,automatic=n,have=n;
        for(unsigned i=0;i<n;i++){
            const uint8_t *rec=loadout_skill_at(ch,i);
            unsigned old=rec?rv_u16(rec):0;
            if(!old){if(empty==n)empty=i;continue;}
            const uint8_t *other=ssk_skill_row(skills,old);
            if(rv_partner_same_skill(skills,id,old)){have=i;break;}
            if(other&&!other[7]&&!(keep&(1u<<i))&&!rv_u16(row+0x22+4*i))automatic=i;
        }
        if(have<n){keep|=1u<<have;continue;}
        unsigned at=empty<n?empty:automatic;
        uint8_t rec[LOADOUT_SKILL_SIZE]={0,0,1};
        memcpy(rec,&id,2);
        if(at<n&&loadout_set_skill(ch,at,rec)){
            keep|=1u<<at;changed=1;
            if(career){
                career->slots[at]=id;
                career->origin[at]=0; /* Validated against this companion's own job above. */
                career->group[at]=rv_u16(s+0x58);
                career->generated|=(uint8_t)(1u<<at);
            }
        }
    }
    rv_partner_magic(ch,row,kind);
    if(changed)ep_refresh_skill_stats(ch);
}
/* Special attacks (type 4) need real loadout slots. Reconstruct the
 * same selection on every visit, independent of the campaign RNG. */
static unsigned rv_tide_roll(const RvPerson *p,uint16_t out[4]){
    static const uint16_t attacks[]={348,391,397,401};
    memcpy(out,attacks,sizeof attacks);
    uint32_t seed=p->id*0x85ebca6bu^p->origin*0x9e3779b9u^rv_sum(p->name,RV_NAME)^0x4f17e2a1u;
    unsigned n=2+rv_next(&seed)%2;
    for(unsigned i=0;i<n;i++){
        unsigned j=i+rv_next(&seed)%(4-i);
        uint16_t id=out[i];out[i]=out[j];out[j]=id;
    }
    return n;
}
/* Lobber is an AI command, so put one real rank in the loadout. */
static unsigned rv_lobber_rank(unsigned level){
    EsTable skills=ssk_skills();
    for(unsigned i=779+(level>=17)+(level>=27)+(level>=37);i>=779;i--){
        const uint8_t *s=ssk_skill_row(skills,i);
        if(s&&s[2]==4&&!s[7]&&rv_u16(s+4)==i+99)return i;
    }
    return 0;
}
/* Resolve equipped Lobber ranks in expanded slots. Reborn decides which
 * items are throwable, including any edits to the commodity table. */
static uint16_t rv_throw_rank(const uint8_t *u){
    uint16_t rank=((uint16_t (*)(const void *))(mm_base+0x340ad0))(u);
    if(rv_rush)rank=(uint16_t)rv_rush->throws(u,rank);
    const uint8_t *ch=u+VS_CHARACTER;
    const RvMember *m=rv_member(ch);
    if(!m||!rv_has(&m->who,RV_LOBBER)||u[VS_UNIT_SLOT]!=m->slot)return rank;
    /* The AI also evaluates a scratch copy of this unit. Read only
     * skills actually equipped, including the expanded slots. */
    if(!rank)for(unsigned i=0;i<es_slot_limit(ch);i++){
        const uint8_t *rec=loadout_skill_at(ch,i);
        unsigned id=rec?rv_u16(rec):0;
        if(id>=779&&id<=782){rank=(uint16_t)id;break;}
    }
    return rank;
}
static int rv_supply(unsigned id,unsigned operation){
    EsTable items=es_table(0xd68318,18),effects=es_table(0xd68348,0x62);
    if(!items.rows||!effects.rows||id>=items.count)return 0;
    const uint8_t *item=items.rows+id*items.stride;
    unsigned effect=rv_u16(item+4);
    return item[2]==32&&!item[12]&&!item[13]&&effect&&effect<effects.count&&
           effects.rows[effect*effects.stride+42]==operation;
}
static int rv_load_bag(uint16_t *bag,const RvPerson *p,unsigned level,unsigned element){
    static const uint8_t bands[][3]={{1,1,12},{7,2,13},{12,4,14},{17,5,16},
        {22,8,17},{27,8,20},{37,9,21},{47,11,23}};
    for(unsigned i=0;i<2;i++){
        unsigned id=0;
        for(unsigned j=0;j<sizeof bands/sizeof *bands&&level>=bands[j][0];j++)
            if(rv_supply(bands[j][1+i],i?5:2))id=bands[j][1+i];
        if(!id)return 0;
        bag[i]=rv_item_id(id);
    }
    unsigned seed=rv_sum(p->name,RV_NAME)^p->id;
    unsigned start=element>=1&&element<=8?element-1:seed%8;
    for(unsigned k=2;k<4;k++){
        unsigned id=0;
        for(unsigned j=0;j<8;j++){
            unsigned at=76+(start+j)%8;
            if((k==2||bag[2]!=rv_item_id(at))&&rv_supply(at,1)){id=at;break;}
        }
        if(!id)return 0;
        bag[k]=rv_item_id(id);
        start=id-76+1+seed%7;
    }
    for(unsigned i=0;i<rv_count(p);i++)if(rv_orb(p->earned[i])){
        unsigned orb=rv_orb_item(p->earned[i],p->id,p->origin,p->name);
        if(rv_supply(orb,1))bag[3]=rv_item_id(orb);
    }
    return 1;
}
/* Refill the live rival's own four slots. Never change a global commodity,
 * the player's inventory, a preview or the story encounter's loot table. */
static void rv_refill(uint8_t *ch,const RvPerson *p){
    uint16_t bag[4];
    if(!rv_has(p,RV_LOBBER)||!rv_load_bag(bag,p,ch[0x4a],ch[0x4d]))return;
    memcpy(ch+0x104,bag,sizeof bag);
    memset(ch+0x10c,0,8);
}
static void rv_tide_slots(uint8_t *ch,const RvPerson *p){
    unsigned lob=rv_has(p,RV_LOBBER)?rv_lobber_rank(ch[0x4a]):0;
    if(!lob&&!rv_has(p,RV_TIDE)&&!rv_has(p,RV_EMBER))return;
    uint16_t wanted[6];
    unsigned count=0,n=es_slot_limit(ch);
    if(lob)wanted[count++]=(uint16_t)lob;
    if(rv_has(p,RV_TIDE))count+=rv_tide_roll(p,wanted+count);
    if(rv_has(p,RV_EMBER))wanted[count++]=386;
    EsTable skills=ssk_skills();
    EcProfile *career=rv_partner_profile(ch);
    int changed=0;
    for(unsigned j=0;j<count;j++){
        uint16_t id=wanted[j];
        const uint8_t *s=ssk_skill_row(skills,id);
        if(!s||s[2]!=4||s[7])continue;
        unsigned at=n,score=0;
        for(unsigned i=0;i<n;i++){
            const uint8_t *rec=loadout_skill_at(ch,i);
            unsigned old=rec?rv_u16(rec):0;
            if(id==lob&&old>=779&&old<=782){at=old>=id?n:i;break;}
            if(old==id){at=n;break;}
            unsigned k=0;
            while(k<count&&wanted[k]!=old)k++;
            if(k<count)continue;
            const uint8_t *other=old?ssk_skill_row(skills,old):NULL;
            if(other&&other[7])continue; /* Keep weapon proficiency and finishers. */
            unsigned priority=!old?3:career&&(career->generated&(1u<<i))?2:1;
            if(priority>=score){at=i;score=priority;}
        }
        uint8_t rec[LOADOUT_SKILL_SIZE]={0,0,1};memcpy(rec,&id,2);
        if(at>=n||!loadout_set_skill(ch,at,rec))continue;
        changed=1;
        if(career){
            career->slots[at]=id;career->origin[at]=0;career->group[at]=rv_u16(s+0x58);
            career->generated&=(uint8_t)~(1u<<at);
        }
    }
    if(changed)ep_refresh_skill_stats(ch);
}
static int rv_prepare_companion(uint8_t x,uint8_t y,unsigned k){
    uint8_t *row=rv_companions[k];
    const RvPerson *owner=&rv_pending.members[k%RV_PARTY].who;
    RvPack *pack=rv_pending.packs+k%RV_PARTY;
    if(!rv_partner_row(rv_pet_kind(&rv_pending,k),owner,row)){
        if(k>=RV_PARTY||rv_templar(pack->ally)||rv_linked(pack->ally)||(owner->ally&&owner->bond==RV_TOGETHER))return 0;
        /* Older INIs have only the generic golem and gryphon. */
        unsigned fallback=rv_base_beast(pack->ally);
        if(!fallback)fallback=pack->ally==RV_DRAGON?RV_GRYPHON:rv_partner_kind(pack->ally);
        if(fallback>=RV_GUARD_WARRIOR)fallback=rv_living(pack->ally)?RV_SKEL:RV_FAERIE;
        if(fallback==pack->ally||!rv_partner_row(fallback,owner,row))return 0;
        pack->ally=(uint8_t)fallback;
        if(pack->second.kind==fallback)pack->second=(RvSecond){0};
    }
    uint16_t actor=0,sprite=0;
    /* Preserve the original same-body kin on pre-atlas suspends. */
    if(ra_ready&&ra_resume&&!(rv_pending.legacy[k%RV_PARTY]&128)&&rv_pet_kind(&rv_pending,k)==RV_SWORN)
        memcpy(row+2,owner->row+2,2);
    rv_fit_row(row,owner,x,y);
    vs_team_art(row,row[0x17],&actor,&sprite);
    if(rv_pet_kind(&rv_pending,k)==RV_SHADE)sprite=(uint16_t)rv_shadow_sprite(owner);
    if(!actor||!sprite)return 0;
    ((void (*)(void *,unsigned,unsigned))(mm_base+0x2efac0))((uint8_t *)rv_scene+0x1d820,sprite,actor);
    return 1;
}
/* Change the body only. The saved class continues to own permissions,
 * AI and equipment. No global race or job records are edited. */
static int rv_raise(RvPerson *p){
    /* An upgraded soldier rises in the ordinary class: skeletons and ghosts have no other. The person remembers the old one. */
    unsigned tid=rv_base_body(rv_u16(p->row+2)),was=p->row[6],job=rv_job(p);
    if(tid<159||tid>166||job<1||job>16||!p->meetings||!p->name[0]||rv_legend_body(p))return 0;
    uint32_t seed=rv_cast.seed^p->id*0x85ebca6bu^p->last;
    unsigned kind=(rv_role(job)&12)&&(rv_rules.test||rv_roll(&seed,50))?RV_GHOST:RV_SKEL;
    RvPerson next=*p;
    uint8_t *row=next.row;
    rv_set_body(row,(kind==RV_SKEL?183:191)+tid-159);row[6]=(uint8_t)job;
    rv_fit_row(row,p,p->row[10],p->row[11]);
    row[12]=p->row[12];row[0x98]=p->row[0x98];row[0x9a]=1;
    next.former=(uint8_t)was;next.last_fate=RV_RISEN;
    if(!rv_can_deploy(&next))return 0;
    uint16_t actor=0,sprite=0;
    vs_team_art(row,row[0x17],&actor,&sprite);
    if(!actor||!sprite)return 0;
    *p=next;
    if(rv_rules.test)rv_log(kind==RV_SKEL?"skeleton return":"ghost return",rv_pending.stage,p->id,row[6]);
    return 1;
}
#include "rival_forms.h"
extern int psp_owns_planner;
static uint8_t *rv_primary(void);
static uint8_t *rv_ptr(const void *p);
#include "rival_feuds.h"
#include "rival_intent.h"
static int rv_undead_trial(const RvPerson *p){
    return rv_rules.test&&rv_pending.stage==220&&rv_phorampa_trial(p->origin)&&
        p->meetings==5&&(p->row[6]==14||p->row[6]==3)&&
        p->last_fate>=RV_FELL&&p->last_fate<=RV_STRUCK;
}
/* A suspend load reads RVL1 first, then rebuilds the initial scene and
 * finally restores native actors. Keep the saved encounter on exactly
 * that rebuild. A later visit to the same map gets a fresh encounter. */
static int rv_matching_resume(unsigned stage,unsigned signature,unsigned rows,const uint8_t *tiles,unsigned nt){
    const RvEncounter *e=&rv_pending;
    if(!rv_resume_pending||!e->ready||e->settled||e->stage!=stage||e->signature!=signature||
       (rv_extra_count(e)>nt&&!(ra_ready&&(e->legacy[0]&128)))||rows+rv_extra_count(e)>50||
       (rv_discovering(e)&&e->discovery.rows!=rows))return 0;
    for(unsigned i=0;i<e->count;i++){
        const RvMember *m=e->members+i;
        if(m->index!=rows+i||m->seat>=RV_CAST||m->who.id!=rv_cast.cast[m->seat].id||
           !rv_can_deploy(&m->who))return 0;
        unsigned j=0;
        while(j<nt&&memcmp(m->who.row+10,tiles+2*j,2))j++;
        if(j==nt&&!(ra_ready&&(e->legacy[i]&128)))return 0;
    }
    return 1;
}
static int rv_omitted(unsigned stage){
    if(rv_own)return 0;                      /* the list is about the story's battles */
    wchar_t key[16];
    swprintf(key,16,L"%u",stage);
    return GetPrivateProfileIntW(L"RivalOmissions",key,0,rv_config)==1;
}
static void rv_load(uint8_t *scene,const uint8_t *descriptor){
    ((void (*)(uint8_t *,const uint8_t *))(mm_base+0x2ef910))(scene,descriptor);
    if(!rv_live)return;
    rh_file_sightings();
    if(rh_sites)rh_sites->enter(1);
    const unsigned stage=rv_u32(descriptor),n=rv_u32(scene+0x1da70);
    const uint8_t *sheet;uint8_t *rows,tiles[RV_PLACES*2];
    memcpy(&sheet,scene+0x1da78,sizeof sheet);memcpy(&rows,scene+0x1da68,sizeof rows);
    rv_scene=NULL;
    rv_recruit_trace=0;
    rv_status_index(NULL);
    memset(rv_rewinds,0,sizeof rv_rewinds);
    if(stage<4||stage>=540||stage!=rv_u32(scene+0x1d80c)||!n||n>=50||
        !mm_readable(sheet,230)||!mm_readable(rows,n*RV_ROW)){
        rv_resume_pending=0;
        memset(&rv_pending,0,sizeof rv_pending);
        memset(&rv_lines,0,sizeof rv_lines);
        return;
    }
    unsigned signature=rv_signature(rows,n),nt=rv_tiles(stage,signature,tiles);
    ra_read(stage,signature,rows,n);
    int old_suspend=rv_resume_pending&&rv_pending.stage==stage&&rv_pending.signature==signature&&
                    rv_pending.count&&!(rv_pending.legacy[0]&128);
    if(old_suspend&&ra_ready){
        uint8_t prev[RV_PLACES*2];
        unsigned np=rv_read_tiles(stage,signature,prev,3);
        if(np){nt=np;memcpy(tiles,prev,nt*2);}
    }
    int resume=rv_matching_resume(stage,signature,n,tiles,nt);
    if(!ra_ready&&!ra_legacy()&&!resume)nt=0;
    ra_resume=resume;
    if(!resume)memset(&rh_pending,0,sizeof rh_pending);
    if(ra_ready&&!resume&&nt>=3){
        /* Candidate count is not an actor limit. The joint packing pass
         * chooses final positions after each party's actual size is known. */
        while(nt<RV_PLACES){memcpy(tiles+2*nt,tiles,2);nt++;}
    }
    rv_resume_pending=0;
    memset(rv_resume_names,0,sizeof rv_resume_names);
    /* A saved lineup owns its actors. For fresh, omitted battles bypass
     * discovery, arrivals and victory bookkeeping, even at forced odds. */
    if(!resume&&rv_omitted(stage)){
        ra_ready=ra_resume=0;
        memset(&rv_pending,0,sizeof rv_pending);
        memset(&rv_lines,0,sizeof rv_lines);
        return;
    }
    if(resume){
        /* The first slot can still have its previous partner's fate for
         * the reunion line. Its current name is already the new actor's. */
        for(unsigned k=0;k<RV_PETS;k++)if(rv_pet_joined(&rv_pending,k)){
            rv_resume_names[k]=k<RV_PARTY?rv_pending.members[k].who.ally_name:
                rv_pending.packs[k%RV_PARTY].second.name;
        }
        rv_pending.arrived=0;
        for(unsigned i=0;i<rv_pending.count;i++){
            RvMember *m=rv_pending.members+i;
            m->slot=255;
            rv_pending.packs[i].joined=0;
            rv_pending.packs[i].second.state&=~RV_JOINED;
            if(rv_trace_encounters)rv_log("restored turn flags",stage,m->who.id,m->turn_flags);
        }
    }else{
        memset(&rv_lines,0,sizeof rv_lines);
        /* Earlier previews could save a lost first oath beside a survivor.
         * Never reorder the actual slots of a suspended battle. */
        for(unsigned j=0;j<RV_CAST;j++)rv_order_bonds(rv_cast.cast+j,rv_cast.seconds+j);
        /* Same map after a retreat is a new attempt. Draw once for its whole
         * lineup, leaving the saved campaign RNG untouched until victory.
         * A suspend restores the plan above, including an empty lineup. */
        const uint32_t entry_roll=rv_rules.test?0:rv_entry_again?rv_entry_again:rv_seed();
        rv_arrival_roll=entry_roll;
        rv_plan(&rv_cast,&rv_pending,&rv_rules,stage,sheet,battle_capacity_unit_count(),rows,n,tiles,nt,entry_roll);
#ifdef RV_OFFLINE_FIXTURES
        rv_forms_trial(sheet,n,tiles,nt);
#endif
        rv_rematch(sheet,n,tiles,nt);
        rv_open_feuds();
        rv_call_entry();
    }
    memset(rv_ai_seen,0,sizeof rv_ai_seen);
    rv_comparisons=0;
    rv_wound_trace=0;
    memset(rv_duel_trace,0,sizeof rv_duel_trace);
    rv_bounds();
    rv_scene=scene;rv_rows=n;
    if(rv_rules.test||rv_trace_encounters){
        char line[160];
        snprintf(line,sizeof line,"Rivals: stage %u, roster %08x, %u verified tiles, %u free slots, %u rivals, watching defeats %s.\r\n",
                 stage,rv_signature(rows,n),nt,rv_space(sheet,battle_capacity_unit_count(),n),
                 (unsigned)rv_pending.count,rv_discovering(&rv_pending)?"yes":"no");
        mm_log(line);
    }
    for(unsigned i=0;i<rv_pending.count;i++){
        /* Older playtest saves already settled the fifth encounter. Only
         * transform the pending copy on this test map until victory. */
        RvPerson *candidate=&rv_pending.members[i].who;
        if(!resume&&rv_undead_trial(candidate))rv_raise(candidate);
        if(!resume)rv_reconcile(candidate);
        const RvPerson *p=&rv_pending.members[i].who;
        uint16_t actor=0,sprite=0;
        if(!rv_can_deploy(p)){
            rv_pending.count=(uint8_t)i;rv_log("invalid roster row",stage,p->id,p->row[6]);break;
        }
        vs_team_art(p->row,p->row[0x17],&actor,&sprite);
        if(!actor||!sprite){
            rv_pending.count=(uint8_t)i;rv_log("actor or sprite unavailable",stage,p->id,p->row[6]);break;
        }
        ((void (*)(void *,unsigned,unsigned))(mm_base+0x2efac0))(scene+0x1d820,sprite,actor);
    }
    rv_prepare_calls();
    if(ra_ready&&!(resume&&old_suspend)){
        for(unsigned k=0;k<RV_PETS;k++)if(rv_pet_kind(&rv_pending,k)&&!rv_prepare_companion(0,0,k)){
            if(!resume&&ra_leaders_first())ra_leave_companion(k);
            else while(rv_pending.count>k%RV_PARTY)ra_trim();
        }
        ra_place(NULL,resume);
        return;
    }
    /* Reserve every rival tile before assigning the nearest open squares.
     * The same order is used on suspend and for the appended roster rows. */
    /* Older three-square layouts reserve the third position beside the
     * first. Keep the original flank assignments for those projects. */
    if(!resume&&nt==3&&rv_pending.count==2&&rv_pending.packs[1].ally){
        memcpy(rv_pending.members[0].who.row+10,tiles+2,2);
        memcpy(rv_pending.members[1].who.row+10,tiles,2);
    }
    uint8_t used[RV_PLACES]={0};
    for(unsigned i=0;i<RV_PARTY;i++){
        if(i>=rv_pending.count){rv_pending.packs[i]=(RvPack){0};continue;}
        for(unsigned j=0;j<nt;j++)
            if(!memcmp(rv_pending.members[i].who.row+10,tiles+2*j,2))used[j]=1;
    }
    for(unsigned k=0;k<RV_PETS;k++)if(rv_pet_kind(&rv_pending,k)){
        const uint8_t *pos=rv_pending.members[k%RV_PARTY].who.row+10;
        unsigned at=nt,best=UINT32_MAX;
        for(unsigned j=0;j<nt;j++)if(!used[j]){
            int dx=pos[0]-tiles[j*2],dy=pos[1]-tiles[j*2+1];
            unsigned score=(unsigned)(dx*dx+dy*dy);
            if(score<best){best=score;at=j;}
        }
        RvPack *pack=rv_pending.packs+k%RV_PARTY;
        if(at<nt&&rv_prepare_companion(tiles[at*2],tiles[at*2+1],k))used[at]=1;
        else if(k>=RV_PARTY)pack->second=(RvSecond){0};
        else *pack=(RvPack){0};
    }
}
static uint8_t *rv_units(uint8_t *battle){
    if(!mm_readable(battle,0x1b50))return NULL;
    uint8_t *pool;
    memcpy(&pool,battle+0x1b48,sizeof pool);
    return mm_readable(pool,(size_t)battle_capacity_unit_count()*VS_UNIT_STRIDE)?pool:NULL;
}
static uint8_t *rv_primary(void){
    /* Same base context as 345620, with a null check for scene transitions. */
    uint8_t *battle;
    memcpy(&battle,mm_base+0xd6ad30,sizeof battle);
    return battle?rv_units(battle):NULL;
}
/* The appended companion has a unique roster index. Bind it to the
 * actual donor and native name as well, including after suspend. */
static RvMember *rv_bonded_actor(const uint8_t *ch,unsigned team){
    RvEncounter *e=&rv_pending;
    if(!rv_live||!e->arrived||e->settled||!ch||ch[8]!=2||ch[0x50]!=team)return NULL;
    unsigned k=rv_pet_key(e,ch);
    if(k>=RV_PETS)return NULL;
    const uint8_t *donor=rv_companions[k];
    if(!donor[6]||rv_u16(ch)!=rv_u16(donor+2)||ch[0x49]!=donor[6])return NULL;
    RvMember *m=e->members+k%RV_PARTY;
    unsigned name=k>=RV_PARTY?e->packs[k%RV_PARTY].second.name:m->who.ally_name;
    return !name||name==rv_u16(ch+2)?m:NULL;
}
static RvMember *rv_partner(const uint8_t *ch){return rv_bonded_actor(ch,2);}
/* The enemy death roll reads the entry synchronously at 39fa80.
 * Supply one temporary row at that call, leaving Steal's handler, the
 * native RNG, bags, Chariot and the Stilled/exorcised gate in charge. */
/* One draw for a given rival and encounter. Preview, loot, a repeated
 * lethal hit and settlement must agree even on a multi-target blow. */
static unsigned rv_final_draw(const RvMember *m){
    uint32_t s=rv_cast.seed^rv_pending.signature^0xa638e671u^(m->who.id*0x9e3779b9u);
    rv_next(&s);
    return rv_next(&s)%100;
}
static unsigned rv_verdict(const RvMember *m){
    unsigned roll=rv_final_draw(m);
    if(roll<rv_rules.finalStone)return RV_STONE_FADE;
    return rv_rules.test||roll<rv_rules.finalStone+rv_rules.apparent?RV_APPARENT:RV_LAST_FALL;
}
static int rv_uses_stone(const RvMember *m){
    return m->who.meetings&&!rv_form(&m->who)&&rv_verdict(m)==RV_STONE_FADE;
}
/* Whose loot a unit has. Shadows and whoever was called into the battle have none. */
static unsigned rv_carrier(const uint8_t *u){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return RV_CARRIERS;
    const uint8_t *ch=u+VS_CHARACTER;
    const RvMember *m=rv_member(ch);
    if(m)return m->who.meetings&&m->slot==u[VS_UNIT_SLOT]?(unsigned)(m-rv_pending.members):RV_CARRIERS;
    unsigned k=rv_pet_key(&rv_pending,ch);
    return k<RV_PETS&&rv_pet_kind(&rv_pending,k)!=RV_SHADE&&rv_partner(ch)?RV_PARTY+k:RV_CARRIERS;
}
/* At the end of a turn: the planned move, if its unit now stands somewhere else. Whoever fell since has everything with them. */
static void rv_stepped(uint8_t *battle){
    if(!rv_step.live)return;
    rv_step.live=0;
    uint8_t *pool=rv_loot&&battle&&battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e]?rv_units(battle):NULL;
    const uint8_t *u=pool&&rv_step.slot<battle_capacity_unit_count()?pool+rv_step.slot*VS_UNIT_STRIDE:NULL;
    int went=u&&rv_u16(u+0x148)&&rv_u32(u+0x14)!=rv_step.from;
    unsigned who=went?rv_carrier(u):RV_CARRIERS;
    if(who<RV_CARRIERS)rv_loot->ran(battle,who,rv_step.from);
}
static int rv_roll_gear(void *manager,const uint8_t *entry,uint8_t *unit,uint32_t *rng){
    uint8_t copy[RV_ROW];
    if(entry&&unit&&rv_live&&rv_pending.arrived&&!rv_pending.settled){
        const uint8_t *ch=unit+VS_CHARACTER;
        const RvMember *m=rv_member(ch);
        if(m&&m->slot!=unit[VS_UNIT_SLOT])m=NULL;
        if(!m){
            /* Sworn Kin are mortal and keep their existing shared reward.
             * A Shadow borrows combat traits only. */
            unsigned k=rv_pet_key(&rv_pending,ch);
            if(k<RV_PETS&&rv_pet_kind(&rv_pending,k)==RV_SWORN)m=rv_partner(ch);
        }
        if(m&&m->who.meetings&&rv_weapon_tier(&m->who)&&
           (m->slot!=unit[VS_UNIT_SLOT]||!rv_uses_stone(m))){
            memcpy(copy,entry,sizeof copy);
            rv_weapon_drop(ch,&m->who,copy);
            entry=copy;
        }
        unsigned who=rv_loot?rv_carrier(unit):RV_CARRIERS;
        if(who<RV_CARRIERS){
            if(entry!=copy)memcpy(copy,entry,sizeof copy);
            rv_loot->fell(who,unit+VS_CHARACTER,copy);
            entry=copy;
        }
    }
    return ((int (*)(void *,const uint8_t *,uint8_t *,uint32_t *))(mm_base+0x39fa80))
        (manager,entry,unit,rng);
}
/* Reborn tests eligibility before asking for a percentage. The forecast
 * can refer to a projected actor. Require a matching live companion too.
 * Never touch the real actor's conditions or bypass the family check. */
static int rv_recruit_check(const uint8_t *skill,const uint8_t *caster,const uint8_t *target){
    /* Forecast copies and the guaranteed recruitment option use this
     * gate too. An oath cannot be bypassed by a class or status retry. */
    if(target&&(rv_sworn_owner(target+VS_CHARACTER)||rv_called_unit(target+VS_CHARACTER)))return 3;
    typedef int (*Check)(const uint8_t *,const uint8_t *,const uint8_t *);
    Check eligible=(Check)(mm_base+0x452240);
    int native=eligible(skill,caster,target);
    if(!target||!caster||!skill||caster[0x188]!=1||!rv_pending.arrived)return native;
    if(!rv_rules.test&&!mm_guaranteed_recruit_active&&native!=3)return native;
    RvMember *m=rv_partner(target+VS_CHARACTER);
    unsigned slot=target[VS_UNIT_SLOT];
    if(slot>=battle_capacity_unit_count())return native;
    const uint8_t *pool=rv_primary();
    if(!pool)return native;
    const uint8_t *live=pool+slot*VS_UNIT_STRIDE;
    if(!m||live[VS_UNIT_SLOT]!=slot||rv_partner(live+VS_CHARACTER)!=m||live[VS_CHARACTER+9]!=target[VS_CHARACTER+9]){
        if(rv_rules.test&&rv_recruit_trace!=UINT32_MAX&&
           (m||rv_pet_key(&rv_pending,live+VS_CHARACTER)<RV_PETS)){
            rv_recruit_trace=UINT32_MAX;
            rv_log("companion recruitment identity mismatch",rv_pending.stage,slot,rv_u16(target+VS_CHARACTER));
        }
        return native;
    }
    /* Stock Vartan and elite beast classes can be marked unpersuadable.
     * Ask the game again with the ordinary class of this exact family on
     * a forecast copy. Reborn still checks tribe, status, gear and faction.
     * No change to a class table, the real actor or the actual odds. */
    unsigned pet=rv_pet_key(&rv_pending,live+VS_CHARACTER);
    if(pet>=RV_PETS)return native;
    unsigned kind=rv_pet_kind(&rv_pending,pet);
    unsigned parent=rv_base_beast(kind);
    unsigned actualJob=rv_kinds[kind].job;
    unsigned proxy=parent?rv_kinds[parent].job:actualJob==58?5:0;
    if(native==3&&proxy&&skill[0]==4&&live[0x10]&&target[0x10]&&
       !target[VS_CHARACTER+10]&&!live[VS_CHARACTER+10]){
        EsTable jobs=es_table(0xd68338,0x90);
        unsigned job=target[VS_CHARACTER+0x49];
        if(jobs.rows&&job<jobs.count&&proxy<jobs.count&&job==actualJob&&
           !jobs.rows[job*jobs.stride+93]){
            uint8_t copy[VS_UNIT_STRIDE];
            memcpy(copy,target,sizeof copy);copy[VS_CHARACTER+0x49]=(uint8_t)proxy;
            int alt=eligible(skill,caster,copy);
            if(!alt)return 0;
            if(!mm_guaranteed_recruit_active)return native;
        }else proxy=0;
    }else proxy=0;
    int result=native;
    int checked=native;
    unsigned state=rv_u32(target+VS_CONDITIONS);
    /* Sleep, Petrify, Stop, Curse and Frighten can invalidate a living
     * beast even at 1 HP. Retain Stilled, KO, control and team restrictions. */
    const unsigned soft=(1u<<4)|(1u<<11)|(1u<<14)|(1u<<21)|(1u<<22);
    if(mm_guaranteed_recruit_active&&native==3&&skill[0]==4&&(state&soft)&&
       live[0x10]&&rv_u16(live+0x148)&&target[0x10]&&rv_u16(target+0x148)&&
       !target[VS_CHARACTER+10]&&!live[VS_CHARACTER+10]){
        uint8_t copy[VS_UNIT_STRIDE];
        memcpy(copy,target,sizeof copy);
        if(proxy)copy[VS_CHARACTER+0x49]=(uint8_t)proxy;
        unsigned remaining=state&~soft;
        memcpy(copy+VS_CONDITIONS,&remaining,sizeof remaining);
        checked=eligible(skill,caster,copy);
        if(checked==0)result=0;
    }
    if(rv_rules.test){
        unsigned id=rv_u16(skill+2);
        unsigned trace=state^(id<<12)^(slot<<24)^((native+1u)<<4)^(unsigned)checked;
        if(trace!=rv_recruit_trace){
            rv_recruit_trace=trace;
            const uint8_t *ch=target+VS_CHARACTER;
            const uint8_t *row=((const uint8_t *(*)(const uint8_t *))(mm_base+0x333c00))(ch);
            unsigned gear=((unsigned (*)(const uint8_t *))(mm_base+0x3416c0))(target);
            EsTable jobs=es_table(0xd68338,0x90),units=es_table(0xd68340,0x54);
            unsigned job=ch[0x49],tid=rv_u16(ch);
            int byJob=jobs.rows&&job<jobs.count&&jobs.rows[job*jobs.stride+0x5d];
            int byRace=units.rows&&tid<units.count&&units.rows[tid*units.stride+20];
            const char *why=native==0?"eligible":result==0?"temporary condition waived":
                checked==1?"skill family":checked==2?"command":state&0x1e7u?"condition":
                target[0x18a]&128?"actor flag":gear?"equipment":target[0x186]&64?"protected":
                !byJob?"class":!byRace?"template":row&&row[0x9a]==1?"battle entry":
                state&soft?"condition":"other";
            char text[256];
            snprintf(text,sizeof text,"Rivals: companion recruitment %s, slot %u, template %u, class %u, skill %u, conditions %08x, actor flags %02x/%02x, gear %u, entry lock %d, native %d, result %d, cheat %d.\r\n",
                     why,slot,tid,job,id,state,target[0x186],target[0x18a],gear,row?(int)row[0x9a]:-1,native,result,mm_guaranteed_recruit_active);
            mm_log(text);
        }
    }
    return result;
}
static int rv_watching(void){
    return rv_discovering(&rv_pending)&&rv_pending.discovery.armed;
}
/* Only the map's original soldiers qualify. The fade or the final board
 * must independently prove the defeat after a real zero-HP loss. */
static int rv_original_actor(const uint8_t *u){
    const uint8_t *ch=u+VS_CHARACTER;
    if(rv_rush&&rv_rush->name(ch))return 0;
    if(ch[8]!=2||ch[9]>=rv_pending.discovery.rows||ch[0x50]!=2||ch[10]||
       rv_u16(ch+0x10)||!rv_actual(rv_primary(),u))return 0;
    const uint8_t *battle=rv_ptr(u+0x728);
    return battle&&battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e];
}
static void rv_origin_hit(const uint8_t *ch,unsigned cause,const uint8_t *source){
    const uint8_t *u=ch-VS_CHARACTER;
    if(!rv_original_actor(u))return;
    RvLoss *loss=rv_pending.discovery.loss+ch[9];
    if(loss->confirmed)return;
    *loss=(RvLoss){.slot=u[VS_UNIT_SLOT],.cause=(uint8_t)cause};
    if(source&&source!=u&&rv_actual(rv_primary(),source)){
        loss->bane=rv_identity(source);
        if(loss->bane)loss->tribe=(uint8_t)rv_tribe(source);
    }
}
static void rv_record_finish(const uint8_t *ch,unsigned cause){
    RvMember *m=rv_member(ch);
    if(!m||m->slot>=battle_capacity_unit_count())return;
    const uint8_t *pool=rv_primary();
    if(!pool||ch!=pool+m->slot*VS_UNIT_STRIDE+VS_CHARACTER)return;
    unsigned shift=2*(unsigned)(m-rv_pending.members);
    RvPursuit *plan=rv_pending.plans+(m-rv_pending.members);
    plan->bane=0;plan->tribe=0;plan->outcome=0;
    if(rv_trace_encounters&&cause){
        char line[224];
        snprintf(line,sizeof line,"Rivals: lethal hit, stage %u, soldier %u, slot %u, path %u, action %u, id %u, effect %u, spell cause %u, credited %s.\r\n",
            rv_pending.stage,m->who.id,m->slot,rv_spell.path,rv_spell.action,rv_spell.id,rv_spell.effect,rv_spell.cause,
            cause==RV_AIR?"Air":cause==RV_WATER?"Water":cause==RV_TICK?"poison":cause==RV_HIT?"direct":rv_form(&m->who)?"exorcism":"Dark");
        mm_log(line);
    }
    plan->air=cause==RV_AIR;
    plan->water=cause==RV_WATER;
    plan->scar=cause>RV_WATER&&cause<=RV_LAST_CAUSE?cause-RV_WATER:0;
    plan->bereaved=0;
    if(cause&&cause!=RV_TICK)for(unsigned j=0;j<2;j++){
        unsigned k=(unsigned)(m-rv_pending.members)+j*RV_PARTY;
        unsigned kind=rv_pet_kind(&rv_pending,k);
        if(rv_pet_joined(&rv_pending,k)&&(*rv_pet_flags(&rv_pending,k)&RV_PET_LOST)&&
           !rv_linked(kind)&&!rv_living(kind)&&rv_partner_kind(kind)==RV_GRYPHON)
            plan->bereaved|=1u<<j;
    }
    if(plan->air||plan->water||plan->scar)cause=RV_HIT; /* Preserve direct-hit credit in the two-bit finish. */
    if(plan->event>=RV_FADED)plan->event=0;
    rv_pending.finishes=(uint8_t)((rv_pending.finishes&~(3u<<shift))|(cause<<shift));
    if(cause&&rv_rules.test)rv_log(cause==RV_EXORCISED?(rv_form(&m->who)?"undead final fade":"lethal Dark spell"):
        cause==RV_TICK?"lethal poison":"lethal hit",rv_pending.stage,m->who.id,m->slot);
}
#include "rival_scars.h"
/* The HP routine returns actual loss. The caller retains the source in R14.
 * A later hit after revival supersedes any earlier lethal event. */
static int rv_damage(uint8_t *ch,int amount,const void *source){
    uint8_t *target=ch-VS_CHARACTER,*actor=(uint8_t *)source;
    int finisher=0,landing=rv_landing==target,verified=0;
    unsigned family=0;
    if(rv_live&&!rv_pending.settled&&(rv_pending.arrived||rv_watching())&&amount>0&&
       (landing||(rv_spell.path&&source))){
        const uint8_t *pool=rv_primary();
        if(rv_actual(pool,target)&&(landing||rv_actual(pool,actor))){
            const uint8_t *battle=rv_ptr(target+0x728);
            verified=battle&&battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e];
            /* Old Wound is already included in the native damage packet. */
            if(verified&&!landing)family=rv_attack_family(&rv_spell,&finisher);
        }
    }
    int lost=((int (*)(uint8_t *,int))(mm_base+0x334140))(ch,amount);
    if(lost>0&&rv_rush&&source&&source!=target&&rv_rush_real(target)&&rv_rush_real(source))
        rv_rush->blow(target,actor,rv_rush_cmd);
    if(lost<=0||!rv_live||rv_pending.settled)return lost;
    int lethal=!rv_u16(ch+0x10);
    unsigned cause=source&&lethal?RV_HIT:RV_UNKNOWN;
    if(rv_spell.path==2){
        const uint8_t *pool=rv_primary(),*u=ch-VS_CHARACTER;
        if(!rv_actual(pool,u)||!rv_actual(pool,source))return lost;
        const uint8_t *battle=rv_ptr(u+0x728);
        if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e])return lost;
    }
    if(verified&&!landing&&rv_pending.arrived){
        rv_after_blow(target,actor,family);
        if(lethal&&target[0x188]==1&&actor[0x188]==2&&rv_u16(actor+0x148)){
            RvMember *reaper=rv_member(actor+VS_CHARACTER);
            if(reaper&&rv_has(&reaper->who,RV_REAPER)){
                unsigned gain=(rv_u16(actor+VS_CHARACTER+0x12e)+3)/4;
                int restored=((int (*)(uint8_t *,int))(mm_base+0x334160))(actor+VS_CHARACTER,gain);
                /* Same HP popup as Reborn's 3420d0 recovery path. Only
                 * display the capped delta already applied above. */
                if(restored>0)((void (*)(uint8_t *,unsigned,int,unsigned,unsigned,unsigned))
                    (mm_base+0x2e9e90))(actor,2,restored,1,0,0);
                if(rh_enabled&&vs_native_name&&reaper->slot==actor[VS_UNIT_SLOT]&&rv_identity(target))
                    rh_named_deed((unsigned)(reaper-rv_pending.members),rv_pending.stage,RV_REAPER,
                                  vs_native_name(ch),restored>0?(unsigned)restored:0);
                if(rv_trace_encounters)rv_log("Reaper HP recovered",rv_pending.stage,reaper->who.id,restored);
            }
        }
    }
    if(verified&&lethal&&landing)cause=RV_CHASM;
    else if(verified&&lethal&&finisher&&actor[0x188]==1)cause=RV_FINISH_BASE+family;
    else if(cause==RV_HIT&&rv_spell.cause){
        const uint8_t *actor=source,*pool=rv_primary();
        if(rv_actual(pool,actor)&&actor[0x188]==1){
            RvMember *m=rv_member(ch);
            if(rv_spell.cause>=RV_AIR)cause=rv_spell.cause;
            else if(m&&!rv_form(&m->who)&&!rv_legend_body(&m->who))cause=RV_DARK;
        }
    }
    if(rv_watching()&&lethal)rv_origin_hit(ch,cause>=RV_AIR?cause:RV_HIT,source);
    if(rv_pending.arrived){
        /* Remove credit for an earlier blow if a revived companion later
         * falls without a direct attacker. Simulation copies never count. */
        if(rh_enabled&&lethal&&ch[8]==2&&rv_actual(rv_primary(),target)){
            unsigned k=rv_pet_key(&rv_pending,ch);
            if(k<RV_PETS)rh_pending.blows[RV_PARTY+k]=(RhBlow){0};
        }
        rv_record_finish(ch,cause);
        if(source&&(rv_rules.test||!rv_u16(ch+0x10)))rv_witness(ch,source,lost);
    }
    return lost;
}
/* Only the status damage path knows which condition dealt the damage.
 * EBX holds the status, result+8 the actual loss, +12 the requested loss. */
static uint8_t *rv_periodic(uint8_t *result,unsigned mode,unsigned id){
    if(rv_live&&(rv_pending.arrived||rv_watching())&&(id==15||id==16)&&(int32_t)rv_u32(result+8)>0){
        uint8_t *unit;
        memcpy(&unit,result,sizeof unit);
        if(unit&&!rv_u16(unit+0x148)){
            if(rv_watching())rv_origin_hit(unit+VS_CHARACTER,RV_TICK,NULL);
            if(rv_pending.arrived){
                rv_record_finish(unit+VS_CHARACTER,RV_TICK);
                if(rh_enabled&&unit[VS_CHARACTER+8]==2&&rv_actual(rv_primary(),unit)){
                    unsigned k=rv_pet_key(&rv_pending,unit+VS_CHARACTER);
                    if(k<RV_PETS)rh_pending.blows[RV_PARTY+k]=(RhBlow){0};
                }
            }
        }
    }
    return ((uint8_t *(*)(uint8_t *,unsigned))(mm_base+0x33d770))(result,mode);
}
static void rv_snapshot(void *state,uint8_t *section,uint8_t *battle){
    ((void (*)(void *,uint8_t *))(mm_base+0x475b20))(state,section);
    if(!rv_live||(!rv_pending.arrived&&!rv_watching())||rv_pending.settled)return;
    const uint8_t *pool=rv_units(battle);
    if(!pool||pool!=rv_primary())return;
    const uint8_t *actors=section-0x3f34;
    if(mm_readable(actors,0x3480)){
        unsigned index=rv_lines.next;
        rv_lines.next=(index+1)%RV_HISTORY;
        RvRewind *r=rv_rewinds+index;
        *r=(RvRewind){.actors=battle_capacity_history_key(actors,rv_sum(actors,0x3480)),.finishes=rv_pending.finishes,.valid=1};
        r->report=rh_pending;
        for(unsigned k=0;k<RV_PETS;k++)r->partner_flags[k]=*rv_pet_flags(&rv_pending,k);
        RvLineStamp *stamp=rv_lines.turns+index;
        *stamp=(RvLineStamp){.actors=r->actors,.valid=1};
        if(rv_watching())r->discovery=rv_pending.discovery;
        memcpy(r->plans,rv_pending.plans,sizeof r->plans);
        for(unsigned i=0;i<rv_pending.count;i++){
            r->turns[i]=rv_pending.members[i].turn_flags;
            stamp->said[i]=(r->turns[i]&RV_SAID)|(r->partner_flags[i]&RV_REPLIED)|(rv_pending.plans[i].calls<<RV_CALL_SHIFT);
        }
    }
}
static void rv_rewind(void *state,uint8_t *section,uint8_t *battle){
    ((void (*)(void *,uint8_t *))(mm_base+0x4759d0))(state,section);
    if(!rv_live||(!rv_pending.arrived&&!rv_watching())||rv_pending.settled)return;
    const uint8_t *pool=rv_units(battle),*actors=section-0x3f34;
    if(!pool||pool!=rv_primary())return;
    rv_stance.id=0;rv_called_turn=0;
    ff_end_reveal(ff_reveal_owner);
    rv_clear_arrival();
    rv_cancel_stone_wait();
    /* A newly loaded suspend has no local snapshots yet. Its saved evidence
     * remains valid for the same fallen actors during initial restoration. */
    unsigned saved=rv_pending.finishes;
    rv_pending.finishes=0;
    if(!mm_readable(actors,0x3480)){
        if(rv_watching())rv_pending.discovery.armed=0;
        return;
    }
    unsigned key=battle_capacity_history_key(actors,rv_sum(actors,0x3480)),seen=0,cause=0,any=0,ambiguous=0;
    uint8_t turns[RV_PARTY]={0},partner_flags[RV_PETS]={0};
    int disputed=0;
    RhPending observation={0};
    RvPursuit saved_plans[RV_PARTY]={0};
    const RvDiscovery *prior=NULL;
    const RvLineStamp *spoken=NULL;
    for(unsigned i=0;i<RV_HISTORY;i++){
        /* Newest matching stamp wins when a turn was replayed. */
        const RvLineStamp *stamp=rv_lines.turns+(rv_lines.next+i)%RV_HISTORY;
        if(stamp->valid&&stamp->actors==key)spoken=stamp;
        if(!rv_rewinds[i].valid)continue;
        any=1;
        if(rv_rewinds[i].actors!=key)continue;
        if(rv_watching()){
            const RvDiscovery *d=&rv_rewinds[i].discovery;
            if(prior&&memcmp(prior,d,sizeof *d))ambiguous=1;
            prior=d;
        }
        if(seen&&(cause!=rv_rewinds[i].finishes||memcmp(partner_flags,rv_rewinds[i].partner_flags,sizeof partner_flags)||memcmp(turns,rv_rewinds[i].turns,sizeof turns)||
                  memcmp(saved_plans,rv_rewinds[i].plans,sizeof saved_plans)))ambiguous=1;
        if(seen&&memcmp(&observation,&rv_rewinds[i].report,sizeof observation))disputed=1;
        observation=rv_rewinds[i].report;
        memcpy(saved_plans,rv_rewinds[i].plans,sizeof saved_plans);
        memcpy(turns,rv_rewinds[i].turns,sizeof turns);
        seen=1;cause=rv_rewinds[i].finishes;memcpy(partner_flags,rv_rewinds[i].partner_flags,sizeof partner_flags);
    }
    if(rv_watching()){
        if(prior&&!ambiguous)rv_pending.discovery=*prior;
        else if(any){
            RvDiscovery *d=&rv_pending.discovery;
            *d=(RvDiscovery){.tag=RV_DISCOVERY,.rows=d->rows,.seed=d->seed,.armed=1,.summons=d->summons};
            d->summons.debut=0;
        }else{
            /* Undo a death on a pre-suspend turn without a full snapshot. */
            RvDiscovery *d=&rv_pending.discovery;
            for(unsigned j=0;j<d->rows;j++){
                RvLoss *l=d->loss+j;
                if(!l->confirmed||l->slot>=battle_capacity_unit_count())continue;
                const uint8_t *ch=pool+l->slot*VS_UNIT_STRIDE+VS_CHARACTER;
                if(ch[8]!=2||ch[9]!=j||!rv_u16(ch+0x10))continue;
                if(l->confirmed==1&&d->pick==j){
                    d->total=0;d->survivor=(RvPerson){0};d->summons.debut=0;
                    for(unsigned k=0;k<d->rows;k++)if(d->loss[k].confirmed==1)d->loss[k].confirmed=2;
                }
                if(d->summons.debut==RV_PASS)d->summons.debut=0;
                *l=(RvLoss){0};
            }
        }
        if(!rv_pending.arrived)return;
    }
    if(seen&&!ambiguous&&!disputed)rh_pending=observation;
    else if(any){
        memset(rh_pending.blows,0,sizeof rh_pending.blows);
        memset(rh_pending.marks,0,sizeof rh_pending.marks);
        memset(rh_pending.deeds,0,sizeof rh_pending.deeds);
    }
    if(!any){
        cause=saved;
        /* A pre-suspend Chariot turn has speech stamps but no full
         * observation. Never carry a later deed back into that turn. */
        if(spoken&&spoken!=rv_lines.turns+(rv_lines.next+RV_HISTORY-1)%RV_HISTORY)
            memset(rh_pending.deeds,0,sizeof rh_pending.deeds);
    }
    if(ambiguous)cause=0;
    if(any){
        if(seen&&!ambiguous)memcpy(rv_pending.plans,saved_plans,sizeof saved_plans);
        else for(unsigned i=0;i<rv_pending.count;i++){
            RvPursuit *p=rv_pending.plans+i;
            p->bane=0;p->tribe=0;p->fulfilled=0;p->event=0;p->outcome=0;p->air=0;p->water=0;p->scar=0;p->bereaved=0;
        }
    }
    for(unsigned k=0;k<RV_PETS;k++)if(rv_pet_joined(&rv_pending,k)){
        uint8_t *flags=rv_pet_flags(&rv_pending,k);
        if(seen&&!ambiguous)*flags=partner_flags[k];
        else{
            unsigned reply=k>=RV_PARTY?0:(spoken?spoken->said[k]:*flags)&RV_REPLIED;
            if(any)*flags=k>=RV_PARTY?RV_JOINED:0;
            *flags=(*flags&~RV_REPLIED)|reply;
        }
        /* Wait jobs never survive a rewind. A restored active actor
         * also takes precedence over a later, suspended departure. */
        *flags&=~RV_PET_SENT;
        if(*flags&RV_PET_LEFT)for(unsigned j=0;j<battle_capacity_unit_count();j++){
            const uint8_t *u=pool+j*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
            if(u[0x10]&&rv_pet_key(&rv_pending,ch)==k&&rv_partner(ch)){
                *flags&=~RV_PET_LEFT;
                break;
            }
        }
    }
    for(unsigned i=0;i<rv_pending.count;i++){
        RvMember *m=rv_pending.members+i;
        if(seen&&!ambiguous)m->turn_flags=turns[i];
        else{
            uint8_t said=(spoken?spoken->said[i]:m->turn_flags)&RV_SAID;
            if(any)m->turn_flags&=RV_WAVE;
            m->turn_flags=(m->turn_flags&~RV_SAID)|said;
        }
        if(m->slot>=battle_capacity_unit_count())continue;
        const uint8_t *unit=pool+m->slot*VS_UNIT_STRIDE,*ch=unit+VS_CHARACTER;
        if(rh_enabled&&rv_matches(m,ch)){
            if(ch[10]==1)rh_pending.revealed[i]=0;
            else if(unit[0x10])rh_reveal(i,ch[0x4a]);
        }
        /* Reborn can recycle the row after confirming a live withdrawal.
         * The exact snapshot still identifies it, even with cleared HP. */
        int cleared=(m->turn_flags&RV_LEFT)&&!unit[0x10]&&ch[9]==255&&
                    rv_pending.plans[i].exit.tag==RV_EXIT_TAG;
        if(!cleared&&(unit[0x10]||!rv_u16(ch+0x10))){
            m->turn_flags&=~(RV_LEFT|RV_SENT);
            if(rv_pending.plans[i].exit.tag==RV_EXIT_TAG)rv_pending.plans[i].bane=0;
        }
        if(rv_matches(m,ch)&&unit[0x10]&&rv_u16(ch+0x10))m->turn_flags&=~RV_FAREWELL;
        unsigned result=(cause>>(2*i))&3u;
        RvPursuit *plan=rv_pending.plans+i;
        if((!seen||ambiguous)&&(rv_has(&m->who,RV_DARK_CALL)||rv_has(&m->who,RV_MIRROR))){
            if(spoken)plan->calls=spoken->said[i]>>RV_CALL_SHIFT;
            else if(any)plan->calls=0;
        }
        int faded=plan->event>=RV_FADED&&!unit[0x10]&&ch[9]==255;
        if(plan->event>=RV_FADED&&!faded&&(!rv_matches(m,ch)||rv_u16(ch+0x10))){
            plan->event=0;plan->outcome=0;
        }
        if(faded||(rv_matches(m,ch)&&!rv_u16(ch+0x10))||
           (result==RV_EXORCISED&&rv_form(&m->who)&&ch[9]==255&&!unit[0x10]))
            rv_pending.finishes|=(uint8_t)(result<<(2*i));
        if(((rv_pending.finishes>>(2*i))&3u)!=RV_HIT)plan->water=plan->air=plan->scar=0;
    }
}
static void rv_trial_poison(uint8_t *unit,const RvMember *m){
    RvEncounter *e=&rv_pending;
    if(!rv_rules.test||m->who.meetings||e->count!=2||
       e->members[0].who.row[6]!=14||e->members[1].who.row[6]!=3)return;
    if(e->stage!=293&&e->stage!=502&&e->stage!=509&&e->stage!=520)return;
    if(!rv_apply_mark(unit,15)){
        rv_log("test poison unavailable",e->stage,m->who.id,m->slot);return;
    }
    if(m==e->members){
        const uint16_t one=1;
        memcpy(unit+0x148,&one,sizeof one);
    }
    rv_log("test poison starting HP",e->stage,m->who.id,rv_u16(unit+0x148));
}
#include "rival_dialogue.h"
static int rv_summon_drill(void);
#include "rival_retreat.h"
#include "rival_arrival.h"
#include "rival_waves.h"
#include "rival_calls.h"
/* Generic names use a 16-bit UNITNAME row at character +2. Keep a
 * survivor's native name through recruitment. Let the game name a new
 * partner. The pending copy also survives a mid-battle suspend. */
static void rv_bond_name(RvPerson *owner,uint8_t *ch,unsigned kind){
    EsTable names=es_table(0xd683d8,8);
    uint16_t id=rv_u16(ch+2);
    if(((owner->ally==kind&&rv_same_partner(kind,owner->bond,owner->ally_name))||
        (owner->bond==RV_SLAIN&&owner->ally&&rv_living(kind)==owner->ally))&&
       owner->ally_name>1&&owner->ally_name<names.count){
        EcProfile *career=ec_match(ch,0);
        id=owner->ally_name;
        memcpy(ch+2,&id,sizeof id);
        if(career&&career->source==ch)career->name_id=id;
    }
    owner->ally_name=id>1&&id<names.count?id:0;
}
/* No death or recruitment callback can commit a loss. Use the final
 * roster after any Chariot rewinds. A cleared row requires a witnessed
 * final fade before it can count as a loss. */
static uint8_t rv_partner_result(const RvEncounter *e,const uint8_t *pool,unsigned k){
    const RvPack *pack=e->packs+k%RV_PARTY;
    unsigned index=e->members[0].index+rv_pet_offset(e,k);
    unsigned name=k>=RV_PARTY?pack->second.name:e->members[k].who.ally_name;
    unsigned flags=k>=RV_PARTY?pack->second.state:pack->flags;
    /* A live, confirmed exit survives reuse of the actor's slot. */
    if(flags&RV_PET_LEFT)return RV_TOGETHER;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=pool+j*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
        if(ch[8]!=2||ch[9]!=index)continue;
        if(name&&rv_u16(ch+2)!=name)continue;
        if(ch[0x50]==1)return RV_RECRUITED;
        if(ch[0x50]==2){
            if(!rv_u16(ch+0x10))return u[0x10]&&starting_status_active(u+VS_CONDITIONS,2)?RV_TOGETHER:RV_SLAIN;
            if(u[0x10])return RV_TOGETHER;
        }
        break;
    }
    return flags&RV_PET_LOST?RV_SLAIN:flags&RV_REACTED?RV_RECRUITED:RV_MISSING;
}
static void rv_bond_result(RvPerson *p,const RvEncounter *e,const uint8_t *pool,unsigned member){
    const RvPack *pack=e->packs+member;
    RvSecond *second=rv_cast.seconds+e->members[member].seat;
    p->ally=pack->ally;p->bond=rv_partner_result(e,pool,member);
    if(pack->second.state&RV_JOINED){
        *second=pack->second;second->state=rv_partner_result(e,pool,member+RV_PARTY);
    }
    if(rv_rules.test)rv_log(p->bond==RV_RECRUITED?"companion recruited":
        p->bond==RV_SLAIN?"companion fell":p->bond==RV_TOGETHER?"companion survived":"companion missing",
        e->stage,p->id,p->ally);
    rv_order_bonds(p,second);
}
#include "rival_observe.h"
static unsigned rv_bond_award(RvPerson *p,const RvEncounter *e,unsigned member){
    const RvPack *pack=e->packs+member;
    if((rv_rules.test&&rv_rules.catalog<2)||!pack->joined||p->ally!=pack->ally||starting_cards[2].count)return 0;
    unsigned id=p->bond==RV_TOGETHER?rv_bond_id(p->ally,rv_companions[member][6]):0;
    if(id&&rv_offer(p,&rv_rules,id))return id;
    if(!(pack->second.state&RV_JOINED)||rv_cast.seconds[e->members[member].seat].state!=RV_TOGETHER)return 0;
    id=rv_bond_id(pack->second.kind,rv_companions[member+RV_PARTY][6]);
    return id&&rv_offer(p,&rv_rules,id)?id:0;
}
static void rv_spawn(uint8_t *scene,uint8_t *battle,void *party,unsigned side,unsigned limit,void *options){
    ((void (*)(uint8_t *,uint8_t *,void *,unsigned,unsigned,void *))(mm_base+0x2f0ca0))
        (scene,battle,party,side,limit,options);
    if(rv_rush)rv_rush->spawned(side);
    RvEncounter *e=&rv_pending;
    if(!rv_live||scene!=rv_scene||side!=3||!e->ready||e->settled||(!e->count&&!rv_discovering(e))||
        e->stage!=rv_u32(scene+0x1d80c)||rv_rows!=rv_u32(scene+0x1da70))return;
    uint8_t *pool=rv_units(battle),*rows;
    memcpy(&rows,scene+0x1da68,sizeof rows);
    unsigned n=rv_rows+rv_extra_count(e),cap=battle_capacity_unit_count(),used=0;
    if(!pool||n>50||!mm_readable(rows,n*RV_ROW)||rv_signature(rows,rv_rows)!=e->signature)return;
    if(rv_discovering(e)){
        e->discovery.armed=1;
        if(rv_trace_encounters)rv_log("watching original enemy defeats",e->stage,rv_cast.serial,rv_rows);
        if(!e->count)return;
    }
    for(unsigned j=0;j<cap;j++)used+=!!pool[j*VS_UNIT_STRIDE+0x10];
    if(ra_ready&&!ra_resume){
        unsigned requested=e->count;
        ra_place(pool,0);
        n=rv_rows+rv_extra_count(e);
        if(rv_trace_encounters){
            char msg[196];
            snprintf(msg,sizeof msg,"Rivals: Atlas opening, stage %u map %u, groups %u/%u, companions %u, occupied slots %u/%u.\r\n",
                     e->stage,ra.map,e->count,requested,rv_extra_count(e)-e->count,used,cap);
            mm_log(msg);
        }
    }
    /* If an unexpected native guest took a slot, release second partners
     * first, then first partners. Never remove a native actor. */
    for(unsigned k=RV_PETS;k&&used+n-rv_rows>cap;){
        --k;
        if(!rv_pet_kind(e,k))continue;
        if(k>=RV_PARTY)e->packs[k%RV_PARTY].second=(RvSecond){0};
        else e->packs[k]=(RvPack){0};
        n--;
    }
    while(used+n-rv_rows>cap&&e->count){
        if(rv_trace_encounters)rv_log("native actor needs a slot",e->stage,used,cap);
        --e->count;--n;
        e->members[e->count]=(RvMember){0};
        e->plans[e->count]=(RvPursuit){0};
    }
    if(!e->count)return;
    for(unsigned k=0;k<RV_PETS;k++)if(rv_pet_kind(e,k)){
        uint8_t *row=rows+(rv_rows+rv_pet_offset(e,k))*RV_ROW;
        memcpy(row,rv_companions[k],RV_ROW);
        row[12]=rv_face_army(pool,row[10],row[11],row[12]);
    }
    /* Append only after all three native sides have run their own selection. */
    for(unsigned i=0;i<e->count;i++)
    {
        const RvPerson *p=&e->members[i].who;
        uint8_t *dest=rows+RV_ROW*(rv_rows+i);
        rv_equip(dest,p);
        for(unsigned t=0;t<rv_count(p);t++)rv_kit(p->earned[t],p,dest);
        rv_hide_double_attack(dest,p);
        dest[12]=rv_face_army(pool,dest[10],dest[11],dest[12]);
    }
    memcpy(scene+0x1da70,&n,4);
    for(unsigned i=0;i<e->count;i++){
        RvMember *m=e->members+i;
        uint8_t *row=rows+RV_ROW*m->index;
        rv_building=m;rv_build_tid=rv_u16(row+2);
        rv_armed=0;
        ((void (*)(uint8_t *,uint8_t *,void *,const uint8_t *,unsigned,void *))(mm_base+0x2f09c0))
            (scene,battle,party,row,m->index,options);
        rv_building=NULL;rv_build_tid=rv_build_sprite=0;
        for(unsigned j=0;j<cap;j++){
            uint8_t *u=pool+j*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
            if(!u[0x10]||u[VS_UNIT_SLOT]!=j||rv_member(ch)!=m)continue;
            m->slot=(uint8_t)j;
            rv_arm_member(ch,m,row,0);
            rv_cache_large_colour(u,m->who.id);
            if(rh_enabled)rh_pending.colours[i]=(uint8_t)rv_battle_palette(ch);
            if(!m->who.name[0]){
                const char *name=vs_native_name(ch);
                if(name&&*name&&memchr(name,0,RV_NAME))memcpy(m->who.name,name,strlen(name)+1);
                m->who.row[0x98]=ch[0x4d];
            }
            rv_tide_slots(ch,&m->who);
            rv_refill(ch,&m->who);
            rv_marks(u,&m->who);
            rv_seed_proc(u,&m->who);
            if(rv_rules.test&&rv_has(&m->who,97))
                rv_log("Poison-bringer active",e->stage,m->who.id,!!starting_status_active(u+VS_CONDITIONS,69));
            rv_trial_poison(u,m);
            rv_reserve(u,m,i);
            if(!ra_resume&&(m->turn_flags&RV_WAVE)&&rv_has(&m->who,RV_STORM)&&rv_legend_drill())
                rv_opening_calm=i+1;
            e->arrived++;
            rv_check_grants(ch,&m->who);
            if(!(m->turn_flags&RV_WAVE)){
                if(!ra_resume&&rv_has(&m->who,RV_STORM))rv_opening_storm=i+1;
                rh_reveal(i,ch[0x4a]);
                rv_log("deployed",e->stage,m->who.id,j);
            }
            if(rv_rules.test){
                char line[160];
                snprintf(line,sizeof line,"Rivals: unit %u class %u at (%u,%u), name %08x, prior meetings %u, traits %u.\r\n",
                         j,(unsigned)ch[0x49],(unsigned)row[10],(unsigned)row[11],
                         m->who.name[0]?rv_sum(m->who.name,strlen(m->who.name)):0,
                         (unsigned)m->who.meetings,rv_count(&m->who));
                mm_log(line);
            }
            break;
        }
        if(m->slot==255)rv_log("no deployable slot",e->stage,m->who.id,m->index);
    }
    rv_bind_feuds(pool);
    for(unsigned k=0;k<RV_PETS;k++){
        unsigned kind=rv_pet_kind(e,k);
        if(!kind)continue;
        RvPack *pack=e->packs+k%RV_PARTY;
        RvMember *owner=e->members+k%RV_PARTY;
        int pet=k>=RV_PARTY;
        if(owner->slot==255||(pet&&!pack->joined))continue;
        unsigned index=rv_rows+rv_pet_offset(e,k);
        const uint8_t *donor=rv_companions[k];
        if(kind==RV_SWORN||kind==RV_SHADE){
            rv_hide_double_attack(rows+RV_ROW*index,&owner->who);
            rv_building=owner;rv_build_tid=rv_u16(donor+2);rv_armed=0;
            rv_shadow_index=index;
            rv_build_sprite=kind==RV_SHADE?(uint16_t)rv_shadow_sprite(&owner->who):0;
        }
        ((void (*)(uint8_t *,uint8_t *,void *,const uint8_t *,unsigned,void *))(mm_base+0x2f09c0))
            (scene,battle,party,rows+RV_ROW*index,index,options);
        rv_building=NULL;rv_build_tid=rv_build_sprite=0;
        for(unsigned j=0;j<cap;j++){
            uint8_t *u=pool+j*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
            if(u[0x10]&&ch[8]==2&&ch[9]==index&&rv_u16(ch)==rv_u16(donor+2)&&ch[0x49]==donor[6]){
                rv_cache_large_colour(u,owner->who.id);
                if(!rv_linked(kind)||rv_beast_kin(kind)){
                    rv_partner_training(ch,kind,donor);
                    rv_mastery(ch,NULL,0);
                }
                if(pet||rv_resume_names[k]){
                    RvPerson other={.ally=(uint8_t)kind,.bond=RV_TOGETHER,
                        .ally_name=rv_resume_names[k]?rv_resume_names[k]:pack->second.name};
                    rv_bond_name(&other,ch,kind);
                    if(pet)pack->second.name=other.ally_name;
                    else owner->who.ally_name=other.ally_name;
                }else rv_bond_name(&owner->who,ch,kind);
                if(rh_enabled){
                    rh_copy(rh_pending.companions[k],32,vs_native_name(ch));
                    rh_pending.colours[RV_PARTY+k]=(uint8_t)rv_battle_palette(ch);
                }
                if(pet)pack->second.state|=RV_JOINED;
                else pack->joined=1;
                if(kind==RV_SHADE){
                    uint8_t color;
                    if(rv_shadow_art(&owner->who,&color)){
                        u[0x2fd]=color; /* native battle actor palette cache */
                        if(rv_trace_encounters)rv_log("Shadow Copy palette",e->stage,owner->who.id,color);
                    }
                }
                if(rv_linked(kind)){
                    /* Share traits without putting humanoid gear on beasts. */
                    if(!rv_beast_kin(kind))rv_arm_member(ch,owner,rows+RV_ROW*index,kind);
                    else if(rv_has(&owner->who,RV_WIND))mm_float_walker(ch);
                    rv_tide_slots(ch,&owner->who);
                    rv_marks(u,&owner->who);
                    rv_seed_proc(u,&owner->who);
                    ep_refresh_skill_stats(ch);
                }
                uint8_t *leader=pool+owner->slot*VS_UNIT_STRIDE+VS_CHARACTER;
                int reserve=(owner->turn_flags&RV_WAVE)&&leader[10]==1;
                if(reserve){
                    unsigned delay=leader[0x16];
                    ((void (*)(uint8_t *,unsigned,unsigned,void *))(mm_base+0x334f10))(ch,delay,delay,NULL);
                }
                rv_trace_partner(reserve?"reserved":"deployed",ch,kind);
                rv_log(reserve?"companion in reserve":pet?"second companion":"companion",
                       e->stage,owner->who.id,kind);break;
            }
        }
    }
    rv_call_reserve(scene,rows,n);
}

/* Both paths use the same turn flags so a queued line is spoken once. */
static const char *rv_turn_line(void *ctx,uint8_t *battle,uint8_t *unit,int early){
    const char *original=((const char *(*)(void *,uint8_t *,uint8_t *))(mm_base+0x349e0))(ctx,battle,unit);
    if(original||!rv_live||!rv_pending.arrived||!unit||ctx!=unit+0x450)return early?NULL:original;
    RvMember *m=rv_member(unit+VS_CHARACTER);
    if(!m||!m->who.meetings||!m->who.name[0]||!unit[0x10]||unit[VS_CHARACTER+10]||!rv_u16(unit+0x148)||
       m->slot>=battle_capacity_unit_count()||unit[VS_UNIT_SLOT]!=m->slot)return NULL;
    const uint8_t *pool=rv_primary();
    if(!pool||unit!=pool+m->slot*VS_UNIT_STRIDE)return NULL;
    if(rv_rules.test&&!early){
        unsigned turn=++rv_trait_turns[m-rv_pending.members];
        if(turn==1||turn==6){
            for(unsigned i=0;i<rv_count(&m->who);i++){
                RvStatuses marks=rv_direct_statuses(&m->who,m->who.earned[i]);
                for(unsigned k=0;k<marks.count;k++){
                    unsigned id=marks.id[k];
                    const uint8_t *row=starting_status_row(id);
                    if(!row||!row[0])continue;
                    char line[152];
                    snprintf(line,sizeof line,"Rivals: soldier %u turn %u, trait condition %u, active %u, permanent %u.\r\n",
                             m->who.id,turn,id,!!starting_status_active(unit+VS_CONDITIONS,id),
                             !!starting_status_fixed(unit+VS_CONDITIONS,id));
                    mm_log(line);
                }
            }
        }
    }
    RvPursuit *plan=rv_pending.plans+(m-rv_pending.members);
    rv_contract(plan,pool);
    unsigned mode=rv_escape_mode(m,unit);
    if(rv_trace_encounters&&early){
        char text[208];
        uint32_t xy=rv_u32(unit+0x14);
        snprintf(text,sizeof text,"Rivals: retreat check, stage %u, soldier %u, HP %u/%u, threshold %u%%, tile (%u,%u), status %03x, order %s.\r\n",
                 rv_pending.stage,m->who.id,rv_u16(unit+0x148),rv_u16(unit+VS_CHARACTER+0x12e),
                 rv_rules.retreatHP,xy&65535,xy>>16,rv_u16(unit+VS_CONDITIONS)&0x1e7,
                 mode==RV_RUN?"run":mode==RV_STONE?(rv_exit_style(m->who.row[6])==RH_PLUME?"plume":rv_exit_style(m->who.row[6])==RH_SMOKE?"smoke":"stone"):"none");
        mm_log(text);
    }
    if((rv_rules.test||rv_trace_encounters)&&mode&&!(m->turn_flags&mode))
        rv_log(mode==RV_RUN?"running for edge":rv_exit_style(m->who.row[6])==RH_PLUME?"readying Black Plume":
               rv_exit_style(m->who.row[6])==RH_SMOKE?"readying smoke":"readying Shift Stone",rv_pending.stage,m->who.id,m->slot);
    if(mode)m->turn_flags=(m->turn_flags&~(RV_RUN|RV_STONE))|mode;
    if(!rv_rules.lines||(m->turn_flags&(mode?RV_BARK:RV_GREETED)))return NULL;
    const char *text=mode?rv_retreat_call(m,mode,pool):rv_speech(&rv_pending,m);
    if(!text||!*text||strlen(text)>=512)return NULL;
    m->turn_flags|=RV_GREETED|(mode?RV_BARK:0);
    if(rv_rules.test)rv_log("turn dialogue selected",rv_pending.stage,m->who.id,m->slot);
    return text;
}
/* Preserve AttackTurnJob's dialogue lookup for story lines, a failed
 * allocation or a unit which only recovered the ability to act later. */
static const char *rv_comment(void *ctx,uint8_t *battle,uint8_t *unit){
    return rv_turn_line(ctx,battle,unit,0);
}
/* One quiet reply per pair, at the companion's own first opportunity.
 * Use the same native job as the owner and yield to scripted speech. */
static int rv_companion_reply(uint8_t *job,uint8_t *battle,uint8_t *unit){
    if(!rv_rules.lines||rv_u32(job+0x88)||!unit[0x10]||!rv_u16(unit+0x148)||
       unit[VS_CHARACTER+10]||(rv_u16(unit+VS_CONDITIONS)&0x1e7))return 0;
    const uint8_t *ch=unit+VS_CHARACTER;
    RvMember *m=rv_partner(ch);
    if(!m||!m->who.meetings)return 0;
    unsigned key=rv_pet_key(&rv_pending,ch);
    RvPack *pack=rv_pending.packs+(m-rv_pending.members);
    if(key>=RV_PETS||(pack->flags&RV_REPLIED)||
       (*rv_pet_flags(&rv_pending,key)&(RV_REACTED|RV_PET_LOST)))return 0;
    const char *text=rv_undead_reply(&rv_pending,key,ch[0x49]);
    if(!text)return 0;
    uint8_t *pool=rv_primary();
    if(!rv_actual(pool,unit)||!rv_can_react(m,pool)||rv_ptr(unit+0x728)!=battle||
       !((uint8_t (*)(void *))(mm_base+0x3428d0))(unit)||
       ((const char *(*)(void *,uint8_t *,uint8_t *))(mm_base+0x349e0))(unit+0x450,battle,unit))return 0;
    void *comment=rv_make_comment(battle,unit,text);
    if(!comment)return 0;
    ((void (*)(void *,void *))(mm_base+0x3ab5f0))(job,comment);
    pack->flags|=RV_REPLIED;
    return 1;
}
/* PreAttackTurnJob runs two AutoTriggerActionJobs before AttackTurnJob.
 * Each asks for the next trigger with its inline iterator at +ac. The
 * child ring runs to completion before the next request (3ab2aa).
 * Returning an empty result with a CommentJob queued pauses the scan
 * without touching the iterator or consuming a skill roll. */
static int rv_pre_auto(uint8_t *job,uint8_t *battle,uint8_t *unit){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled||!unit||!battle||
       battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e]||rv_ptr(job+0x98)!=battle||
       rv_u32(job+0xa8)>1||rv_u32(job+0x188)||rv_u32(job+0x88)!=rv_u32(job+0x8c))return 0;
    RvMember *m=rv_member(unit+VS_CHARACTER);
    if(!m){
        RvMember *kin=rv_sworn_owner(unit+VS_CHARACTER);
        if(kin&&rv_form(&kin->who)&&!rv_u32(job+0x88)&&rv_actual(rv_primary(),unit)&&
           unit[0x10]&&!unit[VS_CHARACTER+10]&&rv_u16(unit+0x148)&&!(unit[VS_CONDITIONS]&7)&&
           rv_ptr(unit+0x728)==battle&&((uint8_t (*)(void *))(mm_base+0x3428d0))(unit))
            rv_marks(unit,&kin->who);
        unsigned order=rv_follow_mode(rv_follower(unit),unit);
        if(order){
            if(!rv_actual(rv_primary(),unit)||rv_ptr(unit+0x728)!=battle||
               (order==RV_RUN&&!rv_at_exit(unit))||(unit[0x6ec]&1))return 0;
            return ((uint8_t (*)(void *))(mm_base+0x3428d0))(unit)&&
                   ((uint8_t (*)(void *))(mm_base+0x342a80))(unit);
        }
        return rv_companion_reply(job,battle,unit);
    }
    if(!m->who.meetings||!m->who.name[0]||m->slot!=unit[VS_UNIT_SLOT]||
       !rv_actual(rv_primary(),unit)||rv_ptr(unit+0x728)!=battle||!unit[0x10]||
       unit[VS_CHARACTER+10]||!rv_u16(unit+0x148)||(m->turn_flags&(RV_SENT|RV_LEFT))||
       !((uint8_t (*)(void *))(mm_base+0x3428d0))(unit))return 0;
    /* A Stilled unit must be clear of trait marks until Reborn has
     * revived it. Restore its earned conditions before its next auto
     * skills, never from a death, exorcism or prediction callback. */
    if(!rv_u32(job+0x88)&&rv_form(&m->who)&&!(unit[VS_CONDITIONS]&7))
        rv_marks(unit,&m->who);
    /* Only the first request of each pass can add a child. Reborn's
     * ring queue differs from the linear queue used for death reactions. */
    if(!rv_u32(job+0x88)){
        rv_refill(unit+VS_CHARACTER,&m->who);
        if(!rv_stance.id&&rv_has(&m->who,RV_IMMOVABLE))rv_begin_stance(battle,unit);
        int reveal=rv_queue_arrival(battle,job,unit,0);
        if(!reveal)reveal=rv_try_call(battle,job,m,unit);
        uint8_t prior=m->turn_flags;
        const char *line=rv_turn_line(unit+0x450,battle,unit,1);
        if(line){
            void *comment=rv_make_comment(battle,unit,line);
            if(comment){
                ((void (*)(void *,void *))(mm_base+0x3ab5f0))(job,comment);
                if(rv_trace_encounters)rv_log("dialogue before auto skills",rv_pending.stage,m->who.id,rv_u32(job+0xa8));
                return 1;
            }
            m->turn_flags=prior;
            return reveal;
        }
        if(reveal)return 1;
    }
    /* A runner still crossing the map keeps their skills. Only a rival
     * already committed to an immediate departure skips both passes. */
    unsigned mode=m->turn_flags&(RV_RUN|RV_STONE);
    if((mode!=RV_STONE&&(mode!=RV_RUN||!rv_at_exit(unit)))||
       rv_escape_mode(m,unit)!=mode||(unit[0x6ec]&1)||
       !((uint8_t (*)(void *))(mm_base+0x342a80))(unit))return 0;
    if(rv_trace_encounters)rv_log("departure skips auto skills",rv_pending.stage,m->who.id,rv_u32(job+0xa8));
    return 1;
}
static uint8_t *rv_auto_next(uint8_t *iterator,uint8_t *result,void *rng,uint8_t *battle,uint8_t *unit){
    if(rv_pre_auto(iterator-0xac,battle,unit)){
        result[0]=0;
        return result;
    }
    const RvMember *owner=unit?rv_proc_owner(unit+RV_BANK):NULL;
    if(owner)rv_bless(iterator,&owner->who);
    if(rv_rush)rv_rush->bless(iterator,unit);
    uint8_t *out=((uint8_t *(*)(uint8_t *,uint8_t *,void *,uint8_t *,uint8_t *))(mm_base+0x44c420))
        (iterator,result,rng,battle,unit);
    if(rv_rush&&out&&unit)rv_rush->rolled(iterator,unit,out);
    /* A full native auto list can omit the passive. Reconcile only once
     * its iterator has finished on the actor's turn, never on a hit. */
    if(owner&&out&&!out[0]&&rv_u16(unit+0x148)&&!unit[VS_CHARACTER+10])
        rv_seed_proc(unit,&owner->who);
    return out;
}
/* Keep the returning soldier's original name, even before their first turn. */
static const char *rv_speaker(const uint8_t *ch){
    const RvMember *m=rv_member(ch);
    if(m&&m->who.name[0]&&((m->turn_flags&(RV_GREETED|RV_FAREWELL))||
       rv_reacted(rv_pending.packs+(m-rv_pending.members)))){
        if(rv_rules.test)rv_log("battle dialogue name requested",rv_pending.stage,m->who.id,m->slot);
        return m->who.name;
    }
    return ((const char *(*)(const uint8_t *))(mm_base+0x332e10))(ch);
}
typedef struct { EsTable skills,effects;SskLearned own[8];int count;const uint8_t *state,*character; } RvKnown;
static int rv_status_allowed(const RvPerson *p,unsigned id,const RvKnown *known){
    RvStatuses next=rv_trait_statuses(p,id,known->skills,known->effects);
    if(!next.count)return 1;
    if(rv_trait_clash(p,next,known->skills,known->effects))return 0;
    for(int j=0;j<known->count;j++){
        RvStatuses own={0};
        rv_self_statuses(&own,ssk_skill_row(known->skills,known->own[j].id),known->effects);
        if(rv_status_clash(next,own))return 0;
    }
    return 1;
}
/* Record the reason for a bane or ward while the real opposing units are
 * still available. Never award one merely because the owner has a pet. */
static int rv_enemy_tribe(unsigned tribe){
    const uint8_t *pool=rv_primary();
    if(!pool)return 0;
    for(unsigned i=0;i<battle_capacity_unit_count();i++){
        const uint8_t *u=pool+i*VS_UNIT_STRIDE;
        if(u[VS_UNIT_SLOT]==i&&u[0x10]&&u[0x188]==1&&rv_tribe(u)==tribe)return 1;
    }
    return 0;
}
/* Use the weapon category flag checked by Reborn's Eagle Eye II
 * calculation. A sidearm does not make an archer a melee specialist. */
static unsigned rv_weapon_role(const uint8_t *actor){
    if(!actor)return 0;
    EsTable gear=es_table(0xd68308,152),categories=es_table(0xd68320,2);
    unsigned melee=0;
    for(unsigned h=0;h<2;h++){
        const uint8_t *w=rv_weapon_row(gear,rv_u16(actor+0x54+2*h));
        if(!w)continue;
        unsigned family=w[2];
        if(categories.rows&&family<categories.count?
           categories.rows[family*categories.stride+1]!=0:family>=17)return 2;
        if(!rv_magic_weapon(w))melee=1;
    }
    return melee;
}
static int rv_allows(const RvPerson *p,const RvTrait *t,const void *info){
    const RvKnown *known=info;
    const uint8_t *actor=known->character;
    unsigned id=t->id;
    if(rv_legend_id(id)||rv_group(id)==122)return 0;
    if(rv_company_id(id)){
        if(!rv_rules.companion||!rv_rules.secondCompanion||!rv_company_accepts(id,p->ally))return 0;
        if((id==RV_GOLEMMASTER||id==RV_DRAGONMASTER)&&p->last_level<12)return 0;
        if(id==RV_GENERAL&&rv_u16(p->row+2)>206)return 0;
        if(id==RV_PACT){
            uint8_t row[RV_ROW];
            unsigned first=rv_pact_seat(p,0);
            if(!rv_donor(first,row)||!rv_donor(rv_pact_seat(p,first),row))return 0;
        }
        for(unsigned j=0;j<RV_CAST;j++)
            if(rv_cast.cast[j].id==p->id&&!rv_company_accepts(id,rv_cast.seconds[j].kind))return 0;
        for(unsigned j=0;j<rv_pending.count;j++)if(rv_pending.members[j].who.id==p->id){
            const RvPack *pack=rv_pending.packs+j;
            if(!rv_company_accepts(id,pack->ally)||!rv_company_accepts(id,pack->second.kind))return 0;
        }
    }
    if(id==RV_BEAST_KIN||id==RV_KIN||id==RV_SHADOW){
        if(id==RV_SHADOW&&!rv_shadow_sprite(p))return 0;
        /* Never displace another established companion, including one
         * omitted from a crowded deployment or away for this battle. */
        if(!rv_rules.companion)return 0;
        for(unsigned j=0;j<RV_CAST;j++)
            if(rv_cast.cast[j].id==p->id&&rv_cast.seconds[j].kind)return 0;
        for(unsigned i=0;i<rv_pending.count;i++)if(rv_pending.members[i].who.id==p->id){
            const RvPack *pack=rv_pending.packs+i;
            if(pack->second.kind||(pack->joined&&!rv_rules.secondCompanion))return 0;
        }
        return !p->ally||rv_rules.secondCompanion;
    }
    if((id==88||id==169)&&!rv_enemy_tribe(4))return 0;
    if((id==166||id==170)&&!rv_enemy_tribe(2))return 0;
    if(id==167&&!rv_enemy_tribe(9))return 0;
    if(id==168&&!rv_enemy_tribe(6))return 0;
    if(((id>=73&&id<=77)||id==63||(id>=49&&id<=56))&&!rv_teachable(p->row[6],p->last_level,id))return 0;
    if((rv_job(p)==5||rv_job(p)==58)&&id>=78&&id<=80&&!rv_spell_context(actor,id))return 0;
    if(((id>=149&&id<=154)||id==175||id==176)&&!rv_spell_context(actor,id))return 0;
    if(id==RV_NINJA&&!starting_status_row(rv_ninja_mark(p->id,p->origin)))return 0;
    if(id==RV_INVINCIBLE&&actor&&actor[0xbf]==2)return 0;
    if(id==RV_EAGLE_II&&actor&&actor[0xbf]==4)return 0;
    if(id==RV_BATTLE_MASTER&&rv_weapon_role(actor)!=1)return 0;
    if(id==RV_EAGLE_II&&rv_weapon_role(actor)!=2)return 0;
    if(id==133||id==134||id==173||id==174||id==175||id==176){
        int match=0;
        if(!actor)return 0;
        EsTable gear=es_table(0xd68308,152);
        for(unsigned h=0;h<2;h++){
            const uint8_t *w=rv_weapon_row(gear,rv_u16(actor+0x54+2*h));
            if(!w)continue;
            if(id==133&&w[2]>=17)match=1;
            if(id==134&&(w[2]==10||w[2]==11))match=1;
            if((id==175||id==176)&&w[2]==16)match=1;
            if((id==173||id==174)&&w[57]==rv_followup(id)&&w[58])match=1;
        }
        if(!match&&(!(id==173||id==174)||!rv_teachable(p->row[6],p->last_level,id)))return 0;
    }
    if(id==171){
        int special=0;
        for(int k=0;k<known->count;k++){
            const uint8_t *s=ssk_skill_row(known->skills,known->own[k].id);
            if(s&&s[2]==4&&rv_u16(s+4)<known->effects.count&&known->effects.rows){
                const uint8_t *fx=known->effects.rows+rv_u16(s+4)*known->effects.stride;
                if(fx[42]==1||fx[68]==1||fx[94]==1)special=1;
            }
        }
        if(!special)return 0;
    }
    if(t->id>=49&&t->id<=56&&p->row[0x98]!=t->id-48)return 0;
    if(t->id==15&&(rv_u16(p->row+2)<207||rv_u16(p->row+2)>210))return 0;
    if((t->id==175||t->id==176)&&p->row[6]!=62)return 0;
    if(id==86||id==87||id==165){
        unsigned ally=0,other=0;
        for(unsigned j=0;j<rv_pending.count;j++)if(rv_pending.members[j].who.id==p->id){
            const RvPack *pack=rv_pending.packs+j;
            if(pack->joined)ally=rv_partner_kind(pack->ally);
            if(pack->second.state&RV_JOINED)other=rv_partner_kind(pack->second.kind);
            break;
        }
        if(id==86&&ally!=RV_GRYPHON&&other!=RV_GRYPHON)return 0;
        if(id==87&&ally!=RV_DRAGON&&other!=RV_DRAGON)return 0;
        if(id==165&&ally!=RV_GOLEM&&ally!=RV_PUMPKIN&&other!=RV_GOLEM&&other!=RV_PUMPKIN)return 0;
    }
    if(t->id==119){
        const uint8_t *ch=known->character;
        if(!ch||ch[0x4a]<50)return 0;
        const uint8_t *r=rv_weapon_row(es_table(0xd68308,152),rv_u16(ch+0x54));
        if(!r||r[2]!=7)return 0;
    }
    if(rv_mark(t->id)&&!starting_status_row(rv_mark(t->id)))return 0;
    if(!rv_status_allowed(p,t->id,known))return 0;
    if(rv_has_kit(t->id)&&!rv_kit(t->id,p,NULL))return 0;
    if(rv_group(t->id)==90&&!rv_has_kit(t->id)&&!rv_armor(known->character,p,t->id,NULL))return 0;
    if(rv_group(t->id)==45&&!rv_weapon_offer(known->character,p,t->id))return 0;
    if(t->id==97)return 0; /* never awarded by a random roll */
    if(t->id==98&&!starting_status_active(known->state,9))return 0;
    if(t->id==99&&!starting_status_active(known->state,10))return 0;
    if(t->id==100&&p->row[0x98]!=5)return 0;
    if(t->id==101&&p->row[0x98]!=4)return 0;
    if(t->card){
        if(starting_cards[2].count)return 0;
        for(unsigned i=0;i<4;i++)if(p->row[0xad+i]==t->card)return 0;
    }
    if(t->id==RV_LOBBER){
        uint16_t bag[4];
        if(!rv_lobber_rank(p->last_level)||!rv_load_bag(bag,p,p->last_level,p->row[0x98]))return 0;
    }
    if(t->item){
        const EsTable items=es_table(0xd68318,6);
        unsigned item=rv_item_for(p,t);
        if(!items.rows||item>=items.count||(rv_orb(t->id)&&!rv_supply(item,1)))return 0;
        if(!rv_packed_orb(p,t->id))
            for(unsigned i=0;i<4;i++)if(rv_u16(p->row+0x66+i*4)==rv_item_id(item))return 0;
    }
    for(unsigned i=0;i<3&&t->skills[i];i++){
        unsigned id=t->skills[i];const uint8_t *row=ssk_skill_row(known->skills,id);
        if(!ssk_grantable(row))return 0;
        for(int j=0;j<known->count;j++){
            unsigned own=known->own[j].id;
            const uint8_t *other=ssk_skill_row(known->skills,own);
            /* A class that already knows Steadfast or Double Attack still
             * benefits from the signature effect of the legendary trait. */
            if((t->id<RV_BATTALION||t->id==RV_SWIFT_II)&&(id==own||(other&&ssk_same_group(row,other)&&id<=own)))return 0;
        }
        for(unsigned j=0;j<rv_count(p);j++){
            const RvTrait *old=rv_trait(p->earned[j]);
            if(!old||rv_supersedes(t->id,old->id)||rv_group(old->id)==rv_group(t->id))continue;
            for(unsigned s=0;s<3&&old->skills[s];s++){
                const uint8_t *other=ssk_skill_row(known->skills,old->skills[s]);
                if(old->skills[s]==id||(other&&ssk_same_group(row,other)))return 0;
            }
        }
    }
    return 1;
}
/* Check the project's natural movement, independent of a pair of boots
 * or a temporary status. The award uses the ordinary one-change budget. */
static int rv_take_wind(RvPerson *p,uint32_t *seed){
    if(!rv_rules.windChance||rv_has(p,RV_WIND)||rv_form(p))return 0;
    EsTable people=es_table(0xd68340,84),jobs=es_table(0xd68338,144);
    unsigned id=rv_u16(p->row+2),job=p->row[6];
    if(!people.rows||!jobs.rows||id>=people.count||job>=jobs.count)return 0;
    unsigned base=people.rows[id*people.stride+0x30];
    if(!base)base=jobs.rows[job*jobs.stride+0x4e];
    if(base>MM_MOVE_SLOW)return 0;
    RvPerson next=*p;
    next.last_fate=RV_WINDSWEPT;
    if(!rv_offer(&next,&rv_rules,RV_WIND)||!rv_roll(seed,rv_rules.windChance))return 0;
    *p=next;
    return 1;
}
static int rv_take_tide(RvPerson *p,uint32_t *seed){
    if(!rv_rules.waterChance||rv_has(p,RV_TIDE)||rv_form(p))return 0;
    RvPerson next=*p;
    next.last_fate=RV_DRENCHED;
    if(!rv_offer(&next,&rv_rules,RV_TIDE)||!rv_roll(seed,rv_rules.waterChance))return 0;
    *p=next;
    return 1;
}
static unsigned rv_gain_trait(RvPerson *p,const uint8_t *u,int hurt,uint32_t *seed){
    const uint8_t *ch=u+VS_CHARACTER;
    RvKnown known={.skills=ssk_skills(),.effects=es_table(0xd68348,180),.state=u+VS_CONDITIONS,.character=ch};
    if(known.skills.rows)known.count=ssk_learned(ch,known.own);
    /* Bitter Blood can only come from a lethal poison tick. A missed
     * roll leaves the same slot available for ordinary growth. */
    if(p->last_fate==RV_POISONED&&rv_rules.poisonChance&&rv_status_allowed(p,97,&known)){
        RvPerson next=*p;
        if(rv_offer(&next,&rv_rules,97)&&rv_roll(seed,rv_rules.poisonChance)){
            *p=next;
            return 97;
        }
    }
    if(rv_rules.test&&rv_pending.count&&rv_phorampa_trial(rv_pending.stage)&&p->meetings==1&&
       (p->row[6]==14||p->row[6]==3)&&ssk_grantable(ssk_skill_row(known.skills,80))&&
       rv_offer(p,&rv_rules,3))return 3;
    return rv_progress(p,&rv_rules,seed,p->last_level,hurt,rv_allows,&known);
}
/* Draw only when a genuine original soldier falls. One chance in the
 * remaining field gives every soldier equal odds on a rout, yet never
 * replaces a name after the player has heard it. Include other casualties
 * of the same blow until their own fade is processed. */
static unsigned rv_contenders(const uint8_t *u,const RvDiscovery *d){
    const uint8_t *pool=rv_primary();
    const uint8_t *rows=rv_scene?rv_ptr(rv_scene+0x1da68):NULL;
    unsigned n=1;
    if(!pool||!rows||!mm_readable(rows,d->rows*RV_ROW))return n;
    for(unsigned k=0;k<battle_capacity_unit_count();k++){
        const uint8_t *other=pool+k*VS_UNIT_STRIDE,*ch=other+VS_CHARACTER;
        if(other==u||!other[0x10]||other[VS_UNIT_SLOT]!=k||ch[8]!=2||ch[0x50]!=2||
           ch[10]||ch[9]>=d->rows||d->loss[ch[9]].confirmed||(rv_rush&&rv_rush->name(ch)))continue;
        const uint8_t *row=rows+ch[9]*RV_ROW;
        if(rv_ordinary(row)&&rv_u16(row+2)==rv_u16(ch)&&row[6]==ch[0x49])n++;
    }
    return n;
}
static void rv_origin_fall(const uint8_t *u,int final_board){
    if(!rv_original_actor(u))return;
    const uint8_t *ch=u+VS_CHARACTER;
    RvDiscovery *d=&rv_pending.discovery;
    RvLoss *loss=d->loss+ch[9];
    if(d->total||d->summons.debut||loss->confirmed||rv_cast.serial>=0x7fffffff)return;
    /* A final enemy sometimes goes straight to rewards, without a fade.
     * Require a witnessed lethal hit in that case. */
    if(!loss->cause||loss->slot!=u[VS_UNIT_SLOT]){
        if(final_board)return;
        *loss=(RvLoss){.slot=u[VS_UNIT_SLOT]};
    }
    const uint8_t *row=((const uint8_t *(*)(const uint8_t *))(mm_base+0x333c00))(ch);
    if(!mm_readable(row,RV_ROW)||!rv_ordinary(row)||rv_u16(row+2)!=rv_u16(ch)||
       row[6]!=ch[0x49]||!ch[0x4a]||!vs_native_name)return;
    const char *name=vs_native_name(ch);
    if(!name||!*name||!memchr(name,0,RV_NAME))return;
    RvPerson p={.id=rv_cast.serial+1,.origin=(uint16_t)rh_here(rv_pending.stage),
                .last_level=ch[0x4a],.last_fate=loss->cause==RV_TICK?RV_POISONED:
                    (loss->cause==RV_HIT||loss->cause>=RV_AIR)?RV_STRUCK:RV_FELL};
    memcpy(p.name,name,strlen(name)+1);
    rv_return_row(p.row,row);
    p.row[0x98]=ch[0x4d];
    if(!rv_can_deploy(&p))return;
    /* A passed-over defeat is final on this timeline. Use the encounter
     * seed and casualty count, never an engine or preview RNG. */
    unsigned tried=0;
    for(unsigned j=0;j<d->rows;j++)tried+=d->loss[j].confirmed==2;
    uint32_t draw=d->seed;
    for(unsigned j=0;j<tried;j++)rv_next(&draw);
    loss->confirmed=2;
    if(rv_next(&draw)%rv_contenders(u,d))return;
    if(!rv_survives(&p,&rv_rules,&draw,1)){d->summons.debut=RV_PASS;return;}
    unsigned roll=rv_next(&draw)%100;
    unsigned kind=final_board?RV_QUIET:roll<rv_rules.startStone?RV_REVEAL:
        roll<rv_rules.startStone+rv_rules.startSilent||!rv_rules.lines?RV_QUIET:RV_HINT;
    d->summons.debut=(uint8_t)kind;
    d->pick=ch[9];d->total=1;loss->confirmed=1;
    uint32_t seed=rv_next(&draw)^p.id*0x9e3779b9u;
    p.personality=(uint8_t)(rv_next(&seed)%4);
    p.meetings=1;
    if(kind==RV_REVEAL){
        p.last_fate=RV_SHIFTED;
        rv_gain_trait(&p,u,0,&seed);
    }else{
        p.scars=1;
        if(!(loss->cause==RV_AIR&&rv_take_wind(&p,&seed))&&
           !(loss->cause==RV_WATER&&rv_take_tide(&p,&seed))&&
           !rv_take_scar(&p,loss->cause,0,&seed))rv_gain_trait(&p,u,1,&seed);
    }
    d->survivor=p;
}
static void rv_promote(const uint8_t *pool){
    RvDiscovery *d=&rv_pending.discovery;
    if(!d->total||d->pick>=d->rows)return;
    const RvLoss *loss=d->loss+d->pick;
    if(!loss->confirmed||loss->slot>=battle_capacity_unit_count())return;
    const uint8_t *u=pool+loss->slot*VS_UNIT_STRIDE,*ch=u+VS_CHARACTER;
    RvPerson p=d->survivor;
    /* The native cleanup can clear the original slot before rewards.
     * A living, recruited, or substituted soldier cannot claim this fall. */
    int cleared=!u[0x10]&&ch[9]==255;
    int fled=(d->summons.debut&~RV_SPOKE)==RV_REVEAL&&!u[0x10]&&rv_u16(ch+0x10)==1;
    if(!cleared&&
       (ch[8]!=2||ch[9]!=d->pick||ch[0x50]!=2||(!fled&&rv_u16(ch+0x10))||
        rv_u16(ch)!=rv_u16(p.row+2)||ch[0x49]!=p.row[6]))return;
    unsigned seat=0,known=0;
    while(seat<rv_rules.cast&&rv_cast.cast[seat].id)seat++;
    for(unsigned i=0;i<RV_CAST;i++)known+=rv_cast.cast[i].id!=0;
    if((rv_most&&known>=rv_most)||seat==rv_rules.cast||!rv_person_ok(&p)||p.id!=rv_cast.serial+1)return;
    /* Old suspends may still have a provisional silent candidate. */
    unsigned debut=d->summons.debut&~RV_SPOKE;
    if(!debut){
        p.meetings=0;
        if(!rv_survives(&p,&rv_rules,&rv_cast.seed,1))return;
        p.meetings=1;
    }
    p.last=rv_cast.seq;
    rv_cast.last=rv_cast.seq;rv_cast.serial=p.id;
    rv_cast.cast[seat]=p;
    rv_cast.seconds[seat]=(RvSecond){0};
    const RvPursuit first={.bane=loss->bane,.tribe=loss->tribe};
    /* The blow still cost them the field. A stone spares their life,
     * not their pride. Remember the assailant without earning a scar. */
    rv_memory_for(seat,&p,&first,1);
    if(debut==RV_REVEAL||(debut==RV_HINT&&(d->summons.debut&RV_SPOKE)))
        rh_first(&p,debut==RV_REVEAL);
    if(rv_rules.test||rv_trace_encounters)rv_log("survived from original enemy roster",rv_pending.stage,p.id,d->pick);
}
/* At lethal resolution, before loot, motion or actor removal. Require a genuine
 * lethal event for this exact slot on the live board. A projection, an
 * unexplained missing unit, or a Stilled rival cannot qualify. */
static void rv_capture_fall(uint8_t *u){
    RvEncounter *e=&rv_pending;
    if(rv_live&&rv_watching()&&u[VS_CHARACTER+9]<e->discovery.rows){
        rv_origin_fall(u,0);
        return;
    }
    if(!rv_live||!e->arrived||e->settled||rv_u16(u+0x148)||u[VS_CHARACTER+10]||
       u[VS_UNIT_SLOT]>=battle_capacity_unit_count())return;
    RvMember *m=rv_member(u+VS_CHARACTER);
    if(!m||m->slot!=u[VS_UNIT_SLOT]||rv_form(&m->who)||(m->turn_flags&(RV_SENT|RV_LEFT)))return;
    unsigned i=(unsigned)(m-e->members),cause=(e->finishes>>(2*i))&3u;
    RvPursuit *plan=e->plans+i;
    if(!cause||plan->event>=RV_FADED)return;
    const uint8_t *battle=rv_ptr(u+0x728);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e]||
       !rv_actual(rv_primary(),u))return;
    m->who.last_level=u[VS_CHARACTER+0x4a];
    RvPerson p=m->who;
    p.last_fate=cause==RV_TICK?RV_POISONED:cause==RV_HIT?RV_STRUCK:RV_FELL;
    if(p.meetings<65535)p.meetings++;
    uint32_t seed=rv_cast.seed^e->signature^(p.id*0x9e3779b9u);
    plan->outcome=rv_verdict(m);
    int stone=plan->outcome==RV_STONE_FADE;
    if(stone)p.last_fate=RV_SHIFTED;
    plan->event=(uint8_t)(RV_FADED+rv_gain_trait(&p,u,!stone,&seed));
}
/* A confirmed withdrawal can lose its roster index before spoils. Check
 * trait eligibility against the intact actor now. Keep only the proposed
 * award and level. No change to the cast or its RNG until a victory. */
static void rv_capture_departure(RvMember *m,const uint8_t *u){
    RvPursuit *plan=rv_pending.plans+(m-rv_pending.members);
    const uint8_t *ch=u+VS_CHARACTER;
    RvPerson p=m->who;
    p.last_level=ch[0x4a];
    p.last_fate=rv_exit_fate(m);
    if(p.meetings<65535)p.meetings++;
    uint32_t seed=rv_cast.seed^rv_pending.signature^(p.id*0x9e3779b9u);
    plan->bane=0;
    plan->exit.tag=RV_EXIT_TAG;
    plan->exit.level=p.last_level;
    plan->exit.award=(uint8_t)rv_gain_trait(&p,u,rv_u16(ch+0x10)*2<rv_u16(ch+0x12e),&seed);
}
/* Older casts could earn a blade auto after a conflicting scar. Repair the
 * encounter copy, keeping the older trait and each unrelated slot. Use a
 * stable local draw so previews and retries never change campaign RNG.
 * Only the usual battle result can commit a repaired veteran. */
static void rv_reconcile(RvPerson *p){
    if(rv_count(p)<2)return;
    RvKnown known={.skills=ssk_skills(),.effects=es_table(0xd68348,180)};
    if(!known.skills.rows||!known.effects.rows)return;
    for(unsigned i=1;i<rv_count(p);i++){
        unsigned old=p->earned[i];
        /* A legend identifies the saved body, even if a project changes
         * the associated auto skill between battles. */
        if(rv_legend_id(old))continue;
        RvStatuses current=rv_trait_statuses(p,old,known.skills,known.effects);
        RvPerson kept=*p;
        kept.earned[i]=0;
        if(!rv_trait_clash(&kept,current,known.skills,known.effects))continue;
        memmove(kept.earned+i,p->earned+i+1,RV_SLOTS-i-1);
        kept.earned[RV_SLOTS-1]=0;
        uint32_t seed=p->id*0x9e3779b9u^p->origin*0x85ebca6bu^old;
        unsigned best=0,count=0;
        for(unsigned k=0;k<RV_TRAIT_COUNT;k++){
            const RvTrait *t=rv_traits+k;
            if(!t->skills[0]||t->card||rv_has_kit(t->id)||t->id==old||
               rv_cost(t->id)!=rv_cost(old)||!rv_trait_role(p->row[6],t))continue;
            RvPerson trial=kept;
            if(!rv_offer(&trial,&rv_rules,t->id)||rv_count(&trial)!=rv_count(p)||
               !rv_allows(&kept,t,&known))continue;
            if(rv_next(&seed)%++count==0)best=t->id;
        }
        if(best)p->earned[i]=(uint8_t)best;
        else {*p=kept;i--;} /* No compatible replacement within current limits. */
        if(rv_rules.test)rv_log("resolved trait conflict",rv_pending.stage,p->id,best);
    }
}
/* Victory text can run during an AI simulation, while the final target
 * still has real HP. Commit exclusively at the winning spoils screen. */
static void rv_conclude(uint8_t *pool,const char *source){
    RvEncounter *e=&rv_pending;
    if(!rv_live||!e->ready||e->settled)return;
    if(rv_rules.test||rv_trace_encounters)rv_log(source,e->stage,e->arrived,rv_cast.seq);
    if((e->arrived||rv_watching())&&!mm_readable(pool,(size_t)battle_capacity_unit_count()*VS_UNIT_STRIDE)){
        rv_log("result units unavailable",e->stage,0,e->arrived);return;
    }
    int promotion=rv_watching();
    if(promotion){
        RvDiscovery *d=&e->discovery;
        for(unsigned j=0;j<d->rows;j++){
            const RvLoss *loss=d->loss+j;
            if(loss->confirmed||!loss->cause||loss->slot>=battle_capacity_unit_count())continue;
            const uint8_t *u=pool+loss->slot*VS_UNIT_STRIDE;
            if(u[VS_CHARACTER+9]==j)rv_origin_fall(u,1);
        }
    }
    unsigned outcome[RV_PARTY]={0};
    for(unsigned i=0;i<e->count;i++)outcome[i]=e->plans[i].outcome?e->plans[i].outcome:rv_verdict(e->members+i);
    if(!rv_settle(&rv_cast,e))return;
    if(promotion)rv_promote(pool);
    if(e->arrived){
        rv_cast.last=rv_cast.seq;
        for(unsigned i=0;i<e->count;i++){
            RvMember *m=e->members+i;RvPerson p=m->who;
            if(m->slot>=battle_capacity_unit_count()||!p.name[0]){
                rv_log("skipped missing name or slot",e->stage,p.id,m->slot);continue;
            }
            const uint8_t *unit=pool+m->slot*VS_UNIT_STRIDE,*ch=unit+VS_CHARACTER;
            RvPerson *dst=rv_cast.cast+m->seat;
            const RvPursuit *plan=e->plans+i;
            /* RV_LEFT is set only after the exact, living actor exits.
             * An empty slot alone, a requested escape or a reused seat
             * cannot earn a contract or a retreat. */
            if((m->turn_flags&RV_LEFT)&&plan->exit.tag==RV_EXIT_TAG&&
               dst->id==p.id&&p.meetings&&!unit[0x10]&&ch[9]==255){
                rh_observe(pool,i,rv_exit_record(m),plan->exit.level);
                p.last=rv_cast.seq;
                p.last_fate=rv_exit_fate(m);
                if(plan->exit.level)p.last_level=plan->exit.level;
                if(e->packs[i].joined)rv_bond_result(&p,e,pool,i);
                if(p.meetings<65535)p.meetings++;
                rv_remember(i,&p,0);
                if(!rv_bond_award(&p,e,i)&&plan->exit.award)rv_offer(&p,&rv_rules,plan->exit.award);
                *dst=p;
                if(rv_rules.test)rv_log("recorded confirmed withdrawal",e->stage,p.id,rv_cast.memory[m->seat].claims);
                continue;
            }
            /* An exorcism can clear the roster index to -1 before rewards.
             * Only trust a witnessed mode-2 removal of this exact veteran.
             * A changed or reused actor alone is never evidence of death. */
            if(rv_form(&p)&&dst->id==p.id&&((e->finishes>>(2*i))&3u)==RV_EXORCISED&&
               ((ch[9]==255&&!unit[0x10])||(rv_matches(m,ch)&&ch[0x50]==2&&!rv_u16(ch+0x10)))){
                rh_observe(pool,i,RH_BANISH,p.last_level);
                memset(dst,0,sizeof *dst);
                rv_cast.memory[m->seat]=(RvMemory){0};
                rv_cast.seconds[m->seat]=(RvSecond){0};
                rv_log("confirmed exorcism",e->stage,p.id,m->slot);
                continue;
            }
            int faded=plan->event>=RV_FADED&&!rv_form(&p)&&!unit[0x10]&&ch[9]==255&&
                      ((e->finishes>>(2*i))&3u)&&!(m->turn_flags&(RV_LEFT|RV_SENT))&&
                      (p.meetings?dst->id==p.id:!dst->id);
            if(!faded&&!rv_matches(m,ch)){
                rv_log("result entry changed",e->stage,p.id,ch[9]);
                continue;
            }
            if(!faded&&ch[0x50]!=2){
                rv_log("result allegiance changed",e->stage,p.id,ch[0x50]);
                continue;
            }
            if(!faded&&(m->turn_flags&RV_WAVE)&&ch[10]==1){
                if(rv_rules.test||rv_trace_encounters)rv_log("battle ended before arrival",e->stage,p.id,m->slot);
                continue;
            }
            /* A pre-update suspend might contain an old generated newcomer.
             * Keep the original roster requirement on that branch too. */
#ifndef RV_OFFLINE_FIXTURES
            if(!p.meetings)continue;
#endif
            if(p.id>rv_cast.serial)rv_cast.serial=p.id;
            if(faded&&rv_rules.test)rv_log("recorded confirmed defeat after cleanup",e->stage,p.id,m->slot);
            unsigned hp=faded?0:rv_u16(ch+0x10),maximum=faded?0:rv_u16(ch+0x12e);
            /* A live withdrawal removes the actor from the board with HP
             * remaining. It must never make a death roll or earn a scar. */
            int stone=plan->outcome==RV_STONE_FADE&&!rv_form(&p)&&
                      (!hp||(!unit[0x10]&&hp==1));
            int escaped=stone||(!unit[0x10]&&hp&&(m->turn_flags&(RV_SENT|RV_LEFT)));
            int fallen=!escaped&&(!unit[0x10]||!hp);
            if(rv_rules.test)rv_log("final HP",e->stage,p.id,hp);
            /* Only the confirmed exorcism above ends an undead rivalry.
             * Stilling (mode 5) may happen every battle. An unexplained
             * disappearance is insufficient evidence to retire a rival. */
            unsigned form=rv_form(&p);
            if(form&&fallen&&!unit[0x10]){
                if(rv_rules.test)rv_log("unconfirmed undead removal",e->stage,p.id,m->slot);
                continue;
            }
            if(dst->id==p.id&&p.meetings){
                unsigned kind=stone?RH_STONE:escaped?(rv_exit_record(m)):!fallen?RH_OUT:
                    form?RH_STILL:((e->finishes>>(2*i))&3u)==RV_TICK?RH_POISON:RH_DOWN;
                rh_observe(pool,i,kind,faded?p.last_level:ch[0x4a]);
            }
            if(form)p.former=(uint8_t)rv_original_job(&p);
            else if(fallen&&outcome[i]==RV_LAST_FALL){
                rv_cast.memory[m->seat]=(RvMemory){0};
                rv_cast.seconds[m->seat]=(RvSecond){0};
                memset(dst,0,sizeof *dst);rv_log("fallen",e->stage,p.id,p.meetings);
                continue;
            }
            unsigned cause=(hp||stone)?RV_UNKNOWN:(e->finishes>>(2*i))&3u;
            p.last=rv_cast.seq;
            if(form&&fallen)p.last_fate=RV_STILLED;
            else if(escaped)p.last_fate=stone?RV_SHIFTED:rv_exit_fate(m);
            else p.last_fate=!fallen?RV_WITHDREW:cause==RV_TICK?RV_POISONED:cause==RV_HIT?RV_STRUCK:RV_FELL;
            if(!faded)p.last_level=ch[0x4a];
            if(e->packs[i].joined)rv_bond_result(&p,e,pool,i);
            if(fallen&&p.scars<65535)p.scars++;
            if(p.meetings<65535)p.meetings++;
            rv_remember(i,&p,stone||(fallen&&!hp));
            if(rv_trace_encounters&&fallen&&!hp)
                rv_log(plan->air?"final timeline Air":"final timeline cause",e->stage,p.id,plan->air?rv_rules.windChance:cause);
            unsigned saddle=0;
            if(fallen&&!hp&&plan->bereaved&&rv_rules.companion){
                const RvSecond *s=rv_cast.seconds+m->seat;
                if((plan->bereaved&1)&&p.bond==RV_SLAIN&&p.ally==e->packs[i].ally)saddle=1;
                if(!saddle&&(plan->bereaved&2)&&s->state==RV_SLAIN&&s->kind==e->packs[i].second.kind)saddle=2;
                if(!saddle&&(plan->bereaved&2)&&p.bond==RV_SLAIN&&p.ally==e->packs[i].second.kind)saddle=1;
            }
            if(fallen&&!hp&&cause==RV_HIT&&rv_take_scar(&p,plan->scar?plan->scar+RV_WATER:0,saddle,&rv_cast.seed)){
                *dst=p;
                if(rv_rules.test||rv_trace_encounters)rv_log("special return",e->stage,p.id,p.last_fate);
                continue;
            }
            if(fallen&&!hp&&cause==RV_HIT&&plan->water&&rv_take_tide(&p,&rv_cast.seed)){
                *dst=p;
                if(rv_rules.test||rv_trace_encounters)rv_log("Sodden after Water magic",e->stage,p.id,RV_TIDE);
                continue;
            }
            if(fallen&&!hp&&cause==RV_HIT&&plan->air&&rv_take_wind(&p,&rv_cast.seed)){
                *dst=p;
                if(rv_rules.test||rv_trace_encounters)rv_log("Windbound after Air magic",e->stage,p.id,RV_WIND);
                continue;
            }
            /* A legendary transformation spends this encounter's award.
             * Only a completed, survived fall on the final timeline qualifies. */
            unsigned trait=fallen&&!hp&&!rv_rules.test?rv_rare_return(&p,cause,&rv_cast.seed):0;
            if(trait){
                *dst=p;
                rv_log("earned transformation",e->stage,p.id,trait);
                continue;
            }
            /* One trait per encounter. A proven scar takes precedence over
             * the trial's usual Gatekeeper grant, subject to the same budget. */
            if(cause!=RV_TICK)trait=rv_bond_award(&p,e,i);
            if(!trait&&faded){
                unsigned proposed=plan->event-RV_FADED;
                if(proposed&&rv_offer(&p,&rv_rules,proposed))trait=proposed;
            }else if(!trait)trait=rv_gain_trait(&p,unit,fallen||hp*2<maximum,&rv_cast.seed);
            /* A fall can change a veteran's form once. Keep the existing
             * survival odds and never spend an extra trait slot. */
            if(!form&&fallen&&!hp&&p.meetings>1&&
                (rv_undead_trial(&p)||(!rv_rules.test&&rv_rules.undeadChance&&
                 rv_roll(&rv_cast.seed,rv_rules.undeadChance))))rv_raise(&p);
            *dst=p;
            if(rv_rules.test||rv_trace_encounters)rv_log(fallen?"recovered":"survived",e->stage,p.id,trait);
        }
    }
}
static void rv_spoils(uint8_t *screen){
    ff_end_reveal(ff_reveal_owner);
    rv_cancel_stone_wait();
    /* 35497e forwards the defeat flag to 371000. The results screen copies
     * it to +2b0 at 371166. 372157 obtains this same pool for EXP shares. */
    if(rv_live&&rv_pending.ready&&!rv_pending.settled&&screen){
        unsigned defeated=rv_u32(screen+0x2b0);
        if(!defeated)rv_conclude(rv_primary(),"victory rewards");
        else{
            rh_file_sightings();
            if(rv_rules.test||rv_trace_encounters)rv_log("skipped non-win",rv_pending.stage,0,defeated);
        }
    }
    ((void (*)(uint8_t *))(mm_base+0x3720d0))(screen);
}
/* Both status views hide the word image before clearing its help. The
 * battlefield has separate left and right images, reused as the cursor
 * moves. Select the TARGET rectangle on each use, even after GUEST/AI.
 * The stock branches retain priority and own all objective flags. */
static void rv_badge(void *widget,uint8_t enabled,const uint8_t *ch,int battle){
    ((void (*)(void *,uint8_t))(mm_base+0x262f80))(widget,enabled);
    unsigned key=rv_marker_key(ch),dare=key||!rv_rush||!ch?0:rv_rush->key(ch);
    if(dare)key=dare;
    if(!key||(ch[0x52]&(battle?0xe0:0xa0))||widget==mm_base+0xc98880)return;
    if(battle){
        if(ch[10]==1)return; /* an unrevealed reinforcement */
        ((uint8_t *)widget)[0xdb]=0;
        ((void (*)(void *))(mm_base+0x2625e0))(widget);
    }
    if(dare){if(!rv_rush->badge(widget,dare))return;}
    else if(rv_own){if(!rv_own->badge(widget))return;}
    else ((void (*)(void *,const char *))(mm_base+0x2698b0))(widget,"word_9000_00");
    typedef void (*Visible)(void *,uint8_t,uint8_t);
    (*(Visible **)widget)[1](widget,1,1);
    ((void (*)(void *,unsigned))(mm_base+0x263340))(widget,key);
    ((void (*)(void *))(mm_base+0x262810))(widget);
    if(!dare&&(rv_rules.test||rv_trace_encounters)){
        static unsigned last_stage[2],last_key[2];
        if(last_stage[battle]!=rv_pending.stage||last_key[battle]!=key){
            if(!battle&&key>=RV_HELP_BASE+RV_PET&&key<RV_HELP_BASE+RV_SUMMON_HELP)
                rv_trace_partner("Unit Details",ch,rv_pet_kind(&rv_pending,key-RV_HELP_BASE-RV_PET));
            last_stage[battle]=rv_pending.stage;last_key[battle]=key;
            rv_log(battle?"Battle view badge":"Unit Details badge",rv_pending.stage,key-RV_HELP_BASE,ch[9]);
        }
    }
}
static void rv_header_badge(void *widget,uint8_t enabled,const uint8_t *ch){
    rv_badge(widget,enabled,ch,0);
}
static void rv_battle_badge(void *widget,uint8_t enabled,const uint8_t *ch){
    rv_badge(widget,enabled,ch,1);
}
/* Help link 193 is shared by union_word_icon, img_union_word and
 * img_union_word_r. Resolve a stock row before supplying the trait text. */
static const void *rv_help_row(unsigned group,unsigned param){
    if(group==RV_HELP_GROUP&&((unsigned)(param-RV_HELP_BASE)<RV_HELP_COUNT||(rv_rush&&rv_rush->help(param))))param=0;
    return ((const void *(*)(unsigned,unsigned))(mm_base+0x2bbf20))(group,param);
}
static const char *rv_help_body(void *bank,const char *id,uint8_t flags,const uint8_t *descriptor){
    if(rv_u16(descriptor+4)==RV_HELP_LINK){
        unsigned key=rv_u32(descriptor);
        const char *body=rv_marker_text(key);
        if(!body&&rv_rush&&(body=rv_rush->help(key))!=NULL)return body;
        if(body){
            if(rv_rules.test)rv_log("Select Help badge",rv_pending.stage,key-RV_HELP_BASE,0);
            return body;
        }
    }
    return ((const char *(*)(void *,const char *,uint8_t))(mm_base+0x2b95d0))(bank,id,flags);
}
static void rv_install(const wchar_t *config,int expanded){
    if(wcslen(config)>=sizeof rv_config/sizeof *rv_config)return;
    wcscpy(rv_config,config);
#define RV_READ(k,d,l,h) do { unsigned x=GetPrivateProfileIntW(L"Rivals",L## #k,d,config); \
    rv_rules.k=(x-(unsigned)(l)<=(unsigned)((h)-(l)))?x:d; } while(0)
    RV_READ(story,40,0,100);RV_READ(scaled,40,0,100);RV_READ(random,50,0,100);
    RV_READ(returnChance,80,0,100);RV_READ(doubleChance,20,0,100);RV_READ(thirdChance,10,0,100);
    RV_READ(startStone,50,0,100);RV_READ(startSilent,25,0,100);
    RV_READ(finalStone,50,0,100);RV_READ(apparent,20,0,100);
    if(rv_rules.startSilent>100-rv_rules.startStone)rv_rules.startSilent=100-rv_rules.startStone;
    if(rv_rules.apparent>100-rv_rules.finalStone)rv_rules.apparent=100-rv_rules.finalStone;
    RV_READ(recovery,65,0,100);RV_READ(legend,8,0,100);RV_READ(intermediate,70,0,100);
    RV_READ(slots,6,1,6);RV_READ(points,12,1,12);RV_READ(cast,3,1,RV_CAST);RV_READ(extras,3,1,3);
    RV_READ(companion,30,0,100);RV_READ(rareCompanion,4,0,100);
    RV_READ(rest,2,0,12);RV_READ(gap,1,0,12);RV_READ(lines,1,0,1);RV_READ(test,0,0,1);
    RV_READ(retreatHP,30,1,100);RV_READ(retreatChance,70,0,100);RV_READ(shiftChance,50,0,100);
    RV_READ(waveChance,35,0,100);RV_READ(waveWait,1,1,4);
    /* Preserve previously applied rehearsal INIs until the next Apply. */
    RV_READ(hiddenChance,0,0,100);RV_READ(pairStart,(rv_rules.waveChance?0:100),0,100);
    RV_READ(trioStart,(rv_rules.waveChance?0:100),0,100);
    RV_READ(interiorChance,25,0,100);RV_READ(smokeChance,50,0,100);
    RV_READ(undeadChance,20,0,100);RV_READ(bondChance,100,0,100);
    RV_READ(pumpkinChance,10,0,100);RV_READ(lichChance,5,0,100);
    RV_READ(divineChance,5,0,100);RV_READ(formsTest,0,0,1);
    RV_READ(grudgeChance,75,0,100);RV_READ(fearChance,55,0,100);
    RV_READ(assassinChance,15,0,100);RV_READ(madnessChance,8,0,100);
    RV_READ(secondCompanion,10,0,100);
    RV_READ(beastUpgrade,15,0,100);RV_READ(raiseCompanion,12,0,100);
    RV_READ(retainerChance,35,0,100);
    RV_READ(warlockPumpkin,10,0,100);RV_READ(expressiveUndead,0,0,1);
    RV_READ(poisonChance,20,0,100);
    RV_READ(windChance,10,0,100);
    RV_READ(waterChance,10,0,100);
    RV_READ(fireChance,10,0,100);RV_READ(earthChance,10,0,100);RV_READ(lightningChance,10,0,100);
    RV_READ(iceChance,10,0,100);RV_READ(lightChance,10,0,100);RV_READ(stepChance,10,0,100);
    RV_READ(woundChance,10,0,100);RV_READ(saddleChance,10,0,100);
    rv_rules.catalog=GetPrivateProfileIntW(L"RivalCompanions",L"Catalog",1,config);
#ifdef RV_NEW_LEGENDS
    rv_trial_legend=GetPrivateProfileIntW(L"RivalPlaytest",L"LegendDrill",0,config)==1;
    rv_trace_encounters=GetPrivateProfileIntW(L"RivalPlaytest",L"Trace",0,config)==1;
#endif
#undef RV_READ
    const struct { unsigned site,target;void *handler; } hooks[]={
        {0x2f5e5a,0x2f72e0,(void *)rv_ai_plan},
        {0x2f6c20,0x340ad0,(void *)rv_throw_rank},
        {0x3c7297,0x3c5020,(void *)rv_score_target},
        {0x3c5ea9,0x3c6450,(void *)rv_score_blow},
        {0x2f6ad8,0x3ceb50,(void *)rv_position},
        {0x44d0d0,0x452240,(void *)rv_recruit_check},{0x44fa22,0x452240,(void *)rv_recruit_check},
        {0x332dc8,0x3a1d30,(void *)rv_waterwalk},
        {0x3b2ff7,0x3ab5d0,(void *)rv_turn_events},{0x3b2db9,0x2cfab0,(void *)rv_end_event},
        {0x335f28,0x330910,(void *)rv_construct_sprite},
        /* Battle palette cache, redraws and action sprites. */
        {0x33d94e,0x331920,(void *)rv_battle_palette},{0x33d960,0x331920,(void *)rv_battle_palette},
        {0x342e73,0x331920,(void *)rv_battle_palette},{0x343bef,0x331920,(void *)rv_battle_palette},
        {0x34887b,0x331920,(void *)rv_battle_palette},{0x348cee,0x331920,(void *)rv_battle_palette},
        {0x348db4,0x331920,(void *)rv_battle_palette},{0x34996d,0x331920,(void *)rv_battle_palette},
        {0x3ed082,0x331920,(void *)rv_battle_palette},{0x459448,0x331920,(void *)rv_battle_palette},
        {0x45975d,0x331920,(void *)rv_battle_palette},{0x461dd1,0x331920,(void *)rv_battle_palette},
        {0x4cffe5,0x331920,(void *)rv_battle_palette},
        {0x2d29a8,0x2ef910,(void *)rv_load},{0x2f098e,0x2f0ca0,(void *)rv_spawn},
        {0x36b87c,0x349e0,(void *)rv_comment},
        {0x3b52ce,0x44c420,(void *)rv_auto_next},
        {0x376878,0x342860,(void *)rv_wave_clock},
        {0x3b5632,0x36bb40,(void *)rv_select_turn},
        {0x36ba2d,0x33dd70,(void *)rv_ready_actor},
        {0x3d312e,0x332e10,(void *)rv_speaker},
        {0x3449b4,0x39fa80,(void *)rv_roll_gear},
        {0x371362,0x3720d0,(void *)rv_spoils},
        {0x52aef4,0x262f80,(void *)rv_header_badge},
        {0x39121a,0x262f80,(void *)rv_battle_badge},
        {0x30fce1,0x2bbf20,(void *)rv_help_row},
        {0x30fd03,0x2b95d0,(void *)rv_help_body},
        {0x4ca9fa,0x353fb0,(void *)rv_grant_proc},
        {0x4ca5f5,0x354170,(void *)rv_spend_proc},
        {0x44ac5a,0x354130,(void *)rv_consume_cast},
        {0x4552ea,0x341eb0,(void *)rv_land},{0x4556b1,0x341eb0,(void *)rv_land},
        {0x44d52c,0x451c40,(void *)rv_hit_value},
        {0x454bbb,0x33e240,(void *)rv_hit_fall},{0x3b550d,0x3ab5f0,(void *)rv_post_hit},
        {0x3b2d41,0x33e240,(void *)rv_direct_fall},{0x342248,0x33e240,(void *)rv_direct_fall},
        {0x343d44,0x39fc00,(void *)rv_guest_loot},
        {0x341edc,0x334140,(void *)rv_damage},{0x3936e8,0x33d770,(void *)rv_periodic},
        {0x44c234,0x44b300,(void *)rv_cast_results},
        {0x449439,0x44ba00,(void *)rv_instant_results},
        {0x366f12,0x456d10,(void *)rv_play_results},
        {0x366f80,0x456d10,(void *)rv_play_results},
        {0x364f68,0x475b20,(void *)rv_snapshot},{0x363221,0x4759d0,(void *)rv_rewind},
        /* Expansion owns the five save calls below and dispatches RVL1 itself. */
        {0x32be7c,0x378f30,(void *)rv_normal},{0x32c2ad,0x378f30,(void *)rv_suspend},
        {0x32a33b,0x3791b0,(void *)rv_open},{0x2ed9d9,0x3791b0,(void *)rv_open},
        {0x329ce8,0x31c150,(void *)rv_read_party}
    };
    unsigned first=psp_owns_planner?1u:0u;
    unsigned count=sizeof hooks/sizeof *hooks-(expanded?5u:0u);
    const uint8_t *flight=mm_base+0x68c1a0;
    if(rv_ptr(flight+0x10)!=mm_base+0x3b6060||rv_ptr(flight+0x20)!=mm_base+0x3b15b0||
       rv_ptr(flight+0x30)!=mm_base+0x3b5ec0||rv_ptr(mm_base+0x68bc08)!=mm_base+0x3b6210){
        mm_log("Rivals: incompatible retreat jobs. Disabled.\r\n");return;
    }
    rv_flight_init(flight);
    uint8_t *death_tick=mm_base+0x694010,*original=mm_base+0x4cf600;
    void *replacement=(void *)rv_death_tick;
    if(rv_ptr(death_tick)!=original||rv_ptr(death_tick-8)!=mm_base+0x4cf280||
       rv_ptr(death_tick-16)!=mm_base+0x4cf300){
        mm_log("Rivals: incompatible PERFORM_DEAD methods. Disabled.\r\n");return;
    }
    _Static_assert(sizeof hooks/sizeof *hooks<=4096/32,"Rival call relays exceed one page");
    uint8_t before[sizeof hooks/sizeof *hooks][5],*page=mm_near_page();
    if(!page)return;
    for(unsigned j=first;j<count;j++){
        if(!ssk_call_site(hooks[j].site,hooks[j].target)){
            rv_log("incompatible game call",0,0,hooks[j].site);return;
        }
        memcpy(before[j],mm_base+hooks[j].site,5);
        uint8_t *relay=page+j*32;
        if(hooks[j].site==0x52aef4||hooks[j].site==0x364f68){
            memcpy(relay,"\x49\x89\xf0",3);relay+=3; /* mov r8,rsi */
        }else if(hooks[j].site==0x39121a){
            /* 391169 loads this panel's character. Read it again after
             * the virtual visibility call, which clobbers volatile regs. */
            memcpy(relay,"\x4c\x8b\x87\x80\x04\x00\x00",7);relay+=7; /* mov r8,[rdi+480h] */
        }else if(hooks[j].site==0x363221){
            memcpy(relay,"\x49\x89\xd8",3);relay+=3; /* mov r8,rbx */
        }else if(hooks[j].site==0x4ca5f5){
            memcpy(relay,"\x4d\x89\xf8",3);relay+=3; /* r8 = attacker in r15 */
        }else if(hooks[j].site==0x341edc){
            memcpy(relay,"\x4d\x89\xf0",3);relay+=3; /* mov r8,r14 */
        }else if(hooks[j].site==0x3b5632){
            memcpy(relay,"\x48\x89\xf2",3);relay+=3; /* rdx=turn job (rsi) */
        }else if(hooks[j].site==0x36ba2d){
            memcpy(relay,"\x4c\x89\xf2\x4d\x89\xf8",6);relay+=6; /* rdx=result, r8=battle */
        }else if(hooks[j].site==0x3936e8){
            memcpy(relay,"\x41\x89\xd8",3);relay+=3; /* mov r8d,ebx */
        }else if(hooks[j].site==0x30fd03){
            memcpy(relay,"\x49\x89\xf9",3);relay+=3; /* mov r9,rdi */
        }
        mm_abs_jump(relay,hooks[j].handler);
    }
    FlushInstructionCache(GetCurrentProcess(),page,count*32);
    if(!ssk_item_skills){
        if((!ssk_loadout_active&&!ssk_install_shared_jumps())||!ssk_install_tier_sites()||
            !ssk_install_class_check()){mm_log("Rivals: missing trait routes. Disabled.\r\n");return;}
    }
    if(!vs_install_names()){mm_log("Rivals: native name routes unavailable. Disabled.\r\n");return;}
    unsigned j=first;
    while(j<count&&ssk_call_patch(hooks[j].site,page+32*j))j++;
    if(j<count||!mm_write(death_tick,&replacement,sizeof replacement)){
        if(j==count&&rv_ptr(death_tick)==replacement)mm_write(death_tick,&original,sizeof original);
        while(j>first){j--;mm_write(mm_base+hooks[j].site,before[j],5);}
        mm_log("Rivals: rolled back incomplete installation.\r\n");return;
    }
    rv_reset();rv_live=1;
    mm_log("Rivals of Valeria: roster, reinforcements, pre-fade dialogue, retreats, result and save routes ready.\r\n");
}
