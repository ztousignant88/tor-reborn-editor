/* Each line is a choice within a single witnessed circumstance.
 * Tokens: n subject, o origin, r recognition, l loss site, b lost companion,
 * c new companion, k victor, s defeat site, m mark, v contract site. */
static const char *const rh_voices[][2]={
    {
        "Even in retreat, {n} speaks as one accustomed to command.",
        "To hear {n} give orders, one would think the whole host answered to a single voice."
    },
    {
        "Few of our company have heard {n} speak in earnest.",
        "The sharper the fighting, the sharper the jests from {n}."
    },
    {
        "The word of {n} is a bond as sure as any sealed in wax.",
        "With {n}, a promise made across a field of battle has the force of an oath."
    },
    {
        "There is little of the recruit in the manner of {n}.",
        "Our veterans know one of their own, even across a line of spears."
    },
    {
        "For {n}, a battle is best settled between two blades.",
        "Give {n} a worthy opponent and the rest of the field might as well be empty."
    },
    {
        "There is one name {n} would have the bards remember.",
        "It seems a poor victory to {n} if no one lives to tell of it."
    },
    {
        "The prospect of bloodshed sits all too easily with {n}.",
        "Where a gentler soul might speak of quarter, {n} speaks of the kill."
    },
    {
        "To judge by the words of {n}, the soldier at one's side is worth a dozen victories.",
        "What concerns {n} most is who will stand beside the last soldier in the line."
    },
    {
        "For {n}, a war is a contract with a particularly uncertain term.",
        "The price of a soldier's life is a sum {n} seems to have reckoned to the last goth."
    },
    {
        "There is little love of soldiering in the voice of {n}.",
        "One suspects that, given a choice, {n} would sooner be at home."
    },
    {
        "In the reckoning of {n}, there is scarce a difference between a patrol and a hunt.",
        "The language of the snare and the spoor comes readily to {n}."
    },
    {
        "Every meeting with {n} seems to raise the stakes.",
        "The throw of the dice and the turn of a battle are much the same to {n}."
    },
    {
        "There is a fervor to the words of {n} more often heard at the altar.",
        "For {n}, taking up arms appears to be an act of devotion."
    },
    {
        "The words of {n} carry the weight of an old remorse.",
        "One wonders what debt {n} hopes to discharge on the battlefield."
    },
    {
        "In the eyes of {n}, the gods have already cast their lots.",
        "There is a curious peace in the voice of one so certain of the end."
    },
    {
        "To {n}, each encounter with the Order is a lesson in the art of war.",
        "A scholar might envy the care with which {n} weighs an old defeat."
    },
    {
        "To hear {n} tell it, a dozen of our best could scarce withstand a single blow.",
        "Were boasts a measure of valor, {n} would have few equals in Valeria."
    },
    {
        "There is a courtly air to {n}, even in the mud and press of battle.",
        "One might take {n} for a visitor at court, were it not for the company."
    },
    {
        "Of all the things one expects upon a battlefield, verse is scarcely the first.",
        "There is an odd music to the challenges of {n}."
    },
    {
        "One might mistake the greeting of {n} for that of an old comrade.",
        "Familiarity has lent a curious warmth to the enmity of {n}."
    },
    {
        "To hear {n} speak, the right to lead belongs to the one left standing.",
        "The pride of {n} is a match for the hardest scales."
    },
    {
        "The scent of an old quarry is enough for {n}.",
        "Our scouts would do well to mind the wind when {n} is abroad."
    },
    {
        "There is a patience to {n} that puts one in mind of sunning scales and still water.",
        "The counsel of the old broods weighs heavily with {n}."
    },
    {
        "A wound is a mark of standing among the brood, if {n} is to be believed.",
        "To {n}, a scar is worth more than a medal."
    },
    {
        "The words of {n} have the disquieting ring of prophecy.",
        "It is never quite clear whether {n} offers a warning or a curse."
    },
    {
        "A threat from {n} comes as quietly as the drawing in of coils.",
        "The measured courtesy of {n} belies the speed of the strike."
    },
    {
        "For {n}, a slight to one of the brood is a slight to all.",
        "One hears the authority of a matriarch in the voice of {n}."
    },
    {
        "There is venom enough in the tongue of {n} without the aid of a fang.",
        "The sweeter the greeting from {n}, the less inclined our soldiers are to trust it."
    },
    {
        "Our heaviest armor seems to interest {n} chiefly for the pleasure of breaking it.",
        "The sound of splintering wood is music enough for {n}."
    },
    {
        "To {n}, the battlefield is a fighting pit without walls.",
        "A crowd and a fight are all that {n} asks of the world."
    },
    {
        "The challenge of {n} is as much for the ears of the war band as for ours.",
        "There is the weight of a war chief behind the few words of {n}."
    },
    {
        "The value of a fallen soldier's arms is seldom lost on {n}.",
        "It is difficult to say whether {n} covets victory or the spoils that follow."
    },
    {
        "For {n}, the hunt begins far above the reach of a spear.",
        "Our sentries have good cause to search the sky for {n}."
    },
    {
        "There is a restlessness to {n} that no single stretch of sky could satisfy.",
        "No frontier drawn upon a map seems to mean much to {n}."
    },
    {
        "The words of {n} seem to belong to an age before the present quarrel.",
        "To hear {n} speak of men, one would think our wars no longer than a summer."
    },
    {
        "Of all the things {n} holds dear, the open sky comes first.",
        "It is the thought of a cage, more than a blade, that stirs the anger of {n}."
    },
    {
        "To {n}, the war appears to be a game whose rules are known to one alone.",
        "There is cause for caution whenever {n} begins to laugh."
    },
    {
        "One soon learns that even a small thorn can draw blood.",
        "The small stature of {n} has deceived more than one of our company."
    },
    {
        "The voice of {n} has the faraway quality of one still half asleep.",
        "One wonders which side of the dream {n} believes us to be on."
    },
    {
        "There is something decidedly cruel in the merriment of {n}.",
        "The misfortunes of our company appear to afford {n} endless delight."
    },
    {
        "One is well advised to count one's belongings after a meeting with {n}.",
        "It is the purse at a soldier's belt that catches the eye of {n}."
    },
    {
        "The best part of a plan, to hear {n} tell it, is finding where it will break.",
        "An ill-tied strap or a loose buckle is an invitation to {n}."
    },
    {
        "The first concern of {n} appears to be finding a way back out of the fray.",
        "There is a quality of alarm to even the boldest threats of {n}."
    },
    {
        "To {n}, the value of a trinket has little to do with what it might fetch.",
        "It would take a patient clerk to catalogue the things that catch the fancy of {n}."
    },
    {
        "There is something of the harvest fair about the antics of {n}.",
        "The laughter of {n} would be more welcome at a feast than on a field of battle."
    },
    {
        "The voice of {n} has a hollow sound that carries far in the stillness.",
        "When {n} speaks, the words seem to rise from the depths of an empty vessel."
    },
    {
        "Even the threats of {n} have a tune to them.",
        "The songs of {n} are catchy enough. Their subject leaves much to be desired."
    },
    {
        "The humor of {n} is as dark as the hour when lanterns are lit.",
        "In the company of {n}, the flicker of a lantern takes on a sinister aspect."
    },
};
static const char *const rh_origins[][12]={
    {
        "The first mention of {n} in the Order's rolls occurs in the account of the fighting at {o}.",
        "Our paths first crossed at {o}, where {n} bore arms against the Order.",
        "The name of {n} first appears among the enemy at {o}.",
        "It was at {o} that the Order first made an enemy of {n}.",
        "The Order first met {n} in battle at {o}.",
        "At {o}, {n} was one of many who took the field against us.",
        "Our first account of {n} dates from the battle at {o}.",
        "The quarrel between {n} and the Order dates back to {o}.",
        "Among those who opposed the Order at {o} was {n}.",
        "Before the fighting at {o}, the name of {n} was unknown to our company.",
        "The earliest record we have of {n} is from {o}.",
        "The history of this enmity begins at {o}, where {n} first faced our company."
    },
    {
        "{n} was counted among the fallen at {o}.",
        "At {o} a soldier named {n} fell in battle against us.",
        "When the fighting at {o} ended, few would have given {n} another thought.",
        "The first of our encounters with {n} ended in defeat for the soldier at {o}.",
        "At {o}, {n} was counted among the defeated.",
        "The defeat of {n} at {o} seemed at the time a matter of little consequence.",
        "Our records of {o} list {n} among the fallen.",
        "When {n} fell at {o}, we had little cause to remember the name.",
        "At {o}, {n} went down before the Order's advance.",
        "When {n} fell at {o}, we thought the matter settled.",
        "Among the fallen at {o} was a foe by the name of {n}.",
        "The account of {o} lists a fallen soldier named {n}."
    },
    {
        "Yet at {r} we found {n} in arms against us once more.",
        "Yet there was {n} at {r}, once more bearing arms against us.",
        "It was a surprise, then, to find the same foe at {r}.",
        "When {n} took the field at {r}, we knew the name.",
        "Later dispatches place {n} in the enemy ranks at {r}.",
        "Our company had occasion to remember the name at {r}.",
        "At {r}, we found our old adversary in the ranks of the enemy.",
        "That was before the encounter at {r}.",
        "The matter might have ended there, had {n} not appeared at {r}.",
        "In a later battle at {r}, we recognized {n} once more.",
        "By the time we reached {r}, {n} was ready to face us again.",
        "The name appears once more in the dispatches from {r}."
    },
    {
        "The next time we fought there, {n} was among the enemy once more.",
        "It was on that very ground that we met again.",
        "When next we crossed blades, it was on the same field.",
        "The same ground bore witness to our second meeting.",
        "Yet in a later engagement there, {n} stood before us again.",
        "The Order would return there and find an old enemy waiting.",
        "A second battle on that field brought us face to face once more.",
        "Later dispatches from the same place bear the name again."
    },
    {
        "The Order has since faced {n} on several occasions.",
        "The name has grown familiar to those who keep our rolls.",
        "Few now need to be told who {n} is.",
        "It has become the custom of our company to ask after {n} before a battle.",
        "The fighting has brought us together time and again.",
        "By now, even the newer levies know the name.",
        "Since then our paths have crossed often enough to weary a chronicler.",
        "The name recurs throughout the Order's dispatches."
    },
    {
        "The surviving accounts give little detail of those early encounters.",
        "The particulars of the later engagements have yet to be set down.",
        "The record of the intervening battles is incomplete.",
        "Only a brief account of these meetings survives.",
        "The earliest dispatches tell us little more.",
        "Much of the record of these encounters has been lost.",
        "Our rolls preserve the name and little else.",
        "The dates of the subsequent meetings are uncertain."
    },
};
static const char *const rh_classes[][2]={
    [1]={
        "A soldier schooled in the close fighting of the front rank.",
        "The plain arms of a warrior are an uncertain measure of skill."
    },
    [2]={
        "An archer whose trade is to find the gaps in a battle line.",
        "Distance affords little comfort against a practiced bow."
    },
    [3]={
        "A practitioner of the elemental arts.",
        "A student of magic in the service of the enemy."
    },
    [4]={
        "A servant of the cloth who tends the enemy wounded.",
        "A cleric whose prayers are offered for the other side."
    },
    [5]={
        "Equally at home with steel and the elements.",
        "A foe versed in both the soldier's and the mage's arts."
    },
    [6]={
        "A knight trained to hold ground against superior numbers.",
        "One of those knights whose business it is to bar the way."
    },
    [7]={
        "A knight who has made a weapon of fear itself.",
        "The black arts practiced by the terror knights are well known to this foe."
    },
    [8]={
        "A fighter who puts great store in the fury of the charge.",
        "One of the berserkers who make a virtue of casting caution aside."
    },
    [9]={
        "A student of the blade and the dances of war.",
        "One of the few who can make a drawn sword seem an afterthought."
    },
    [10]={
        "A hunter trained to bring down beasts many times a soldier's size.",
        "A dragoon versed in the ways of beasts and dragons."
    },
    [11]={
        "A practitioner of the hidden arts of the eastern isles.",
        "Schooled in the swift and silent arts of the ninja."
    },
    [12]={
        "A rogue with a soldier's knowledge of the field.",
        "An irregular whose trade demands a certain lightness of foot."
    },
    [13]={
        "One of the few soldiers trained in the use of fusils.",
        "A practitioner of the new art of gunnery."
    },
    [14]={
        "A handler of beasts in the enemy host.",
        "One of the tamers to whom even the great beasts will sometimes answer."
    },
    [15]={
        "A student of the arts by which stone and iron are given motion.",
        "A mage whose learning extends to the making of golems."
    },
    [16]={
        "A practitioner of the forbidden arts of necromancy.",
        "One versed in the calling of the dead."
    },
    [17]={
        "A lich who has passed beyond the ordinary span of life.",
        "A sorcerer for whom the grave holds little terror."
    },
    [18]={
        "A winged knight of the divine host.",
        "One of the seldom seen divine knights."
    },
    [19]={
        "A heavily armed soldier of the hoplite ranks.",
        "A hoplite schooled in the defense of a narrow front."
    },
    [20]={
        "A fighter trained to break an enemy line by sheer weight of arms.",
        "A juggernaut whose place is in the thick of the fighting."
    },
    [21]={
        "A keeper of the old magical traditions of the reptilian peoples.",
        "A spellcaster of considerable standing among the scaled folk."
    },
    [22]={
        "A familiar versed in the curious arts of the fae.",
        "A practitioner of the magic peculiar to familiars."
    },
    [58]={
        "A warrior of the winged folk, trained for battle in the air.",
        "A vartan skilled in the arts of aerial warfare."
    },
    [62]={
        "A singer whose voice has a place even on a field of battle.",
        "A student of the old songs of war."
    },
};
static const char *const rh_race[][4]={
    {
        "A lizardman of the fighting broods.",
        "One of the scaled folk known to men as lizardmen.",
        "A warrior of the lizardmen.",
        "A soldier of the lizardfolk."
    },
    {
        "A lamia of the scaled folk.",
        "One of the lamias encountered by our company.",
        "A lamia bearing arms against the Order.",
        "A soldier of the lamia kindred."
    },
    {
        "An orc of the enemy host.",
        "One of the orcs to have fought against our company.",
        "A soldier of the orcish ranks.",
        "An orc who took the field against us."
    },
    {
        "A hawkman of the winged folk.",
        "One of the winged soldiers known as hawkmen.",
        "A soldier of the hawkmen.",
        "A hawkman who took arms against our company."
    },
    {
        "A faerie, small even beside a lightly armed soldier.",
        "One of the faeries drawn into the fighting in Valeria.",
        "A faerie in the ranks of the enemy.",
        "One of the winged fae."
    },
    {
        "A gremlin of the winged folk.",
        "One of the gremlins to take part in the fighting.",
        "A gremlin in the service of the enemy.",
        "A gremlin who took the field against the Order."
    },
    {
        "A pumpkinhead, one of the more curious forms of golem.",
        "A golem bearing the likeness of a carved gourd.",
        "One of the creatures known as pumpkinheads.",
        "A pumpkinhead encountered in the enemy ranks."
    },
    {
        "A skeleton, still bearing arms.",
        "An animated skeleton in the enemy host."
    },
    {
        "A ghost who has yet to quit the field.",
        "A spirit still bound to the quarrels of the living."
    },
};
static const char *const rh_returns[][4]={
    {
        "What rose to face us bore a familiar name. Death had made an unwilling recruit of an old enemy.",
        "The dead have been put to many uses in this war. Among them we recognized {n}.",
        "Death put an end to neither the name nor the quarrel.",
        "We had seen this foe fall once. The dead, it seems, remember their enemies."
    },
    {
        "The body lay motionless. No rite of exorcism was recorded.",
        "The fallen foe was Stilled, the spirit yet bound to the field.",
        "Our blades brought the dead to rest for a time.",
        "The body ceased to move, though the spirit had yet to be put to rest."
    },
    {
        "The dark arts had left {n} with a gourd for a head and much to say on the subject.",
        "We had little cause to recognize the pumpkinhead until it spoke.",
        "Of the many ill effects of dark magic, few can be stranger than the change wrought in {n}.",
        "A familiar voice issued from the mouth of a carved pumpkin. It belonged to {n}."
    },
    {
        "The next account names {n} as a lich. The grave had proved a poor gaoler.",
        "Where once stood a mortal soldier, we found a lich bearing the same name.",
        "Our old foe had crossed the threshold of death and returned a lich.",
        "When we knew {n} again, it was beneath the robes of a lich."
    },
    {
        "The wings of a divine knight were an unexpected sight upon so familiar a foe.",
        "The soldier we remembered had taken on the aspect of a divine knight.",
        "To our astonishment, {n} stood among the divine knights.",
        "Our old adversary returned to the field on the wings of a divine knight."
    },
    {
        "Ever since the gale that brought {n} down, neither foot has touched the earth.",
        "The wind that struck {n} down has yet to set its burden on the ground.",
        "When next we met, the wind still held {n} a hand's breadth above the earth.",
        "We knew the tread of {n} well enough. There is no sound of it now."
    },
    {
        "The waters that overwhelmed {n} have yet to recede entirely.",
        "Even on dry ground, water drips from the garments of {n}.",
        "No amount of sun seems able to dry the clothes of our old adversary.",
        "The water that once laid {n} low now answers to a call."
    },
    {
        "Each breath is said to burn since the day our fire found its mark.",
        "The flames died away. The burning in the lungs of {n} did not.",
        "The fire that seared the lungs of {n} has become a weapon in turn.",
        "Our old enemy draws breath with difficulty since the burning."
    },
    {
        "The earth that nearly buried {n} seems to have lent its hardness in recompense.",
        "A blow that would fell a lesser soldier now finds {n} as steadfast as stone.",
        "The stone that struck {n} down left something of its strength behind.",
        "Since the earth closed over {n}, a blade has had a harder time drawing blood."
    },
    {
        "Sparks still play about the hands of {n} after the lightning strike.",
        "The thunder passed. The charge remains in the hands of {n}.",
        "A touch from our old foe now carries something of the storm.",
        "The lightning that felled {n} seems to have found a willing conductor."
    },
    {
        "A skin of ice now takes the first blow meant for {n}.",
        "The frost that felled {n} now forms a curious suit of armor.",
        "The shell shatters at a blow, only to form anew about {n}.",
        "A brittle rind of ice has proved a better defense than one might suppose."
    },
    {
        "The light that once felled {n} has turned to the service of the wounded.",
        "Since the light struck, the healing arts have become a particular study of {n}.",
        "The same light that laid our foe low now sustains the enemy ranks.",
        "Those who fight beside {n} now have good cause to bless the light."
    },
    {
        "The credit for surviving the fall goes, by all accounts, to a merchant and a pair of shoes.",
        "The fall should have proved fatal. Our adversary credits a remarkably shrewd purchase of footwear.",
        "Of the many things a soldier might owe a life to, a pair of shoes was the least expected.",
        "A merchant's promise about a pair of shoes appears to have been worth every goth."
    },
    {
        "The stroke that laid {n} low would find a better guard today.",
        "An old wound has made {n} a diligent student of the weapon that dealt it.",
        "The weapon that once served us so well has lost much of its advantage.",
        "Our adversary has given particular study to the blow that proved so costly."
    },
    {
        "Since losing a companion, {n} has taken greater care of those still at hand.",
        "The loss of a beast has made {n} a watchful guardian of its successor.",
        "Our old foe keeps closer watch over the beasts now.",
        "The death of a companion has taught {n} to look first to the safety of the others."
    },
};
static const char *const rh_ends[][8]={
    {
        "When our company secured the field, {n} was still on foot.",
        "The fighting ended with {n} still standing.",
        "Our last account places {n} among the enemy at the close of battle.",
        "At the end of the fighting, {n} remained under arms.",
        "The company prevailed, though {n} had yet to fall.",
        "The field was ours. The fate of {n} thereafter is unknown.",
        "Our last sight of {n} was in the ranks of the defeated host.",
        "The victory was ours, though {n} was not among those brought down."
    },
    {
        "{n} made good a retreat on foot.",
        "The Order saw {n} quit the field on foot.",
        "Our foe slipped away at the edge of the field.",
        "{n} escaped on foot.",
        "Our last sight of {n} was of a soldier making for safety on foot.",
        "{n} left the fighting behind and escaped on foot.",
        "By the close of the battle, {n} had withdrawn on foot.",
        "{n} fought clear and left the field on foot."
    },
    {
        "{n} escaped by means of a Shift Stone.",
        "A Shift Stone took {n} beyond our reach.",
        "With the aid of a Shift Stone, {n} quit the field.",
        "A flash of light marked the departure of {n} by Shift Stone.",
        "Before the day was decided, {n} had recourse to a Shift Stone.",
        "{n} used a Shift Stone to break off the engagement.",
        "A Shift Stone furnished our old foe with a means of escape.",
        "The last we saw of {n} was the light of a Shift Stone."
    },
    {
        "{n} fell in the fighting. The record ends there.",
        "We last saw {n} fall upon the field.",
        "Our last account numbers {n} among the fallen.",
        "{n} was brought down before the battle ended.",
        "We have no further word of {n} since that fall.",
        "{n} fell in battle against the Order.",
        "The final dispatch records the fall of {n}.",
        "At the last encounter, {n} fell before our company."
    },
    {
        "{n} was Stilled. No exorcism followed.",
        "The Order left {n} Stilled upon the field.",
        "Our last report records the Stilling of {n}.",
        "{n} lay Stilled when the fighting ceased.",
        "The battle ended with {n} Stilled.",
        "{n} was last seen motionless, Stilled by the fighting.",
        "No rite of exorcism followed the Stilling of {n}.",
        "The field was won with {n} Stilled."
    },
    {
        "The Order saw {n} exorcised. Thus ended our quarrel.",
        "With the exorcism of {n}, the dead were finally granted rest.",
        "{n} was exorcised before the fighting ended.",
        "The last entry beside the name of {n} records an exorcism.",
        "The spirit of {n} was laid to rest by exorcism.",
        "The rite of exorcism put an end to the wanderings of {n}.",
        "{n} was exorcised. This account is closed.",
        "The record ends with the exorcism of {n}."
    },
    {
        "Poison overcame {n} in the course of the fighting.",
        "{n} fell to poison before the end of the battle.",
        "The last wound suffered by {n} was the work of poison.",
        "The dispatch lists {n} among those brought down by poison.",
        "Our last sight of {n} was of a soldier overcome by poison.",
        "{n} succumbed to poison on the field.",
        "Poison brought our adversary down.",
        "The fighting was still under way when the poison took its toll on {n}."
    },
    {0}, /* RH_SIGHT has its own account. No outcome was witnessed. */
    {
        "We saw {n} take wing in the guise of a black bird.",
        "Where {n} had stood, a black bird rose and flew beyond our reach.",
        "A single black feather was all we found where {n} had stood.",
        "By the art of Black Plume, {n} took wing and escaped the field.",
        "Those who gave chase to {n} could but watch as a black bird took flight.",
        "Our company saw {n} take the form of a bird and fly from the field.",
        "The men who pursued {n} returned with naught but a black feather.",
        "In the guise of a black bird, {n} eluded us."
    },
    {
        "A cloud of smoke rose about {n}. When it cleared, our quarry was gone.",
        "We lost sight of {n} in a sudden burst of smoke.",
        "Under cover of smoke, {n} slipped away from the fighting.",
        "A puff of smoke marked the spot where we last saw {n}.",
        "By the time the smoke had thinned, {n} was well away.",
        "Those nearest {n} tell of a sharp report and a pall of smoke. None saw which way our foe fled.",
        "The smoke cleared to reveal an empty patch of ground. Of {n} there was no sign.",
        "With a flash and a cloud of smoke, {n} vanished from the field."
    },
};
static const char *const rh_companions[][10]={
    {
        "At {l}, {k} of the Order slew {b}.",
        "It was {k} who dealt {b} the killing blow at {l}.",
        "It was {k} of our company who slew {b} at {l}.",
        "The Order's rolls credit {k} with the slaying of {b} at {l}.",
        "At {l}, {b} was killed in battle by {k}.",
        "The blow that killed {b} at {l} was struck by {k}.",
        "In the fighting at {l}, {k} slew {b}.",
        "Our own {k} brought down {b} at {l}.",
        "{k} struck down {b} at {l}. The wound proved mortal.",
        "{b} was slain at {l} by {k} of our company."
    },
    {
        "At {l}, {b} was slain in battle against the Order.",
        "The fighting at {l} cost {n} a companion. There {b} fell.",
        "{b} died in the fighting at {l}.",
        "We last saw {b} fall in battle at {l}.",
        "The rolls of the slain at {l} bear the name of {b}.",
        "At {l}, {b} fell in the fighting against us.",
        "{n} lost {b} in battle at {l}.",
        "The death of {b} is recorded in the account of {l}.",
        "{b} was among those who died at {l}.",
        "The company faced {b} at {l}. The companion did not survive."
    },
    {
        "At {l}, {b} left the service of {n} to join our cause.",
        "Our company won {b} over at {l}.",
        "{b} came over to the Order in the fighting at {l}.",
        "At {l}, {b} forsook {n} for the Order.",
        "The Order gained a recruit at {l} when {b} changed sides.",
        "{b} joined our ranks at {l}, leaving {n} behind.",
        "At {l} we persuaded {b} to take our part.",
        "{b} entered the battle at {l} beside {n} and ended it on our side.",
        "The defection of {b} at {l} brought the Order a new ally.",
        "The bonds of service proved less enduring. At {l}, {b} joined the Order."
    },
    {
        "The two were bound as Sworn Kin.",
        "{b} was sworn to stand beside {n}.",
        "By a common oath the two had become Sworn Kin.",
        "The bond between {n} and {b} was one of sworn kinship.",
        "{n} and {b} were kin by oath.",
        "An oath of kinship bound the two.",
        "They had taken the field as Sworn Kin.",
        "They had stood together under an oath of kinship."
    },
    {
        "To {n}, the beast was kin.",
        "{n} counted {b} as one of the family.",
        "To {n}, {b} was kin.",
        "They were known to us as Beast Kin.",
        "The beast had been kin to {n}.",
        "The two had fought side by side as Beast Kin.",
        "{n} had taken the beast for kin.",
        "The beast held the place of kin in the eyes of {n}."
    },
    {
        "We have since seen {c} at the side of {n}.",
        "A later dispatch places {c} at the side of {n}.",
        "The company later encountered {c} in the service of {n}.",
        "In a subsequent engagement, {c} took the field beside {n}.",
        "In a later battle, {c} was close at hand when {n} appeared.",
        "The latest dispatch names {c} among those who fought beside {n}.",
        "Our latest report names {c} as a companion of {n}.",
        "Latterly, {c} has been seen in the company of {n}."
    },
    {
        "A second figure bearing the very likeness of {n} took the field.",
        "For a time our company faced two foes of one countenance.",
        "At the side of {n} fought a living shadow.",
        "Those who saw the pair could scarce tell one from the other.",
        "A likeness of {n} moved among the enemy ranks.",
        "The shadow that fought beside {n} wore the same face."
    },
};
static const char *const rh_actions[][10]={
    {
        "At {s}, {k} struck down {n}.",
        "It was {k} who brought {n} down at {s}.",
        "{n} fell to {k} at {s}.",
        "The encounter at {s} ended for {n} at the hands of {k}.",
        "{k} of the Order laid {n} low at {s}.",
        "{n} was bested by {k} in the fighting at {s}.",
        "At {s}, {k} prevailed over {n}.",
        "The Order's account of {s} credits {k} with the defeat of {n}.",
        "{k} brought our old adversary down in the battle at {s}.",
        "A blow from {k} felled {n} at {s}."
    },
    {
        "At {v}, {n} brought down {m}, the very soldier marked for death.",
        "The quarry of {n} at {v} was {m}. Our comrade fell in the fighting.",
        "{m} fell to {n} at {v}. The blow fulfilled a contract.",
        "The name on the writ at {v} was that of {m}, whom {n} struck down.",
        "At {v}, {n} found the appointed quarry and laid {m} low.",
        "The contract against {m} was fulfilled when {n} brought our comrade down at {v}.",
        "At {v}, {n} singled out {m} and struck true.",
        "{n} made good on the threat to {m} in battle at {v}.",
        "At {v}, {m} was marked out and struck down by {n}.",
        "It was {m} whom {n} had come for at {v}. Our comrade was brought down."
    },
    {
        "{n} came to the battle after the fighting had begun.",
        "The first clash of arms had passed before {n} appeared.",
        "The enemy had already engaged us when {n} joined the fray.",
        "Our foe took the field with the reinforcements.",
        "The battle was already joined when {n} arrived.",
        "We had yet to see {n} when hostilities commenced.",
        "{n} joined the enemy ranks in the midst of battle.",
        "The reinforcements brought a familiar face.",
        "Among the late arrivals was our old enemy.",
        "It was only after the fighting began that {n} appeared."
    },
    {
        "There was an unsettling disorder to the words of {n}.",
        "The ravings of {n} seemed directed as much at friend as at foe.",
        "One could make little sense of what {n} said in the heat of battle.",
        "It was difficult to tell whom {n} held responsible for so much suffering.",
        "In the fevered eyes of {n}, all the world appears an enemy.",
        "Reason seems to have deserted our old adversary."
    },
    {
        "There is a personal grievance behind the enmity of {n}.",
        "A particular member of the Order has earned the ire of {n}.",
        "The quarrel of {n} with our company has become a personal one.",
        "There is an old score to be settled with one of our number.",
        "Our company has given {n} cause to bear a grudge.",
        "One of our number appears to have made a bitter enemy of {n}."
    },
    {
        "{n} came in search of a particular member of the Order.",
        "A single name brought {n} to the field.",
        "It appears that {n} had taken a contract upon one of our company.",
        "There was a price upon the head of one of our soldiers.",
        "An assassin's errand brought {n} into our path.",
        "The business of {n} concerned a single life."
    },
    {
        "There was little left of the voice we remembered.",
        "A few halting sounds were all that remained of a familiar voice.",
        "It was a struggle for {n} to give shape to a single word.",
        "We could barely make out a word amid the groans.",
        "What words remained came slowly, with great effort.",
        "Even the sound of a name seemed beyond the strength of {n}."
    },
};
static const char *const rh_traits[][2]={
    [1]={
        "It takes a heavy blow indeed to lay {n} low.",
        "Our soldiers have learned how much punishment {n} can endure."
    },
    [2]={
        "A deep reserve of magical power serves {n} well.",
        "The strength to work magic is seldom wanting in {n}."
    },
    [3]={
        "A single narrow passage is all {n} needs to turn a march into a siege.",
        "Few slip past {n} once the way is barred."
    },
    [4]={
        "A hard shove is seldom enough to unseat {n}.",
        "Where another might lose footing, {n} stands firm."
    },
    [6]={
        "The hand that strikes {n} must be quick to guard.",
        "A blow against {n} is apt to be repaid in kind."
    },
    [9]={
        "An extra pace can settle a battle. Our foe has the longer stride.",
        "The ground seems to pass swiftly beneath the feet of {n}."
    },
    [10]={
        "A steep ascent offers little protection against {n}.",
        "There is little use seeking safety on a ledge within reach of {n}."
    },
    [11]={
        "A stretch of water is a poor barrier against {n}.",
        "Our foe can make a road of a river."
    },
    [12]={
        "A blow from {n} can drive a soldier back several paces.",
        "It is dangerous to stand between {n} and a precipice."
    },
    [17]={
        "Quick wits and a quicker step serve {n} well.",
        "The surest stroke can go awry against so nimble a foe."
    },
    [21]={
        "Poison has lost much of its terror for {n}.",
        "The arts of the poisoner are of limited use here."
    },
    [25]={
        "Fortune has taken a particular interest in {n}.",
        "The gods have a way of smiling on {n} at inconvenient times."
    },
    [26]={
        "Little escapes the eye of {n}.",
        "The smallest opening in a defense is apt to be noticed."
    },
    [28]={
        "The common field ration has its place among the arms of {n}.",
        "A little food can buy a soldier precious time."
    },
    [40]={
        "Our foe is well provisioned.",
        "The stores carried by {n} are worth a second look."
    },
    [45]={
        "The edge on the weapon of {n} speaks well of the smith.",
        "Our smiths have taken an interest in the temper of that weapon."
    },
    [46]={
        "The weapon carried by {n} is of unusually fine make.",
        "The work of a practiced smith is evident in the arms of {n}."
    },
    [47]={
        "The sights on the weapon of {n} have been fitted with care.",
        "A fine piece of work, the sight upon that weapon."
    },
    [48]={
        "There is more than a smith's craft in the weapon of {n}.",
        "The markings on the weapon are the work of a practiced hand."
    },
    [49]={
        "The currents of the air are familiar to {n}.",
        "The wind is an ally to {n}."
    },
    [50]={
        "The earth gives readily of its strength to {n}.",
        "The arts of earth find a practiced hand in {n}."
    },
    [51]={
        "The power of the storm comes readily to {n}.",
        "There is a particular affinity here for lightning."
    },
    [52]={
        "The arts of water hold few mysteries for {n}.",
        "Our foe has an affinity for the ebb and flow of water."
    },
    [53]={
        "The arts of fire come readily to {n}.",
        "In the hands of {n}, a spark is a dangerous thing."
    },
    [54]={
        "Our company has learned to respect the command of frost shown by {n}.",
        "The arts of ice find favor with {n}."
    },
    [55]={
        "There is a particular affinity here for the light.",
        "The arts of light come readily to {n}."
    },
    [56]={
        "The dark arts have found an apt pupil in {n}.",
        "The powers of darkness come readily to {n}."
    },
    [65]={
        "There is a perilous fury to the fighting of {n}.",
        "Even an ally might wish for room when the rage takes hold."
    },
    [66]={
        "The second hand of {n} is as dangerous as the first.",
        "A guard against one blade leaves an opening for the other."
    },
    [67]={
        "Where {n} makes a stand, the march of a company can be checked.",
        "The line held by {n} is no easy thing to pass."
    },
    [68]={
        "A remarkable constitution serves {n} well.",
        "Our company knows the endurance of {n} all too well."
    },
    [88]={
        "The great wyrms have much to fear from {n}.",
        "Our foe knows where to strike a dragon."
    },
    [94]={
        "A steady hand makes a dangerous marksman.",
        "One would do well to keep out of the sights of {n}."
    },
    [95]={
        "A master smith would know the quality of those arms at a glance.",
        "The arms borne by {n} are of exceptional workmanship."
    },
    [97]={
        "Poison now lends its sting to the attacks of {n}.",
        "A scratch from the weapon of {n} is cause to send for an antidote."
    },
    [98]={
        "The touch of the weapon can leave a soldier unable to move.",
        "A brief numbness may follow even a glancing blow."
    },
    [99]={
        "An ill-timed wound can cost a spellcaster the use of a voice.",
        "Our mages have cause to beware a silencing blow."
    },
    [114]={
        "Our advance can founder upon the ground held by {n}.",
        "Passing the line of {n} has become a particular difficulty."
    },
    [120]={
        "Neither hand is idle when {n} takes up arms.",
        "To parry the first blade is only half the business."
    },
    [159]={
        "A strong defense makes {n} a difficult foe to injure.",
        "Even a well-aimed stroke may fail against the defenses of {n}."
    },
};
static const char *const rh_reprise[][8]={
    {
        "At our next meeting, {n} was once more under arms.",
        "The wound we had taken for a mortal one proved otherwise.",
        "The entry beside the name of {n} had to be amended once again.",
        "We had seen {n} fall. Yet here was the same foe, ready for battle.",
        "The earlier report of the fall of {n} was accurate as far as it went.",
        "A later dispatch put an end to the question of survival.",
        "The company would have cause to cross swords with {n} again.",
        "The name of {n} reappeared among the enemy ranks."
    },
    {
        "The retreat had bought {n} another chance against us.",
        "Our old adversary had made good use of the time gained in flight.",
        "The earlier escape had kept our quarrel very much alive.",
        "The soldier who slipped our grasp was back among the enemy.",
        "The company once more faced the foe who had escaped us.",
        "Our last encounter had ended in flight. Now the fugitive was back.",
        "The withdrawal proved only a brief respite.",
        "An old adversary returned from the safety of retreat."
    },
    {
        "What had been Stilled was moving again.",
        "Our company had left {n} motionless upon the field. The respite was brief.",
        "Without the rites, the dead would not lie quiet.",
        "The body we left Stilled had risen once more.",
        "The Stilling had bought the Order only a little time.",
        "Once again the dead took up arms.",
        "We had laid {n} low, yet the same restless spirit stood before us.",
        "The quiet of the grave had proved short-lived."
    },
    {
        "The dead were in attendance upon {n}.",
        "Among the companions of {n} were those long past the reach of ordinary medicine.",
        "The dead have answered the summons of {n}.",
        "An unquiet spirit kept company with {n}.",
        "The grave had furnished {n} with an ally.",
        "Even death has proved no bar to service beside {n}.",
        "Among the enemy were the dead in the company of {n}.",
        "The ranks beside {n} had been filled from the grave."
    },
    {
        "One of the great beasts fought in the service of {n}.",
        "A beast answered to {n} in battle.",
        "Beside our old enemy fought a creature of considerable size.",
        "The company faced both {n} and a beast of the enemy host.",
        "The company was obliged to reckon with a beast as well as its master.",
        "Our scouts had a second foe to reckon with at the side of {n}.",
        "A great beast kept pace with {n} in the fighting.",
        "Our company had cause to take particular notice of the beast at the side of {n}."
    },
    {
        "A golem accompanied {n} into battle.",
        "A figure given motion by magic stood beside {n}.",
        "The company faced a golem in the service of {n}.",
        "Among the companions of {n} was a golem.",
        "Even a well-armed soldier might envy the hide of the golem accompanying {n}.",
        "Our foe had the aid of a golem.",
        "At the side of {n} the inanimate had been given life.",
        "A golem took the field alongside {n}."
    },
    {
        "A dragon took the field with {n}.",
        "We had occasion to observe a dragon in the company of {n}.",
        "A dragon fought at the side of our old adversary.",
        "Among those who came to the aid of {n} was a dragon.",
        "Our company faced a dragon as well as {n}.",
        "The company of {n} included a dragon.",
        "Our scouts marked a dragon in attendance upon {n}.",
        "A dragon stood between our company and an easy victory."
    },
    {
        "{n} took the field with two companions.",
        "A pair of companions fought beside {n}.",
        "Two other names belong in the account of this encounter.",
        "Our foe came to battle in the company of two others.",
        "The three took the field together.",
        "Two companions joined {n} in the fighting.",
        "A pair of allies accompanied our old enemy.",
        "The company faced {n} and two companions."
    },
};
