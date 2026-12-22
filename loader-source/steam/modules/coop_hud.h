/* Steam 1.0.8, local multiplayer. Never replace a shared layout
 * resource. Keep private refs alive while the renderer may hold them. */
#include "coop_hud_state.h"
#ifndef COOP_ENGINE
#define COOP_ENGINE(rva) (mm_base+(rva))
#endif
#include "coop_art.h"
typedef struct { _Alignas(16) uint8_t ref[0x68]; int id; int ready; } CoopTexture;
static CoopTexture coop_textures[4][COOP_ART_COUNT];
static int coop_hud_live;
static void coop_hud_skip(unsigned reason,const char *text) {
    static unsigned reported;
    if (!(reported & (1u<<reason))) {
        reported |= 1u<<reason;
        mm_log(text);
    }
}
static void coop_hud_note(unsigned channel,unsigned owner) {
    static unsigned seen[4];
    if (seen[channel] & (1u << owner)) return;
    seen[channel] |= 1u << owner;
    const char *const layers[]={"overhead", "turn order", "unit panel", "turn order glow"};
    char line[96];
    snprintf(line,sizeof line,"Co-op HUD: %s P%u.\r\n",layers[channel],owner);
    mm_log(line);
}

static CoopTexture *coop_load_image(CoopTexture *tex,const uint8_t *btx) {
    if (!tex->ready) {
        tex->ready = -1;
        ((void *(*)(void *))COOP_ENGINE(0x26eb20))(tex->ref);
        ((RwTextureLoad)COOP_ENGINE(0x26f4b0))(tex->ref,btx,NULL,-1,NULL,0);
        tex->id = rw_texture_id(tex->ref);
        if (tex->id == -1) {
            mm_log("Co-op HUD: texture unavailable. Keeping native art.\r\n");
            return NULL;
        }
        tex->ready = 1;
    }
    return tex->ready == 1 ? tex : NULL;
}

static CoopTexture *coop_texture(unsigned owner,unsigned layer) {
    if (!coop_hud_live || owner < MP_P1 || owner > MP_P4 || layer >= COOP_ART_COUNT) return NULL;
    CoopTexture *tex = &coop_textures[owner-1][layer];
    return coop_load_image(tex,coop_btx[owner-1][layer]);
}

/* The scene caches the stock arrow ref on each unit. Redirect only the
 * three draws, preserving geometry, timing and the pulsating alpha. */
typedef void (*CoopDraw)(void *,void *,void *,void *,float,float,float);
typedef void (*CoopGlow)(void *,void *,void *,void *,float,float,float,unsigned);
static void *coop_draw_ref(const uint8_t *u,void *native,unsigned layer) {
    unsigned owner = coop_hud_turn(u);
    if (!owner) return native;
    CoopTexture *arrow = coop_texture(owner,COOP_ARROW);
    CoopTexture *label = coop_texture(owner,COOP_LABEL);
    if (!arrow || !label) return native;
    if (layer == COOP_LABEL) coop_hud_note(0,owner);
    return layer == COOP_LABEL ? label->ref : arrow->ref;
}
static void coop_draw_arrow(void *u,void *d,void *ref,void *v,float x,float y,float t) {
    ((CoopDraw)COOP_ENGINE(0x340000))(u,d,coop_draw_ref(u,ref,COOP_ARROW),v,x,y,t);
}
static void coop_draw_glow(void *u,void *d,void *ref,void *v,float x,float y,float t,unsigned alpha) {
    ((CoopGlow)COOP_ENGINE(0x33f480))(u,d,coop_draw_ref(u,ref,COOP_ARROW),v,x,y,t,alpha);
}
static void coop_draw_label(void *u,void *d,void *ref,void *v,float x,float y,float t) {
    ((CoopDraw)COOP_ENGINE(0x340000))(u,d,coop_draw_ref(u,ref,COOP_LABEL),v,x,y,t);
}

/* E0700 changes one image's texture ID. It does not change the BTX
 * reference on the layout, its animation, or the original resource. */
static int coop_image_id(uint8_t *img) {
    if (!img || !mm_readable(img,0x3e8)) return -1;
    void **vt = (void **)rv_ptr(img);
    if (!vt || ((int (*)(void *))vt[0x148/8])(img) != 1) return -1;
    const uint8_t *mat = rv_ptr(img+0x390);
    if (!mat || !mm_readable(mat,0x278) || !rv_ptr(mat+0x270)) return -1;
    return (int)vs_u32(mat+0x268);
}
static void coop_put_image(uint8_t *img,int id) {
    ((void (*)(void *,int *))COOP_ENGINE(0xe0700))(img,&id);
}
static int coop_owns_image(int id,unsigned layer) {
    for (unsigned i=0;i<4;++i)
        if (coop_textures[i][layer].ready==1 && coop_textures[i][layer].id==id) return 1;
    return 0;
}

static void coop_set_tag(uint8_t *panel,unsigned owner,int formation) {
    unsigned hash = vs_u32(mm_base+0x689ce0+0xf8+4*panel[0x689]);
    uint8_t *node = ((uint8_t *(*)(void *,unsigned))COOP_ENGINE(0x266360))(panel+0x110,hash);
    if (!node || node==mm_base+0xc98880 || !mm_readable(node,0xdc)) return;
    uint8_t *img = rv_ptr(node+8);
    int current = coop_image_id(img);
    if (current==-1) {
        if (owner) coop_hud_skip(0,"Co-op HUD: no material on the inspected player's badge.\r\n");
        return;
    }
    CoopTexture *tag = coop_texture(owner,COOP_TAG);
    typedef void (*Visible)(void *,uint8_t,uint8_t);
    if (!tag) {
        if (coop_owns_image(current,COOP_TAG)) (*(Visible **)node)[1](node,0,1);
        return;
    }
    if (formation) {
        /* Reborn just sized, bound and animated the stock word image.
         * Replace the texture only. Leave the native transform intact. */
        if (current!=tag->id) coop_put_image(img,tag->id);
        coop_hud_skip(17,"Co-op HUD: formation player badge on native AI widget.\r\n");
        return;
    }
    if (node[0xdb]!=2 || current!=tag->id) {
        node[0xdb]=2;
        ((void (*)(void *))COOP_ENGINE(0x2625e0))(node);
        coop_put_image(img,tag->id);
    }
    (*(Visible **)node)[1](node,1,1);
    coop_hud_note(2,owner);
    return;
}

static uint8_t *coop_row_image(uint8_t *,uint8_t *,int);
#include "coop_formation.h"

/* The live portrait can change before the board focus is refreshed. Use
 * the board only as an identity token. A stale selection cannot supply
 * another unit's badge while dragging or switching battle parties. */
static unsigned coop_form_badge(const uint8_t *ch,const uint8_t *panel) {
    unsigned owner=0;
    AcquireSRWLockShared(&coop_lock);
    unsigned sq=draft.view.selected;
    if (draft.panel==panel && draft.board && draft.stage==coop_stage() && coop_fresh() &&
        coop_assignable(ch) && !ch[0xa0] &&
        !draft.open && sq && sq<=MP_SQUARES && draft.view.badge &&
        (draft.choices[sq-1].ch==ch || (draft.id[sq-1] && draft.id[sq-1]==coop_id(ch))))
        owner=draft.view.badge;
    ReleaseSRWLockShared(&coop_lock);
    return owner;
}
/* Only the portrait's visibility test, never a gameplay AI check. Let
 * the native panel include a manual player's badge in the AI slide. */
static uint8_t coop_panel_visible(const uint8_t *ch,uint8_t *panel) {
    uint8_t ai=((uint8_t (*)(const uint8_t *))COOP_ENGINE(0x331530))(ch);
    if (ai || !coop_hud_live || !coop_stage() || panel[0x689]>1 ||
        rv_ptr(panel+0x480)!=ch || !coop_assignable(ch)) return ai;
    return coop_texture(coop_form_badge(ch,panel),COOP_TAG)!=NULL;
}
static int coop_panel(const uint8_t *ch,uint8_t *panel) {
    int result = ((int (*)(const uint8_t *))COOP_ENGINE(0x333c20))(ch);
    if (!coop_hud_live || !coop_stage() || panel[0x689]>1 || rv_ptr(panel+0x480)!=ch || !ch)
        return result;
    unsigned badge=coop_form_badge(ch,panel);
    if (badge) {
        coop_set_tag(panel,badge,1);
        return result;
    }
    unsigned owner = coop_hud_unit(ch);
    if (owner) coop_set_tag(panel,owner,0);
    else if (!ch[0xa0] && coop_assignable(ch) && !rv_ptr(mm_base+0xf335d0)) coop_set_tag(panel,0,0);
    return result;
}

/* Only touch the live battle queue. The Organize list shares the template,
 * but has neither these records nor this battle manager. 2661C0 resolves
 * an image inside a specific row after the native template has been copied. */
static uint8_t *coop_row_image(uint8_t *list,uint8_t *node,int row) {
    if (!node || node==mm_base+0xc98880) return NULL;
    unsigned key = ((unsigned (*)(void *))COOP_ENGINE(0x266070))(node);
    return ((uint8_t *(*)(void *,unsigned,int))COOP_ENGINE(0x2661c0))(list,key,row);
}
static void coop_paint_queue(uint8_t *screen) {
    if (!coop_hud_live || !coop_stage()) return;
    uint8_t *manager = rv_ptr(mm_base+0xf2dd60);
    const uint8_t *rows = rv_ptr(screen+0x270);
    if (!manager || rows!=manager+0x390 || !mm_readable(rows,0x1000)) return;
    int row = coop_hud_row(rows,vs_u32(screen+0x278));
    if (row<0) return;
    uint8_t *list = rv_ptr(screen+0x248);
    if (!list || list==mm_base+0xc98880) return;
    const uint8_t *actor = rv_ptr(rows+0x100*row+0xe8);
    unsigned owner = coop_hud_turn(actor);
    uint8_t *an = rv_ptr(screen+0x260), *tn = rv_ptr(screen+0x268);
    uint8_t *a = coop_row_image(list,an,row), *t = coop_row_image(list,tn,row);
    int aid = coop_image_id(a), tid = coop_image_id(t);
    if (aid==-1 || tid==-1 || a==t) {
        if (owner) coop_hud_skip(1,"Co-op HUD: missing AT row images.\r\n");
        return;
    }
    if (rv_ptr(an+8)==a || rv_ptr(tn+8)==t || !rv_ptr(an+8) || !rv_ptr(tn+8)) return;
    /* The glow is the arrow's only child. Never change its position,
     * blending or animation, and leave unknown children alone. */
    uint8_t *glow = rv_ptr(a+0x48);
    int gid = coop_image_id(glow);
    int glow_ok = gid!=-1 && (gid==aid || coop_owns_image(gid,COOP_ARROW));
    if (!owner) {
        if (!coop_owns_image(aid,COOP_ARROW) && !coop_owns_image(tid,COOP_LABEL) &&
            !coop_owns_image(gid,COOP_ARROW)) return;
        int arrow = coop_image_id(rv_ptr(an+8)), label = coop_image_id(rv_ptr(tn+8));
        if (arrow!=-1 && coop_owns_image(aid,COOP_ARROW)) coop_put_image(a,arrow);
        if (arrow!=-1 && glow_ok && coop_owns_image(gid,COOP_ARROW)) coop_put_image(glow,arrow);
        if (label!=-1 && coop_owns_image(tid,COOP_LABEL)) coop_put_image(t,label);
        return;
    }
    CoopTexture *arrow = coop_texture(owner,COOP_ARROW), *label = coop_texture(owner,COOP_LABEL);
    if (!arrow || !label) return;
    if (aid!=arrow->id) coop_put_image(a,arrow->id);
    if (tid!=label->id) coop_put_image(t,label->id);
    if (glow_ok) {
        if (gid!=arrow->id) coop_put_image(glow,arrow->id);
        coop_hud_note(3,owner);
    } else coop_hud_skip(2,"Co-op HUD: AT row has no matching glow child.\r\n");
    coop_hud_note(1,owner);
}
static void coop_queue_update(uint8_t *screen) {
    ((void (*)(void *))COOP_ENGINE(0x3f03c0))(screen);
    coop_paint_queue(screen);
}
static void coop_queue_fill(uint8_t *screen,void *rows,unsigned count,uint8_t apply) {
    ((void (*)(void *,void *,unsigned,uint8_t))COOP_ENGINE(0x3ee480))(screen,rows,count,apply);
    coop_paint_queue(screen);
}

#ifdef CUSTOM_VERSUS
#include "custom_world.h"
#endif
/* Lift and Throw may already dispatch the shared command poll. */
static int lt_owns_poll;
static int coop_hud_install(void) {
#ifdef CUSTOM_VERSUS
    if (battle_capacity_unit_count()<48) return 0;
#endif
    const struct {unsigned site,target;void *fn;} hooks[] = {
#ifdef CUSTOM_VERSUS
#define CV_BIND(site,target,fn) {site,target,(void *)fn},
        CV_CALLS(CV_BIND)
#undef CV_BIND
#endif
        {0x5176af,0x4d8460,(void *)cp_ai_build},
        {0x4d88db,0x27fc70,(void *)cp_ai_start},
        {0x3691a1,0x343c90,(void *)coop_commit_profile},
        {0x3691b7,0x36d0a0,(void *)coop_save_profile},
        {0x36938f,0x342710,(void *)coop_resume_profile},
        {0x36c8ae,0x45f410,(void *)coop_inspect_measure},
        {0x36c9bb,0x45fa60,(void *)coop_inspect_open},
        {0x4db854,0x340620,(void *)coop_command_profile},
        {0x4de00b,0x340620,(void *)coop_command_profile},
        {0x4db83f,0x2cd7b0,(void *)coop_ai_available},
        {0x4ddfeb,0x2cd7b0,(void *)coop_ai_available},
        {0x4dc65d,0x2cd7b0,(void *)coop_ai_available},
        {0x493d0e,0x3da470,(void *)cp_sidebar_build},
        {0x3db56a,0x3dd000,(void *)cp_sidebar_confirm},
        /* Direct pointer activation tail-calls the same row handler. */
        {0x3dccbc,0x3dd000,(void *)cp_sidebar_confirm},
        {0x3dd871,0x2b95d0,(void *)cp_sidebar_label},
        {0x3db82d,0x2b95d0,(void *)cp_sidebar_label},
        {0x307eba,0x280320,(void *)cp_option_count},
        {0x3068cc,0x3043f0,(void *)cp_option_click},
        {0x307bc8,0x2ea9e0,(void *)cp_option_help},
        {0x3b565c,0x342670,(void *)coop_turn_preview},
        {0x3426f5,0x331530,(void *)coop_profile_check},
        {0x3b6972,0x331530,(void *)coop_profile_check},
        {0x30577c,0x304ce0,(void *)cp_option_apply},
        {0x30689f,0x304ce0,(void *)cp_option_apply},
        {0x3096b4,0x304ce0,(void *)cp_option_apply},
        {0x309704,0x304ce0,(void *)cp_option_apply},
        {0x308633,0x2634f0,(void *)cp_label_hook},
        {0x308729,0x2634f0,(void *)cp_label_hook},
        {0x33f2d9,0x340000,(void *)coop_draw_arrow},
        {0x33f32e,0x33f480,(void *)coop_draw_glow},
        {0x33f3bc,0x340000,(void *)coop_draw_label},
        {0x3911a4,0x331530,(void *)coop_panel_visible},
        {0x3913f4,0x333c20,(void *)coop_panel},
        {0x39532a,0x3ee480,(void *)coop_queue_fill},
        {0x3ee1c3,0x3f03c0,(void *)coop_queue_update},
        {0x3ee1e2,0x3f03c0,(void *)coop_queue_update},
        {0x368dc3,0x45f3b0,(void *)coop_poll_command}
    };
    enum { N = sizeof hooks / sizeof *hooks };
    unsigned count=N-(lt_owns_poll?1u:0u);
    _Static_assert(N<=4096/32,"Multiplayer calls exceed relay capacity");
    uint8_t before[N][5];
    if (memcmp(mm_base+0x3913ea,"\x48\x8b\x8f\x80\x04\x00\x00",7) ||
        memcmp(mm_base+0x395323,"\x48\x8d\x96\x90\x03\x00\x00",7)) return 0;
    for (unsigned i=0;i<count;++i) {
        memcpy(before[i],mm_base+hooks[i].site,5);
        if (before[i][0]!=(hooks[i].site==0x3dccbc?0xe9:0xe8) || hooks[i].site+5+vs_u32(before[i]+1)!=hooks[i].target) return 0;
    }
    uint8_t *page = mm_near_page();
    if (!page) return 0;
    for (unsigned i=0;i<count;++i) {
        uint8_t *relay = page+32*i;
        if (hooks[i].site==0x4d88db) {
            memcpy(relay,"\x49\x89\xf9",3); /* r9 = opening command panel (rdi) */
            relay+=3;
        }
        /* Both label lookups take three arguments. Pass the native row
         * in r9 so only the private command gets a different label. */
        if (hooks[i].site==0x3dd871) {
            memcpy(relay,"\x4d\x8b\x0e",3); /* mov r9,[r14] */
            relay+=3;
        }
        if (hooks[i].site==0x3db82d) {
            memcpy(relay,"\x4c\x8b\x4c\x24\x38",5); /* r9 = caller's [rsp+30h] */
            relay+=5;
        }
        if (hooks[i].site==0x3913f4 || hooks[i].site==0x3911a4) {
            memcpy(relay,"\x48\x89\xfa",3); /* mov rdx,rdi */
            relay+=3;
        }
        if (hooks[i].site==0x308633 || hooks[i].site==0x308729) {
            /* r8 = &menu->rows[i]. The native r8b argument is always 1. */
            memcpy(relay,"\x4d\x8d\x84\x37\x00\x07\x00\x00",8);
            relay+=8;
        }
        if (hooks[i].site==0x307eba) {
            memcpy(relay,"\x49\x89\xf0",3); /* mov r8,rsi */
            relay+=3;
        }
        mm_abs_jump(relay,hooks[i].fn);
    }
    FlushInstructionCache(GetCurrentProcess(),page,N*32);
    for (unsigned i=0;i<count;++i) {
        int ok;
        if (hooks[i].site==0x3dccbc) {
            uint8_t jump[5]={0xe9};
            intptr_t distance=(intptr_t)(page+32*i)-(intptr_t)(mm_base+hooks[i].site+5);
            int32_t rel=(int32_t)distance;
            memcpy(jump+1,&rel,4);
            ok=distance==rel && mm_write(mm_base+hooks[i].site,jump,5);
        } else ok=mm_speed_call(hooks[i].site,5,page+32*i);
        if (!ok) {
            for (unsigned j=0;j<=i;++j) mm_write(mm_base+hooks[j].site,before[j],5);
            return 0;
        }
    }
    coop_hud_live = 1;
    coop_form_install();
#ifdef CUSTOM_VERSUS
    bc31_bind_suspend_command((void *(*)(void))(mm_base+0x345180),cv_select);
#endif
    mm_log("Co-op HUD: P1 blue, P2 red, P3 green, P4 gold. All battles.\r\n");
    return 1;
}
