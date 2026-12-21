/* Steam local multiplayer. Only applied controller bindings persist.
 * Explicit assignments can transfer a deployed AI unit to manual control. */
#include "ownership.h"
#include "coop_ui.h"
#ifndef COOP_ENGINE
#define COOP_ENGINE(rva) (mm_base+(rva))
#endif

enum { COOP_PAD_VT = 0xbc0dd0, COOP_PAD_NATIVE = 0x10a4c0 };
typedef uintptr_t (*CoopPads)(void *, uint8_t *);
static CoopPads coop_native_pads;
static SRWLOCK coop_lock = SRWLOCK_INIT;
static volatile LONG coop_installed;
static struct {
    uint64_t ids[MP_SQUARES];
    enum MpOwner manual[MP_SQUARES];
    MpSeat seats[MP_SQUARES];
    unsigned stage, square;
    uint8_t *actor, *battle;
    unsigned versus,arm_versus,custom_free;
    CpTeams teams;
    struct {uint64_t key;unsigned side,player;} roster[UINT8_MAX+1];
    unsigned next[2];
    struct {uint64_t key;unsigned player;} transfer;
    uint8_t *match;
    /* Only the current battle fighter can bypass the profile check.
     * Keep this separate from input ownership until the game commits. */
    struct {
        uint8_t *battle,*unit;
        uint64_t key;
        enum MpOwner owner,interrupt;
    } opposition;
    /* The game's slot number is a byte, independent of party size.
     * Only explicit orders belong here. Do not infer an order from the
     * nonzero profile an enemy always brings to battle. */
    struct {uint64_t key;uint8_t original,order;} enemy_ai[UINT8_MAX+1];
    MpGate gate;
    enum MpInput result;
    unsigned connected;
    int disabled;
    unsigned players, rotation, pad[4];
    unsigned detecting, released, drain;
    unsigned polled, standin;
    DWORD missing_since;
    const uint8_t *wait_actor;
    uint8_t *auto_unit,*auto_battle;
    uint64_t auto_key;
} coop = {.players=4,.pad={0,1,2,3},.teams={4,10}};
/* Remember an explicit choice through formation swaps. Snapshot the final
 * square->character relation just before the board is torn down. */
typedef struct {
    const void *ch;
    uint64_t id;
    unsigned square,player;
    DWORD tick;
} CoopFormPick;
static struct {
    CoopFrame view;
    CoopFormPick take;
    unsigned apply_tiles,versus;
    unsigned stage,focus,open,button;
    unsigned edit[4], row, held, flags, capture, return_to, last_mode;
    DWORD options_tick, ai_tick;
    unsigned ai_square,ai_pick,ai_side,ai_owner;
    CpTeams teams;
    unsigned enabled,custom_free;
    uint64_t ai_id,ai_actor;
    int mx,my;
    unsigned mouse_mode,hover,side,release,native_popup;
    const void *ai_menu;
    const void *board,*panel,*world;
    struct {const void *ch; uint64_t id; unsigned player,versus_player; uint8_t cleared_ai;} choices[MP_SQUARES], lifted[MP_SQUARES];
    uint64_t id[MP_SQUARES];
    unsigned owner[MP_SQUARES];
} draft;
#include "custom_ui.h"
typedef struct {
    uint8_t army,x,y,owner;
    uint16_t actor;
    _Alignas(16) uint8_t character[0x1b8];
} CvFighter;
static struct {
    const CvArena *map;
    unsigned pass,stage,started,warning,confirmed,seen,prior_disabled,prior_arm,invocation,node;
    uint8_t *route,*sheet,*scene;
    uint16_t old_map;
    uint8_t saved[230];
    CvFighter team[4][12];
    unsigned count[4],free_for_all;
    uint8_t *battle;
    unsigned objective,opacity;  /* The render thread only consumes these two fields. */
    unsigned queued,quiet,close_from;
    uint8_t assigned[101];
    CpTeams prior;
} cv;
static unsigned cv_armies(void) {return cv.free_for_all?cv.free_for_all:2;}
static int cv_forming(void) {return cv.pass && cv.pass<=cv_armies();}
static unsigned coop_mask(unsigned side) {return cp_army_mask(coop.teams,side,cv.free_for_all);}
static unsigned cv_captain(void) {
    /* In a solo custom match P1 drafts the AI party first. */
    return coop.teams.players==1?1:cp_nth(coop_mask(cv.pass),0);
}
static const CvFree *cv_layout(void) {
    return cv.free_for_all>=3?&cv.map->free[cv.free_for_all-3]:NULL;
}
static unsigned cv_limit(void) {return cv_layout()?cv_layout()->limit:cv.map->pair.limit;}
/* A live formation can change format until the first army commits, as
 * long as the board already has the required number of deployment slots. */
static unsigned cv_plan_limit(const CvArena *map,unsigned armies) {
    if (!map) return 0;
    if (armies && (armies<2 || armies>4 || battle_capacity_unit_count()<12*armies ||
        (armies>=3 && map->free[armies-3].limit!=12))) return 0;
    return armies>=3?12:map->pair.limit;
}
static inline int cv_plan_live(unsigned armies) {
    return cv.pass==1 && !cv.confirmed && cv.map && cv_plan_limit(cv.map,armies)==cv_limit();
}
static inline void cv_set_teams(CpTeams teams,unsigned armies) {
    cv.free_for_all=armies;
    coop.teams=armies?(CpTeams){armies,(1u<<armies)-2u}:teams;
}
static inline unsigned cv_facing(unsigned side) {
    return cv_layout()?cv_layout()->facing[side]:cv.map->pair.facing[side];
}
static unsigned cv_player(unsigned army,unsigned square) {
    unsigned mask=coop_mask(cv.pass);
    unsigned pick=army<=100?cv.assigned[army]:0;
    return cp_member(mask,pick)?pick:cp_nth(mask,square);
}
static inline unsigned cv_position(unsigned side,unsigned index) {
    const uint8_t *xy=cv_layout()?cv_layout()->pos[side][index]:cv.map->pair.pos[side][index];
    return xy[0]|((unsigned)xy[1]<<16);
}
static inline unsigned cv_slot(unsigned side,unsigned square) {
    if (square>=12 || !cv.team[side][square].army) return 12;
    if (cv_limit()==12) return square;
    unsigned k=0;
    for (unsigned i=0;i<square;i++) k+=cv.team[side][i].army!=0;
    return k;
}
#ifdef CUSTOM_VERSUS
static void cv_watch(void);
#endif
static unsigned coop_form_count(void) {return draft.versus?coop.teams.players:coop.players;}
static uint64_t coop_id(const uint8_t *ch) {
    return ((uint64_t)vs_u32(ch+4)<<16) | vs_u16(ch);
}
static int coop_assignable(const uint8_t *ch) {
    return ch && ch[0x50]==1 && !(ch[0x52]&0xe0) && ch[10]!=1;
}
static void coop_clear_choices(void) {
    draft.take=(CoopFormPick){0};
    draft.apply_tiles=0;
    /* Forget player overrides, retaining the board identity and any
     * AI profile already cancelled for this deployment. */
    for (unsigned i=0;i<MP_SQUARES;++i)
        draft.choices[i].player=draft.lifted[i].player=0;
    memset(draft.owner,0,sizeof draft.owner);
    memset(coop.manual,0,sizeof coop.manual);
}
static void coop_set_players(unsigned count) {
    /* Solo Command Swap has no co-op tile layout. */
    if (count<2 || count>4 || count==coop.players) return;
    coop.players=count;
    coop.rotation=0;
    for (unsigned i=0;i<MP_SQUARES;++i) {
        if (draft.choices[i].player>coop.players) draft.choices[i].player=0;
        if (draft.lifted[i].player>coop.players) draft.lifted[i].player=0;
        if (draft.owner[i]>coop.players) draft.owner[i]=0;
        if ((unsigned)coop.manual[i]>coop.players) coop.manual[i]=MP_NATIVE;
    }
}

static wchar_t cp_ini[MAX_PATH];
static void cp_preferences(const wchar_t *config) {
    const wchar_t *slash=wcsrchr(config,L'\\');
    if (!slash || slash-config>MAX_PATH-32) return;
    size_t n=slash-config+1;
    memcpy(cp_ini,config,n*sizeof(wchar_t));
    wcscpy(cp_ini+n,L"training-controllers.ini");
    unsigned packed=GetPrivateProfileIntW(L"LocalCoop",L"Pads",0xe4,cp_ini),mask=0;
    for(unsigned i=0;i<4;i++) mask|=1u<<((packed>>(i*2))&3);
    if(mask==15) for(unsigned i=0;i<4;i++) coop.pad[i]=(packed>>(i*2))&3;
}
static void cp_save(void) {
    if (!*cp_ini) return;
    wchar_t value[16];
    swprintf(value,16,L"%u",coop.pad[0]+(coop.pad[1]<<2)+(coop.pad[2]<<4)+(coop.pad[3]<<6));
    if (!WritePrivateProfileStringW(L"LocalCoop",L"Pads",value,cp_ini))
        mm_log("Co-op: could not save controller order. Applied for this session.\r\n");
}
static void coop_dirty(void) { InterlockedExchange(&mm_caption_dirty, 1); }
static int coop_ready(void) { return (int)InterlockedCompareExchange(&coop_installed, 0, 0); }
static unsigned coop_stage(void) {
    unsigned stage = vs_u16(mm_base + 0xd525e8);
    /* Table 17 includes story, random, dungeon, restored and Training
     * battles. Row zero is empty. Leave the automated arena to its pilot. */
    return stage && !vs_is_training() && re_row(RE_STAGES,230,stage) ? stage : 0;
}
static uint64_t coop_key(const uint8_t *u) {
    const uint8_t *c = u + VS_CHARACTER;
    return ((uint64_t)vs_u32(c + 4) << 24) | ((uint64_t)vs_u16(c) << 8) |
           (uint64_t)(1u + u[VS_UNIT_SLOT]);
}
static void coop_owners(void) {
    coop.detecting = 0;
    if (!mp_freeze(coop.seats, coop.ids, mp_checkerboard(), NULL, 0)) {
        memset(coop.seats,0,sizeof coop.seats);
        mm_log("Co-op: duplicate fighter, keeping native controls.\r\n");
    } else {
        for (unsigned i=0;i<MP_SQUARES;++i) {
            if (!coop.ids[i]) continue;
            coop.seats[i].owner = coop.manual[i] ? coop.manual[i] : coop.versus ?
                (enum MpOwner)cp_nth(cp_mask(coop.teams,1),i) : mp_tile(i+1,coop.players,coop.rotation);
        }
    }
    coop.gate = (MpGate){0};
    coop.result = MP_PASS;
    coop_dirty();
}
static enum MpOwner coop_owner(void) {
    if (coop.versus)
        return !coop.disabled && coop.actor && coop.actor==coop.opposition.unit &&
            coop.battle==coop.opposition.battle ? coop.opposition.owner : MP_NATIVE;
    if (coop.disabled || !coop.square || coop.square > MP_SQUARES) return MP_NATIVE;
    return mp_turn(MP_COOP, coop.seats, coop.ids[coop.square - 1], 1, 1);
}
static void coop_idle(void) {
    coop.missing_since=0;
    coop.detecting = 0;
    coop.battle = coop.actor = NULL;
    coop.square = 0;
    coop.gate = (MpGate){0};
    coop.result = MP_PASS;
    coop_dirty();
}
static void coop_reset(unsigned stage) {
    coop.versus=0;
    coop.match=NULL;
    memset(&coop.opposition,0,sizeof coop.opposition);
    memset(coop.enemy_ai,0,sizeof coop.enemy_ai);
    memset(coop.roster,0,sizeof coop.roster);
    memset(coop.next,0,sizeof coop.next);
    coop.transfer.key=0;
    coop.wait_actor=NULL;
    draft.ai_tick=draft.ai_square=draft.ai_pick=draft.ai_side=0;
    draft.ai_menu=NULL;
    coop.auto_unit=coop.auto_battle=NULL;
    coop.standin=0;
    memset(coop.ids, 0, sizeof coop.ids);
    memset(coop.manual, 0, sizeof coop.manual);
    memset(coop.seats, 0, sizeof coop.seats);
    coop.stage = stage;
    coop_idle();
}
static void coop_begin(unsigned stage) {
    coop_reset(stage);
    if (draft.stage && draft.stage!=stage) memset(&draft,0,sizeof draft);
    coop.versus=stage && !coop.disabled &&
        ((draft.stage==stage && draft.versus && draft.board) || coop.arm_versus);
    if (stage) coop.arm_versus=0;
    if (coop.versus) {
        char msg[120];
        snprintf(msg,sizeof msg,"Versus: Battle started. %u players, party mask %u, enemy mask %u.\r\n",
            coop.teams.players,cp_mask(coop.teams,1),cp_mask(coop.teams,2));
        mm_log(msg);
    }
    draft.versus=0;
}

/* The same local square is used for all four map rotations. Character
 * records are sparse, so deriving a square from a live slot is incorrect. */
static void *coop_start(void *src, void *out, unsigned map, unsigned facing) {
    void *result = ((void *(*)(void *,void *,unsigned,unsigned))COOP_ENGINE(0x2d3e30))
        (src, out, map, facing);
    AcquireSRWLockExclusive(&coop_lock);
    if (cv.pass==cv_armies() && cv.confirmed && cv.stage==coop_stage()) {
        cv.pass=0;cv.started=1;coop.arm_versus=1;
    }
    coop_begin(coop_stage());
    draft.view.tick=0;draft.ai_tick=0;
    draft.open=0;
    draft.board=draft.panel=NULL;
    draft.take=(CoopFormPick){0};
    draft.apply_tiles=0;
    coop.drain=0;
    ReleaseSRWLockExclusive(&coop_lock);
    return result;
}
static void coop_register(uint8_t *scene, uint8_t *character, uint8_t *u, unsigned stage) {
    const uintptr_t delta = (uintptr_t)character - (uintptr_t)scene - 0x284;
    if (!stage || !u || delta >= MP_SQUARES * 0x3c0 || delta % 0x3c0 ||
        u[VS_UNIT_SLOT] >= battle_capacity_unit_count()) return;
    unsigned i = (unsigned)(delta / 0x3c0);
    AcquireSRWLockExclusive(&coop_lock);
    if (stage != coop.stage) coop_begin(stage);
    coop.ids[i] = coop_key(u);
    if (coop.versus && draft.stage==stage && cp_member(cp_mask(coop.teams,1),draft.choices[i].versus_player) &&
        (draft.id[i]==coop_id(character) || draft.id[i]==coop_id(u+VS_CHARACTER)))
        coop.manual[i]=(enum MpOwner)draft.choices[i].versus_player;
    if (!coop.versus && draft.stage==stage && draft.owner[i] && draft.owner[i]<=coop.players &&
        (draft.id[i]==coop_id(character) || draft.id[i]==coop_id(u+VS_CHARACTER))) {
        coop.manual[i]=(enum MpOwner)draft.owner[i];
    } else if (!coop.versus && draft.stage==stage && draft.owner[i])
        mm_log("Co-op: deployment identity changed, using square rule.\r\n");
    /* A tile assignment cancels AI too, without pinning a seat. Only
     * clear a restored copy of the profile cancelled for this character. */
    if (draft.stage==stage && !coop.disabled && !(coop.versus && coop.teams.players==1) &&
        draft.choices[i].cleared_ai &&
        draft.choices[i].cleared_ai==u[VS_CHARACTER+0xa0] && draft.id[i] &&
        draft.id[i]==coop_id(u+VS_CHARACTER) && coop_assignable(u+VS_CHARACTER))
        u[VS_CHARACTER+0xa0]=0;
    coop_owners();
    char msg[156];
    snprintf(msg, sizeof msg, "Co-op: stage %u square %u -> slot %u, P%u.\r\n",
             stage, i + 1, u[VS_UNIT_SLOT], (unsigned)coop.seats[i].owner);
    mm_log(msg);
    ReleaseSRWLockExclusive(&coop_lock);
}
static void cv_bind(uint8_t *unit,unsigned side,unsigned owner) {
    if (!unit || !cp_member(coop_mask(side),owner)) return;
    unsigned slot=unit[VS_UNIT_SLOT];
    AcquireSRWLockExclusive(&coop_lock);
    coop.roster[slot].key=coop_key(unit);
    coop.roster[slot].side=side;
    coop.roster[slot].player=owner;
    ReleaseSRWLockExclusive(&coop_lock);
}
static uint8_t *coop_spawn(uint8_t *scene, void *battle, uint8_t *character,
                           unsigned coordinates, unsigned facing) {
    int custom=cv.started && cv.stage==coop_stage() && cv.map;
    unsigned owner=0;
    if (custom) {
        unsigned slot=12;
        for (unsigned i=0;i<12;i++)
            if (cv.team[0][i].army==character[-2]+1u) {
                slot=cv_slot(0,i);owner=cv.team[0][i].owner;break;
            }
        if (slot>=cv_limit()) {
            mm_log("Custom Versus: rejected unconfirmed party member.\r\n");
            return NULL;
        }
        coordinates=cv_position(0,slot);
        facing=cv_facing(0);
    }
    uint8_t *u = ((uint8_t *(*)(uint8_t *, void *, uint8_t *, unsigned, unsigned))
                   COOP_ENGINE(0x2f0bd0))(scene, battle, character, coordinates, facing);
    if (custom && u && coop.teams.players!=1) u[VS_CHARACTER+0xa0]=0;
    coop_register(scene, character, u, coop_stage());
    if (custom) cv_bind(u,1,owner);
    return u;
}

/* The temporary profile belongs only to the live battle actor. Never
 * invoke the army AI choice writer or replace a player's own AI profile. */
enum { CP_DEFAULT_AI=7, CP_UNIT_AI=VS_CHARACTER+0xa0 };
static int coop_missing(unsigned owner) {
    return coop.polled && owner>=2 && owner<=4 && !(coop.connected&(1u<<coop.pad[owner-1]));
}
/* Called on the game thread, with coop_lock held. Opponents have no
 * party square. Never fold an enemy's live slot into the 12 party seats. */
/* The engine has shared enemy storage. Keep the actual army on each
 * bound slot, including the copies Reborn uses for AI and forecasts. */
static unsigned cv_army(const uint8_t *u) {
    unsigned slot=u[VS_UNIT_SLOT];
    return coop.roster[slot].key==coop_key(u)?coop.roster[slot].side:0;
}
static unsigned coop_team(const uint8_t *u) {
    if (!coop.versus || coop.disabled || !u || !u[0x10]) return 0;
    if (cv.started && cv.free_for_all) return cv_army(u);
    if (u[0x188]==2) return 2;
    return coop_assignable(u+VS_CHARACTER)?1:0;
}
static enum MpOwner coop_vs_player(const uint8_t *u) {
    unsigned side=coop_team(u);
    if (!side) return MP_NATIVE;
    unsigned i=u[VS_UNIT_SLOT];
    if (coop.roster[i].key!=coop_key(u) || coop.roster[i].side!=side) return MP_NATIVE;
    return (enum MpOwner)coop.roster[i].player;
}
/* Allocate in live slot order, once per identity. Gaps, inspected units
 * and faster turns never change the alternation. New arrivals take the
 * next seat without moving a surviving fighter to another player. */
static void coop_allocate(uint8_t *battle) {
    uint8_t *pool=rv_units(battle);
    unsigned count=battle_capacity_unit_count();
    if (!pool || count>256 || !mm_readable(pool,(size_t)count*VS_UNIT_STRIDE)) return;
    for (unsigned i=0;i<count;i++) {
        uint8_t *u=pool+i*VS_UNIT_STRIDE;
        if (!rv_actual(pool,u)) continue;
        unsigned side=coop_team(u);
        if (!side || side>2 || cv.free_for_all || coop_vs_player(u)) continue;
        uint64_t id=coop_key(u);
        unsigned mask=cp_mask(coop.teams,side);
        if (!mask) continue;
        unsigned p=cp_nth(mask,coop.next[side-1]++);
        if (side==1) for (unsigned j=0;j<MP_SQUARES;j++)
            if (coop.ids[j]==id && cp_member(mask,coop.seats[j].owner)) p=coop.seats[j].owner;
        coop.roster[i].key=id;
        coop.roster[i].side=side;
        coop.roster[i].player=p;
        if (coop.enemy_ai[i].key!=id) coop.enemy_ai[i].order=0;
    }
}
static int coop_ordered_ai(const uint8_t *u) {
    if (u[0x188]==1) return u[CP_UNIT_AI]!=0;
    unsigned i=u[VS_UNIT_SLOT];
    return coop.enemy_ai[i].order && coop.enemy_ai[i].key==coop_key(u) &&
        coop.enemy_ai[i].order==u[CP_UNIT_AI];
}
static int coop_selected_actor(const uint8_t *battle,const uint8_t *u) {
    return coop.versus && !coop.disabled && coop.opposition.battle==battle &&
           coop.opposition.unit==u && coop.opposition.key==coop_key(u);
}
/* A story fight can skip the picker. When there are no deployment
 * records, expose only actual party fighters, initially with P1. No
 * inferred tile colors, no automatic AI for an unassigned second pad. */
static void coop_fixed_party(uint8_t *battle) {
    for (unsigned i=0;i<MP_SQUARES;i++) if (coop.ids[i]) return;
    uint8_t *pool=rv_units(battle);
    unsigned count=battle_capacity_unit_count(),n=0;
    if (!pool || !mm_readable(pool,(size_t)count*VS_UNIT_STRIDE)) return;
    for (unsigned slot=0;slot<count && n<MP_SQUARES;slot++) {
        uint8_t *u=pool+slot*VS_UNIT_STRIDE;
        if (!u[0x10] || !rv_actual(pool,u) || !coop_assignable(u+VS_CHARACTER)) continue;
        coop.ids[n]=coop_key(u);
        coop.manual[n++]=MP_P1;
    }
    if (n) coop_owners();
}
static void coop_restore_ai(uint8_t *battle);
static void coop_select_teams(uint8_t *battle,uint8_t *u) {
    /* Some fixed-party story battles skip both formation and the normal
     * party spawner. Consume the queued mode on a validated live turn. */
    unsigned stage=coop_stage();
    if (!stage || coop.disabled) return;
    if (coop.stage!=stage || (coop.match && coop.match!=battle) ||
        (coop.arm_versus && !coop.match)) coop_begin(stage);
    if (!coop.match) {
        coop.match=battle;
        if (!coop.versus) coop_fixed_party(battle);
    }
    if (!coop.versus) return;
    coop_allocate(battle);
    if (coop.teams.players==1) {
        /* Give a manual party unit the existing one-turn cover before
         * Reborn previews control. Keep chosen profiles and guests intact.
         * Only the live actor is changed, never the army or formation. */
        if (coop.auto_unit && coop.auto_unit!=u) coop_restore_ai(battle);
        if (coop_team(u)==1 && !u[CP_UNIT_AI] && !coop.auto_unit) {
            coop.auto_unit=u;
            coop.auto_battle=battle;
            coop.auto_key=coop_key(u);
            u[CP_UNIT_AI]=CP_DEFAULT_AI;
        }
    }
    enum MpOwner owner=coop_vs_player(u);
    if (coop_ordered_ai(u)) owner=MP_NATIVE;
    coop.opposition.battle=battle;
    coop.opposition.unit=u;
    coop.opposition.key=coop_key(u);
    coop.opposition.interrupt=MP_NATIVE;
    /* Enemy profiles are already loaded. Party members instead need the
     * reversible one-turn cover installed at command commit. */
    int covered=u[0x188]==2 && u[CP_UNIT_AI] && owner>1 && (!coop.polled || coop_missing(owner));
    coop.opposition.owner=covered ? MP_NATIVE:owner;
    coop.standin=covered?owner:0;
    coop_dirty();
}
/* The normal AI predicate checks forced actions before reading the profile.
 * Match the command loop's direct profile read too. No character, team or
 * rewind data is rewritten. The other profile readers remain native. */
static uint8_t coop_profile_check(const uint8_t *ch) {
    uint8_t ai=((uint8_t (*)(const uint8_t *))COOP_ENGINE(0x331530))(ch);
    if (!ai || !coop_stage()) return ai;
    AcquireSRWLockShared(&coop_lock);
    uint8_t *u=coop.opposition.unit;
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    if (coop.opposition.owner && u && (uintptr_t)ch==(uintptr_t)u+VS_CHARACTER &&
        coop.stage==coop_stage() && battle && battle==coop.opposition.battle &&
        !battle[0x2e4e] && rv_actual(rv_units(battle),u) &&
        coop_selected_actor(battle,u) && coop_vs_player(u)==coop.opposition.owner && !coop_ordered_ai(u)) ai=0;
    ReleaseSRWLockShared(&coop_lock);
    return ai;
}
/* Return to Battle asks for the raw profile separately from turn start.
 * Use the same answer so an unrelated unit's orders never start the
 * active enemy's default AI. The forced-action test is upstream. */
static uint8_t coop_resume_profile(uint8_t *u) {
    return coop_profile_check(u+VS_CHARACTER);
}
/* The first read precedes the native command commit and can still have
 * the previous actor in battle+48. Bind the freshly selected fighter. */
static uint8_t coop_turn_preview(uint8_t *u) {
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    if (u && coop_stage() && mm_readable(battle,0x2e50) && !battle[0x2e4e] &&
        rv_actual(rv_units(battle),u)) {
        AcquireSRWLockExclusive(&coop_lock);
        coop_select_teams(battle,u);
        ReleaseSRWLockExclusive(&coop_lock);
    }
    return ((uint8_t (*)(uint8_t *))COOP_ENGINE(0x342670))(u);
}
static void coop_restore_ai(uint8_t *battle) {
    uint8_t *old=coop.auto_unit;
    if (!old) return;
    if (battle==coop.auto_battle && rv_actual(rv_units(battle),old) &&
        coop_key(old)==coop.auto_key && (old[0x188]==1 || coop.versus) && old[CP_UNIT_AI]==CP_DEFAULT_AI)
        old[CP_UNIT_AI]=0;
    coop.auto_unit=coop.auto_battle=NULL;
    coop.standin=0;
    coop_dirty();
}
static int coop_takeover(uint8_t *battle,uint8_t *u) {
    unsigned player=coop_owner();
    if (!coop_missing(player) || coop.actor!=u || coop.battle!=battle || coop.auto_unit || !u) return 0;
    if (coop.versus) {
        if (!coop_selected_actor(battle,u) || coop_vs_player(u)!=player) return 0;
        coop.opposition.owner=MP_NATIVE;
        if (u[CP_UNIT_AI]) {
            coop.standin=player;
            coop_idle();
            mm_log("Versus: disconnected. Enemy resumed its original AI for this turn.\r\n");
            return 1;
        }
    } else if (!coop.square || u[0x188]!=1 || u[CP_UNIT_AI] || coop_key(u)!=coop.ids[coop.square-1]) return 0;
    coop.auto_unit=u;
    coop.auto_battle=battle;
    coop.auto_key=coop_key(u);
    coop.standin=player;
    u[CP_UNIT_AI]=CP_DEFAULT_AI;
    coop_idle();
    draft.ai_tick=0;
    char line[110];
    snprintf(line,sizeof line,"Co-op: P%u disconnected. AI covers slot %u for this turn.\r\n",player,u[VS_UNIT_SLOT]);
    mm_log(line);
    return 1;
}
/* This call is inside the native turn commit, after writing battle + 0x48. */
static void coop_observe(uint8_t *u, unsigned ai) {
    const unsigned stage = coop_stage();
    if (!stage || !u) return;
    uint8_t *battle = rv_ptr(mm_base + 0xd6ad30);
    if (!mm_readable(battle, 0x2e50) || battle[0x2e4e] || rv_ptr(battle + 0x48) != u ||
        !rv_actual(rv_units(battle), u)) return;
    AcquireSRWLockExclusive(&coop_lock);
    if (draft.stage && stage==draft.stage && !draft.board) memset(&draft,0,sizeof draft);
    if (coop.wait_actor!=u) coop.wait_actor=NULL;
    unsigned square = 0;
    if (!ai && u[0x188] == 1 && stage == coop.stage) {
        uint64_t id = coop_key(u);
        for (unsigned i = 0; i < MP_SQUARES; ++i)
            if (coop.ids[i] == id) square = i + 1;
    }
    int manual=!!square;
    if (coop.versus) {
        /* AI still owns the action. Only the assigned player's device
         * gets the native interrupt cursor, even with no manual units. */
        coop.opposition.interrupt=ai && stage==coop.stage && coop_selected_actor(battle,u) &&
            coop_ordered_ai(u) ? coop_vs_player(u) : MP_NATIVE;
        if (ai || stage!=coop.stage || !coop_selected_actor(battle,u))
            coop.opposition.owner=MP_NATIVE;
        manual=coop.opposition.owner!=MP_NATIVE;
    }
    if (!manual || coop.actor != u || coop.battle != battle || coop.square != square) {
        coop_idle();
        if (manual) {
            coop.square = square;
            coop.actor = u;
            coop.battle = battle;
        }
    }
    char line[178];
    snprintf(line, sizeof line, "%s: turn stage %u slot %u side %u AI %u square %u -> %s.\r\n",
             coop.versus?"Versus":"Co-op", stage, u[VS_UNIT_SLOT], u[0x188], ai, square, ((const char *[]){"native","P1","P2","P3","P4"})[coop_owner()]);
    mm_log(line);
    ReleaseSRWLockExclusive(&coop_lock);
}
/* The command poll returns empty even while Reborn is waiting for a
 * submenu result. Check the live parent and its current child, never a
 * cached UI pointer. State 1 waits for the child, which can still be
 * sliding closed in phase 3 after the parent takes its result. */
static int coop_menu_busy(void) {
    DWORD now=GetTickCount();
    if (draft.open || coop.detecting ||
        (draft.ai_tick && (DWORD)(now-draft.ai_tick)<145) ||
        (draft.options_tick && (DWORD)(now-draft.options_tick)<145)) return 1;
    const uint8_t *parent=rv_ptr(mm_base+0xf32838);
    if (!parent || !mm_readable(parent,0x518) || rv_ptr(parent)!=mm_base+0x698cd8) return 0;
    if (vs_u32(parent+0x514)==1) return 1;
    const uint8_t *child=rv_ptr(parent+0x2d0);
    return child && mm_readable(child,0x311) && rv_ptr(child)==mm_base+0x69b168 &&
        rv_ptr(child+0x2d8)==parent && child[0x310] && child[0x2f2]<=3;
}
static uint8_t coop_control(uint8_t *u) {
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    int live=u && coop_stage() && mm_readable(battle,0x2e50) && !battle[0x2e4e] &&
        rv_ptr(battle+0x48)==u && rv_actual(rv_units(battle),u);
    if (live) {
        AcquireSRWLockExclusive(&coop_lock);
        coop_restore_ai(battle);
        coop_select_teams(battle,u);
        ReleaseSRWLockExclusive(&coop_lock);
    }
    uint8_t ai = ((uint8_t (*)(uint8_t *))COOP_ENGINE(0x342670))(u);
    coop_observe(u, ai);
    if (live && !ai) {
        AcquireSRWLockExclusive(&coop_lock);
        if (coop_missing(coop_owner()) && coop_menu_busy()) coop.wait_actor=u;
        if (coop.wait_actor!=u && coop_takeover(battle,u)) ai=1;
        ReleaseSRWLockExclusive(&coop_lock);
    }
    return ai;
}
/* The game's command poll owns the transition out of manual input. Only
 * hand back an idle, uncommitted command. The native 44 branch returns to
 * state 4 just like completing the AI menu, without persisting a setting. */
static uint8_t coop_poll_command(uint8_t *cmd) {
    uint8_t result=((uint8_t (*)(uint8_t *))COOP_ENGINE(0x45f3b0))(cmd);
    if (result || !coop_stage() || vs_u16(cmd)) return result;
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    if (!battle || cmd!=battle+0x30 || battle[0x60] || battle[0x61] ||
        battle[0x62] || battle[0x2e4e]) return result;
    AcquireSRWLockExclusive(&coop_lock);
    uint8_t *u=rv_ptr(battle+0x48);
    if (u && u==coop.actor && rv_actual(rv_units(battle),u)) {
        int missing=coop_missing(coop_owner());
        if ((missing || coop.wait_actor==u) && coop_menu_busy()) {
            coop.wait_actor=u;
            coop.missing_since=0;
        } else if (coop.wait_actor==u) {
            /* Only start the grace period on the first idle battle poll.
             * Time spent choosing a player never counts against them. */
            coop.wait_actor=NULL;
            coop.missing_since=missing ? GetTickCount():0;
            if (missing) mm_log("Co-op: menu closed. Waiting 800 ms for the assigned pad.\r\n");
        } else if (missing && coop.missing_since && (DWORD)(GetTickCount()-coop.missing_since)>=800 &&
                   coop_takeover(battle,u)) {
            battle[0x60]=1;
            memset(cmd,0,8);cmd[0]=44;
            result=1;
        }
    }
    ReleaseSRWLockExclusive(&coop_lock);
    return result;
}
/* Check the engine's active battle on its own update, never on the device thread. */
static void coop_watch(void) {
    if (!coop_ready()) return;
#ifdef CUSTOM_VERSUS
    cv_watch();
#endif
    AcquireSRWLockExclusive(&coop_lock);
    if (coop.match && (coop.stage!=coop_stage() || coop.match!=rv_ptr(mm_base+0xd6ad30))) coop_reset(0);
    if (coop.opposition.interrupt && (!coop.match || !mm_readable(coop.match,0x50) ||
        rv_ptr(coop.match+0x48)!=coop.opposition.unit)) coop.opposition.interrupt=MP_NATIVE;
    if (coop.actor && (coop.stage != coop_stage() || rv_ptr(mm_base + 0xd6ad30) != coop.battle ||
        !mm_readable(coop.battle, 0x50) || rv_ptr(coop.battle + 0x48) != coop.actor))
        coop_idle();
    ReleaseSRWLockExclusive(&coop_lock);
}

/* The native mapper already applied stick dead zones and trigger thresholds.
 * Each 24-byte output contains a 20-byte payload and four device metadata bytes.
 * Never modify the physical state array, keyboard, mouse, or connection flags. */
_Static_assert(sizeof(MpSample) == 20, "XInput sample size");
/* Bind physical XInput slots to players separately from the tile rule.
 * A fresh button selects a device, swapping any previous assignment. */
static void coop_detect(void) {
    coop.detecting = coop.detecting ? 0 : coop_owner();
    coop.released = 0;
    coop.gate = (MpGate){0};
    coop_dirty();
}
static int cp_pad_input(unsigned connected,unsigned neutral,const MpSample pads[4]);
static enum MpInput coop_sample(unsigned connected,unsigned neutral,const MpSample pads[4],MpSample *command) {
    unsigned owner = coop_owner();
    if (cv_forming()) owner=cv_captain();
    else if (!owner && coop.versus) owner=coop.opposition.interrupt;
    /* Do not let the button used to claim a pad also confirm a formation. */
    if (coop.drain) {
        if ((coop.drain&connected&~neutral)) return MP_WAIT_RELEASE;
        coop.drain=0;
    }
    /* Only the drafting captain navigates. Detect Gamepad still needs
     * to see every connected pad so it can bind a different one. */
    unsigned menu_pads=connected;
    if (cv_forming() && !(draft.open==2 && coop.detecting))
        menu_pads=owner && owner<=4 ? connected&(1u<<coop.pad[owner-1]):0;
    if ((!cv_forming() || !cv.objective) && cp_pad_input(menu_pads,neutral,pads)) return MP_WAIT_RELEASE;
    if (coop.detecting && coop.detecting == owner) {
        owner=coop.detecting;
        unsigned pressed = 0;
        for (unsigned i=0;i<4;++i)
            if (pads[i].buttons && (connected & (1u<<i))) pressed |= 1u<<i;
        if (coop.released && pressed && !(pressed & (pressed-1))) {
            for (unsigned i=0;i<4;++i) if (pressed == (1u<<coop.pad[i])) {
                unsigned old = coop.pad[owner-1];
                coop.pad[owner-1] = coop.pad[i];
                coop.pad[i] = old;
                break;
            }
            if (draft.open) coop.drain=pressed;
            coop.detecting = 0;
            coop_dirty();
            char msg[100];
            snprintf(msg,sizeof msg,"Co-op: P1-P4 mapped to pads %u %u %u %u.\r\n",
                coop.pad[0]+1,coop.pad[1]+1,coop.pad[2]+1,coop.pad[3]+1);
            mm_log(msg);
        }
        coop.released = connected && !pressed;
        return MP_WAIT_RELEASE;
    }
    MpSample players[4];
    unsigned active=0, clear=0;
    for (unsigned i=0;i<4;++i) {
        unsigned slot=coop.pad[i];
        players[i]=pads[slot];
        if (connected&(1u<<slot)) active |= 1u<<i;
        if (neutral&(1u<<slot)) clear |= 1u<<i;
    }
    return mp_command(&coop.gate,owner,active,clear,players,command);
}
static void coop_filter(uint8_t *output) {
    uint8_t *pads = output + 0x60;
    unsigned connected = 0, neutral = 0;
    MpSample players[4], command = {0};
    for (unsigned i = 0; i < 4; ++i) {
        const uint8_t *pad = pads + 24*i;
        memcpy(&players[i], pad, sizeof players[i]);
        if (pad[20]) connected |= 1u << i;
        MpSample s = players[i];
        if (!(s.buttons || s.lx || s.ly || s.rx || s.ry)) neutral |= 1u << i;
    }
    AcquireSRWLockExclusive(&coop_lock);
    coop.polled=1;
    if (coop.connected != connected) {
        coop.connected = connected;
        coop_dirty();
        if (connected == 15) mm_log("Co-op: four XInput pads detected in game.\r\n");
    }
    enum MpInput result = coop_sample(connected,neutral,players,&command);
    if (!coop_missing(coop_owner())) coop.missing_since=0;
    else if (!coop.missing_since) coop.missing_since=GetTickCount();
    if (coop.result != result) {
        coop.result = result;
        coop_dirty();
        if (result == MP_DISCONNECTED) mm_log(coop_owner()==MP_P1 ?
            "Co-op: P1 keyboard backup.\r\n":"Co-op: waiting for pad or safe AI handoff.\r\n");
    }
    ReleaseSRWLockExclusive(&coop_lock);
    if (result == MP_PASS) return;
    for (unsigned i = 0; i < 4; ++i) memset(pads + i*24, 0, sizeof(MpSample));
    /* Feed one logical pad even when the game only listens to the first.
     * If it is disconnected, leave the active device in its actual slot. */
    for (unsigned i=0;i<4;++i) if (connected & (1u<<i)) {
        memcpy(pads+i*24,&command,sizeof command);
        break;
    }
}
static uintptr_t coop_pads(void *device, uint8_t *output) {
    uintptr_t result = coop_native_pads(device, output);
    if (coop_ready()) coop_filter(output);
    return result;
}

static void coop_caption(wchar_t *title, size_t cap) {
    if (!coop_ready()) return;
    size_t at = wcslen(title);
    if (at >= cap) return;
    AcquireSRWLockShared(&coop_lock);
    unsigned owner = coop_owner();
    if (cv_forming() && cv.free_for_all) swprintf(title+at,cap-at,L" | Free-for-All - P%u of %u",cv.pass,cv_armies());
    else if (cv_forming()) swprintf(title+at,cap-at,L" | Versus - Formation %u (P%u)",cv.pass,cv_captain());
    else if (coop.disabled) swprintf(title+at, cap-at, L" | Co-op off (F6)");
    else if (coop.detecting) {
        swprintf(title+at,cap-at,L" | P%u - %ls (Ctrl+F8 cancels)",coop.detecting,
                 !coop.connected ? L"connect a pad" : L"release, then press a button on your pad");
    } else if ((draft.board && draft.versus) || (coop.versus && coop.stage==coop_stage())) {
        if (cv.free_for_all && owner) swprintf(title+at,cap-at,L" | Free-for-All - P%u",owner);
        else if (owner) swprintf(title+at,cap-at,L" | Versus - P%u %ls%ls",owner,
            cp_member(cp_mask(coop.teams,1),owner)?L"party":L"enemies",coop_missing(owner)?L" (reconnecting)":L"");
        else if (coop.opposition.interrupt) swprintf(title+at,cap-at,L" | Versus - P%u (AI)",(unsigned)coop.opposition.interrupt);
        else if (coop.standin) swprintf(title+at,cap-at,L" | Versus - AI covering P%u",coop.standin);
        else swprintf(title+at,cap-at,L" | Versus - %u players",coop.teams.players);
    } else if (coop.arm_versus) {
        swprintf(title+at,cap-at,L" | Command Swap (Ctrl+F10 cancels)");
    } else if (coop.standin && coop_stage()) {
        swprintf(title+at,cap-at,L" | Co-op - AI covering P%u",coop.standin);
    } else if (owner) {
        const wchar_t *status = coop.result == MP_DISCONNECTED ? (owner==1?L" - keyboard":L" - AI pending") :
            coop.result == MP_WAIT_RELEASE ? L" - release controls" : L"";
        swprintf(title+at, cap-at, L" | Co-op P%u - square %u%ls - pad %u%ls", owner, coop.square,
                 coop.manual[coop.square-1] ? L" *" : L"", coop.pad[owner-1]+1, status);
    } else {
        unsigned n=0;
        for (unsigned i=0;i<4;++i) n+=(coop.connected>>i)&1;
        const wchar_t *mode = coop.players==4 ? L"columns" : coop.players==3 ? L"rows" : L"checkerboard";
        swprintf(title+at,cap-at,L" | Co-op - %uP %ls - %u pads%ls",coop.players,mode,n,
                 coop.rotation ? L" - rotated" : L"");
    }
    ReleaseSRWLockShared(&coop_lock);
}
static void coop_hotkey(const MSG *msg) {
    if (!coop_ready() || msg->message != WM_KEYDOWN || (msg->lParam & (1L << 30)) ||
        msg->wParam < VK_F6 || msg->wParam > VK_F9 || !msg->hwnd ||
        GetForegroundWindow() != GetAncestor(msg->hwnd, GA_ROOT)) return;
    AcquireSRWLockExclusive(&coop_lock);
    if (msg->wParam == VK_F8 && (GetKeyState(VK_CONTROL)&0x8000)) {
        coop_detect();
        ReleaseSRWLockExclusive(&coop_lock);
        return;
    }
    if (cv_forming() || draft.versus || (coop.versus && coop.stage==coop_stage() && !draft.board)) {
        /* A fixed-team match has no per-unit shortcuts or tile rotation. */
        ReleaseSRWLockExclusive(&coop_lock);
        return;
    }
    if (msg->wParam == VK_F6) coop.disabled = !coop.disabled;
    if (msg->wParam == VK_F7) {
        if (GetKeyState(VK_CONTROL)&0x8000) {
            coop_set_players(coop.players==4?2:coop.players+1);
            coop.teams=cp_resize_teams(coop.teams,coop.players);
        } else coop.rotation = (coop.rotation+1)%coop.players;
    }
    if (msg->wParam == VK_F8 && coop_owner())
        coop.manual[coop.square-1] = (enum MpOwner)(1+coop_owner()%coop.players);
    if (msg->wParam == VK_F9) coop_clear_choices();
    coop_owners();
    char line[128];
    snprintf(line, sizeof line, "Co-op: F%u, enabled %u players %u rotation %u square %u owner %u.\r\n",
             (unsigned)(msg->wParam - VK_F1 + 1), (unsigned)!coop.disabled, coop.players,coop.rotation,
             coop.square, (unsigned)coop_owner());
    mm_log(line);
    ReleaseSRWLockExclusive(&coop_lock);
}

static int coop_install(void) {
    const struct { unsigned site, target; void *callback; } sites[] = {
        {0x2f0817, 0x2d3e30, (void *)coop_start},
        {0x2f086e, 0x2f0bd0, (void *)coop_spawn},
        {0x36c0a6, 0x342670, (void *)coop_control},
    };
    uint8_t prior[3][5];
    memcpy(&coop_native_pads, mm_base + COOP_PAD_VT, sizeof coop_native_pads);
    if ((void *)coop_native_pads != mm_base + COOP_PAD_NATIVE ||
        memcmp(mm_base + 0x10a4ec, "\x48\x8d\x7a\x64", 4) ||
        memcmp(mm_base + 0x10a579, "\x48\x83\xc7\x18", 4)) return 0;
    for (unsigned i = 0; i < 3; ++i) {
        int32_t rel;
        memcpy(prior[i], mm_base + sites[i].site, 5);
        memcpy(&rel, prior[i]+1, sizeof rel);
        if (prior[i][0] != 0xe8 || sites[i].site + 5u + (unsigned)rel != sites[i].target)
            return 0;
    }
    uint8_t *relay = mm_near_page();
    if (!relay) return 0;
    for (unsigned i = 0; i < 3; ++i) mm_abs_jump(relay + 32*i, sites[i].callback);
    FlushInstructionCache(GetCurrentProcess(), relay, 96);
    for (unsigned i = 0; i < 3; ++i)
        if (!mm_speed_call(sites[i].site, 5, relay + 32*i)) goto undo;
    CoopPads handler = coop_pads;
    if (!mm_write(mm_base + COOP_PAD_VT, &handler, sizeof handler)) {
        mm_write(mm_base + COOP_PAD_VT, &coop_native_pads, sizeof coop_native_pads);
        goto undo;
    }
    InterlockedExchange(&coop_installed, 1);
    coop_dirty();
    mm_log("Co-op: All battles. Ctrl+F10 queues Versus, F6 enable/disable, F7 rotate, Ctrl+F7 player count, F8 switch unit, F9 clear overrides.\r\n");
    return 1;
undo:
    for (unsigned i = 0; i < 3; ++i) mm_write(mm_base + sites[i].site, prior[i], 5);
    return 0;
}
