// Integrated mods > PSP Random Battles: settings for the Steam loader module
// modules/random_encounters.c, plus the list of the 22 random battles with
// their bonus objectives (battle data stage +0x30..+0x39) and unit files.
import {createPicker} from '../ui/picker.js';
import {ConditionsData} from '../game/battleconditions.js';
import {RANDOM_BATTLES, CARD_CONDITION, HIDDEN_CONDITIONS, randomBattleDefaults, restoredAndEmpty} from '../game/randombattles.js';
import {view} from '../lib/pakd.js';

const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'}[c]));

const SWITCHES = {
  enemySkills: ['Give enemies skills', 'Enemies whose unit file names no skills get a skill set Reborn gives the same class in its party-scaled battles (Phorampa, Pirate’s Graveyard), so auto equipment picks matching weapons. Skills you set in the unit file are kept.'],
  enemyElements: ['Give enemies elements', 'In restored random battles, enemies without an element get one based on the affinities of their class in Reborn. Enemies keep any element you set in the unit file.'],
  retreat: ['Allow Retreat', 'Random battles can be left with Retreat, as on the PSP.'],
  pspBattles: ['Restore the four empty PSP battles', 'Reborn left four of the PSP’s random battles empty: Mount Weobry, Neimrahava Wood, the Templars on the Vanessan Way and the Kraken on the Leupha Coast. The mod fills them in from the PSP when the game starts.'],
};

export function renderRandomBattles(detail, mods, ed, onChange) {
  const info = mods.info;
  const readOnly = !mods.supported || !info.randomEncountersVersion || !info.expandedBattlesSupported || !!ed.ctx.readOnly?.();
  const value = mods.value;
  if (!value.randomEncounterValues) value.randomEncounterValues = randomBattleDefaults();
  for (const [key, initial] of Object.entries(randomBattleDefaults())) value.randomEncounterValues[key] ??= initial;
  const r = value.randomEncounterValues;
  const tables = ed.ctx.tables?.();
  const texts = tables?.texts;
  const links = ed.ctx.randomBattles;
  let data = null, dataError = '';
  try { data = new ConditionsData(ed.dat); } catch (e) { dataError = e.message; }
  const placeName = (n) => tables?.text?.(`STRONGHOLD_LC_STRONGHOLD_${String(n).padStart(3, '0')}_NAME`) || `Place ${n}`;
  const conditionName = (id) => { try { return data ? data.conditionText(id, texts) : `Objective ${id}`; } catch { return `Objective ${id}`; } };
  const rewardName = (id) => { try { return data ? data.rewardText(id, tables) : `Reward ${id}`; } catch { return `Reward ${id}`; } };
  const cardsOff = !!value.disableBuffCardSpawns;
  if (!Array.isArray(r.bonusExtra)) r.bonusExtra = [];
  // The default objectives as the loader uses them: with buff cards off each
  // "Obtain a buff card." becomes the fallback (dropped if it is listed).
  const listed = [[r.bonusCondition, r.bonusReward], ...r.bonusExtra];
  const effective = (() => {
    if (!cardsOff || r.fallbackCondition === CARD_CONDITION) return {list: listed, swapped: false};
    let has = listed.some(([c, w]) => c === r.fallbackCondition && w === r.fallbackReward), swapped = false;
    const list = [];
    for (const [c, w] of listed) {
      if (c !== CARD_CONDITION) { list.push([c, w]); continue; }
      swapped = true;
      if (!has) { list.push([r.fallbackCondition, r.fallbackReward]); has = true; }
    }
    return {list, swapped};
  })();
  const shownCount = Math.min(r.bonusShown, effective.list.length);
  const usesFallback = effective.swapped;
  const duplicate = new Set(listed.map(([c, w]) => `${c}:${w}`)).size !== listed.length;
  const MAX_OBJECTIVES = 10;

  // A battle's own bonus objectives, across the five chapter pools.
  const ownBonuses = (battle) => {
    if (!data) return null;
    let row;
    try { row = data.stage(battle.stage); } catch { return null; }
    const pools = Array.from({length: 5}, (_, i) => view(row).getUint16(0x30 + i * 2, true));
    if (pools.every((id) => !id)) return {own: false, entries: [], restoredEmpty: restoredAndEmpty(battle.stage, row)};
    const entries = new Map();
    let shown = 0;
    for (const id of new Set(pools)) {
      try {
        const pool = data.pool(id);
        shown = Math.max(shown, pool.draw);
        for (const pair of pool.pairs) {
          const {condition, reward} = data.pair(pair);
          entries.set(`${condition}:${reward}`, {condition, reward});
        }
      } catch { /* an invalid pool shows as no objectives */ }
    }
    return {own: true, shown, entries: [...entries.values()], restoredEmpty: restoredAndEmpty(battle.stage, row)};
  };

  const objectiveText = (battle) => {
    const own = ownBonuses(battle);
    if (!own) return {html: '<span class="muted">Battle data not loaded</span>'};
    if (!own.own) {
      if (!r.bonusObjectives) return {html: '<span class="muted">None</span>'};
      const text = effective.list.map(([c, w]) => `${esc(conditionName(c))} → ${esc(rewardName(w))}`);
      return {html: `<span class="muted">Mod default:</span> ${text.join('<br>')}`
        + (effective.list.length > shownCount ? `<br><span class="muted">${shownCount} of ${effective.list.length} shown per battle</span>` : '')};
    }
    if (!own.shown || !own.entries.length) return {html: '<span class="muted">Turned off for this battle (0 objectives shown)</span>'};
    const card = cardsOff && own.entries.some((entry) => entry.condition === CARD_CONDITION);
    return {
      html: `${own.entries.map((entry) => `${esc(conditionName(entry.condition))} → ${esc(rewardName(entry.reward))}`).join('<br>')}`
        + (own.entries.length > own.shown ? `<br><span class="muted">${own.shown} of ${own.entries.length} shown per battle</span>` : '')
        + (card ? '<br><span class="random-battle-warn">Buff cards are off, so “Obtain a buff card.” can’t be completed here.</span>' : ''),
    };
  };

  const check = (key, label, about, checked, extra = '') =>
    `<label class="menu-mod-option"><input type="checkbox" data-re="${key}" ${checked ? 'checked' : ''} ${readOnly ? 'disabled' : ''}><span><b>${esc(label)}</b><small>${esc(about)}${extra}</small></span></label>`;
  const number = (key, label, low, high) =>
    `<label class="random-battle-number">${esc(label)} <input type="number" data-re-number="${key}" min="${low}" max="${high}" step="1" value="${r[key]}" ${readOnly ? 'disabled' : ''}></label>`;

  const rows = [];
  for (const battle of RANDOM_BATTLES) {
    const first = RANDOM_BATTLES.find((b) => b.place === battle.place) === battle;
    const span = RANDOM_BATTLES.filter((b) => b.place === battle.place).length;
    const placeCell = first
      ? `<td rowspan="${span}" class="random-battle-place-cell"><label class="random-battle-place"><input type="checkbox" data-re-place="${battle.place}" ${r.places.includes(battle.place) ? 'checked' : ''} ${readOnly ? 'disabled' : ''}> ${esc(placeName(battle.place))}</label></td>`
      : '';
    const notes = [];
    if (battle.restored) notes.push(r.pspBattles ? 'Restored from the PSP by this mod.' : 'Off: needs “Restore the four empty PSP battles”.');
    if (battle.rule) notes.push(battle.rule);
    const objectives = objectiveText(battle);
    const has = !!links?.has(battle.file);
    rows.push(`<tr>${placeCell}<td class="random-battle-stage">Stage ${battle.stage}<br><span class="muted">${esc(battle.file)}</span>${notes.map((n) => `<br><small class="muted">${esc(n)}</small>`).join('')}</td>`
      + `<td>${r.pspChance ? `${battle.chance}%` : `${r.chance}%`}</td><td>${objectives.html}</td>`
      + `<td class="random-battle-actions">${has ? `<button type="button" data-re-bonus="${battle.stage}" data-file="${esc(battle.file)}" ${ed.ctx.readOnly?.() ? 'disabled' : ''}>Bonus objectives…</button><button type="button" class="ghost" data-re-open="${esc(battle.file)}">Enemies</button>` : '<span class="muted">Unit file not loaded</span>'}</td></tr>`);
  }

  detail.innerHTML = `<div class="data-head"><div><h1>PSP Random Battles</h1><div class="meta">Integrated mods · ${info.project ? 'saved with this project' : 'game settings'} · requires Steam 1.0.8</div>
    <p class="mod-summary">On the PSP, arriving at certain places on the world map could start a random battle. Reborn kept those battles and their rules but removed the roll. This mod rolls them again with the PSP’s rules: a place rolls once the story has opened it, and only its first battle that passes its conditions is rolled.</p></div></div>
    <div class="mod-details random-battles">
    ${!mods.supported || !info.randomEncountersVersion ? '<p class="hint warn">Restart the editor server to use this mod.</p>' : !info.expandedBattlesSupported ? '<p class="hint warn">PSP Random Battles requires Steam 1.0.8.0.</p>' : ''}
    ${mods.saved?.error ? `<p class="hint warn">${esc(mods.saved.error)}</p>` : ''}
    ${check('enabled', 'Enable PSP random battles', 'Adds the [RandomEncounters] section to menu-mods.ini and the random battle module to the game’s loader.', !!value.randomEncounters)}
    <h3>Chance</h3>
    <label class="random-battle-radio"><input type="radio" name="re-chance" value="psp" ${r.pspChance ? 'checked' : ''} ${readOnly ? 'disabled' : ''}> The PSP’s chance for each battle (15–25%)</label>
    <label class="random-battle-radio"><input type="radio" name="re-chance" value="fixed" ${r.pspChance ? '' : 'checked'} ${readOnly ? 'disabled' : ''}> The same chance everywhere</label>
    ${r.pspChance ? '' : number('chance', 'Chance (%)', 0, 100)}
    <h3>When to roll</h3>
    <label class="random-battle-radio"><input type="radio" name="re-timing" value="every" ${r.smartEncounters ? '' : 'checked'} ${readOnly ? 'disabled' : ''}> At every place the party stops on the way, as on the PSP</label>
    <label class="random-battle-radio"><input type="radio" name="re-timing" value="smart" ${r.smartEncounters ? 'checked' : ''} ${readOnly ? 'disabled' : ''}> Only at the place you clicked (Smart Encounters)</label>
    <p class="muted">${r.smartEncounters ? 'Places passed on the way never start a battle, and neither does walking to a town. Arriving at the place you clicked rolls the chance above; use the same chance everywhere at 100% to always get a battle there.' : 'Each battle place the party passes through rolls the chance, so a long walk can be stopped part way.'}</p>
    <h3>Battles</h3>
    <p class="muted">Untick a place to turn its random battles off. Vanessan Way and Leupha Coast each have a normal battle and a late-story battle that replaces it.</p>
    ${dataError ? `<p class="hint warn">${esc(dataError)}</p>` : ''}
    <table class="hiring-table random-battle-table"><thead><tr><th scope="col">Place</th><th scope="col">Battle</th><th scope="col">Chance</th><th scope="col">Bonus objectives</th><th scope="col"></th></tr></thead><tbody>${rows.join('')}</tbody></table>
    <p class="muted">Bonus objectives set for a battle are battle data edits: the main Save button writes them. A battle with none of its own gets the mod’s default objective below. To give one battle no bonus objective, keep at least one candidate in its list and set “Objectives shown” to 0. An empty list counts as none of its own.</p>
    <h3>Enemies</h3>
    ${check('partyLevel', 'Scale enemy levels to the party', 'Enemies use the party’s level, as in Reborn’s training battles. Off: the battle’s own levels (a fixed 5 in Reborn’s data).', r.partyLevel)}
    ${r.partyLevel ? number('levelBonus', 'Levels above the party', -10, 10) : ''}
    ${Object.entries(SWITCHES).map(([key, [label, about]]) => check(key, label, about, r[key])).join('')}
    <h3>Default bonus objectives</h3>
    ${check('bonusObjectives', 'Give random battles bonus objectives', 'Used by battles that have no bonus objectives of their own. The default is Phorampa’s: “Obtain a buff card.” for Bronze Oberyth ×30, every time.', r.bonusObjectives)}
    <div class="random-battle-bonus" ${r.bonusObjectives ? '' : 'hidden'}>
      <div class="random-battle-pick random-battle-pick-row"><span>Objective</span><span data-re-pick="bonusCondition"></span><span>Reward</span><span data-re-pick="bonusReward"></span><span></span></div>
      ${r.bonusExtra.map((_, i) => `<div class="random-battle-pick random-battle-pick-row"><span>Objective</span><span data-re-extra="${i}" data-part="0"></span><span>Reward</span><span data-re-extra="${i}" data-part="1"></span><button type="button" class="ghost" data-re-remove="${i}" aria-label="Remove objective ${i + 2}" ${readOnly ? 'disabled' : ''}>Remove</button></div>`).join('')}
      <p><button type="button" data-re-add ${readOnly || listed.length >= MAX_OBJECTIVES ? 'disabled' : ''}>Add bonus objective</button> <span class="muted">${listed.length} of ${MAX_OBJECTIVES}</span></p>
      ${listed.length > 1 ? number('bonusShown', 'Objectives shown per battle', 1, Math.min(3, listed.length)) + '<p class="muted">Each battle shows this many, picked from the list by the game. Reborn’s own battles show 1 to 3.</p>' : ''}
      ${duplicate ? '<p class="hint warn">The same objective and reward is listed twice. Change or remove one before saving.</p>' : ''}
      <p class="muted">When buff cards are off (Menu controls › Disable battlefield card spawns), each “Obtain a buff card.” in the list is replaced with this objective (or dropped if it is already listed):</p>
      <div class="random-battle-pick"><span>Objective</span><span data-re-pick="fallbackCondition"></span><span>Reward</span><span data-re-pick="fallbackReward"></span></div>
      ${usesFallback ? '<p class="hint">Buff card spawns are off in this project, so the card objective is replaced with this one.</p>' : ''}
      ${cardsOff && r.fallbackCondition === CARD_CONDITION && listed.some(([c]) => c === CARD_CONDITION) ? '<p class="hint warn">Buff cards are off, but this objective is “Obtain a buff card.” too, which can’t be completed.</p>' : ''}
      <p class="muted">A reward that is always given shares Reborn’s own objective where one exists. Others get their own objective slot, so a first-completion reward is tracked for random battles alone.</p>
    </div>
    <p class="hint">${mods.dirtyIn('random-battles') ? 'Unsaved choices. Use the main Save button.' : 'Choices are saved.'} ${info.project ? 'Save these choices with the project, then apply it for the next game launch.' : 'Save these choices with the game closed, then restart it.'}</p>
    </div>`;

  const commit = (keepDetail) => { if (!ed.ctx.readOnly?.()) onChange(keepDetail ? {keepDetail: true} : undefined); };
  for (const input of detail.querySelectorAll('[data-re]')) input.onchange = () => {
    if (readOnly) return;
    const key = input.dataset.re;
    if (key === 'enabled') value.randomEncounters = input.checked;
    else r[key] = input.checked;
    commit();
  };
  for (const input of detail.querySelectorAll('input[name="re-chance"]')) input.onchange = () => {
    if (readOnly) return;
    r.pspChance = input.value === 'psp';
    commit();
  };
  for (const input of detail.querySelectorAll('[data-re-number]')) {
    const key = input.dataset.reNumber, low = Number(input.min), high = Number(input.max);
    input.oninput = () => {
      if (readOnly || !Number.isInteger(input.valueAsNumber)) return;
      r[key] = Math.min(high, Math.max(low, input.valueAsNumber));
      commit(true);
    };
    // Leaving the field redraws the page, so the battles table shows the new value.
    input.onchange = () => { input.value = String(r[key]); commit(); };
  }
  for (const input of detail.querySelectorAll('input[name="re-timing"]')) input.onchange = () => {
    if (readOnly) return;
    r.smartEncounters = input.value === 'smart';
    commit();
  };
  const add = detail.querySelector('[data-re-add]');
  if (add) add.onclick = () => {
    if (readOnly || listed.length >= MAX_OBJECTIVES) return;
    const used = new Set(listed.map(([c, w]) => `${c}:${w}`));
    const pick = [[3, 80], [2, 80], ...Array.from({length: 255}, (_, i) => [i + 1, r.bonusReward])]
      .find(([c, w]) => !used.has(`${c}:${w}`) && !HIDDEN_CONDITIONS.includes(c));
    r.bonusExtra = [...r.bonusExtra, pick ?? [3, 80]];
    commit();
  };
  for (const button of detail.querySelectorAll('[data-re-remove]')) button.onclick = () => {
    if (readOnly) return;
    const index = Number(button.dataset.reRemove);
    r.bonusExtra = r.bonusExtra.filter((_, i) => i !== index);
    r.bonusShown = Math.max(1, Math.min(r.bonusShown, 3, r.bonusExtra.length + 1));
    commit();
  };
  for (const input of detail.querySelectorAll('[data-re-place]')) input.onchange = () => {
    if (readOnly) return;
    const place = Number(input.dataset.rePlace);
    const chosen = new Set(r.places);
    if (input.checked) chosen.add(place); else chosen.delete(place);
    r.places = [...new Set(RANDOM_BATTLES.map((b) => b.place))].filter((p) => chosen.has(p));
    commit();
  };
  if (data) {
    const conditionOptions = Array.from({length: data.tables[69].count - 1}, (_, i) => i + 1)
      .filter((id) => !HIDDEN_CONDITIONS.includes(id)).map((id) => ({id, name: conditionName(id)}));
    const rewardOptions = Array.from({length: data.tables[70].count - 1}, (_, i) => i + 1)
      .map((id) => ({id, name: rewardName(id)}));
    for (const host of detail.querySelectorAll('[data-re-pick]')) {
      const key = host.dataset.rePick;
      const picker = createPicker({
        options: key.endsWith('Condition') ? conditionOptions : rewardOptions, value: r[key], allowRaw: false,
        onChange: (id) => { if (readOnly) return; r[key] = Number(id); commit(); },
      });
      picker.disabled = readOnly;
      picker.setAttribute('aria-label', {bonusCondition: 'Default bonus objective', bonusReward: 'Default bonus reward',
        fallbackCondition: 'Fallback bonus objective', fallbackReward: 'Fallback bonus reward'}[key]);
      host.append(picker);
    }
    for (const host of detail.querySelectorAll('[data-re-extra]')) {
      const index = Number(host.dataset.reExtra), part = Number(host.dataset.part);
      const picker = createPicker({
        options: part ? rewardOptions : conditionOptions, value: r.bonusExtra[index][part], allowRaw: false,
        onChange: (id) => {
          if (readOnly) return;
          r.bonusExtra = r.bonusExtra.map((entry, i) => i === index ? (part ? [entry[0], Number(id)] : [Number(id), entry[1]]) : entry);
          commit();
        },
      });
      picker.disabled = readOnly;
      picker.setAttribute('aria-label', `Bonus ${part ? 'reward' : 'objective'} ${index + 2}`);
      host.append(picker);
    }
  }
  for (const button of detail.querySelectorAll('[data-re-bonus]')) button.onclick = async () => {
    try {
      await links.conditions(button.dataset.file, Number(button.dataset.reBonus));
      renderRandomBattles(detail, mods, ed, onChange);
    } catch (e) { ed.ctx.toast?.(`Bonus objectives: ${e.message}`, true); }
  };
  for (const button of detail.querySelectorAll('[data-re-open]')) button.onclick = async () => {
    try { await links.open(button.dataset.reOpen); } catch (e) { ed.ctx.toast?.(`Random battle: ${e.message}`, true); }
  };
}
