/* Rivals of Valeria. No process addresses or pointers in a save.
 * Only the battle conclusion can move a provisional soldier into the cast. */
#ifndef TOR_RIVAL_CAMPAIGN_H
#define TOR_RIVAL_CAMPAIGN_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
enum { RV_OLD_CAST=5, RV_CAST=10, RV_PARTY=3, RV_PETS=2*RV_PARTY, RV_PLACES=RV_PARTY+RV_PETS, RV_SLOTS=6, RV_ROW=196, RV_NAME=56, RV_TAG=0x314c5652, RV_FOOT=0x52495641 };
/* RVL1 values 1 and 2 predate the ability to identify the finishing blow. */
enum { RV_WITHDREW=1, RV_FELL, RV_POISONED, RV_STRUCK, RV_SHIFTED, RV_FLED, RV_RISEN, RV_STILLED,
       RV_HOLLOWED, RV_UNBURIED, RV_REDEEMED, RV_WINDSWEPT, RV_DRENCHED,
       RV_SCORCHED, RV_BURIED, RV_CHARGED, RV_FROZEN, RV_SPARED, RV_SAVED, RV_TRAINED, RV_BEREAVED, RV_PLUMED, RV_VANISHED };
enum { RV_HOLLOW=121, RV_RING=177, RV_ROOD=178, RV_KIN=183, RV_WIND=184, RV_SHADOW=185, RV_BEAST_KIN=186, RV_TIDE=187, RV_EMBER=188, RV_CAIRN, RV_LODESTAR, RV_ICE, RV_PILGRIM, RV_STEP, RV_WOUND, RV_SADDLE, 
       RV_BATTALION=196,
       RV_GENERAL=197,
       RV_PACKMASTER=198,
       RV_DRAGONMASTER=199,
       RV_GOLEMMASTER=200,
       RV_SMITH=201,
       RV_WITCH_HUNTER=202,
       RV_REAPER=203,
       RV_STORM=204,
       RV_DUELIST=205,
       RV_IMMOVABLE=206,
       RV_PACT=207, RV_LOBBER=208, RV_DARK_CALL=209, RV_MIRROR=210, RV_ORB=211,
       RV_SWIFT_II=212, RV_RENEWAL=213, RV_NINJA=214, RV_BATTLE_MASTER=215,
       RV_INVINCIBLE=216, RV_EAGLE_II=217, RV_FLEET=218, RV_MAX_TRAIT=RV_FLEET };
static int rv_company_id(unsigned id){return (id>=RV_BATTALION&&id<=RV_GOLEMMASTER)||id==RV_PACT;}
/* Existing codes remain valid in both committed and suspended records. */
#define RV_KIND(n,key,ini,tid,span,job,a,b,base) RV_##key=n,
enum {
#include "rival_partners.inc"
    RV_LAST_ALLY=RV_TEMPLAR_NECROMANCER
};
#undef RV_KIND
typedef struct {
    const wchar_t *key;
    uint16_t tid,skills[2];
    uint8_t span,job,living;
} RvCompanion;
#define RV_KIND(n,key,ini,tid,span,job,a,b,base) [n]={ini,tid,{a,b},span,job,base},
static const RvCompanion rv_kinds[RV_LAST_ALLY+1]={
#include "rival_partners.inc"
};
#undef RV_KIND
_Static_assert(RV_LAST_ALLY<255,"Companion codes must fit in a saved byte");
static int rv_beast_kin(unsigned kind){return kind>=RV_KIN_CYCLOPS&&kind<=RV_KIN_Z_DARK_DRAGON;}
static int rv_templar(unsigned kind){return kind>=RV_TEMPLAR_WARRIOR&&kind<=RV_TEMPLAR_NECROMANCER;}
static int rv_mortal_kin(unsigned kind){return kind==RV_SWORN||rv_beast_kin(kind);}
static int rv_linked(unsigned kind){return rv_mortal_kin(kind)||kind==RV_SHADE;}
static unsigned rv_link_trait(unsigned kind){return kind==RV_SHADE?RV_SHADOW:rv_beast_kin(kind)?RV_BEAST_KIN:RV_KIN;}
static unsigned rv_living(unsigned kind){
    return kind<=RV_LAST_ALLY?rv_kinds[kind].living:0;
}
static unsigned rv_partner_kind(unsigned ally){
    if(rv_beast_kin(ally)&&!rv_living(ally))return ally>=RV_KIN_CLOUD_DRAGON?RV_DRAGON:RV_GRYPHON;
    if(rv_living(ally))ally=rv_living(ally);
    if(ally>=RV_CLAY&&ally<=RV_BALDUR)return RV_GOLEM;
    if(ally>=RV_COCKATRICE&&ally<=RV_SPRIGGAN)return RV_GRYPHON;
    if(ally>=RV_HYDRA&&ally<=RV_DARK_DRAGON)return RV_DRAGON;
    if(ally>=RV_BONE_WARRIOR&&ally<=RV_BONE_TERROR)return RV_SKEL;
    if(ally==RV_SPIRIT_WIZARD||ally==RV_SPIRIT_WARLOCK)return RV_GHOST;
    return ally==RV_GOURD_AXE||ally==RV_GOURD_SONG?RV_PUMPKIN:ally;
}
enum { RV_UNCERTAIN=0,RV_TOGETHER,RV_SLAIN,RV_RECRUITED,RV_MISSING };
enum { RV_UNKNOWN=0, RV_TICK, RV_HIT, RV_EXORCISED };
/* Only a living target can be marked for a Dark-spell transformation.
 * Only an undead target can be exorcised. Preserve the two-bit RVL1 field. */
enum { RV_DARK=RV_EXORCISED, RV_AIR=4, RV_WATER=5, RV_FIRE, RV_EARTH, RV_LIGHTNING, RV_ICE_SPELL, RV_LIGHT, RV_CHASM,
       RV_FINISH_BASE=RV_CHASM, RV_LAST_CAUSE=RV_FINISH_BASE+21 };
/* A reaction without a fatal fade means the companion changed sides. */
/* A pair shares one short reply per encounter. This bit is carried in
 * the primary pack and its speech stamp only, never in turn_flags. */
/* Each follower has its own turn-end wait and confirmed exit. These bits
 * live in the encounter only, in flags or second.state, never in a bond. */
enum { RV_REPLIED=4, RV_PET_SENT=8, RV_PET_LEFT=16, RV_REACTED=0x40, RV_PET_LOST=0x80 };
typedef struct {
    unsigned story,scaled,random,returnChance,doubleChance,thirdChance,recovery,legend,
        intermediate,slots,points,cast,extras,rest,gap,lines,test,companion,rareCompanion,
        retreatHP,retreatChance,shiftChance,waveChance,waveWait,undeadChance,bondChance,
          pumpkinChance,lichChance,divineChance,formsTest,
          grudgeChance,fearChance,assassinChance,madnessChance,secondCompanion,
          beastUpgrade,raiseCompanion,retainerChance,catalog,warlockPumpkin,expressiveUndead,windChance,interiorChance,smokeChance,waterChance,
          fireChance,earthChance,lightningChance,iceChance,lightChance,stepChance,woundChance,saddleChance,
          hiddenChance,pairStart,trioStart,poisonChance;
    unsigned startStone,startSilent,finalStone,apparent;
} RvRules;
/* A Rush run remembers fewer at once than there are seats, and for its first battles nobody brings an ordinary companion. The rules
 * above are part of a saved battle, so these two are kept apart; the story leaves them at 0. */
static unsigned rv_most,rv_solo;
/* Rush mode fights every battle on one stage. Its soldiers remember the map
 * instead, counted from RV_SITE, so that the report can name the place. */
enum { RV_RUN_STAGE=211, RV_SITE=270 };
static int rv_from(unsigned origin,unsigned stage){
    return origin==stage||(stage==RV_RUN_STAGE&&origin>=RV_SITE&&origin<540);
}
typedef struct {
    uint32_t id, last;
    uint16_t origin, meetings, scars, ally_name; /* unused RVL1 victories word */
    uint8_t row[RV_ROW];
    char name[RV_NAME];
    uint8_t earned[RV_SLOTS];
    /* Two persistent personality bits seed dialogue and gear. The other bits describe
     * Wound and Saddle only when the corresponding trait is present. */
    uint8_t personality:2,wound:5,saddle:1;
    uint8_t last_fate, last_level, ally;
    /* Two former padding bytes. Zero is also the legacy, unknown bond.
     * Ignore the retired one-return flag in bit 7 of older RVL1 saves. */
    uint8_t bond,former;
} RvPerson;
/* A feud belongs to a saved soldier, independently of their body or traits.
 * Slot reuse must never pass one soldier's target on to the next. */
enum { RV_CALM, RV_GRUDGE, RV_HUNT, RV_MAD };
typedef struct {
    uint32_t owner,foe,mark;
    uint8_t mode,fear,claims,losses;
} RvMemory;
typedef struct {
    RvMemory goal;
    /* Mutually exclusive outcomes on a timeline. A living departure
     * has no killer. Keep its evidence in the same rewind/suspend record. */
    union {
        uint32_t bane;
        struct { uint8_t level, award, reserved, tag; } exit;
    };
    /* Only nine tribes exist. Keep the private final roll alongside
     * the attacker through suspend and Chariot, without spending a slot. */
    uint8_t tribe:6,outcome:2;
    uint8_t fulfilled:1,bereaved:2,entrance:3,calls:2;
    /* The old assigned byte held 0 or 1. Keep that bit and carry the
     * spell qualifiers beside it through suspend and Chariot snapshots. */
    uint8_t assigned:1,air:1,water:1,scar:5;
    uint8_t event;
} RvPursuit;
_Static_assert(sizeof(RvPursuit)==24&&offsetof(RvPursuit,event)==23,"RVL1 pursuit layout changed");
/* Keep the RVL1 v2 layout and its original zero/one values. Once a living
 * rival reaches the real final fade it can no longer take an opening turn.
 * Record that event plus a provisional trait (zero means none). The killer
 * in bane and any completed contract remain independent of this result. */
enum { RV_LASHED=1, RV_FADED=2 };
enum { RV_STONE_FADE=1, RV_APPARENT, RV_LAST_FALL };
/* No roster marker. This byte was padding in the pending draw. An old
 * suspended reservoir winner (debut 0) can still finish silently. */
enum { RV_PASS=1, RV_QUIET, RV_HINT, RV_REVEAL, RV_SPOKE=128 };
_Static_assert(RV_FADED+RV_MAX_TRAIT<=UINT8_MAX,"Rival outcome no longer fits");
enum { RV_EXIT_TAG=0xd1 }; /* Outside the 1..100 army index in a foe key. */
/* Committed state holds the bond result. Pending state holds the joined
 * bit and the independent dialogue / casualty flags for this actor. */
typedef struct {uint16_t name;uint8_t kind,state;} RvSecond;
enum { RV_JOINED=1 };
typedef struct {
    uint8_t ally,joined,flags,priorSecond;
    RvSecond second;
} RvPack;
typedef struct {
    uint32_t seed, seq, serial, last;
    RvPerson cast[RV_CAST];
    RvMemory memory[RV_CAST];
    RvSecond seconds[RV_CAST];
} RvCampaign;
/* The original suspend format used this byte as a boolean. Bit 0 keeps
 * that meaning. Only the pending encounter carries a retreat decision. */
enum { RV_GREETED=1,RV_RUN=2,RV_STONE=4,RV_SENT=8,RV_LEFT=16,RV_BARK=32,
       RV_FAREWELL=64,RV_WAVE=128 };
typedef struct {
    RvPerson who;
    uint8_t index, seat, slot, turn_flags;
} RvMember;
/* The original enemies and the returning party have separate histories.
 * Only a suspended fight with both needs additional on-disk space. */
enum { RV_DISCOVERY=0x31444c46, RV_ORIGINAL_ROWS=50 };
typedef struct {
    uint32_t bane;
    uint8_t tribe,slot,cause,confirmed;
} RvLoss;
/* The roster must have fewer than 50 original rows to admit a rival.
 * The final unused loss slot holds a battle roll and the last army seat
 * copied by each rival. A zeroed older suspend has no exclusions. */
typedef struct { uint32_t roll;uint8_t avoid[RV_PARTY],debut; } RvCallDraw;
_Static_assert(sizeof(RvCallDraw)==sizeof(RvLoss),"Summon draw changed suspend size");
typedef struct {
    uint32_t tag,seed;
    uint8_t rows,total,pick,armed;
    RvLoss loss[RV_ORIGINAL_ROWS-1];
    RvCallDraw summons;
    RvPerson survivor;
} RvDiscovery;
_Static_assert(sizeof(RvDiscovery)<=RV_PARTY*sizeof(RvMember),"Discovery exceeds RVL1 pending space");
typedef struct {
    uint32_t stage, signature;
    uint8_t count,ready,settled,arrived;
    RvMember members[RV_PARTY];
    uint8_t legacy[3],finishes; /* RVL1 v1-4 companion header, then two bits per rival */
    RvPursuit plans[RV_PARTY];
    RvPack packs[RV_PARTY];
    RvDiscovery discovery;
} RvEncounter;
/* First companions precede all second companions in the appended roster.
 * The owner index is encounter-local. A permanent bond follows the cast seat. */
static unsigned rv_pet_kind(const RvEncounter *e,unsigned k){
    const RvPack *p=e->packs+k%RV_PARTY;
    return k<RV_PARTY?p->ally:p->second.kind;
}
static int rv_pet_joined(const RvEncounter *e,unsigned k){
    const RvPack *p=e->packs+k%RV_PARTY;
    return k<RV_PARTY?p->joined:(p->second.state&RV_JOINED);
}
static unsigned rv_pet_offset(const RvEncounter *e,unsigned k){
    unsigned n=e->count;
    for(unsigned j=0;j<k;j++)n+=!!rv_pet_kind(e,j);
    return n;
}
static unsigned rv_extra_count(const RvEncounter *e){return rv_pet_offset(e,RV_PETS);}
static unsigned rv_pet_key(const RvEncounter *e,const uint8_t *ch){
    if(!ch||!e->count)return RV_PETS;
    unsigned index=e->members[0].index+e->count;
    for(unsigned k=0;k<RV_PETS;k++)
        if(rv_pet_kind(e,k)&&index++==ch[9])return rv_pet_joined(e,k)?k:RV_PETS;
    return RV_PETS;
}
static uint8_t *rv_pet_flags(RvEncounter *e,unsigned k){
    RvPack *p=e->packs+k%RV_PARTY;
    return k<RV_PARTY?&p->flags:&p->second.state;
}
static int rv_reacted(const RvPack *p){return (p->flags|p->second.state)&RV_REACTED;}
static int rv_discovering(const RvEncounter *e){
    return e->ready&&!e->settled&&e->discovery.tag==RV_DISCOVERY;
}
/* Retain just the dialogue flags for pre-suspend Chariot turns. Never
 * infer a death, contract kill or withdrawal from a speech record. */
enum {RV_HISTORY=64, RV_SAID=RV_GREETED|RV_BARK, RV_CALL_SHIFT=6, RV_CALL_MASK=3<<RV_CALL_SHIFT};
typedef struct { uint32_t actors;uint8_t said[RV_PARTY],valid; } RvLineStamp;
typedef struct { uint32_t next;RvLineStamp turns[RV_HISTORY]; } RvLines;
typedef struct {
    uint32_t version;
    RvCampaign campaign;
    RvEncounter pending;
    RvLines lines;
    uint32_t checksum;
} RvArchive;
/* Versions 8/9/10 are 5/6/7 with ten entries in EACH committed array.
 * Keep writing the original five-seat layout until the sixth seat is used. */
enum {RV_EXPANDED_BYTES=(RV_CAST-RV_OLD_CAST)*(sizeof(RvPerson)+sizeof(RvMemory)+sizeof(RvSecond)),
      RV_ARCHIVE_V2=offsetof(RvArchive,pending.discovery)+4-RV_EXPANDED_BYTES,
      RV_ARCHIVE_V3=offsetof(RvArchive,lines)+4-RV_EXPANDED_BYTES,
      RV_ARCHIVE_V4=sizeof(RvArchive)-RV_EXPANDED_BYTES};
_Static_assert(RV_ARCHIVE_V2==2488 && RV_ARCHIVE_V3==3180 && RV_ARCHIVE_V4==3696 && RV_EXPANDED_BYTES==1500 &&
               offsetof(RvCampaign,cast)==16 && offsetof(RvCampaign,memory)==2816 &&
               offsetof(RvCampaign,seconds)==2976 && offsetof(RvEncounter,packs)==940 &&
               offsetof(RvEncounter,plans)==868 && sizeof(RvPerson)==280 && offsetof(RvPerson,name)==212 &&
               offsetof(RvPerson,earned)==268 && offsetof(RvPerson,last_level)==276 &&
               offsetof(RvPerson,ally_name)==14 && offsetof(RvPerson,bond)==278,
               "RVL1 changed. Migrate existing saves and the editor reader.");
static uint32_t rv_u32(const void *p){uint32_t n;memcpy(&n,p,4);return n;}
static uint16_t rv_u16(const void *p){uint16_t n;memcpy(&n,p,2);return n;}
static uint32_t rv_next(uint32_t *s){
    uint32_t x=*s?*s:0x3952b2bf;
    x^=x<<13; x^=x>>17; x^=x<<5;return *s=x;
}
static int rv_roll(uint32_t *s,unsigned pct){return rv_next(s)%100<pct;}
static uint32_t rv_sum(const void *src,size_t len){
    const uint8_t *p=src;uint32_t x=2166136261u;
    for(size_t i=0;i<len;i++)x=(x^p[i])*16777619u;
    return x;
}
static unsigned rv_cost(unsigned n){
    if(!n)return 0;
    if((n>=RV_BATTALION&&n<=RV_MIRROR)||(n>=RV_NINJA&&n<=RV_FLEET))return 3;
    if(n==RV_BEAST_KIN||n==RV_SHADOW||n==RV_KIN||n==117||(n>=119&&n<=121)||n==131||n==132||n==RV_RING||n==RV_ROOD)return 3;
    if((n>=168&&n<=170)||n==RV_WIND||n==RV_TIDE)return 1;
    if(n==113||n==114||n==115||n==116||n==118||n==146||n==159||n==160||n==161)return 3;
    if(n<=48||(n>=57&&n<=64)||n==134||n==137||n==140||n==142||n==143||n==154||n==155||n==164||n==166||n==167)return 1;
    return 2;
}
static unsigned rv_spent(const RvPerson *p){
    unsigned pts=0;
    for(unsigned k=0;k<RV_SLOTS;k++)pts+=rv_cost(p->earned[k]);
    return pts;
}
static int rv_generic(const uint8_t *r);
/* The upgraded soldiers of the later battles have classes and bodies of their own: 111 to 126 are the sixteen of the humans (bodies
 * 256 to 319, four each), 132 to 140 one for every other people (340 to 375). The game's table of classes ties each of them to an
 * ordinary one, whose weapons and skills it has. Whatever a class or a body decides about a rival (traits, companions, words, the
 * way out) goes by that one. The unit itself stays what it is. */
static unsigned rv_base_job(unsigned job){
    static const uint8_t folk[]={58,17,18,58,20,21,19,7,15,22,1,8};
    if(job>=111&&job<=126)return job-110;
    if(job>=129&&job<=140)return folk[job-129];
    return job;
}
static unsigned rv_base_body(unsigned t){
    if(t>=256&&t<=319)return 159+2*(t&3);
    if(t>=340&&t<=355)return t-340+167;
    if(t>=364&&t<=375)return t-364+199;
    return t;
}
/* One of the peoples whose ordinary soldiers can become rivals, in its upgraded class. Liches, angels, skeletons and ghosts cannot. */
static int rv_elite(unsigned t,unsigned job){
    return (t>=256&&t<=319&&job==111+(t-256)/4)||(t>=340&&t<=355&&job==132+(t-340)/4)||(t>=364&&t<=375&&job==138+(t-364)/4);
}
static unsigned rv_job(const RvPerson *p){return rv_base_job(p->row[6]);}
static void rv_set_body(uint8_t *row,unsigned t){row[2]=(uint8_t)t;row[3]=(uint8_t)(t>>8);}
static unsigned rv_form(const RvPerson *p){
    unsigned t=rv_u16(p->row+2);
    return t>=183&&t<=190?RV_SKEL:t>=191&&t<=198?RV_GHOST:0;
}
static int rv_legend_id(unsigned id){
    return id==RV_HOLLOW||id==RV_RING||id==RV_ROOD;
}
static unsigned rv_legend_body(const RvPerson *p){
    for(unsigned i=0;i<RV_SLOTS;i++)if(rv_legend_id(p->earned[i]))return p->earned[i];
    return 0;
}
static unsigned rv_original_job(const RvPerson *p){
    return (rv_form(p)||rv_legend_body(p))?p->former:p->row[6];
}
static unsigned rv_first_job(const RvPerson *p){return rv_base_job(rv_original_job(p));}
static int rv_undead_row(const uint8_t *r){
    unsigned t=rv_u16(r+2),j=r[6];
    return (t>=183&&t<=190&&(j==1||j==2||j==6||j==7))||
           (t>=191&&t<=198&&(j==3||j==15));
}
static int rv_has(const RvPerson *p,unsigned id);
static int rv_person_ok(const RvPerson *p){
    if(!p->id)return 1;
    if(rv_linked(p->ally)&&!rv_has(p,rv_link_trait(p->ally)))return 0;
    if(!memchr(p->name,0,RV_NAME)||p->ally>RV_LAST_ALLY||p->wound>21|| (!!p->wound!=!!rv_has(p,RV_WOUND))|| (p->saddle&&!rv_has(p,RV_SADDLE))||p->row[0x9a]>1)return 0;
    uint8_t row[RV_ROW];memcpy(row,p->row,sizeof row);row[0x9a]=0;
    unsigned legend=rv_legend_body(p);
    if(rv_form(p)||legend){
        unsigned tid=rv_u16(row+2),job=row[6];
        if(!p->meetings||!p->row[0x9a]||!rv_original_job(p))return 0;
        if(legend==RV_HOLLOW){
            if(tid<207||tid>210||(job!=8&&job!=22&&job!=62))return 0;
        }else if(legend){
            if(tid<159||tid>166||job!=(legend==RV_RING?17u:18u))return 0;
        }else if(!rv_undead_row(row)&&!(job==rv_first_job(p)&&job>=1&&job<=16))return 0;
        /* Apply the same generic-only checks to the original human job. */
        unsigned was=rv_original_job(p);
        row[6]=(uint8_t)was;rv_set_body(row,was>=111&&was<=126?256+4*(was-111):159);
    }
    if(!rv_generic(row)||row[13]!=1||row[4]||row[8]||row[9]||rv_u16(row+0x96))return 0;
    unsigned legends=0;
    for(unsigned k=0;k<RV_SLOTS;k++){
        if(p->earned[k]>RV_MAX_TRAIT || (k&&p->earned[k]&&!p->earned[k-1]))return 0;
        legends+=rv_cost(p->earned[k])==3;
        for(unsigned j=0;j<k;j++)if(p->earned[k]&&p->earned[k]==p->earned[j])return 0;
    }
    return legends<=1&&rv_spent(p)<=12;
}
/* Section framing shared with EQX1. A missing section is a fresh branch. */
static int rv_decode(const uint8_t *buf,size_t len,RvArchive *out){
    int found=0,party=0;
    memset(out,0,sizeof *out);
    if(!buf||len<80||len>0x2f0000||len%4)return -1;
    for(size_t at=64;at<=len-16;){
        const uint8_t *head=buf+at;
        uint32_t tag=rv_u32(head),size=rv_u32(head+4),token=rv_u32(head+8);
        if(rv_u32(head+12))return -1;
        if(tag==0xffff)return party&&at+16==len&&!size&&token==0xdeadbeef?found:-1;
        if(!tag)party=1;
        if(size<4||size>len-at-16||rv_u32(head+12+size)!=token)return -1;
        if(tag==RV_TAG){
            if(found||token!=RV_FOOT||size<12)return -1;
            const uint8_t *raw=head+16;
            if(rv_sum(raw,size-8)!=rv_u32(raw+size-8))return -1;
            unsigned version=rv_u32(raw),seats=version>=8?RV_CAST:RV_OLD_CAST;
            if(size==2296&&version==1){
                /* Original RVL1 had no memories. Copy the two fixed prefixes,
                 * leaving the appended records zeroed. */
                out->version=2;
                memcpy(&out->campaign,raw+4,1416);
                memcpy(&out->pending,raw+1420,868);
                out->checksum=rv_sum(out,offsetof(RvArchive,checksum));
            }else{
                if(version<2||version>10)return -1;
                unsigned format=2+(version-2)%3;
                unsigned bytes=format==2?RV_ARCHIVE_V2:format==3?RV_ARCHIVE_V3:RV_ARCHIVE_V4;
                if(version>=8)bytes+=RV_EXPANDED_BYTES;
                if(size!=bytes+4-(version<5?44:0))return -1;
                out->version=version;
                const uint8_t *cursor=raw+4;
                size_t prefix=offsetof(RvCampaign,cast)+seats*sizeof(RvPerson);
                memcpy(&out->campaign,cursor,prefix);cursor+=prefix;
                memcpy(out->campaign.memory,cursor,seats*sizeof(RvMemory));cursor+=seats*sizeof(RvMemory);
                if(version>=5){
                    memcpy(out->campaign.seconds,cursor,seats*sizeof(RvSecond));cursor+=seats*sizeof(RvSecond);
                }
                size_t pending=version<5?offsetof(RvEncounter,packs):offsetof(RvEncounter,discovery);
                memcpy(&out->pending,cursor,pending);cursor+=pending;
                if(format>=3){
                    memcpy(&out->pending.discovery,cursor,sizeof(RvDiscovery));cursor+=sizeof(RvDiscovery);
                }
                if(format==4)memcpy(&out->lines,cursor,sizeof(RvLines));
                out->checksum=rv_u32(raw+size-8);
                if(format==2&&!out->pending.count&&rv_u32(out->pending.members)==RV_DISCOVERY){
                    memcpy(&out->pending.discovery,out->pending.members,sizeof(RvDiscovery));
                    memset(out->pending.members,0,sizeof out->pending.members);
                }
                if(format==3&&(!out->pending.count||!rv_discovering(&out->pending)))return -1;
            }
            if(out->version==4||out->version==7||out->version==10){
                if(!out->pending.arrived||out->pending.settled||out->lines.next>=RV_HISTORY)return -1;
                for(unsigned i=0;i<RV_HISTORY;i++){
                    const RvLineStamp *stamp=out->lines.turns+i;
                    if(stamp->valid>1)return -1;
                    for(unsigned j=0;j<RV_PARTY;j++)if(stamp->said[j]&~(RV_SAID|RV_REPLIED|RV_CALL_MASK))return -1;
                }
            }
            RvEncounter *e=&out->pending;
            if(e->count>RV_PARTY||out->campaign.serial>0x7fffffff||
               out->campaign.last>out->campaign.seq||e->ready>1||e->arrived>e->count||
               (e->count&&(!e->ready||e->stage<4||e->stage>=540)))return -1;
            if(out->version<5){
                unsigned owner=e->legacy[1];
                if(e->legacy[0]){
                    if(owner>=e->count)return -1;
                    e->packs[owner]=(RvPack){.ally=e->legacy[0],.joined=e->legacy[2],
                        .flags=e->finishes&(RV_REACTED|RV_PET_LOST)};
                }else if(e->legacy[2])return -1;
                memset(e->legacy,0,sizeof e->legacy);
                e->finishes&=63;
            }
            for(unsigned i=0;i<RV_PARTY;i++){
                const RvPack *pack=e->packs+i;
                const RvSecond *other=&pack->second;
                if((rv_linked(pack->ally)&&!rv_has(&e->members[i].who,rv_link_trait(pack->ally)))||
                   (rv_linked(other->kind)&&!rv_has(&e->members[i].who,rv_link_trait(other->kind))))return -1;
                if(pack->priorSecond>RV_MISSING||pack->ally>RV_LAST_ALLY||(pack->ally&&i>=e->count)||pack->joined>1||
                   (pack->joined&&!pack->ally)||(pack->flags&~(RV_REPLIED|RV_PET_LEFT|RV_REACTED|RV_PET_LOST))||
                   (pack->flags&&!pack->joined)||other->kind>RV_LAST_ALLY||
                   (other->kind&&(!pack->ally||other->kind==pack->ally))||
                   (other->state&~(RV_JOINED|RV_PET_LEFT|RV_REACTED|RV_PET_LOST))||
                   (other->state&&(!other->kind||!pack->joined||!(other->state&RV_JOINED))))return -1;
            }
            if(e->count&&e->members[0].index+rv_extra_count(e)>RV_ORIGINAL_ROWS)return -1;
            if(rv_discovering(e)){
                const RvDiscovery *d=&e->discovery;
                if(e->stage<4||e->stage>=540||!d->rows||d->rows>=RV_ORIGINAL_ROWS||
                   d->armed>1||d->total>d->rows||d->pick>=d->rows)return -1;
                for(unsigned j=0;j<e->count;j++)
                    if(e->members[j].index!=d->rows+j||!e->members[j].who.meetings)return -1;
                unsigned confirmed=0;
                for(unsigned j=0;j<d->rows;j++){
                    const RvLoss *loss=d->loss+j;
                    if(loss->tribe>9||loss->slot>=62||loss->cause>RV_LAST_CAUSE||loss->confirmed>2)return -1;
                    confirmed+=loss->confirmed==1;
                }
                const RvPerson *p=&d->survivor;
                unsigned first=d->summons.debut&~RV_SPOKE;
                if(first>RV_REVEAL||(first>=RV_QUIET&&confirmed!=1)||(first==RV_PASS&&confirmed)||
                   ((d->summons.debut&RV_SPOKE)&&first<RV_HINT))return -1;
                if(confirmed!=d->total||(confirmed&&(!d->armed||d->loss[d->pick].confirmed!=1||
                   p->id!=out->campaign.serial+1||!rv_from(p->origin,e->stage)||p->meetings!=1||
                   !p->name[0]||!rv_person_ok(p)||p->earned[1]||p->ally)))return -1;
            }
            for(unsigned i=0;i<RV_CAST;i++){
                const RvPerson *p=out->campaign.cast+i;
                const RvMemory *memo=out->campaign.memory+i;
                const RvSecond *second=out->campaign.seconds+i;
                if(rv_linked(second->kind)&&(!rv_has(p,rv_link_trait(second->kind))||rv_linked(p->ally)))return -1;
                if(second->kind>RV_LAST_ALLY||second->state>RV_MISSING||
                   (second->kind&&(!p->id||!p->ally)))return -1;
                if((memo->owner&&memo->owner!=p->id)||memo->mode>RV_MAD||memo->fear>9)return -1;
                if(!rv_person_ok(p)||p->id>out->campaign.serial||p->last>out->campaign.seq)return -1;
                if(p->id&&(!p->meetings||!p->name[0]))return -1;
                for(unsigned j=0;j<i;j++)if(p->id&&p->id==out->campaign.cast[j].id)return -1;
            }
            for(unsigned i=0;i<e->count;i++){
                const RvMember *m=&e->members[i];
                const RvPursuit *plan=e->plans+i;
                if((plan->goal.owner&&plan->goal.owner!=m->who.id)||plan->goal.mode>RV_MAD||
                   plan->goal.fear>9||plan->tribe>9||
                   (plan->calls&&!rv_has(&m->who,RV_DARK_CALL)&&
                    !(plan->calls==1&&rv_has(&m->who,RV_MIRROR)))||
                   (plan->entrance&&plan->entrance<4)||(plan->water&&plan->air)||plan->scar>RV_LAST_CAUSE-RV_WATER||
                   (plan->scar&&(plan->air||plan->water))||
                   (plan->outcome&&plan->event<RV_FADED)||plan->event>RV_FADED+RV_MAX_TRAIT)return -1;
                for(unsigned j=0;j<i;j++)if(m->seat==e->members[j].seat||m->index==e->members[j].index)return -1;
                if((m->turn_flags&(RV_RUN|RV_STONE))==(RV_RUN|RV_STONE)||
                   !m->who.id||!rv_person_ok(&m->who)||m->seat>=seats||m->index>=50||
                   (m->slot!=255&&m->slot>=62))return -1;
            }
            found=1;
        }
        at=(at+16+size+3)&~(size_t)3; /* variable-sized native sections have padding */
    }
    return -1;
}
static size_t rv_append(uint8_t *p,size_t len,size_t cap,const RvCampaign *c,const RvEncounter *battle,const RvLines *lines){
    RvArchive a;
    if(battle&&battle->count>RV_PARTY)return 0;
    int mixed=battle&&battle->count&&rv_discovering(battle);
    /* Reducing the editor setting parks higher seats. Their owners and both
     * bonds must survive every subsequent save, including a suspend. */
    unsigned seats=RV_OLD_CAST;
    for(unsigned i=RV_OLD_CAST;i<RV_CAST;i++)if(c->cast[i].id)seats=RV_CAST;
    if(battle)for(unsigned i=0;i<battle->count;i++)if(battle->members[i].seat>=RV_OLD_CAST)seats=RV_CAST;
    unsigned extra=seats==RV_CAST?RV_EXPANDED_BYTES:0;
    int history=battle&&battle->arrived&&lines&&lines->turns[0].valid&&len<=cap&&cap-len>=RV_ARCHIVE_V4+extra+20;
    uint32_t bytes=(history?RV_ARCHIVE_V4:mixed?RV_ARCHIVE_V3:RV_ARCHIVE_V2)+extra;
    if(len>cap||cap-len<bytes+20||rv_decode(p,len,&a)!=0)return 0;
    a.version=(history?7:mixed?6:5)+(extra?3:0);
    if(history)a.lines=*lines;
    if(battle){
        a.pending=*battle;
        /* Only a confirmed exit belongs to the suspend. Job pointers and
         * the wait for their completion belong to this process. */
        for(unsigned k=0;k<RV_PETS;k++)*rv_pet_flags(&a.pending,k)&=~RV_PET_SENT;
    }
    if(!mixed&&rv_discovering(&a.pending))
        memcpy(a.pending.members,&a.pending.discovery,sizeof(RvDiscovery));
    uint32_t header[4]={RV_TAG,bytes+4,RV_FOOT,0};
    memmove(p+len+4+bytes,p+len-16,16);
    memcpy(p+len-16,header,16);
    uint8_t *cursor=p+len;
    memcpy(cursor,&a.version,4);cursor+=4;
    size_t prefix=offsetof(RvCampaign,cast)+seats*sizeof(RvPerson);
    memcpy(cursor,c,prefix);cursor+=prefix;
    memcpy(cursor,c->memory,seats*sizeof(RvMemory));cursor+=seats*sizeof(RvMemory);
    memcpy(cursor,c->seconds,seats*sizeof(RvSecond));cursor+=seats*sizeof(RvSecond);
    size_t pending=(mixed||history)?sizeof(RvEncounter):offsetof(RvEncounter,discovery);
    memcpy(cursor,&a.pending,pending);cursor+=pending;
    if(history)memcpy(cursor,&a.lines,sizeof(RvLines));
    uint32_t checksum=rv_sum(p+len,bytes-4);
    memcpy(p+len+bytes-4,&checksum,4);
    memcpy(p+len+bytes,header+2,4);
    return len+20+bytes;
}
static unsigned rv_count(const RvPerson *p){
    unsigned n=0;while(n<RV_SLOTS&&p->earned[n])n++;return n;
}
static int rv_has(const RvPerson *p,unsigned id){
    for(unsigned i=0;i<RV_SLOTS;i++)if(p->earned[i]==id)return 1;
    return 0;
}
static unsigned rv_group(unsigned id){
    if((id>=122&&id<=132)||(id>=179&&id<=182))return 122;
    switch(id){
    case 41:case 43:case 44:case 89:case RV_STEP:return 90;
    case RV_IMMOVABLE:return 69;
    case RV_WITCH_HUNTER:return 142;
    case RV_SMITH:case RV_DUELIST:case 42:return 45;
    case 63:return 73;
    case 162:return 69;
    case 67:return 3;
    case 117:return 78;
    case 119:return 90;
    case 120:return 45;
    case RV_HOLLOW:return 15;
    case RV_RING:return 56;
    case RV_ROOD:return 83;
    case 74:case 75:case 76:case 77:return 73;
    case 68:return 1;
    case 45:case 46:case 47:case 48:case 66:case 93:case 94:case 95:case 96:return 45;
    case 90:case 91:case 92:return 90;
    /* Bringers and elemental touches compete with both blade autos. */
    case RV_NINJA:case 97:case 98:case 99:case 100:case 101:case 139:case 140:return 97;
    case 103:case 104:return 103;
    case 113:return 65;
    case 36:case 37:case 38:case 39:case 40:case 108:case 109:case 110:case 111:case 112:case RV_ORB:return 36;
    case 114:return 3;
    case 25:case 26:case 27:case 28:case 105:case 106:return 25;
    case 69:case 135:case 137:case 138:case 157:case 158:case 159:case 160:case 161:return 69;
    case 142:case 143:case 144:case 145:case 146:case 147:case 148:case 163:return 142;
    case 149:case 150:case 151:case 152:case 154:return 149;
    case 155:case 156:return 155;
    default:return id;
    }
}
static int rv_orb(unsigned id){return id==RV_ORB||id==111||id==112;}
static int rv_packed_orb(const RvPerson *p,unsigned id){return rv_orb(id)&&rv_has(p,RV_LOBBER);}
/* An upgrade occupies one earned slot even if two or three lower ranks
 * were earned separately. Never roll those lower ranks back in. */
static int rv_supersedes(unsigned id,unsigned old){
    switch(id){
    case RV_SWIFT_II:return old==9;
    case RV_FLEET:return old==9||old==RV_SWIFT_II||old==14;
    case RV_BATTLE_MASTER:return old==5||old==6||old==8;
    default:return 0;
    }
}
/* Price the replacement, never both ranks. One committed deed buys one change. */
static int rv_offer(RvPerson *p,const RvRules *r,unsigned id){
    if(!id||id>RV_MAX_TRAIT||rv_has(p,id))return 0;
    if(id>=RV_EMBER&&id<=RV_SADDLE&&p->last_fate!=RV_SCORCHED+(id-RV_EMBER))return 0;
    if(rv_company_id(id)&&(!r->companion||!r->secondCompanion))return 0;
    if(id==RV_TIDE&&p->last_fate!=RV_DRENCHED)return 0;
    if(id==RV_WIND&&p->last_fate!=RV_WINDSWEPT)return 0;
    if((id==RV_BEAST_KIN||id==RV_KIN||id==RV_SHADOW)&&(!r->companion||(p->ally&&!r->secondCompanion)))return 0;
    unsigned pos=rv_count(p),cost=rv_cost(id),upgrades=0;
    if(id==97){
        if(p->last_fate!=RV_POISONED)return 0;
    }else if(!pos&&cost!=1&&!rv_legend_id(id)&&id<RV_EMBER)return 0;
    if(cost==3&&p->meetings<5&&!rv_legend_id(id)&&id!=131&&id!=132)return 0;
    for(unsigned k=0;k<RV_SLOTS;k++){
        unsigned old=p->earned[k];
        if(!old)continue;
        if(cost==3&&rv_cost(old)==3)return 0;
        if(rv_supersedes(old,id))return 0;
        if(rv_supersedes(id,old)){upgrades|=1u<<k;continue;}
        if((id==RV_NINJA&&old==16)||(old==RV_NINJA&&id==16))return 0;
        /* The two Shot slots can accommodate one earned orb. Do not
         * displace a different earned item and leave its trait inert. */
        if((id==RV_LOBBER&&rv_group(old)==36&&!rv_orb(old))||
           (old==RV_LOBBER&&rv_group(id)==36&&!rv_orb(id)))return 0;
        if(rv_group(old)==122&&rv_group(id)==122){
            if((old==131&&id==122)||(old==132&&id==129))return 0;
            continue;
        }
        if(rv_group(old)==rv_group(id)){
            if((old==1&&id==68)||(old==3&&(id==114||id==67))||(old==65&&id==113)||
               (old==78&&id==117)||(old==90&&id==119)||(old==66&&(id==120||id==RV_DUELIST))||
               (id==RV_SMITH&&((old>=45&&old<=48)||(old>=93&&old<=96)))||
               (old==15&&id==RV_HOLLOW)||(old==56&&id==RV_RING)||(old==83&&id==RV_ROOD)||
               (old==63&&id>=73&&id<=77)||(old==41&&id==89)||
               ((old==42||(old>=45&&old<=48))&&id>=93&&id<=96))pos=k;
            else return 0;
        }
        if((id==RV_SMITH&&rv_group(old)==90)||(old==RV_SMITH&&rv_group(id)==90))return 0;
        if((id==RV_IMMOVABLE&&(old==4||old==RV_CAIRN))||(old==RV_IMMOVABLE&&(id==4||id==RV_CAIRN)))return 0;
        if((id==RV_CAIRN&&(old==29||old==30))||(old==RV_CAIRN&&(id==29||id==30)))return 0;
        if((id==RV_ICE&&(old==57||old==159))||(old==RV_ICE&&(id==57||id==159)))return 0;
        if((id==RV_STEP&&old==RV_WIND)||(old==RV_STEP&&id==RV_WIND))return 0;
        if((id==RV_PILGRIM&&(old==78||old==117))||(old==RV_PILGRIM&&(id==78||id==117)))return 0;
        if((id==114&&old==4)||(old==114&&id==4))return 0;
        if((id==113&&rv_group(old)==25)||(old==113&&rv_group(id)==25))return 0;
        if((id==118&&(old==84||old==85))||(old==118&&(id==84||id==85)))return 0;
        if((id==116&&old==160)||(id==160&&old==116))return 0;
        if((id==120&&old==71)||(id==71&&old==120))return 0;
        if((id==RV_ROOD&&rv_group(old)==69)||(old==RV_ROOD&&rv_group(id)==69))return 0;
        if((id==119&&(rv_group(old)==45||old==88))||(old==119&&(rv_group(id)==45||id==88)))return 0;
        if(id>=49&&id<=56&&old>=49&&old<=56)return 0;
        /* Magic Time! already grants Spellcraft and Spellstrike. */
        if((id==152&&(rv_group(old)==103||old==80))||
           (old==152&&(rv_group(id)==103||id==80)))return 0;
    }
    if(upgrades){
        uint8_t kept[RV_SLOTS]={0};
        unsigned used=0,points=0;
        for(unsigned k=0;k<rv_count(p);k++){
            unsigned v=p->earned[k];
            if(upgrades&(1u<<k)){
                if(!cost)continue;
                v=id;cost=0;
            }
            kept[used++]=(uint8_t)v;points+=rv_cost(v);
        }
        if(used>r->slots||points>r->points)return 0;
        memcpy(p->earned,kept,sizeof kept);
        return 1;
    }
    if(pos>=r->slots||pos>=RV_SLOTS||rv_spent(p)+cost-rv_cost(p->earned[pos])>r->points)return 0;
    p->earned[pos]=(uint8_t)id;
    return 1;
}
static int rv_settle(RvCampaign *c,RvEncounter *e){
    if(!e->ready||e->settled||!e->stage)return 0;
    e->settled=1;c->seq++;rv_next(&c->seed);
    return 1;
}
static int rv_generic(const uint8_t *r){
    unsigned t=rv_u16(r+2),j=r[6];
    int normal=(t>=159&&t<=182&&(j<=16||j==19||j==20||j==21||j==58))||
               (t>=199&&t<=210&&(j==1||j==8||j==12||j==14||j==22||j==62))||rv_elite(t,j);
    return normal&&j&&!rv_u16(r)&&r[5]&&r[16]==2&&(r[13]==1||r[13]==2)&&
        !r[17]&&!r[18]&&!r[19]&&!r[25]&&!r[26]&&!r[30]&&!r[31]&&!r[0x9b]&&!r[0x9a]&&!r[0xc2];
}
static int rv_ordinary(const uint8_t *r){
    /* A fixed level or level adjustment is common in story battles.
     * Only the event and AI script fields indicate scripted behavior. */
    return rv_generic(r)&&!r[4]&&!rv_u16(r+0x96);
}
static void rv_clear_loot(uint8_t *u){
    memset(u+0x76,0,16);memset(u+0xb2,0,18);
    for(unsigned j=0;j<7;j++)u[0x4c+4*j]=0;
    for(unsigned j=0;j<4;j++)u[0x68+4*j]=0;
}
/* Strip map-local flags, treasure and overrides only on the saved copy. */
static void rv_return_row(uint8_t *u,const uint8_t *row){
    memcpy(u,row,RV_ROW);
    u[4]=u[8]=u[9]=u[14]=u[15]=u[32]=0;
    u[13]=1;u[0x96]=u[0x97]=u[0xb1]=u[0x21]=u[0xc3]=0;
    rv_clear_loot(u);
}
static unsigned rv_signature(const uint8_t *data,unsigned count){
    const unsigned ix[]={2,3,6,10,11,13,16};unsigned hash=2166136261u;
    for(unsigned i=0;i<count;i++)
        for(unsigned j=0;j<7;j++)hash=(hash^data[i*RV_ROW+ix[j]])*16777619u;
    return hash;
}
static unsigned rv_space(const uint8_t *stage,unsigned cap,unsigned n){
    unsigned peak=0;
    for(unsigned i=0;i<6;i++){
        unsigned sum=(stage[16]?stage[16]:stage[0xc2+i])+(stage[18]?stage[18]:stage[0xca+i]);
        if(sum>peak)peak=sum;
    }
    peak+=stage[17]+stage[19]+stage[20]+stage[21];
    if(!peak||peak>=cap||n>=50)return 0;
    return cap-peak<50-n?cap-peak:50-n;
}
#include "rival_company.h"
static unsigned rv_golem_count(unsigned level){
    return level>=36?4:level>=24?3:level>=12?2:1;
}
/* Each family has one ticket, independent of the number of dragon
 * colors. The first draw is stable even if deployment must be deferred. */
static unsigned rv_beast_roll(const RvPerson *p){
    uint32_t seed=rv_sum(p->name,RV_NAME)^p->id*0x9e3779b9u^p->origin*0x85ebca6bu^0x826791abu;
    int dead=rv_form(p)||p->row[30]||rv_job(p)==16||rv_job(p)==17;
    switch(rv_next(&seed)%(dead?6u:5u)){
    case 0:return RV_KIN_CYCLOPS;
    case 1:return RV_KIN_GRYPHON;
    case 2:return RV_KIN_BASILISK;
    case 3:return RV_KIN_OCTOPUS;
    case 4:return RV_KIN_CLOUD_DRAGON+rv_next(&seed)%8;
    default:{
        unsigned family=rv_next(&seed)%6;
        return family<5?RV_KIN_Z_GRYPHON+family:RV_KIN_Z_CLOUD_DRAGON+rv_next(&seed)%8;
    }}
}
/* Use the same two jobs when checking availability and when deploying.
 * Neither a later level change nor a new map should recast a Templar. */
static unsigned rv_pact_seat(const RvPerson *p,unsigned first){
    static const uint8_t line[]={RV_TEMPLAR_WARRIOR,RV_TEMPLAR_RUNE_FENCER,RV_TEMPLAR_KNIGHT,
        RV_TEMPLAR_TERROR_KNIGHT,RV_TEMPLAR_BERSERKER,RV_TEMPLAR_SWORDMASTER,RV_TEMPLAR_DRAGOON,
        RV_TEMPLAR_NINJA,RV_TEMPLAR_ROGUE,RV_TEMPLAR_BEAST_TAMER};
    static const uint8_t rear[]={RV_TEMPLAR_ARCHER,RV_TEMPLAR_WIZARD,RV_TEMPLAR_CLERIC,
        RV_TEMPLAR_FUSILIER,RV_TEMPLAR_WARLOCK,RV_TEMPLAR_NECROMANCER};
    uint32_t seed=rv_sum(p->name,RV_NAME)^p->id*0x85ebca6bu^p->origin;
    unsigned a=line[rv_next(&seed)%sizeof line];
    unsigned b=rear[rv_next(&seed)%sizeof rear];
    return !first||first==b?a:b;
}
/* Pick complementary pairs from existing donors, independent of map rerolls.
 * A saved first partner or a map with only one free seat must work too. */
static unsigned rv_company_seat(const RvPerson *p,unsigned first){
    unsigned id=rv_company_trait(p),job=rv_job(p);
    uint32_t seed=rv_sum(p->name,RV_NAME)^p->id*0x85ebca6bu^p->origin;
    unsigned a,b;
    if(id==RV_PACT)return rv_pact_seat(p,first);
    if(id==RV_PACKMASTER){
        a=rv_roll(&seed,50)?RV_GRYPHON:RV_COCKATRICE;
        b=rv_roll(&seed,50)?RV_CYCLOPS:RV_OCTOPUS;
    }else if(id==RV_DRAGONMASTER){
        a=rv_dragon_pick(&seed,p->last_level);
        b=RV_CLOUD_DRAGON+((a==RV_HYDRA?rv_next(&seed):a-RV_CLOUD_DRAGON+4)%8);
    }else if(id==RV_GOLEMMASTER){
        unsigned n=rv_golem_count(p->last_level);
        a=RV_CLAY+rv_next(&seed)%n;b=RV_CLAY+(a-RV_CLAY+1)%n;
        if(a==b)return first?0:a;
    }else if(id==RV_GENERAL){
        a=RV_GUARD_WARRIOR;b=RV_GUARD_ARCHER;
    }else{
        int back=job==2||job==3||job==4||job==13||job==15||job==16||job==21||job==22;
        a=back?RV_GUARD_KNIGHT:RV_GUARD_ARCHER;
        b=job==4?RV_GUARD_BERSERKER:job==6?RV_GUARD_WIZARD:RV_GUARD_CLERIC;
    }
    if(!first)return a;
    return first==b?a:b;
}
static unsigned rv_ally(const RvPerson *p,const RvRules *r,uint32_t *seed){
    if(!p->meetings||!r->companion)return 0;
    if(rv_company_trait(p))return p->ally?p->ally:rv_company_seat(p,0);
    if(p->ally==RV_SHADE||(!p->ally&&rv_has(p,RV_SHADOW)))return RV_SHADE;
    if(p->ally){
        if(!rv_has(p,RV_SHADOW)&&!rv_roll(seed,r->bondChance))return 0;
        return rv_replacement(p,r,p->ally,p->bond,p->ally_name,0);
    }
    if(rv_has(p,RV_BEAST_KIN))return rv_beast_roll(p);
    if(rv_has(p,RV_KIN))return RV_SWORN;
    if(rv_solo||!rv_roll(seed,r->companion))return 0;
    unsigned job=rv_job(p);
    if(p->meetings>=3&&p->last_level>=25&&rv_roll(seed,r->rareCompanion)){
        if(job==16)return RV_LICH;
        if(job==4||job==6||job==5||job==58)return RV_ANGEL;
    }
    int varied=r->catalog>=2;
    if(varied&&job==14){
        if(p->last_level>=12&&rv_roll(seed,40))return rv_dragon_pick(seed,p->last_level);
        return rv_beast_pick(seed);
    }
    if(job==14)return !r->test&&p->last_level>=12&&rv_roll(seed,40)?RV_DRAGON:RV_GRYPHON;
    if(job==15){
        if(r->test&&!varied)return RV_GOLEM;
        /* One family draw. Adding a career or a second ally must never
         * give Pumpkinheads another chance at the same pairing. */
        unsigned family=rv_next(seed)%100;
        if(family<r->warlockPumpkin){
            unsigned type=rv_next(seed)%(p->last_level>=41?3u:2u);
            return !type?RV_PUMPKIN:type==1?RV_GOURD_AXE:RV_GOURD_SONG;
        }
        if(varied&&family>=90)return RV_CYCLOPS;
        return RV_CLAY+rv_next(seed)%rv_golem_count(p->last_level);
    }
    if(job==16||job==17)return varied?rv_dead_partner(seed,0):(rv_roll(seed,50)?RV_SKEL:RV_GHOST);
    if(varied&&rv_roll(seed,r->retainerChance))return rv_company_pick(job,p->last_level,seed);
    unsigned partner=RV_FAERIE+rv_next(seed)%3;
    if(partner==RV_PUMPKIN&&(varied||!r->test)){
        unsigned jobRoll=rv_next(seed)%(p->last_level>=41?3u:2u);
        if(jobRoll)return jobRoll==1?RV_GOURD_AXE:RV_GOURD_SONG;
    }
    return partner;
}
/* A stable draw per soldier. A long-running single companion relationship
 * must not turn into a pair merely from rerolling every visit. */
static RvSecond rv_other_partner(const RvCampaign *c,const RvRules *r,const RvMember *m,unsigned first){
    if(!r->secondCompanion||!first||!m->who.meetings)return (RvSecond){0};
    RvSecond old=c->seconds[m->seat];
    if(old.kind){
        unsigned was=old.kind;
        old.kind=(uint8_t)rv_replacement(&m->who,r,was,old.state,old.name,1);
        if(!old.kind||old.kind==first)return (RvSecond){0};
        if(!rv_same_partner(was,old.state,old.name)&&rv_living(old.kind)!=was)old.name=0;
        old.state=0;
        return old;
    }
    const RvPerson *p=&m->who;
    if(rv_company_trait(p))return (RvSecond){.kind=(uint8_t)rv_company_seat(p,first)};
    /* A veteran keeps the original companion. Reserve the free second
     * place for the oath instead of rolling a competing random ally. */
    if(first!=RV_SHADE&&rv_has(p,RV_SHADOW))return (RvSecond){.kind=RV_SHADE};
    if(!rv_beast_kin(first)&&rv_has(p,RV_BEAST_KIN))return (RvSecond){.kind=(uint8_t)rv_beast_roll(p)};
    if(first!=RV_SWORN&&rv_has(p,RV_KIN))return (RvSecond){.kind=RV_SWORN};
    uint32_t roll=rv_sum(p->name,RV_NAME)^(p->id*0x9e3779b9u)^(p->origin*0x85ebca6bu);
    if(rv_solo||!rv_roll(&roll,r->secondCompanion))return (RvSecond){0};
    if(rv_linked(first)){
        /* A rare second ally still uses this class's ordinary pool. */
        RvPerson unpaired=*p;
        unpaired.ally=0;
        memset(unpaired.earned,0,sizeof unpaired.earned);
        RvRules pairing=*r;pairing.companion=100;
        return (RvSecond){.kind=(uint8_t)rv_ally(&unpaired,&pairing,&roll)};
    }
    unsigned kind;
    if(rv_job(p)==15||(rv_first_job(p)==15&&rv_partner_kind(first)==RV_GOLEM)){
        unsigned n=rv_golem_count(p->last_level);
        if(first>=RV_CLAY&&first<RV_CLAY+n){
            if(n==1)return (RvSecond){.kind=r->catalog>=2?RV_CYCLOPS:RV_FAERIE};
            kind=RV_CLAY+rv_next(&roll)%(n-1);
            if(kind>=first)kind++;
        }else kind=RV_CLAY+rv_next(&roll)%n;
        return (RvSecond){.kind=(uint8_t)kind};
    }
    if(r->catalog>=2){
        unsigned family=rv_undead_family(first);
        if(family&&(rv_job(p)==16||rv_job(p)==17||family!=3))return (RvSecond){.kind=(uint8_t)rv_dead_partner(&roll,family)};
        if(rv_partner_kind(first)==RV_GRYPHON&&p->last_level>=12)
            return (RvSecond){.kind=(uint8_t)rv_dragon_pick(&roll,p->last_level)};
        if(rv_partner_kind(first)==RV_DRAGON)
            return (RvSecond){.kind=(uint8_t)rv_beast_pick(&roll)};
        if(first>=RV_GUARD_WARRIOR&&first<=RV_JUGGERNAUT){
            unsigned next=rv_comrade(rv_job(p),&roll);
            if(next==first)next=first==RV_GUARD_CLERIC?RV_GUARD_KNIGHT:RV_GUARD_CLERIC;
            return (RvSecond){.kind=(uint8_t)next};
        }
    }
    switch(rv_partner_kind(first)){
    case RV_GRYPHON:kind=p->last_level>=12?RV_DRAGON:RV_FAERIE;break;
    case RV_DRAGON:kind=RV_GRYPHON;break;
    case RV_GOLEM:kind=p->last_level>=41?RV_GOURD_SONG:RV_PUMPKIN;break;
    case RV_PUMPKIN:kind=rv_job(p)==15?RV_CLAY:RV_FAERIE;break;
    case RV_LICH:case RV_SKEL:kind=RV_GHOST;break;
    case RV_GHOST:kind=RV_SKEL;break;
    case RV_FAERIE:kind=RV_GREMLIN;break;
    case RV_ANGEL:kind=RV_PUMPKIN;break;
    default:kind=RV_FAERIE;break;
    }
    return (RvSecond){.kind=(uint8_t)kind};
}
static int rv_random(unsigned stage){
    return (stage>=211&&stage<=228)||stage==250||stage==486||stage==488||stage==489;
}
/* Both Phorampa entrances, across all routes in battle_links.json.
 * The epilogue loads the chapter 4 stages. The stage number is not the map ID. */
static int rv_phorampa_trial(unsigned stage){
    switch(stage){
    case 293:case 294:case 502:case 503:case 509:case 510:case 520:case 521:return 1;
    default:return 0;
    }
}
/* PSP Tynemouth is a destination for the saved pair. It has no Beast
 * Tamer donor. Never synthesize a replacement there or evict another cast. */
static int rv_return_trial(const RvCampaign *c,const RvRules *r,unsigned stage){
    if(!r->test||stage!=220)return 0;
    unsigned seen=0;
    for(unsigned i=0;i<r->cast;i++){
        const RvPerson *p=&c->cast[i];
        if(!p->id||!p->meetings||!rv_phorampa_trial(p->origin))continue;
        if(rv_original_job(p)==14)seen|=1;
        if(rv_original_job(p)==3)seen|=2;
    }
    return seen==3;
}
static void rv_plan(RvCampaign *c,RvEncounter *e,const RvRules *r,unsigned stage,
    const uint8_t *s,unsigned cap,const uint8_t *rows,unsigned n,const uint8_t *tiles,unsigned nt,
    uint32_t entry_roll){
    memset(e,0,sizeof *e);
    if(!rows||!n||n>=50||stage<4||stage>=540||!nt)return;
    unsigned room=rv_space(s,cap,n);
    if(!room)return;
    e->ready=1;e->stage=stage;e->signature=rv_signature(rows,n);
    uint32_t seed=c->seed^(stage*0xb5297a4d)^e->signature^entry_roll;
    if(!r->test&&((c->last&&c->seq-c->last<r->gap)||
        !rv_roll(&seed,rv_random(stage)?r->random:s[45]==255?r->scaled:r->story)))return;
    unsigned nd=0,old[RV_CAST],no=0,free_slot=RV_CAST,known=0;
    for(unsigned k=0;k<n;k++)nd+=rv_ordinary(rows+k*RV_ROW);
    for(unsigned i=0;i<r->cast;i++){
        const RvPerson *p=&c->cast[i];
        known+=p->id!=0;
        if(!p->id){if(free_slot==RV_CAST)free_slot=i;}
        else if(r->test||c->seq-p->last>=r->rest)old[no++]=i;
    }
    /* Whoever is known already stays and keeps coming, also above the limit. Only nobody new is watched for until there is room. */
    if(rv_most&&known>=rv_most)free_slot=RV_CAST;
    /* Even the in-game test needs an actual casualty to start a rivalry.
     * Only the offline regression runner can construct the original pair. */
#ifdef RV_OFFLINE_FIXTURES
    unsigned donors[50];
    if(r->test){
        nd=0;
        for(unsigned k=0;k<n;k++)if(rv_generic(rows+k*RV_ROW))donors[nd++]=k;
    }else
#endif
    if(nd&&free_slot<RV_CAST&&(!no||!r->test)){
        /* Finding a new survivor never consumes a returning rival's tile.
         * Only original roster indices qualify, even with a companion. */
        e->discovery=(RvDiscovery){.tag=RV_DISCOVERY,.rows=(uint8_t)n,.seed=seed^0x31b458efu};
        if(!no||!rv_roll(&seed,r->returnChance))return;
    }else if(rv_most&&no&&!rv_roll(&seed,r->returnChance))return;
    if(!no&&!r->test)return;
    int returning=rv_return_trial(c,r,stage);
    int trial=(r->test&&rv_phorampa_trial(stage))||returning;
    int pair=trial&&r->cast>=2&&r->extras>=2&&room>=2&&nt>=2;
    unsigned seats[2]={RV_CAST,RV_CAST};
#ifdef RV_OFFLINE_FIXTURES
    unsigned duo[2]={50,50};
#endif
    for(unsigned k=0;pair&&k<2;k++){
        unsigned job=k?3:14;
        for(unsigned j=0;j<r->cast;j++)
            if(c->cast[j].id&&rv_original_job(c->cast+j)==job&&(!returning||rv_phorampa_trial(c->cast[j].origin))){seats[k]=j;break;}
        if(seats[k]!=RV_CAST)continue;
#ifdef RV_OFFLINE_FIXTURES
        for(unsigned j=0;j<r->cast;j++)
            if(!c->cast[j].id&&(!k||j!=seats[0])){seats[k]=j;break;}
        for(unsigned j=0;j<nd;j++)
            if(rows[donors[j]*RV_ROW+6]==job){duo[k]=donors[j];break;}
        if(seats[k]==RV_CAST||duo[k]==50)pair=0;
#else
        pair=0;
#endif
    }
    unsigned want=pair?2:1;
    if(!pair&&no>1&&(trial||rv_roll(&seed,r->doubleChance))){
        want=2;if(no>2&&rv_roll(&seed,r->thirdChance))want++;
    }
    while(e->count<want&&e->count<room&&e->count<r->extras&&e->count<nt){
        unsigned i=e->count;
        RvMember *m=&e->members[i];
        if(pair&&c->cast[seats[i]].id){
            m->seat=(uint8_t)seats[i];m->who=c->cast[m->seat];
        }else if(!pair&&no){
            unsigned k=trial?0:rv_next(&seed)%no;
            for(unsigned j=0;j<no;j++)
                if(c->seq-c->cast[old[j]].last>=5&&c->cast[old[j]].last<c->cast[old[k]].last)k=j;
            m->seat=(uint8_t)old[k];m->who=c->cast[m->seat];
            old[k]=old[--no];
#ifdef RV_OFFLINE_FIXTURES
        }else if(r->test&&(pair||(!i&&nd&&free_slot<RV_CAST))){
            m->seat=(uint8_t)(pair?seats[i]:free_slot);
            RvPerson *p=&m->who;
            p->id=c->serial+1+i;p->origin=(uint16_t)stage;
            p->personality=(uint8_t)(rv_next(&seed)%4);
            unsigned chosen=pair?duo[i]:donors[rv_next(&seed)%nd];
            rv_return_row(p->row,rows+chosen*RV_ROW);
#endif
        }else break;
        m->slot=255;m->index=(uint8_t)(n+i);
        m->who.row[10]=tiles[i*2];m->who.row[11]=tiles[i*2+1];
        m->who.row[0x9a]=m->who.meetings!=0;
        e->count++;
    }
    /* extras controls rival count only. Use every available verified place
     * up to the live capacity. Rotate priority on crowded battlefields. */
    unsigned free=(room<nt?room:nt)-e->count;
    unsigned start=e->count?e->members[0].who.meetings%e->count:0;
    if(pair)start=e->members[0].who.meetings==2?1:e->members[0].who.meetings<=5?0:start;
    for(unsigned pass=0;pass<2&&free;pass++){
        for(unsigned k=0;k<e->count&&free;k++){
            unsigned j=(start+k)%e->count;
            RvPack *pack=e->packs+j;
            if(!pass){
                pack->ally=(uint8_t)rv_ally(&e->members[j].who,r,&seed);
                if(pack->ally)free--;
            }else if(pack->ally){
                pack->second=rv_other_partner(c,r,e->members+j,pack->ally);
                if(pack->second.kind){
                    pack->priorSecond=c->seconds[e->members[j].seat].state;
                    free--;
                }
            }
        }
    }
}
#endif
