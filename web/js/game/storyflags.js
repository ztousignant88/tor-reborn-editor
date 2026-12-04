const named = new Map([
  [25,'Almorica Castle visible'], [26,'Golyat visible'], [75,'Almorica Castle captured'], [76,'Golyat captured'],
  [1131,'Shop level (0–15)'], [1149,'Deneb’s shop open'], [1171,'AI control unlocked'], [1172,'Chariot Tarot unlocked'],
  [1174,'World Tarot unlocked (likely)'], [1178,'Ending completed (likely)'], [1699,'Current chapter'],
  [1922,'Used in PSP version · Enemy level adjustment (0–4 = −2 through +2 levels)'],
  [2090,'Used in PSP version · Keep battle-file enemy levels (1 = enabled)'],
  [1972,'Lock unit list and system menu in battle (1 = locked)'], [2086,'Close shop crafting (1 = closed)'],
  [2178,'Union Level'], [2179,'Level Sync enabled (likely)'], [2180,'Chariot Tarot rewind turns'],
  [2182,'Close relic upgrades (1 = closed, likely)'], [2187,'Show Reincarnation help'],
  [2197,'Suppress buff cards (1 = suppressed, likely)'], [1924,'Phorampa opened'], [1819,'Talk 178 read'], [1820,'Talk 179 read'],
  [1115,'Show Episode 1 quest help'], [1860,'Show Episode 2 quest help'], [1861,'Show Episode 3 quest help'], [1862,'Show Episode 4 quest help'],
  [1175,'Menu option A (partly understood)'], [1176,'Menu option B (partly understood)'], [1177,'Menu option C (partly understood)'],
  [1935,'Unit menu setting (partly understood)'], [2186,'Unit menu setting (partly understood)'],
  [1923, "Read “Phorampa Open to Hunting”"],
  [2120, "Read “Ravness Loxaerion Captured”"],
  [2123, "Read “Punkin's Peddlin' Patch”"],
  [2124, "Read “Fortresses Under Siege”"],
  [2125, "Read “Galgastani Sighted at Lhazan”"],
  [2126, "Read “Lord of Coritanae Missing”"],
  [2127, "Read “San Bronsa Ruins Discovered”"],
  [2128, "Read “Iuria's Requiem”"],
  [2129, "Read “Deneb's Emporium”"],
  [2130, "Read “Mysterious Blast on Exeter”"],
  [2131, "Read “Rhamsen Wreck Raised”"],
  [2132, "Read “Traitor in the Resistance?”"],
  [2133, "Read “The Songstress of Omish”"],
  [2134, "Read “Pirates of Qadriga Fortress”"],
  [2135, "Read “The Bandits of Neimrahava”"],
  [2136, "Read “Port Omish, Den of Thieves”"],
  [2137, "Read “The Pirate's Graveyard (first entry)”"],
  [2138, "Read “The Dread Pirate”"],
  [2139, "Read “The Ancient Temples”"],
  [2140, "Read “A Rift in the Dark Knights”"],
  [2141, "Read “The Balmamusa Dead”"],
  [2142, "Read “Iuria's Secret”"],
  [2143, "Read “The King of Brigantys”"],
  [2144, "Read “Rising From the Ashes”"],
  [2145, "Read “A Monument to Peace”"],
]);
for (const [i,chapter] of ['1','2 Chaos','2 Law','3 Neutral','3 Chaos','3 Law'].entries()) {
  named.set(1150+i,'Chapter '+chapter+' progress');
  named.set([1158,1159,1160,1162,1163,1164][i],'Chapter '+chapter+' finished');
  named.set(2189+i,'Chapter '+chapter+' feature switch (purpose unresolved)');
}
named.set(1157,'Chapter 4 progress'); named.set(1167,'Chapter 4 finished');
const laterBattles = [198,199,200,201,202,204,206,205,203,207,208,209,210,229,230,231,232,233,234,235,236,null,238,239,240];
const ranges = [
  [1,49,0,'World map location shown'], [51,99,50,'World map location captured (0 red, 1 blue)'],
  [101,159,100,'World map road shown'],[161,191,160,'Area map shown'],[201,251,200,'Area map location shown'],
  [261,311,260,'Area location state (0 hidden, 1 open, 2 cleared)'],[471,520,470,'Character in party (1 guest, 2 joined)'],
  [521,570,520,'Character fate (0 joined, 3 dead, 4 left)'],[571,730,570,'Warren Report People text version (15 dead)'],
  [731,940,730,'Current Affairs entry available'],[941,1130,940,'Talk entry available'],
  [1380,1634,1379,'Story scene seen'],[1702,1801,1701,'Title earned'],
];
export function knownFlag(id) {
  if (named.has(id)) return named.get(id);
  if (id >= 1179 && id <= 1353 && ![1206,1247,1248].includes(id)) return 'Battle '+(id === 1318 ? 141 : id-1178)+' won';
  const stage = laterBattles[id-1354];
  if (stage) return 'Battle '+stage+' won';
  const range = ranges.find(([lo,hi])=>id>=lo && id<=hi);
  return range ? range[3]+' #'+(id-range[2]) : null;
}
export function flagLabel(id) { return knownFlag(id) ?? 'Global flag '+id; }
export function flagOptions(model) {
  const options = [];
  for (let id=1; id<model.flagTable.count; id++) {
    const name=knownFlag(id);
    if (!name) continue;
    try { model.flagMax(id); } catch { continue; }
    options.push({id,name});
  }
  return options;
}

