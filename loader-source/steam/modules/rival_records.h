/* The book is separate from the private cast. RWH1 precedes RVL1 so old
 * readers still see the same final section. No pointers or random draws. */
#ifndef TOR_RIVAL_RECORDS_H
#define TOR_RIVAL_RECORDS_H
enum { RH_CAP=160, RH_LOG=10, RH_TAG=0x31485752, RH_END=0x4b4f4f42,
       RH_OUT=1,RH_FOOT,RH_STONE,RH_DOWN,RH_STILL,RH_BANISH,RH_POISON,RH_SIGHT,RH_PLUME,RH_SMOKE };
typedef struct { char name[32]; uint32_t key; } RhBlow;
/* One witnessed deed per rival, and a provisional copy per field slot.
 * No unit pointers, guesses about future returns or private campaign rolls. */
typedef struct {
    uint16_t stage,healed;
    uint8_t trait,kind[2],reserved;
    char name[32];
} RhDeed;
static RhDeed rh_deeds[RH_CAP];
typedef struct {
    RhBlow blows[RV_PLACES], marks[RV_PARTY];
    char companions[RV_PETS][32];
    /* Use the three formerly spare bytes to remember only actual arrivals.
     * A zero level means this party is still in reserve. */
    uint8_t colours[RV_PLACES],revealed[RV_PARTY];
    RhDeed deeds[RV_PARTY];
} RhPending;
typedef struct {
    uint16_t tid;
    uint8_t job,colour;
} RhLook;
typedef struct {
    RhLook look;
    uint8_t kind,state;
    uint16_t at,number;
    char name[32],slayer[32];
} RhPet;
typedef struct {
    uint16_t stage,number;
    uint8_t fate,wave,mark,form;
} RhVisit;
typedef struct {
    uint32_t id,last;
    uint16_t origin,meetings;
    uint8_t job,voice,seen,length;
    char name[RV_NAME];
    RhLook look;
    uint8_t traits[RV_SLOTS],level,mode,previous,wound;
    RhPet pets[2];
    RhVisit visits[RH_LOG];
    char slayer[32],victim[32];
    uint16_t victim_at,slain_at;
    RhPet lost;
    uint16_t lost_at;
    uint8_t return_kind,reserved;
} RhEntry;
typedef struct { uint32_t version,n,seq,waiting; } RhHeader;
_Static_assert(sizeof(RhEntry)==460&&offsetof(RhPending,deeds)==636&&sizeof(RhDeed)==40,"RWH1 journal and suspend layout changed");
static RhEntry rh_entries[RH_CAP];
static unsigned rh_count;
static RhPending rh_pending;
static int rh_enabled;
/* What a Rush run does differently: where a battle really is, and which commands the Warren Report has (rush_rival.h). NULL in the story. */
typedef struct {
    void (*enter)(int battle);
    unsigned (*here)(void);
    const char *(*place)(unsigned n);
} RhSites;
static const RhSites *rh_sites;
static unsigned rh_here(unsigned stage){return rh_sites?rh_sites->here():stage;}
static void rh_reset(void){
    rh_count=0;
    memset(rh_deeds,0,sizeof rh_deeds);
    memset(rh_entries,0,sizeof rh_entries);
    memset(&rh_pending,0,sizeof rh_pending);
}
static void rh_reveal(unsigned i,unsigned level){
    if(rh_enabled&&i<RV_PARTY)rh_pending.revealed[i]=level>0&&level<=255?(uint8_t)level:1;
}
static void rh_copy(char *dst,size_t cap,const char *src){
    *dst=0;
    if(!src||!*src)return;
    size_t n=0;
    while(n<cap&&src[n]){
        unsigned c=(unsigned char)src[n++];
        if(c<32||c==0x7f||c==0xef)return;
    }
    if(n<cap)memcpy(dst,src,n+1);
}
static int rh_safe(const char *s,size_t cap){
    for(size_t i=0;i<cap;i++){
        unsigned c=(unsigned char)s[i];
        if(!c)return 1;
        if(c<32||c==0xef||c==127)return 0;
    }
    return 0;
}
static const char *rh_summon_name(unsigned kind){
    switch(kind){
    case RV_SKEL:return "a skeleton";
    case RV_GHOST:return "a ghost";
    case RV_Z_GUARD_WARRIOR:return "a zombie";
    case RV_GREMLIN:return "a gremlin";
    case RV_JUGGERNAUT:return "an orc";
    case RV_CYCLOPS:return "a cyclops";
    case RV_SPRIGGAN:return "a spriggan";
    case RV_COCKATRICE:return "a cockatrice";
    case RV_BASILISK:return "a basilisk";
    case RV_RUKH:return "a rukh";
    default:return NULL;
    }
}
static int rh_deed_ok(const RhDeed *d){
    if(!d->trait)return 1;
    if(d->stage<4||d->stage>=540||!rh_safe(d->name,sizeof d->name))return 0;
    if(d->trait==RV_DARK_CALL)return rh_summon_name(d->kind[0])&&
        (!d->kind[1]||rh_summon_name(d->kind[1]));
    return (d->trait==RV_MIRROR||d->trait==RV_REAPER)&&d->name[0];
}
static void rh_named_deed(unsigned i,unsigned stage,unsigned trait,const char *name,unsigned healed){
    if(!rh_enabled||i>=RV_PARTY)return;
    RhDeed d={.stage=rh_here(stage),.trait=trait,.healed=healed};
    rh_copy(d.name,sizeof d.name,name);
    if(rh_deed_ok(&d))rh_pending.deeds[i]=d;
}
static void rh_called(unsigned i,unsigned stage,unsigned kind){
    if(!rh_enabled||i>=RV_PARTY||!rh_summon_name(kind))return;
    RhDeed *d=rh_pending.deeds+i;
    stage=rh_here(stage);
    if(d->stage!=stage||d->trait!=RV_DARK_CALL)
        *d=(RhDeed){.stage=stage,.trait=RV_DARK_CALL,.kind={kind}};
    else if(d->kind[0]!=kind&&!d->kind[1])d->kind[1]=kind;
}
static int rh_pet_ok(const RhPet *p){
    return p->kind<=RV_LAST_ALLY&&p->state<=RV_MISSING&&rh_safe(p->name,32)&&rh_safe(p->slayer,32);
}
static int rh_valid(const RhEntry *r,const RvCampaign *cast){
    if(!r->id||r->id>cast->serial||r->last>cast->seq||!r->name[0]||!rh_safe(r->name,RV_NAME)||
       r->length>RH_LOG||r->voice>=48||!r->meetings||r->origin>=540||r->look.job>=164||
       !rh_safe(r->slayer,32)||!rh_safe(r->victim,32)||!rh_pet_ok(&r->lost)||
       !rh_pet_ok(r->pets)||!rh_pet_ok(r->pets+1)||r->seen>2||r->return_kind>RV_BEREAVED)return 0;
    if(r->meetings==1&&(r->length!=1||r->visits[0].number!=1||r->visits[0].stage!=r->origin||
       (r->visits[0].fate!=RH_STONE&&r->visits[0].fate!=RH_DOWN)))return 0;
    for(unsigned i=0;i<r->length;i++){
        const RhVisit *v=r->visits+i;
        if(v->stage>=540||!v->fate||v->fate>RH_SMOKE||v->number>r->meetings)return 0;
    }
    for(unsigned i=0;i<RV_SLOTS;i++)if(r->traits[i]>RV_MAX_TRAIT)return 0;
    return 1;
}
/* Keep the original RWH1 and RVL1 blocks byte-compatible. A separate,
 * optional RWF1 section follows the book only when it has a witness.
 * Bind it to this exact book, including its pending battle. */
enum { RH_FACTS=0x31465752, RH_SEAL=0x53454544 };
static void rh_read_deeds(const uint8_t *p,size_t len,unsigned hash,int waiting,int resume){
    size_t entries=rh_count*sizeof(RhDeed),extra=waiting?sizeof rh_pending.deeds:0;
    size_t bytes=entries+extra;
    if(len<bytes+28||rv_u32(p)!=RH_FACTS||rv_u32(p+4)!=bytes+12||
       rv_u32(p+8)!=RH_SEAL||rv_u32(p+16)!=hash||rv_u32(p+24+bytes)!=RH_SEAL||
       rv_u32(p+20+bytes)!=rv_sum(p+16,bytes+4))return;
    for(size_t j=0;j<bytes;j+=sizeof(RhDeed)){
        RhDeed d;memcpy(&d,p+20+j,sizeof d);
        if(!rh_deed_ok(&d))return;
    }
    memcpy(rh_deeds,p+20,entries);
    if(resume&&extra)memcpy(rh_pending.deeds,p+20+entries,extra);
}
static size_t rh_append(uint8_t *buf,size_t end,size_t cap,int waiting,const RvCampaign *cast){
    if((!rh_count&&!waiting)||rh_count>RH_CAP||end<80||end>cap)return end;
    RhHeader h={1,rh_count,cast->seq,!!waiting};
    size_t extra=waiting?offsetof(RhPending,deeds):0;
    size_t payload=sizeof h+rh_count*sizeof(RhEntry)+extra;
    size_t space=payload+24;
    if(space>cap-end){mm_log("Rivals: no room for the report. Cast preserved.\r\n");return end;}
    /* Called after rv_append has succeeded. Insert before its exact header. */
    size_t at=64;
    while(at<end-16&&rv_u32(buf+at)!=RV_TAG){
        uint32_t n=rv_u32(buf+at+4);
        if(n<4||n>end-at-16||rv_u32(buf+at)==RH_TAG)return end;
        at=(at+16+n+3)&~(size_t)3;
    }
    if(at>=end-16||rv_u32(buf+at)!=RV_TAG||rv_u32(buf+at+4)!=end-at-32)return end;
    int witnessed=0;
    for(unsigned j=0;j<rh_count;j++)witnessed|=rh_deeds[j].trait;
    if(waiting)for(unsigned j=0;j<RV_PARTY;j++)witnessed|=rh_pending.deeds[j].trait;
    size_t entries=rh_count*sizeof(RhDeed),bytes=entries+(waiting?sizeof rh_pending.deeds:0);
    size_t facts=witnessed&&bytes+28<=cap-end-space?bytes+28:0;
    memmove(buf+at+space+facts,buf+at,end-at);
    uint32_t head[4]={RH_TAG,(uint32_t)payload+8,RH_END,0};
    memcpy(buf+at,head,16);
    uint8_t *raw=buf+at+16;
    memcpy(raw,&h,sizeof h);
    memcpy(raw+sizeof h,rh_entries,rh_count*sizeof(RhEntry));
    if(waiting)memcpy(raw+payload-extra,&rh_pending,extra);
    uint32_t tail[]={rv_sum(raw,payload),RH_END};
    memcpy(raw+payload,tail,8);
    if(facts){
        uint8_t *p=buf+at+space;
        uint32_t record[]={RH_FACTS,(uint32_t)bytes+12,RH_SEAL,0,tail[0]};
        memcpy(p,record,sizeof record);
        memcpy(p+20,rh_deeds,entries);
        if(waiting)memcpy(p+20+entries,rh_pending.deeds,sizeof rh_pending.deeds);
        uint32_t seal[]={rv_sum(p+16,bytes+4),RH_SEAL};
        memcpy(p+20+bytes,seal,sizeof seal);
    }
    return end+space+facts;
}
/* The outer section framing was verified by rv_decode. Reject malformed
 * records as a set without invalidating the original campaign. */
static int rh_restore(const uint8_t *buf,size_t end,const RvCampaign *cast,int resume){
    rh_reset();
    for(size_t at=64;at+16<=end;){
        unsigned tag=rv_u32(buf+at),size=rv_u32(buf+at+4);
        if(tag==RV_TAG||tag==65535)return 0;
        if(size<4||size>end-at-16)return -1;
        if(tag!=RH_TAG){at=(at+16+size+3)&~(size_t)3;continue;}
        const uint8_t *raw=buf+at+16;
        RhHeader h;
        if(size<sizeof h+8||rv_u32(raw-8)!=RH_END||rv_u32(raw+size-4)!=RH_END)return -1;
        memcpy(&h,raw,sizeof h);
        if(h.version!=1||h.n>RH_CAP||h.seq!=cast->seq||h.waiting>1||
           size!=sizeof h+h.n*sizeof(RhEntry)+h.waiting*offsetof(RhPending,deeds)+8||
           rv_sum(raw,size-8)!=rv_u32(raw+size-8))return -1;
        memcpy(rh_entries,raw+sizeof h,h.n*sizeof(RhEntry));
        for(unsigned i=0;i<h.n;i++){
            if(!rh_valid(rh_entries+i,cast))return -1;
            for(unsigned j=0;j<i;j++)if(rh_entries[i].id==rh_entries[j].id)return -1;
        }
        if(resume&&h.waiting){
            RhPending p={0};
            memcpy(&p,raw+sizeof h+h.n*sizeof(RhEntry),offsetof(RhPending,deeds));
            for(unsigned k=0;k<RV_PLACES;k++)if(!rh_safe(p.blows[k].name,32))return -1;
            for(unsigned k=0;k<RV_PARTY;k++)if(!rh_safe(p.marks[k].name,32))return -1;
            for(unsigned k=0;k<RV_PETS;k++)if(!rh_safe(p.companions[k],32))return -1;
            rh_pending=p;
        }
        rh_count=h.n;
        rh_read_deeds(raw+size,end-at-16-size,rv_u32(raw+size-8),h.waiting,resume);
        return 1;
    }
    return 0;
}
/* A run has no last battle. When the book is full, the one nobody has seen
 * for the longest time makes room. */
static void rh_forget(void){
    unsigned old=0;
    for(unsigned i=1;i<rh_count;i++)if(rh_entries[i].last<rh_entries[old].last)old=i;
    if(!rh_count)return;
    rh_count--;
    memmove(rh_entries+old,rh_entries+old+1,(rh_count-old)*sizeof *rh_entries);
    memmove(rh_deeds+old,rh_deeds+old+1,(rh_count-old)*sizeof *rh_deeds);
    memset(rh_entries+rh_count,0,sizeof *rh_entries);
    memset(rh_deeds+rh_count,0,sizeof *rh_deeds);
}
static RhEntry *rh_entry(const RvPerson *p,unsigned voice){
    for(unsigned i=0;i<rh_count;i++)if(rh_entries[i].id==p->id)return rh_entries+i;
    if(!p->id||!p->meetings||!p->name[0]||!rh_safe(p->name,RV_NAME))return NULL;
    if(rh_count>=RH_CAP&&rh_sites)rh_forget();
    if(rh_count>=RH_CAP){mm_log("Rivals: the report has reached its limit.\r\n");return NULL;}
    RhEntry *r=rh_entries+rh_count++;
    *r=(RhEntry){.id=p->id,.origin=p->origin,.job=rv_original_job(p),.voice=voice,.meetings=p->meetings};
    rh_copy(r->name,sizeof r->name,p->name);
    return r;
}
static void rh_commit(RhEntry *r,const RvPerson *p,uint32_t seq,RhVisit visit,
                      RhLook look,unsigned mode,const RhPet pets[2],const char *slayer,const char *victim){
    if(!r||r->last>seq||(r->last==seq&&visit.fate!=RH_SIGHT))return;
    r->last=seq;
    if(r->seen)r->seen=2;
    if(r->length==RH_LOG){
        /* Retain recognition and the nine most recent appearances. */
        memmove(r->visits+1,r->visits+2,(RH_LOG-2)*sizeof(RhVisit));
        r->length--;
    }
    r->previous=r->length?r->visits[r->length-1].fate:0;
    r->meetings=visit.number;
    r->visits[r->length++]=visit;
    r->look=look;r->mode=mode;r->wound=p->wound;
    memcpy(r->traits,p->earned,sizeof r->traits);
    if(p->last_fate>=RV_RISEN&&p->last_fate<=RV_BEREAVED&&p->last_fate!=RV_STILLED)
        r->return_kind=p->last_fate;
    for(unsigned j=0;j<2;j++){
        if(pets[j].state==RV_SLAIN||pets[j].state==RV_RECRUITED){
            r->lost=pets[j];r->lost_at=visit.stage;
        }
    }
    /* A slain kin is never replaced. Keep their likeness across meetings. */
    RhPet next[2]={pets[0],pets[1]};
    for(unsigned j=0;j<2;j++){
        RhPet old=r->pets[j];
        if(old.state!=RV_SLAIN||!rv_mortal_kin(old.kind)||old.kind==next[0].kind||old.kind==next[1].kind)continue;
        if(!next[0].kind)next[0]=old;
        else if(!next[1].kind)next[1]=old;
    }
    memcpy(r->pets,next,sizeof next);
    r->slayer[0]=0;r->slain_at=0;
    if(slayer&&*slayer){rh_copy(r->slayer,sizeof r->slayer,slayer);r->slain_at=visit.stage;}
    if(victim&&*victim){rh_copy(r->victim,sizeof r->victim,victim);r->victim_at=visit.stage;}
}
#endif
