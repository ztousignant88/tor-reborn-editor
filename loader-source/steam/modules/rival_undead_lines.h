/* Only a speaking companion gets a reply. Never put its words in the
 * owner's mouth. A raised beast or dragon keeps its native cries. */
#ifndef TOR_RIVAL_UNDEAD_LINES_H
#define TOR_RIVAL_UNDEAD_LINES_H
static const char *rv_undead_reply(const RvEncounter *e,unsigned key,unsigned job){
    unsigned i=key%RV_PARTY,kind=rv_pet_kind(e,key);
    unsigned living=rv_living(kind);
    if(!living&&rv_partner_kind(kind)!=RV_SKEL&&
       !((kind==RV_SWORN&&rv_form(&e->members[i].who)==RV_GHOST)||(kind==RV_SHADE&&rv_form(&e->members[i].who)==RV_SKEL)))return NULL;
    if(living&&(living<RV_GUARD_WARRIOR||living>RV_JUGGERNAUT))return NULL;
    const RvMember *m=e->members+i;
    unsigned prior=key>=RV_PARTY?e->packs[i].priorSecond:m->who.bond;
    unsigned before=key>=RV_PARTY?rv_cast.seconds[m->seat].kind:m->who.ally;
    if(prior==RV_TOGETHER&&m->who.meetings%3)return NULL;
    if(living&&living==before&&prior==RV_SLAIN)
        return rv_rules.expressiveUndead?
            "You called me by my name." RV_NL "I'd almost forgotten it.":
            "Uhh... my..." RV_NL "My... name...";
    /* Clerics remember a prayer, archers remember the signal, guards
     * still wait for relief. No reference to an unconfirmed former life. */
    static const char *const answers[][2]={
        {"Hnn... here..." RV_NL "Still... here...",
         "Aye, I heard you." RV_NL "I was a long way off."},
        {"Unh... bow..." RV_NL "Wait... the word...",
         "I have the range." RV_NL "Who gives the word?"},
        {"Light... of..." RV_NL "Ahh... forgotten...",
         "I knew the prayer once." RV_NL "Will you say it with me?"},
        {"Uhh... guard..." RV_NL "Till... dawn...",
         "Is it the morning watch already?" RV_NL "No one came to relieve me."},
        {"Hnh... words..." RV_NL "On... my tongue...",
         "Set the book before me." RV_NL "My hands shake so."},
        {"Hah... once..." RV_NL "More...",
         "I remember this part." RV_NL "The waiting, before we charge."},
        {"Unh... cold..." RV_NL "So... cold...",
         "I can still feel the rain." RV_NL "I thought that would pass."},
        {"Hnn... bones..." RV_NL "Stand... up...",
         "My knees creak like an old gate." RV_NL "At least they bend."}
    };
    unsigned voice=job==2?1:job==4?2:job==6||job==7||job==19?3:
        job==3||job==15||job==16||job==21?4:job==8||job==9||job==10?5:
        m->who.meetings&1?0:living?6:7;
    return answers[voice][!!rv_rules.expressiveUndead];
}
#endif
