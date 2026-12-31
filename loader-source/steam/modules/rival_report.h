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
/* The People list is re-sorted on entry. A row that was walking on the last
 * visit must not lend a cached walking texture to a deceased soldier. Only
 * the temporary picture key changes. The person, account and save IDs stay put. */
static uint16_t rw_plate_key(unsigned row){
    return (uint16_t)(RW_KEY+row+(rw_fallen(row)?RH_CAP:0));
}
static unsigned rw_plate_row(uint16_t key){
    unsigned row=(unsigned)key-RW_KEY;
    if(row>=RH_CAP&&row<2*RH_CAP)row-=RH_CAP;
    return row;
}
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
    int straight;                         /* 1: go on to the rivals by yourself, 2: their page is the only one */
} rw;
/* A Rush run has no people of the story. People are then the player's own army, laid out like the rivals: this writes
 * down everybody who has ever been in it and returns how many there are (rush_book.h). NULL: the game's own People. */
static unsigned (*rw_muster)(RwAccount *book,RwBody *who,unsigned most);
/* It has no titles either, but trials (rush_trials.h): their button, and the heading of their page. */
static void (*rw_trials)(uint8_t *args);
static int (*rw_heading)(void *node,const char *name);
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
static void rw_enter(int army){
    uint8_t *root=rw_root(),*list=rv_ptr(rw.master+0x9b8);
    if(!root||!list||!mm_readable(root,0x6404)||!mm_readable(list,0x2bc))return;
    if(army){
        memset(rw_body,0,sizeof rw_body);
        rw_total=rw_muster(rw_book,rw_body,RH_CAP);
        rw_army=1;
        if(!rw_total){rw_army=0;return;}
    }else{
        rw_army=0;
        rh_file_sightings();
        rh_prepare();
        rh_bodies();
    }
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
    mm_log(army?"Warren Report: opened the army's accounts.\r\n":"Warren Report: opened campaign accounts.\r\n");
}
/* The first command is the World Tarot, and before the end of the story the
 * Wheel of Fortune. Both lead through the story, which a run does not have. */
static void rw_without_tarot(uint8_t *args){
    uint8_t *master=rv_ptr(args+8),*rows=rv_ptr(args+16);
    unsigned n=rv_u16(args+24);
    if(!master||!mm_readable(master,0xae0)||rows!=master+0x270||n<2||n>=16||
       n!=rw_get(master+0x970)||rv_u16(args+26)!=n)return;
    for(unsigned i=0;i<n;i++){
        uint8_t *p=rows+i*RW_ROW;
        if(rw_get(p)!=1)continue;
        memmove(p,p+RW_ROW,(n-1-i)*RW_ROW);
        n--;
        rw_short(args+24,(uint16_t)n);rw_short(args+26,(uint16_t)n);
        rw_put(master+0x970,n);
        mm_log("Warren Report: a run has no World Tarot.\r\n");
        return;
    }
}
static void *rw_commands(uint8_t *args){
    void *(*build)(void*)=(void*)(mm_base+0x3da470);
    if(rh_sites)rw_without_tarot(args);
    if(rw_trials)rw_trials(args);
    uint8_t *master=rv_ptr(args+8),*rows=rv_ptr(args+16);
    unsigned n=rv_u16(args+24);
    rw_leave();rw.master=NULL;
    /* Rush can have rivals while the story has none. */
    rw.icon=rv_live?rw_find_icon():0;
    if(!rw.icon&&rv_live&&rw_lend_records())rw.icon=rw_find_icon();
    if(!rw.icon&&!rw_muster)return build(args);
    if(!master||!mm_readable(master,0xae0)||rows!=master+0x270||!n||n>=16||
       n!=rw_get(master+0x970)||rv_u16(args+26)!=n){
        mm_log("Warren Report: unexpected command layout. Keeping stock menu.\r\n");
        return build(args);
    }
    for(unsigned i=0;i<n;i++){
        uint8_t *p=rows+i*RW_ROW;
        if(rw_get(p)!=4||rv_u16(p+0x2e)!=158)continue;
        rw.master=master;
        if(!rw.icon)return build(args);
        /* Keep command 4 for native transitions. The selected row's icon
         * identifies the second view, independently of the unlocked commands. */
        memmove(p+RW_ROW,p,(n-i)*RW_ROW);
        p+=RW_ROW;
        rw_put(p+0x10,rw.command);
        rw_point(p+0x18,rw_label);rw_point(p+0x20,rw_hint);
        rw_short(p+0x2e,(uint16_t)rw.icon);
        rw_short(args+24,(uint16_t)(n+1));rw_short(args+26,(uint16_t)(n+1));
        rw_put(master+0x970,n+1);
        mm_log("Warren Report: inserted crossed blades after People.\r\n");
        return build(args);
    }
    mm_log("Warren Report: People button not found. Keeping stock menu.\r\n");
    return build(args);
}
static uint8_t *rw_own_row(void){
    for(unsigned i=0;rw.icon&&rw.master&&i<16&&i<rw_get(rw.master+0x970);i++){
        uint8_t *p=rw.master+0x270+i*RW_ROW;
        if(rw_get(p)==4&&rv_u16(p+0x2e)==rw.icon)return p;
    }
    return NULL;
}
static uint8_t *rw_pick(void *menu){
    uint8_t *row=((uint8_t*(*)(void*))(mm_base+0x3da7b0))(menu);
    if(rw.master&&row&&menu==rv_ptr(rw.master+0x260)){
        if(rw.straight==1&&rw_own_row())row=rw_own_row();
        rw_leave();
        if(rw_get(row)==4&&rw.icon&&rv_u16(row+0x2e)==rw.icon)rw_enter(0);
        else if(rw_get(row)==4&&rv_u16(row+0x2e)==158&&rw_muster)rw_enter(1);
    }
    return row;
}
/* The Rush screen has an icon of its own for the rivals. It opens the report,
 * and this goes on to their page as if the player had chosen it. Of the first
 * page and its commands nothing is seen: they get no light until the rivals
 * are there, and those come up with the light the report starts with. Leaving
 * them closes the report. Called with every picture of the report. */
enum { RW_WAITS=11, RW_DEPTH=0xad8, RW_LIGHT=0xa10 };      /* RW_WAITS: the report's step in which it listens to the player */
static void rw_go_straight(int on){rw.straight=on!=0;}
static void rw_light(uint8_t *widget,unsigned light){((void(*)(void*,unsigned))(mm_base+0x2793e0))(widget,light);}
static void rw_dark(uint8_t *master,uint8_t *list,uint8_t *first){
    rw_light(list,0);
    if(first)rw_light(first,0);
    rw_put(master+RW_LIGHT,0);            /* the heading is given this in a moment */
}
static void rw_step(uint8_t *list,unsigned light){
    rw_light(list,light);
    uint8_t *master=rw.master;
    if(!rw.straight||!master||!list||!mm_readable(master,0xaf0)||list!=rv_ptr(master+0x260))return;
    const uint8_t *page=rv_ptr(master+0x238);
    uint8_t *first=rv_ptr(master+0x998);
    if(page&&page!=first)return;
    if(rw.straight==1&&!rw_own_row()){rw.straight=0;return;}
    rw_dark(master,list,first);
    if(rw_get(master+0x248)!=RW_WAITS||master[0x254]||master[0xaec]||!page||page!=rv_ptr(master+0x240))return;
    if(rw.straight==1){
        /* A real press: it also puts the commands away. rw_pick sees to it that it is our row. */
        ((int(*)(void*,unsigned))(mm_base+0x3dd000))(list,(unsigned)(rw_own_row()-(master+0x270))/RW_ROW);
        rw.straight=rw.active?2:0;
        if(rw.straight)rw_dark(master,list,first);
        mm_log(rw.straight?"Warren Report: straight to the rivals.\r\n":"Warren Report: the rivals did not open.\r\n");
        return;
    }
    struct {uint32_t what,zero;uint64_t kind;void *from;} said={0x101c,0,3,list};
    rw.straight=0;
    ((void*(*)(void*,void*))(mm_base+0x428210))(master,&said);
    mm_log("Warren Report: straight out again.\r\n");
}
static int rw_pop(uint8_t *master){
    int result=((int(*)(void*))(mm_base+0x427ee0))(master);
    if(rw.active&&master==rw.master&&rw_get(master+0xad8)>=7)rw_leave();
    return result;
}
/* The player goes back. From the rivals' list, and nothing behind it to go back to: 0 makes the game close the
 * report as it does from the first page. The list keeps its rows until it is gone (rw_destroy). */
static int rw_back(uint8_t *master){
    if(rw.straight!=2||!rw.active||!master||master!=rw.master||!mm_readable(master,0xaf0)||
       rw_get(master+RW_DEPTH)!=6||rv_ptr(master+0x238)!=rw.list)return rw_pop(master);
    void *keys=mm_base+0xce11d0+0xa0*mm_base[0xce03b9];
    ((void(*)(void*,void*,unsigned))(mm_base+0x277f20))(keys,rw.list,0);
    rw.straight=0;
    mm_log("Warren Report: straight out again.\r\n");
    return 0;
}
static void rw_forget_icon(void);
static uintptr_t rw_destroy(uint8_t *list){
    /* Also cover leaving the scene without cancelling from the list. */
    if(rw.active&&list==rw.list)rw_leave();
    rw_forget_icon();
    rw.master=NULL;
    rw.straight=0;
    return ((uintptr_t(*)(void*))(mm_base+0x2756d0))(list);
}
/* A run has no story that would unlock tidings and music: all of them are there
 * (user, 27 December 2026). The game asks once for each entry; the answer 1
 * also notes a song as heard. ctx[0] is the list of conditions it goes through.
 * They count as read, or hundreds of them would be marked as new.
 * Talk as well (user, the same day: "An easter egg where the player can read
 * any of them"). It has 102 places in its list. A few of them belong to two or
 * three entries, of which the story lets one in, and some stories are there more
 * than once: a place shows its last entry that says something new, or stays away.
 * To open an entry of Tidings or Talk can also move the story on (27 of Talk
 * do); that is what a small script of the entry is for. In a run it is left
 * alone, and no entry is marked for what could still be learned from it. */
enum { RW_TIDINGS=2, RW_TALK=4, RW_MUSIC=6, RW_FLAGS=0x33e0, RW_TIDINGS_READ=0xdc0, RW_TALK_READ=0xec0, RW_MUSIC_READ=0xfc0, RW_TALKS=256 };
/* An entry of Talk: its place in the list, and its words (name, text). 0 without. */
static int rw_talk(const uint8_t *root,unsigned row,unsigned *place,const char *say[2]){
    const uint8_t *rows=rv_ptr(root+0xa0+8*RW_TALK),*text=rv_ptr(root+0xe8+8*RW_TALK);
    if(!rows||!text||!mm_readable(rows,16)||!mm_readable(text,16)||row>=rw_get(rows+4)||rw_get(rows+12)<6||rw_get(text+12)<0x20)return 0;
    const uint8_t *r=rows+rw_get(rows+8)+(size_t)rw_get(rows+12)*row;
    if(!mm_readable(r,6))return 0;
    *place=rv_u16(r+4);
    if(!*place||*place>=RW_TALKS)return 0;
    unsigned n=rv_u16(r+2);
    const uint8_t *t=text+rw_get(text+8)+(size_t)rw_get(text+12)*n;
    if(!n||n>=rw_get(text+4)||!mm_readable(t,0x20)||!rv_ptr(t+8)||!rv_ptr(t+0x18))return 0;
    const char *(*words)(void*,const char*,int)=(void*)(mm_base+0x2b95d0);
    say[0]=words(rv_ptr(mm_base+0xce4998),(const char*)rv_ptr(t+8),0);
    say[1]=words(rv_ptr(mm_base+0xce4998),(const char*)rv_ptr(t+0x18),0);
    return say[0]&&say[1]&&say[0][0]&&say[1][0];
}
/* Which entries are shown: one bit each, and how many. Asked once for each time the list is made. */
static unsigned rw_talks(const uint8_t *root,uint32_t *show){
    static struct { const char *say[2]; unsigned place; } all[RW_TALKS];
    static const char *seen[RW_TALKS][2];
    unsigned n=0;
    memset(show,0,RW_TALKS/8);
    for(unsigned row=1;row<RW_TALKS;row++){
        unsigned place=0;
        all[row].place=rw_talk(root,row,&place,all[row].say)?place:0;
    }
    for(unsigned place=1;place<RW_TALKS;place++)for(unsigned row=RW_TALKS-1;row;row--){
        if(all[row].place!=place)continue;
        unsigned i=0;
        while(i<n&&(strcmp(seen[i][0],all[row].say[0])||strcmp(seen[i][1],all[row].say[1])))i++;
        if(i<n)continue;
        memcpy(seen[n++],all[row].say,sizeof *seen);
        show[row/32]|=1u<<(row&31);
        break;
    }
    return n;
}
/* An entry is opened. */
static void rw_opened(void *root,int kind,int row){
    if(rh_sites&&(kind==RW_TIDINGS||kind==RW_TALK))return;
    ((void(*)(void*,int,int))(mm_base+0x489ce0))(root,kind,row);
}
static int rw_learned(void *flags,int which){
    if(rh_sites)return 1;
    return ((int(*)(void*,int))(mm_base+0x2ce0f0))(flags,which);
}
static int rw_unlocked(void *ctx){
    static uint32_t talks[RW_TALKS/32];
    static int32_t went;                 /* where the last answer left off: from there it goes on, or a list begins */
    static unsigned row,said;
    const int32_t from=ctx?(int32_t)rw_get((uint8_t*)ctx+8):0;
    int result=((int(*)(void*))(mm_base+0x359f80))(ctx);
    const uint8_t *root=rh_sites?rw_root():NULL;
    if(!root||!ctx)return result;
    const uint8_t *list=rv_ptr(ctx);
    if(!list)return result;
    if(list==rv_ptr(root+8+8*RW_TALK)){
        if(from!=went||!row){row=0;said=rw_talks(root,talks);}
        went=(int32_t)rw_get((uint8_t*)ctx+8);
        row++;
        if(!said)return result;          /* not the list we know */
        uint8_t *save=((uint8_t*(*)(void))(mm_base+0x2c80e0))();
        if(save)memset(save+RW_FLAGS+RW_TALK_READ/8,0xff,32);
        return row<RW_TALKS&&(talks[row/32]>>(row&31)&1);
    }
    for(unsigned kind=RW_TIDINGS;kind<=RW_MUSIC;kind+=RW_MUSIC-RW_TIDINGS){
        if(list!=rv_ptr(root+8+8*kind))continue;
        uint8_t *save=((uint8_t*(*)(void))(mm_base+0x2c80e0))();
        if(save)memset(save+RW_FLAGS+(kind==RW_MUSIC?RW_MUSIC_READ:RW_TIDINGS_READ)/8,0xff,kind==RW_MUSIC?16:32);
        return 1;
    }
    return result;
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
        rw_short(r+10,rw_plate_key(i));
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
    if((rw_owns(wr)||rw.leaving)&&rw_army)return 0;
    if(rw_owns(wr)||rw.leaving||rw_nobody(wr)){
        unsigned i=rw_owns(wr)?id-RW_FIRST:rw.leaving?rw.row:rh_count;
        return i>=rh_count?0:rh_entries[rh_order[i]].seen==1?0:rh_entries[rh_order[i]].seen==2?2:1;
    }
    return ((unsigned(*)(void*,unsigned))(mm_base+0x489830))(wr,id);
}
static void rw_read(void *wr,unsigned id){
    if(rw_owns(wr)){
        if(!rw_army&&id-RW_FIRST<rh_count)rh_entries[rh_order[id-RW_FIRST]].seen=1;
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
    if(rw.active&&!rw_army&&name&&!strcmp(name,"wr_text_img_title_04")){
        int ok=rw_bind(node,rw_art+RW_BLADE_BYTES);
        mm_log(ok?"Warren Report: bound RIVALS heading.\r\n":
                  "Warren Report: skipped missing heading texture.\r\n");
        return ok;
    }
    if(rw_heading&&rw_heading(node,name))return 1;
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
    unsigned i=rw_plate_row((uint16_t)key);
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
        unsigned i=rw_plate_row((uint16_t)rv_u16(ref-8));
        if(i<rw_total){
            uint8_t (*canvas)[RW_PLATE_BYTES]=rh_canvas[rh_buffer++%2];
            rh_plate_image(canvas[0],rw_art,i,0);
            RwWalk *w=&rw_walk[i];
            w->signature=ref;
            while(!rw_fallen(i)&&w->ready<RW_POSES-1){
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
/* Nobody there: an empty picture. Without one the page keeps the stand-in's. */
static const uint8_t *rw_no_portrait(void){
    enum { SIDE=64, BYTES=80+SIDE*SIDE+48 };
    static _Alignas(16) uint8_t page[BYTES];
    if(!page[0]){
        const uint32_t header[]={0x787462,0x103,SIDE|SIDE<<16,SIDE*4,0x0100000d,0x501,80,255,BYTES,52,1,68,0};
        for(unsigned at=80;at<80+SIDE*SIDE;at+=16)page[at]=0x40;
        memcpy(page+52,"rival_nobody",13);
        memcpy(page,header,sizeof header);
    }
    return page;
}
static const uint8_t *rw_fit_portrait(unsigned key){
    /* Keep both the outgoing and incoming resources available during fades. */
    static _Alignas(16) uint8_t pages[2][RW_FACE_BYTES];
    static unsigned next;
    const uint8_t *src=rh_portrait(key);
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
        unsigned i=rw_plate_row((uint16_t)rv_u16(ref-0x70));
        if(i<rw_total){
            const RhTile *bust=rw_army?NULL:rh_face_for(i);
            const unsigned key=rw_army?rw_body[i].portrait:bust?bust->index:0;
            const uint8_t *page=key?rw_fit_portrait(key):NULL;
            if(!page)page=rw_no_portrait();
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
        if(w->signature&&w->signature+0x68==ref&&rv_u16(w->signature-8)==rw_plate_key(i)){
            if(!w->portrait_ok)return 0;
            break;
        }
        if(w->signature!=ref||rv_u16(ref-8)!=rw_plate_key(i))continue;
        if(rw_fallen(i))break;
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
/* The small picture in front of a name. The game's lists of units show the face of the unit there, cut from its sprite
 * and in its colours, and People a grey head for everybody. Give the rows of ours the faces, out of the same bank, in the
 * box of the class window (rush_box.h). The game draws a list by filling in one row (0x4c1120) and copying its parts to
 * where they are shown; the grey head is the part it never copies. The picture with the box is 72 dots high and shown at
 * 64, a little more than the head has: that is the size of the faces in the class window. */
enum { RW_HEAD=0xa408f408,RW_HEAD_SIDE=56,RW_HEAD_X=27,RW_HEAD_Y=6,RW_HEAD_FACE=64,RW_LIST=0x110,RW_ROWS=0x270 };      /* RW_HEAD: the part's number, 117 */
static int (*rw_maker)(uint8_t *node,const char *name);     /* a face in its box (rush_box.h) */
static uint8_t *rw_head;                                    /* the part, once a face was in it: the story's People get the grey head back */
static void rw_forget_icon(void){rw_head=NULL;}
static int rw_face_name(char *out,size_t size,const RwBody *b){
    const uint8_t *all=rv_ptr(mm_base+0xd68290+0x1c0);
    if(!b->actor||!all||!mm_readable(all,16))return 0;
    const uint8_t *row=((const uint8_t *(*)(const void*,unsigned))(mm_base+0x2d4720))(mm_base+0xd68290,b->actor);
    const char *word=row&&mm_readable(row,8)?(const char*)rv_ptr(row):NULL;
    if(!word||!mm_readable(word,24)||!word[0]||strnlen(word,24)>=24)return 0;
    snprintf(out,size,"com_unit_face_%s_%02u",word,b->colour);
    return 1;
}
/* Size and place of a part, the game's own way. A part in a row is known by its inner half alone: node+8 is that one. */
static void rw_frame(uint8_t *node,float x,float y,float side){
    ((void(*)(void*,float,float))(mm_base+0x269330))(node,x,y);
    ((void(*)(void*,float))(mm_base+0x269440))(node,side);
    ((void(*)(void*,float))(mm_base+0x269400))(node,side);
}
static void rw_little(uint8_t *box,unsigned part,unsigned row,int all){
    void (*copy)(void*,unsigned,unsigned,int)=(void*)(mm_base+0x26a810);
    copy(box,part,row,all);
    uint8_t *list=rw.master&&mm_readable(rw.master,0xae0)?rv_ptr(rw.master+0x9b8):NULL;
    if(!list||!mm_readable(list,0x2bc)||rv_ptr(list+RW_ROWS)!=box)return;
    const RwBody *who=(rw.active||rw.leaving)&&row<rw_total&&row<RH_CAP?rw_body+row:NULL;
    char name[64];
    if(who&&!rw_face_name(name,sizeof name,who))who=NULL;
    if(!who&&!rw_head)return;                                   /* nothing of ours has been here */
    uint8_t *node=((uint8_t*(*)(void*,unsigned))(mm_base+0x266360))(list+RW_LIST,RW_HEAD);
    if(!node||node==mm_base+0xc98880||!mm_readable(node,0xc8)||(rw_head&&rw_head!=node))return;
    uint8_t *image=rv_ptr(node+8);
    if(!image||!mm_readable(image,0x3b8))return;
    void **v=(void**)rv_ptr(image);
    if(!v||((int(*)(void*))v[0x148/8])(image)!=1)return;
    int (*find)(uint8_t*,const char*)=(void*)(mm_base+0x2698b0);
    ((void(*)(void*,int,int))(mm_base+0xe0810))(image,0,0);
    const int face=who&&((rw_maker?rw_maker:find)(node,name)&255);
    if(!face)find(node,"wr_ach_icon_02");
    rw_head=node;
    const float side=face?RW_HEAD_FACE:RW_HEAD_SIDE,x=RW_HEAD_X-(side-RW_HEAD_SIDE)/2,y=RW_HEAD_Y-(side-RW_HEAD_SIDE)/2;
    rw_frame(node,x,y,side);
    copy(box,RW_HEAD,row,-1);
    /* The copy has a place of its own, which copying leaves alone. */
    uint8_t *inner=rv_ptr(box+8),*rows=inner&&mm_readable(inner,0x3d0)?rv_ptr(inner+0x3c0):NULL,*end=rows?rv_ptr(inner+0x3c8):NULL;
    if(!rows||end<rows||row>=(size_t)(end-rows)/16||!mm_readable(rows+16*row,8)||!rv_ptr(rows+16*row))return;
    uint8_t half[0x40]={0},*shown=((uint8_t*(*)(void*,unsigned))(mm_base+0xc5a50))(rv_ptr(rows+16*row),RW_HEAD);
    if(!shown)return;
    rw_point(half+8,shown);
    ((void(*)(void*,float,float))(mm_base+0x269330))(half,x,y);
}
static void rw_install(void){
    static const struct {unsigned site,target;void *handler;} hooks[]={
        {0x42712f,0x3da470,(void*)rw_commands},
        {0x48b95b,0x359f80,(void*)rw_unlocked},{0x4ba105,0x489ce0,(void*)rw_opened},{0x4c51ac,0x2ce0f0,(void*)rw_learned},
        {0x42988c,0x3da7b0,(void*)rw_pick},
        {0x4297c5,0x2793e0,(void*)rw_step},
        {0x42778d,0x427ee0,(void*)rw_back},
        {0x4291e6,0x427ee0,(void*)rw_pop},
        {0x428dde,0x2756d0,(void*)rw_destroy},
        {0x4c0eaf,0x48b540,(void*)rw_populate},
        {0x4c1142,0x489780,(void*)rw_row},
        {0x4c1159,0x489810,(void*)rw_name},
        {0x4c118e,0x489830,(void*)rw_marker},
        {0x4c11da,0x26a810,(void*)rw_little},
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
