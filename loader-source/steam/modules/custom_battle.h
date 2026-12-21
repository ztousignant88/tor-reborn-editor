/* Up to four passes through the game's own deployment board. Army indices are
 * stable across sorting, duplicate generics and changes of class filter. */
static int cv_drafting(void) {
    return cv_forming() && cv.stage && cv.stage==coop_stage() && cv.map;
}
static int cv_has(const CvFighter team[12],unsigned id) {
    for (int i=0;i<12;i++) if (team[i].army==id) return 1;
    return 0;
}
static int cv_taken(unsigned id) {
    for (unsigned t=0;t+1<cv.pass;t++) if (cv_has(cv.team[t],id)) return 1;
    return 0;
}
static uint8_t *cv_record(uint8_t *ui,unsigned i) {
    if (i>=ui[0x9dc] || i>=105) return NULL;
    uint8_t *r=rv_ptr(ui+0x250+8*i);
    return r && mm_readable(r,0xf4) && r[0xf1]<100?r:NULL;
}
static uint8_t *cv_find(uint8_t *ui,unsigned id) {
    for (unsigned i=0;i<ui[0x9dc];i++) {
        uint8_t *r=cv_record(ui,i);
        if (r && r[0xf1]+1u==id) return r;
    }
    return NULL;
}
static uintptr_t cv_filter(void *list,unsigned n) {
    if (cv.pass>1 && cv_drafting()) {
        uint8_t *ui=rv_ptr(mm_base+0xf335d0);
        if (ui && mm_readable(ui,0xa31) && list==rv_ptr(ui+0x238) && ui[0x9dc]<=105) {
            for (unsigned i=0;i<ui[0x9dc];i++) {
                uint8_t *r=cv_record(ui,i);
                if (r && !(r[0xf2]&0x80) && cv_taken(r[0xf1]+1u)) {
                    r[0xf2]|=0x80;
                    if (n) --n;
                }
            }
            ui[0xa30]=(uint8_t)n;
        }
    }
    return ((uintptr_t (*)(void *,unsigned))COOP_ENGINE(0x280320))(list,n);
}
static void cv_clear(uint8_t *ui) {
    uint8_t *board=rv_ptr(ui+0x5c0);
    if (board) ((void (*)(void *))COOP_ENGINE(0x4fe640))(board);
}
static void cv_preset(uint8_t *ui) {
    if (!cv_drafting()) {
        ((void (*)(void *))COOP_ENGINE(0x4950a0))(ui);
        return;
    }
    cv.seen=1;
    cv_clear(ui);
    if (cv.pass>1 && rv_ptr(ui+0x238))
        ((void (*)(void *))COOP_ENGINE(0x491850))(ui);
}
static int cv_collect(uint8_t *ui,CvFighter picks[12],unsigned *count) {
    uint8_t *board=rv_ptr(ui+0x5c0);
    if (!board || !mm_readable(board,0x2b8) || ui[0x9dc]>105) return 2;
    unsigned n=0;
    for (unsigned i=0;i<12;i++) {
        uint8_t *cell=rv_ptr(board+0x258+8*i);
        if (!cell || !mm_readable(cell,0x34a)) return 2;
        uint8_t *r=rv_ptr(cell+0x230);
        if (!r) continue;
        if (!mm_readable(r,0xf4) || r[0xf1]>=100 || (r[0xf2]&0x20)) return 2;
        unsigned id=1u+r[0xf1],x=cell[0x348],y=cell[0x349],sq=mp_square(x,y);
        uint8_t *ch=rv_ptr(r+0xe0);
        if (!sq || sq>12 || picks[sq-1].army || !ch || !mm_readable(ch,0x1b8) ||
            cv_find(ui,id)!=r || cv_has(picks,id) || cv_taken(id)) return 2;
        CvFighter *p=picks+sq-1;
        p->army=(uint8_t)id;p->x=(uint8_t)x;p->y=(uint8_t)y;
        memcpy(p->character,ch,sizeof p->character);
        ++n;
    }
    if (!n || n>cv_limit()) return 2;
    for (unsigned t=0;t+1<cv.pass;t++) for (unsigned i=0;i<12;i++)
        if (cv.team[t][i].army && !cv_find(ui,cv.team[t][i].army)) return 2;
    if (cv.pass<cv_armies()) {
        unsigned free_units=0;
        uint8_t seen[101]={0};
        for (unsigned i=0;i<ui[0x9dc];i++) {
            uint8_t *r=cv_record(ui,i);
            if (!r || !rv_ptr(r+0xe0) || (r[0xf2]&0x20)) continue;
            unsigned id=r[0xf1]+1u;
            if (!seen[id] && !cv_taken(id) && !cv_has(picks,id)) {seen[id]=1;++free_units;}
        }
        if (free_units<cv_armies()-cv.pass) return 1;
    }
    *count=n;
    return 0;
}
/* Preserve the native character, name, equipment and skills. Only edit the
 * temporary opposing copy. It has no campaign slot to write results to. */
static int cv_valid_art(unsigned sprite,unsigned actor) {
    return sprite && sprite!=0xffff && actor && actor!=0xffff;
}
/* A union supplies the game's sprite variants and tile colours independently
 * of the two storage sides. Party uses the native blue entry. The other
 * unions have the same colour on both sides of the union table. */
static const uint8_t cv_unions[4]={0,3,17,2}; /* blue, red, green, yellow */
static int cv_enemy(CvFighter *p,unsigned team) {
    if (team<1 || team>=cv_armies() || team>=4) return 0;
    unsigned faction=cv_unions[team];
    uint8_t *ch=p->character;
    ch[9]=ch[0x51]=0xff;
    ch[0x50]=2;ch[0x52]=(ch[0x52]&0xc0)|faction;
    /* Mirror copies use bit 6 and the alternate (+1000) template.
     * Use the native resolver so unique and creature art stays fixed. */
    ch[0x4e]&=~0x40;ch[0xa0]=CP_DEFAULT_AI;
    /* Reborn resolves the sprite and animation together. The word at
     * character+6 is not the animation ID on a formation character. */
    _Alignas(4) uint16_t art[2]={0};
    ((uint16_t *(*)(const uint8_t *,uint16_t *,unsigned,unsigned,unsigned,unsigned))
        COOP_ENGINE(0x335700))(ch,art,vs_u16(ch),ch[0x49],2,faction);
    if (!cv_valid_art(art[0],art[1])) {
        char line[128];
        snprintf(line,sizeof line,"Custom Versus: army %u template %u class %u unavailable sprite %u actor %u.\r\n",
                 cv.pass,(unsigned)vs_u16(ch),ch[0x49],art[0],art[1]);
        mm_log(line);
        return 0;
    }
    memcpy(ch+4,art,2);
    p->actor=art[1];
    ((void (*)(void *))COOP_ENGINE(0x330650))(ch);
    if (vs_u16(ch+0x12e)) memcpy(ch+0x10,ch+0x12e,2);
    return cv_valid_art(vs_u16(ch+4),p->actor);
}
/* A stock preload record has two banks of 50 resource references.
 * Keep one record per opposing formation so additional animation parts
 * cannot spill from a 36-fighter lineup into the scene's next field. */
static _Alignas(16) uint8_t cv_more_art[2][0x1a0];
static unsigned cv_art_banks;
static void cv_release_extra(void) {
    while (cv_art_banks) {
        uint8_t *extra=cv_more_art[--cv_art_banks];
        ((void (*)(void *))COOP_ENGINE(0x2f02b0))(extra);
    }
}
static void cv_scene_end(uint8_t *pre) {
    if (cv.scene && pre==cv.scene+0x1d820) cv_release_extra();
    ((void (*)(void *))COOP_ENGINE(0x2f02b0))(pre);
}
static void cv_preload(void) {
    if (!cv.scene || !mm_readable(cv.scene,0x1da80)) return;
    uint8_t *pre=cv.scene+0x1d820;
    cv_scene_end(pre);
    if (!cv.confirmed) return;
    for (unsigned t=1;t<cv_armies();t++) for (unsigned i=0;i<12;i++) if (cv.team[t][i].army) {
        const CvFighter *p=&cv.team[t][i];
        unsigned sprite=vs_u16(p->character+4);
        if (!cv_valid_art(sprite,p->actor)) continue;
        if (t>1) cv_art_banks=t-1;
        ((void (*)(void *,unsigned,unsigned))COOP_ENGINE(0x2efac0))
            (t>1?cv_more_art[t-2]:pre,sprite,p->actor);
    }
}
/* Run inside the stock roster reader, after it sets the count but before
 * it enumerates Training sprites. The outer reader is shared with Rivals. */
static void cv_scene(uint8_t *preloads) {
    uint8_t *scene=preloads-0x1d820;
    if (cv.stage && cv.stage==vs_u32(scene+0x1d80c) && (cv_forming() || cv.started)) {
        cv.scene=scene;
        memset(scene+0x1da70,0,4);
        cv_preload();
        mm_log("Custom Versus: replaced Training roster.\r\n");
    } else ((void (*)(void *))COOP_ENGINE(0x2f02b0))(preloads);
}
/* Keep the game's own Objectives curtain, title, sound, controller focus
 * and dismiss animation. Only the text and bonus rows belong to Versus.
 * Check every node before changing the page. No widgets survive dismissal. */
static int cv_objective_body(uint8_t *page) {
    if (!page || !mm_readable(page,0x12f8) || vs_u32(page+0x12f0)!=2) return 0;
    static const unsigned keys[]={
        0x020cf7a9,0x762af7ea, /* txt_win_02 and txt_win_04 */
        0x6fd67e86,0xf6df2f3c,0xe8a9da64,0x7f7b03ec /* bonus heading and three tasks */
    };
    uint8_t *nodes[sizeof keys/sizeof *keys];
    for (unsigned i=0;i<sizeof keys/sizeof *keys;i++) {
        uint8_t *node=((uint8_t *(*)(void *,unsigned))COOP_ENGINE(0x266360))(page+0x110,keys[i]);
        if (!node || node==mm_base+0xc98880 || !mm_readable(node,16)) return 0;
        void **vt=(void **)rv_ptr(node);
        if (!vt || !mm_readable(vt,16) || !vt[1]) return 0;
        if (i<2 && node!=rv_ptr(page+0x12e0+8*i)) return 0;
        nodes[i]=node;
    }
    for (unsigned i=0;i<sizeof keys/sizeof *keys;i++) {
        void **vt=(void **)rv_ptr(nodes[i]);
        ((void (*)(void *,int,int))vt[1])(nodes[i],0,1);
    }
    return 1;
}
static void cv_objectives(int priority) {
    ((void (*)(int))COOP_ENGINE(0x4f5ac0))(priority);
    if (!cv_drafting()) return;
    int drawn=cv_objective_body(rv_ptr(mm_base+0xf3a9e8));
    AcquireSRWLockExclusive(&coop_lock);
    cv.objective=drawn;
    cv.opacity=cv.close_from=0;
    ReleaseSRWLockExclusive(&coop_lock);
    mm_log(!drawn?"Custom Versus: native objectives fallback.\r\n":
           "Custom Versus: team Objectives opened.\r\n");
}
/* Reborn advances menus on its UI clock (0x278668), including when game
 * speed changes. AtStart01/02 and AtStart all run for 420 ticks. Their
 * heading clears the first line at 24 and fades at 325/355/385. A skip
 * starts a separate 20-tick AtStartEnd animation with a new start time.
 * Never read a menu object from Present. */
static unsigned cv_sheet_alpha(uint8_t *page,unsigned now) {
    unsigned age=now-vs_u32(page+0x44),duration=vs_u32(page+0x40);
    if (page[0xa1]==2) {
        if (!cv.close_from) cv.close_from=cv.opacity+1;
        if (!duration || age>=duration) return 0;
        return (cv.close_from-1)*(duration-age)/duration;
    }
    if (page[0xa1]!=1 || !duration || age>=duration) return 0;
    unsigned frame=(unsigned)((uint64_t)age*420/duration);
    unsigned tasks=vs_u32(page+0x12d8);
    unsigned fade=tasks<=1?325:tasks==2?355:385;
    if (frame<=24 || frame>=fade+20) return 0;
    if (frame<44) return (frame-24)*255/20;
    return frame<=fade?255:(fade+20-frame)*255/20;
}
static uint8_t cv_objectives_done(void) {
    if (cv_forming() && cv.queued) {
        /* Opening from inside To Battle! lets its confirmation reach
         * the new sheet's skip handler in the very same input update.
         * Wait in stock state 17 for fresh polls with no OK/Back edge.
         * The pad router independently drains held controller buttons. */
        unsigned edge=(mm_base[0xce1a24]|mm_base[0xce1a48])&3;
        cv.quiet=edge?0:cv.quiet+1;
        if (++cv.queued<=6 || (cv.quiet<2 && cv.queued<=60)) return 0;
        if (rv_ptr(mm_base+0xf3a9e8) && !((uint8_t (*)(void))COOP_ENGINE(0x4f87a0))()) return 0;
        cv.queued=0;
        cv_objectives(-15);
        return 0;
    }
    uint8_t done=((uint8_t (*)(void))COOP_ENGINE(0x4f87a0))();
    if (!cv_forming()) return done;
    unsigned alpha=0;
    uint8_t *page=rv_ptr(mm_base+0xf3a9e8);
    if (!done && cv.objective && page && mm_readable(page,0x12f8) && vs_u32(page+0x12f0)==2)
        alpha=cv_sheet_alpha(page,((unsigned (*)(void))COOP_ENGINE(0x26de40))());
    AcquireSRWLockExclusive(&coop_lock);
    cv.opacity=alpha;
    if (done) {
        cv.objective=0;
        coop.drain=coop.connected;
    }
    ReleaseSRWLockExclusive(&coop_lock);
    return done;
}
static void cv_replay_objectives(uint8_t *ui) {
    /* Same state 17 as the first formation. The stock exit path restores
     * board focus and releases the matching input group at 0x495777. */
    ((void (*)(unsigned,unsigned))COOP_ENGINE(0x3295e0))(3,15);
    ui[0x9d9]=17;
    ((void (*)(unsigned))COOP_ENGINE(0x2ea490))(0);
    ((void (*)(void *))COOP_ENGINE(0x491c80))(ui);
    cv.queued=1;
    cv.quiet=0;
}
static uint8_t cv_confirm(uint8_t *ui) {
    if (cv_forming() && cv.objective) return 1;
    uint8_t invalid=((uint8_t (*)(void *))COOP_ENGINE(0x4919c0))(ui);
    if (!cv_drafting()) return invalid;
    cv.confirmed=0;
    if (invalid) return invalid;
    CvFighter picks[12]={0};
    unsigned side=cv.pass-1,n=0;
    int warning=cv_collect(ui,picks,&n);
    if (!warning && side) {
        for (unsigned i=0;i<12;i++) if (picks[i].army && !cv_enemy(&picks[i],side)) {
            warning=3;
            break;
        }
    }
    AcquireSRWLockExclusive(&coop_lock);
    if (!warning) for (unsigned i=0;i<12;i++) if (picks[i].army)
        picks[i].owner=(uint8_t)cv_player(picks[i].army,i);
    cv.warning=warning;
    ReleaseSRWLockExclusive(&coop_lock);
    if (warning || cv.pass<cv_armies()) ui[0x9e5]=0;
    if (warning) {
        mm_log(warning==1?"Custom Versus: reserve units for later players.\r\n":"Custom Versus: invalid formation.\r\n");
        return 1;
    }
    memcpy(cv.team[side],picks,sizeof picks);
    cv.count[side]=n;
    if (cv.pass<cv_armies()) {
        AcquireSRWLockExclusive(&coop_lock);
        cv.pass++;
        /* Confirmed owners are frozen in cv.team. Overrides belong only
         * to the captain currently arranging units. */
        memset(cv.assigned,0,sizeof cv.assigned);
        cv.objective=1;
        cv.opacity=0;
        coop.drain=coop.connected;coop.gate=(MpGate){0};
        draft.view.tick=0;
        coop_dirty();
        ReleaseSRWLockExclusive(&coop_lock);
        cv_clear(ui);
        memset(ui+0x9f4,0,4);memset(ui+0x9fc,0,4);
        ((void (*)(void *))COOP_ENGINE(0x491850))(ui);
        cv_replay_objectives(ui);
        char line[130];
        snprintf(line,sizeof line,"Custom Versus: army %u locked %u. P%u sees %u of %u.\r\n",
                 side+1,n,cv_captain(),ui[0xa30],ui[0x9dc]);
        mm_log(line);
        return 1;
    }
    cv.confirmed=1;
    cv_preload();
    mm_log("Custom Versus: all armies ready.\r\n");
    return 0;
}
/* The campaign deployment buffer must contain the party side only. Both
 * the keyboard shortcut and the sidebar normally write the current board. */
static void cv_commit(uint8_t *ui) {
    if (!cv_drafting()) {
        ((void (*)(void *))COOP_ENGINE(0x4951e0))(ui);
        return;
    }
    if (cv.pass!=cv_armies() || !cv.confirmed) return;
    ((void (*)(void))COOP_ENGINE(0x481140))();
    for (unsigned i=0;i<12;i++) {
        CvFighter *p=cv.team[0]+i;
        if (p->army) ((void (*)(void *,int,int))COOP_ENGINE(0x480fb0))(cv_find(ui,p->army),p->x,p->y);
    }
}
static void cv_opponents(uint8_t *scene,uint8_t *battle,void *party,unsigned side,unsigned limit,void *seed) {
    if (!cv.started || cv.stage!=coop_stage() || side!=2 || !cv.map) {
        ((void (*)(void *,void *,void *,unsigned,unsigned,void *))COOP_ENGINE(0x2f0ca0))
            (scene,battle,party,side,limit,seed);
        return;
    }
    unsigned made=0,total=0;
    for (unsigned t=1;t<cv_armies();t++) for (unsigned i=0;i<12;i++) if (cv.team[t][i].army) {
        ++total;
        uint8_t *u=((uint8_t *(*)(void *,void *,void *,unsigned,unsigned))COOP_ENGINE(0x2f0bd0))
            (scene,battle,cv.team[t][i].character,cv_position(t,cv_slot(t,i)),cv_facing(t));
        if (u) {
            ((void (*)(void *,int))COOP_ENGINE(0x334b70))(u+VS_CHARACTER,u[VS_UNIT_SLOT]);
            cv_bind(u,t+1,cv.team[t][i].owner);
            ++made;
        }
    }
    char line[132];
    if (cv.free_for_all) cv.battle=battle;
    snprintf(line,sizeof line,"Custom Versus: node %u field %u, %u armies, party %u, opponents %u of %u.\r\n",
        cv.node,cv.map->id,cv_armies(),cv.count[0],made,total);
    mm_log(line);
}

/* Keep all copies in the enemy storage bank. Reborn's relationship
 * query returns 0 for friendly, 1 for hostile and -1 for neutral. An
 * enchanted actor already has the opposite answer. Only invert the
 * relationship between two different drafted enemy armies. Simulation
 * copies retain their slot and character key, not their actor address. */
static int cv_relation(void *ctx,const uint8_t *actor,const uint8_t *target,void *data) {
    int native=((int (*)(void *,const uint8_t *,const uint8_t *,void *))COOP_ENGINE(0x3c4a10))
        (ctx,actor,target,data);
    if (!cv.free_for_all || !cv.started || !cv.battle || cv.battle!=rv_ptr(mm_base+0xd6ad30) ||
        !actor || !target || actor==target || actor[0x188]!=2 || target[0x188]!=2 || (unsigned)native>1) return native;
    unsigned a=cv_army(actor),b=cv_army(target);
    return a>1 && b>1 && a!=b ? 1-native:native;
}
static int cv_live_match(const uint8_t *battle) {
    return cv.free_for_all && cv.started && battle && battle==cv.battle &&
        battle==rv_ptr(mm_base+0xd6ad30) && cv.stage==coop_stage() && !battle[0x2e4e];
}
/* Use the same presence and ability predicates as the stock victory
 * counter. Downed fighters never keep a side alive by themselves. */
static unsigned cv_survivors(const uint8_t *pool) {
    unsigned mask=0;
    for (unsigned i=0;i<battle_capacity_unit_count();i++) {
        const uint8_t *u=pool+i*VS_UNIT_STRIDE;
        if (!u[0x10] || u[VS_UNIT_SLOT]!=i) continue;
        unsigned side=cv_army(u);
        if (!side || side>cv_armies() || cp_member(mask,side)) continue;
        if (((uint8_t (*)(const void *))COOP_ENGINE(0x342860))(u) &&
            ((uint8_t (*)(const void *))COOP_ENGINE(0x3427b0))(u)) mask|=1u<<(side-1);
    }
    return mask;
}
static uint8_t cv_defeat(uint8_t *battle) {
    if (cv_live_match(battle) && vs_u32(battle+0x1a2c)) {
        const uint8_t *pool=rv_units(battle);
        if (pool) {
            unsigned sides=cv_survivors(pool);
            return !(sides&1) && cp_size(sides)<=1;
        }
    }
    return ((uint8_t (*)(void *))COOP_ENGINE(0x362e30))(battle);
}
static unsigned cv_opposition_count(uint8_t *pool,unsigned mask) {
    /* These three call sites only test for zero. A mutual wipe must
     * follow a single result path, never both Victory and Defeat. */
    if (pool && cv_live_match(cv.battle) && pool==rv_ptr(cv.battle+0x1b48) && (mask==4 || mask==12))
        return cv_survivors(pool)!=1;
    return ((unsigned (*)(void *,unsigned))COOP_ENGINE(0x3753d0))(pool,mask);
}
static const void *cv_result_text(uint8_t *battle,const void *stock) {
    static const char *const lines[]={"Draw! No army remains.","Player 1 wins!","Player 2 wins!",
                                     "Player 3 wins!","Player 4 wins!"};
    if (!cv_live_match(battle)) return stock;
    const uint8_t *pool=rv_units(battle);
    if (!pool) return stock;
    unsigned sides=cv_survivors(pool);
    if (cp_size(sides)>1) return stock;
    const char *winner=lines[cp_nth(sides,0)];
    char msg[88];
    snprintf(msg,sizeof msg,"Free-for-All: %s\r\n",winner);
    mm_log(msg);
    return winner;
}
typedef void (*CvResult)(uint8_t *,int,const void *,int,uint8_t);
static void cv_result_win(uint8_t *battle,int type,const void *stock,int speed,uint8_t focus) {
    ((CvResult)COOP_ENGINE(0x2eaba0))(battle,type,cv_result_text(battle,stock),speed,focus);
}
static void cv_result_loss(uint8_t *battle,int type,const void *stock,int speed,uint8_t focus) {
    ((CvResult)COOP_ENGINE(0x2ea9e0))(battle,type,cv_result_text(battle,stock),speed,focus);
}
