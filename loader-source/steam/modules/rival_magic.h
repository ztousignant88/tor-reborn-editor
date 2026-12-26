/* Signature spells are ordinary spellbooks. Check the actual class and
 * current level, including any edits to spell sets or book definitions. */
static unsigned rv_book(unsigned job,unsigned level,unsigned id){
    const EsTable jobs=es_table(0xd68338,0x52),fx=es_table(0xd68348,0x92),
        sets=es_table(0xd68350,1),items=es_table(0xd68318,6);
    if(!id||!level||!jobs.rows||!sets.rows||!fx.rows||!items.rows||
       job>=jobs.count||id>=fx.count)return 0;
    unsigned column=jobs.rows[job*jobs.stride+0x51];
    const uint8_t *effect=fx.rows+id*fx.stride;
    unsigned group=rv_u16(effect+0x90);
    if(group>=sets.count||column>=sets.stride||!effect[2]||effect[2]>13||
       (effect[0x7c]&&effect[0x7c]!=job))return 0;
    unsigned need=sets.rows[group*sets.stride+column];
    if(!need||need==255||level<need)return 0;
    unsigned cap=mfx_spellbook_capacity_active?1000:732;
    for(unsigned i=1;i<items.count&&i<cap;i++){
        const uint8_t *book=items.rows+i*items.stride;
        if(book[2]==0x22&&rv_u16(book+4)==id)return 1000+i;
    }
    return 0;
}
static const uint16_t rv_schools[5][4]={
    {126,140,139,0},{171,168,0,0},{173,170,0,0},{36,169,0,0},{203,166,0,0}
};
/* A matching missile gives a Resonance or Averse trait a real follow-up.
 * Read book and school permissions again on each deployment. */
static unsigned rv_missile(unsigned job,unsigned level,unsigned element){
    static const unsigned base[]={0,1,19,37,55,73,91,109,149};
    if(!element||element>8)return 0;
    EsTable fx=es_table(0xd68348,180);
    if(!fx.rows)return 0;
    for(unsigned n=4;n;n--){
        unsigned id=base[element]+n-1;
        if(id>=fx.count)continue;
        const uint8_t *spell=fx.rows+fx.stride*id;
        if(spell[42]==1&&spell[61]==element&&rv_book(job,level,id))return id;
    }
    return 0;
}
static unsigned rv_followup(unsigned id){
    if(id>=49&&id<=56)return id-48;
    return id==63||id==173?1:id==174?4:0;
}
static int rv_teachable(unsigned job,unsigned level,unsigned id){
    if(rv_followup(id))return !!rv_missile(job,level,rv_followup(id));
    if(id<73||id>77)return 0;
    for(unsigned i=0;i<3;i++)if(rv_book(job,level,rv_schools[id-73][i]))return 1;
    return 0;
}
/* Reserve at most two slots. Prefer gaps and then the last automatic roll.
 * Protect both native and expanded fixed spells from the source entry. */
static int rv_memorize(uint8_t *ch,const uint8_t *row,unsigned effect,unsigned *keep){
    unsigned book=rv_book(ch[0x49],ch[0x4a],effect);
    if(!book)return 0;
    unsigned count=es_slot_limit(ch),at=count;
    EsTable items=es_table(0xd68318,6);
    for(unsigned i=0;i<count;i++){
        unsigned old=loadout_spellbook(ch,i);
        if(old>=1000&&old-1000<items.count&&rv_u16(items.rows+(old-1000)*items.stride+4)==effect){
            *keep|=1u<<i;return 1;
        }
        if(!old&&at==count)at=i;
    }
    if(at==count)for(unsigned j=count;j;--j){
        unsigned i=j-1;
        unsigned fixed=i<4?rv_u16(row+0x86+2*i):(rv_u16(row+0x42+2*(i-4))&4095);
        if(!fixed&&!(*keep&(1u<<i))){at=i;break;}
    }
    if(at==count||!loadout_set_spellbook(ch,at,(uint16_t)book))return 0;
    *keep|=1u<<at;return 1;
}
/* Companions can be recruited. Give them ordinary, legal spellbooks
 * in at most two slots, with the same protection for fixed spells. */
static void rv_partner_magic(uint8_t *ch,const uint8_t *row,unsigned kind){
    unsigned first=0,second=0,keep=0,job=ch[0x49],level=ch[0x4a];
    if(rv_living(kind))kind=rv_living(kind);
    /* Select a spell theme by counterpart. rv_book still checks the
     * Templar's own spell set, level and class restrictions. */
    if(rv_templar(kind))kind=RV_GUARD_WARRIOR+(kind-RV_TEMPLAR_WARRIOR);
    if(kind==RV_SPIRIT_WIZARD||kind==RV_SPIRIT_WARLOCK)kind=RV_GHOST;
    switch(kind){
    case RV_GUARD_CLERIC:first=140;second=126;break;
    case RV_GUARD_WIZARD:case RV_GUARD_WARLOCK:case RV_GUARD_NECROMANCER:case RV_MATRIARCH:
        first=rv_missile(job,level,ch[0x4d]);second=173;break;
    case RV_GOURD_SONG:first=258;second=260;break;
    case RV_FAERIE:case RV_PUMPKIN:
        first=126;
        for(unsigned id=143;id>=140;--id)if(rv_book(job,level,id)){second=id;break;}
        break;
    case RV_GREMLIN:first=171;second=170;break;
    case RV_GHOST:first=173;second=rv_missile(job,level,ch[0x4d]);break;
    case RV_ANGEL:first=rv_missile(job,level,7);second=121;break;
    case RV_LICH:first=rv_missile(job,level,8);second=168;break;
    default:return;
    }
    if(first)rv_memorize(ch,row,first,&keep);
    if(second)rv_memorize(ch,row,second,&keep);
}
static unsigned rv_best_book(unsigned job,unsigned level,unsigned base){
    for(unsigned i=4;i;i--)if(rv_book(job,level,base+i-1))return base+i-1;
    return 0;
}
static void rv_signature_magic(uint8_t *ch,const RvPerson *p){
    unsigned keep=0,placed=0,body=rv_legend_body(p);
    unsigned job=ch[0x49],level=ch[0x4a];
    if(rv_has(p,RV_PILGRIM)||rv_has(p,RV_SADDLE)){
        unsigned heal=rv_best_book(job,level,140);
        if(heal)placed+=rv_memorize(ch,p->row,heal,&keep);
    }
    if(rv_has(p,RV_LODESTAR)){
        unsigned single=rv_missile(job,level,3),area=rv_best_book(job,level,41);
        if(single)placed+=rv_memorize(ch,p->row,single,&keep);
        if(area&&placed<2)placed+=rv_memorize(ch,p->row,area,&keep);
    }
    if(placed<2&&rv_has(p,RV_SADDLE))placed+=rv_memorize(ch,p->row,126,&keep);
    if(body==RV_RING||body==RV_ROOD){
        unsigned base=body==RV_RING?149:109;
        for(unsigned i=4;i&&!placed;--i)placed=rv_memorize(ch,p->row,base+i-1,&keep);
    }
    if(body==RV_HOLLOW&&ch[0x49]==62)
        for(unsigned i=263;i>=257&&placed<2;i--)placed+=rv_memorize(ch,p->row,i,&keep);
    for(unsigned k=0;k<rv_count(p)&&placed<2;k++){
        unsigned element=rv_followup(p->earned[k]);
        if(!element)continue;
        unsigned id=rv_missile(ch[0x49],ch[0x4a],element),before=keep;
        if(id&&rv_memorize(ch,p->row,id,&keep)&&before!=keep)placed++;
    }
    for(unsigned k=0;k<rv_count(p)&&placed<2;k++){
        unsigned id=p->earned[k];
        if(id<73||id>77)continue;
        const uint16_t *choices=rv_schools[id-73];
        for(unsigned j=0;j<3&&choices[j]&&placed<2;j++)
            placed+=rv_memorize(ch,p->row,choices[j],&keep);
    }
}
/* Score the equipment and spells actually present on the defeated actor.
 * A class name alone does not prove that it knows an offensive spell. */
static int rv_spell_context(const uint8_t *ch,unsigned id){
    if(!ch)return 0;
    EsTable items=es_table(0xd68318,6),fx=es_table(0xd68348,180);
    if(!items.rows||!fx.rows)return 0;
    for(unsigned i=0;i<es_slot_limit(ch);i++){
        unsigned book=loadout_spellbook(ch,i);
        if(book<1000||book-1000>=items.count)continue;
        const uint8_t *item=items.rows+(book-1000)*items.stride;
        unsigned effect=rv_u16(item+4);
        if(item[2]!=0x22||!effect||effect>=fx.count)continue;
        const uint8_t *e=fx.rows+fx.stride*effect;
        int damage=e[42]==1||e[68]==1||e[94]==1;
        if(id==78&&(e[42]==2||e[68]==2||e[94]==2))return 1;
        if(id==79&&e[2]&&e[2]<=8)return 1;
        if(id==80&&damage)return 1;
        if(id==149&&e[6])return 1;
        if((id==150||id==153)&&e[8])return 1;
        if(id==151&&damage&&e[2]>=1&&e[2]<=8)return 1;
        if(id==152&&damage)return 1;
        if(id==154&&ch[0x49]==11&&e[2]==11&&damage)return 1;
        if((id==175||id==176)&&ch[0x49]==62&&e[2]==13&&(id==176||e[42]==18))return 1;
    }
    return 0;
}

/* Both native result loops dispatch each target through 44e640.
 * The animated loop has two entries. Live playback calls 456d10,
 * which jumps directly to 44b300 and bypasses the call at 44c234.
 * Keep the command only while its own results are being applied. The
 * immediate loop also runs on prediction copies. rv_damage verifies
 * the actual battle, source and target before recording a finish. */
typedef struct { unsigned path,action,id,effect,cause;
    uint64_t stunned; } RvCastScope;
static _Thread_local RvCastScope rv_spell;
static unsigned rv_spell_cause(const uint8_t *action){
    if(!action||action[0]!=3)return 0;
    unsigned id=rv_u16(action+6);
    EsTable effects=es_table(0xd68348,180);
    if(!id||!effects.rows||id>=effects.count)return 0;
    const uint8_t *fx=effects.rows+effects.stride*id;
    if(fx[37]!=1||fx[2]<1||fx[2]>13)return 0;
    unsigned found=0;
    for(unsigned off=42;off<=94;off+=26)if(fx[off]==1){
        unsigned element=fx[off+19];
        static const uint8_t causes[]={0,RV_AIR,RV_EARTH,RV_LIGHTNING,RV_WATER,RV_FIRE,RV_ICE_SPELL,RV_LIGHT,RV_DARK};
        unsigned cause=element<sizeof causes?causes[element]:0;
        if(!cause||(found&&found!=cause))return 0;
        found=cause;
    }
    return found;
}
static RvCastScope rv_spell_scope(const uint8_t *cmd,unsigned path){
    if(!cmd||!rv_live||rv_pending.settled||(!rv_pending.arrived&&!rv_pending.discovery.armed))
        return (RvCastScope){0};
    return (RvCastScope){path,cmd[0],rv_u16(cmd+2),rv_u16(cmd+6),rv_spell_cause(cmd),0};
}
static void rv_cast_results(uint8_t *cmd,void **context,unsigned mode){
    RvCastScope previous=rv_spell;
    const uint8_t *before=rv_rush_cmd;
    rv_spell=rv_spell_scope(cmd,1);
    rv_rush_cmd=cmd;
    ((void (*)(uint8_t *,void **,unsigned))(mm_base+0x44b300))(cmd,context,mode);
    rv_spell=previous;
    rv_rush_cmd=before;
}
/* 366f12 applies the main command and 366f80 applies queued results.
 * The playback wrapper skips its own 16-byte header, then passes the
 * command and mode straight to 44b300. Keep the native mode and timing.
 * Scope each call separately, even on a tick with several active spells. */
static void rv_play_results(uint8_t *playback,void **context){
    RvCastScope previous=rv_spell;
    const uint8_t *before=rv_rush_cmd;
    rv_spell=rv_spell_scope(playback+0x10,3);
    rv_rush_cmd=playback+0x10;
    ((void (*)(uint8_t *,void **))(mm_base+0x456d10))(playback,context);
    rv_spell=previous;
    rv_rush_cmd=before;
}
static void rv_instant_results(uint8_t *cmd,void **context){
    RvCastScope previous=rv_spell;
    const uint8_t *before=rv_rush_cmd;
    rv_spell=rv_spell_scope(cmd,2);
    rv_rush_cmd=cmd;
    ((void (*)(uint8_t *,void **))(mm_base+0x44ba00))(cmd,context);
    rv_spell=previous;
    rv_rush_cmd=before;
}
