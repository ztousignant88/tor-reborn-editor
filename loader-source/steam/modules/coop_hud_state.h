/* The inspected unit and the actor are different when moving the map
 * cursor. Both must still belong to the same live army at commit time.
 * Call on the game thread with the multiplayer lock held. */
static int coop_same_army(uint8_t *battle,const uint8_t *target) {
    if (!battle || battle!=coop.match || !coop.versus || coop.stage!=coop_stage() ||
        !mm_readable(battle,0x2e50) || battle[0x2e4e]) return 0;
    uint8_t *actor=rv_ptr(battle+0x48),*pool=rv_units(battle);
    return rv_actual(pool,actor) && rv_actual(pool,target) && coop_selected_actor(battle,actor) &&
        coop_mask(coop_team(actor)) && coop_team(actor)==coop_team(target);
}
/* The two inspection paths hard-code side 1 as friendly. Change only the
 * 32-byte stack request for Condition/Back (1) vs Condition/AI/Back (2).
 * The mouse measures the same request before it places the popup. */
static void coop_inspect_layout(uint8_t *request) {
    if (request[9]!=1 && request[9]!=2) return;
    AcquireSRWLockExclusive(&coop_lock);
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    if (coop.versus && battle && battle==coop.match && coop_stage()==coop.stage) {
        uint8_t *u=rv_ptr(request);
        request[9]=coop_same_army(battle,u)?2:1;
        if (request[9]==2 && !coop_vs_player(u)) coop_allocate(battle);
    }
    ReleaseSRWLockExclusive(&coop_lock);
}
static void *coop_inspect_measure(void *out,uint8_t *request) {
    coop_inspect_layout(request);
    return ((void *(*)(void *,void *))COOP_ENGINE(0x45f410))(out,request);
}
static void coop_inspect_open(uint8_t *request) {
    coop_inspect_layout(request);
    ((void (*)(void *))COOP_ENGINE(0x45fa60))(request);
}

/* The turn-start check does not run again when the player changes the
 * acting unit's AI. Follow Reborn's command commit, including resuming
 * Manual on a turn that started under disconnect cover. Never re-route
 * the current player's input when inspecting a different fighter. */
static void coop_commit_profile(uint8_t *u,int profile) {
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    unsigned stage=coop_stage();
    int live=stage && u && mm_readable(battle,0x2e50) && !battle[0x2e4e] &&
        rv_actual(rv_units(battle),u);
    unsigned team=0,player=0;
    int write=profile;
    if (live) {
        AcquireSRWLockExclusive(&coop_lock);
        if (coop.versus && stage==coop.stage) {
            if (!coop_same_army(battle,u)) {
                coop.transfer.key=0;
                ReleaseSRWLockExclusive(&coop_lock);
                mm_log("Versus: rejected order outside the acting army.\r\n");
                return;
            }
            team=coop_team(u);
            if (!coop_vs_player(u)) coop_allocate(battle);
            if (!profile && coop.transfer.key==coop_key(u) &&
                cp_member(coop_mask(team),coop.transfer.player)) {
                coop.roster[u[VS_UNIT_SLOT]].player=coop.transfer.player;
                if (u==coop.actor) {
                    coop.gate=(MpGate){0};
                    coop.missing_since=0;
                }
            }
            coop.transfer.key=0;
            player=coop_vs_player(u);
        }
        if (team>=2) {
            /* Manual restores the enemy's own fallback, even if the player
             * chose several different AI types before taking it back. */
            unsigned i=u[VS_UNIT_SLOT];
            uint8_t original=coop_ordered_ai(u)?coop.enemy_ai[i].original:u[CP_UNIT_AI];
            coop.enemy_ai[i].key=coop_key(u);
            coop.enemy_ai[i].original=original;
            coop.enemy_ai[i].order=(uint8_t)profile;
            if (!profile) write=original?original:CP_DEFAULT_AI;
        }
        if (coop.auto_battle==battle && coop.auto_unit==u && coop.auto_key==coop_key(u)) {
            coop.auto_unit=coop.auto_battle=NULL;
            coop.standin=0;
        }
        ReleaseSRWLockExclusive(&coop_lock);
    }
    ((void (*)(uint8_t *,int))COOP_ENGINE(0x343c90))(u,write);
    if (!live) return;
    if (team) {
        char line[128];
        snprintf(line,sizeof line,"Versus: stage %u slot %u side %u P%u chose %s (profile %d).\r\n",
            stage,u[VS_UNIT_SLOT],team,player,profile?"AI":"Manual",write);
        mm_log(line);
    }
    if (rv_ptr(battle+0x48)!=u || (!team && !coop_assignable(u+VS_CHARACTER))) return;
    if (team) {
        AcquireSRWLockExclusive(&coop_lock);
        coop_select_teams(battle,u);
        ReleaseSRWLockExclusive(&coop_lock);
    }
    uint8_t ai=((uint8_t (*)(uint8_t *))COOP_ENGINE(0x342670))(u);
    coop_observe(u,ai);
}
/* This separate command step persists an army member's AI choice.
 * An opposing fighter's slot must never address the campaign roster. */
static void coop_save_profile(uint8_t *b,uint8_t *u) {
    if (u && b && b==rv_ptr(mm_base+0xd6ad30) && coop_stage()) {
        AcquireSRWLockShared(&coop_lock);
        int enemy=coop.versus && coop.stage==coop_stage() && (cv.free_for_all || u[0x188]!=1 || !coop_same_army(b,u));
        ReleaseSRWLockShared(&coop_lock);
        if (enemy) return;
    }
    ((void (*)(uint8_t *,uint8_t *))COOP_ENGINE(0x36d0a0))(b,u);
}
/* The two AT markers use the committed manual turn. The unit panel works
 * independently, including while an enemy has the turn. */
static enum MpOwner coop_hud_turn(const uint8_t *unit) {
    enum MpOwner owner = MP_NATIVE;
    AcquireSRWLockShared(&coop_lock);
    if (unit && unit == coop.actor && coop.battle && coop.stage == coop_stage() &&
        coop.battle == rv_ptr(mm_base + 0xd6ad30) && rv_ptr(coop.battle + 0x48) == unit)
        owner = coop_owner();
    ReleaseSRWLockShared(&coop_lock);
    return owner;
}

static enum MpOwner coop_hud_unit(const uint8_t *ch) {
    unsigned stage = coop_stage();
    if (!stage || !ch) return MP_NATIVE;
    uint8_t *battle = rv_ptr(mm_base + 0xd6ad30);
    const uint8_t *pool = battle ? rv_units(battle) : NULL;
    if (!pool) return MP_NATIVE;
    enum MpOwner owner = MP_NATIVE;
    uint64_t identity = ((uint64_t)vs_u32(ch + 4) << 24) | ((uint64_t)vs_u16(ch) << 8);
    AcquireSRWLockShared(&coop_lock);
    if (coop.versus && stage==coop.stage && battle==coop.match && !battle[0x2e4e]) {
        /* Never associate a copy of an enemy template with a second
         * generic of the same name. Only the live actor is unambiguous. */
        const uint8_t *u=(const uint8_t *)((uintptr_t)ch-VS_CHARACTER);
        if (rv_actual(pool,u)) {
            owner=coop_vs_player(u);
            if (coop_ordered_ai(u)) owner=MP_NATIVE;
            else if (u==rv_ptr(battle+0x48)) owner=u==coop.actor?coop_owner():MP_NATIVE;
            else if (owner>1 && (!coop.polled || coop_missing(owner))) owner=MP_NATIVE;
        }
    } else if (!coop.disabled && stage == coop.stage && coop_assignable(ch) && !ch[0xa0]) {
        for (unsigned i = 0; i < MP_SQUARES; ++i) {
            uint64_t id = coop.seats[i].actor;
            if (!id || (id & ~UINT64_C(255)) != identity) continue;
            unsigned slot = (unsigned)(id & 255) - 1;
            if (slot >= battle_capacity_unit_count()) continue;
            const uint8_t *u = pool + slot * VS_UNIT_STRIDE;
            if (!rv_actual(pool,u) || coop_key(u) != id || u[0x188] != 1 || u[0x1d8]) continue;
            if (ch == u + VS_CHARACTER) {
                owner = coop.seats[i].owner;
                break;
            }
            /* Some panels use a copy. Match only unambiguous army records. */
            if (!vs_u32(ch + 4)) continue;
            if (owner != MP_NATIVE) {
                owner = MP_NATIVE;
                break;
            }
            owner = coop.seats[i].owner;
        }
    }
    ReleaseSRWLockShared(&coop_lock);
    return owner;
}

/* Both command layouts read the stored profile directly for their icon.
 * An enemy retains its fallback even while under manual control. */
static unsigned coop_command_profile(uint8_t *u) {
    unsigned profile=((unsigned (*)(uint8_t *))COOP_ENGINE(0x340620))(u);
    return profile && u[0x188]==2 && coop_hud_unit(u+VS_CHARACTER) ? 0:profile;
}
/* The AI unlock flag is also queried by story menus. Only these battle
 * command lists can expose the row early. Never change a progress flag. */
static uint8_t coop_ai_available(void *flags) {
    uint8_t available=((uint8_t (*)(void *))COOP_ENGINE(0x2cd7b0))(flags);
    if (available || !coop_stage()) return available;
    AcquireSRWLockShared(&coop_lock);
    uint8_t *b=rv_ptr(mm_base+0xd6ad30);
    int show=coop.versus && !coop.disabled && b && b==coop.match && coop.stage==coop_stage() &&
        mm_readable(b,0x2e50) && !b[0x2e4e] && !b[0x61] && coop.opposition.unit==rv_ptr(b+0x48) &&
        rv_actual(rv_units(b),coop.opposition.unit) && coop_mask(coop_team(coop.opposition.unit));
    ReleaseSRWLockShared(&coop_lock);
    return show;
}
/* In the native 16-entry queue the same actor can appear several times.
 * +f8 is the one-based turn number. Never mark a later occurrence. */
static int coop_hud_row(const uint8_t *rows, unsigned count) {
    if (!rows || count != 16) return -1;
    for (unsigned i = 0; i < count; ++i)
        if (rows[0x100*i + 0xf8] == 1) return (int)i;
    return -1;
}
