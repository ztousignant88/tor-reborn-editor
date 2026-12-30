/* Dialogue reads the encounter as it stands on this timeline. Each
 * Madness voice keeps one fixation for the soldier's whole career. */
#ifndef TOR_RIVAL_VOICE_H
#define TOR_RIVAL_VOICE_H
typedef struct {
    unsigned mode,voice,flip,body,fear;
    int broken;
} RvVoice;
static int rv_first_here(const RvPack *pack){
    return pack->joined&&!(pack->flags&(RV_REACTED|RV_PET_LOST|RV_PET_LEFT));
}
static int rv_second_here(const RvPack *pack){
    return (pack->second.state&(RV_JOINED|RV_REACTED|RV_PET_LOST|RV_PET_LEFT))==RV_JOINED;
}
#include "rival_personas.h"
static RvVoice rv_voice(const RvEncounter *e,const RvMember *m){
    const RvPerson *p=&m->who;
    const RvMemory *a=&e->plans[m-e->members].goal;
    unsigned form=rv_form(p);
    unsigned voice=rv_persona(p)&3;
    return (RvVoice){a->mode,voice,(p->meetings+voice)&1,
        form?form:rv_legend_body(p),a->fear,
        !rv_rules.expressiveUndead&&(form==RV_SKEL||p->row[30]==1)};
}
/* Interleave the founding four's original lines with their new ones. */
static int rv_full_mad(const RvPerson *p,RvVoice v){
    return v.mode==RV_MAD&&!v.broken&&(rv_persona(p)>=4||(p->id&&p->meetings%4<2));
}
/* Keep the same recollection at the opening, in a loss, and at the
 * last breath. No outcome is promised until the battle has ended. */
static const char *rv_mad_open(RvVoice v,const RvMember *m,unsigned lost,int raised){
    unsigned fate=m->who.last_fate;
    if(v.broken){
        if(raised)return "Hnh... both..." RV_NL "Both... dead...?";
        if(lost==RV_RECRUITED)return "Went... with you..." RV_NL "Who... told...?";
        if(lost)return "Lost... one..." RV_NL "Still... hear...";
        if(fate==RV_RISEN)return "No... ears..." RV_NL "Still... so loud...";
        if(fate==RV_STILLED)return "Hush... hush..." RV_NL "Woke... me...";
        static const char *const bits[]={
            "One... two..." RV_NL "Who... else...?",
            "Hnh... heh..." RV_NL "Who... laughs...?",
            "My... face..." RV_NL "Give... back...",
            "Behind... me..." RV_NL "Always... behind..."
        };
        return bits[v.voice];
    }
    if(fate==RV_HOLLOWED)return "There's room in here for two." RV_NL "Which of you is laughing?";
    if(fate==RV_UNBURIED)return "The ring was to give me my life." RV_NL "Whose is this, then?";
    if(fate==RV_REDEEMED)return "The priest said to heed the gods." RV_NL "Must they all speak at once?";
    if(fate==RV_RISEN)return v.body==RV_GHOST?
        "I watched them lower me down." RV_NL "Who was it standing beside me?":
        "You can see clean through my skull." RV_NL "Where are they hiding?";
    if(raised)return "I paid to have one soul brought" RV_NL "back. Why do I hear two?";
    if(lost==RV_RECRUITED)return "You called my friend away." RV_NL "Now you call me. I hear you!";
    if(lost==RV_SLAIN)return "This one's alive. Feel the warmth." RV_NL "Why do I hear the other crying?";
    if(lost)return "Keep close. The last one vanished" RV_NL "when I shut my eyes.";
    if(fate==RV_STILLED)return "For one blessed hour, silence." RV_NL "Then you began again!";
    if(fate==RV_SHIFTED)return "The stone took me leagues away." RV_NL "You spoke right into my ear.";
    if(fate==RV_FLED)return "I fled alone. I know I did." RV_NL "Whose were the other footsteps?";
    if(m->turn_flags&RV_WAVE)return "Who called for me? Speak up!" RV_NL "I heard you plain a mile away.";
    static const char *const lines[][2]={
        {"I counted you twice." RV_NL "Which of you came back?",
         "Stand still, damn you!" RV_NL "I keep losing count."},
        {"That laugh again! Aye, I hear it." RV_NL "Even here, amongst mine own!",
         "Laugh now. Go on." RV_NL "I knew your voice in the dark."},
        {"You there! Take off that helm." RV_NL "I know my own face!",
         "I saw myself amongst your men." RV_NL "Which of us did you pay?"},
        {"Who gave the order to turn on me?" RV_NL "You there, behind me. Answer!",
         "Keep where I can see your hands." RV_NL "Aye, our lads too!"}
    };
    return lines[v.voice][v.flip];
}
static const char *rv_broken_open(RvVoice v,const RvMember *m,unsigned lost,int raised){
    if(raised)return "Uhh... you..." RV_NL "Back... too...";
    if(lost==RV_RECRUITED)return "Took... my friend..." RV_NL "Leave... this one...";
    if(lost==RV_SLAIN)return "Stay... close..." RV_NL "No more... graves...";
    if(lost)return "Hnn... stay..." RV_NL "Don't... go...";
    if(m->who.last_fate==RV_RISEN)return v.flip?
        "Ahh... my hands..." RV_NL "Only... bones...":
        "You... buried..." RV_NL "Me...";
    if(v.mode==RV_HUNT)return v.flip?"One... name..." RV_NL "Only... one...":"Hnh... paid..." RV_NL "Must... find...";
    if(v.mode==RV_GRUDGE)return v.flip?"Hnn... face..." RV_NL "I... remember...":"One... debt..." RV_NL "Still... owed...";
    if(v.fear)return "No... no..." RV_NL "Keep... away...";
    if(m->who.last_fate==RV_STILLED)return v.flip?
        "Uuh... light..." RV_NL "Again...?":"Left... me..." RV_NL "In... the dirt...";
    if(m->turn_flags&RV_WAVE)return "Hnh... wait..." RV_NL "For... me...";
    static const char *const bits[]={
        "Ranks... hold..." RV_NL "Hold...",
        "Hnh... heh..." RV_NL "You... again...",
        "Home... I..." RV_NL "Can't... go...",
        "There... there..." RV_NL "Found... you..."
    };
    return bits[v.voice];
}
/* Only a living, identified mark may be addressed by name. Keep a
 * separate borrowed buffer for each rival, away from defection text. */
static const char *rv_motive_open(const RvEncounter *e,const RvMember *m,RvVoice v,const char *name){
    static char words[RV_PARTY][160];
    unsigned i=(unsigned)(m-e->members);
    const RvMemory *a=&e->plans[i].goal;
    if(!name){
        if(v.broken||!v.fear)return NULL;
        if(v.fear==2)return "It was the sound of the claws..." RV_NL "I hear them even in my sleep.";
        return "Send your men to face me!" RV_NL "I've had my fill of monsters.";
    }
    const char *fmt=NULL;
    if(v.mode==RV_HUNT){
        if(v.broken)fmt="%s..." RV_NL "One... name...";
        else if(a->claims)fmt="%s. So it is you." RV_NL "They paid me well this time.";
        else fmt="%s, is it?" RV_NL "Yours is the only name on my writ.";
    }else if(v.mode==RV_GRUDGE){
        if(v.broken)fmt="%s..." RV_NL "I... remember...";
        else if(a->foe==a->mark)fmt="%s! Look upon me." RV_NL "Remember where you struck me?";
        else fmt="%s!" RV_NL "Will you let them die in your stead?";
    }
    if(!v.broken&&fmt&&(v.mode==RV_HUNT||a->foe==a->mark)){
        const char *native=rv_mark_words(&m->who,v.mode);
        if(native)fmt=native;
    }
    if(!fmt)return NULL;
    snprintf(words[i],sizeof words[i],fmt,name);
    return words[i];
}
static const char *const rv_return_lines[][4]={
    /* Emberlung */
    {"Your fire still burns in my lungs." RV_NL "Each breath a torment. You'll pay!",
     "Your fire burns with every breath." RV_NL "You'll pay for what I've suffered!",
     "Hush! Hear the logs crackle?" RV_NL "That's me breathing.",
     "Hhh... fire..." RV_NL "Still... burns..."},
    /* The Cairn */
    {"It took six men to dig me out." RV_NL "How many will it take to move me?",
     "I clawed my way out of that grave." RV_NL "Here I stand, and here I'll stay.",
     "One stone for each of you." RV_NL "Hold still. I keep losing count.",
     "Under... stone..." RV_NL "Never... again..."},
    /* The Lodestar */
    {"My hands still shake from that bolt." RV_NL "Let's see how steady yours are.",
     "I reached for a friend's hand." RV_NL "He shook the better part of an hour.",
     "Hark! The thunder's in my teeth." RV_NL "Shall I let it out?",
     "Hnn... shaking..." RV_NL "You... too..."},
    /* Thin Ice */
    {"A man struck this ice with an axe." RV_NL "It took him hours to loose his grip.",
     "One good blow will crack the ice." RV_NL "Mind the hand that strikes it.",
     "Something's knocking in the ice." RV_NL "For pity's sake, don't answer it.",
     "Cold..." RV_NL "Touch... and see..."},
    /* The Pilgrim */
    {"I begged the gods to spare my life." RV_NL "Now I ask it for the others.",
     "I saw the Light and prayed to live." RV_NL "Now I know why I was spared.",
     "One prayer for each of them." RV_NL "Why do I hear my own name twice?",
     "Light..." RV_NL "Spare... them..."},
    /* The Last Step */
    {"I laughed when he sold me the boots." RV_NL "That merchant saved my life, he did.",
     "I thought the boot merchant mad." RV_NL "Saved my life, he did.",
     "I'm standing here before you." RV_NL "Why am I still falling?",
     "Fell..." RV_NL "Flew... heh..."},
    /* The Old Wound */
    {"I hired a man to strike at my scar." RV_NL "By the end he could scarce graze me.",
     "I know that stroke. I ought to." RV_NL "I've parried it a thousand times.",
     "Every night I fight you in my room." RV_NL "Last night you drew no blood.",
     "Same... blow..." RV_NL "Learned... now..."},
};
static const char *rv_scar_open(const RvEncounter *e,const RvMember *m,RvVoice v){
    unsigned f=m->who.last_fate;
    if(f<RV_SCORCHED||f>RV_BEREAVED||!rv_has(&m->who,RV_EMBER+f-RV_SCORCHED))return NULL;
    unsigned variant=v.broken?3:v.mode==RV_MAD?2:v.voice&1;
    if(f==RV_BEREAVED){
        const uint8_t *pet=rv_protected_beast(e,m);
        if(!pet)return NULL;
        unsigned i=(unsigned)(m-e->members);
        static char line[RV_PARTY][112];
        const char *name=vs_native_name(pet+VS_CHARACTER);
        size_t len=0;
        if(name)while(len<24&&name[len]&&(unsigned char)name[len]>=32&&(unsigned char)name[len]<=126)len++;
        if(!len||len>23||name[len])name="my friend",len=9;
        const char *pattern=v.broken?"%s... close..." RV_NL "Can't... lose... you...":
            v.mode==RV_MAD?(len<=9?"%s, stay where I can see you." RV_NL "I can still hear the other one.":
                                   "%s, stay close." RV_NL "I can still hear the other one."):
            variant&&len<=12?"Easy, %s. Here by my side." RV_NL "I've buried one friend too many.":
                              "%s, stay close." RV_NL "I'll not lose you too.";
        snprintf(line[i],sizeof line[i],pattern,name);
        return line[i];
    }
    if(variant<2&&(f==RV_TRAINED||f==RV_SCORCHED)){
        const uint8_t *foe=rv_find_mark(rv_primary(),e->plans[m-e->members].goal.foe);
        if(f==RV_SCORCHED&&!foe)
            return "Each breath still burns like fire." RV_NL "Today I'll breathe it back at you.";
        if(f==RV_TRAINED){
            if(m->who.wound==18)return "They shot at me till dusk each day." RV_NL "I learned to watch the bow hand.";
            if(m->who.wound==7)return "I know the reach of that spear." RV_NL "My ribs taught me the first lesson.";
            if(foe&&m->who.wound==5){
                EsTable gear=es_table(0xd68308,152);
                for(unsigned h=0;h<2;h++){
                    const uint8_t *w=rv_weapon_row(gear,rv_u16(foe+VS_CHARACTER+0x54+2*h));
                    if(w&&w[2]==5)return "I trained with an axeman for this." RV_NL "He swung harder than you.";
                }
            }
            if(!foe||m->who.wound>=17)variant=0;
        }
    }
    return rv_return_lines[f-RV_SCORCHED][variant];
}
static const char *rv_voice_open(const RvEncounter *e,const RvMember *m){
    RvVoice v=rv_voice(e,m);
    const RvPerson *p=&m->who;
    unsigned family=rv_people(p),fate=p->last_fate;
    if(family&&!v.broken&&(v.mode!=RV_MAD||fate==RV_WINDSWEPT||fate==RV_DRENCHED||fate==RV_SAVED)&&
       fate>=RV_WINDSWEPT&&fate<=RV_TRAINED&&
       (fate<RV_SCORCHED||rv_has(p,RV_EMBER+fate-RV_SCORCHED)))
        return rv_scar_lines[family-1][fate-RV_WINDSWEPT];
    const char *scar=rv_scar_open(e,m,v);
    if(scar)return scar;
    if(m->who.last_fate==RV_DRENCHED){
        if(v.broken)return "Wet... still..." RV_NL "So... cold...";
        if(v.mode==RV_MAD)return "Dry, dry, dry! I wring my sleeves" RV_NL "and out pours the sea!";
        static const char *const tide[]={
            "Since you loosed that flood on me," RV_NL "I've not had a dry stitch to wear!",
            "I slept beside a roaring fire." RV_NL "Your cursed tide soaked it through.",
            "Three days in the sun, and still" RV_NL "your spell runs out of my boots!",
            "I've not been dry since your flood." RV_NL "Here, have a little of it back!"
        };
        return tide[v.voice];
    }
    if(m->who.last_fate==RV_WINDSWEPT){
        if(v.broken)return "Down... down..." RV_NL "Let... me...";
        if(v.mode==RV_MAD)return "Down, I said! Down!" RV_NL "Even my feet forsake me!";
        static const char *const wind[]={
            "Since your cursed gale, my feet" RV_NL "have not once touched the earth!",
            "I've left no footprint since that" RV_NL "cursed gust of yours. Not one!",
            "My feet have not touched the ground" RV_NL "since that damned gale of yours!",
            "Your foul wind took me off my feet." RV_NL "When will it deign to set me down?"
        };
        return wind[v.voice];
    }
    const RvPack *pack=e->packs+(m-e->members);
    unsigned first=rv_first_here(pack)?m->who.bond:0,second=rv_second_here(pack)?pack->priorSecond:0;
    unsigned lost=first>=RV_SLAIN?first:second>=RV_SLAIN?second:0;
    int raised=(first==RV_SLAIN&&m->who.ally&&rv_living(pack->ally)==m->who.ally)||
        (second==RV_SLAIN&&rv_cast.seconds[m->seat].kind&&
         rv_living(pack->second.kind)==rv_cast.seconds[m->seat].kind);
    if(!lost&&fate==RV_VANISHED){
        if(v.broken)return "Smoke... gone..." RV_NL "Still... here...";
        if(v.mode==RV_MAD)return "I held my breath till you were gone." RV_NL "Have I let it out yet?";
        static const char *const back[]={
            "You pursued me half a league." RV_NL "I was behind you all the while.",
            "I heard you coughing long after" RV_NL "I lost sight of you.",
            "So many blades, and naught" RV_NL "but smoke to whet them on.",
            "This time, mind the wind." RV_NL "It served me well the last."
        };
        return back[(p->meetings+p->personality)%4];
    }
    if(!lost&&fate==RV_PLUMED){
        if(v.broken)return "Wings... gone..." RV_NL "You... still here...";
        if(v.mode==RV_MAD)return "I counted six shadows as I flew." RV_NL "Whose were the other five?";
        static const char *const back[]={
            "You looked so small from aloft." RV_NL "I've come for a closer look.",
            "You'd scarce turned your backs" RV_NL "when I lit upon the battlements.",
            "Did you think me gone for good?" RV_NL "I followed you for leagues.",
            "I've kept an eye upon you since." RV_NL "You never once looked up."
        };
        return back[(p->meetings+p->personality)%4];
    }
    if(v.mode==RV_MAD){
        /* The original four also have special replies to transformations
         * and replacement companions. Don't swap another soldier's fears
         * into the new voices. */
        if(v.broken||(rv_persona(p)<4&&(!p->id||lost||v.body||p->meetings%4>=2)))
            return rv_mad_open(v,m,lost,raised);
        return rv_personal(p,p->meetings&1?RV_MAD_FIRST:RV_MAD_AGAIN);
    }
    if(!lost&&(m->who.last_fate<RV_RISEN||m->who.last_fate==RV_STILLED)){
        const RvPursuit *plan=&e->plans[m-e->members];
        const char *name=e==&rv_pending&&plan->goal.mark?rv_mark_name(plan):NULL;
        const char *words=rv_motive_open(e,m,v,name);
        if(words&&(v.broken||v.mode==RV_HUNT||p->meetings%3!=0))return words;
    }
    return v.broken?rv_broken_open(v,m,lost,raised):NULL;
}
static const char *rv_voice_loss(RvVoice v,unsigned kind){
    if(v.mode==RV_MAD){
        static const char *const lament[]={
            "One short... Count again!" RV_NL "I said count again!",
            "Who's laughing? Can't you see" RV_NL "I'm trying to hear a last word?",
            "No! That's my face in the dirt." RV_NL "Is it I who fell?",
            "Which of you did this?" RV_NL "Show me your hands. All of you!"
        };
        static const char *const fragments[]={
            "One... short..." RV_NL "Count... again...",
            "Hush... hush..." RV_NL "Don't... laugh...",
            "That... me...?" RV_NL "On... the ground...?",
            "Your... hands..." RV_NL "Show... me..."
        };
        return v.broken?fragments[v.voice]:lament[v.voice];
    }
    if(v.broken)return kind==RV_GRYPHON?"Whistle... can't..." RV_NL "Come... back...":
        v.flip?"Hnh... stay..." RV_NL "Stay... with me...":"No... no..." RV_NL "Take... me...";
    if(v.mode==RV_HUNT){
        if(v.flip&&kind>=RV_GUARD_WARRIOR&&kind<=RV_JUGGERNAUT)
            return "You spoke of buying back the farm." RV_NL "I kept your share for you.";
        /* Let the companion's own lament win over the contract. */
        if(!rv_living(kind)&&rv_partner_kind(kind)==RV_DRAGON)
            return "Easy, old friend. 'Tis only I." RV_NL "You may lay your head down now.";
        if(kind==RV_COCKATRICE||kind==RV_RUKH)
            return "I taught you to come at my call." RV_NL "Would that I'd taught you to flee.";
        return NULL;
    }
    if(v.mode==RV_GRUDGE)return v.flip?"I brought you into this." RV_NL "The quarrel was mine alone.":
        "One debt more." RV_NL "How am I to pay it, old friend?";
    if(v.body==RV_GHOST)return "Reach for me... Ah." RV_NL "I cannot take your hand.";
    if(v.body==RV_ROOD)return "All the sky was open to me." RV_NL "And I could not reach you.";
    if(v.body==RV_RING&&kind!=RV_LICH)return "I thought I had mastered death." RV_NL "What a poor pupil I was.";
    return NULL;
}
static const char *rv_voice_defection(RvVoice v){
    if(v.mode==RV_MAD){
        static const char *const second[]={
            "I counted you on both sides!",
            "You heard that laugh as well?",
            "Which of us did you swear to?",
            "So it was you behind me!"
        };
        static const char *const bits[]={"Both... sides...?","You... hear it...?","Which... of me...?","You... behind me..."};
        return v.broken?bits[v.voice]:second[v.voice];
    }
    if(v.broken)return v.flip?"Don't... leave...":"I... know... you...";
    if(v.mode==RV_HUNT)return "What price did they put on me?";
    if(v.mode==RV_GRUDGE)return "You know what they did to me!";
    if(v.body==RV_GHOST)return "Can you no longer hear me?";
    if(v.body==RV_RING)return "Did I bind you so poorly?";
    return NULL;
}
static const char *rv_voice_exit(RvVoice v,unsigned mode,int fulfilled){
    int stone=mode==RV_STONE;
    if(v.mode==RV_MAD){
        static const char *const stones[]={
            "One stone. One man." RV_NL "Why are there two of us?",
            "Laugh all you please." RV_NL "You'll have to find me first!",
            "This time the stone is mine." RV_NL "Let the other stay!",
            "Stand back! I know what happens" RV_NL "when I turn my back."
        };
        static const char *const runs[]={
            "One, two... Where's the third?" RV_NL "I must go back for him!",
            "Even the stones laugh at me!" RV_NL "I must get clear of this place.",
            "There he goes in my coat!" RV_NL "Out of my way!",
            "Hear them at my back?" RV_NL "Faster... I must go faster!"
        };
        if(v.broken)return stone?"Stone... hush..." RV_NL "Make... them stop...":"Feet... behind..." RV_NL "Run... run...";
        return stone?stones[v.voice]:runs[v.voice];
    }
    if(fulfilled){
        if(v.broken)return "Done... paid..." RV_NL "Let... me go...";
        return v.flip?"The writ is satisfied." RV_NL "Your quarrel is your own again.":
            "I was paid for one." RV_NL "The rest of you may go.";
    }
    if(v.broken)return stone?"Uhh... stone..." RV_NL "Away...":"Hnh... back..." RV_NL "Must... go...";
    if(v.mode==RV_HUNT)return stone?"You may have your advance back." RV_NL "I know when to cut my losses.":
        "No purse is worth the price." RV_NL "Find another fool!";
    if(v.mode==RV_GRUDGE)return stone?"The debt stands." RV_NL "I've paid enough for one day.":
        "I can wait." RV_NL "I've had practice enough at that.";
    if(v.fear)return "Keep them off me!" RV_NL "I cannot face that again!";
    if(v.body==RV_SKEL)return "Enough. I've left a rib behind." RV_NL "You may keep it.";
    if(v.body==RV_GHOST)return "The wind is turning." RV_NL "I shall go with it.";
    if(v.body==RV_ROOD)return "Forgive me." RV_NL "My courage was my own to find.";
    if(v.body==RV_RING)return "I have time enough." RV_NL "Can you say the same?";
    if(v.body==RV_HOLLOW)return "I've a good head on my shoulders." RV_NL "Such as it is, I'll keep it.";
    return NULL;
}
static const char *rv_voice_end(const RvEncounter *e,const RvMember *m){
    RvVoice v=rv_voice(e,m);
    const RvPursuit *plan=&e->plans[m-e->members];
    if(v.mode==RV_MAD){
        if(rv_full_mad(&m->who,v))return rv_personal(&m->who,RV_MAD_END);
        static const char *const last[][2]={
            {"One... two... No." RV_NL "I've counted myself twice.",
             "Leave a place in the ranks." RV_NL "I can't find... my place..."},
            {"There... Hear it now?" RV_NL "It's my own laugh...",
             "Why have you stopped laughing?" RV_NL "Was I... to laugh too?"},
            {"The other one..." RV_NL "Which of us did you strike?",
             "So it was my face..." RV_NL "Under that helm..."},
            {"Turn me over. Please..." RV_NL "I must see who's behind me.",
             "All that time I kept watch..." RV_NL "Who was at my back?"}
        };
        static const char *const fragments[]={
            "One... two..." RV_NL "Too... many...",
            "Hnh... heh..." RV_NL "My... laugh...?",
            "Other... me..." RV_NL "Your... turn...",
            "Behind... me..." RV_NL "Still... there...?"
        };
        return v.broken?fragments[v.voice]:last[v.voice][v.flip];
    }
    if(v.broken){
        if(v.mode==RV_HUNT)return plan->fulfilled?"Paid... now..." RV_NL "Sleep...":"Name... gone..." RV_NL "Can't... read...";
        if(v.mode==RV_GRUDGE)return "Still... owe..." RV_NL "You...";
        return v.flip?"Ahh... warm..." RV_NL "I'd... forgotten...":"Uhh... let..." RV_NL "Me... rest...";
    }
    if(v.mode==RV_HUNT){
        if(plan->fulfilled)return "The work is done..." RV_NL "Who'll collect the fee?";
        return v.flip?"The writ's in my coat..." RV_NL "Burn it. Please.":
            "Tell them... I'll return..." RV_NL "the earnest money...";
    }
    if(v.mode==RV_GRUDGE){
        if(plan->goal.mark&&plan->goal.mark==plan->bane)
            return "You again..." RV_NL "Was once not enough?";
        return v.flip?"What was it I meant to say..." RV_NL "when I had my chance?":
            "All this time I nursed a grudge." RV_NL "And this is all it comes to...";
    }
    if(v.fear)return v.fear==2?"I hear the claws again..." RV_NL "Keep them off me...":
        "Don't let them near me..." RV_NL "Even now, I can hear them.";
    const RvPerson *p=&m->who;
    if(p->id&&((e->finishes>>(2*(m-e->members)))&3u)!=RV_TICK&&
       (!v.body||p->meetings%3==0)&&(!v.flip||rv_people(p)||p->meetings%3==0))
        return rv_personal(p,RV_DEFEAT);
    if(v.body==RV_SKEL)return v.flip?"Lay me down the right way round." RV_NL "My feet toward home...":
        "My mother would have known me." RV_NL "Even so...";
    if(v.body==RV_GHOST)return v.flip?"I can hear the chapel bell." RV_NL "It's stopped tolling for me...":
        "I feel the ground..." RV_NL "Beneath my feet...";
    if(v.body==RV_HOLLOW)return m->who.row[6]==62?
        "I knew a song for parting..." RV_NL "How did it begin?":
        "Leave the candle burning..." RV_NL "A little longer...";
    if(v.body==RV_RING)return v.flip?"I cannot get the ring..." RV_NL "Off my hand...":
        "I kept the letter of the bargain." RV_NL "Every word...";
    if(v.body==RV_ROOD)return v.flip?"Catch me..." RV_NL "I've forgotten how to fall.":
        "The rood... Give it back..." RV_NL "To the priest...";
    /* Let a lethal poison tick speak for itself. For other casualties
     * alternate a professional habit with the soldier's personal voice. */
    if(((e->finishes>>(2*(m-e->members)))&3u)==RV_TICK||!v.flip)return NULL;
    switch(rv_job(&m->who)){
    case 2:return "My hand's gone slack..." RV_NL "Mind the string...";
    case 4:return "The bleeding... Press here." RV_NL "No, harder...";
    case 5:return "I had breath enough..." RV_NL "For one more spell...";
    case 6:return "Close the gap..." RV_NL "Where I stood...";
    case 7:return "I thought I knew..." RV_NL "What it was to be afraid...";
    case 8:return "I can hear you now..." RV_NL "What were you shouting?";
    case 9:return "That last stroke..." RV_NL "Show me... once more...";
    case 10:return "I've stood before a dragon..." RV_NL "And come away...";
    case 11:return "All that care..." RV_NL "And I left a trail...";
    case 12:return "My purse is empty..." RV_NL "Try the other boot...";
    case 13:return "I had the wind right..." RV_NL "I'm certain of it...";
    case 15:return "The seal... Don't break it..." RV_NL "Till I'm gone...";
    case 16:return "I can hear them calling..." RV_NL "All those I called...";
    case 17:return "I was promised eternity." RV_NL "What a short thing it is...";
    case 18:return "The light... I cannot..." RV_NL "See the light...";
    case 19:return "Hold fast..." RV_NL "I'll be with you... presently...";
    case 20:return "My legs... Why won't they..." RV_NL "Bear me up?";
    case 21:return "I read the ashes wrong..." RV_NL "That was my own pyre...";
    case 58:return "The ground..." RV_NL "How cold it is...";
    default:return NULL;
    }
}
#endif
