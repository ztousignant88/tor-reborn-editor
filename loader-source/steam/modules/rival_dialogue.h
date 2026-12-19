/* CommentJob holds a borrowed pointer until the camera has found the speaker.
 * Use permanent game text, one page per turn, with explicit Reborn line breaks.
 * Never advance the campaign RNG to choose dialogue. */
#ifndef TOR_RIVAL_DIALOGUE_H
#define TOR_RIVAL_DIALOGUE_H
#include "rival_campaign.h"
#define RV_NL "\xef\xa3\xbf\x80"
#include "rival_company_lines.h"
#include "rival_voice.h"
#include "rival_reactions.h"
#include "rival_undead_lines.h"
#include "rival_legend_text.h"
/* CommentJob borrows the text until
 * dismissal, so copy the native name before its caller returns. */
static const char *rv_defection_for(const RvEncounter *e,const RvMember *m,const char *name,unsigned kind){
    static char messages[RV_PARTY][2][160];
    unsigned owner=(unsigned)(m-e->members);
    if(owner>=RV_PARTY)return NULL;
    char *text=messages[owner][kind!=e->packs[owner].ally];
    static const char *const answer[][2]={
        {NULL,NULL},
        {"Who freed you from the fowler?", "I thought we two were of a mind."},
        {"Tell me this is some jest of yours.", "Have they promised you my purse?"},
        {"I watered you with my own hands!", "Was my garden so ill kept?"},
        {"Even in death you swore to serve!", "Who drew you forth from the earth?"},
        {"Was it their voice you heard?", "And who shall hear me now?"},
        {"Have you forgotten my whistle?", "I raised you from a hatchling!"},
        {"Whose mark is graven on your brow?", "What word have they that I lack?"},
        {"Have I fallen so far from grace?", "Whom shall I pray to now?"},
        {"Was I so poor a pupil, master?", "Am I to be your next offering?"},
        {"Who kept your egg warm all winter?", "Do you remember my voice no more?"}
    };
    if(!kind||rv_linked(kind)||kind>RV_LAST_ALLY||!e->packs[m-e->members].joined)return NULL;
    const RvPerson *p=&m->who;
    unsigned v=(p->personality+p->meetings)&1u;
    const char *second;
    if(rv_living(kind))second=v?"You heard them, then? And not me?":"Aye, choose for yourself at last.";
    else if(kind>=RV_GUARD_WARRIOR)second=v?"Were we not sworn to one another?":"Did you mean to leave me here?";
    else if(kind==RV_OCTOPUS||kind==RV_DAGON||kind==RV_KRAKEN)second="Who cut you free of the nets?";
    else if(kind==RV_CYCLOPS||kind==RV_SPRIGGAN)second="I trusted you to guard my back!";
    else second=answer[rv_partner_kind(kind)][v];
    if(kind==RV_GRYPHON&&rv_form(p)==RV_SKEL)
        second="Do you fear this face of mine?";
    /* Keep the full name or use a direct address. Exclude game markup
     * and avoid clipping a name or cutting a multibyte character. */
    unsigned n=0;
    if(name)while(n<15&&name[n]>=32&&name[n]<=126)n++;
    if(!n||n==15||name[n])name="Old friend";
    const char *call="How could you?";
    if(kind!=RV_GRYPHON){
        static const char *const calls[]={"How could you?", "Come back!", "Stay!", "Wait!"};
        call=calls[(p->personality+p->meetings+kind)%4];
    }
    RvVoice speaker=rv_voice(e,m);
    RvParting prior=rv_other_loss(e->packs+owner,kind);
    int hired=speaker.mode==RV_HUNT&&kind>=RV_GUARD_WARRIOR&&kind<=RV_JUGGERNAUT;
    const char *personal=rv_followup_defection(speaker,prior,e->plans[owner].fulfilled,hired);
    /* An animal has no share in an assassin's fee. */
    if(!personal&&hired&&e->plans[owner].fulfilled&&!speaker.broken)
        personal="The deed is done. Why turn now?";
    if(!personal&&(speaker.mode!=RV_HUNT||hired||speaker.broken))
        personal=rv_voice_defection(speaker);
    if(!speaker.broken&&p->id){
        if(rv_full_mad(p,speaker))
            personal=prior.kind?"Both gone! Which of you was real?":rv_personal(p,RV_MAD_BETRAYAL);
        else if(!prior.kind&&!personal&&!rv_living(kind)&&kind!=RV_LICH&&kind!=RV_ANGEL&&
                (rv_people(p)||p->meetings%3!=0))
            personal=rv_personal(p,RV_BETRAYAL);
    }
    if(personal)second=personal;
    if(speaker.broken)call="Hnn...";
    else if(speaker.mode==RV_MAD)call="Wait!";
    else if(prior.kind)call=prior.fate==RV_RECRUITED?"You too?":"Wait!";
    else if(hired)call="We had a bargain!";
    snprintf(text,sizeof messages[0][0],"%s! %s" RV_NL "%s",name,call,second);
    return text;
}
static const char *rv_lament_for(const RvEncounter *e,const RvMember *m,unsigned kind){
    static const char *const lines[][2]={
        {NULL,NULL},
        {"Hush, now. Fold your wings." RV_NL "I'll carry you home.",
         "So small a grave..." RV_NL "How am I to dig it?"},
        {"Come, play me false once more." RV_NL "Up with you, you little knave!",
         "Where's that wicked laugh?" RV_NL "I'd give much to hear it now."},
        {"I know that trick, old gourd." RV_NL "Come now... The jest is over.",
         "A seed... Leave me but one seed." RV_NL "I'll tend it myself."},
        {"I kept your bones these many years." RV_NL "What shall I bury now?",
         "So ends the oath that bound us." RV_NL "Go to your rest, old friend."},
        {"Stay! I had so much to tell you." RV_NL "I thought we had all eternity.",
         "Speak to me." RV_NL "Once more, ere the wind dies."},
        {"Up, lad! Into the wind!" RV_NL "Up, I say... I beg you.",
         "I took you from the nest myself." RV_NL "Would I'd left you there!"},
        {"The rune is whole. Why won't you" RV_NL "rise? I bid you rise!",
         "Your heart was hewn of stone." RV_NL "Would that mine were, too."},
        {"You were sent to watch over me." RV_NL "Who was to watch over you?",
         "Take back your mercy, gods!" RV_NL "Give me back my guardian!"},
        {"Master! You swore that death" RV_NL "had no more claim on you!",
         "You taught me to summon the dead." RV_NL "Answer me, master!"},
        {"They told me you would outlive me." RV_NL "I took some comfort in it.",
         "Come, my fierce one. Bare your" RV_NL "teeth at me, as you used to."}
    };
    if(!kind||kind>RV_LAST_ALLY||!e->packs[m-e->members].joined)return NULL;
    const RvPerson *p=&m->who;
    unsigned owner=(unsigned)(m-e->members);
    RvVoice speaker=rv_voice(e,m);
    RvParting prior=rv_other_loss(e->packs+owner,kind);
    if(rv_full_mad(p,speaker)){
        if(prior.kind)return prior.fate==RV_RECRUITED?
            "One walks away, one falls..." RV_NL "Which of them am I?":
            "I shut my eyes after the first!" RV_NL "How did I see you fall?";
        return rv_personal(p,RV_MAD_LOSS);
    }
    const char *followup=rv_followup_loss(speaker,kind,prior,e->plans[owner].fulfilled);
    if(followup)return followup;
    /* Losing a projection is different from losing a mortal companion. */
    if(kind==RV_SHADE&&speaker.mode!=RV_MAD)
        return speaker.broken?"Light... alone..." RV_NL "Where... am I...?":rv_company_lament(kind,speaker.flip);
    /* Kin are irreplaceable. Even an assassin bids a friend farewell. */
    if(kind==RV_SWORN&&!speaker.broken&&speaker.mode!=RV_MAD&&rv_people(p))
        return rv_culture_lines[rv_people(p)-1][3];
    if(rv_beast_kin(kind)&&speaker.mode!=RV_MAD){
        if(speaker.broken)return "Old... friend..." RV_NL "Fare... well...";
        if(speaker.mode==RV_GRUDGE&&!rv_living(kind))
            return "The quarrel was mine alone." RV_NL "Farewell, old friend. Forgive me.";
        return rv_company_lament(kind,speaker.flip);
    }
    if(!speaker.broken&&speaker.mode==RV_HUNT&&e->plans[owner].fulfilled&&
       kind>=RV_GUARD_WARRIOR&&kind<=RV_JUGGERNAUT)
        return "I came to tell you it was done." RV_NL "You can lay your arms aside...";
    const char *personal=rv_voice_loss(speaker,kind);
    if(personal)return personal;
    if(p->id&&!speaker.broken&&!rv_linked(kind)&&!rv_living(kind)&&
       kind!=RV_LICH&&kind!=RV_ANGEL&&rv_partner_kind(kind)!=RV_SKEL&&rv_partner_kind(kind)!=RV_GHOST&&
       speaker.mode==RV_CALM&&p->meetings%3!=0)
        return rv_personal(p,RV_LOSS);
    if(kind==RV_GRYPHON&&rv_form(p)==RV_SKEL)
        return p->bond==RV_SLAIN?"Another grave to dig..." RV_NL "And mine still lies empty.":
            "He knew me, bones and all." RV_NL "The only soul who knew me.";
    const char *newLine=rv_company_lament(kind,(p->personality+p->meetings)&1);
    return newLine?newLine:lines[rv_partner_kind(kind)][(p->personality+p->meetings)&1];
}
/* An arrival and a defeat can happen on the same turn. Don't presume an
 * earlier greeting, a particular killer, or the outcome of the survival roll. */
static const char *rv_last_words(const RvEncounter *e,const RvMember *m){
    static const char *const lines[][4]={
        {"Close the ranks..." RV_NL "Never mind me.",
         "There goes my share..." RV_NL "of the spoils...",
         "I swore I'd see them home." RV_NL "Every last one...",
         "So near..." RV_NL "I had you, damn you..."},
        {"My tongue..." RV_NL "I cannot feel my tongue.",
         "Bitter..." RV_NL "Gods, how bitter...",
         "Water... I beg you..." RV_NL "A little water...",
         "The venom..." RV_NL "It's reached my heart..."},
        {"The wards..." RV_NL "I set them all aright...",
         "I'd a word for this..." RV_NL "How did it go?",
         "I can scarce..." RV_NL "draw breath to speak...",
         "All those years..." RV_NL "bent over a book..."},
        {"Go on, old friend..." RV_NL "Away with you...",
         "Easy, lad..." RV_NL "There's naught to fear...",
         "No need of a tether..." RV_NL "now...",
         "Ah, to have wings..." RV_NL "but for a moment..."},
        {"I hear them..." RV_NL "They call me by my name.",
         "Is that the bell..." RV_NL "of the old chapel?",
         "The earth is warm..." RV_NL "I'd forgotten.",
         "How quiet it is..." RV_NL "How very quiet..."}
    };
    const char *personal=rv_voice_end(e,m);
    if(personal)return personal;
    unsigned used[5]={0};
    for(unsigned i=0;i<e->count;i++){
        const RvPerson *p=&e->members[i].who;
        unsigned job=p->row[6],cause=(e->finishes>>(2*i))&3u;
        unsigned kind=rv_form(p)?4:cause==RV_TICK?1:job==3?2:job==14&&e->packs[i].joined&&
            e->packs[i].ally==RV_GRYPHON&&!(e->packs[i].flags&(RV_PET_LOST|RV_REACTED))?3:0;
        unsigned voice=(p->personality+p->meetings)%4;
        while(used[kind]&(1u<<voice))voice=(voice+1)%4;
        if(m==e->members+i)return lines[kind][voice];
        used[kind]|=1u<<voice;
    }
    return NULL;
}
static const char *rv_new_companion(const RvPerson *p){
    if(rv_beast_kin(p->ally))return "I still turn to call, come dusk." RV_NL "Naught answers me now.";
    if(p->ally==RV_SHADE)return "You slew my shadow once." RV_NL "And yet, come dawn, there it was.";
    if(p->ally==RV_SWORN)return "Back to back, as we swore." RV_NL "Let them come.";
    /* Earlier saves know the old companion's kind, but not how it left. */
    int taken=p->bond==RV_RECRUITED,dead=p->bond==RV_SLAIN;
    if(!dead&&!taken)return "The last is gone. Come closer." RV_NL "I've no wish to lose you, too.";
    if(rv_living(p->ally)&&p->ally>=RV_Z_GRYPHON)
        return taken?"I paid to have my friend back." RV_NL "You had only to ask.":
            "I won't buy another life." RV_NL "This one shall have my care.";
    if(p->ally==RV_LICH)
        return taken?"My master serves you now?" RV_NL "Then rise, old bones, and serve me.":
            "I called upon my master." RV_NL "Only these bones made answer.";
    if(p->ally==RV_ANGEL)
        return taken?"Even heaven has taken your part!" RV_NL "Come, little one. We stand alone.":
            "I prayed for wings to shelter me." RV_NL "Such little wings they sent.";
    if(p->ally==RV_GRYPHON){
        if(taken)return "Does my old friend still come" RV_NL "when you whistle? This one shall.";
        return "I buried those bells myself." RV_NL "This one shall fly in silence.";
    }
    if(p->ally==RV_OCTOPUS||p->ally==RV_DAGON||p->ally==RV_KRAKEN)
        return taken?"It took me weeks to win its trust." RV_NL "How long did you need?":
            "The fishermen kept this one for me." RV_NL "Mind the nets, now.";
    if(rv_partner_kind(p->ally)==RV_DRAGON)
        return taken?"Does the old one still know me?" RV_NL "Best keep these two apart.":
            "I kept a scale from the last." RV_NL "Pray I need no more keepsakes.";
    if(rv_partner_kind(p->ally)==RV_GOLEM)
        return taken?"You've my first work in your ranks." RV_NL "Come, see what I've learnt since.":
            "I kept one stone of the old." RV_NL "It beats within this one's breast.";
    if(taken)return p->meetings%2?
        "You won my last friend with words." RV_NL "Try them on this one, if you dare.":
        "Still buying friends, are you?" RV_NL "This one knows what your word buys.";
    return p->meetings%2?
        "I lost a friend the last time." RV_NL "Keep behind me. Swear it.":
        "I dug one grave with these hands." RV_NL "I'll not dig yours as well.";
}
/* A declaration occupies the usual greeting, never a second comment.
 * A commander, a wit and a penitent lead with different readings. Each
 * of the seven peoples has its own mapping of the four local voices. */
static const char *rv_legend_open(const RvEncounter *e,const RvMember *m){
    const RvPerson *p=&m->who;
    unsigned id=rv_legend_trait(p->earned);
    if(!id||!p->id||!p->meetings||p->last_fate==RV_POISONED)return NULL;
    const RvPack *pack=e->packs+(m-e->members);
    unsigned a=rv_first_here(pack)?pack->ally:0,b=rv_second_here(pack)?pack->second.kind:0;
    if(rv_company_id(id)&&(!a||!b||!rv_company_accepts(id,a)||!rv_company_accepts(id,b)))return NULL;
    if((id==131&&a!=RV_ANGEL&&b!=RV_ANGEL)||(id==132&&a!=RV_LICH&&b!=RV_LICH)||
       (id==RV_KIN&&a!=RV_SWORN&&b!=RV_SWORN)||(id==RV_SHADOW&&a!=RV_SHADE&&b!=RV_SHADE)||
       (id==RV_BEAST_KIN&&!rv_beast_kin(a)&&!rv_beast_kin(b)))return NULL;
    int first=rh_enabled;
    for(unsigned j=0;j<rh_count;j++)if(rh_entries[j].id==p->id){
        first=rv_legend_trait(rh_entries[j].traits)!=id;break;
    }
    /* Let personal history and the speaker's native voice alternate
     * with the legend. Keep a stable choice across redraw and Chariot. */
    if(!first&&p->meetings%2==0)return NULL;
    static const uint8_t readings[RV_VOICES]={
        0,1,2,0, 0,1,1,0, 1,2,0,1, 0,2,2,2, 1,1,2,2,
        0,0,2,1, 2,0,0,1, 0,1,0,1, 0,2,2,1, 1,0,2,1, 1,0,2,1, 1,2,2,1
    };
    unsigned tone=readings[rv_persona(p)];
    if(!first&&p->meetings%4==1)tone=(tone+1+(p->meetings/4)%2)%3;
    unsigned used=0;
    const char *const *lines=rv_legend_text[id].opening;
    for(const RvMember *prev=e->members;prev<m;prev++){
        if(rv_legend_trait(prev->who.earned)!=id)continue;
        const char *chosen=rv_legend_open(e,prev);
        for(unsigned k=0;k<3;k++)if(chosen==lines[k])used|=1u<<k;
    }
    for(unsigned k=0;k<3;k++)if(!(used&(1u<<((tone+k)%3))))return lines[(tone+k)%3];
    return NULL;
}
static const char *rv_speech(const RvEncounter *e,const RvMember *m){
    const RvPerson *p=&m->who;
    const RvPack *pack=e->packs+(m-e->members);
    const char *specific=rv_voice_open(e,m);
    if(specific)return specific;
    int paired=rv_first_here(pack);
    int replaced=paired&&p->ally&&p->bond!=RV_TOGETHER;
    if(p->last_fate==RV_HOLLOWED){
        unsigned voice=rv_persona(p);
        if(p->id&&voice<RV_HUMAN_VOICES)return rv_hollow_lines[voice];
        if(p->row[6]==62)return "A fine voice, they say. Would that" RV_NL "I had my own face to go with it.";
        if(p->row[6]==8)return "Look well! Your damned sorcery" RV_NL "has made a harvest fool of me!";
        return "My own mother set a candle in me." RV_NL "Gods, she knew me not!";
    }
    if(p->last_fate==RV_UNBURIED)
        return "You took the purse. The ring lay" RV_NL "sewn within the lining of my coat.";
    if(p->last_fate==RV_REDEEMED)
        return "You left my bones for the crows." RV_NL "A priest came by, bearing a rood.";
    if(paired&&p->bond==RV_SLAIN&&rv_second_here(pack)&&pack->priorSecond==RV_SLAIN){
        unsigned old=rv_cast.seconds[m->seat].kind;
        unsigned raised=0;
        if(p->ally&&rv_living(pack->ally)==p->ally&&rv_base_beast(pack->second.kind))raised=pack->ally;
        if(old&&rv_living(pack->second.kind)==old&&rv_base_beast(pack->ally))raised=pack->second.kind;
        if(raised&&rv_partner_kind(raised)==RV_DRAGON)return rv_raised_dragon();
        if(raised)return "One I bought at the fair." RV_NL "The necromancer raised the other.";
    }
    const char *returning=paired?rv_reunion(pack->ally,p->ally,p->bond,(p->meetings+p->personality)&1):NULL;
    if(!returning&&rv_second_here(pack))
        returning=rv_reunion(pack->second.kind,rv_cast.seconds[m->seat].kind,pack->priorSecond,(p->meetings+p->personality)&1);
    if(returning)return returning;
    if(p->last_fate==RV_RISEN){
        if(rv_form(p)==RV_SKEL){
            if(replaced&&pack->ally==RV_GRYPHON&&p->bond==RV_RECRUITED)
                return "You took my friend, then my flesh." RV_NL "This one stays with me!";
            if(replaced&&pack->ally==RV_GRYPHON&&p->bond==RV_SLAIN)
                return "Two graves, and only I rose." RV_NL "I'll not lose this one, too.";
            if(paired&&pack->ally==RV_GRYPHON)
                return replaced?"I lost one friend to this war." RV_NL "These bones shall guard the next.":
                    "I've neither lips nor breath." RV_NL "Yet he heard me whistle.";
            return "I had them carve my name in stone." RV_NL "What a waste of good coin.";
        }
        if(replaced)return rv_new_companion(p);
        if(rv_form(p)==RV_GHOST)
            return "The priest read out my name." RV_NL "I stood beside him as he did.";
    }
    if(replaced)return rv_new_companion(p);
    if(rv_second_here(pack)&&pack->priorSecond>=RV_SLAIN){
        RvPerson lost=*p;
        lost.ally=rv_cast.seconds[m->seat].kind;lost.bond=pack->priorSecond;
        return rv_new_companion(&lost);
    }
    if(p->last_fate==RV_STILLED)
        return rv_form(p)==RV_SKEL?"You scattered my bones so far," RV_NL "I lack a finger still.":
            "I heard you leave the field." RV_NL "For a time, I hoped to follow.";
    const char *legend=rv_legend_open(e,m);
    if(legend)return legend;
    const char *greeting=rv_greeting(e,m);
    if(greeting)return greeting;
    if(!paired&&rv_second_here(pack)){
        unsigned other=pack->second.kind;
        const char *survivor=rv_company_greeting(other,(p->personality+p->meetings)&1);
        return survivor?survivor:"Stay by me." RV_NL "I can ill afford to lose you, too.";
    }
    if(m->turn_flags&RV_WAVE){
        if(paired&&rv_second_here(pack)&&!pack->priorSecond){
            const char *together=rv_pair_greeting(pack->ally,pack->second.kind);
            if(together)return together;
        }
        static const char *const arrival[]={
            "Make way, lads!" RV_NL "I've business with this lot.",
            "Did you think I'd let you" RV_NL "have all the sport?",
            "I knew that banner..." RV_NL "Even from the far ridge.",
            "I've marched half the night" RV_NL "to catch you here."
        };
        unsigned voice=(p->personality+p->meetings)%4;
        for(unsigned i=0;i<e->count;i++){
            const RvMember *other=e->members+i;
            if(other==m)break;
            if((other->turn_flags&RV_WAVE)&&
               (other->who.personality+other->who.meetings)%4==voice)voice=(voice+1)%4;
        }
        return arrival[voice];
    }
    if(!paired&&p->last_fate==RV_WITHDREW){
        unsigned body=rv_legend_body(p);
        if(body==RV_RING)return "I have outlived better men." RV_NL "And worse, I daresay.";
        if(body==RV_ROOD)return "From above you all look alike." RV_NL "Save for that banner.";
        if(body==RV_HOLLOW)return "A child drew me a smile in chalk." RV_NL "I fear the rain has washed it off.";
        if(rv_form(p)==RV_GHOST)return "I was here when you passed before." RV_NL "You looked straight through me.";
        if(rv_form(p)==RV_SKEL)return "I know you by your tread." RV_NL "I used to march to it in my sleep.";
    }
    static const char *const companion[]={
        NULL,
        "Have a care, little one." RV_NL "They shoot to kill.",
        "Mind our bargain, imp." RV_NL "You'll have your due.",
        "What, laughing still?" RV_NL "Go on, then. Give them a fright.",
        "Up, old friend." RV_NL "One last watch upon the wall.",
        "Aye, I hear you." RV_NL "They'll answer for it.",
        "Easy, my sweet." RV_NL "Let me loose the jesses first.",
        "What use are walls to me?" RV_NL "I bring my own.",
        "What have I done to merit" RV_NL "such company?",
        "You promised me an army." RV_NL "I see but one.",
        "No, no. The horses are ours." RV_NL "There, beyond the pennon!"
    };
    static const char *const familiar[]={
        NULL,
        "There, upon my shoulder." RV_NL "As we practised.",
        "A purse for every helm, was it?" RV_NL "You drive a hard bargain, imp.",
        "Hush! Save that laugh of yours" RV_NL "for the look upon their faces.",
        "Do you recall the drill?" RV_NL "Aye. As if it were yesterday.",
        "They've no ears for the dead." RV_NL "Speak through me, then.",
        "Aye, I see them too." RV_NL "Steady, now. Wait for my hand.",
        "Feel the ground beneath you?" RV_NL "My old friend knows your tread.",
        "You kept watch all the long night." RV_NL "Let me take the first blow.",
        "Spare me the sermon, master." RV_NL "I know the price.",
        "You once slept here in my sleeve." RV_NL "Now you blot out the very sun."
    };
    static const char *const poison[]={
        "One drop nearly did for me." RV_NL "I've saved the rest for you.",
        "The leech bade me give up wine." RV_NL "Of venom he said nothing.",
        "Do you know the taste of it?" RV_NL "I do. Even now."
    };
    static const char *const returns[2][4]={
        {"You saw me vanish." RV_NL "Where did you think I'd go?",
         "That stone cost me a month's pay." RV_NL "I've come to collect.",
         "I left good men behind." RV_NL "I owe them this much.",
         "A stone took me home." RV_NL "I walked the whole way back."},
        {"I know that road well enough." RV_NL "Mind you keep it open, lads.",
         "I ran till my boots gave out." RV_NL "What think you of the new pair?",
         "They spat at my feet when I" RV_NL "came home. I had to come back.",
         "You'd have caught me that day" RV_NL "had you laid down your arms."}
    };
    /* Each voice remembers a retreat, a defeat and a long acquaintance.
     * No line assumes Denam, the killer or a former companion is present. */
    static const char *const replies[4][6]={
        {"I know that banner." RV_NL "Close ranks, lads!",
         "Hold your ground!" RV_NL "I know what comes next.",
         "You left me for the crows." RV_NL "They went hungry.",
         "My lads took me for dead." RV_NL "So did yours, it seems.",
         "No need to point them out, lad." RV_NL "I know them well enough.",
         "The young ones think you" RV_NL "cannot bleed. Shall we see?"},
        {"We parted in some haste." RV_NL "My apologies.",
         "Hah! And here I was beginning" RV_NL "to miss you.",
         "The priest had scarce begun" RV_NL "when I sat up.",
         "My brother's spent my share" RV_NL "of the inheritance already.",
         "To think I once had to ask" RV_NL "your name.",
         "Come, old friend." RV_NL "We know the steps by now."},
        {"They called me coward for leaving." RV_NL "I shan't give them cause today.",
         "I yielded the field once." RV_NL "You'll have to take it this time.",
         "My kin have mourned me once." RV_NL "Once will do.",
         "The wound's long healed." RV_NL "The debt remains.",
         "They bade me leave you be." RV_NL "Would that I could.",
         "How many graves lie between us" RV_NL "now, I wonder?"},
        {"Ware the flank!" RV_NL "I've seen their tricks before.",
         "Save your breath. I know the way" RV_NL "back. I took it last time.",
         "They dug my grave a hand" RV_NL "too shallow.",
         "I owe a surgeon half a year's pay." RV_NL "And you the other half.",
         "My lads know your face" RV_NL "as well as I do.",
         "One of us must yield." RV_NL "I've no mind to."}
    };
    /* Reserve in roster order, so two or three similar rivals never repeat
     * the same line. Changing turn order must not change the selection. */
    unsigned used=0,venom=0,departed[2]={0};
    for(unsigned i=0;i<e->count;i++){
        const RvPerson *who=&e->members[i].who;
        if(!who->meetings)continue;
        if(who->last_fate==RV_SHIFTED||who->last_fate==RV_FLED){
            unsigned method=who->last_fate==RV_FLED;
            unsigned k=(who->personality+who->meetings+1u)%4;
            while(departed[method]&(1u<<k))k=(k+1)%4;
            if(p==who)return returns[method][k];
            departed[method]|=1u<<k;
        }else if(who->last_fate==RV_POISONED&&rv_has(who,97)){
            unsigned k=(who->meetings-1u)%3;
            while(venom&(1u<<k))k=(k+1)%3;
            if(p==who)return poison[k];
            venom|=1u<<k;
        }else if(rv_first_here(e->packs+i)&&e->packs[i].ally&&e->packs[i].ally<=RV_LAST_ALLY){
            unsigned kind=rv_partner_kind(e->packs[i].ally);
            const char *special=rv_company_greeting(e->packs[i].ally,(who->personality+who->meetings)&1);

            if(p==who&&paired&&rv_second_here(pack)&&(!pack->priorSecond||!(who->meetings%3))){
                const char *both=rv_pair_greeting(pack->ally,pack->second.kind);
                if(both)return both;
            }
            if(p==who&&special)return special;
            if(p==who&&kind>RV_DRAGON)return NULL;
            if(p==who)return who->bond==RV_TOGETHER&&(who->meetings&1)?familiar[kind]:companion[kind];
        }else{
            int defeated=who->last_fate>=RV_FELL&&who->last_fate<=RV_STRUCK;
            unsigned cue=who->meetings>=5?4:defeated?2:0;
            unsigned key=(who->personality%4)*6+cue+((who->meetings-1u)&1);
            while(used&(1u<<key))key=(key+6)%24;
            if(p==who)return replies[key/6][key%6];
            used|=1u<<key;
        }
    }
    return NULL;
}
#undef RV_NL
#endif
