/* Rivals uses the same synchronous resource queue as the unit roster. Only
 * our command, lettering and soft shadows are built into the loader. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static _Alignas(16) const uint8_t rw_art[]={
#embed "../../../tools/menu_mods/art/rival-lettering.bin"
};
static const uint8_t rh_shadow_small[]={
#embed "../../../tools/menu_mods/art/rival-shadow-84.rgba"
};
static const uint8_t rh_shadow_large[]={
#embed "../../../tools/menu_mods/art/rival-shadow-136.rgba"
};
#pragma clang diagnostic pop
_Static_assert(sizeof rw_art==523616&&sizeof rh_shadow_small==84*144*4&&
               sizeof rh_shadow_large==136*144*4,"Rivals layout mismatch");

typedef struct {const uint8_t *p; size_t n;} RhSlice;
static RhSlice rh_part(RhSlice s,size_t at,size_t bytes){
    if(!s.p||at>s.n||bytes>s.n-at)return (RhSlice){0};
    return (RhSlice){s.p+at,bytes};
}
static RhSlice rh_pack_entry(RhSlice s,unsigned index){
    if(s.n<12||memcmp(s.p,"pakd",4))return (RhSlice){0};
    unsigned count=rv_u32(s.p+4);
    if(count>(s.n-12)/4||index>=count)return (RhSlice){0};
    size_t start=rv_u32(s.p+8+4*index),end=rv_u32(s.p+12+4*index);
    if(start<12+4*count||end<=start)return (RhSlice){0};
    return rh_part(s,start,end-start);
}

static int rh_resources_supported(void){
    return ssk_call_site(0x31ef27,0x2af860)&&ssk_call_site(0x31ef6e,0x295c90)&&
           ssk_call_site(0x31f133,0x295370)&&ssk_call_site(0x31f065,0x37770)&&
           rv_ptr(mm_base+0x686628+16)==mm_base+0x320500&&
           rv_ptr(mm_base+0x686660+16)==mm_base+0x272200;
}
static void rh_dispose_callback(void **f){
    void *object=f[7];
    if(object)((void(*)(void*,unsigned))rv_ptr(rv_ptr(object)+32))(object,object!=f);
}
static uint8_t *rh_native_pack(unsigned directory,unsigned id){
    uint8_t *manager=rv_ptr(mm_base+0xce3970);
    if(!manager||!mm_readable(manager,8))return NULL;
    void *req=((void*(*)(void*,unsigned,unsigned,unsigned))(mm_base+0x2af860))(manager,directory,id,0x20);
    if(!req)return NULL;
    /* 31EF2F builds these two inline function objects. The second writes
     * the owned pack address into a local before 295370 finishes the job. */
    uint8_t *data=NULL;
    void *alloc[8]={mm_base+0x686628};
    void *take[8]={mm_base+0x686660,&data};
    alloc[7]=alloc;take[7]=take;
    ((void(*)(void*,void*,void*,unsigned))(mm_base+0x295c90))(req,alloc,take,1);
    rh_dispose_callback(take);
    rh_dispose_callback(alloc);
    ((void(*)(void*))(mm_base+0x295370))(req);
    return data;
}
static void rh_native_release(uint8_t *p){
    if(p)((void(*)(void*))(mm_base+0x37770))(p);
}
static RhSlice rh_view_pack(const uint8_t *p){
    if(!p||!mm_readable(p,12)||memcmp(p,"pakd",4))return (RhSlice){0};
    unsigned n=rv_u32(p+4);
    if(!n||n>2048||!mm_readable(p,12+4*n))return (RhSlice){0};
    size_t bytes=rv_u32(p+8+4*n);
    if(bytes<12+4*n||bytes>64*1024*1024||!mm_readable(p,bytes))return (RhSlice){0};
    return (RhSlice){p,bytes};
}

static const uint8_t *rh_decode_bust(RhSlice packed,unsigned key){
    static uint8_t dst[512*512+80];
    if(packed.n<16||memcmp(packed.p,"ashg",4))return NULL;
    unsigned size=rv_u32(packed.p+8),bits=packed.p[13]&31;
    if((size!=262208&&size!=262224)||!bits||bits>=16)return NULL;
    unsigned mask=(1u<<bits)-1,used=0;
    size_t pos=16;
    while(used<size){
        if(pos>=packed.n)return NULL;
        unsigned op=packed.p[pos++];
        if(op<128){
            if(!op||op>packed.n-pos||op>size-used)return NULL;
            memcpy(dst+used,packed.p+pos,op);
            used+=op;pos+=op;
        }else{
            if(pos>=packed.n)return NULL;
            unsigned word=((op&127)<<8)|packed.p[pos++];
            unsigned back=(word&mask)+1,count=(word>>bits)+3;
            if(back>used||count>size-used)return NULL;
            for(unsigned i=0;i<count;i++,used++)dst[used]=dst[used-back];
        }
    }
    unsigned header=size-512*512,begin=rv_u32(dst+36);
    if(memcmp(dst,"btx\0",4)||rv_u16(dst+8)!=512||rv_u16(dst+10)!=512||
       dst[16]!=13||rv_u32(dst+24)!=header||begin<52||begin>=header)return NULL;
    memset(dst+begin,0,header-begin);
    int len=snprintf((char*)dst+begin,header-begin,header==64?"rvb%u":"rv_bust_%u",key);
    return len>0&&(unsigned)len<header-begin?dst:NULL;
}
static const uint8_t *rh_portrait(unsigned key){
    uint8_t *raw=rh_native_pack(30,key);
    RhSlice pack=rh_view_pack(raw),last=rh_pack_entry(pack,1);      /* some have a single picture */
    const uint8_t *bust=rh_decode_bust(last.n?last:rh_pack_entry(pack,0),key);
    rh_native_release(raw);
    if(!bust)mm_log("Warren Report: portrait unavailable.\r\n");
    return bust;
}

/* One small copy of the pose tables and required palette rows per visit.
 * The native battle archive and each unit archive are released immediately. */
static struct {
    int state;
    size_t size;
    unsigned colours;                     /* so many rows there are: rivals need the first ones, the player's own army more */
    uint8_t banks[384*1024],palettes[64][1024];
} rh_frames;
enum { RH_COLOURS=14 };
static int rh_copy_frames(RhSlice battle){
    RhSlice poses=rh_pack_entry(battle,0),banks=rh_pack_entry(battle,2);
    if(!poses.n||poses.n>sizeof rh_frames.banks||banks.n<12)return 0;
    for(unsigned j=0;j<rv_u32(banks.p+4)&&j<1024;j++){
        RhSlice data=rh_pack_entry(banks,j);
        if(data.n<36||rv_u32(data.p))continue;
        size_t base=rv_u32(data.p+24),table=rv_u32(data.p+28),count=rv_u32(data.p+32);
        if(base!=rv_u32(data.p+20)||count<20||count>256)continue;
        RhSlice offsets=rh_part(data,16+table,count*4);
        if(!offsets.n)return 0;
        for(rh_frames.colours=0;rh_frames.colours<RH_LEN(rh_frames.palettes)&&rh_frames.colours<count;rh_frames.colours++){
            size_t start=16+base+rv_u32(offsets.p+4*rh_frames.colours);
            RhSlice row=rh_part(data,start,12);
            if(!row.n||rv_u32(row.p+4)<1024)break;
            RhSlice palette=rh_part(data,start+rv_u32(row.p+8),1024);
            if(!palette.n)break;
            memcpy(rh_frames.palettes[rh_frames.colours],palette.p,1024);
        }
        if(rh_frames.colours<RH_COLOURS)return 0;
        memcpy(rh_frames.banks,poses.p,poses.n);
        rh_frames.size=poses.n;
        return 1;
    }
    return 0;
}
static int rh_get_frames(void){
    if(!rh_frames.state){
        rh_frames.state=-1;
        uint8_t *raw=rh_native_pack(1000,1);
        if(rh_copy_frames(rh_view_pack(raw)))rh_frames.state=1;
        else mm_log("Warren Report: pose or palette data unavailable.\r\n");
        rh_native_release(raw);
    }
    return rh_frames.state>0;
}
#include "rival_pose.h"
