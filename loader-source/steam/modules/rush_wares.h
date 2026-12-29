/* What Deneb has in her Emporium, and how good a spell is as a reward: numbers of the game's own items. Made by
 * tools/make_wares.py from the lists of the plan (output/rush-mode/plans: deneb-emporium.md, spell-tiers.md). */
#ifndef RUSH_WARES_H
#define RUSH_WARES_H
enum { WA_PACKS = 18, WA_BOOKS = 7, WA_TIERS = 3 };
enum { WA_GOLD_ARMS, WA_GOLD_CLOTHES, WA_BLUE_ARMS, WA_BLUE_CLOTHES, WA_GENERALS, WA_RINGS, WA_CHOKERS, WA_WINGS, WA_EARRINGS, WA_CREST, WA_GEAR };
/* A pack of recipe books: the colour of its card, its name, its books. */
typedef struct { uint8_t colour; uint16_t book[WA_BOOKS]; const wchar_t *name; } WaPack;
static const WaPack wa_pack[WA_PACKS] = {
    {0, {1549, 1570, 1594, 1596}, L"First Weapons"},
    {0, {1581, 1590, 1597}, L"First Armor and Rings"},
    {0, {1598, 1599}, L"Medicine"},
    {0, {1572}, L"Blowguns"},
    {0, {1567, 1568, 1569}, L"Books and Instruments"},
    {1, {1550, 1571}, L"Better Weapons"},
    {1, {1582, 1591}, L"Better Armor and Rings"},
    {1, {1577, 1578}, L"Guns"},
    {1, {1595, 1592}, L"Gems and Chokers"},
    {2, {1551, 1552}, L"Claws"},
    {2, {1553, 1554, 1555, 1556}, L"Swords and Daggers"},
    {2, {1557, 1558, 1559, 1560}, L"Axes, Spears and Hammers"},
    {2, {1561, 1562, 1563}, L"Katana"},
    {2, {1564, 1565, 1566}, L"Staves and Whips"},
    {2, {1573, 1574, 1575, 1576}, L"Bows and Crossbows"},
    {2, {1583, 1584, 1585, 1586, 1587, 1588, 1589}, L"Shields and Armor"},
    {2, {1593}, L"Earrings"},
    {2, {1600}, L"Secrets of the Master"},
};
/* Weapons and armor for her blue and golden cards; none of them does what the game cannot stand. Gold: legendaries, clearly better than every
 * ordinary piece of their kind. Blue: the ones that are not, and ordinary ones from level 45 on. Generals: the arms of the Twelve
 * Heavenly Generals, for the lucky golden card (output/rush-mode/deneb-gear-plan.md). Then the accessories (the user, 28 December 2026): rings in
 * their better form with the two against lava and ice, and chokers, for green; the rings of floating, flying and teleporting for blue; one earring
 * for every kind of weapon and the Crest of Fire for gold. */
static const uint16_t wa_gold_weapons[] = {
    25, 26, 27, 47, 48, 50, 51, 52, 75, 78, 79, 80, 82, 83, 84, 85, 109, 111, 112, 133,
    134, 135, 136, 138, 139, 160, 161, 163, 164, 166, 187, 189, 190, 192, 193, 218, 220, 242, 244, 245,
    246, 247, 262, 269, 271, 272, 277, 280, 281, 282, 292, 299, 300, 301, 302, 311, 335, 336, 337, 339,
    360, 361, 362, 363, 364, 365, 366, 373, 374, 375, 376};
static const uint16_t wa_gold_armor[] = {
    423, 424, 425, 426, 437, 440, 441, 442, 475, 476, 483, 484, 485, 486, 487, 506, 509, 510, 511, 531,
    532, 534};
static const uint16_t wa_blue_weapons[] = {
    17, 18, 19, 20, 21, 22, 23, 44, 45, 46, 70, 71, 72, 73, 74, 102, 103, 104, 105, 106,
    107, 108, 129, 130, 131, 132, 156, 157, 158, 159, 162, 183, 184, 185, 186, 191, 209, 210, 211, 212,
    213, 214, 215, 216, 217, 236, 237, 238, 239, 240, 241, 260, 261, 263, 264, 265, 266, 267, 268, 278,
    279, 297, 298, 330, 331, 332, 333, 334, 356, 357, 358, 359, 371, 372};
static const uint16_t wa_blue_armor[] = {
    395, 396, 413, 414, 415, 416, 417, 418, 419, 420, 421, 422, 438, 439, 459, 460, 461, 462, 463, 464,
    465, 466, 467, 468, 469, 470, 471, 472, 473, 474, 477, 478, 479, 480, 481, 482, 502, 503, 504, 505,
    507, 508, 522, 523, 524, 526, 529, 530, 533};
static const uint16_t wa_generals[] = {
    24, 49, 77, 110, 137, 165, 188, 219, 243, 270, 312, 338};
static const uint16_t wa_rings[] = {
    538, 540, 542, 544, 546, 548, 550, 552, 554, 556, 558, 587, 588};
static const uint16_t wa_chokers[] = {
    576, 577, 578, 579, 580, 581, 582, 583};
static const uint16_t wa_wings[] = {
    584, 585, 586};
static const uint16_t wa_earrings[] = {
    559, 560, 561, 562, 563, 564, 565, 566, 567, 568, 569, 570, 571, 572, 573, 574, 575};
static const uint16_t wa_crest[] = {
    590};
static const struct { const uint16_t *item; unsigned n; } wa_gear[WA_GEAR] = {
    {wa_gold_weapons, sizeof wa_gold_weapons / 2}, {wa_gold_armor, sizeof wa_gold_armor / 2}, {wa_blue_weapons, sizeof wa_blue_weapons / 2}, {wa_blue_armor, sizeof wa_blue_armor / 2}, {wa_generals, sizeof wa_generals / 2}, {wa_rings, sizeof wa_rings / 2}, {wa_chokers, sizeof wa_chokers / 2}, {wa_wings, sizeof wa_wings / 2}, {wa_earrings, sizeof wa_earrings / 2}, {wa_crest, sizeof wa_crest / 2}};
/* Spells worth a reward, tier I, II and III. The ones that are not here never are one. */
static const uint16_t wa_spell_1[] = {
    1153, 1156, 1157, 1171, 1174, 1175, 1189, 1192, 1193, 1207, 1210, 1211, 1225, 1228, 1229, 1243, 1246, 1247, 1261, 1264,
    1265, 1277, 1292, 1301, 1304, 1305, 1353, 1366, 1372, 1373, 1379, 1381, 1383, 1385, 1387, 1389, 1395, 1401, 1402, 1403,
    1405, 1408, 1409, 1410, 1411, 1602};
static const uint16_t wa_spell_2[] = {
    1154, 1161, 1172, 1179, 1186, 1190, 1197, 1208, 1215, 1226, 1233, 1244, 1251, 1262, 1269, 1295, 1297, 1302, 1309, 1331,
    1333, 1335, 1337, 1339, 1341, 1343, 1345, 1350, 1354, 1355, 1367, 1374, 1404, 1407, 1412};
static const uint16_t wa_spell_3[] = {
    1158, 1159, 1160, 1162, 1176, 1177, 1178, 1180, 1194, 1195, 1196, 1198, 1212, 1213, 1214, 1216, 1230, 1231, 1232, 1234,
    1248, 1249, 1250, 1252, 1266, 1267, 1268, 1270, 1296, 1306, 1307, 1308, 1310, 1317, 1332, 1334, 1336, 1338, 1340, 1342,
    1344, 1346, 1380, 1382, 1384, 1386, 1388, 1390, 1406, 1413};
static const struct { const uint16_t *item; unsigned n; } wa_spell[WA_TIERS + 1] = {
    {NULL, 0}, {wa_spell_1, sizeof wa_spell_1 / 2}, {wa_spell_2, sizeof wa_spell_2 / 2}, {wa_spell_3, sizeof wa_spell_3 / 2}};
/* The lower end of tier III, by their power: under Deneb's blue cards. What is left is for gold. */
static const uint16_t wa_fine[] = {
    1158, 1159, 1176, 1177, 1194, 1195, 1212, 1213, 1230, 1231, 1248, 1249, 1266, 1267, 1306, 1307};
#endif
