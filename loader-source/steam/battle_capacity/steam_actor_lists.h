#ifndef STEAM_ACTOR_LISTS_H
#define STEAM_ACTOR_LISTS_H
/* Steam 1.0.8. Use the game's predicates, ranking functions and actor pool.
 * No change to the widths of action jobs, role records or roster records. */
static uint8_t *bc_image;
#define BC_FN(rva,type) ((type)(void *)(bc_image+(rva)))
typedef uint8_t (*BcTest)(const uint8_t *);
static uint8_t *bc_ptr(const void *p,unsigned offset) {
    uint8_t *v;memcpy(&v,(const uint8_t *)p+offset,sizeof v);return v;
}
static unsigned bc_dword(const void *p,unsigned offset) {
    unsigned v;memcpy(&v,(const uint8_t *)p+offset,sizeof v);return v;
}
static uint8_t *bc_context(void){
    return BC_FN(0x2ed1f0,uint8_t *(*)(uint8_t *))(bc_image+0xd6ab80);
}
static unsigned bc_active(const uint8_t *u){return BC_FN(0x342860,BcTest)(u);}
/* Stage reinforcements count waiting actors against their side's cap.
 * Match 376010's checks, including hidden actors in the additional slots. */
static unsigned bc_waiting_units(const uint8_t *pool,unsigned side){
    unsigned n=0;
    for(unsigned i=0;i<PILOT_COUNT;i++){
        const uint8_t *u=pool+i*UNIT_SIZE;
        n+=u[0x10]==1 && u[0x142]==1 && u[0x188]==side;
    }
    return n;
}
static unsigned bc_standing(const uint8_t *u){return BC_FN(0x3428d0,BcTest)(u);}

/* The sorter's temporary is widened in the patch table. The evaluation
 * object still has 30 score cells at +0xc, then its count at +0x84. */
static int bc_sorted_players(uint8_t *pool,uint8_t *out){
    uint8_t order[PILOT_COUNT];
    int n=BC_FN(0x3763d0,int (*)(uint8_t *,uint8_t *))(pool,order);
    if(n<0 || n>PILOT_COUNT)return 0;
    if(n>STOCK_COUNT)n=STOCK_COUNT;
    memcpy(out,order,n);return n;
}
/* Job +0xa0 is a packed byte list, +0xc0 is the count. Preserve its limit,
 * scanning all actors rather than just the first thirty pool positions. */
static int bc_ordered_units(uint8_t *pool,uint8_t *out,uint8_t first){
    unsigned n=0;
    if(first<PILOT_COUNT && bc_standing(pool+first*UNIT_SIZE))out[n++]=first;
    for(unsigned i=0;i<PILOT_COUNT && n<STOCK_COUNT;i++)
        if(i!=first && bc_standing(pool+i*UNIT_SIZE))out[n++]=pool[i*UNIT_SIZE+0x2fc];
    return (int)n;
}
static int bc_party_indices(uint8_t *pool,int16_t *out,int skip){
    int n=0;
    for(int i=0;i<PILOT_COUNT && n<STOCK_COUNT;i++){
        uint8_t *u=pool+i*UNIT_SIZE;
        if(u[0x10] && BC_FN(0x330d20,BcTest)(u+0x138) && i!=skip && u[0x189]<128)
            out[n++]=(int16_t)u[0x189];
    }
    return n;
}
/* Replacement for the private four dword working masks at 2F66B0. */
static void bc_filter_units(uint8_t *ai,const uint8_t *rule){
    uint64_t excluded[2]={0},optional[2]={0};
    unsigned ordinary[2]={0};
    uint8_t *context=bc_context(),*pool=bc_ptr(context,0x1b48),*source=bc_ptr(ai,0x1cb78);
    for(unsigned i=0;i<PILOT_COUNT;i++){
        uint8_t *u=pool+i*UNIT_SIZE;
        if(!bc_active(u))continue;
        uint16_t kind=BC_FN(0x3339f0,uint16_t (*)(void *))(u+0x138);
        uintptr_t scratch[2]={0};
        uint8_t *owner=BC_FN(0x3418c0,uint8_t *(*)(void *,void *))(u,scratch);
        int has_skill=!owner[8] && BC_FN(0x333730,int (*)(void *,int))(bc_ptr(owner,0),190);
        unsigned side=!!BC_FN(0x362d70,uint8_t (*)(void *,void *,void *))(context,source,u);
        uint64_t bit=UINT64_C(1)<<i;
        if((rule[0x20] && rule[0x20]!=kind) || rule[0x21]==kind || rule[0x22]==kind)excluded[side]|=bit;
        if(has_skill && ai[0x1c568+u[0x188]*0x118]>=2)optional[side]|=bit;
        if(!((excluded[side]|optional[side])&bit) && bc_standing(u))ordinary[side]++;
    }
    uint64_t apply=excluded[0]|excluded[1];
    for(unsigned side=0;side<2;side++)if(ordinary[side]){
        unsigned current=ai[0x1cb74];
        apply|=current<PILOT_COUNT ? optional[side]&~(UINT64_C(1)<<current) : optional[side];
    }
    for(unsigned i=0;i<PILOT_COUNT;i++)if(apply&(UINT64_C(1)<<i))pool[i*UNIT_SIZE+0x618]|=8;
}

/* 3C97B0 rebuilds three teams of eight roles before querying them. Keep the
 * high word beside this thread's calculation. Preserve the native low word
 * for callers which inspect its record. Reset even when an AI buffer is reused. */
typedef struct {uint32_t role,low;} BcRole;
typedef struct {BcRole *row;uint32_t high;} BcRoleBits;
static _Thread_local BcRoleBits bc_roles[24];
static void bc_begin_roles(void *teams){
    memset(bc_roles,0,sizeof bc_roles);
    BC_FN(0x3c97b0,void (*)(void *))(teams);
}
static uint64_t bc_role_bits(const BcRole *row){
    for(unsigned i=0;i<24;i++)if(bc_roles[i].row==row)return row->low|((uint64_t)bc_roles[i].high<<32);
    return row->low;
}
static void bc_role_store(BcRole *row,uint64_t mask){
    row->low=(uint32_t)mask;
    for(unsigned i=0;i<24;i++)if(!bc_roles[i].row || bc_roles[i].row==row){
        bc_roles[i]=(BcRoleBits){row,(uint32_t)(mask>>32)};break;
    }
}
static uint64_t bc_team_mask(uint8_t *pool,unsigned team){
    uint64_t mask=0;
    for(unsigned i=0;i<PILOT_COUNT;i++){
        uint8_t *u=pool+i*UNIT_SIZE;
        if(bc_active(u) && u[0x188]==team)mask|=UINT64_C(1)<<i;
    }
    return mask;
}
static uint64_t bc_choose_role(BcRole *row,uint64_t mask){
    uint8_t *candidates[PILOT_COUNT],*selected[PILOT_COUNT];
    unsigned n=0,id=row->role;
    if(id<1 || id>4)return mask;
    uint8_t *context=bc_context(),*pool=bc_ptr(context,0x1b48);
    const uint8_t *rule=bc_image+0x68d6c0+16*id;
    unsigned required=bc_dword(rule,12);
    for(unsigned i=0;i<PILOT_COUNT;i++)if(mask&(UINT64_C(1)<<i)){
        uint8_t *u=pool+i*UNIT_SIZE;
        unsigned flags=0;
        if(required){
            typedef uint8_t (*Check)(void *,int);
            Check skill=BC_FN(0x43f980,Check);
            if(skill(u+0x234,147)||skill(u+0x234,148))flags|=2;
            if(BC_FN(0x332d20,Check)(u+0x138,0)==5)flags|=4;
            if(u[0x1e6]&1)flags|=8;
            if(!(flags&required))continue;
        }
        candidates[n++]=u;
    }
    uint64_t choice=0;
    if(n){
        uint8_t *handler=bc_ptr(bc_image,0xc9c410+8*id);
        typedef int (*Rank)(void *,void *,uint8_t **,uint8_t **,int);
        Rank rank=(Rank)(void *)bc_ptr(bc_ptr(handler,0),16);
        int count=rank(handler,context,selected,candidates,(int)n);
        unsigned take=id==1?PILOT_COUNT:bc_dword(rule,8);
        if(count>0 && (unsigned)count<=n)
            for(unsigned j=0;j<(unsigned)count && j<take;j++){
                unsigned slot=selected[j][0x2fc];
                if(slot<PILOT_COUNT && selected[j]==pool+slot*UNIT_SIZE)choice|=UINT64_C(1)<<slot;
            }
    }
    bc_role_store(row,choice&mask);
    return mask&~choice;
}
static int bc_list_role(const BcRole *row,uint8_t *pool,uint8_t **out){
    if(!pool || !row)return 0;
    uint64_t bits=bc_role_bits(row);
    int n=0;
    for(unsigned i=0;i<PILOT_COUNT;i++)if(bits&(UINT64_C(1)<<i))out[n++]=pool+i*UNIT_SIZE;
    return n;
}
static int bc_read_role(uint8_t *teams,unsigned index){
    if(index>=PILOT_COUNT)return 1;
    uint8_t *pool=bc_ptr(bc_context(),0x1b48);
    unsigned team=pool[index*UNIT_SIZE+0x188];
    BcRole *roles=(BcRole *)(teams+(team==2?0x90:team==3?0x120:0)+8);
    for(unsigned j=0;j<8;j++)if(bc_role_bits(roles+j)&(UINT64_C(1)<<index))return roles[j].role;
    return 1;
}

/* Nine 32 x 32 influence maps. Keep normal cells and per-actor rows in place.
 * The second bank uses exactly the same native writers with indices 0..29. */
typedef struct {
    uint8_t *base;
    uint32_t high[9][1024];
    _Alignas(16) uint8_t rows[EXTRA_COUNT][0x5c];
    uint64_t filter, value;
} BcInfluence;
static _Thread_local BcInfluence bc_maps;
/* 3BA6C0 previously returned row 29 for every higher index. A missing target
 * now gets an empty row, and the extra actors get the rows we just computed. */
static uint8_t *bc_lookup_row(uint8_t *owner,unsigned slot){
    static _Thread_local uint8_t empty[0x5c];
    if(slot>=PILOT_COUNT || !owner)return empty;
    if(slot<STOCK_COUNT)return owner+slot*0x5c;
    return owner+0x22c8==bc_maps.base?bc_maps.rows[slot-STOCK_COUNT]:empty;
}
static void bc_make_maps(uint8_t *owner,void *context,void *actor){
    memset(&bc_maps,0,sizeof bc_maps);
    bc_maps.base=owner+0x22c8;
    BC_FN(0x3bb3c0,void (*)(void *,void *,void *))(owner,context,actor);
}
static uint32_t *bc_upper_map(const void *map){
    uintptr_t d=(uintptr_t)map-(uintptr_t)bc_maps.base;
    return bc_maps.base && d<9*0x1000u && !(d%0x1000u)?bc_maps.high[d/0x1000u]:NULL;
}
static void bc_map_point(void *map,unsigned slot,unsigned pos,int distance){
    if(slot>=PILOT_COUNT)return;
    if(slot>=32)map=bc_upper_map(map);
    if(map)BC_FN(0x3c4140,void (*)(void *,unsigned,unsigned,int))(map,slot%32,pos,distance);
}
static void bc_map_tiles(void *map,unsigned slot,void *tiles,int distance){
    if(slot>=PILOT_COUNT)return;
    if(slot>=32)map=bc_upper_map(map);
    if(map)BC_FN(0x3c3ff0,void (*)(void *,unsigned,void *,int))(map,slot%32,tiles,distance);
}
static void bc_actor_row(uint8_t *row,void *context,uint8_t *actor,void *a,void *b,void *c){
    uintptr_t d=(uintptr_t)row-((uintptr_t)bc_maps.base-0x22c8u);
    unsigned index=(unsigned)(d/0x5c);
    if(d%0x5c || index>=PILOT_COUNT)return;
    if(index>=STOCK_COUNT)row=bc_maps.rows[index-STOCK_COUNT];
    BC_FN(0x485610,void (*)(void *,void *,void *,void *,void *,void *))(row,context,actor,a,b,c);
}
static uint64_t bc_cell(const uint32_t *map,uint32_t position){
    unsigned x=position&65535,y=position>>16;
    if(!map || x>=32 || y>=32)return 0;
    unsigned tile=x+32*y;
    uint32_t *high=bc_upper_map(map);
    return map[tile]|((uint64_t)(high?high[tile]:0)<<32);
}
/* Callers either use the pointer immediately, consume a full eight-byte local,
 * or test the intersection for zero. Never widen a four-byte stack output. */
static uint64_t *bc_map_value(const uint32_t *map,uint32_t *out,uint32_t tile){
    bc_maps.value=bc_cell(map,tile);
    *out=(uint32_t)bc_maps.value;
    return &bc_maps.value;
}
static uint64_t *bc_map_full(const uint32_t *map,uint64_t *out,uint32_t tile){
    *out=bc_cell(map,tile);return out;
}
static void bc_map_filter(void *battle,uint32_t *stock,void *actor){
    bc_maps.filter=0;
    BC_FN(0x361ae0,void (*)(void *,void *,void *))(battle,&bc_maps.filter,actor);
    *stock=UINT32_MAX;
}
static uint32_t *bc_map_overlap(const uint32_t *map,uint32_t *out,uint32_t tile){
    *out=(bc_cell(map,tile)&bc_maps.filter)!=0;
    return out;
}
/* 375F70 describes deployed party members, not all battle units. Its output
 * is a 30-row native job. Compact while retaining the actual actor indices. */
static unsigned bc_result_entries(uint8_t *pool,uint32_t *out){
    uint32_t rows[PILOT_COUNT];
    unsigned n=BC_FN(0x375f70,unsigned (*)(void *,void *))(pool,rows);
    if(n>STOCK_COUNT)n=STOCK_COUNT;
    memcpy(out,rows,n*sizeof(*rows));return n;
}
/* Slot numbers on the UI path are nonnegative signed bytes. The trailing
 * zeros also protect the display if a row is absent. The native calculation
 * fills 62 shares and three totals. Preserve its formula and remainder. */
static struct {uint32_t totals[3],xp[128];} bc_rewards;
static void bc_publish_xp(uint32_t *out){
    memcpy(out,bc_rewards.xp,STOCK_COUNT*sizeof(*out));
    memcpy(out+STOCK_COUNT,bc_rewards.totals,sizeof bc_rewards.totals);
}
static void bc_calculate_xp(void *job,uint32_t *out,uint8_t mode){
    memset(&bc_rewards,0,sizeof bc_rewards);
    BC_FN(0x458590,void (*)(void *,void *,uint8_t))(job,bc_rewards.xp,mode);
    bc_publish_xp(out);
}
static void bc_give_xp(void *job,void *stock){
    (void)stock;
    BC_FN(0x31f170,void (*)(void *,void *))(job,bc_rewards.xp);
}

#undef BC_FN
#endif
