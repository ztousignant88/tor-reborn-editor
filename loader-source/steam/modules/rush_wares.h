/* What Deneb has in her Emporium, and how good a spell is as a reward: numbers of the game's own items. Made by
 * tools/make_wares.py from the lists of the plan (output/rush-mode/plans: deneb-emporium.md, spell-tiers.md). */
#ifndef RUSH_WARES_H
#define RUSH_WARES_H
enum { WA_PACKS = 18, WA_BOOKS = 7, WA_VAULT = 178, WA_TIERS = 3 };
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
/* Weapons and armor that no shop sells, nobody puts on by themselves, and that do nothing the game cannot stand. */
static const uint16_t wa_vault[WA_VAULT] = {
    18, 20, 22, 23, 25, 26, 27, 45, 47, 48, 49, 50, 51, 52, 70, 72, 74, 75, 77, 78,
    79, 80, 82, 83, 84, 85, 103, 105, 107, 108, 109, 111, 112, 130, 132, 133, 134, 135, 136, 138,
    139, 157, 159, 160, 161, 162, 163, 164, 166, 184, 186, 187, 189, 190, 191, 192, 193, 209, 211, 213,
    214, 215, 216, 217, 218, 220, 236, 238, 239, 240, 241, 242, 244, 245, 246, 247, 261, 262, 269, 271,
    272, 277, 278, 280, 281, 282, 292, 299, 300, 301, 302, 311, 328, 330, 332, 334, 335, 336, 337, 339,
    357, 359, 360, 361, 362, 363, 364, 365, 366, 373, 374, 375, 376, 395, 396, 414, 416, 417, 418, 419,
    420, 421, 422, 423, 424, 425, 426, 437, 438, 439, 440, 441, 442, 460, 461, 462, 463, 464, 465, 466,
    467, 468, 469, 470, 471, 472, 473, 474, 475, 476, 477, 478, 479, 480, 481, 482, 483, 484, 485, 486,
    487, 505, 506, 507, 508, 509, 510, 511, 522, 523, 524, 526, 529, 530, 531, 532, 533, 534};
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
#endif
