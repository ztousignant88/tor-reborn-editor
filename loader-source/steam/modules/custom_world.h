/* Steam 1.0.8. The world command borrows a Training event only while a
 * match is live. Never change the party's world location or travel flags. */
#include "custom_battle.h"
static CoopTexture cv_disc;
static const char cv_help[]="Choose units from your army and battle here.";
static unsigned cv_bar_index,cv_settings_index,cv_launch;
static uint8_t cv_node_info[16],*cv_node_ptr=cv_node_info;
static unsigned cv_location(void) {
    uint8_t *world=rv_ptr(mm_base+0xece930);
    if (!world || !mm_readable(world,0x4750)) return 0;
    uint8_t *party=rv_ptr(world+0x4748);
    if (!party || !mm_readable(party,0x3340)) return 0;
    return vs_u32(party+0x333c);
}
static uint8_t *cv_route(unsigned invocation) {
    uint8_t *p=rv_ptr(mm_base+0xd5c680);
    if (!p || !mm_readable(p,8) || memcmp(p,"PGRS",4)) return NULL;
    unsigned n=vs_u16(p+6);
    if (n>64 || !mm_readable(p,8+44*n)) return NULL;
    for (unsigned i=0;i<n;i++) {
        uint8_t *row=p+8+i*44;
        if (vs_u16(row+6)==invocation && vs_u16(row+16)==539+invocation) return row;
    }
    return NULL;
}
static unsigned cv_event(unsigned node) {
    if (!cv_field(node)) return 0;
    /* No Training event at a wilderness stop. Borrow the Almorica event
     * with that stop's field. The node metadata still names the real stop. */
    return cv_routes[node]?cv_routes[node]:8;
}
static int cv_available(void) {
    unsigned event=cv_event(cv_location());
    return event && cv_route(event) && !vs_is_training();
}
/* The location popup and Shift popup each allocate ten native records.
 * Use direct artwork, name and help so the settings row has no binding
 * to a stock command, especially Return to Title immediately below it. */
static unsigned cv_insert(uint8_t *rows,unsigned n,unsigned at,CoopTexture *tex,
                          uint16_t id,const char *name,const char *help) {
    if (!tex || at>n || n>=10) return n;
    uint8_t *r=rows+at*0x80,*ref=tex->ref;
    memmove(r+0x80,r,(n-at)*0x80);
    memset(r,0,0x80);
    memcpy(r+0x40,&ref,8);memcpy(r+0x48,&name,8);memcpy(r+0x60,&help,8);
    memcpy(r+0x6c,&id,2);r[0x6e]=r[0x7c]=1;
    memset(r+0x50,0xff,6);memset(r+0x70,0xff,2);memset(r+0x74,0xff,4);
    return n+1;
}
static CoopTexture *cv_settings_disc(void) {
    return coop_load_image(&cp_pop.icons[CP_VERSUS-CP_TILES],coop_popup_versus);
}
/* Rush mode adds its row here, after ours. */
static unsigned (*cv_extra_rows)(uint8_t *,unsigned);
static uintptr_t cv_shift_rows(uint8_t *menu,uint8_t *rows,unsigned n,int x,int y,unsigned flags) {
    static const uint16_t stock[]={36,33,273,35,323};
    int match=rows && n==5;
    for (unsigned i=0;match && i<n;i++) match=vs_u16(rows+i*0x80+0x6c)==stock[i];
    if (match)
        n=cv_insert(rows,n,2,cv_settings_disc(),CV_SETTINGS,cp_versus_name,cp_versus_help);
    if (match && cv_extra_rows) n=cv_extra_rows(rows,n);
    return ((uintptr_t (*)(void *,void *,unsigned,int,int,unsigned))COOP_ENGINE(0x3ebcd0))
        (menu,rows,n,x,y,flags);
}
static uintptr_t cv_world_rows(uint8_t *menu,uint8_t *rows,unsigned n,int x,int y,unsigned flags) {
    if (rows && n<=5 && cv_available()) {
        unsigned at=n;
        for (unsigned i=0;i<n;i++) if (vs_u16(rows+0x80*i+0x6c)==109) at=i+1;
        n=cv_insert(rows,n,at,coop_load_image(&cv_disc,cv_btx),CV_MENU,cv_name,cv_help);
    }
    return ((uintptr_t (*)(void *,void *,unsigned,int,int,unsigned))COOP_ENGINE(0x3ebcd0))
        (menu,rows,n,x,y,flags);
}
static uint8_t *cv_bar_row(unsigned at,const uint8_t *model,unsigned cmd,const char *name,const char *help) {
    uint8_t *entry=cv_bar[at];
    memcpy(entry,model,CP_BAR_ROW);
    /* Native painting requires a real command-bank index. Only dispatch
     * exposes the private action, leaving the original record untouched. */
    unsigned id=109;
    memcpy(entry,&cmd,4);memcpy(entry+0x10,&id,4);
    memcpy(entry+0x18,&name,8);memcpy(entry+0x20,&help,8);
    memset(entry+0x38,0,8);
    return entry;
}
static void cv_world_bar(uint8_t *bar,uint8_t *args,int flag) {
    void (*native)(void *,void *,int)=(void *)COOP_ENGINE(0x3da950);
    uint8_t *rows=rv_ptr(args+16);
    unsigned n=vs_u16(args+24);
    cv_world_entry=cv_settings_entry=NULL;
    if (!n || n>9 || !rows || !mm_readable(rows,n*CP_BAR_ROW)) {
        native(bar,args,flag);return;
    }
    unsigned at=n;
    for (unsigned i=0;i<n;i++) {
        unsigned id=vs_u32(rows+i*CP_BAR_ROW);
        if (id==109) {at=i+1;break;}
        if (id==416) {at=i;break;}
    }
    unsigned launch=cv_available()?1:0;
    unsigned settings=n+launch<10;
    unsigned extra=launch+settings;
    for (unsigned i=0;i<n;i++) memcpy(cv_bar[i+(i>=at?extra:0)],rows+i*CP_BAR_ROW,CP_BAR_ROW);
    uint8_t *model=rows+(at?at-1:0)*CP_BAR_ROW;
    if (launch) {
        cv_bar_index=at;
        cv_world_entry=cv_bar_row(at,model,CV_MENU,cv_name,cv_help);
    }
    if (settings) {
        cv_settings_index=at+launch;
        cv_settings_entry=cv_bar_row(cv_settings_index,model,CV_SETTINGS,cp_versus_name,cp_versus_help);
    }
    _Alignas(16) uint8_t copy[0x28];
    memcpy(copy,args,sizeof copy);
    uint8_t *first=cv_bar[0];uint16_t total=(uint16_t)(n+extra);
    memcpy(copy+16,&first,8);memcpy(copy+24,&total,2);memcpy(copy+26,&total,2);
    native(bar,copy,flag);
}
static uint8_t *cv_selected_row(uint8_t *bar) {
    uint8_t *entry=((uint8_t *(*)(void *))COOP_ENGINE(0x3da7b0))(bar);
    if (!entry || (entry!=cv_world_entry && entry!=cv_settings_entry)) return entry;
    static _Alignas(16) uint8_t dispatch[CP_BAR_ROW];
    memcpy(dispatch,entry,CP_BAR_ROW);
    unsigned id=entry==cv_settings_entry?CV_SETTINGS:CV_MENU;
    memcpy(dispatch+0x10,&id,4);
    return dispatch;
}
static void cv_world_icon(uint8_t *bar) {
    if (rv_ptr(bar+0x240)!=cv_bar[0]) return;
    uint8_t *list=rv_ptr(bar+0x2a0),*name=rv_ptr(bar+0x2b8);
    if (!list || !name || !mm_readable(list,0x40)) return;
    for (unsigned i=0;i<2;i++) {
        unsigned index=i?cv_settings_index:cv_bar_index;
        if (!(i?cv_settings_entry:cv_world_entry) || vs_u16(bar+0x248)<=index) continue;
        uint8_t *icon=coop_row_image(list,name,index);
        if (!icon || icon==mm_base+0xc98880 || coop_image_id(icon)==-1) continue;
        CoopTexture *tex=i?cv_settings_disc():coop_load_image(&cv_disc,cv_btx);
        if (tex && coop_image_id(icon)!=tex->id) coop_put_image(icon,tex->id);
    }
}
static void cv_finish(void) {
    if (!cv.stage) return;
    cv_release_extra();
    if (cv_route(cv.invocation)==cv.route && vs_u16(cv.route+2)==cv.map->id)
        mm_write(cv.route+2,&cv.old_map,2);
    if (re_row(RE_STAGES,230,cv.stage)==cv.sheet) {
        mm_write(cv.sheet+0x10,cv.saved+0x10,4);
        mm_write(cv.sheet+0x30,cv.saved+0x30,10);
    }
    AcquireSRWLockExclusive(&coop_lock);
    /* Swallow the outgoing player's held Back, then leave input with
     * Reborn's normal world-map controller and keyboard. */
    if (cv_forming()) coop.drain=coop.connected&(1u<<coop.pad[cv_captain()-1]);
    coop.teams=cv.prior;coop.disabled=cv.prior_disabled;coop.arm_versus=cv.prior_arm;
    coop_reset(0);
    memset(&draft,0,sizeof draft);
    memset(&cv,0,sizeof cv);
    ReleaseSRWLockExclusive(&coop_lock);
    mm_log("Custom Versus: restored Training and multiplayer settings.\r\n");
}
static int cv_prepare(unsigned node) {
    unsigned invocation=cv_event(node);
    if (!invocation || cv.stage || vs_is_training()) return 0;
    uint8_t *route=cv_route(invocation);
    if (!route) return 0;
    unsigned stage=vs_u16(route+16);
    uint8_t *sheet=(uint8_t *)re_row(RE_STAGES,230,stage);
    if (!sheet || sheet[0x22]!=1) return 0;
    const CvArena *map=cv_field(node);
    unsigned armies=coop.custom_free?coop.teams.players:0;
    uint8_t limit=(uint8_t)cv_plan_limit(map,armies);
    if (!limit || (coop.custom_free && !armies)) return 0;
    uint8_t teams[]={limit,0,limit,0},none[10]={0};
    uint16_t old_map=(uint16_t)vs_u16(route+2);
    memcpy(cv.saved,sheet,230);
    if (!mm_write(route+2,&map->id,2) || !mm_write(sheet+0x10,teams,4) || !mm_write(sheet+0x30,none,10)) {
        mm_write(route+2,&old_map,2);mm_write(sheet+0x10,cv.saved+0x10,4);
        mm_write(sheet+0x30,cv.saved+0x30,10);return 0;
    }
    AcquireSRWLockExclusive(&coop_lock);
    cv.map=map;cv.stage=stage;cv.invocation=invocation;cv.node=node;
    cv.route=route;cv.sheet=sheet;cv.old_map=old_map;
    cv.prior=coop.teams;cv.prior_disabled=coop.disabled;cv.prior_arm=coop.arm_versus;
    cv_set_teams(cv.prior,armies);
    if (!armies && !cp_balanced(coop.teams) && !(coop.arm_versus && coop.teams.players==1))
        coop.teams=(CpTeams){2,2};
    coop.disabled=coop.arm_versus=coop.detecting=0;
    coop.drain=coop.connected;coop.gate=(MpGate){0};
    memset(&draft,0,sizeof draft);
    cv.pass=1;coop_dirty();
    ReleaseSRWLockExclusive(&coop_lock);
    char line[144];
    snprintf(line,sizeof line,"Custom Versus: node %u, map %u, stage %u, limit %u. P%u choosing.\r\n",
             node,map->id,stage,map->pair.limit,cv_captain());
    mm_log(line);
    return 1;
}
/* Keep native lifecycle events running while the team sheet owns map
 * input. Let the closing press clear before returning the map cursor. */
static void cv_world_input(uint8_t *ui,uint8_t *event) {
    AcquireSRWLockShared(&coop_lock);
    int held=ui && draft.world==ui;
    ReleaseSRWLockShared(&coop_lock);
    if (!held) ((void (*)(void *,void *))COOP_ENGINE(0x3e59d0))(ui,event);
}
static void cv_world_tick(uint8_t *ui) {
    int resume=0;
    AcquireSRWLockExclusive(&coop_lock);
    int held=ui && draft.world==ui;
    if (held && !draft.open && (!draft.release || !--draft.release)) {
        draft.world=NULL;draft.last_mode=CP_FORM;
        resume=1;
    }
    ReleaseSRWLockExclusive(&coop_lock);
    if (!held) ((void (*)(void *))COOP_ENGINE(0x3e5d50))(ui);
    else if (resume && ui==rv_ptr(mm_base+0xf2eef8)) {
        /* Same refresh as leaving the map's Options dialog. */
        void *bar=rv_ptr(ui+0x240);
        if (bar) ((void (*)(void *))COOP_ENGINE(0x3dc840))(bar);
        ((void (*)(unsigned))COOP_ENGINE(0x2ea490))(0);
        if (rv_ptr(mm_base+0xf31f00)) ((void (*)(void *,int))COOP_ENGINE(0x3e3570))(ui,1);
    }
}
/* BattleCapacity owns the two system-command calls. Chain behind its
 * suspend guard only after the entire Custom Versus HUD is ready. */
extern void bc31_bind_suspend_command(void *(*get_context)(void),void (*dispatch)(void *,int));
static void cv_select(void *menu,int id) {
    uint8_t *ui=menu;
    void (*native)(void *,int)=(void *)COOP_ENGINE(0x3e3700);
    if (id==CV_SETTINGS) {
        if (!ui || ui!=rv_ptr(mm_base+0xf2eef8)) return;
        if (cv.stage) cv_finish();
        AcquireSRWLockExclusive(&coop_lock);
        if (!draft.world) {
            memset(&draft,0,sizeof draft);
            draft.world=ui;draft.last_mode=CP_WORLD;
            draft.mouse_mode=vs_u16(mm_base+0xce1a38)==2;
            coop.drain=coop.connected;coop.detecting=0;
            cp_open_teams(coop.arm_versus);
            mm_log("Versus Settings: opened from the world map.\r\n");
        }
        ReleaseSRWLockExclusive(&coop_lock);
        return;
    }
    if (id!=CV_MENU) {
        if (cv.stage) cv_finish();
        native(ui,id);return;
    }
    if (cv.stage) cv_finish();
    if (!cv_prepare(cv_location())) {
        mm_log("Custom Versus: no verified battlefield here.\r\n");return;
    }
    cv_launch=1;
    native(ui,109);
    cv_launch=0;
}
static int cv_lookup(void *bank,int kind,int index) {
    if (!cv_launch) return ((int (*)(void *,int,int))COOP_ENGINE(0x359e20))(bank,kind,index);
    uint16_t value=(uint16_t)cv.invocation;
    memcpy(mm_base+0xd51e78,&value,2);
    return 1;
}
static uint8_t **cv_node(unsigned id) {
    uint8_t **result=((uint8_t **(*)(unsigned))COOP_ENGINE(0x3e3f80))(id);
    if (!cv_launch || (result && *result)) return result;
    memset(cv_node_info,0,sizeof cv_node_info);
    cv_node_info[0]=cv_node_info[2]=(uint8_t)cv.node;
    return &cv_node_ptr;
}
static void cv_watch(void) {
    AcquireSRWLockExclusive(&coop_lock);
    if (draft.world && draft.world!=rv_ptr(mm_base+0xf2eef8)) memset(&draft,0,sizeof draft);
    ReleaseSRWLockExclusive(&coop_lock);
    if (!cv.stage || cv_launch) return;
    uint8_t *formation=rv_ptr(mm_base+0xf335d0);
    if (formation && cv.stage==coop_stage()) cv.seen=1;
    /* Formation result 4 is a confirmed retreat. Result 3 launches the
     * match and 7 scouts the map. The world UI can retain the previous
     * formation object until the next scene change. */
    if (cv_forming() && cv.seen &&
        ((formation && mm_readable(formation,0x9d9) && formation[0x9d8]==4) ||
         (!formation && !cv.confirmed))) {
        mm_log("Custom Versus: formation cancelled, released team controls.\r\n");
        cv_finish();
        return;
    }
    uint8_t *ui=rv_ptr(mm_base+0xf2eef8);
    if ((cv.seen || cv.started) && ui && mm_readable(ui,0x1069) && ui[0x1065]==10 &&
        ui[0x1066]==1 && ui[0x1067]==1 && !ui[0x1068] && !formation && (cv.started || !cv.confirmed)) cv_finish();
    else if (cv.seen && coop_stage() && coop_stage()!=cv.stage) cv_finish();
}

#define CV_CALLS(X) \
    X(0x2f71cf,0x3c4a10,cv_relation) \
    X(0x36047b,0x3c4a10,cv_relation) \
    X(0x361a8c,0x3c4a10,cv_relation) \
    X(0x361b5c,0x3c4a10,cv_relation) \
    X(0x361ccc,0x3c4a10,cv_relation) \
    X(0x362dab,0x3c4a10,cv_relation) \
    X(0x362e0b,0x3c4a10,cv_relation) \
    X(0x3630ab,0x3c4a10,cv_relation) \
    X(0x3c4fbf,0x3c4a10,cv_relation) \
    X(0x3ca91e,0x3c4a10,cv_relation) \
    X(0x3cabf3,0x3c4a10,cv_relation) \
    X(0x3cac7c,0x3c4a10,cv_relation) \
    X(0x3cad54,0x3c4a10,cv_relation) \
    X(0x3cb06f,0x3c4a10,cv_relation) \
    X(0x3cb0ad,0x3c4a10,cv_relation) \
    X(0x3cb17a,0x3c4a10,cv_relation) \
    X(0x3cb1fd,0x3c4a10,cv_relation) \
    X(0x3cb29d,0x3c4a10,cv_relation) \
    X(0x3cb33d,0x3c4a10,cv_relation) \
    X(0x3cb3fa,0x3c4a10,cv_relation) \
    X(0x3cb4b9,0x3c4a10,cv_relation) \
    X(0x3cb651,0x3c4a10,cv_relation) \
    X(0x3cb6e1,0x3c4a10,cv_relation) \
    X(0x3cb771,0x3c4a10,cv_relation) \
    X(0x3cb821,0x3c4a10,cv_relation) \
    X(0x3cb8dd,0x3c4a10,cv_relation) \
    X(0x3cb971,0x3c4a10,cv_relation) \
    X(0x3cba1d,0x3c4a10,cv_relation) \
    X(0x3cbb7d,0x3c4a10,cv_relation) \
    X(0x3cbc0d,0x3c4a10,cv_relation) \
    X(0x3cbcbd,0x3c4a10,cv_relation) \
    X(0x3cbd4d,0x3c4a10,cv_relation) \
    X(0x3cbe0d,0x3c4a10,cv_relation) \
    X(0x3cbe9d,0x3c4a10,cv_relation) \
    X(0x3cbf4d,0x3c4a10,cv_relation) \
    X(0x3cbffd,0x3c4a10,cv_relation) \
    X(0x3cc08d,0x3c4a10,cv_relation) \
    X(0x3cc147,0x3c4a10,cv_relation) \
    X(0x3cc1ef,0x3c4a10,cv_relation) \
    X(0x3cc28f,0x3c4a10,cv_relation) \
    X(0x3cc5bb,0x3c4a10,cv_relation) \
    X(0x3cc64b,0x3c4a10,cv_relation) \
    X(0x33f123,0x362e30,cv_defeat) \
    X(0x366d1e,0x362e30,cv_defeat) \
    X(0x36833d,0x362e30,cv_defeat) \
    X(0x36cdb0,0x362e30,cv_defeat) \
    X(0x3b2d8e,0x362e30,cv_defeat) \
    X(0x3b4bd7,0x362e30,cv_defeat) \
    X(0x363106,0x3753d0,cv_opposition_count) \
    X(0x368379,0x3753d0,cv_opposition_count) \
    X(0x36cdec,0x3753d0,cv_opposition_count) \
    X(0x367ab7,0x2ea9e0,cv_result_loss) \
    X(0x367af6,0x2eaba0,cv_result_win) \
    X(0x2f0290,0x2f02b0,cv_scene_end) \
    X(0x494827,0x4f5ac0,cv_objectives) \
    X(0x49575d,0x4f87a0,cv_objectives_done) \
    X(0x48c74b,0x3ebcd0,cv_world_rows) \
    X(0x48c4c9,0x3ebcd0,cv_shift_rows) \
    X(0x3e4f2b,0x3da950,cv_world_bar) \
    X(0x3e5615,0x3e5d50,cv_world_tick) \
    X(0x3e590a,0x3e59d0,cv_world_input) \
    X(0x3e58ee,0x3da7b0,cv_selected_row) \
    X(0x3e399c,0x359e20,cv_lookup) \
    X(0x3e39bd,0x3e3f80,cv_node) \
    X(0x49317c,0x4950a0,cv_preset) \
    X(0x491d3a,0x4950a0,cv_preset) \
    X(0x492e4a,0x4950a0,cv_preset) \
    X(0x49197c,0x280320,cv_filter) \
    X(0x492085,0x4919c0,cv_confirm) \
    X(0x496016,0x4919c0,cv_confirm) \
    X(0x49209c,0x4951e0,cv_commit) \
    X(0x496026,0x4951e0,cv_commit) \
    X(0x491d22,0x4951e0,cv_commit) \
    X(0x49203f,0x4951e0,cv_commit) \
    X(0x4920e2,0x4951e0,cv_commit) \
    X(0x492141,0x4951e0,cv_commit) \
    X(0x492281,0x4951e0,cv_commit) \
    X(0x492e32,0x4951e0,cv_commit) \
    X(0x496076,0x4951e0,cv_commit) \
    X(0x4960d0,0x4951e0,cv_commit) \
    X(0x2efa5c,0x2f02b0,cv_scene) \
    X(0x2f0966,0x2f0ca0,cv_opponents)
