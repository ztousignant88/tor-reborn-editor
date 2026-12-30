/* On older saves the campaign row records a faction, not a rendered
 * colour. The second palette in each Union row is for hostile units.
 * Row byte 12 is facing and must never pick a portrait. */
static unsigned rh_legacy_colour(const RvPerson *p){
    unsigned faction=p->row[0x17];
    if(rv_elite(rv_u16(p->row+2),p->row[6])){
        uint8_t own;
        if(rv_shadow_art(p,&own))return own;                 /* the colours of an upgraded class are its own */
    }
    const uint8_t *table=rv_ptr(mm_base+0xd68370);
    if(!table||!mm_readable(table,16)||memcmp(table,"xlce",4)||rv_u32(table+8)!=16||
       rv_u32(table+12)!=4||faction>=rv_u32(table+4)||!mm_readable(table+16+4*faction,4))return 0;
    return table[16+4*faction+3];
}
static void rh_legacy(void){
    for(unsigned k=0;k<RV_CAST;k++){
        const RvPerson *p=rv_cast.cast+k;
        if(!p->id||p->meetings<2)continue;
        RhEntry *r=rh_entry(p,rv_persona(p));
        if(!r||r->length)continue;
        /* Earlier saves cannot tell us when a form first appeared. Use
         * the original trade, never the unseen outcome of the last fight. */
        unsigned tid=rv_u16(p->row+2);
        if(rv_form(p))tid=159+(tid-183)%8;
        if(rv_legend_body(p)==RV_HOLLOW)tid=159+(tid-207)%4;
        r->look=(RhLook){tid,r->job,rh_legacy_colour(p)};
        r->last=p->last;
    }
}
/* A silent fall is absent until recognition. For a witnessed opening,
 * disclose the soldier as seen, never the private reward earned after it. */
static void rh_first(const RvPerson *p,int stone){
    if(!rh_enabled)return;
    RvPerson known=*p;
    memset(known.earned,0,sizeof known.earned);
    known.wound=0;known.last_fate=0;
    RhEntry *r=rh_entry(&known,rv_persona(&known));
    if(!r)return;
    RhLook look={rv_u16(p->row+2),p->row[6],rh_legacy_colour(p)};
    RhVisit visit={p->origin,1,stone?RH_STONE:RH_DOWN,0,0,0};
    r->level=p->last_level;
    rh_commit(r,&known,rv_cast.seq,visit,look,0,(RhPet[2]){0},NULL,NULL);
}
static void rh_observe(const uint8_t *pool,unsigned i,unsigned fate,unsigned level){
    if(!rh_enabled)return;
    const RvEncounter *e=&rv_pending;
    const RvMember *m=e->members+i;
    const RvPerson *p=&m->who;
    const RvPursuit *goal=e->plans+i;
    int sight=fate==RH_SIGHT;
    if(!p->meetings||!p->id)return;
    RhEntry *r=rh_entry(p,rv_persona(p));
    if(!r||r->last>rv_cast.seq||(!sight&&r->last==rv_cast.seq))return;
    /* Sightings have their own numbering. Retreats never advance the
     * rival's combat progression, transformation rolls or encounter odds. */
    unsigned number=r->meetings>p->meetings?r->meetings:p->meetings;
    if(number<65535)number++;
    RhPet pets[2]={0};
    for(unsigned j=0;j<2;j++){
        unsigned k=i+j*RV_PARTY;
        if(!rv_pet_joined(e,k))continue;
        RhPet *b=pets+j;
        b->kind=rv_pet_kind(e,k);
        b->at=rh_here(e->stage);b->number=number;
        b->state=sight?RV_TOGETHER:rv_partner_result(e,pool,k);
        const uint8_t *row=rv_companions[k];
        b->look=(RhLook){rv_u16(row+2),row[6],rh_pending.colours[RV_PARTY+k]};
        const RhBlow *hit=rh_pending.blows+RV_PARTY+k;
        if(b->state==RV_SLAIN&&hit->key)rh_copy(b->slayer,sizeof b->slayer,hit->name);
        if(b->kind!=RV_SHADE)rh_copy(b->name,sizeof b->name,rh_pending.companions[k]);
    }
    RhLook look={rv_u16(p->row+2),p->row[6],rh_pending.colours[i]};
    RhVisit visit={rh_here(e->stage),number,fate,
                   !!(m->turn_flags&RV_WAVE),!sight&&goal->fulfilled,rv_form(p)};
    const RhBlow *hit=rh_pending.blows+i,*mark=rh_pending.marks+i;
    const char *slayer=(fate==RH_DOWN||fate==RH_STILL)&&hit->key&&hit->key==goal->bane?hit->name:NULL;
    const char *victim=!sight&&goal->fulfilled&&mark->key&&mark->key==goal->goal.mark?mark->name:NULL;
    r->level=level;
    rh_commit(r,p,rv_cast.seq,visit,look,goal->goal.mode,pets,slayer,victim);
    /* A retreat still records a witnessed removal. A later sighting
     * supersedes the death even if no victory has advanced the clock. */
    if(sight&&r->length&&goal->event>=RV_FADED&&goal->outcome){
        unsigned cause=(e->finishes>>(2*i))&3u;
        r->visits[r->length-1].fate=goal->outcome==RV_STONE_FADE?RH_STONE:
                                   cause==RV_TICK?RH_POISON:RH_DOWN;
    }
    const RhDeed *d=rh_pending.deeds+i;
    if(d->trait&&d->stage==rh_here(e->stage)&&rv_has(p,d->trait)&&rh_deed_ok(d))
        rh_deeds[r-rh_entries]=*d;
}
/* Retreat can bypass spoils entirely. File the observed party when we
 * reach a campaign boundary. The field may already have been freed, so
 * only use owned copies here, never the native actors or their results. */
static void rh_file_sightings(void){
    const RvEncounter *e=&rv_pending;
    if(!rh_enabled||rv_resume_pending||!e->ready||e->settled||!e->arrived)return;
    for(unsigned i=0;i<e->count;i++){
        unsigned level=rh_pending.revealed[i];
        if(!level)continue;
        rh_pending.revealed[i]=0;
        const RvMember *m=e->members+i;
        if(m->seat>=RV_CAST||rv_cast.cast[m->seat].id!=m->who.id||!m->who.meetings)continue;
        rh_observe(NULL,i,RH_SIGHT,level);
        char msg[144];
        snprintf(msg,sizeof msg,"Warren Report: sighting, stage %u, rival %u, traits %u, companions %u/%u.\r\n",
                 e->stage,m->who.id,rv_count(&m->who),rv_pet_joined(e,i)?rv_pet_kind(e,i):0,
                 rv_pet_joined(e,i+RV_PARTY)?rv_pet_kind(e,i+RV_PARTY):0);
        mm_log(msg);
    }
}
