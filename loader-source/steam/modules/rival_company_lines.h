/* Keep every line to one two-line CommentJob. A fresh Necromancer
 * summon has no history with this rival. Only a confirmed, named return
 * earns the account of a bargain struck over the grave. */
static const char *rv_raised_dragon(void){
    return "The necromancer raised my dragon." RV_NL "It stirs, yet draws no breath.";
}
static const char *rv_reunion(unsigned kind,unsigned oldKind,unsigned prior,unsigned voice){
    if(prior!=RV_SLAIN)return NULL;
    switch(kind){
    case RV_HIPPOGRYPH:
        return "I swore I'd never fly again." RV_NL "This one would have none of it.";
    case RV_RUKH:
        return "That cry... For half a heartbeat" RV_NL "I thought the old bird lived.";
    case RV_BASILISK:
        return "I buried my bird without a stone." RV_NL "This one shall furnish me one.";
    case RV_KRAKEN:
        return "I laid the poor thing in the sea." RV_NL "See what came up in its stead.";
    case RV_DAGON:
        return "The nets came up in tatters." RV_NL "I knew my search was ended.";
    case RV_SPRIGGAN:
        return "I took his brother's belt to him." RV_NL "He asked who'd cut it.";
    default:break;
    }
    if(!oldKind||rv_living(kind)!=oldKind)return NULL;
    if(kind==RV_Z_OCTOPUS)
        return "The man said to cast the net." RV_NL "I knew that tug at once.";
    if(kind==RV_Z_CYCLOPS)
        return "They'd taken your eye for a charm." RV_NL "I made them give it back.";
    if(rv_partner_kind(kind)==RV_GRYPHON)
        return voice?"The necromancer bade me whistle." RV_NL "I heard the earth begin to stir.":
                     "I paid him all I had. Come, lad." RV_NL "Do you remember my hand?";
    if(rv_partner_kind(kind)==RV_DRAGON)
        return rv_raised_dragon();
    return voice?"The necromancer kept his word." RV_NL "Why won't you speak to me?":
                 "I sold the farm to have you back." RV_NL "Say you know me, if you can.";
}
static const char *rv_company_greeting(unsigned kind,unsigned voice){
    if(rv_templar(kind))return voice?
        "Your masters shall have their due." RV_NL "First, see me through this fight.":
        "So they sent you, Templar." RV_NL "I was beginning to doubt them.";
    if(rv_beast_kin(kind))return rv_living(kind)?
        "Death took the warmth from you." RV_NL "It could not take your heart.":
        "Nay, I carry neither whip nor chain." RV_NL "We hunt together of our own accord.";
    if(kind==RV_SHADE)return voice?
        "See where the light falls." RV_NL "My shadow falls the other way.":
        "Twice have you measured my reach." RV_NL "Have you arms enough for both?";
    if(kind==RV_SWORN)return voice?
        "See how we stand? One of us" RV_NL "learned every step from the other.":
        "You know my measure by now." RV_NL "There's another here who does.";
    if(kind>=RV_Z_GRYPHON&&kind<=RV_Z_DARK_DRAGON)
        return voice?"Still you come when I call." RV_NL "I wish I'd let you sleep.":
                     "I keep a little meat for you." RV_NL "Old habits, eh?";
    if(rv_living(kind))
        return voice?"You can put down the spade now." RV_NL "You've dug your way out.":
                     "The dead make poor company." RV_NL "Yet they keep their word.";
    switch(kind){
    case RV_CLAY:return "No rain today, if you please." RV_NL "I only just mended that shoulder.";
    case RV_STONE_GOLEM:return "The mason wanted paying by weight." RV_NL "I bade him lift it first.";
    case RV_IRON:return "A month's work at the forge." RV_NL "Let's see how the joints hold.";
    case RV_BALDUR:return "You could ransom a lord with what" RV_NL "it cost to make that fist.";
    case RV_GOURD_SONG:return "Sing the one about the priest." RV_NL "Leave out the last verse.";
    case RV_GOURD_AXE:return "Mind how you swing that thing!" RV_NL "I've only the one head myself.";
    case RV_BONE_ARCHER:return "The bow went into the grave, too." RV_NL "The family insisted upon it.";
    case RV_BONE_KNIGHT:return "Still on guard, old friend?" RV_NL "The gate fell twenty years ago.";
    case RV_BONE_TERROR:return "They knew that tread in life." RV_NL "Hark how they know it still.";
    case RV_SPIRIT_WARLOCK:return "You taught me all I know." RV_NL "And still you find fault.";
    case RV_OCTOPUS:case RV_KRAKEN:case RV_DAGON:
        return voice?"Loose my ankle, if you please." RV_NL "There's bigger prey ahead.":
                     "A silver piece for every helm." RV_NL "No, one at a time!";
    case RV_CYCLOPS:case RV_SPRIGGAN:
        return "He asked which one had wronged me." RV_NL "I told him I had lost count.";
    case RV_COCKATRICE:case RV_BASILISK:case RV_RUKH:
        return "A word of counsel, friends." RV_NL "Keep your eyes upon me.";
    case RV_HYDRA:return "A head for each of you." RV_NL "There. No cause for quarrelling.";
    case RV_GUARD_KNIGHT:case RV_HOPLITE:
        return "I know where the gap is, thank you." RV_NL "Stand there and keep it shut.";
    case RV_GUARD_CLERIC:return "You've sewn me up twice already." RV_NL "Keep a little thread in hand.";
    case RV_GUARD_NINJA:case RV_GUARD_ROGUE:
        return "Half upon delivery, we agreed." RV_NL "I've brought the other half.";
    case RV_MATRIARCH:return "You read the ashes true, my lady." RV_NL "Here they are, every one.";
    case RV_VARTAN:return "One pass above their heads." RV_NL "Tell me how many lie in wait.";
    case RV_GUARD_ARCHER:return "Wait till I give the word." RV_NL "You nearly had my ear last time.";
    case RV_GUARD_DRAGOON:return "We hunted wyrms together once." RV_NL "This promises to be easier.";
    case RV_GUARD_SWORDMASTER:return "Show me that stroke once more." RV_NL "I shall watch the feet this time.";
    case RV_JUGGERNAUT:case RV_GUARD_TERROR_KNIGHT:
        return "They paid us both to hold the road." RV_NL "Who paid you to cross it?";
    default:
        return kind>=RV_GUARD_WARRIOR?"We shared a crust at dawn." RV_NL "We'll share the spoils by dusk.":NULL;
    }
}
/* The broad family also contains grounded and aquatic beasts. Only
 * a bird gets a reference to talons, and only a true Golem gets a rune. */
static const char *rv_pair_greeting(unsigned first,unsigned second){
    if(rv_templar(first)&&rv_templar(second))
        return "The Dark Knights kept their word." RV_NL "Now I must keep mine.";
    if(rv_beast_kin(first)||rv_beast_kin(second))return rv_company_greeting(rv_beast_kin(first)?first:second,0);
    if(first==RV_SHADE||second==RV_SHADE)return rv_company_greeting(RV_SHADE,second==RV_SHADE);
    if(first==RV_SWORN||second==RV_SWORN)
        return rv_company_greeting(RV_SWORN,second==RV_SWORN);
    unsigned a=rv_partner_kind(first),b=rv_partner_kind(second);
    if((a==RV_GRYPHON&&b==RV_DRAGON)||(a==RV_DRAGON&&b==RV_GRYPHON)){
        if(rv_living(first)||rv_living(second))
            return "Easy now. You know that scent." RV_NL "A little changed, that's all.";
        unsigned beast=a==RV_GRYPHON?first:second;
        if(beast==RV_OCTOPUS||beast==RV_KRAKEN||beast==RV_DAGON)
            return "Let go of that tail this instant!" RV_NL "Did you learn nothing last time?";
        if(beast==RV_CYCLOPS||beast==RV_SPRIGGAN)
            return "I told you I'd find you a match." RV_NL "You may wrestle when we're done.";
        return "The scales took a month to mend." RV_NL "Keep your talons to yourself!";
    }
    if(a==RV_GOLEM&&b==RV_GOLEM)
        return "One to hold the gate, I was told." RV_NL "Then I saw the size of it.";
    if((a==RV_GOLEM&&b==RV_PUMPKIN)||(a==RV_PUMPKIN&&b==RV_GOLEM))
        return "One cost me a year of my life." RV_NL "The other grew by the privy.";
    if((a==RV_SKEL&&b==RV_GHOST)||(a==RV_GHOST&&b==RV_SKEL))
        return "They shared a grave these ten years." RV_NL "I had not the heart to part them.";
    if(a==RV_LICH)return "Master, you promised me a legion." RV_NL "Is this the sum of it?";
    if(rv_undead_family(first)&&rv_undead_family(second))
        return "Will one of you answer me?" RV_NL "A nod will do.";
    if((a==RV_FAERIE&&b==RV_GREMLIN)||(a==RV_GREMLIN&&b==RV_FAERIE))
        return "Peace, you two! If you must fight," RV_NL "there stands our enemy.";
    if(first>=RV_GUARD_WARRIOR&&first<=RV_JUGGERNAUT&&second>=RV_GUARD_WARRIOR&&second<=RV_JUGGERNAUT)
        return "One to either side of me." RV_NL "As we swore upon the road.";
    return NULL;
}
static const char *rv_company_lament(unsigned kind,unsigned voice){
    if(rv_templar(kind))return voice?
        "What shall I tell your captain?" RV_NL "I swore to bring you back.":
        "You owed me naught, Templar." RV_NL "The debt was mine.";
    if(rv_beast_kin(kind)){
        if(rv_living(kind))return voice?
            "Twice now have I lost you." RV_NL "I'll let you rest this time.":
            "Forgive me, old friend." RV_NL "I'll not call you back again.";
        switch(kind){
        case RV_KIN_GRYPHON:
            return "Farewell, old friend." RV_NL "I'll miss your shadow over me.";
        case RV_KIN_CYCLOPS:
            return "How oft you slowed your stride" RV_NL "for me. Farewell, old friend.";
        case RV_KIN_BASILISK:
            return "I never feared your gaze." RV_NL "Farewell, old friend.";
        case RV_KIN_OCTOPUS:
            return "I'll bear you back to the sea." RV_NL "Farewell, old friend.";
        default: /* Dragons */
            return "To think I feared those jaws." RV_NL "Farewell, my gentle friend.";
        }
    }
    if(kind==RV_SHADE)return voice?
        "Gods! Is that how I shall fall?" RV_NL "So be it. My turn yet remains.":
        "A fine stroke, that." RV_NL "Now try it on the flesh.";
    if(kind==RV_SWORN)return voice?
        "That was my place in the line." RV_NL "Why did you take it?":
        "Get up. We swore we'd go together." RV_NL "I cannot go alone.";
    if(rv_living(kind))
        return voice?"A second grave. Gods forgive me." RV_NL "One should have sufficed.":
                     "Rest, then. I give you my word." RV_NL "I'll not call again.";
    if(kind>=RV_GUARD_WARRIOR)
        return voice?"You were to go home tomorrow." RV_NL "What shall I tell them?":
                     "Hold on! The bleeding..." RV_NL "Here, take my cloak.";
    if(kind==RV_CYCLOPS||kind==RV_SPRIGGAN)
        return "You bore me when I could not walk." RV_NL "How shall I bear you?";
    if(kind==RV_OCTOPUS||kind==RV_KRAKEN||kind==RV_DAGON)
        return "Your hold is slackening..." RV_NL "Here. Take my other hand.";
    if(kind==RV_COCKATRICE||kind==RV_RUKH||kind==RV_BASILISK)
        return "That cry! I used to curse it" RV_NL "each morning ere the dawn.";
    return NULL;
}
