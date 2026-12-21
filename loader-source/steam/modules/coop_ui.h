#ifndef COOP_UI_H
#define COOP_UI_H
/* Present consumes a snapshot. It never dereferences an engine object. */
enum { CP_FORM, CP_OPTIONS, CP_AI, CP_WORLD };
enum { CP_BUTTON=1, CP_TILES, CP_SETUP, CP_VERSUS, CP_KEY=8, CP_PAD=12,
       CP_PREV=16, CP_NEXT=20, CP_APPLY=24, CP_DETECT, CP_CANCEL,
       CP_SWITCH, CP_LESS, CP_PLUS, CP_PARTY, CP_ENEMY=CP_PARTY+4 };
enum { CP_TEAMS=3, CP_TEAM_LEFT=60, CP_TEAM_STEP=626, CP_TEAM_W=598, CP_TEAM_TOP=197, CP_TEAM_H=88 };
enum { CP_FORMAT_ROW=8, CP_FORMAT_PREV=42, CP_FORMAT_NEXT, CP_WORLD_OFFSET=60, CP_WORLD_H=76 };
typedef struct {unsigned players,enemies;} CpTeams;
static inline unsigned cp_mask(CpTeams t,unsigned side) {
    /* Solo Command Swap has no human party commander. Keep the user's
     * split intact for when they raise the player count again. */
    if (t.players==1) return side==2?1u:0u;
    if (t.players<2 || t.players>4 || (side!=1 && side!=2)) return 0;
    return ((1u<<t.players)-1) & (side==1 ? ~t.enemies : t.enemies);
}
static inline unsigned cp_army_mask(CpTeams teams,unsigned side,unsigned free_for_all) {
    if (free_for_all) return side && side<=free_for_all && side<=4 ? 1u<<(side-1) : 0;
    return cp_mask(teams,side);
}
static inline int cp_balanced(CpTeams t) {
    return cp_mask(t,1) && cp_mask(t,2);
}
static inline CpTeams cp_resize_teams(CpTeams t,unsigned n) {
    t.players=n;
    /* Repair just the last active row and retain the inactive players. */
    if (n>1 && !cp_balanced(t)) t.enemies^=1u<<(n-1);
    return t;
}
static inline unsigned cp_team_buttons(CpTeams t) {
    /* Inactive rows and the fixed solo assignment cannot take focus. */
    return 2+(t.players==1?0:t.players);
}
static inline unsigned cp_member(unsigned mask,unsigned player) {
    return player && player<=4 && (mask&(1u<<(player-1)));
}
static inline unsigned cp_size(unsigned mask) {
    unsigned count=0;
    for (;mask;mask>>=1) count+=mask&1;
    return count;
}
/* Display columns, formation seats and battle turns use this same order. */
static inline unsigned cp_nth(unsigned mask,unsigned ordinal) {
    unsigned count=cp_size(mask);
    if (!count) return 0;
    ordinal%=count;
    for (unsigned p=1;p<=4;p++) if (cp_member(mask,p) && !ordinal--) return p;
    return 0;
}
enum { CP_MENU_ROWS=CP_VERSUS-CP_TILES+1, CP_X=128, CP_PITCH=66, CP_Y=156+3*CP_PITCH, CP_LEFT=208, CP_TOP=CP_Y-42, CP_WIDTH=442, CP_STEP=74, CP_MARGIN=5,
       CP_DX=288, CP_DY=220, CP_DW=1344, CP_DH=700 };
typedef struct {
    DWORD tick;
    unsigned players,owner,selected,manual,open,detecting,connected,pad[4],rotation,mouse;
    int x,y;
    unsigned mode,stack,focus,versus;
    int mx,my;
    unsigned pointer,side,capture,native_popup,badge;
    CpTeams teams;
    unsigned pass,warning,free_for_all,split_banks,next_match;
    unsigned objective,opacity;
} CoopFrame;
static inline int cp_inside(int x,int y,int l,int t,int w,int h) {
    return x>=l && x<l+w && y>=t && y<t+h;
}
static inline unsigned coop_hit(const CoopFrame *f,int x,int y) {
    if (f->open==CP_TEAMS) {
        x-=CP_DX;y-=CP_DY;
        if (cp_inside(x,y,CP_DW-34,-25,60,60)) return CP_CANCEL;
        if (cp_inside(x,y,172,580,460,56)) return CP_CANCEL;
        if (cp_inside(x,y,712,580,460,56)) return CP_APPLY;
        int pitch=CP_TEAM_H;
        if (f->mode==CP_WORLD || f->pass) {
            if (cp_inside(x,y,60,55,1224,63)) return x<1141?CP_FORMAT_PREV:CP_FORMAT_NEXT;
            y-=CP_WORLD_OFFSET;pitch=CP_WORLD_H;
        }
        if (cp_inside(x,y,CP_TEAM_LEFT,58,CP_TEAM_W,84)) return CP_SWITCH;
        if (cp_inside(x,y,CP_TEAM_LEFT+CP_TEAM_STEP,58,CP_TEAM_W,84))
            return x<1141?CP_LESS:CP_PLUS;
        if (f->teams.players==1) return 0;
        for (unsigned i=0;i<f->teams.players;i++)
            for (int j=0;j<2;j++)
                if (cp_inside(x,y,CP_TEAM_LEFT+CP_TEAM_STEP*j,CP_TEAM_TOP+pitch*i,CP_TEAM_W,pitch))
                    return (j?CP_ENEMY:CP_PARTY)+i;
        return 0;
    }
    if (f->open==2) {
        x-=CP_DX;y-=CP_DY;
        if (cp_inside(x,y,CP_DW-34,-25,60,60)) return CP_CANCEL;
        if (cp_inside(x,y,52,134,1230,400)) {
            unsigned i=(unsigned)(y-134)/100;
            return (x<532 && x>=454?CP_PREV:x>=1200?CP_NEXT:CP_PAD)+i;
        }
        if (cp_inside(x,y,172,580,460,56)) return CP_DETECT;
        if (cp_inside(x,y,712,580,460,56)) return CP_APPLY;
        return 0;
    }
    if (f->mode!=CP_FORM) return 0; /* native rows own pointer and focus */
    /* Reborn owns the sidebar, including its pointer and hit regions. */
    if (f->open==1 && !f->native_popup) {
        x-=CP_LEFT;y-=CP_TOP;
        if (cp_inside(x,y,CP_WIDTH-24,-20,44,44)) return CP_CANCEL;
        if (!cp_inside(x,y,0,CP_MARGIN,CP_WIDTH,CP_STEP*CP_MENU_ROWS)) return 0;
        y-=CP_MARGIN;
        return CP_TILES+y/CP_STEP;
    }
    return 0;
}
int coop_ui_frame(CoopFrame *out);
#endif
