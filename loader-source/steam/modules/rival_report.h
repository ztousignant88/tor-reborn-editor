/* The Warren Report has its own ledger and never touches story flags. */
#ifndef TOR_RIVAL_REPORT_H
#define TOR_RIVAL_REPORT_H
#define RW_BR "\xef\xa3\xbf\x80"
#define RW_P RW_BR RW_BR
#include "rival_writer.h"
#include "rival_native_art.h"
#include "rival_signature.h"
enum { RW_FIRST=2, RW_KEY=0x6000,
       RW_ICON=9086, RW_ROW=0x70, RW_INDEX_SIZE=0x808 };
_Static_assert(0x5df8+(RW_FIRST+RH_CAP)*8<=0x6400,"Report rows would overwrite filter");
static const char rw_label[]="Rivals";
static const char rw_hint[]="Read the accounts of rivals who have faced the Order.";
static struct {
    uint8_t *master,*root,*list;
    uint8_t rows[RH_CAP][56];
    uint8_t index[RW_INDEX_SIZE], pointers[RH_CAP*sizeof(void*)];
    uint32_t filter;
    uint8_t position[8],selection[4],category[4];
    unsigned icon,command,row;
    int active,projected,leaving;
} rw;
static uint32_t rw_get(const void *p){uint32_t n;memcpy(&n,p,4);return n;}
static void rw_put(void *p,uint32_t n){memcpy(p,&n,4);}
static void rw_short(void *p,uint16_t n){memcpy(p,&n,2);}
static void rw_point(void *p,const void *v){memcpy(p,&v,sizeof v);}
static uint8_t *rw_root(void){return (uint8_t*)rv_ptr(mm_base+0xf32e20);}
static int rw_owns(void *wr){return rw.active&&wr==rw.root;}
static unsigned rw_find_icon(void){
    const uint8_t *tab=rv_ptr(mm_base+0xce4a58);
    if(!tab||!mm_readable(tab,16)||memcmp(tab,"xlce",4)||rw_get(tab+12)!=4)return 0;
    unsigned n=rw_get(tab+4),off=rw_get(tab+8);
    if(n<=158||n>4096||off!=16||!mm_readable(tab+off,n*4)||rw_get(tab+off+158*4)!=116)return 0;
    /* The visible label and disc use command +10, not the cached row
     * pointers used by the help banner. Require both generated records. */
    const uint8_t *cmd=rv_ptr(mm_base+0xce49a8);
    if(!cmd||!mm_readable(cmd,16)||memcmp(cmd,"xlce",4)||
       rw_get(cmd+8)!=16||rw_get(cmd+12)!=24)return 0;
    unsigned count=rw_get(cmd+4);
    if(count<=614||count>4096||!mm_readable(cmd,16+24*count))return 0;
    /* AI Plus optionally registers two extra commands before this one. */
    for(unsigned i=614;i<count;i++){
        const uint8_t *record=cmd+16+24*i;
        unsigned icon=rv_u16(record+2);
        if(icon&&icon<n&&rw_get(tab+off+4*icon)==RW_ICON&&rv_u16(record)==7599+i-614){
            rw.command=i;
            return icon;
        }
    }
    return 0;
}
/* The editor adds three rows to the game's menu file for a project with
 * Rivals: the picture's number, the words and the command. A Rush run has
 * rivals without a project, so give the game copies of its three lists
 * with those rows at the end. It finds the lists through these pointers
 * and never frees them one by one. The words its rows point to stay in
 * the file it has loaded. A name the text bank does not know is shown
 * as it is. */
static int rw_lend_records(void){
    enum { WORDS,COMMANDS,ICONS,LISTS };
    static const struct {unsigned at,step;} list[LISTS]={{0xce49b0+7*8,16},{0xce49a8,24},{0xce4a58,4}};
    const uint8_t *old[LISTS];
    uint8_t *made[LISTS]={0};
    unsigned n[LISTS];
    for(unsigned k=0;k<LISTS;k++){
        old[k]=rv_ptr(mm_base+list[k].at);
        if(!old[k]||!mm_readable(old[k],16)||memcmp(old[k],"xlce",4)||
           rw_get(old[k]+8)!=16||rw_get(old[k]+12)!=list[k].step)return 0;
        n[k]=rw_get(old[k]+4);
        if(n[k]<=158||n[k]>4096||!mm_readable(old[k],16+n[k]*list[k].step))return 0;
    }
    /* Words 7000 to 7999 belong to this list. rw_find_icon expects both
     * new rows to have moved by the same number of commands. */
    if(n[COMMANDS]<614||n[WORDS]!=n[COMMANDS]-614+599||n[WORDS]>=1000||
       rw_get(old[ICONS]+16+158*4)!=116)return 0;
    for(unsigned i=0;i<n[ICONS];i++)if(rw_get(old[ICONS]+16+4*i)==RW_ICON)return 0;
    for(unsigned k=0;k<LISTS;k++){
        size_t bytes=16+(size_t)n[k]*list[k].step;
        made[k]=calloc(1,bytes+list[k].step);
        if(!made[k]){while(k)free(made[--k]);return 0;}
        memcpy(made[k],old[k],bytes);
        rw_put(made[k]+4,n[k]+1);
    }
    uint8_t *row=made[WORDS]+16+16*n[WORDS];
    rw_point(row,rw_label);rw_point(row+8,rw_hint);
    row=made[COMMANDS]+16+24*n[COMMANDS];
    rw_short(row,(uint16_t)(7000+n[WORDS]));rw_short(row+2,(uint16_t)n[ICONS]);
    rw_point(row+8,"");rw_point(row+16,"");
    rw_put(made[ICONS]+16+4*n[ICONS],RW_ICON);
    static const unsigned order[LISTS]={ICONS,WORDS,COMMANDS};
    for(unsigned j=0;j<LISTS;j++)rw_point(mm_base+list[order[j]].at,made[order[j]]);
    mm_log("Warren Report: added the Rivals command for this session.\r\n");
    return 1;
}
/* Only the volatile list cache and cursor are shared. Save both and restore
 * them when the report unwinds back to its command column. */
static void rw_release_poses(void);
static void rw_leave(void){
    if(!rw.active)return;
    uint8_t *root=rw_root();
    if(root==rw.root&&mm_readable(root,0x6404)){
        if(rw.projected&&rv_ptr(root+0x5df8+8*RW_FIRST)==rw.rows[0]){
            memcpy(root+0x42f0,rw.index,sizeof rw.index);
            memcpy(root+0x5df8+8*RW_FIRST,rw.pointers,sizeof rw.pointers);
        }
        rw_put(root+0x6400,rw.filter);
        if(mm_readable(rw.master,0xae0)&&rv_ptr(rw.master+0x9b8)==rw.list&&mm_readable(rw.list,0x2bc)){
            memcpy(rw.list+0x268,rw.position,8);
            memcpy(rw.list+0x250,rw.selection,4);
            memcpy(rw.list+0x2b8,rw.category,4);
        }
    }
    rw.active=rw.projected=0;
    rw.leaving=1;
    rw_release_poses();
    rw.root=rw.list=NULL;
    mm_log("Warren Report: left campaign accounts.\r\n");
}
static void rw_enter(void){
    uint8_t *root=rw_root(),*list=rv_ptr(rw.master+0x9b8);
    if(!root||!list||!mm_readable(root,0x6404)||!mm_readable(list,0x2bc))return;
    rh_file_sightings();
    rh_prepare();
    rw.root=root;rw.list=list;
    rw.filter=rw_get(root+0x6400);
    memcpy(rw.index,root+0x42f0,sizeof rw.index);
    memcpy(rw.pointers,root+0x5df8+8*RW_FIRST,sizeof rw.pointers);
    memcpy(rw.position,list+0x268,8);
    memcpy(rw.selection,list+0x250,4);
    memcpy(rw.category,list+0x2b8,4);
    rw_put(list+0x250,0);memset(list+0x268,0,8);
    rw_put(list+0x2b8,0);rw_put(root+0x6400,0);
    rw.active=1;rw.leaving=0;
    mm_log("Warren Report: opened campaign accounts.\r\n");
}
static void *rw_commands(uint8_t *args){
    void *(*build)(void*)=(void*)(mm_base+0x3da470);
    uint8_t *master=rv_ptr(args+8),*rows=rv_ptr(args+16);
    unsigned n=rv_u16(args+24);
    rw_leave();rw.master=NULL;
    /* Rush can have rivals while the story has none. */
    rw.icon=rv_live?rw_find_icon():0;
    if(!rw.icon&&rv_live&&rw_lend_records())rw.icon=rw_find_icon();
    if(!rw.icon)return build(args);
    if(!master||!mm_readable(master,0xae0)||rows!=master+0x270||!n||n>=16||
       n!=rw_get(master+0x970)||rv_u16(args+26)!=n){
        mm_log("Warren Report: unexpected command layout. Keeping stock menu.\r\n");
        return build(args);
    }
    for(unsigned i=0;i<n;i++){
        uint8_t *p=rows+i*RW_ROW;
        if(rw_get(p)!=4||rv_u16(p+0x2e)!=158)continue;
        /* Keep command 4 for native transitions. The selected row's icon
         * identifies the second view, independently of the unlocked commands. */
        memmove(p+RW_ROW,p,(n-i)*RW_ROW);
        p+=RW_ROW;
        rw_put(p+0x10,rw.command);
        rw_point(p+0x18,rw_label);rw_point(p+0x20,rw_hint);
        rw_short(p+0x2e,(uint16_t)rw.icon);
        rw_short(args+24,(uint16_t)(n+1));rw_short(args+26,(uint16_t)(n+1));
        rw_put(master+0x970,n+1);
        rw.master=master;
        mm_log("Warren Report: inserted crossed blades after People.\r\n");
        return build(args);
    }
    mm_log("Warren Report: People button not found. Keeping stock menu.\r\n");
    return build(args);
}
static uint8_t *rw_pick(void *menu){
    uint8_t *row=((uint8_t*(*)(void*))(mm_base+0x3da7b0))(menu);
    if(rw.master&&row&&menu==rv_ptr(rw.master+0x260)){
        rw_leave();
        if(rw_get(row)==4&&rv_u16(row+0x2e)==rw.icon)rw_enter();
    }
    return row;
}
static int rw_pop(uint8_t *master){
    int result=((int(*)(void*))(mm_base+0x427ee0))(master);
    if(rw.active&&master==rw.master&&rw_get(master+0xad8)>=7)rw_leave();
    return result;
}
static uintptr_t rw_destroy(uint8_t *list){
    /* Also cover leaving the scene without cancelling from the list. */
    if(rw.active&&list==rw.list)rw_leave();
    rw.master=NULL;
    return ((uintptr_t(*)(void*))(mm_base+0x2756d0))(list);
}
static void rw_populate(uint8_t *root){
    rw.leaving=0;
    if(!rw_owns(root)){
        ((void(*)(void*))(mm_base+0x48b540))(root);
        return;
    }
    rw_put(root+0x42f0,RW_FIRST+rw_total-1);rw_put(root+0x42f4,rw_total);
    for(unsigned i=0;i<512;i++){
        rw_short(root+0x42f8+2*i,(uint16_t)(i<rw_total?RW_FIRST+i:511));
        rw_short(root+0x46f8+2*i,(uint16_t)(i<rw_total?1+i:511));
    }
    for(unsigned i=0;i<rw_total;i++){
        uint8_t *r=rw.rows[i];
        memset(r,0,56);
        rw_short(r+2,RW_FIRST+i);rw_short(r+6,i+1);
        rw_short(r+10,RW_KEY+i);
        memset(r+44,1,12);
        rw_point(root+0x5df8+(i+RW_FIRST)*8,r);
    }
    rw.projected=1;
    mm_log("Warren Report: built campaign rows.\r\n");
}
/* The list fades out after we have left it, and draws its rows meanwhile.
 * Keep our words in them until a list is built again. The game's own list
 * may have nobody in it, as in a new game or a Rush run: its index is then
 * 0xffff, far behind the table (crash of 25 December 2026). */
static int rw_nobody(void *wr){return !rw_get((uint8_t*)wr+0x42f4);}
static int rw_row(void *wr,unsigned index,unsigned category){
    rw.row=index;
    if(rw.leaving||rw_nobody(wr))return RW_FIRST;        /* 1 would be shown with the leader's name */
    return ((int(*)(void*,unsigned,unsigned))(mm_base+0x489780))(wr,index,category);
}
static const char *rw_name(void *wr,uint8_t *row){
    if(rw_owns(wr)){
        for(unsigned i=0;i<rw_total;i++)if(row==rw.rows[i])return rw_book[i].label;
        return "";
    }
    if(rw.leaving)return rw.row<rw_total?rw_book[rw.row].label:"";
    if(!row||rw_nobody(wr))return "";
    return ((const char*(*)(void*,void*))(mm_base+0x489810))(wr,row);
}
static const char *rw_bio(void *wr,unsigned id){
    if(rw_owns(wr)){
        unsigned i=id-RW_FIRST;
        if(i>=rw_total)return "";
        mm_log("Warren Report: reading ");mm_log(rw_book[i].label);mm_log(".\r\n");
        return rw_book[i].account;
    }
    return ((const char*(*)(void*,unsigned))(mm_base+0x4898d0))(wr,id);
}
static const char *rw_full(void *wr,unsigned id){
    if(rw_owns(wr))return id-RW_FIRST<rw_total?rw_book[id-RW_FIRST].name:"";
    return ((const char*(*)(void*,unsigned))(mm_base+0x489750))(wr,id);
}
static unsigned rw_marker(void *wr,unsigned id){
    if(rw_owns(wr)||rw.leaving||rw_nobody(wr)){
        unsigned i=rw_owns(wr)?id-RW_FIRST:rw.leaving?rw.row:rh_count;
        return i>=rh_count?0:rh_entries[rh_order[i]].seen==1?0:rh_entries[rh_order[i]].seen==2?2:1;
    }
    return ((unsigned(*)(void*,unsigned))(mm_base+0x489830))(wr,id);
}
static void rw_read(void *wr,unsigned id){
    if(rw_owns(wr)){
        if(id-RW_FIRST<rh_count)rh_entries[rh_order[id-RW_FIRST]].seen=1;
        return;
    }
    ((void(*)(void*,unsigned))(mm_base+0x488770))(wr,id);
}
static void rw_remember(void *wr,unsigned kind,unsigned index){
    if(!rw_owns(wr))((void(*)(void*,unsigned,unsigned))(mm_base+0x489ce0))(wr,kind,index);
}
static void rw_filter(void *list){
    if(!rw.active||rw.list!=list)((void(*)(void*))(mm_base+0x4c0320))(list);
}
static void rw_filter_pad(void *list){
    if(!rw.active||rw.list!=list)((void(*)(void*))(mm_base+0x4bffe0))(list);
}
/* Only pass raw BTX to the game's texture loader. The named-image fallback
 * in 2698B0 assumes the returned texture exists, even on a lookup miss.
 * In that case the engine passes NULL + 0xbc to E0700 (Steam crash E071F).
 * The preview pack is immutable, verified and lives as long as the loader. */
enum { RW_BLADE_BYTES=4176, RW_TITLE_BYTES=10992, RW_PLATE_BYTES=524368,
       RW_POSES=3 };
typedef void (*RwTextureLoad)(void*,const void*,const void*,int,const void*,unsigned);
static int rw_texture_id(const uint8_t *ref){
    if(!ref||!mm_readable(ref,0x68))return -1;
    const uint8_t *object=rv_ptr(ref+0x38);
    if(!object||!mm_readable(object,0xc0))return -1;
    return (int)rw_get(object+0xbc);
}
static int rw_bind(uint8_t *node,const uint8_t *btx){
    if(!node||!mm_readable(node,0xc8))return 0;
    uint8_t *image=rv_ptr(node+8);
    if(!image||!mm_readable(image,0x3b8))return 0;
    void **v=(void**)rv_ptr(image);
    if(!v||((int(*)(void*))v[0x148/8])(image)!=1)return 0;
    uint8_t *ref=rv_ptr(node+0xc0);
    if(!ref||!mm_readable(ref,0x68)||!btx||rw_get(btx)!=0x787462)return 0;
    ((RwTextureLoad)(mm_base+0x26f4b0))(ref,btx,NULL,-1,NULL,0);
    int id=rw_texture_id(ref);
    if(id==-1)return 0;
    ((void(*)(void*,int*))(mm_base+0xe0700))(image,&id);
    return 1;
}
static uintptr_t rw_disc(void *node,const char *name){
    if(name&&!strcmp(name,"com_icon_9086_00")){
        /* The global command bank ends with Options tab 7. Keep it stock
         * and bind the report-only disc from the verified private art pack. */
        int ok=rw_bind(node,rw_art);
        if(!ok)mm_log("Warren Report: skipped missing crossed-blade texture.\r\n");
        return ok;
    }
    return ((uintptr_t(*)(void*,const char*))(mm_base+0x2698b0))(node,name);
}
static uintptr_t rw_title(void *node,const char *name){
    if(rw.active&&name&&!strcmp(name,"wr_text_img_title_04")){
        int ok=rw_bind(node,rw_art+RW_BLADE_BYTES);
        mm_log(ok?"Warren Report: bound RIVALS heading.\r\n":
                  "Warren Report: skipped missing heading texture.\r\n");
        return ok;
    }
    return ((uintptr_t(*)(void*,const char*))(mm_base+0x2698b0))(node,name);
}
static uintptr_t rw_filter_image(void *node,const char *name){
    uintptr_t val=((uintptr_t(*)(void*,const char*))(mm_base+0x2698b0))(node,name);
    /* Hide the People faction control on the preview list. */
    void **vt=(void**)rv_ptr(node);
    ((void(*)(void*,int,int))vt[1])(node,!rw.active,1);
    return val;
}
/* The People illustration blends into the paper starting at x=456. Both
 * portrait layers share mask_01. Set it when a biography is selected, so
 * page turns keep their own animation and no view pointer survives Back. */
static uintptr_t rw_detail(uint8_t *page,const void *text){
    static int restore_mask;
    uintptr_t result=((uintptr_t(*)(uint8_t*,const void*))(mm_base+0x4b80b0))(page,text);
    if(!rw.active&&!restore_mask)return result;
    uint8_t *owner=rv_ptr(page+8);
    if(!owner||owner+0x230!=page)return result;
    uint8_t *(*find)(uint8_t*,unsigned)=(void*)(mm_base+0x266360);
    uint8_t *layout=owner+0x110,*missing=mm_base+0xc98880;
    /* Native layout IDs 60 (portrait), 1424 (outgoing portrait), 232 (fade). */
    uint8_t *face=find(layout,0xee1cb326u),*out=find(layout,0x8675ad50u);
    uint8_t *mask=find(layout,0xe412dc5cu);
    if(!face||face==missing||face!=rv_ptr(page+0x20)||
       !out||out==missing||out!=rv_ptr(page+0x30)||
       !mask||mask==missing||mask==face||mask==out||!rv_ptr(mask+8)){
        mm_log("Warren Report: portrait mask not matched. Kept original layout.\r\n");
        return result;
    }
    void **vt=(void**)rv_ptr(mask);
    if(!vt||!vt[1])return result;
    ((void(*)(void*,int,int))vt[1])(mask,!rw.active,1);
    restore_mask=rw.active;
    mm_log(rw.active?"Warren Report: hid Rivals portrait fade.\r\n":
                     "Warren Report: restored People portrait fade.\r\n");
    return result;
}
static uintptr_t rw_face(void *wr,unsigned key,uint16_t *plate,uint16_t *portrait){
    unsigned i=(uint16_t)key-RW_KEY;
    /* Let the stock page allocate both texture references. All rivals
     * replace the second with the matching battle portrait below. */
    if(rw_owns(wr)&&i<rw_total)key=3049;
    return ((uintptr_t(*)(void*,unsigned,uint16_t*,uint16_t*))(mm_base+0x489230))(wr,key,plate,portrait);
}
/* Both sides of a page fade may still be drawing. Keep alternate textures
 * alive for the visit, but let the page own its original name and portrait.
 * Each spare is a native 0x68-byte texture ref, constructed only on demand. */
typedef struct {
    uint8_t *signature;
    unsigned ready,portrait_ok;
    uint64_t refs[RW_POSES-1][0x68/sizeof(uint64_t)];
} RwWalk;
static RwWalk rw_walk[RH_CAP];
static uint8_t rh_canvas[2][RW_POSES][RW_PLATE_BYTES];
static unsigned rh_buffer;
static void rw_release_poses(void){
    rh_release_art();
    for(unsigned i=0;i<RH_CAP;i++){
        RwWalk *w=&rw_walk[i];
        for(unsigned j=0;j<w->ready;j++)
            ((void(*)(void*))(mm_base+0x26ec10))(w->refs[j]);
    }
    memset(rw_walk,0,sizeof rw_walk);
}
static unsigned rw_phase(uint64_t ms){
    /* 48 ticks at 60 Hz. Do not speed up the book with battle speed. */
    unsigned tick=(unsigned)(ms%800)*60/1000;
    return tick<16?0:tick<24?1:tick<40?2:1;
}
static void rw_plate(uint8_t *ref,const void *source,const void *other,int index,const void *name,unsigned flags){
    RwTextureLoad load=(RwTextureLoad)(mm_base+0x26f4b0);
    if(rw.active&&ref){
        unsigned i=rv_u16(ref-8)-RW_KEY;
        if(i<rw_total){
            uint8_t (*canvas)[RW_PLATE_BYTES]=rh_canvas[rh_buffer++%2];
            rh_plate_image(canvas[0],rw_art,i,0);
            RwWalk *w=&rw_walk[i];
            w->signature=ref;
            while(w->ready<RW_POSES-1){
                void *spare=w->refs[w->ready];
                ((void*(*)(void*))(mm_base+0x26eb20))(spare);
                w->ready++;
                rh_plate_image(canvas[w->ready],rw_art,i,w->ready);
                load(spare,canvas[w->ready],NULL,-1,NULL,0);
            }
            source=canvas[0];
        }
    }
    load(ref,source,other,index,name,flags);
}
/* img_character and img_character_fade both have a fixed 1024-square
 * frame at (-128,64). Fit the unmodified 512-square BC7 payload into
 * 560 texels. The tallest hats start at row 26 or 27, so the top ink
 * lands at layout y=192..194, below the Rivals disc. Keep a 4-texel
 * foot margin to keep the visible baseline within about three pixels. */
enum { RW_FACE_SIDE=560, RW_FACE_LEFT=24, RW_FACE_TOP=44,
       RW_FACE_BYTES=RW_FACE_SIDE*RW_FACE_SIDE+128 };
static const uint8_t *rw_fit_portrait(const RhTile *bust){
    /* Keep both the outgoing and incoming resources available during fades. */
    static _Alignas(16) uint8_t pages[2][RW_FACE_BYTES];
    static unsigned next;
    const uint8_t *src=rh_portrait(bust->index);
    if(!src)return NULL;
    unsigned header=rw_get(src+24);
    if((header!=64&&header!=80)||rw_get(src)!=0x787462||
       rv_u16(src+8)!=512||rv_u16(src+10)!=512||src[16]!=13)return src;
    uint8_t *out=pages[next++%2];
    memcpy(out,src,header);
    rw_short(out+8,RW_FACE_SIDE);rw_short(out+10,RW_FACE_SIDE);
    rw_put(out+12,4*RW_FACE_SIDE);
    rw_put(out+32,(header+RW_FACE_SIDE*RW_FACE_SIDE+63u)&~63u);
    uint8_t *pixels=out+header;
    /* A transparent BC7 mode-6 block. Fill only whole blocks, then
     * copy each row of the original portrait without recompressing. */
    const uint8_t clear[16]={0x40};
    memcpy(pixels,clear,sizeof clear);
    size_t size=RW_FACE_BYTES-header;
    for(size_t n=sizeof clear;n<size;n*=2)
        memcpy(pixels+n,pixels,n<size-n?n:size-n);
    for(unsigned y=0;y<512;y+=4)
        memcpy(pixels+(y+RW_FACE_TOP)*RW_FACE_SIDE+4*RW_FACE_LEFT,src+header+y*512,4*512);
    return out;
}
static void rw_portrait(uint8_t *ref,const void *source,const void *other,int index,const void *name,unsigned flags){
    if(rw.active&&ref){
        unsigned i=rv_u16(ref-0x70)-RW_KEY;
        if(i<rw_total){
            const RhTile *bust=rh_face_for(i);
            const uint8_t *page=bust?rw_fit_portrait(bust):NULL;
            rw_walk[i].portrait_ok=page!=NULL;
            if(page)source=page;
        }
    }
    ((RwTextureLoad)(mm_base+0x26f4b0))(ref,source,other,index,name,flags);
}
static uintptr_t rw_image(uint8_t *node,uint8_t *ref){
    uintptr_t (*draw)(void*,void*)=(void*)(mm_base+0x2697a0);
    if(!rw.active)return draw(node,ref);
    if(rw_texture_id(ref)==-1)return 0;
    /* Only the exact signature object registered by rw_plate may animate.
     * A portrait uses the same draw function and follows it in the page. */
    for(unsigned i=0;i<rw_total;i++){
        RwWalk *w=&rw_walk[i];
        if(w->signature&&w->signature+0x68==ref&&rv_u16(w->signature-8)==RW_KEY+i){
            if(!w->portrait_ok)return 0;
            break;
        }
        if(w->signature!=ref||rv_u16(ref-8)!=RW_KEY+i)continue;
        unsigned phase=rw_phase(GetTickCount64());
        if(!phase||phase>w->ready)break;
        uint8_t *pose=(uint8_t*)w->refs[phase-1];
        if(rw_texture_id(pose)==-1)break;
        /* 2697A0 remembers its input in the optional binding slot. Keep that
         * pointer on the page-owned object even when showing a walking pose. */
        uint8_t *slot=rv_ptr(node+0xb8);
        uintptr_t result=draw(node,pose);
        if(slot&&rv_ptr(slot)==pose)rw_point(slot,ref);
        return result;
    }
    return draw(node,ref);
}
static void rw_install(void){
    static const struct {unsigned site,target;void *handler;} hooks[]={
        {0x42712f,0x3da470,(void*)rw_commands},
        {0x42988c,0x3da7b0,(void*)rw_pick},
        {0x42778d,0x427ee0,(void*)rw_pop},
        {0x4291e6,0x427ee0,(void*)rw_pop},
        {0x428dde,0x2756d0,(void*)rw_destroy},
        {0x4c0eaf,0x48b540,(void*)rw_populate},
        {0x4c1142,0x489780,(void*)rw_row},
        {0x4c1159,0x489810,(void*)rw_name},
        {0x4c118e,0x489830,(void*)rw_marker},
        {0x4c6f81,0x488770,(void*)rw_read},
        {0x4c6f95,0x489ce0,(void*)rw_remember},
        {0x4c6fa3,0x4898d0,(void*)rw_bio},
        {0x4c6fae,0x4b80b0,(void*)rw_detail},
        {0x4c706f,0x489750,(void*)rw_full},
        {0x3dab84,0x2698b0,(void*)rw_disc},
        {0x3db808,0x2698b0,(void*)rw_disc},
        {0x3dd84c,0x2698b0,(void*)rw_disc},
        {0x3ddb4d,0x2698b0,(void*)rw_disc},
        {0x4b32cd,0x2698b0,(void*)rw_title},
        {0x4b7c2d,0x26f4b0,(void*)rw_plate},
        {0x4b7c87,0x26f4b0,(void*)rw_portrait},
        {0x4c0b89,0x4c0320,(void*)rw_filter},
        {0x4c0cdb,0x4bffe0,(void*)rw_filter_pad},
        {0x4c0eeb,0x2698b0,(void*)rw_filter_image},
        {0x4c7262,0x489230,(void*)rw_face},
        {0x4b7b99,0x489230,(void*)rw_face},
        {0x4b7d97,0x2697a0,(void*)rw_image},
        {0x4b7e16,0x2697a0,(void*)rw_image}
    };
    enum { COUNT=sizeof hooks/sizeof *hooks };
    uint8_t before[COUNT][5];
    for(unsigned i=0;i<COUNT;i++){
        if(!ssk_call_site(hooks[i].site,hooks[i].target)){
            mm_log("Warren Report: unexpected Steam call. Original report retained.\r\n");return;
        }
        memcpy(before[i],mm_base+hooks[i].site,5);
    }
    if(!rh_resources_supported()){
        mm_log("Warren Report: unsupported game resource functions. Keeping stock menu.\r\n");return;
    }
    uint8_t *page=mm_near_page();
    if(!page)return;
    for(unsigned i=0;i<COUNT;i++)mm_abs_jump(page+16*i,hooks[i].handler);
    FlushInstructionCache(GetCurrentProcess(),page,COUNT*16);
    for(unsigned i=0;i<COUNT;i++)if(!ssk_call_patch(hooks[i].site,page+16*i)){
        while(i){--i;mm_write(mm_base+hooks[i].site,before[i],5);}
        mm_log("Warren Report: incomplete registration. Rolled back.\r\n");return;
    }
    rh_enabled=1;
    mm_log("Warren Report: campaign routes ready.\r\n");
}
#undef RW_BR
#undef RW_P
#endif
