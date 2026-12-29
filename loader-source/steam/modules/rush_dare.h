/* The challenges of the Palace of the Dead and the traits a soldier can win: numbers and our own words, nothing of
 * the game. Shared by the game thread (rush_palace.h) and the picture (rush_tarot.h). A challenge keeps its number from
 * palace-challenges.md for good: saves hold it. */
#ifndef RUSH_DARE_H
#define RUSH_DARE_H
#include <stdint.h>
#include <wchar.h>
enum { RD_DARE, RD_ORDEAL, RD_NIGHTMARE, RD_RANKS, RD_MOST = 96 };
typedef struct {
    uint8_t number, rank, arcana, both;             /* arcana: 0 The Fool to 21 The World; both: both sides have it, otherwise the enemies */
    uint16_t skill[3];                              /* given to every unit of the side, always in force */
    uint8_t dice;                                   /* its automatic skills keep the game's own chance */
    uint8_t status;                                 /* a condition of the game that stays all battle */
    uint8_t card;                                   /* four of this buff card at the start */
    uint8_t cheap;                                  /* spells: all four ranks of Channeling at once, together about 40% */
    uint8_t prize;                                  /* the trait that is won; 0: one of three Minor ones */
    const wchar_t *name, *rule, *way;
    uint8_t mine;                                   /* a condition of the game on our own side alone */
    uint8_t feat;                                   /* RX_*: what the challenge needs code of its own for */
    uint8_t gives;                                  /* RP_*: how the prize is made */
    uint8_t list[8];                                /* the traits of RP_PICK and RP_ALL */
    const wchar_t *gift, *gift_line;                /* the prize in words, where it is not one trait */
} RushDare;
/* RX_PUMPKINS to RX_TEMPLARS: the enemies are an army of these. RX_STEEP, RX_RING: another battlefield. */
enum { RX_NONE, RX_PUMPKINS, RX_GOLEMS, RX_BEASTS, RX_DRAGONS, RX_TEMPLARS, RX_STEEP, RX_RING, RX_ORBS, RX_GENERAL, RX_MELT, RX_GRUDGE, RX_GRUDGES,
       /* rush_rules.h, rush_kin.h */
       RX_TRADE, RX_CARDS, RX_ONE_EACH, RX_BELL, RX_LEARN, RX_DUG_IN, RX_CLIFFS, RX_ALONE, RX_REAPER, RX_STORM, RX_SMITH, RX_CHASM, RX_DROWNED, RX_KIN, RX_BREATH, RX_PUPPETS,
       RX_ARCHERS, RX_HUNTER, RX_LOBBER, RX_PAIRED, RX_CHAMPION, RX_BARELY, RX_GONE, RX_MIRROR, RX_SHADOW, RX_HEIRS, RX_LEGENDS,
       /* rush_last.h */
       RX_BLOOD, RX_BURST, RX_LUST, RX_UNDEAD, RX_STRANGERS, RX_SLEEPER, RX_GATE, RX_DEAD };
/* RP_ONE: the trait `prize`, or one of three Minor ones. RP_PICK: one of the list. RP_ALL: the whole list. RP_SONGS, RP_MELT, RP_ORBS: goods for the bag.
 * RP_RIVAL: one trait of a rival who was felled. RP_SECOND, RP_THIRD: one of three Intermediate or Legendary ones. RP_TRADE: the one the player chose
 * for the army. RP_OURS: the orbs we did not throw. RP_ARMS: the weapons of the fallen. RP_LONE: a Legendary one of three, for the one who went alone.
 * RP_SCALES: one if the dragon never woke, another if it did. RP_DEAD: one your dead wore. RP_STRANGER: one the borrowed soldiers wore.
 * RP_TWO: two traits of the old rivals. RP_WORN: one the army wears. RP_HELD, RP_MET: one the last enemy held, or one that anybody had.
 * RP_BLADE: one of three finishing moves of the list, first those for which somebody in the army can use the weapon. */
enum { RP_ONE, RP_PICK, RP_ALL, RP_SONGS, RP_MELT, RP_ORBS, RP_RIVAL, RP_SECOND, RP_THIRD, RP_TRADE, RP_OURS, RP_ARMS, RP_LONE, RP_TWO, RP_WORN, RP_HELD, RP_MET, RP_SCALES, RP_DEAD, RP_STRANGER, RP_BLADE };
/* 33 Strangers: six people by their number in the list of recruits, or an ordinary soldier of a class (RUSH_ANY + class), or pumpkinheads. */
enum { RUSH_TEAMS = 10, RUSH_ANY = 100, RUSH_SINGER = 250, RUSH_PUMPKIN = 251, RUSH_UNDYING = 4, RUSH_SISTERS = 3, RUSH_SHAMAN = 60 };
enum { RUSH_PUNKIN = 40, RUSH_PUNKINS = 11, RUSH_SONG = 44 };                  /* the names of pumpkinheads, 40 to 50; 44, Punkinstopheles, sings */
typedef struct { const wchar_t *name, *rule, *way; uint8_t who[6]; } RushTeam;
static const RushTeam rush_teams[RUSH_TEAMS] = {
    {L"The Dark Knights", L"Your army stays home. You lead the Dark Knights, all six at your command for once.", L"Lanselot Tartaros, Balxephon, Volaq, Barbas, Martym and Oz: the commanders of Loslorien.", {1, 2, 3, 4, 5, 6}},
    {L"The Zenobian Knights", L"Your army stays home. You lead the Zenobian Knights: a paladin, wings, stars and a witch.", L"Lanselot Hamilton, Warren, Canopus, Mirdyn, Gildas and Deneb.", {11, 12, 13, 24, 25, 15}},
    {L"The Four Sisters", L"Your army stays home. You lead four sisters, all of them Shamans, behind two golems.", L"Olivya, Sherri, Cistina and Cerya, and two golems to stand behind.", {36, 34, 35, 33, RUSH_ANY + 36, RUSH_ANY + 38}},
    {L"The Undying", L"Your army stays home. You lead the Undying: they fall, and they get up again.", L"Vyce, Gildas, Leonar, Xaebos, Hektor and Dievold, all of them undead. Healing hurts them.", {16, 17, 18, 19, 29, 30}},
    {L"What Might Have Been", L"Your army stays home. You lead every fate of two old friends, side by side.", L"Three times Vyce and three times Catiua, from three stories.", {20, 21, 16, 22, 23, 14}},
    {L"Not One Shield", L"Your army stays home. You lead six casters, and not one shield.", L"Vepahl, Falfaday, Modiliani, Ramidos, Beelzebuth and Brantyn. Win before anybody reaches you.", {43, 44, 45, 46, 42, 9}},
    {L"The Menagerie", L"Your army stays home. You lead two tamers and everything they have tamed.", L"Ganpp, Ocionne, Berda, Obda, Agrikora and a Cockatrice.", {59, 55, 68, 69, 47, RUSH_ANY + 41}},
    {L"The Hard to Find", L"Your army stays home. You lead the ones who are easily missed in the story.", L"Ravness, Hobyrim, Cressida, Iuria, Azelstan and Jeunan.", {37, 39, 38, 40, 41, 54}},
    {L"Old Friends", L"Your army stays home. You lead six old friends: no stars, but everybody remembers them.", L"Voltare, Sara, Tamuz, Felicia, Chamos and Phaesta.", {62, 61, 66, 63, 64, 65}},
    {L"The Pumpkin Choir", L"Your army stays home. You lead six pumpkinheads, and one of them sings.", L"You will laugh until they win.", {RUSH_SINGER, RUSH_PUMPKIN, RUSH_PUMPKIN, RUSH_PUMPKIN, RUSH_PUMPKIN, RUSH_PUMPKIN}}};
typedef struct { uint8_t number, rank; uint16_t picture; const wchar_t *name, *line, *needs; } RushTrait;     /* needs: what the soldier must have for it to do anything */
enum { RUSH_BLOW = 10000, RUSH_MARK = 20000 };                               /* a picture from here on is that of a finishing move; from there on, one made from the mark the game shows over a unit (ha_mounted) */
static const RushDare rush_dares[] = {
    {1, RD_DARE, 3, 0, {0}, 0, 0, 0, 0, 0, L"Harvest Festival", L"An army of pumpkinheads, singing.", L"Break up the choir before the songs pile up.", 0, RX_PUMPKINS, RP_SONGS, {0}, L"Songs and class marks", L"Seven songs and two Songstress's Marks."},
    {2, RD_DARE, 11, 1, {0}, 0, 0, 0, 0, 0, L"An Even Trade", L"You pick a trait for your whole army. Then the Palace picks one for theirs.", L"Pick what your army already does best.", 0, RX_TRADE, RP_TRADE, {0}, L"The trait you picked", L"It stays with you after the battle."},
    {3, RD_DARE, 10, 0, {0}, 0, 0, 0, 0, 0, L"The Melting Prize", L"The prize is 8 Platinum Oberyth, one less with every round of yours. One always stays.", L"Safe and slow pays little.", 0, RX_MELT, RP_MELT, {0}, L"Platinum Oberyth", L"Eight pieces, one less with every round."},
    {4, RD_DARE, 10, 1, {0}, 0, 0, 3, 0, 0, L"All Aces", L"Everybody starts with four Critical Cards.", L"Strike first, and hide the weak.", 0, 0, 0, {0}, NULL, NULL},
    {5, RD_DARE, 7, 1, {182, 672}, 1, 0, 0, 0, 9, L"The Open Road", L"Everybody moves 2 to 5 tiles further.", L"The whole map is in reach, for them too.", 0, 0, 0, {0}, NULL, NULL},
    {6, RD_DARE, 10, 1, {0}, 0, 0, 0, 0, 164, L"Rain of Cards", L"Buff cards lie everywhere, and new ones fall every turn.", L"Every card you leave is one they take.", 0, RX_CARDS, RP_ONE, {0}, NULL, NULL},
    {7, RD_DARE, 1, 1, {607}, 0, 0, 0, 1, 64, L"Night of the Mages", L"Spells cost 40% less MP and hardly any time.", L"Bring every caster you have, and fell theirs first.", 0, 0, 0, {0}, NULL, NULL},
    {8, RD_DARE, 19, 1, {0}, 0, 0, 0, 0, 0, L"One Shot Each", L"Every unit on both sides carries one orb.", L"Spread out. Who uses theirs first?", 0, RX_ONE_EACH, RP_OURS, {0}, L"Your orbs", L"All the orbs you did not throw."},
    {9, RD_DARE, 18, 1, {0}, 0, 30, 0, 0, 14, L"No Front Line", L"Everybody can teleport.", L"Your healer is never safe, and neither is theirs.", 0, RX_NONE, RP_ONE, {0}, NULL, NULL},
    {10, RD_DARE, 6, 1, {0}, 0, 0, 0, 0, 23, L"Closer Is Faster", L"Whoever stands within two tiles of a friend is Quickened.", L"Stay close for speed, and fear every area attack.", 0, RX_BELL, RP_ONE, {0}, NULL, NULL},
    {11, RD_DARE, 11, 0, {0}, 0, 0, 0, 0, 0, L"An Old Grudge", L"One rival who escaped you is back, with companions.", L"Finish it before they run. If they flee, the prize goes with them.", 0, RX_GRUDGE, RP_RIVAL, {0}, L"A trait of the rival", L"Only if you fell them. The choice is yours."},
    {12, RD_DARE, 5, 1, {0}, 0, 0, 0, 0, 0, L"They Learn", L"Everybody takes 25% less damage from the kind of weapon that hit them last.", L"Keep switching weapons and soldiers.", 0, RX_LEARN, RP_ONE, {0}, NULL, NULL},
    {13, RD_DARE, 16, 1, {82, 191}, 0, 0, 0, 0, 3, L"Every Soldier a Gate", L"Nobody walks past anybody. Nobody is knocked back.", L"A wall you must cut through.", 0, 0, 0, {0}, NULL, NULL},
    {14, RD_DARE, 1, 1, {0}, 0, 0, 0, 0, 2, L"Blood Magic", L"Spells cost HP instead of MP.", L"Big spells from the first turn, if you dare. The number beside a spell is its price in HP.", 0, RX_BLOOD, RP_ONE, {0}, NULL, NULL},
    {15, RD_DARE, 20, 1, {699}, 0, 0, 0, 0, 8, L"No Safe Side", L"Every hit counts as a hit in the back.", L"Facing means nothing, so numbers do.", 0, 0, 0, {0}, NULL, NULL},
    {16, RD_DARE, 4, 1, {0}, 0, 0, 0, 0, 137, L"Dug In", L"Whoever ends a turn without moving takes 60% less damage.", L"Take the good ground early, then let them come.", 0, RX_DUG_IN, RP_ONE, {0}, NULL, NULL},
    {17, RD_DARE, 0, 1, {0}, 0, 0, 0, 0, 4, L"Over the Edge", L"Every weapon hit knocks its target back, on a map full of cliffs.", L"Never stand with your back to a drop.", 0, RX_CLIFFS, RP_ONE, {0}, NULL, NULL},
    {18, RD_DARE, 9, 1, {0}, 0, 0, 0, 0, 0, L"Stand Alone", L"With no friend beside them, everybody hits 25% harder and takes 25% less.", L"Formations are a mistake.", 0, RX_ALONE, RP_ONE, {0}, NULL, NULL},
    {19, RD_DARE, 0, 1, {695}, 0, 0, 0, 0, 142, L"Reckless", L"Every swing hits everybody in front and beside.", L"Jump into the middle of them.", 0, 0, 0, {0}, NULL, NULL},
    {20, RD_DARE, 6, 1, {751}, 0, 0, 0, 0, 6, L"Shared Pain", L"Damage jumps to friends within two tiles.", L"Hit one, hurt their neighbors.", 0, 0, 0, {0}, NULL, NULL},
    {21, RD_DARE, 16, 1, {0}, 0, 0, 0, 0, 0, L"Parting Gift", L"Whoever falls bursts, and everybody beside them loses 30% of their HP.", L"Fell the right one, and more go with them. Keep your own apart.", 0, RX_BURST, RP_ONE, {0}, NULL, NULL},
    {22, RD_DARE, 12, 1, {0}, 0, 18, 0, 0, 0, L"Lead Boots", L"Everybody is slow and climbs only one step, on a steep map.", L"High ground decides everything.", 0, RX_STEEP, RP_ALL, {9, 10}, L"Two traits", L"Long stride and Cragsman."},
    {23, RD_DARE, 13, 1, {0}, 0, 0, 0, 0, 1, L"Blood for Blood", L"Whoever fells somebody heals 25% of their HP.", L"Never leave a wounded soldier in reach.", 0, RX_REAPER, RP_ONE, {0}, NULL, NULL},
    {24, RD_DARE, 16, 1, {0}, 0, 0, 0, 0, 11, L"Storm Season", L"A storm all battle long, and everybody deals 25% more damage.", L"Fast and deadly.", 0, RX_STORM, RP_ONE, {0}, NULL, NULL},
    {25, RD_DARE, 1, 1, {755}, 0, 0, 0, 0, 155, L"Spells Come Home", L"Every spell bounces back to its caster.", L"Heal a friend and you heal yourself. Throw a fireball and it hits you.", 0, 0, 0, {0}, NULL, NULL},
    {26, RD_DARE, 0, 1, {0}, 0, 34, 0, 0, 0, L"Glass", L"Everybody has Pain Aura: little defense, and part of every hit bounces back.", L"Who strikes first, and is it worth the pain?", 0, 0, 0, {0}, NULL, NULL},
    {27, RD_ORDEAL, 17, 0, {0}, 0, 0, 0, 0, 0, L"Orb Holder", L"Every enemy carries one orb. You have none.", L"Spread out and strike first.", 0, RX_ORBS, RP_ORBS, {0}, L"Their orbs", L"All the orbs they did not throw."},
    {28, RD_ORDEAL, 8, 0, {0}, 0, 0, 0, 0, 0, L"The Blacksmith", L"Every enemy has a forged weapon, and drops it when they fall.", L"Greed: how many can you get?", 0, RX_SMITH, RP_ARMS, {0}, L"Forged weapons", L"The weapon of every enemy you felled."},
    {29, RD_ORDEAL, 11, 0, {547}, 0, 0, 0, 0, 70, L"First Blood", L"Attack one in melee, and they strike first.", L"Arrows and spells.", 0, 0, 0, {0}, NULL, NULL},
    {30, RD_ORDEAL, 14, 0, {0}, 0, 68, 0, 0, 139, L"Every Blow Stuns", L"All their weapons stun.", L"A fight over turns, not damage.", 0, 0, 0, {0}, NULL, NULL},
    {31, RD_ORDEAL, 16, 0, {82, 191}, 0, 0, 0, 0, 67, L"The Unbroken Gate", L"Nobody gets past any of them, and none can be knocked back.", L"Archers, magic, or Siege.", 0, 0, 0, {0}, NULL, NULL},
    {32, RD_ORDEAL, 5, 0, {0}, 0, 33, 0, 0, 68, L"Enduring Vigor", L"All of them keep healing, 10% of their HP at a time.", L"All on one, one after another.", 0, 0, 0, {0}, NULL, NULL},
    {33, RD_ORDEAL, 0, 0, {0}, 0, 0, 0, 0, 0, L"Strangers", L"Your army stays home. The Palace lends you six famous soldiers.", L"Find out fast what they can do.", 0, RX_STRANGERS, RP_STRANGER, {0}, L"An Intermediate trait", L"One of three that the six wore."},
    {34, RD_ORDEAL, 12, 0, {0}, 0, 0, 0, 0, 0, L"The Long Way Down", L"Nothing more than scratches them. But there is a chasm, and your soldiers can lift and throw.", L"Do not fight them. Throw them in.", 0, RX_CHASM, RP_SECOND, {0}, L"An Intermediate trait", L"One of three. The choice is yours."},
    {35, RD_ORDEAL, 16, 0, {0}, 0, 0, 0, 0, 69, L"Surrounded", L"You start in the middle, with enemies on every side.", L"No back row, so build a ring.", 0, RX_RING, RP_ONE, {0}, NULL, NULL},
    {36, RD_ORDEAL, 4, 0, {430}, 0, 0, 0, 0, 0, L"The Golem Master", L"An army of golems, all hitting at full strength.", L"Slow giants: magic, and never stand still.", 0, RX_GOLEMS, RP_PICK, {230, 231}, L"One of two traits", L"Empower Golem III or Golemsbane."},
    {37, RD_ORDEAL, 3, 0, {438}, 0, 0, 0, 0, 0, L"The Packmaster", L"An army of beasts, all hitting at full strength.", L"Beast hunters.", 0, RX_BEASTS, RP_PICK, {232, 233}, L"One of two traits", L"Empower Beast III or Beastbane."},
    {38, RD_ORDEAL, 2, 0, {747}, 0, 67, 0, 0, 158, L"Magic Is Dead", L"Your spells fail on them, and every blow silences.", L"Your mages need another job today.", 0, 0, 0, {0}, NULL, NULL},
    {39, RD_ORDEAL, 19, 0, {767, 603}, 0, 0, 0, 0, 150, L"Steel Is Dead", L"Your weapons miss them, and their spells are free.", L"Your knights need another job today.", 0, 0, 0, {0}, NULL, NULL},
    {40, RD_ORDEAL, 9, 1, {82, 191}, 0, 0, 0, 0, 71, L"Lone Wolves", L"Alone, everybody is 25% stronger and tougher. Nobody walks past anybody.", L"Every soldier fights their own duel.", 0, RX_ALONE, RP_ONE, {0}, NULL, NULL},
    {41, RD_ORDEAL, 7, 0, {0}, 0, 0, 0, 0, 66, L"The Duelist", L"They are 25% stronger and tougher while no friend stands beside them.", L"Knock them into each other.", 0, RX_ALONE, RP_ONE, {0}, NULL, NULL},
    {42, RD_ORDEAL, 8, 1, {0}, 0, 0, 0, 0, 136, L"Bloodlust", L"Whoever fells a unit acts again at once.", L"Chains of kills. One weak soldier in the wrong place starts theirs.", 0, RX_LUST, RP_ONE, {0}, NULL, NULL},
    {43, RD_ORDEAL, 14, 1, {0}, 0, 15, 0, 0, 156, L"The Plague", L"Everybody is poisoned, and nobody can be cured.", L"Healers first: yours alive, theirs dead.", 0, RX_NONE, RP_ONE, {0}, NULL, NULL},
    {44, RD_ORDEAL, 6, 0, {751}, 0, 0, 0, 0, 83, L"The Living Shield", L"Their damage jumps to friends within two tiles.", L"Pull them apart, or hit where the weak ones stand.", 0, 0, 0, {0}, NULL, NULL},
    {45, RD_ORDEAL, 8, 0, {695}, 0, 0, 0, 0, 65, L"The Red Harvest", L"Every swing of theirs hits everybody in front and beside.", L"Never stand shoulder to shoulder.", 0, 0, 0, {0}, NULL, NULL},
    {46, RD_ORDEAL, 2, 0, {755}, 0, 0, 0, 0, 157, L"The Mirror Court", L"Your spells bounce back at you.", L"Steel, or a mage who can take it.", 0, 0, 0, {0}, NULL, NULL},
    {47, RD_ORDEAL, 4, 0, {755}, 0, 0, 0, 0, 81, L"The General", L"Near their general, everybody acts sooner and spells bounce off.", L"Cut a way to the general.", 0, RX_GENERAL, RP_ONE, {0}, NULL, NULL},
    {48, RD_ORDEAL, 18, 0, {0}, 0, 0, 0, 0, 174, L"The Drowned", L"Drowned soldiers in the water, with the attacks of an octopus.", L"Lure them ashore.", 0, RX_DROWNED, RP_ONE, {0}, NULL, NULL},
    {49, RD_ORDEAL, 16, 1, {0}, 0, 23, 0, 0, 151, L"Hurricane", L"A storm. Everybody is Quickened and deals 25% more damage.", L"Decided in a few turns.", 0, RX_STORM, RP_ONE, {0}, NULL, NULL},
    {50, RD_ORDEAL, 6, 0, {0}, 0, 0, 0, 0, 0, L"Sworn Kin", L"They come in pairs. Fell one, and the other goes berserk.", L"Bring both down together.", 0, RX_KIN, RP_SECOND, {0}, L"An Intermediate trait", L"One of three. The choice is yours."},
    {51, RD_ORDEAL, 7, 0, {739}, 0, 0, 0, 0, 149, L"The Second Bell", L"The closer they stand together, the sooner they act.", L"Scatter them.", 0, 0, 0, {0}, NULL, NULL},
    {52, RD_ORDEAL, 15, 0, {0}, 0, 0, 0, 0, 79, L"Dragon's Breath", L"Every enemy soldier breathes fire over several tiles.", L"Never stand in a cluster.", 0, RX_BREATH, RP_ONE, {0}, NULL, NULL},
    {53, RD_ORDEAL, 18, 0, {0}, 0, 0, 0, 0, 0, L"Let It Sleep", L"A dragon sleeps between you. Hurt it, or take more than six rounds, and it wakes, angry at everybody.", L"Quiet, quick, and careful with area spells. Or wake it on purpose, beside them.", 0, RX_SLEEPER, RP_SCALES, {0}, L"A dragon's trait", L"The Borrowed Scales if it never wakes, else Wyrm hunter."},
    {54, RD_ORDEAL, 5, 0, {683}, 0, 0, 0, 0, 162, L"The Borrowed Scales", L"They take half damage and throw it back at you.", L"Leave the ones with scales up alone.", 0, 0, 0, {0}, NULL, NULL},
    {55, RD_ORDEAL, 11, 0, {0}, 0, 0, 0, 0, 0, L"Two Old Grudges", L"Two rivals who escaped you are back together.", L"Keep them apart, and finish them before they run.", 0, RX_GRUDGES, RP_RIVAL, {0}, L"A trait of a rival", L"One you felled. The choice is yours."},
    {56, RD_ORDEAL, 1, 0, {0}, 0, 0, 0, 0, 0, L"Puppets", L"Your soldiers fight on their own. You only choose gear, places and orders.", L"Win it before it starts.", 0, RX_PUPPETS, RP_SECOND, {0}, L"An Intermediate trait", L"One of three. The choice is yours."},
    {57, RD_NIGHTMARE, 6, 0, {583, 720}, 0, 0, 0, 0, 178, L"The Twice-Sworn", L"They guard each other and take 70% less damage.", L"Break up the group first.", 0, 0, 0, {0}, NULL, NULL},
    {58, RD_NIGHTMARE, 17, 0, {0}, 0, 0, 0, 0, 0, L"Eagle Eye II", L"An army of master archers.", L"Cover, and get close fast.", 0, RX_ARCHERS, RP_THIRD, {0}, L"A Legendary trait", L"One of three. The choice is yours."},
    {59, RD_NIGHTMARE, 4, 0, {89, 426, 790}, 0, 0, 0, 0, 215, L"Battle Master", L"They parry, counter and attack together.", L"Fight from a distance, never be surrounded.", 0, 0, 0, {0}, NULL, NULL},
    {60, RD_NIGHTMARE, 2, 0, {475}, 0, 67, 0, 0, 116, L"The Witch Hunter", L"All of them hunt your casters, silence them and drain their MP.", L"Use a mage as bait.", 0, RX_HUNTER, RP_ONE, {0}, NULL, NULL},
    {61, RD_NIGHTMARE, 10, 0, {0}, 0, 0, 0, 0, 0, L"Legendary Lobber", L"Everybody throws items, and the bags fill up every turn.", L"Rush them.", 0, RX_LOBBER, RP_THIRD, {0}, L"A Legendary trait", L"One of three. The choice is yours."},
    {62, RD_NIGHTMARE, 18, 0, {192, 699}, 0, 0, 0, 0, 120, L"The Two Moons", L"Two weapons each, and every hit counts as a hit in the back.", L"Kill them before they arrive.", 0, RX_PAIRED, RP_ONE, {0}, NULL, NULL},
    {63, RD_NIGHTMARE, 8, 0, {0}, 0, 0, 0, 0, 0, L"The Champion", L"One soldier of yours goes alone against three.", L"You choose who, and the prize is theirs alone.", 0, RX_CHAMPION, RP_LONE, {0}, L"A Legendary trait", L"One of three, for the one who stood alone."},
    {64, RD_NIGHTMARE, 5, 0, {0}, 0, 0, 0, 0, 0, L"Dark Knight Pact", L"An army of Templars.", L"Your best build.", 0, RX_TEMPLARS, RP_BLADE, {236, 237, 238, 239, 240, 241, 242, 243}, L"A finishing move", L"One of three from the Dark Knights. The choice is yours."},
    {65, RD_NIGHTMARE, 13, 0, {0}, 0, 0, 0, 0, 113, L"The Reaper", L"They go for the wounded and heal 25% with every kill.", L"Keep everybody healthy.", 0, RX_REAPER, RP_ONE, {0}, NULL, NULL},
    {66, RD_NIGHTMARE, 4, 0, {0}, 0, 0, 0, 0, 159, L"Invincible", L"Weapons and magic barely scratch them. This time there is no chasm.", L"Weaken them, then finishing moves.", 0, RX_BARELY, RP_ONE, {0}, NULL, NULL},
    {67, RD_NIGHTMARE, 7, 0, {182, 672}, 1, 0, 0, 0, 218, L"Lightning Stride", L"They move 2 to 5 tiles further.", L"You have no back row, so build a ring.", 0, 0, 0, {0}, NULL, NULL},
    {68, RD_NIGHTMARE, 15, 0, {434}, 0, 0, 0, 0, 0, L"The Dragonmaster", L"An army of dragons, all hitting at full strength.", L"Dragon slayers.", 0, RX_DRAGONS, RP_PICK, {234, 235}, L"One of two traits", L"Empower Dragon IV or Dragonsbane."},
    {69, RD_NIGHTMARE, 16, 0, {0}, 0, 0, 0, 0, 114, L"Hold the Gate", L"New enemies keep coming, more than you can kill. Hold out for ten rounds.", L"Find the best corner of the map.", 0, RX_GATE, RP_ONE, {0}, NULL, NULL},
    {70, RD_NIGHTMARE, 20, 0, {0}, 0, 0, 0, 0, 0, L"Everyone You Let Go", L"Three old rivals at once. The ones you killed come back as zombies.", L"One at a time, if they let you. A zombie gets up again, so do not fell it too early.", 0, RX_GONE, RP_TWO, {0}, L"Two of their traits", L"What two of them had."},
    {71, RD_NIGHTMARE, 14, 0, {0}, 0, 0, 0, 0, 0, L"Mirror Match", L"You fight a copy of the soldiers you bring.", L"You know every weakness. So do they.", 0, RX_MIRROR, RP_WORN, {0}, L"A trait of your army", L"A copy of one your soldiers wear."},
    {72, RD_NIGHTMARE, 18, 0, {0}, 0, 0, 0, 0, 115, L"Shadow Copy", L"Every enemy has a shadow at their side, with the same class and the same skills.", L"Twice as many as you counted. Take a narrow place, so only a few can reach you.", 0, RX_SHADOW, RP_ONE, {0}, NULL, NULL},
    {73, RD_NIGHTMARE, 13, 1, {0}, 0, 0, 0, 0, 0, L"The Dead Don't Stay Down", L"Everybody is undead. Whoever falls gets up again after a few turns, and healing hurts.", L"Have all of them down at the same time.", 0, RX_UNDEAD, RP_THIRD, {0}, L"A Legendary trait", L"One of three. The choice is yours."},
    {74, RD_NIGHTMARE, 21, 0, {751}, 0, 33, 0, 0, 161, L"The Hydra", L"Their damage slips away to friends, and everything heals.", L"One huge turn, all at once.", 0, 0, 0, {0}, NULL, NULL},
    {75, RD_NIGHTMARE, 14, 0, {0}, 0, 33, 0, 0, 117, L"Race Against Death", L"You are poisoned and cannot be cured. The enemies heal exactly as much.", L"Bring healers and win fast. Without healing, nobody lasts long.", 15, RX_NONE, RP_ONE, {0}, NULL, NULL},
    {76, RD_NIGHTMARE, 13, 0, {192, 699, 695}, 0, 0, 0, 0, 0, L"The Slaughter", L"Two weapons each, and every swing hits the whole row.", L"Never let them reach two at once.", 0, RX_PAIRED, RP_PICK, {120, 113}, L"One of two traits", L"The Two Moons or The Red Harvest."},
    {77, RD_NIGHTMARE, 7, 0, {182, 672}, 1, 0, 0, 0, 218, L"The Hunt", L"They reach everybody, and they come for the wounded.", L"Nobody may be hurt and alone.", 0, RX_REAPER, RP_ONE, {0}, NULL, NULL},
    {78, RD_NIGHTMARE, 5, 0, {0}, 0, 0, 0, 0, 0, L"Inheritance", L"Each of them has a different trait. Fell one, and its trait passes to the others.", L"Choose who will be last.", 0, RX_HEIRS, RP_HELD, {0}, L"A trait of the last one", L"One of those the last enemy held."},
    {79, RD_NIGHTMARE, 21, 0, {0}, 0, 0, 0, 0, 0, L"Hall of Legends", L"Every enemy has a different Legendary trait, dealt at random.", L"Read them all before you move.", 0, RX_LEGENDS, RP_MET, {0}, L"A Legendary trait", L"One of those you met there."},
    {80, RD_NIGHTMARE, 13, 0, {0}, 0, 0, 0, 0, 0, L"Your Own Dead", L"Everybody you lost in this run stands against you, undead, in their own gear.", L"You raised them. You know how they fight.", 0, RX_DEAD, RP_DEAD, {0}, L"A trait of your dead", L"One of three. The choice is yours."},
};
static const RushTrait rush_traits[] = {
#include "rush_traits.inc"
    /* Only the Palace has the first six: never on the altar, never out of a merge. The finishing moves are Legendary traits like the
     * others once somebody in the army has the body for them (pw_offered). What they do: rush_worn.h. */
    {230, 2, 429, L"Empower Golem III", L"Golems of yours within five tiles always strike at full strength", L"Needs a golem in the army"},
    {231, 2, 599, L"Golemsbane", L"Always more melee damage against golems, for friends within five tiles too", L""},
    {232, 2, 437, L"Empower Beast III", L"Beasts of yours within five tiles always strike at full strength", L"Needs a beast in the army"},
    {233, 2, 711, L"Beastbane", L"Always more melee damage against beasts, for friends within three tiles too", L""},
    {234, 3, 434, L"Empower Dragon IV", L"Dragons of yours within six tiles always strike at full strength", L"Needs a dragon in the army"},
    {235, 3, 687, L"Dragonsbane", L"Always more melee damage against dragons, for friends within three tiles too", L""},
    {236, 3, RUSH_BLOW + 491, L"Fiery Death", L"A dark knight's finishing move with spears", L"Needs a spear, at any rank"},
    {237, 3, RUSH_BLOW + 492, L"Angel of Death", L"A dark knight's finishing move with hammers", L"Needs a hammer, at any rank"},
    {238, 3, RUSH_BLOW + 493, L"Venomous Strike", L"A dark knight's finishing move with swords (1H)", L"Needs a sword (1H), at any rank"},
    {239, 3, RUSH_BLOW + 494, L"Crushing Blow", L"A dark knight's finishing move with swords (2H)", L"Needs a sword (2H), at any rank"},
    {240, 3, RUSH_BLOW + 495, L"Tempest Blade", L"A dark knight's finishing move with fists", L"Needs a fist weapon, at any rank"},
    {241, 3, RUSH_BLOW + 496, L"Demon Rose", L"A dark knight's finishing move with whips", L"Needs a whip, at any rank"},
    {242, 3, RUSH_BLOW + 497, L"Dark Prison", L"A dark knight's finishing move with axes", L"Needs an axe, at any rank"},
    {243, 3, RUSH_BLOW + 498, L"Apocalypse", L"A dark knight's finishing move with swords (1H)", L"Needs a sword (1H), at any rank"},
};
enum { RD_DARES = sizeof rush_dares / sizeof *rush_dares, RD_ALL = sizeof rush_traits / sizeof *rush_traits, RD_OWN = 14, RD_OWN_FIRST = 230,
       RD_TRAITS = RD_ALL - RD_OWN };               /* the first ones are the traits everybody can find; the last ones are the Palace's own */
/* The skill or the finishing move behind each of the Palace's own, from RD_OWN_FIRST on. */
static const uint16_t rush_own_skill[RD_OWN] = {429, 599, 437, 711, 434, 687}, rush_own_finisher[RD_OWN] = {0, 0, 0, 0, 0, 0, 491, 492, 493, 494, 495, 496, 497, 498};
static inline const RushDare *rush_dare(unsigned number) {
    for (unsigned i = 0; number && i < RD_DARES; ++i) if (rush_dares[i].number == number) return rush_dares + i;
    return NULL;
}
static inline const RushTrait *rush_trait(unsigned number) {
    for (unsigned i = 0; number && i < RD_ALL; ++i) if (rush_traits[i].number == number) return rush_traits + i;
    return NULL;
}
/* A rule about our own side alone. */
static inline int rush_our_rule(const RushDare *d) { return d->feat == RX_PUPPETS || d->feat == RX_CHAMPION || d->feat == RX_STRANGERS; }
/* The rule in words. team: whom the Palace lends (from 1 on). */
static inline const wchar_t *rush_rule(const RushDare *d, unsigned team) { return d->feat == RX_STRANGERS && team && team <= RUSH_TEAMS ? rush_teams[team - 1].rule : d->rule; }
static inline const wchar_t *rush_dare_way(const RushDare *d, unsigned team) { return d->feat == RX_STRANGERS && team && team <= RUSH_TEAMS ? rush_teams[team - 1].way : d->way; }
/* Who a rule is about, in small letters on the card. */
static inline const wchar_t *rush_side(const RushDare *d) {
    return d->feat == RX_MELT ? L"THE PRIZE ITSELF" : d->feat == RX_RING || d->feat == RX_SLEEPER ? L"THE BATTLEFIELD" : rush_our_rule(d) ? L"YOUR SIDE" : d->both || d->mine ? L"BOTH SIDES" : L"ENEMIES ONLY";
}
static const wchar_t *const rush_rank[RD_RANKS] = {L"DARE", L"ORDEAL", L"NIGHTMARE"};
static const wchar_t *const rush_trait_rank[4] = {L"", L"Minor trait", L"Intermediate trait", L"Legendary trait"};
#endif
