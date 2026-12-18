/* A loss belongs to this battle and this owner. Read the existing
 * Chariot/suspend flags, never the previous encounter's bond result.
 * Two deaths from one spell may both be pending. Only count the one
 * whose reaction has already opened. */
typedef struct { unsigned kind,fate; } RvParting;
static RvParting rv_other_loss(const RvPack *pack,unsigned kind){
    if(!pack->joined||!(pack->second.state&RV_JOINED)||!pack->second.kind)
        return (RvParting){0};
    unsigned first=kind==pack->ally;
    if(!first&&kind!=pack->second.kind)return (RvParting){0};
    unsigned flags=first?pack->second.state:pack->flags;
    if(!(flags&RV_REACTED)||(flags&(RV_PET_SENT|RV_PET_LEFT)))return (RvParting){0};
    return (RvParting){first?pack->second.kind:pack->ally,
                       flags&RV_PET_LOST?RV_SLAIN:RV_RECRUITED};
}

/* One window per actual loss. No extra events, dialogue rolls or save data. */
static const char *rv_followup_loss(RvVoice v,unsigned kind,RvParting prior,int fulfilled){
    if(!prior.kind)return NULL;
    int left=prior.fate==RV_RECRUITED;
    if(v.mode==RV_MAD){
        static const char *const broken[]={
            "Two... gone..." RV_NL "Still... three...",
            "No... stop..." RV_NL "No more... laughing...",
            "My face... again..." RV_NL "Which... is mine...?",
            "At... my back..." RV_NL "No one... now..."
        };
        static const char *const answers[]={
            "Two gone. That leaves..." RV_NL "Who keeps saying three?",
            "Hush! I know that laugh." RV_NL "Gods, 'tis mine.",
            "Another face to wear..." RV_NL "I want my own back!",
            "There was one at my back." RV_NL "Who stands there now?"
        };
        return v.broken?broken[v.voice]:answers[v.voice];
    }
    if(v.broken){
        if(rv_beast_kin(kind))return "No more... pain..." RV_NL "Rest... now...";
        if(kind==RV_SHADE)return "Light... through me..." RV_NL "No... shadow...";
        if(prior.kind==RV_SHADE)return "You... were real..." RV_NL "Stay...";
        return left?"One... left..." RV_NL "Why... stay...?":"Both... gone..." RV_NL "Hnn... alone...";
    }
    if(kind==RV_SHADE)return left?
        "Even my shadow deserts me." RV_NL "Go on, then. Follow the other.":
        "My shadow I can call back." RV_NL "Would I could say as much of you.";
    if(rv_beast_kin(kind)){
        if(rv_living(kind))return "Twice I have closed your eyes." RV_NL "Sleep now. I'll keep watch.";
        if(left)return "You alone stayed by me." RV_NL "Farewell, my faithful friend.";
        return "No chain bound you to my side." RV_NL "Farewell, my faithful friend.";
    }
    if(prior.kind==RV_SHADE)return v.flip?
        "The first was but a shadow." RV_NL "Gods grant this be another.":
        "No trick of the light this time." RV_NL "Dear friend... forgive me.";
    if(kind==RV_SWORN)return left?
        "Would you had broken faith, too." RV_NL "At least you'd live.":
        "I swore to stand beside you." RV_NL "How came I to stand alone?";
    if(left)return v.flip?
        "Why did you stay with me?" RV_NL "You might have lived, too.":
        "I cursed the one who left me." RV_NL "Now I wish you'd gone as well.";
    if(rv_living(kind))return "Once I begged you to wake." RV_NL "Sleep now. I'll keep watch.";
    if(rv_living(prior.kind))return "I know the price of raising you." RV_NL "I'll see you buried instead.";
    if(v.mode==RV_HUNT&&kind>=RV_GUARD_WARRIOR&&kind<=RV_JUGGERNAUT)
        return fulfilled?"The fee was to be shared." RV_NL "Who's to claim your shares now?":
                         "You bade me leave it be." RV_NL "Would that I'd heeded you.";
    if(v.mode==RV_GRUDGE)return "I came to settle one old score." RV_NL "Two friends. For one old wrong.";
    if((kind==RV_GREMLIN&&prior.kind==RV_FAERIE)||(kind==RV_FAERIE&&prior.kind==RV_GREMLIN))
        return kind==RV_GREMLIN?"I begged you two for quiet." RV_NL "Gods, I take it back.":
                                "Each of you claimed a shoulder." RV_NL "How light my cloak has grown.";
    if(kind==RV_LICH)return "Master, I have said the words." RV_NL "Why do you lie so still?";
    if(kind==RV_ANGEL)return "And who, pray, watches over you?" RV_NL "Where were they?";
    if(rv_partner_kind(kind)==RV_GOLEM&&rv_partner_kind(prior.kind)==RV_GOLEM)
        return "One good hand between the two." RV_NL "I can mend that. I can...";
    if(rv_partner_kind(kind)==RV_DRAGON&&rv_partner_kind(prior.kind)==RV_GRYPHON)
        return "I'll keep the fire low tonight." RV_NL "There's only me to warm.";
    if(rv_undead_family(kind))return "Two names I spoke into the dark." RV_NL "I shall speak them no more.";
    if(v.body==RV_GHOST)return "I called to you both." RV_NL "Did neither of you hear?";
    if(v.body==RV_ROOD)return "I prayed for wings to guard you." RV_NL "Of what use were they?";
    return v.flip?"Wait for me, you two." RV_NL "I'll be along anon.":
                  "Three of us took this road." RV_NL "Must I go back alone?";
}

/* A recruit is alive. Give the second change of allegiance a different
 * answer even if both followers have the same name. */
static const char *rv_followup_defection(RvVoice v,RvParting prior,int fulfilled,int hired){
    if(!prior.kind)return NULL;
    int both=prior.fate==RV_RECRUITED;
    if(v.mode==RV_MAD){
        static const char *const words[]={
            "Count me among them, too!",
            "Did they bid you laugh at me?",
            "Which of us goes with you?",
            "Who'll watch my back now?"
        };
        static const char *const bits[]={
            "Count... me... too...", "Hush... that laugh...",
            "Take... the other me...", "My back... bare..."
        };
        return v.broken?bits[v.voice]:words[v.voice];
    }
    if(v.broken)return both?"Both... of you...?":"Go... live...";
    if(prior.kind==RV_SHADE)return "Must I lose you and my shadow both?";
    if(both){
        if(hired)return fulfilled?"Did you wait to see me paid?":"Did you sell me to them together?";
        return v.flip?"Did you two agree upon this?":"So this was your counsel together.";
    }
    if(hired&&fulfilled)return "Go. You've earned your leave.";
    return v.flip?"Go, then. I'll bury our friend.":"Aye. One grave is enough.";
}
