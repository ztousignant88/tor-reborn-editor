/* The two saved personality bits also seed equipment. Leave them alone.
 * Derive a stable speaking part from immutable RVL1 fields only. Identity
 * survives growth, Chariot, promotion to a new body and later reunions. */
#ifndef TOR_RIVAL_PERSONAS_H
#define TOR_RIVAL_PERSONAS_H

enum { RV_HUMAN_VOICES=20, RV_PEOPLES=7, RV_VOICES=RV_HUMAN_VOICES+4*RV_PEOPLES };
typedef enum {
    RV_HELLO, RV_REMATCH, RV_FAMILIAR, RV_OLD_FOE, RV_LIFELONG, RV_ARRIVAL,
    RV_FOOT_EXIT, RV_STONE_EXIT, RV_LOSS, RV_BETRAYAL, RV_DEFEAT,
    RV_MAD_FIRST, RV_MAD_AGAIN, RV_MAD_LOSS, RV_MAD_END, RV_MAD_EXIT, RV_MAD_BETRAYAL,
    RV_CHALLENGE, RV_REFLECTION, RV_CUES
} RvCue;
#include "rival_personas.inc"

/* The seven nonhuman families are in dialogue order, not template order.
 * Skeletons, ghosts and legendary bodies all have human origins. */
static unsigned rv_people(const RvPerson *p){
    unsigned t=rv_base_body(rv_u16(p->row+2));
    if(t>=171&&t<=182)return 1+(t-171)/4;
    if(t>=167&&t<=170)return 4;
    if(t>=199&&t<=210&&rv_legend_body(p)!=RV_HOLLOW)return 5+(t-199)/4;
    return 0;
}

static unsigned rv_persona(const RvPerson *p){
    unsigned family=rv_people(p),voice=p->personality;
    uint32_t x=p->id^((uint32_t)p->origin<<16);
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    /* One in four selections leans toward a trade. No class is locked
     * to a particular temperament. Use the job before any transformation. */
    unsigned job=rv_first_job(p);
    if(family){
        if((x&3u)==1){
            if(family==1&&job==19)voice=0;       /* Hoplite */
            else if(family==1&&job==21)voice=2;  /* Patriarch */
            else if(family==2&&job==21)voice=0;  /* Matriarch */
            else if(family==2&&job==20)voice=1;
            else if(family==3&&job==8)voice=0;
            else if(family==4&&job==2)voice=0;
            else if(family==5&&job==8)voice=1;
            else if(family==6&&job==12)voice=0;
            else if(family==7&&job==62)voice=2;
        }
        return RV_HUMAN_VOICES+(family-1)*4+voice;
    }
    static const uint8_t trades[][2]={
        {0,0},{0,9},{10,3},{15,14},{12,13},{18,2},{7,2},{13,14},
        {6,16},{4,17},{5,3},{4,10},{8,11},{8,10},{19,7},{15,17},{12,14}
    };
    if((x&3u)==1&&job&&job<sizeof trades/sizeof *trades)return trades[job][voice&1];
    return 4*((x>>2)%5)+voice;
}

static const char *rv_personal(const RvPerson *p,RvCue cue){
    return rv_persona_lines[rv_persona(p)][cue];
}

static const char *rv_mark_words(const RvPerson *p,unsigned mode){
    /* A validated mark may occupy 18 bytes of the first row. */
    static const char *const lines[RV_PEOPLES][2]={
        {"%s! Your scent!" RV_NL "The hunt is mine alone.",
         "%s!" RV_NL "I know the scent of my old wound."},
        {"%s. Come closer." RV_NL "There is a price upon your breath.",
         "%s!" RV_NL "The first bite is yours."},
        {"%s! Stand out!" RV_NL "Your head will buy me a good axe.",
         "%s!" RV_NL "I've a score to settle. Come on!"},
        {"%s. Look up." RV_NL "They sent me to hunt you.",
         "%s!" RV_NL "I'd know that shadow anywhere."},
        {"%s! Found you!" RV_NL "I get a silver piece if you fall.",
         "%s!" RV_NL "Did you think I'd be quick to mend?"},
        {"%s! There you are." RV_NL "Hope they pay me for the search.",
         "%s!" RV_NL "I keep a little list. You're first."},
        {"%s. Your name!" RV_NL "Carved it in my rind for the hunt.",
         "%s!" RV_NL "I remember the cut you left me."}
    };
    unsigned family=rv_people(p);
    return family&&(mode==RV_HUNT||mode==RV_GRUDGE)?lines[family-1][mode==RV_GRUDGE]:NULL;
}

/* Keep the name and order clear even when the stone itself takes a
 * companion another turn. The caller owns the per-speaker text buffer. */
static const char *rv_company_order(unsigned family,int stone){
    static const char *const orders[RV_PEOPLES][2]={
        {"%s, fall back!" RV_NL "Let them follow my scent.",
         "%s, take the stone!" RV_NL "We'll hunt another day."},
        {"%s, draw back!" RV_NL "I'll cover your retreat.",
         "%s, your stone!" RV_NL "Slip their grasp while you can."},
        {"%s, get clear!" RV_NL "Can't fight for two of us!",
         "%s, stone! Now!" RV_NL "We'll have their hides next time."},
        {"%s, fall back!" RV_NL "Look for me above the ridge.",
         "%s, use your stone!" RV_NL "I'll look for you from the air."},
        {"%s, away!" RV_NL "Make them think they've won!",
         "%s, your stone!" RV_NL "Let's play at disappearing."},
        {"%s, run for it!" RV_NL "Keep what you've got and run!",
         "%s, use your stone!" RV_NL "Leave them nothing to pick over."},
        {"%s, back with me!" RV_NL "We live to see another spring.",
         "%s, your stone!" RV_NL "Before they carve us up!"}
    };
    return family&&family<=RV_PEOPLES?orders[family-1][!!stone]:NULL;
}

/* Reuse dialogue tailored to a particular incident before returning to the
 * soldier's own story. Only count companions present on this timeline. */
static const char *rv_greeting(const RvEncounter *e,const RvMember *m){
    const RvPerson *p=&m->who;
    const RvPack *pack=&e->packs[m-e->members];
    unsigned n=p->meetings,f=rv_people(p),v=rv_persona(p);
    int first=rv_first_here(pack),second=rv_second_here(pack);
    int wave=(m->turn_flags&RV_WAVE)!=0;
    if(!n||!p->id)return NULL;
    if(p->last_fate==RV_POISONED&&rv_has(p,97))
        return f?rv_culture_lines[f-1][4]:NULL;
    if(n%3==2&&(p->last_fate==RV_SHIFTED||p->last_fate==RV_FLED)){
        if(f)return rv_culture_lines[f-1][p->last_fate==RV_FLED];
        if(!wave)return NULL;
    }
    if((first||second)&&(n==1||n%3==0)){
        if(f){
            if((first&&pack->ally==RV_SWORN)||(second&&pack->second.kind==RV_SWORN))
                return rv_culture_lines[f-1][2];
            if(first&&second)return rv_culture_lines[f-1][5];
            /* Retain the original lines written for individual bonds. */
            if(first&&rv_linked(pack->ally)&&!wave)return NULL;
        }else if(n>1||second||rv_linked(pack->ally))return NULL;
    }
    if(!f&&!wave&&p->last_fate==RV_WITHDREW&&n%3==2&&
       (rv_form(p)||rv_legend_body(p)))return NULL;

    /* Stagger familiar lines so repeated waves and long careers don't
     * get stuck on a single greeting. Resolve ties in roster order. */
    static const RvCue early[]={RV_HELLO,RV_REMATCH,RV_CHALLENGE,RV_FAMILIAR,
        RV_REFLECTION,RV_OLD_FOE,RV_REMATCH,RV_FAMILIAR,RV_CHALLENGE,RV_REFLECTION};
    static const RvCue late[]={RV_LIFELONG,RV_OLD_FOE,RV_FAMILIAR,RV_REMATCH,RV_REFLECTION,RV_CHALLENGE};
    const unsigned count=sizeof early/sizeof *early;
    unsigned cue=wave&&n%4==1?RV_ARRIVAL:
        n<=count?early[n-1]:late[(n-count-1)%(sizeof late/sizeof *late)];
    unsigned occupied=0;
    for(const RvMember *other=e->members;other<m;other++){
        if(rv_persona(&other->who)==v){
            const char *line=rv_greeting(e,other);
            for(unsigned k=0;k<RV_CUES;k++)if(line==rv_persona_lines[v][k])occupied|=1u<<k;
        }
    }
    if(occupied&(1u<<cue)){
        const unsigned alternatives[]={RV_REMATCH,wave?RV_ARRIVAL:RV_HELLO,RV_CHALLENGE};
        for(unsigned i=0;i<3;i++)if(!(occupied&(1u<<alternatives[i]))){cue=alternatives[i];break;}
    }
    return rv_persona_lines[v][cue];
}
#endif
