/* Deployment events are delivered to the original board before we read it.
 * Cache numbers only for Present. Never follow a game pointer from Present. */
typedef uintptr_t (*CoopBoardEvent)(uint8_t *,uint8_t *);
static CoopBoardEvent coop_board_native;
typedef struct {
    uint8_t *cell,*ch;
    unsigned square,owner,ai,held,army;
    uint64_t id;
} CoopCell;

#include "coop_menus.h"

static void coop_paint_cell(CoopCell *c,unsigned layer,int native_visible) {
    uint8_t *node=((uint8_t *(*)(void *,unsigned))COOP_ENGINE(0x266360))(c->cell+0x110,0x424e4407);
    if (!node || node==mm_base+0xc98880 || !mm_readable(node,0x40)) return;
    uint8_t *img=rv_ptr(node+8);
    int id=coop_image_id(img);
    if (id==-1) return;
    typedef void (*Visible)(void *,uint8_t,uint8_t);
    CoopTexture *tex=layer<COOP_ART_COUNT ? coop_texture(c->owner,layer):NULL;
    if (tex) {
        if (id!=tex->id) coop_put_image(img,tex->id);
        (*(Visible **)node)[1](node,1,1);
    } else if (coop_owns_image(id,COOP_HOVER)||coop_owns_image(id,COOP_HELD)) {
        ((void (*)(void *,const char *))COOP_ENGINE(0x264730))(node,
            c->cell[0x360]?"at_org_panel_0":"at_org_panel_2");
        (*(Visible **)node)[1](node,(uint8_t)native_visible,1);
    }
}
static void coop_form_end(void) {
    AcquireSRWLockExclusive(&coop_lock);
    if (draft.open) coop.detecting=0;
    draft.native_popup=draft.release=draft.open=draft.focus=draft.view.tick=0;
    draft.take=(CoopFormPick){0};
    draft.apply_tiles=0;
    draft.panel=NULL;
    ReleaseSRWLockExclusive(&coop_lock);
}
/* Move overrides by army entry when two units trade places, independent
 * of the current battle party number, level, or list sort. */
static void coop_reconcile(CoopCell *cells,unsigned stage,const void *board) {
    if (draft.stage!=stage || draft.board!=board) {
        memset(&draft,0,sizeof draft);
        draft.stage=stage;
        draft.board=board;
        if (coop.arm_versus && !coop.disabled) {
            draft.versus=1;
            coop.arm_versus=0;
            coop_dirty();
        }
    }
    unsigned keep[MP_SQUARES]={0},team_pick[MP_SQUARES]={0};
    uint8_t cleared_ai[MP_SQUARES]={0};
    /* Dragging can remove the source from its cell before the destination
     * receives it. Keep only explicit assignments from this same board. */
    for (unsigned j=0;j<MP_SQUARES;++j) {
        if (!draft.choices[j].player && !draft.choices[j].versus_player && !draft.choices[j].cleared_ai) continue;
        unsigned slot=MP_SQUARES;
        for (unsigned k=0;k<MP_SQUARES;++k) {
            if (draft.lifted[k].ch==draft.choices[j].ch) {slot=k;break;}
            if (slot==MP_SQUARES && !draft.lifted[k].player && !draft.lifted[k].versus_player && !draft.lifted[k].cleared_ai) slot=k;
        }
        if (slot==MP_SQUARES) {
            for (unsigned k=0;k<MP_SQUARES;++k) {
                int present=0;
                for (unsigned i=0;i<MP_SQUARES;++i)
                    present|=cells[i].ch==draft.lifted[k].ch;
                if (!present) {slot=k;break;}
            }
        }
        if (slot<MP_SQUARES) draft.lifted[slot]=draft.choices[j];
    }
    for (unsigned i=0;i<MP_SQUARES;++i) {
        CoopCell *c=&cells[i];
        if (!c->ch) continue;
        for (unsigned j=0;j<MP_SQUARES;++j)
            if (draft.lifted[j].ch==c->ch && draft.lifted[j].id==c->id) {
                keep[i]=draft.lifted[j].player;
                team_pick[i]=draft.lifted[j].versus_player;
                if (!c->ai) cleared_ai[i]=draft.lifted[j].cleared_ai;
            }
    }
    /* Commit the confirmed tile split once, on the live board. Recheck
     * each occupant against the formation on which Apply was pressed. */
    int apply=draft.apply_tiles && !coop.disabled;
    draft.apply_tiles=0;
    unsigned switched=0;
    for (unsigned i=0;i<MP_SQUARES;++i) {
        CoopCell *c=&cells[i];
        if (apply && coop_assignable(c->ch) && c->ch[0xa0] &&
            draft.choices[i].ch==c->ch && draft.choices[i].id==c->id) {
            cleared_ai[i]=c->ch[0xa0];
            c->ch[0xa0]=0;
            c->ai=0;
            ++switched;
        }
        draft.choices[i].ch=c->ch;
        draft.choices[i].id=draft.id[i]=c->id;
        draft.choices[i].player=keep[i];
        draft.choices[i].versus_player=team_pick[i];
        draft.choices[i].cleared_ai=cleared_ai[i];
        draft.owner[i]=c->ai?0:keep[i];
        if (draft.versus && !coop.disabled && !c->ai && coop_assignable(c->ch)) {
            unsigned mask=cp_mask(coop.teams,1);
            c->owner=cp_member(mask,team_pick[i])?team_pick[i]:cp_nth(mask,i);
        }
        else if (c->ch && !c->ai && !coop.disabled)
            c->owner=keep[i]?keep[i]:(unsigned)mp_tile(i+1,coop.players,coop.rotation);
    }
    if (apply) {
        char line[96];
        snprintf(line,sizeof line,"Co-op: assigned by tile for %u players. Cleared AI on %u units.\r\n",coop.players,switched);
        mm_log(line);
    }
}
/* The formation manager owns storage for eight commands. Supply an
 * independent ninth record at creation, before the engine builds row
 * clones, help, shortcuts and navigation. Never overrun the manager. */
enum { CP_BAR_ROW=0x70, CP_SIDEBAR_ID=0x43504d50 };
static struct {
    _Alignas(16) uint8_t rows[9][CP_BAR_ROW];
    unsigned count,index,retreat,hint,ticks;
} cp_bar;
static CoopMenuEvent cp_native_bar;
static CoopTexture cp_disc;
static const char cp_bar_name[]="Multiplayer";
static const char cp_bar_help[]="Assign units and controllers or play Versus.";
static const char cp_versus_name[]="Settings";
#ifdef CUSTOM_VERSUS
static void cv_world_icon(uint8_t *bar);
static _Alignas(16) uint8_t cv_bar[10][CP_BAR_ROW];
static const uint8_t *cv_world_entry,*cv_settings_entry;
static const char cv_name[]="Versus";
#endif
static void *cp_sidebar_build(uint8_t *args) {
    void *(*native)(uint8_t *)=(void *)COOP_ENGINE(0x3da470);
    uint8_t *master=rv_ptr(args+8),*rows=rv_ptr(args+16);
    unsigned n=vs_u16(args+24);
    if (!cp_native_bar || !coop_stage() || !master || rows!=master+0x5d0 ||
        !n || n>8 || n!=vs_u16(args+26) || !mm_readable(rows,n*CP_BAR_ROW) ||
        vs_u32(rows)!=116) return native(args);
    unsigned slot=0;
    for (unsigned i=1;i<n;i++) if (vs_u32(rows+i*CP_BAR_ROW)==565) slot=i+1;
    /* A shortened story rail can omit AI. Anchor after Scout when
     * available, otherwise after To Battle. */
    if (!slot) slot=n>=2 && vs_u32(rows+CP_BAR_ROW)==117 ? 2:1;
    memset(&cp_bar,0,sizeof cp_bar);
    cp_bar.index=slot;
    cp_bar.count=n+1;
    for (unsigned i=0;i<n;i++) {
        unsigned to=i+(i>=slot);
        memcpy(cp_bar.rows[to],rows+i*CP_BAR_ROW,CP_BAR_ROW);
        if (vs_u32(cp_bar.rows[to])==429) cp_bar.retreat=to;
    }
    uint8_t *entry=cp_bar.rows[slot];
    memcpy(entry,cp_bar.rows[slot-1],CP_BAR_ROW);
    /* Keep a valid command-bank index for native layout queries.
     * The private action ID can never dispatch Disband or Retreat. */
    unsigned id=CP_SIDEBAR_ID;
    memcpy(entry,&id,4);
    const char *name=cp_bar_name,*help=cp_bar_help;
    memcpy(entry+0x18,&name,8);memcpy(entry+0x20,&help,8);
    memset(entry+0x38,0,8);
    uint16_t count=(uint16_t)(n+1);
    uint8_t *first=cp_bar.rows[0];
    memcpy(args+16,&first,8);
    memcpy(args+24,&count,2);memcpy(args+26,&count,2);
    mm_log("Co-op: native formation menu created with Multiplayer.\r\n");
    return native(args);
}
static const char *cp_sidebar_label(void *bank,const void *text,unsigned flags,const void *entry) {
#ifdef CUSTOM_VERSUS
    if (entry && entry==cv_world_entry) return cv_name;
    if (entry && entry==cv_settings_entry) return cp_versus_name;
#endif
    if (cp_bar.count && entry==cp_bar.rows[cp_bar.index]) return cp_bar_name;
    return ((const char *(*)(void *,const void *,unsigned))COOP_ENGINE(0x2b95d0))(bank,text,flags);
}
static int cp_is_bar(uint8_t *bar) {
    return cp_bar.count && bar && rv_ptr(bar+0x240)==cp_bar.rows[0] &&
        vs_u16(bar+0x248)==cp_bar.count && !bar[0x251];
}
/* Borrow exactly the popup factory used by the formation sidebar's
 * Options command. Its records are separate from the sidebar's
 * 0x70-byte records. The native window owns the cloned list, texture
 * references, cursor style, tooltip, sounds, cancel and close transition. */
enum { CP_POP_FIRST=0x7110 };
static struct {
    _Alignas(16) uint8_t rows[CP_MENU_ROWS][0x80];
    CoopTexture icons[CP_MENU_ROWS];
} cp_pop;
static const char *cp_tiles_help(unsigned versus,unsigned pass) {
    if (pass) return "Reset assignments by tile for this army only.";
    if (versus) return "Return to co-op and assign deployed allies by tile. This clears AI and individual assignments.";
    return "Assign deployed allies by tile. This turns off AI and clears individual assignments.";
}
static const char cp_versus_help[]="Change multiplayer settings, including the number of players and team assignments.";
static int cp_popup_rows(unsigned versus,unsigned pass) {
    static const uint8_t *const art[]={coop_popup_tiles,coop_popup_pads,coop_popup_versus};
    const char *const name[]={versus && !pass?"Co-op by Tile":"Assign by Tile","Assign Controllers",cp_versus_name};
    const char *const help[]={cp_tiles_help(versus,pass),"Choose which controller each player uses.",cp_versus_help};
    for (unsigned i=0;i<CP_MENU_ROWS;i++) {
        CoopTexture *tex=coop_load_image(&cp_pop.icons[i],art[i]);
        if (!tex) return 0;
        uint8_t *r=cp_pop.rows[i];
        memset(r,0,0x80);
        /* Raw texture, direct label and help. No command-bank, item or
         * shortcut lookup for a private command. */
        uint8_t *ref=tex->ref;
        uint16_t id=CP_POP_FIRST+i;
        memcpy(r+0x40,&ref,8);memcpy(r+0x48,&name[i],8);
        memset(r+0x50,0xff,6);memcpy(r+0x60,&help[i],8);
        memcpy(r+0x6c,&id,2);r[0x6e]=r[0x7c]=1;
        memset(r+0x70,0xff,2);memset(r+0x74,0xff,4);
    }
    return 1;
}
static uint8_t *cp_popup_object(uint8_t *mgr) {
    uint8_t *p=rv_ptr(mgr+0xa38);
    return p && mm_readable(p,0x3a0) && rv_ptr(p)==mm_base+0x68ed78 ? p:NULL;
}
static int cp_popup_bound(uint8_t *p,uint8_t *mgr) {
    return p && rv_ptr(p+0x318)==p+0x2e0 && rv_ptr(p+0x2e0)==mm_base+0x6965b0 &&
        rv_ptr(p+0x2f8)==mgr;
}
typedef void (*CpSelect)(uint8_t *,uint16_t);
static void cp_popup_choice(uint8_t *mgr,uint16_t id) {
    uint8_t *p=cp_popup_object(mgr);
    if (!cp_popup_bound(p,mgr)) return;
    if (id<CP_POP_FIRST || id>=CP_POP_FIRST+CP_MENU_ROWS) {
        ((CpSelect)COOP_ENGINE(0x491b30))(mgr,id);
        return;
    }
    unsigned row=id-CP_POP_FIRST;
    AcquireSRWLockExclusive(&coop_lock);
    int ours=draft.native_popup && draft.open==1 && draft.board==rv_ptr(mgr+0x5c0);
    if (ours) {
        draft.view.tick=GetTickCount();
        draft.row=row;
        draft.native_popup=0;
        if (row) draft.mouse_mode=vs_u16(mm_base+0xce1a38)==2;
        coop_action(CP_TILES+row);
        draft.release=2;
    }
    ReleaseSRWLockExclusive(&coop_lock);
    /* Every private row leaves the native popup, including Assign by Tile. */
    ((CpSelect)COOP_ENGINE(0x491b30))(mgr,id);
    if (ours) ((void (*)(void *))COOP_ENGINE(0x491780))(mgr);
}
static int cp_open_popup(uint8_t *bar) {
    uint8_t *mgr=rv_ptr(mm_base+0xf335d0);
    if (!mgr || !mm_readable(mgr,0xa40) || rv_ptr(mgr+0x5c8)!=bar ||
        rv_ptr(mm_base+0x68ed90)!=mm_base+0x3e8610 ||
        rv_ptr(mm_base+0x6965c0)!=mm_base+0x309330) return 0;
    uint8_t *p=cp_popup_object(mgr);
    if (rv_ptr(mgr+0xa38) && (!p || p[0x28d]!=0xff)) return 0;
    AcquireSRWLockShared(&coop_lock);
    unsigned pass=cv_forming()?cv.pass:0,versus=draft.versus;
    int ready=draft.open==1 && !draft.native_popup && draft.board==rv_ptr(mgr+0x5c0);
    ReleaseSRWLockShared(&coop_lock);
    if (!ready || !cp_popup_rows(versus,pass)) return 0;
    /* 3DCA90 computes the same side as Options. F10 can be invoked with
     * no sidebar selection so anchor Y from the actual controller disc. */
    float at[2]={CP_X,CP_Y+8};
    int x,y;
    ((void (*)(void *,float *))COOP_ENGINE(0x3dca90))(bar,at);
    if (cp_position(rv_ptr(bar+0x2a0),0xac40252b,cp_bar.index,&x,&y))
        at[1]=(float)y+40;
    else at[1]=124+40+(cp_bar.count==9?CP_PITCH:74)*cp_bar.index;
    if (!(at[0]>=64 && at[0]<400)) at[0]=CP_X;
    ((void (*)(void *,void *,unsigned,const float *))COOP_ENGINE(0x493890))(mgr,cp_pop.rows,CP_MENU_ROWS,at);
    p=cp_popup_object(mgr);
    /* This specific in-place delegate is recreated on every call to
     * 493890, including the next time the player opens normal Options. */
    if (!cp_popup_bound(p,mgr) || rv_ptr(p+0x2e8)!=mm_base+0x491b30) {
        if (p) ((void (*)(void *,int))COOP_ENGINE(0x3e9ad0))(p,0);
        return 0;
    }
    CpSelect select=cp_popup_choice;
    memcpy(p+0x2e8,&select,8);
    /* Replicate the sidebar's result-2 finish. Hide the floating label
     * and leave exactly one lit command behind the native child. */
    if (vs_u16(bar+0x326)==cp_bar.index) {
        void *list=rv_ptr(bar+0x2a0);
        unsigned group=vs_u32(bar+0x2d8);
        ((void (*)(void *))COOP_ENGINE(0x3dc730))(bar);
        ((void (*)(void *,unsigned,int))COOP_ENGINE(0x266a90))(list,group,-1);
        ((void (*)(void *,unsigned,int))COOP_ENGINE(0x267280))(list,group,cp_bar.index);
    }
    AcquireSRWLockExclusive(&coop_lock);
    draft.native_popup=1;draft.button=0;
    ReleaseSRWLockExclusive(&coop_lock);
    coop_hud_skip(16,"Co-op: Multiplayer uses the native formation popup.\r\n");
    return 1;
}
static void cp_popup_tick(uint8_t *bar) {
    AcquireSRWLockShared(&coop_lock);
    int active=draft.native_popup;
    int start=!active && draft.open==1 && !draft.release && draft.board && cp_context()==CP_FORM;
    ReleaseSRWLockShared(&coop_lock);
    if (start) {cp_open_popup(bar);return;}
    if (!active) return;
    uint8_t *mgr=rv_ptr(mm_base+0xf335d0);
    uint8_t *p=mgr && mm_readable(mgr,0xa40) && rv_ptr(mgr+0x5c8)==bar ? cp_popup_object(mgr):NULL;
    int live=cp_popup_bound(p,mgr) && rv_ptr(p+0x2e8)==(uint8_t *)cp_popup_choice && p[0x28d]<3;
    int row=-1;
    if (live && rv_ptr(p+0x230))
        row=((int (*)(void *))COOP_ENGINE(0x27e9b0))(rv_ptr(p+0x230));
    AcquireSRWLockExclusive(&coop_lock);
    if (!live) {
        cp_close();draft.release=2;
    } else {
        draft.row=(unsigned)row<CP_MENU_ROWS?(unsigned)row:CP_MENU_ROWS;
        draft.view.tick=GetTickCount();
    }
    ReleaseSRWLockExclusive(&coop_lock);
}
static int cp_sidebar_confirm(uint8_t *bar,int row) {
    if (cp_is_bar(bar)) {
        AcquireSRWLockExclusive(&coop_lock);
        int busy=draft.open || draft.release || (cv_forming() && cv.objective);
        int ours=(unsigned)row==cp_bar.index;
        if (!busy && ours && coop_stage()) {
            if (coop.disabled) {coop.disabled=0;coop_dirty();}
            draft.view.tick=GetTickCount();
            coop_action(CP_BUTTON);
        }
        ReleaseSRWLockExclusive(&coop_lock);
        if (!busy && ours) {
            int opened=cp_open_popup(bar);
            if (vs_u16(mm_base+0xce1a38)==2)
                mm_log(opened?"Co-op: mouse opened Multiplayer.\r\n":"Co-op: mouse requested Multiplayer, waiting for popup.\r\n");
            if (!opened) ((void (*)(unsigned,unsigned,float))COOP_ENGINE(0x2889a0))(2,0,1.f);
        }
        if (busy || ours) return 2;
    }
    return ((int (*)(void *,int))COOP_ENGINE(0x3dd000))(bar,row);
}
static void cp_sidebar_layout(uint8_t *bar) {
    uint8_t *list=rv_ptr(bar+0x2a0);
    if (!list || !mm_readable(list,0x40)) return;
    uint8_t *img=rv_ptr(list+8);
    if(!img || !mm_readable(img,0x3d0)) return;
    uint8_t *first=rv_ptr(img+0x3c0);
    uintptr_t last=(uintptr_t)rv_ptr(img+0x3c8);
    unsigned n=cp_bar.count;
    if (!first || last<(uintptr_t)first || last-(uintptr_t)first<16*n ||
        !mm_readable(first,16*n)) return;
    for (unsigned i=0;i<n;i++) {
        uint8_t *row=rv_ptr(first+16*i);
        if (!row || !mm_readable(row,0x1fd)) return;
    }
    /* Keep the list at its stock X and leave every command in index
     * order. The cursor hit test and child-menu anchor use the navigation
     * pitch separately from the row clones. Leave shorter rails alone. */
    if (n==9) {
        uint8_t *nav=rv_ptr(bar+0x298);
        if (!nav || !mm_readable(nav,0x86)) return;
        unsigned pitch=vs_u16(nav+0x84);
        if (pitch!=74 && pitch!=CP_PITCH) return;
        uint16_t step=CP_PITCH;
        memcpy(nav+0x84,&step,2);
        for (unsigned i=0;i<n;i++)
            ((void (*)(void *,int,float,float))COOP_ENGINE(0x268880))(list,i,0.f,(CP_PITCH-74.f)*i);
    }
    uint8_t *icon=coop_row_image(list,rv_ptr(bar+0x2b8),cp_bar.index);
    if (!icon || icon==mm_base+0xc98880) return;
    int old=coop_image_id(icon);
    if (old==-1) {
        coop_hud_skip(15,"Co-op: sidebar controller image not ready.\r\n");
        return;
    }
    CoopTexture *tex=coop_load_image(&cp_disc,coop_disc_btx);
    if (tex && old!=tex->id) coop_put_image(icon,tex->id);
    if (tex) coop_hud_skip(14,"Co-op: native controller disc bound.\r\n");
}
static uintptr_t cp_sidebar_event(uint8_t *bar,uint8_t *event) {
    unsigned action=vs_u32(event);
#ifdef CUSTOM_VERSUS
    if ((action==4 || action==13 || (action>=15 && action<=18) || action==25) &&
        rv_ptr(bar+0x240)==cv_bar[0]) {
        AcquireSRWLockShared(&coop_lock);
        int held=draft.world!=NULL;
        ReleaseSRWLockShared(&coop_lock);
        if (held) return 0;
    }
#endif
    if (action!=1 && cp_is_bar(bar) && (action==13 || action==15 || action==16 ||
        action==17 || action==18 || action==25)) {
        AcquireSRWLockShared(&coop_lock);
        int held=!draft.native_popup && (draft.open || draft.release) && draft.board && cp_context()==CP_FORM;
        ReleaseSRWLockShared(&coop_lock);
        if (held) return 0;
    }
    uintptr_t result=cp_native_bar(bar,event);
#ifdef CUSTOM_VERSUS
    if (action==4 && (cv_world_entry || cv_settings_entry)) cv_world_icon(bar);
#endif
    if ((action==1 || action==4) && cp_is_bar(bar)) {
        cp_sidebar_layout(bar);
        if (action==4) {
            cp_popup_tick(bar);
            if (cp_bar.ticks<180 && ++cp_bar.ticks%60==0) {
                int x=0,y=0,rx=0,ry=0,mx=0,my=0;
                uint8_t *list=rv_ptr(bar+0x2a0);
                cp_position(list,0xac40252b,0,&x,&y);
                cp_position(list,0xac40252b,cp_bar.index,&mx,&my);
                if (cp_bar.retreat) cp_position(list,0xac40252b,cp_bar.retreat,&rx,&ry);
                char info[144];
                snprintf(info,sizeof info,"Co-op: sidebar %u commands. Esc %d,%d, Multiplayer %d,%d, Retreat %d,%d.\r\n",cp_bar.count,x,y,mx,my,rx,ry);
                mm_log(info);
            }
            AcquireSRWLockShared(&coop_lock);
            const char *tiles=cp_tiles_help(draft.versus,cv_forming()?cv.pass:0);
            unsigned hint=!draft.native_popup && draft.open && draft.board && cp_context()==CP_FORM ?
                (draft.open==CP_TEAMS?CP_MENU_ROWS:draft.open==2?CP_MENU_ROWS+1:1+draft.row):0;
            ReleaseSRWLockShared(&coop_lock);
            if (hint!=cp_bar.hint && hint<=CP_MENU_ROWS+1) {
                const char *const help[]={cp_bar_help,tiles,
                    "Choose which controller each player uses.",
                    cp_versus_help,
                    "Choose a gamepad for each player, then select Apply."};
                ((uintptr_t (*)(void *,unsigned,const char *,int,uint8_t))COOP_ENGINE(0x2ea9e0))
                    (bar,0,help[hint],-1,1);
                cp_bar.hint=hint;
            }
        }
    }
    return result;
}
static void coop_formation(uint8_t *board) {
    unsigned stage=coop_stage();
    if (!stage || !coop_hud_live || board[0x2f5]) {
        if (!stage) coop_hud_skip(3,"Co-op: no playable stage. Native display.\r\n");
        coop_form_end();
        return;
    }
    unsigned mode=board[0x2f0];
    if (mode==14 || (mode>=8 && mode<=12)) mode=board[0x2f1];
    unsigned hover=(mode==2 || mode==3 || mode==21) ?
        mp_square(vs_u16(board+0x238),vs_u16(board+0x23a)):0;
    unsigned held=(mode==3 || mode==4) ?
        mp_square(vs_u16(board+0x23c),vs_u16(board+0x23e)):0;
    CoopCell cells[MP_SQUARES]={0};
    for (unsigned i=0;i<MP_SQUARES;++i) {
        uint8_t *cell=rv_ptr(board+0x258+8*i);
        if (!cell || !mm_readable(cell,0x361)) return;
        unsigned sq=mp_square(cell[0x348],cell[0x349]);
        if (!sq || cells[sq-1].cell) {
            coop_hud_skip(4,"Co-op: unexpected deployment coordinates. Skipping board.\r\n");
            return;
        }
        CoopCell *c=&cells[sq-1];
        c->cell=cell;c->square=sq;
        uint8_t *rec=rv_ptr(cell+0x230);
        if (!rec || !mm_readable(rec,0xf3)) continue;
        uint8_t *ch=rv_ptr(rec+0xe0);
        if (!ch || !mm_readable(ch,0xa1)) continue;
        c->ch=ch;c->id=coop_id(ch);c->army=1u+rec[0xf1];
        c->ai=ch[0xa0] || !coop_assignable(ch);
        c->held=(sq==held) || (mode==1 && (rec[0xf2]&2));
        if (c->held && !held) held=sq;
    }
    uint8_t *shown=NULL,*panel=NULL;
    if (mode==1 || hover || held) {
        panel=rv_ptr(board+0x248);
        if (!panel) {
            uint8_t *manager=rv_ptr(mm_base+0xf335d0);
            if (manager && mm_readable(manager,0x958) && rv_ptr(manager+0x5c0)==board)
                panel=rv_ptr(manager+0x950);
        }
        if (!panel || !mm_readable(panel,0x68a)) panel=NULL;
        shown=panel?rv_ptr(panel+0x480):NULL;
    }
    unsigned focus=hover && cells[hover-1].ch?hover:held;
    CoopFrame frame={0};
    AcquireSRWLockExclusive(&coop_lock);
    coop_reconcile(cells,stage,board);
    if (cv_forming()) {
        draft.versus=1;
        for (unsigned i=0;i<MP_SQUARES;i++) if (cells[i].ch) {
            cells[i].owner=cv_player(cells[i].army,i);
            cells[i].ai=0;
        }
    }
    frame.tick=GetTickCount();
    frame.players=coop_form_count();
    frame.versus=draft.versus;
    frame.open=draft.open;
    frame.rotation=coop.rotation;
    frame.detecting=coop.detecting;
    frame.connected=coop.connected;
    memcpy(frame.pad,coop.pad,sizeof frame.pad);
    if (mode==1 && !focus && shown && mm_readable(shown,8)) {
        for (unsigned i=0;i<MP_SQUARES;++i) {
            if (cells[i].ch==shown || (cells[i].id && cells[i].id==coop_id(shown))) {
                focus=i+1;
                break;
            }
        }
    }
    const int interactive=mode==1 || mode==2 || mode==3 || mode==4 || mode==21;
    CoopFormPick take=draft.take;
    draft.take=(CoopFormPick){0};
    draft.panel=panel;
    if (focus && !coop.disabled && coop_assignable(cells[focus-1].ch)) {
        CoopCell *at=&cells[focus-1];
        frame.selected=focus;
        if ((!draft.versus || cp_member(coop_mask(cv_forming()?cv.pass:1),take.player)) && take.square==focus && take.ch==at->ch && take.id==at->id &&
            take.player && take.player<=coop_form_count() && cp_recent(take.tick) &&
            interactive && !draft.open && !cp_recent(draft.options_tick)) {
            /* Same profile byte that the game reads for the AI pill.
             * Commit only on this tick, so choosing AI later still works. */
            if (cv_forming()) {
                if (at->army<=100) cv.assigned[at->army]=(uint8_t)take.player;
            } else {
                draft.choices[focus-1].cleared_ai=at->ch[0xa0];
                at->ch[0xa0]=0;
            }
            at->owner=take.player;
            if (!draft.versus) draft.choices[focus-1].player=draft.owner[focus-1]=take.player;
            else draft.choices[focus-1].versus_player=take.player;
            at->ai=0;
            coop_dirty();
            char line[96];
            snprintf(line,sizeof line,"Co-op: switched formation square %u from AI to P%u.\r\n",focus,take.player);
            mm_log(line);
        }
    }
    if (frame.selected && cells[focus-1].owner) {
        CoopCell *at=&cells[focus-1];
        frame.owner=at->owner;
        /* The panel can lag a square during a drag or describe a reserve
         * unit. Leave AI and guest labels, empty squares and hidden panels
         * to Reborn. Only match a live, deployed manual character. */
        if (shown && mm_readable(shown,0xa1) && coop_assignable(shown) && (cv_forming() || !shown[0xa0]) &&
            (shown==at->ch || (at->id && coop_id(shown)==at->id)))
            frame.badge=frame.owner;
        frame.manual=!draft.versus && draft.owner[focus-1]!=0;
        frame.x=864+88*((int)at->cell[0x348]-(int)at->cell[0x349]);
        frame.y=294+44*(at->cell[0x348]+at->cell[0x349]);
        /* Event 4 just filled this draw-only target. Let the ownership
         * arrow take its place for event 5. The board resets it each tick. */
        uint8_t *cursor=rv_ptr(board+0x250);
        if (!coop.disabled && mode!=1 && !board[0x308] && cursor && mm_readable(cursor,0x2b0) &&
            rv_ptr(cursor+0x2a0)==at->cell) memset(cursor+0x2a0,0,8);
    }
    unsigned enabled=!coop.disabled;
    if (!enabled) draft.native_popup=draft.open=frame.open=frame.tick=0;
    /* The controller disc and its ribbon are now native. Suppress
     * extra shortcuts while the board is behind a confirmation. */
    if (!draft.open && !interactive)
        frame.tick=0;
    int preview=enabled && draft.open==1 && draft.row==0;
    if (preview) for (unsigned i=0;i<MP_SQUARES;i++) {
        cells[i].owner=cv_forming()?cp_nth(coop_mask(cv.pass),i):(unsigned)mp_tile(i+1,coop.players,0);
    }
    draft.focus=focus;
    draft.view=frame;
    ReleaseSRWLockExclusive(&coop_lock);

    for (unsigned i=0;i<MP_SQUARES;++i) {
        CoopCell *c=&cells[i];
        unsigned active=c->square==hover || c->held;
        unsigned layer=COOP_ART_COUNT;
        if (preview) {
            /* Preview the result of Assign by Tile, including unoccupied
             * squares, before clearing rotation or any manual override. */
            layer=COOP_HOVER;
        } else if (enabled && active && c->owner) layer=c->held?COOP_HELD:COOP_HOVER;
        coop_paint_cell(c,layer,active);
    }

    coop_hud_skip(5,"Co-op: deployment grid active, 1-4 assign highlighted unit.\r\n");
    if (frame.owner) coop_hud_skip(5+frame.owner,
        ((const char*[]){"","Co-op: focus P1.\r\n","Co-op: focus P2.\r\n","Co-op: focus P3.\r\n","Co-op: focus P4.\r\n"})[frame.owner]);
}
static uintptr_t coop_board_event(uint8_t *board,uint8_t *event) {
    unsigned action=vs_u32(event);
    if (cp_hold_parent(action,board)) {
        if (action==4) coop_formation(board);
        return 0;
    }
    uintptr_t result=coop_board_native(board,event);
    if (action==1) {
        AcquireSRWLockExclusive(&coop_lock);
        if (coop.versus) coop_reset(0);
        memset(&draft,0,sizeof draft);
        ReleaseSRWLockExclusive(&coop_lock);
    } else if (action==4) coop_formation(board);
    else if (action==7) coop_form_end();
    return result;
}
static void coop_form_install(void) {
    uint8_t *site=mm_base+0x69a140;
    memcpy(&coop_board_native,site,sizeof coop_board_native);
    CoopBoardEvent hook=coop_board_event;
    if ((void *)coop_board_native!=mm_base+0x4fcae0 ||
        memcmp(mm_base+0x4fddda,"\x44\x0f\xb7\x83\x38\x02\x00\x00",8) ||
        !mm_write(site,&hook,sizeof hook)) {
        mm_log("Co-op: formation signature mismatch. Keeping native deployment.\r\n");
        return;
    }
    if (!cp_install_menu(0x68e3b8,0x3dadb0,&cp_native_bar,cp_sidebar_event)) {
        cp_native_bar=NULL;
        mm_log("Co-op: native sidebar unavailable. Use F10.\r\n");
    }
    if (!cp_install_menu(0x681108,0x305970,&cp_native_options,cp_options_event))
        mm_log("Co-op: Options signature mismatch.\r\n");
    if (!cp_install_ai())
        mm_log("Co-op: AI command signature mismatch.\r\n");
    if (!vs_install_round_card())
        mm_log("Co-op: renderer unavailable. Tile highlights and keyboard remain active.\r\n");
}
