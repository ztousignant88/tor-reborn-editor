/* Steam 1.0.8. Returning foes can spend a turn withdrawing. AI runs on a
 * simulation copy. Only the live turn jobs commit the decision. */
#ifndef TOR_RIVAL_RETREAT_H
#define TOR_RIVAL_RETREAT_H
extern int psp_owns_planner;
static uint8_t *rv_ptr(const void *p){
    uint8_t *value;memcpy(&value,p,sizeof value);return value;
}
static unsigned rv_edge_distance(uint32_t tile){
    unsigned x=tile&65535,y=tile>>16;
    if(x>=rv_width||y>=rv_height)return UINT32_MAX;
    unsigned dx=rv_width-1-x,dy=rv_height-1-y;
    if(dx>x)dx=x;
    if(dy>y)dy=y;
    return dx<dy?dx:dy;
}
static int rv_at_exit(const uint8_t *unit){
    uint32_t xy=rv_u32(unit+0x14);
    if(!ra_ready)return ra_legacy()&&!rv_edge_distance(xy);
    return ra_board(rv_ptr(unit+0x728))&&ra_exit(ra_cell(xy));
}
static int rv_exit_costs(const uint8_t *actor,const uint8_t *pool,uint16_t *cost){
    const uint8_t *battle=rv_ptr(actor+0x728);
    if(!pool||!ra_board(battle)||!ra.width)return 0;
    const uint8_t *board=rv_ptr(battle+0x1b70);
    uint8_t blocked[1024]={0};
    unsigned home=ra_cell(rv_u32(actor+0x14));
    if(home>=1024||(home&31)>=ra.width||home/32>=ra.height)return 0;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        const uint8_t *u=pool+j*VS_UNIT_STRIDE;
        if(!u[0x10]||u==actor||u[VS_CHARACTER+10]==1)continue;
        unsigned c=ra_cell(rv_u32(u+0x14));if(c<1024)blocked[c]=1;
    }
    int gates=0;
    for(unsigned i=0;i<1024;i++){
        if(i!=home&&(rv_ptr(board+24*i)||rv_ptr(board+24*i+8)))blocked[i]=1;
        int gate=ra_exit(i)&&!blocked[i];
        if(gate)gates++;
        if(cost)cost[i]=gate?0:65535;
    }
    if(!gates)return 0;
    /* The turn-start decision only needs an open exit. Our conservative
     * placement grid cannot tell us all the tiles Reborn lets a ninja cross. */
    if(!cost)return 1;
    ra_flood(cost,actor[VS_CHARACTER+0x4b],blocked);
    for(unsigned i=0;i<1024;i++)if(blocked[i]||!ra_ground(i))cost[i]=65535;
    if(cost[home]==65535){
        /* From a disconnected tile, prefer any native move onto a known
         * escape route. Otherwise use distance to an open gate to break
         * ties between disconnected positions. This only ranks the game's
         * legal moves. It never changes the actor's movement or exit tiles. */
        uint16_t remaining[1024];
        for(unsigned i=0;i<1024;i++)remaining[i]=cost[i]?65535:0;
        ra_flood(remaining,MM_MOVE_FLY,blocked);
        for(unsigned i=0;i<1024;i++)
            if(cost[i]==65535&&remaining[i]!=65535&&!blocked[i]&&(i==home||ra_ground(i)))
                cost[i]=1024+remaining[i];
    }
    return 1;
}
static unsigned rv_withdrawal(const uint8_t *actor){
    if(!ra_ready)return ra_legacy()&&rv_edge_distance(rv_u32(actor+0x14))!=UINT32_MAX?RV_RUN:0;
    if(rv_exit_costs(actor,rv_units(rv_ptr(actor+0x728)),NULL))return RV_RUN;
    /* A zero stone setting means this rival must stand and fight. */
    return rv_rules.shiftChance?RV_STONE:0;
}
/* A class chooses how to leave only after a retreat qualifies. Race,
 * other traits and a summoner's donor table do not confer necromancy.
 * The Templar versions share the same class-specific effects. */
static unsigned rv_exit_style(unsigned job){
    job=rv_base_job(job);
    if(job==11||job==91)return RH_SMOKE;
    if(job==16||job==17||job==96)return RH_PLUME;
    return RH_STONE;
}
static unsigned rv_exit_record(const RvMember *m){
    return m->turn_flags&RV_STONE?rv_exit_style(m->who.row[6]):RH_FOOT;
}
static unsigned rv_exit_fate(const RvMember *m){
    switch(rv_exit_record(m)){
    case RH_PLUME:return RV_PLUMED;
    case RH_SMOKE:return RV_VANISHED;
    case RH_STONE:return RV_SHIFTED;
    default:return RV_FLED;
    }
}
static void *rv_escape_visual(uint8_t *battle,uint8_t *unit,unsigned id,unsigned style);
static int rv_retreat_trial(void){
    return rv_rules.test&&rv_pending.stage==220&&rv_pending.count==2&&
        rv_pending.members[0].who.meetings==2&&rv_pending.members[1].who.meetings==2&&
        rv_return_trial(&rv_cast,&rv_rules,220);
}
static unsigned rv_escape_mode(const RvMember *m,const uint8_t *unit){
    if(!m||!m->who.meetings||!unit[0x10]||!rv_u16(unit+0x148)||
       m->slot!=unit[VS_UNIT_SLOT]||m->slot>=battle_capacity_unit_count()||
       (m->turn_flags&(RV_SENT|RV_LEFT)))return 0;
    /* Charm, Bewitched, Spendthrift and Paranoia control the unit's turn. */
    if(rv_u16(unit+VS_CONDITIONS)&(psp_owns_planner?0x1e0:0x20))return 0;
    const RvPursuit *plan=rv_pending.plans+(m-rv_pending.members);
    if(plan->goal.mode==RV_HUNT&&plan->fulfilled)return RV_STONE;
    unsigned intent=m->turn_flags&(RV_RUN|RV_STONE);
    if(intent)return intent==RV_RUN&&ra_ready?rv_withdrawal(unit):intent;
    if(rv_has(&m->who,RV_DARK_CALL)&&rv_summon_drill()){
        unsigned maxhp=rv_u16(unit+VS_CHARACTER+0x12e);
        return maxhp&&100u*rv_u16(unit+0x148)<=30u*maxhp?RV_STONE:0;
    }
    if(rv_rules.test){
        if(!rv_retreat_trial()||!rv_width)return 0;
        const uint8_t *xy=m->who.row+10;
        return rv_edge_distance(xy[0]|((uint32_t)xy[1]<<16))==0?RV_STONE:RV_RUN;
    }
    unsigned hp=rv_u16(unit+0x148),maximum=rv_u16(unit+VS_CHARACTER+0x12e);
    if(!maximum||100u*hp>rv_rules.retreatHP*maximum)return 0;
    /* Same roll on every forecast, replay or turn. Neither retries nor
     * hovering on an actor can consume campaign or game randomness. */
    uint32_t seed=rv_cast.seed^(m->who.id*0x9e3779b9u)^rv_pending.signature^
                  ((rv_cast.seq+1u)*0x6d2b79f5u);
    if(!rv_roll(&seed,rv_rules.retreatChance))return 0;
    if(rv_exit_style(m->who.row[6])!=RH_STONE||rv_roll(&seed,rv_rules.shiftChance))return RV_STONE;
    return rv_withdrawal(unit);
}
/* Look up the saved relationship, even after the leader's actor has
 * been recycled. A recruited companion no longer belongs to this side. */
static RvMember *rv_follower(const uint8_t *u){
    const uint8_t *ch=u+VS_CHARACTER;
    RvMember *m=rv_partner(ch);
    if(!m||!m->who.meetings||u[VS_UNIT_SLOT]>=battle_capacity_unit_count()||
       !u[0x10]||ch[10]||!rv_u16(u+0x148)||
       (u[VS_CONDITIONS]&7)||u[0x188]==1)return NULL;
    unsigned k=rv_pet_key(&rv_pending,ch),kind=rv_pet_kind(&rv_pending,k);
    if(kind==RV_SHADE||(*rv_pet_flags(&rv_pending,k)&(RV_PET_SENT|RV_PET_LEFT|RV_REACTED|RV_PET_LOST)))return NULL;
    unsigned job=rv_job(&m->who),race=rv_u16(ch);
    /* A Lich is the necromancer's rare ally. Only ordinary undead
     * retainers stay to cover their master's escape. */
    if(kind!=RV_LICH&&(job==16||job==17)&&(rv_undead_family(kind)||
       (race>=183&&race<=198)||rv_companions[k][30]==1))return NULL;
    return m;
}
/* A runner can follow as soon as the order is given. Wait for a confirmed
 * Shift Stone before spending another. Never reroll the leader's decision
 * or ask a companion to meet a second HP threshold. */
static unsigned rv_follow_mode(const RvMember *m,const uint8_t *u){
    if(!m||(rv_u16(u+VS_CONDITIONS)&(psp_owns_planner?0x1e0:0x20)))return 0;
    if(rv_pending.plans[m-rv_pending.members].outcome==RV_STONE_FADE)return RV_STONE;
    unsigned intent=m->turn_flags&(RV_RUN|RV_STONE);
    if(intent==RV_STONE)return (m->turn_flags&RV_LEFT)?RV_STONE:0;
    if(intent!=RV_RUN)return 0;
    return rv_exit_style(u[VS_CHARACTER+0x49])==RH_STONE?RV_RUN:RV_STONE;
}
static const char *rv_parting(const RvEncounter *e,const RvMember *m,unsigned mode){
    RvVoice speaker=rv_voice(e,m);
    int fulfilled=e->plans[m-e->members].fulfilled;
    if(rv_full_mad(&m->who,speaker))
        return rv_personal(&m->who,RV_MAD_EXIT);
    const char *words=rv_voice_exit(speaker,mode,fulfilled);
    if(words)return words;
    const RvPerson *p=&m->who;
    if(p->id)return rv_personal(p,mode==RV_STONE?RV_STONE_EXIT:RV_FOOT_EXIT);
#define RV_NL "\xef\xa3\xbf\x80"
    static const char *const stone[]={
        "Hold them a moment longer!" RV_NL "Where's that damned stone?",
        "You had me there. A pity" RV_NL "I had this.",
        "Forgive me, lads." RV_NL "I've but the one stone.",
        "A month's pay for a bit of rock." RV_NL "Cheap at twice the price."
    };
    static const char *const run[]={
        "Fall back! I'll draw them off." RV_NL "Go, while you can!",
        "Keep the field, then!" RV_NL "I'll keep my head.",
        "I've buried enough friends here." RV_NL "I'm for home.",
        "If they mean to have my hide," RV_NL "let them run for it!"
    };
    static const char *const again[]={
        "See to the wounded!" RV_NL "I'll find my own way clear.",
        "This seems as good a time as any" RV_NL "to bid you good day.",
        "I gave my word I'd come home." RV_NL "I mean to keep it.",
        "You'll have to do better." RV_NL "A little better, at least."
    };
    unsigned voice=p->personality&3;
    if(p->meetings>1&&(p->meetings&1))return again[voice];
    return mode==RV_STONE?stone[voice]:run[voice];
#undef RV_NL
}
/* One CommentJob, spoken by the leader. The line must remain valid
 * while the camera moves. Count only followers who received the order. */
static const char *rv_retreat_call(const RvMember *m,unsigned mode,const uint8_t *pool){
    static char calls[RV_PARTY][128];
    unsigned count=0,i=(unsigned)(m-rv_pending.members);
    const uint8_t *first=NULL;
    for(unsigned slot=0;slot<battle_capacity_unit_count();slot++){
        const uint8_t *u=pool+slot*VS_UNIT_STRIDE;
        if(u[VS_UNIT_SLOT]!=slot||rv_follower(u)!=m)continue;
        if(!count)first=u+VS_CHARACTER;
        count++;
    }
    if(mode==RV_STONE&&rv_exit_style(m->who.row[6])==RH_SMOKE){
        RvVoice voice=rv_voice(&rv_pending,m);
#define RV_NL "\xef\xa3\xbf\x80"
        if(voice.broken)return count?"Go... now..." RV_NL "Smoke... hides us...":"Lost... in smoke...";
        if(count)return count==1?"Stay in my shadow." RV_NL "When the smoke rises, go!":
            "Fall back, both of you!" RV_NL "I'll cover your retreat.";
        if(rv_pending.plans[i].fulfilled)return "The name is struck from the writ." RV_NL "I have no quarrel with the rest.";
        if(voice.mode==RV_MAD)return "Which of us will you follow?" RV_NL "There were three of me just now!";
        static const char *const smoke[]={
            "A word of counsel." RV_NL "Shut your eyes.",
            "You'd see the last of me?" RV_NL "As you wish.",
            "A keen edge, that." RV_NL "Let us see it cleave smoke.",
            "My master taught me one trick" RV_NL "I never cared to show him."
        };
        return smoke[(m->who.personality+m->who.meetings)%4];
#undef RV_NL
    }
    if(mode==RV_STONE&&rv_exit_style(m->who.row[6])==RH_PLUME){
        RvVoice voice=rv_voice(&rv_pending,m);
#define RV_NL "\xef\xa3\xbf\x80"
        if(voice.broken)return count?"Go... now..." RV_NL "Wings... carry me...":"Black wings... take me...";
        if(count)return count==1?"Away with you! I'll find you" RV_NL "ere the last light fails.":
            "Fall back, both of you!" RV_NL "I'll spy the road from above.";
        if(voice.mode==RV_MAD)return "Hush! They're counting feathers." RV_NL "If they miss but one, I'm free!";
        if(rv_pending.plans[i].fulfilled)return "The deed is done." RV_NL "Let the crows have the rest.";
        static const char *const flight[]={
            "You'll have a feather for your" RV_NL "trouble. Naught more.",
            "The field is yours." RV_NL "The skies, I think, are mine.",
            "A fine net you've cast." RV_NL "Pity you left the sky open.",
            "Look for me among the crows," RV_NL "if you can tell us apart."
        };
        return flight[(m->who.personality+m->who.meetings)%4];
#undef RV_NL
    }
    if(!count)return rv_parting(&rv_pending,m,mode);
    RvVoice v=rv_voice(&rv_pending,m);
    int stone=mode==RV_STONE;
#define RV_NL "\xef\xa3\xbf\x80"
    if(v.broken)return stone?"Back... with me..." RV_NL "Stone... now!":"Come... away..." RV_NL "Run... run!";
    if(v.mode==RV_MAD)return stone?"Away! Take the stones!" RV_NL "Lest they learn our voices too!":
        "Fall back! Follow my voice!" RV_NL "Mine, I said! Not his!";
    if(rv_pending.plans[i].fulfilled&&stone)
        return count==1?"The writ is satisfied." RV_NL "Use your stone. We're done here.":
                        "Our work is done." RV_NL "Both of you, use your stones!";
    if(count==1&&rv_pet_kind(&rv_pending,rv_pet_key(&rv_pending,first))==RV_LICH)
        return stone?"Your stone, master! Quickly!" RV_NL "Our work here can wait.":
                     "Fall back, master!" RV_NL "We'll find fresh graves elsewhere.";
    if(count>1)return stone?"Both of you, to your stones!" RV_NL "We'll meet beyond their lines.":
                            "Fall back, both of you!" RV_NL "Keep together till you're clear!";
    const char *name=rv_safe_name(vs_native_name(first));
    if(!name||strlen(name)>14)return stone?
        "Use your stone, old friend!" RV_NL "We'll meet beyond their lines.":
        "Fall back, old friend!" RV_NL "They'll have neither of us today!";
    static const char *const run[]={
        "%s, fall back!" RV_NL "I'll see you clear of them!",
        "Away, %s!" RV_NL "Let them have the field!",
        "%s, get clear!" RV_NL "I'll not bury you here!",
        "Run, %s!" RV_NL "We've given them sport enough!"
    };
    static const char *const stones[]={
        "%s, your stone!" RV_NL "We'll meet beyond their lines.",
        "Away, %s!" RV_NL "Use the stone I gave you!",
        "%s, use your stone!" RV_NL "I'll not leave you behind.",
        "%s, your stone! Now!" RV_NL "Let them chase the wind!"
    };
    const char *order=rv_company_order(rv_people(&m->who),stone);
    if(!order)order=stone?stones[v.voice]:run[v.voice];
    snprintf(calls[i],sizeof calls[i],order,name);
    return calls[i];
#undef RV_NL
}
static unsigned rv_distance(uint32_t a,uint32_t b){
    int x=(int)(a&65535)-(int)(b&65535),y=(int)(a>>16)-(int)(b>>16);
    return (unsigned)((x<0?-x:x)+(y<0?-y:y));
}
/* Reborn's reachability pass already accounts for elevation, movement
 * type, bind, obstacles and Rampart Aura. Reject occupied destinations too.
 * Break ties by keeping clear of the opposing side, then by shorter travel. */
static uint32_t rv_best_exit(const uint8_t *actor,const uint8_t *pool,const uint8_t *options,unsigned n){
    uint32_t origin=rv_u32(actor+0x14),best=origin;
    uint16_t costs[1024];
    if(ra_ready&&!rv_exit_costs(actor,pool,costs))return origin;
    unsigned start=ra_ready?costs[ra_cell(origin)]:rv_edge_distance(origin),remaining=start,safety=0,travel=UINT32_MAX;
    if(!pool||!start||start==UINT32_MAX||n>1024)return origin;
    for(unsigned i=0;i<n;i++){
        uint32_t tile=rv_u32(options+4*i);
        unsigned c=ra_cell(tile);
        if(c>=1024)continue;
        unsigned d=ra_ready?costs[c]:rv_edge_distance(tile),nearest=64,steps=rv_distance(tile,origin);
        if(d==65535||d>=start||d>remaining)continue;
        for(unsigned j=0;j<battle_capacity_unit_count();j++){
            const uint8_t *u=pool+j*VS_UNIT_STRIDE;
            if(u==actor||!u[0x10])continue;
            unsigned gap=rv_distance(tile,rv_u32(u+0x14));
            if(!gap){nearest=0;break;}
            if(u[0x188]!=actor[0x188]&&rv_u16(u+0x148)&&gap<nearest)nearest=gap;
        }
        if(!nearest)continue;
        if(d<remaining||nearest>safety||(nearest==safety&&steps<travel)){
            best=tile;remaining=d;safety=nearest;travel=steps;
        }
    }
    return best;
}
/* Shared with the PSP status planner. It has first refusal for forced
 * status behavior. Otherwise this is the same move encoder as Paranoia. */
int rivals_plan_escape(uint8_t *work,uint8_t *command){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return 0;
    const uint8_t *actor=rv_ptr(work+0x1cb78);
    if(!actor)return 0;
    const RvMember *m=rv_member(actor+VS_CHARACTER);
    unsigned mode;
    if(m&&rv_stance.id==m->who.id&&rv_stance.hold&&rv_legend_drill()&&m->slot==actor[VS_UNIT_SLOT]){
        /* Give the tester one predictable Wait. The real end-of-turn path
         * must still earn the effect. Subsequent turns use the normal AI. */
        ((void (*)(void *,unsigned))(mm_base+0x3c2a00))(work+0x1cbe0,actor[0x30]);
        return 1;
    }
    if(m)mode=rv_escape_mode(m,actor);
    else{
        m=rv_follower(actor);
        mode=rv_follow_mode(m,actor);
    }
    if(!mode)return 0;
    uint8_t *queue=work+0x1cbe0;
    uint32_t start=rv_u32(actor+0x14);
    if(mode==RV_RUN&&!rv_at_exit(actor)){
        const uint8_t *pool=rv_units(rv_ptr(actor+0x728));
        if(!rv_actual(pool,actor))return 0;
        ((void (*)(void *,int))(mm_base+0x2f5ec0))(work,-1);
        const uint8_t *list=work+0x22dcc;
        uint32_t tile=rv_best_exit(actor,pool,list,rv_u32(list+0x1000));
        /* Cornered foes defend themselves until a route opens. */
        if(tile==start){
            if(rv_trace_encounters)rv_log("no legal progress toward exit, actor slot",rv_pending.stage,m->who.id,actor[VS_UNIT_SLOT]);
            return 0;
        }
        memset(command+0x16,0,8);command[0x16]=1;
        memcpy(command+0x1e,&tile,4);
        unsigned dir=((unsigned (*)(void *,uint32_t))(mm_base+0x2f7120))(work,tile);
        ((uint8_t (*)(void *,void *))(mm_base+0x2f6600))(work,command);
        if(command[0x14]){
            ((void (*)(void *,uint32_t,unsigned))(mm_base+0x3c29d0))(queue,tile,dir);
            if(!rv_step.live||rv_step.slot!=actor[VS_UNIT_SLOT]){
                rv_step.from=start;rv_step.slot=actor[VS_UNIT_SLOT];rv_step.live=1;
            }
            if(rv_rules.test||rv_trace_encounters)rv_log("run destination (x + 100*y)",rv_pending.stage,m->who.id,
                                    (tile&65535)+100*(tile>>16));
            return 1;
        }
    }
    ((void (*)(void *,unsigned))(mm_base+0x3c2a00))(queue,actor[0x30]);
    return 1;
}
static void rv_ai_plan(uint8_t *work,uint8_t *command,void *script,unsigned flags){
    if(!rivals_plan_escape(work,command))
        ((void (*)(void *,void *,void *,unsigned))(mm_base+0x2f72e0))(work,command,script,flags);
}
/* Insert a native WaitActionEndJob or UnitIdleWaitJob before the stock
 * turn-end events. The game owns the allocation and destructor in both
 * cases. Don't start an effect if the queue cannot wait for it. */
static void rv_enqueue(uint8_t *job,void *child){
    ((void (*)(void *,void *))(mm_base+0x3ab5d0))(job,child);
}
static void rv_depart(uint8_t *job,void *event){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled||rv_u32(job+0x88)>11)return;
    uint8_t *battle=rv_ptr(job+0x98);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30))return;
    uint8_t *unit=rv_ptr(battle+0x50);
    if(!unit||!unit[0x10]||!rv_u16(unit+0x148)||rv_ptr(unit+0x728)!=battle)return;
    RvMember *m=rv_member(unit+VS_CHARACTER);
    unsigned k=RV_PETS,mode;
    if(m){
        mode=m->turn_flags&(RV_RUN|RV_STONE);
        if(!mode||rv_escape_mode(m,unit)!=mode)return;
    }else{
        m=rv_follower(unit);
        mode=rv_follow_mode(m,unit);
        if(!mode)return;
        k=rv_pet_key(&rv_pending,unit+VS_CHARACTER);
    }
    if(mode!=RV_STONE&&(mode!=RV_RUN||!rv_at_exit(unit)))return;
    const uint8_t *pool=rv_primary();
    if(!rv_actual(pool,unit)||
       (unit[0x6ec]&1)||!((uint8_t (*)(void *))(mm_base+0x342a80))(unit)||
       !((uint8_t (*)(void *))(mm_base+0x3428d0))(unit))return;
    int stone=mode==RV_STONE;
    unsigned style=stone?rv_exit_style(unit[VS_CHARACTER+0x49]):RH_FOOT;
    if(style==RH_PLUME||style==RH_SMOKE){
        /* Scene visuals never submit a spell or hold the action queue.
         * A failed allocation can still use the ordinary foot fade. */
        void *visual=rv_escape_visual(battle,unit,m->who.id,style);
        if(visual){
            if(k<RV_PETS)*rv_pet_flags(&rv_pending,k)|=RV_PET_SENT;
            else m->turn_flags|=RV_SENT;
            rv_enqueue(job,visual);
            return;
        }
        stone=0;
    }
    size_t size=stone?0x20:0x18;
    uint8_t *wait=((uint8_t *(*)(size_t,unsigned,unsigned,const void *,unsigned))(mm_base+0x198c90))
        (size,16,1,mm_base+0x67fce8,42);
    if(!wait)return;
    memset(wait,0,size);
    uint8_t *vtable=mm_base+(stone?0x68bbf8:0x68ba08);
    memcpy(wait,&vtable,sizeof vtable);
    if(stone){
        uint8_t *action=battle+0x5d10;
        memcpy(wait+0x10,&battle,sizeof battle);memcpy(wait+0x18,&action,sizeof action);
    }else memcpy(wait+0x10,&unit,sizeof unit);
    if(k<RV_PETS)*rv_pet_flags(&rv_pending,k)|=RV_PET_SENT;
    else m->turn_flags|=RV_SENT;
    if(rv_rules.test||rv_trace_encounters)
        rv_log(k<RV_PETS?(stone?"companion Shift Stone requested":"companion reached exit"):
                          (stone?"Shift Stone requested":"edge reached"),rv_pending.stage,m->who.id,unit[VS_UNIT_SLOT]);
    /* Scene command 224 -> 327380 -> 343ca0, directly by actor. Never
     * resolve by template ID or touch the story guest and recruit flags. */
    if(stone){
        rv_stone_wait.event=event;
        rv_stone_wait.battle=battle;
        ((void (*)(void *,unsigned))(mm_base+0x343ca0))(unit,0);
    }
    else ((void (*)(void *,unsigned,void *))(mm_base+0x343660))(unit,8,NULL); /* PERFORM_FADE */
    rv_enqueue(job,wait);
}
/* PERFORM_DEAD mode 2 ends the fall at 4cf859. Hold its first fade tick
 * while the portrait is up. Keep the enemy's normal death and loot path.
 * Mode 4 uses the same window slot (+320), released even on interruption
 * by the game's own cleanup at 4cf2c1. No UI pointer enters rival history. */
static int rv_before_fade(const uint8_t *u){
    return rv_u32(u+0x310)==2&&u[0x315]==1&&!u[0x314];
}
/* Validate the casualty while the native actor still has its roster index.
 * The dying unit owns the window even when the speaker is its partner. */
static RvMember *rv_casualty(uint8_t *u,uint8_t **pool,int *pet){
    RvEncounter *e=&rv_pending;
    if(!rv_live||!e->arrived||e->settled)return NULL;
    RvMember *m=rv_member(u+VS_CHARACTER);
    *pet=!m;
    if(!m)m=rv_partner(u+VS_CHARACTER);
    if(!m||!m->who.meetings||!m->who.name[0]||m->slot>=battle_capacity_unit_count()||
       u[VS_UNIT_SLOT]>=battle_capacity_unit_count()||(!*pet&&(u[VS_UNIT_SLOT]!=m->slot||
       (m->turn_flags&(RV_SENT|RV_LEFT)))))return NULL;
    uint8_t *battle=rv_ptr(u+0x728);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30))return NULL;
    unsigned flags=*pet?*rv_pet_flags(e,rv_pet_key(e,u+VS_CHARACTER)):0;
    if(flags&(RV_PET_SENT|RV_PET_LEFT))return NULL;
    int opened=*pet?(flags&RV_REACTED):(m->turn_flags&RV_FAREWELL);
    if(!opened&&(battle[0x2e4e]||rv_u16(u+0x148)||u[VS_CHARACTER+10]==1))return NULL;
    *pool=rv_units(battle);
    return *pool&&u==*pool+u[VS_UNIT_SLOT]*VS_UNIT_STRIDE?m:NULL;
}
static int rv_can_react(const RvMember *m,uint8_t *pool){
    if(m->slot>=battle_capacity_unit_count())return 0;
    const uint8_t *owner=pool+m->slot*VS_UNIT_STRIDE;
    return !(m->turn_flags&(RV_SENT|RV_LEFT|RV_FAREWELL))&&owner[0x10]&&rv_u16(owner+0x148)&&
        !owner[VS_CHARACTER+10]&&owner[VS_UNIT_SLOT]==m->slot&&rv_member(owner+VS_CHARACTER)==m;
}
/* The stock CommentJob creates the window first (3b14dc), then focuses
 * the speaker (3b1df4) and waits for the camera (3b60fe) before showing
 * it. Death holds are serialized below. Never queue a child on the turn
 * that is itself waiting for this fade to finish. */
static uint8_t *rv_focus_window;
static unsigned rv_focus_ticks;
/* First words come from the actual defeated soldier. Do not assume
 * a player unit dealt the blow or that the soldier already knows Denam. */
#define RV_NL "\xef\xa3\xbf\x80"
static const char *rv_first_words(const RvDiscovery *d,int stone){
    /* Human pairs follow the voice order in rival_personas.inc. Each
     * column must also make sense if nobody sees the soldier again. */
    static const char *const words[][2]={
        {"Hold the line..." RV_NL "Who gave the order to break?",
         "The field is yours." RV_NL "I'll have my reckoning yet."},
        {"You've quite a way..." RV_NL "of cutting me short...",
         "Tell your fellows how very" RV_NL "nearly you had me."},
        {"I gave my word..." RV_NL "I'd see this through...",
         "I swore to see this through." RV_NL "To do that, I must live."},
        {"All those years under arms..." RV_NL "And I missed the feint...",
         "A hair closer and I'd be dead." RV_NL "I'll mind the distance next time."},
        {"Wait... Let me see your face." RV_NL "There. I'll know it now.",
         "A fine stroke. Remember it." RV_NL "I'll ask to see it again."},
        {"Will they tell of this..." RV_NL "or only of the victor?",
         "I'd hoped to make my name today." RV_NL "Another day, then."},
        {"One more stroke..." RV_NL "Let me have one more...",
         "Yours is the last face I'll see" RV_NL "before the stone takes me."},
        {"My arm... I can still..." RV_NL "I can still hold it up...",
         "I've buried enough friends." RV_NL "I'll not lie beside them."},
        {"My purse is in my coat..." RV_NL "Buy me a little time...",
         "I came for a soldier's pay." RV_NL "Next time, I'll come for you."},
        {"Mother was right..." RV_NL "I ought to have run...",
         "She stitched it in my sleeve." RV_NL "Gods bless you, Mother!"},
        {"I know that tread now..." RV_NL "I'd know it in the dark...",
         "I've been the quarry before." RV_NL "Mind the turn of the hunt."},
        {"One more cast..." RV_NL "Double or naught...",
         "They laughed when I bought this." RV_NL "Let them laugh!"},
        {"Is this the trial..." RV_NL "you promised me, my lord?",
         "You may keep the ground." RV_NL "My gods have need of me yet."},
        {"I've debts enough..." RV_NL "without a grave to pay for...",
         "I'd thought to die here." RV_NL "I've another debt to pay first."},
        {"So soon...?" RV_NL "I was promised another spring.",
         "A stone against the wheel of fate." RV_NL "Let us see which breaks first."},
        {"So much left to learn..." RV_NL "And now I know the cost...",
         "A costly lesson." RV_NL "I shall study it at my leisure."},
        {"I told them I'd come back..." RV_NL "I told them...",
         "A good stone, the peddler swore." RV_NL "Gods grant he spoke true."},
        {"My seal... Take it home..." RV_NL "They'll know whose it is.",
         "A ransom fit for a prince." RV_NL "It had best be worth the silver."},
        {"How still the world grows..." RV_NL "when the heart falters...",
         "A little blood for another dawn." RV_NL "The poets would call it fair."},
        {"I'd know that face..." RV_NL "even with my eyes shut...",
         "Fare you well, stranger." RV_NL "We shan't be strangers long."}
    };
    _Static_assert(sizeof words/sizeof *words==RV_HUMAN_VOICES,"Missing first words");
    static const char *const kin[RV_PEOPLES][2]={
        {"The scent of you..." RV_NL "It clings to my scales...",
         "You have my blood, warmblood." RV_NL "I have your scent."},
        {"The bones spoke of a death..." RV_NL "I never asked whose...",
         "I saw this wound in the bones." RV_NL "Why else carry a stone?"},
        {"Broke a tusk..." RV_NL "I'll have one of yours...",
         "Keep the tooth. I've plenty more." RV_NL "I'll show you."},
        {"The wind's still there..." RV_NL "Why won't it lift me...?",
         "One wing's no use to me." RV_NL "This will have to do."},
        {"Don't tread on me..." RV_NL "I'm still here...",
         "Close your eyes and count to ten." RV_NL "No peeking!"},
        {"My pockets... Turn them out..." RV_NL "It has to be here...",
         "Look what I pinched!" RV_NL "You'll never guess from whom."},
        {"Mind the seeds..." RV_NL "I've need of those...",
         "Too soon for the harvest!" RV_NL "I'll ripen elsewhere."}
    };
    const RvPerson *p=&d->survivor;
    unsigned family=rv_people(p);
    if(family){
        if(p->personality&1)return rv_personal(p,stone?RV_STONE_EXIT:RV_DEFEAT);
        return kin[family-1][stone];
    }
    if(d->loss[d->pick].cause==RV_TICK)
        return stone?"A stone to take me home..." RV_NL "Now for a cure.":"My lips are numb..." RV_NL "The poison... How long have I?";
    return words[rv_persona(p)][stone];
}
static const char *rv_close_call(const RvEncounter *e,const RvMember *m){
    static const char *const saved[]={
        "I know that blow too well." RV_NL "Once was quite enough.",
        "A little blood for another dawn." RV_NL "A fair bargain.",
        "You looked so certain of it..." RV_NL "Fare you well.",
        "I'll have a fine scar for this." RV_NL "You shall see it for yourself.",
        "Aye, I kept a stone." RV_NL "I know whom I fight.",
        "Damn my pride! I'd sworn" RV_NL "I'd have no need of this.",
        "You can count the dead at dusk." RV_NL "You'll be one short.",
        "So close... I could hear" RV_NL "the old gods drawing lots."
    };
    const RvPerson *p=&m->who;
    if(rv_full_mad(p,rv_voice(e,m)))return rv_personal(p,RV_MAD_EXIT);
    if(rv_people(p))return rv_personal(p,RV_STONE_EXIT);
    unsigned i=(unsigned)(m-e->members);
    if(e->plans[i].goal.mode==RV_HUNT&&!e->plans[i].fulfilled)
        return "The writ stands." RV_NL "I'll see it done another day.";
    if(e->packs[i].joined){
        for(unsigned j=0;j<2;j++){
            unsigned k=i+j*RV_PARTY;
            if(!rv_pet_joined(e,k))continue;
            const uint8_t *pool=rv_primary();
            for(unsigned a=0;pool&&a<battle_capacity_unit_count();a++){
                const uint8_t *u=pool+a*VS_UNIT_STRIDE;
                if(rv_follower(u)==m&&rv_pet_key(e,u+VS_CHARACTER)==k)
                    return "Away, while we still can!" RV_NL "I'll meet you beyond their lines.";
            }
        }
    }
    return saved[(rv_sum(p->name,strlen(p->name))+p->meetings)%(sizeof saved/sizeof *saved)];
}
#undef RV_NL
static int rv_hold_words(uint8_t *u,RvDiscovery *first){
    RvEncounter *e=&rv_pending;
    uint8_t *pool=NULL;int pet=0;
    RvMember *m=first?NULL:rv_casualty(u,&pool,&pet);
    if(first)pool=rv_primary();
    if(!pool||(!first&&!m))return 0;
    unsigned id=first?first->survivor.id:m->who.id;
    unsigned key=pet?rv_pet_key(e,u+VS_CHARACTER):RV_PETS;
    uint8_t *flags=pet?rv_pet_flags(e,key):NULL;
    if(pet)*flags|=RV_PET_LOST;
    else if(m&&rv_form(&m->who)&&((e->finishes>>(2*(m-e->members)))&3u)!=RV_EXORCISED)
        rv_record_finish(u+VS_CHARACTER,RV_EXORCISED);
    if(!rv_rules.lines)return 0;
    uint8_t *window=rv_ptr(u+0x320);
    uint8_t *said=first?&first->summons.debut:pet?flags:&m->turn_flags;
    unsigned bit=first?RV_SPOKE:pet?RV_REACTED:RV_FAREWELL;
    if(*said&bit){
        if(!window)return 0;
        if(window==rv_focus_window){
            uint8_t *battle=rv_ptr(u+0x728);
            if(rv_u32(window+0x5f8)==0){
                /* Two update ticks of lead-in, then the native completion
                 * test. A stalled camera must never block the battle. */
                if(++rv_focus_ticks<2||(rv_focus_ticks<120&&
                   !((uint8_t (*)(void *))(mm_base+0x362c80))(battle)))return 1;
                rv_focus_window=NULL;
                ((void (*)(void *))(mm_base+0x3d3080))(window);
                window[0x5cc]=0;
                return 1;
            }
            rv_focus_window=NULL;
        }
        if(rv_u32(window+0x5f8)!=3)return 1;
        ((void (*)(void *))(mm_base+0x3d8090))(window);
        memset(u+0x320,0,sizeof window);
        if(first&&!u[0x315])((void (*)(void *,unsigned,unsigned,uint8_t))(mm_base+0x2e2820))
            (u+0x40,0xf,u[0x30],1);
        if(rv_rules.test)rv_log(pet?"companion reaction closed":"defeat window closed, starting fade",e->stage,id,u[VS_UNIT_SLOT]);
        return 0;
    }
    if(window||(pet&&!rv_can_react(m,pool)))return 0;
    /* A single spell may drop a debutant, a veteran and a companion.
     * Wait for any open death window, including one before landing. */
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        uint8_t *other=pool+j*VS_UNIT_STRIDE;
        if(other!=u&&other[0x10]&&rv_u32(other+0x310)==2&&rv_ptr(other+0x320))return 1;
    }
    const char *line=first?rv_first_words(first,0):
        pet?rv_lament_for(e,m,rv_pet_kind(e,key)):rv_last_words(e,m);
    if(!line)return 0;
    /* Same unvoiced BattleMessageWindow descriptor as 4cf53c. */
    struct { uint8_t *unit;const char *text;uint16_t id,voice;uint8_t kind,voiced,pad[2]; }
        args={pet?pool+m->slot*VS_UNIT_STRIDE:u,line,0,0,2,0,{0,0}};
    window=((uint8_t *(*)(void *))(mm_base+0x3d7dd0))(&args);
    if(!window){
        if(rv_rules.test)rv_log("defeat window unavailable",e->stage,id,u[VS_UNIT_SLOT]);
        return 0;
    }
    memcpy(u+0x320,&window,sizeof window);
    /* Standing talk pose, as in the native 454fed reaction. */
    if(first)((void (*)(void *,unsigned,unsigned,uint8_t))(mm_base+0x2e2820))
        (u+0x40,0x14,u[0x30],1);
    *said|=(uint8_t)bit;
    rv_focus_window=window;
    rv_focus_ticks=0;
    ((void (*)(void *,void *,unsigned,unsigned,unsigned))(mm_base+0x363500))
        (rv_ptr(u+0x728),args.unit,0,0,0);
    if(rv_rules.test)rv_log(pet?"companion reaction opened before fade":"defeat window opened before fade",e->stage,id,u[VS_UNIT_SLOT]);
    return 1;
}
static int rv_hold_fade(uint8_t *u){return rv_hold_words(u,NULL);}
static void rv_capture_fall(uint8_t *u);
static unsigned rv_debut_of(const uint8_t *u);
static void rv_death_tick(void *self,uint8_t *u){
    void (*tick)(void *,uint8_t *)=(void (*)(void *,uint8_t *))(mm_base+0x4cf600);
    /* Stones never use this job. A spoken fall keeps the normal loot
     * and starts the fall motion once its line closes. */
    if(rv_live&&rv_watching()&&rv_u32(u+0x310)==2&&!u[0x315]&&
       rv_actual(rv_primary(),u)&&rv_debut_of(u)==RV_HINT&&
       rv_hold_words(u,&rv_pending.discovery))return;
    /* Mode 2 reveals the tile drop on landing (4cf842), one tick before
     * our dialogue. Scripted deaths go straight to the cleanup reveal
     * (4cf2af). Skip only the early reveal during the mode 2 fall, then
     * restore the flag immediately so even interrupted deaths keep loot. */
    if(rv_rules.lines&&!u[0x315]&&u[0x31c]&&rv_u32(u+0x310)==2){
        uint8_t *pool;int pet;
        RvMember *m=rv_casualty(u,&pool,&pet);
        if(m&&!(m->turn_flags&RV_FAREWELL)&&!rv_ptr(u+0x320)&&(!pet||rv_can_react(m,pool))){
            uint8_t drop=u[0x31c];
            u[0x31c]=0;
            tick(self,u);
            u[0x31c]=drop;
            if(rv_rules.test&&u[0x315]==1)
                rv_log("drop deferred until fade ends",rv_pending.stage,m->who.id,m->slot);
            return;
        }
    }
    if(rv_before_fade(u)){
        rv_capture_fall(u);
        if(rv_hold_fade(u))return;
    }
    tick(self,u);
}
static void *rv_make_comment(uint8_t *battle,uint8_t *speaker,const char *line){
    void *memory=((void *(*)(size_t,unsigned,unsigned,const void *,unsigned))(mm_base+0x198c90))
        (0xb0,16,1,mm_base+0x67fce8,42);
    if(!memory)return NULL;
    return ((void *(*)(void *,void *,void *,const char *))(mm_base+0x35dca0))
        (memory,battle,speaker,line);
}
/* Resolve the identity while the real actor still has its roster row.
 * Only an ordinary lethal hit can become a stone. Nobody is marked on
 * entry, and the engine's forecasts and scripted guests keep their rules. */
static unsigned rv_debut_of(const uint8_t *u){
    const RvDiscovery *d=&rv_pending.discovery;
    return rv_watching()&&d->total&&d->pick<d->rows&&u[VS_CHARACTER+9]==d->pick&&
           d->loss[d->pick].slot==u[VS_UNIT_SLOT]?d->summons.debut&~RV_SPOKE:0;
}
static int rv_stone_actor(const uint8_t *u){
    if(!rv_live||!rv_pending.ready||rv_pending.settled||!rv_actual(rv_primary(),u))return 0;
    if(rv_debut_of(u)==RV_REVEAL)return 1;
    const RvMember *m=rv_member(u+VS_CHARACTER);
    return m&&m->slot==u[VS_UNIT_SLOT]&&rv_pending.plans[m-rv_pending.members].outcome==RV_STONE_FADE;
}
static int rv_on_lethal(uint8_t *u){
    if(!rv_live||!rv_pending.ready||rv_pending.settled||!u||!u[0x10]||rv_u16(u+0x148)||
       u[VS_CHARACTER+8]!=2||u[VS_CHARACTER+10]||u[0x188]!=2||!rv_actual(rv_primary(),u))return 0;
    const uint8_t *battle=rv_ptr(u+0x728);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e])return 0;
    rv_capture_fall(u);
    if(!rv_stone_actor(u))return 0;
    /* Capture the real lethal blow first, then spare only the selected
     * actor. HP was zero, so its high byte is already zero. */
    u[0x148]=1;
    return 1;
}
static const char *rv_stone_line(uint8_t *u){
    RvEncounter *e=&rv_pending;
    if(!rv_rules.lines)return NULL;
    if(rv_debut_of(u)==RV_REVEAL)
        return e->discovery.summons.debut&RV_SPOKE?NULL:rv_first_words(&e->discovery,1);
    RvMember *m=rv_member(u+VS_CHARACTER);
    return !m||(m->turn_flags&RV_FAREWELL)?NULL:rv_close_call(e,m);
}
static void rv_mark_stone(uint8_t *u,int spoke){
    RvMember *m=rv_member(u+VS_CHARACTER);
    if(rv_debut_of(u)==RV_REVEAL){
        if(spoke)rv_pending.discovery.summons.debut|=RV_SPOKE;
    }else if(m)m->turn_flags|=RV_FAREWELL; /* never queue a second, dying line */
    if(rv_trace_encounters||rv_rules.test)
        rv_log("queued lethal Shift Stone",rv_pending.stage,
               m?m->who.id:rv_pending.discovery.survivor.id,u[VS_UNIT_SLOT]);
}
typedef void (*RvApplyFall)(uint8_t *,void *,unsigned,unsigned,unsigned,unsigned,uint16_t);
static void rv_apply_fall(uint8_t *u,void *rng,unsigned mode,unsigned drop,unsigned delay,unsigned visible,uint16_t msg){
    ((RvApplyFall)(mm_base+0x33e240))(u,rng,mode,drop,delay,visible,msg);
}
/* battleretreats.js uses talk, close, scene command 224 and wait(30).
 * The zero-HP guest route (33e240) forces HP back to zero and submits the
 * item with its death parameter set. Use the same live-actor call as the
 * regular wounded retreat, directly by slot so identical templates work. */
static int rv_command_stone(uint8_t *battle,uint8_t *u){
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e]||
       !rv_stone_actor(u)||battle!=rv_ptr(u+0x728)||!u[0x10]||
       u[VS_CHARACTER+10]||u[0x188]!=2||rv_u16(u+0x148)!=1)return 0;
    if(rv_loot){
        unsigned who=rv_carrier(u);
        if(who<RV_PARTY){rv_saved[who].at=rv_u32(u+0x14);rv_saved[who].live=1;}
    }
    /* The queued result and its two adjustments belong to the lethal
     * attack. Consume them before the item can process another result. */
    memset(u+0x2f0,0,12);
    ((void (*)(void *,unsigned))(mm_base+0x343ca0))(u,0);
    return 1;
}
/* Reuse the allocated 28h child, including its stock allocator and
 * dispatcher. Only this actor's job gets the scripted command. Leave the
 * shared guest methods alone. +10 = battle, +18 = action, +20 = actor. */
static void *rv_flight_vt[7];
static void rv_flight_start(uint8_t *job){
    uint8_t *battle=rv_ptr(job+0x10),*u=rv_ptr(job+0x20);
    uint8_t *action=rv_command_stone(battle,u)?battle+0x5d10:NULL;
    memcpy(job+0x18,&action,sizeof action);
    job[0xc]=30;
    if(!action&&battle&&battle==rv_ptr(mm_base+0xd6ad30)&&rv_actual(rv_primary(),u))
        rv_log("command 224 cancelled, actor changed",rv_pending.stage,u[VS_UNIT_SLOT],rv_u16(u+0x148));
}
static uint8_t rv_flight_ready(uint8_t *job){
    if(!rv_ptr(job+0x18)||rv_ptr(job+0x10)!=rv_ptr(mm_base+0xd6ad30))return 1;
    /* An inactive actor alone does not mean its effect has finished.
     * Use WaitActionEndJob and give the scene its closing pause. */
    if(job[0xc]==30&&!((uint8_t (*)(void *))(mm_base+0x3b6210))(job))return 0;
    if(job[0xc]){job[0xc]--;return 0;}
    return 1;
}
static void rv_clear_departed_tile(uint8_t *battle,uint8_t *u){
    uint8_t *board=rv_ptr(battle+0x1b70);
    uint32_t pos=rv_u32(u+0x14);
    if(board&&!(pos&0xffe0ffe0u)){
        uint8_t *cell=board+24*((pos&65535)+32*(pos>>16));
        if(mm_readable(cell,16)&&rv_ptr(cell)==u&&(!rv_ptr(cell+8)||rv_ptr(cell+8)==u))
            ((void (*)(void *,uint32_t))(mm_base+0x3bd8e0))(board,pos);
    }
}
/* Whoever a stone saved from a lethal blow is off the map: what they carried stays behind. */
static void rv_settle_saved(uint8_t *battle){
    const uint8_t *pool=rv_loot&&battle&&battle==rv_ptr(mm_base+0xd6ad30)?rv_units(battle):NULL;
    for(unsigned i=0;pool&&i<RV_PARTY;i++){
        unsigned slot=rv_pending.members[i].slot;
        if(!rv_saved[i].live||(slot<battle_capacity_unit_count()&&pool[slot*VS_UNIT_STRIDE+0x10]))continue;
        rv_saved[i].live=0;
        rv_loot->vanished(battle,i,rv_saved[i].at,1);
    }
}
static void rv_flight_end(uint8_t *job){
    uint8_t *battle=rv_ptr(job+0x10),*u=rv_ptr(job+0x20);
    if(!rv_ptr(job+0x18)||!battle||battle!=rv_ptr(mm_base+0xd6ad30))return;
    ((void (*)(void *))(mm_base+0x3b5ec0))(job);
    if(!rv_actual(rv_primary(),u)||rv_ptr(u+0x728)!=battle)return;
    if(!u[0x10])rv_clear_departed_tile(battle,u);
    rv_settle_saved(battle);
    rv_log(u[0x10]?"command 224 ended with actor present":"command 224 actor departed",
        rv_pending.stage,u[VS_UNIT_SLOT],rv_u16(u+0x148));
    if(rv_loot&&rv_loot->receipt)rv_loot->receipt(job,1);
}
static void rv_flight_init(const void *methods){
    memcpy(rv_flight_vt,methods,sizeof rv_flight_vt);
    rv_flight_vt[2]=(void *)rv_flight_ready;
    rv_flight_vt[4]=(void *)rv_flight_start;
    rv_flight_vt[6]=(void *)rv_flight_end;
}
/* The result code 3 merely reserves a place in Reborn's post-attack
 * queue. It must never be committed as a death for a chosen escape. */
enum {RV_STATUS_TALK=0xa5};
static void rv_hit_fall(uint8_t *u,void *rng,unsigned mode,unsigned drop,unsigned delay,unsigned visible,uint16_t msg){
    if(mode==2&&visible==1&&rv_u32(u+0x2f0)==2){
        if(rv_u32(u+0x314)==17&&u[0x358]==RV_STATUS_TALK&&
           rv_command_stone(rv_ptr(u+0x728),u))return;
        if(rv_on_lethal(u)){
            u[0x2f0]=3;
            ((void (*)(void *,unsigned,void *))(mm_base+0x343660))(u,0,NULL);
            return;
        }
    }
    rv_apply_fall(u,rng,mode,drop,delay,visible,msg);
}
/* The engine has just queued its camera job. Place our line between that
 * and its guest escape job. Even if a line cannot be allocated, leave room
 * for the engine to run the item, wait for it, and release the effects. */
static void rv_post_hit(uint8_t *queue,uint8_t *job){
    void (*push)(void *,void *)=(void (*)(void *,void *))(mm_base+0x3ab5f0);
    if(rv_live&&job&&rv_pending.ready&&!rv_pending.settled){
        uint8_t *u=rv_ptr(job+0x20),*battle=rv_ptr(job+0x10);
        if(rv_actual(rv_primary(),u)&&battle&&battle==rv_ptr(u+0x728)&&
           battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e]&&
           (rv_u32(u+0x2f0)==2||rv_u32(u+0x2f0)==3)&&
           (rv_u32(u+0x2f0)==2?rv_on_lethal(u):rv_stone_actor(u))){
            /* The child now owns this withdrawal. Keep a cancelled or
             * interrupted line from re-queuing a zero-HP guest job. */
            memset(u+0x2f0,0,12);
            void **methods=rv_flight_vt;
            memcpy(job,&methods,sizeof methods);
            unsigned head=rv_u32(queue+0x88),tail=rv_u32(queue+0x8c);
            const char *line=rv_stone_line(u);
            void *comment=line&&((tail-head)&15u)<14?rv_make_comment(battle,u,line):NULL;
            if(comment)push(queue,comment);
            rv_mark_stone(u,comment!=NULL);
        }
    }
    push(queue,job);
}
/* A periodic casualty has no attack queue. Reborn's talk reaction (17)
 * holds the actor upright, closes its own window, then calls 454bbb.
 * Its byte at +22 is copied to +358 and cleared with the reaction. */
static void rv_direct_fall(uint8_t *u,void *rng,unsigned mode,unsigned drop,unsigned delay,unsigned visible,uint16_t msg){
    if(mode==2&&visible==1&&rv_u32(u+0x2f0)==2&&rv_on_lethal(u)){
        const char *line=rv_stone_line(u);
        int speak=line&&!(u[0x6ec]&1);
        rv_mark_stone(u,speak);
        if(speak){
            uint8_t args[0x30]={17};
            memcpy(args+0x18,&line,sizeof line);
            args[0x22]=RV_STATUS_TALK;
            ((void (*)(void *,unsigned,void *))(mm_base+0x343660))(u,3,args);
            return;
        }
        if(rv_command_stone(rv_ptr(u+0x728),u))return;
    }
    rv_apply_fall(u,rng,mode,drop,delay,visible,msg);
}
/* Command 224 can leave a scripted row reward, independent of death
 * loot. Only suppress this for an actual last-blow rival withdrawal. */
static int rv_guest_loot(void *manager,const uint8_t *row,uint8_t *u,uint8_t *battle){
    if(battle&&battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e]&&rv_stone_actor(u)){
        const RvMember *m=rv_member(u+VS_CHARACTER);
        rv_log("command 224 started at 1 HP, reward skipped",rv_pending.stage,
               m?m->who.id:rv_pending.discovery.survivor.id,u[VS_UNIT_SLOT]);
        return 0;
    }
    return ((int (*)(void *,const uint8_t *,uint8_t *,uint8_t *))(mm_base+0x39fc00))(manager,row,u,battle);
}
static int rv_queue_comment(uint8_t *job,uint8_t *battle,uint8_t *speaker,const char *line){
    if(!line||rv_u32(job+0x88)>=11u)return 0;
    void *comment=rv_make_comment(battle,speaker,line);
    if(!comment)return 0;
    rv_enqueue(job,comment);
    return 1;
}
/* Check the real team after action resolution, never the forecast or a
 * simulated recruit roll. Charm and other temporary control do not count. */
static void rv_recruited_comment(uint8_t *job){
    RvEncounter *e=&rv_pending;
    if(!rv_live||!rv_rules.lines||!e->arrived||e->settled||rv_extra_count(e)==e->count)return;
    uint8_t *battle=rv_ptr(job+0x98);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e])return;
    uint8_t *pool=rv_units(battle);
    if(!pool)return;
    for(unsigned j=0;j<battle_capacity_unit_count();j++){
        uint8_t *pet=pool+j*VS_UNIT_STRIDE,*ch=pet+VS_CHARACTER;
        if(!pet[0x10]||pet[VS_UNIT_SLOT]!=j||!rv_u16(pet+0x148)||ch[10]||
           (rv_u16(pet+VS_CONDITIONS)&0x1e0))continue;
        RvMember *m=rv_bonded_actor(ch,1);
        if(!m||!m->who.meetings||!m->who.name[0])continue;
        /* A fallen or absent owner shouldn't greet a defection turns later. */
        unsigned key=rv_pet_key(e,ch);
        if(rv_linked(rv_pet_kind(e,key)))continue;
        uint8_t *flags=rv_pet_flags(e,key);
        if(*flags&(RV_REACTED|RV_PET_LOST))continue;
        if(!rv_can_react(m,pool)){*flags|=RV_REACTED;continue;}
        const char *line=rv_defection_for(e,m,vs_native_name(ch),rv_pet_kind(e,key));
        if(rv_queue_comment(job,battle,pool+m->slot*VS_UNIT_STRIDE,line)){
            *flags|=RV_REACTED;
            if(rv_rules.test)rv_log("companion recruitment dialogue",e->stage,m->who.id,j);
        }
        return;
    }
}
/* Only a casualty already removed without a window can use the late
 * fallback. Leave room for a departure, three stock children and a wait. */
static void rv_farewells(uint8_t *job){
    RvEncounter *e=&rv_pending;
    if(!rv_live||!rv_rules.lines||!e->arrived||e->settled||!e->finishes)return;
    uint8_t *battle=rv_ptr(job+0x98);
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e])return;
    uint8_t *pool=rv_primary();
    if(!pool)return;
    for(unsigned i=0;i<e->count;i++){
        RvMember *m=e->members+i;
        if(!((e->finishes>>(2*i))&3u)||!m->who.meetings||!m->who.name[0]||
           (m->turn_flags&(RV_SENT|RV_LEFT|RV_FAREWELL))||
           m->slot>=battle_capacity_unit_count())continue;
        uint8_t *u=pool+m->slot*VS_UNIT_STRIDE;
        if(u[0x10])continue;
        if(u[VS_UNIT_SLOT]!=m->slot||rv_member(u+VS_CHARACTER)!=m||
           rv_u16(u+0x148)||u[VS_CHARACTER+10]==1||(rv_u32(u+0x14)&0xffe0ffe0u)){
            if(rv_rules.test)rv_log("defeat speaker unavailable",e->stage,m->who.id,m->slot);
            continue;
        }
        const char *line=rv_last_words(e,m);
        if(!line)continue;
        if(rv_u32(job+0x88)>=11u){
            if(rv_rules.test)rv_log("defeat dialogue queue full",e->stage,m->who.id,m->slot);
            return;
        }
        if(!rv_queue_comment(job,battle,u,line))return;
        m->turn_flags|=RV_FAREWELL;
        if(rv_rules.test)rv_log("defeat dialogue at turn end",e->stage,m->who.id,m->slot);
    }
}
/* The turn selector returns the actor before the battle's current-actor
 * pointer is guaranteed to change. A repeated auto pass must not move the
 * starting tile. Only a real turn on the primary battlefield can arm this. */
static void rv_begin_stance(uint8_t *battle,uint8_t *u){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled||!battle||
       battle!=rv_ptr(mm_base+0xd6ad30)||battle[0x2e4e]||!u||!rv_actual(rv_primary(),u))return;
    rv_stance.id=0;
    RvMember *m=rv_member(u+VS_CHARACTER);
    if(!m||m->slot!=u[VS_UNIT_SLOT]||u[VS_CHARACTER+10]||!u[0x10]||!rv_u16(u+0x148)||
       !rv_has(&m->who,RV_IMMOVABLE))return;
    rv_stance.id=m->who.id;rv_stance.pos=rv_u32(u+0x14);rv_stance.turn=u[0x1df];
    rv_stance.hold=rv_legend_drill()&&!rv_trait_turns[m-rv_pending.members]++;
    if(rv_trace_encounters)rv_log(rv_stance.hold?"Immovable rehearsal wait":"Immovable turn start",
                                  rv_pending.stage,m->who.id,rv_stance.turn);
}
static void rv_turn_events(uint8_t *job,void *event){
    rv_called_turn=0;
    rv_stepped(rv_ptr(job+0x98));
    rv_settle_saved(rv_ptr(job+0x98));
    if(rv_rush){
        uint8_t *battle=rv_ptr(job+0x98),*u=battle?rv_ptr(battle+0x50):NULL;
        if(u&&rv_rush_real(u)&&rv_ptr(u+0x728)==battle)rv_rush->end(battle,u,job);
    }
    if(rv_live&&rv_pending.arrived&&!rv_pending.settled){
        uint8_t *battle=rv_ptr(job+0x98);
        if(battle&&battle==rv_ptr(mm_base+0xd6ad30)&&!battle[0x2e4e]){
            uint8_t *u=rv_ptr(battle+0x50);
            RvMember *m=rv_actual(rv_primary(),u)?rv_member(u+VS_CHARACTER):NULL;
            if(m&&m->slot==u[VS_UNIT_SLOT]&&u[0x10]&&rv_u16(u+0x148)&&u[0x188]==2)
                rv_refill(u+VS_CHARACTER,&m->who);
            if(rv_stance.id&&m&&m->who.id==rv_stance.id&&m->slot==u[VS_UNIT_SLOT]){
                rv_stance.id=0;
                /* Native Phalanx I (skill 719, effect 849, bank entry 11).
                 * Grant only at turn end, never when crossing a tile. */
                /* The native turn counter can advance while resolving a turn.
                 * The next selection, rewind or battle reset invalidates this observation. */
                if(u[0x10]&&rv_u16(u+0x148)&&!u[VS_CHARACTER+10]&&
                   rv_stance.pos==rv_u32(u+0x14)&&rv_has(&m->who,RV_IMMOVABLE)){
                    ((void (*)(uint8_t *,unsigned,unsigned))(mm_base+0x353fb0))(u+RV_BANK,11,1);
                    if(rv_trace_encounters)rv_log(memchr(u+RV_BANK,11,4)?"Immovable Phalanx I":"Immovable proc bank full",
                                                 rv_pending.stage,m->who.id,u[0x1df]);
                }else if(rv_trace_encounters)rv_log("Immovable moved or unavailable",rv_pending.stage,m->who.id,u[0x1df]);
            }
        }
    }
    rv_farewells(job);
    rv_recruited_comment(job);
    rv_depart(job,event);
    rv_enqueue(job,event);
}
/* Observe completion after the native wait, before event and victory checks.
 * Clear only a stale reference to this exact departed actor. */
static void rv_capture_departure(RvMember *m,const uint8_t *u);
static void rv_exit_complete(void){
    if(!rv_live||!rv_pending.arrived||rv_pending.settled)return;
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    if(!battle)return;
    uint8_t *u=rv_ptr(battle+0x50);
    if(!rv_actual(rv_primary(),u)||rv_ptr(u+0x728)!=battle)return;
    unsigned slot=u[VS_UNIT_SLOT];
    RvMember *m=rv_partner(u+VS_CHARACTER);
    int pet=m!=NULL;
    if(pet){
        uint8_t *flags=rv_pet_flags(&rv_pending,rv_pet_key(&rv_pending,u+VS_CHARACTER));
        if(!(*flags&RV_PET_SENT))return;
        *flags&=~RV_PET_SENT;
        if(u[0x10]||!rv_u16(u+0x148))return;
        *flags|=RV_PET_LEFT;
    }else{
        m=rv_member(u+VS_CHARACTER);
        if(!m||m->slot!=slot||!(m->turn_flags&RV_SENT))return;
        m->turn_flags&=~RV_SENT;
        if(u[0x10]||!rv_u16(u+0x148)){
            if(rv_rules.test)rv_log("withdrawal not confirmed",rv_pending.stage,m->who.id,slot);
            return;
        }
        rv_capture_departure(m,u);
        m->turn_flags|=RV_LEFT;
    }
    rv_clear_departed_tile(battle,u);
    if(rv_loot&&!pet&&(m->turn_flags&RV_STONE))rv_loot->vanished(battle,(unsigned)(m-rv_pending.members),rv_u32(u+0x14),0);
    if(rv_rules.test||rv_trace_encounters)rv_log(pet?"companion withdrew":"withdrawal confirmed",rv_pending.stage,m->who.id,slot);
}
/* Command 224 requests a separate end-of-effect pass (3274ad,
 * 325553/325567). WaitActionEndJob only polls for completion. Match
 * the native follow-up after the wait, even if a removed actor's row
 * was already cleared. Never release another event's effects. */
static void rv_finish_stone(void *event){
    if(!event||event!=rv_stone_wait.event)return;
    uint8_t *battle=rv_stone_wait.battle;
    rv_cancel_stone_wait();
    if(!battle||battle!=rv_ptr(mm_base+0xd6ad30)||!rv_live||rv_pending.settled)return;
    unsigned locks=!!(rv_u32(battle+0x1d20)&0x20)+2*!!rv_u32(battle+0x2e50);
    ((void (*)(void *))(mm_base+0x364e00))(battle);
    ((void (*)(void *))(mm_base+0x364dd0))(battle);
    if(rv_trace_encounters)rv_log("retreat presentation released, prior locks",rv_pending.stage,0,locks);
}
static void rv_end_event(void *event){
    rv_finish_stone(event);
    rv_exit_complete();
    rv_settle_saved(rv_ptr(mm_base+0xd6ad30));
    ((void (*)(void *))(mm_base+0x2cfab0))(event);
    if(rv_loot&&rv_loot->receipt)rv_loot->receipt(event,0);
}
#endif
