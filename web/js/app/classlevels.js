export const classExperienceTitle = 'Tactics Ogre Class Experience Mod';
export const classExperienceDefaults = () => ({
  classLevels: false, classXpRate: 15, classXpCatchUpRate: null,
  classLevelsActiveAtCharLevel: false,
  classCharmAmounts: [100, 200, 400, 800, 1600],
  enemyTrainingTier: 2,
  enemySkillRules: Array(1023).fill(0),
  enemyClassMinimums: Array.from({length:255}, (_, index) => {
    const id = index + 1;
    if ([1,2,3,4,5,22].includes(id) || (id >= 27 && id <= 43)) return 1;
    if ([6,7,8,9,10,11,12,14,15,19,20,21].includes(id)) return 3;
    return id === 13 || id === 16 ? 6 : 0;
  }),
  enemyClassLevels: false, enemyClassRatings: [1, 6, 2, 6, 4, 6, 6, 6, 7, 8],
  enemyClassCounts: [1, 2, 2, 3, 4, 5, 6, 8, 12],
  enemyClassPercents: [30, 40, 50, 60, 65, 70, 80, 90, 95],
});

const chapters = ['Chapter 1', 'Chapter 2', 'Chapter 3', 'Chapter 4', 'Epilogue / CODA'];
const numerals = ['I', 'II', 'III', 'IV', 'V'];
const defaults = classExperienceDefaults();

export function classExperienceChanged(value, saved) {
  return Object.keys(defaults).some(key => JSON.stringify(value[key]) !== JSON.stringify(saved[key]));
}

const reset = (key, label) =>
  `<button type="button" class="ghost" data-cx-reset="${key}" aria-label="Restore default ${label}">Reset</button>`;

function number(key, label, min, max, index = '', attributes = '') {
  return `<input type="number" required step="1" min="${min}" max="${max}" data-cx-field="${key}"
    data-index="${index}" aria-label="${label}" ${attributes}>`;
}

function ratingRows() {
  return chapters.map((chapter, row) =>
    `<tr><th scope="row">${chapter}</th>${['fixed', 'scaled'].map((mode, col) => {
      const i = 2 * row + col;
      return `<td>${number('enemyClassRatings', chapter + ', ' + mode, 0, 10, i, 'data-enemy-rating="' + i + '"')}</td>`;
    }).join('')}</tr>`).join('');
}

function progressionRows() {
  return defaults.enemyClassCounts.map((_, i) => `<tr>
    <th scope="row">${i + 1}</th>
    <td>${number('enemyClassCounts', 'Rating ' + (i + 1) + ', extra classes', 0, 58, i)}</td>
    <td>${number('enemyClassPercents', 'Rating ' + (i + 1) + ', class level percentage', 1, 100, i)}</td>
    <td><output data-cx-example="${i}"></output></td>
  </tr>`).join('');
}

export function renderClassLevels(detail, mods, ed, onChange) {
  const value = mods.value;
  const reason = !mods.info.project ? 'Open a project to edit class experience.'
    : !mods.supported || !(mods.info.classLevelsVersion >= 2) ? 'Restart the editor server to load the class experience controls.'
    : !mods.info.expandedBattlesSupported ? 'Class experience requires Steam 1.0.8.0.'
    : ed.ctx.readOnly?.() ? 'This project is read-only.'
    : mods.saved?.error ? 'Resolve the project settings error before editing class experience.'
    : '';
  detail.innerHTML = `
    <div class="data-head cx-head">
      <div><h1>${classExperienceTitle}</h1>
        <div class="meta">${reason || 'Save the project, then apply it before launching the game.'}</div>
      </div>
      <label class="cx-enable"><input type="checkbox" data-class-levels data-cx-toggle="classLevels"> Enable mod</label>
    </div>
    <div class="mod-details cx-page">
      <fieldset data-cx-main>
        <section class="cx-section">
          <div class="cx-heading"><h2>Class EXP growth</h2>${reset('rates', 'growth rates')}</div>
          <p>Units earn EXP in their current class. Class level cannot exceed character level, Union Level or level 50. Stats still use character level.</p>
          <div class="cx-rates">
            <div>
              <label class="cx-rate">Class EXP from battles <span>${number('classXpRate', 'Battle EXP rate (%)', 0, 1000, '', 'data-class-xp-rate')} %</span></label>
              <p>Use 0–1,000%. At 100%, class EXP matches the unit’s share.</p>
            </div>
            <div>
              <label class="cx-rate">At Union Level <span>${number('classXpCatchUpRate', 'Class EXP rate at Union Level (%)', 0, 1000)} %</span></label>
              <label class="cx-check"><input type="checkbox" data-cx-linked> Use the battle rate</label>
            </div>
          </div>
          <output class="cx-preview" data-cx-preview aria-live="polite"></output>
          <p>Characters at Union Level can still earn class EXP until their class catches up.</p>
          <label class="cx-check"><input type="checkbox" data-class-active data-cx-toggle="classLevelsActiveAtCharLevel">
            Use character level for active-class skill access</label>
          <p>When enabled, the current class grants skills up to the character’s level. Only skills earned through class levels carry over after a class change; weapon skills always do. Skills learned before class levels are removed when a save loads.</p>
        </section>

        <section class="cx-section">
          <div class="cx-heading"><h2>Class EXP Charms</h2>${reset('charms', 'charm awards')}</div>
          <p>Set the EXP each charm grants to the current class. Battle rates do not change these amounts. Each charm accepts 1–65,535 EXP.</p>
          <div class="cx-charms">${numerals.map((tier, i) =>
            `<label>Charm ${tier}${number('classCharmAmounts', 'Class EXP Charm ' + tier, 1, 65535, i)}</label>`).join('')}
          </div>
        </section>

        <section class="cx-section">
          <div class="cx-heading"><h2>Enemy class levels</h2></div>
          <label class="cx-check"><input type="checkbox" data-enemy-classes data-cx-toggle="enemyClassLevels">
            Fill empty enemy skill slots using class levels</label>
          <p>Enemies keep their equipped skills. Available slots draw from eligible classes, up to ${value.expandedLoadout ? 'eight slots with Expand Skill & Spell Slots' : 'four slots'}. Each battle rolls a mix of Action, Auto and Special skills suited to equipment and spells. Augment follows damaging spells. Resist and Lore are fallback choices. Only the current class determines spell access.</p>
          <fieldset data-cx-enemies>
            <div ${mods.info.classLevelsVersion >= 5 ? '' : 'hidden'}>
              <label class="cx-rate">Training battle tier ${number('enemyTrainingTier', 'Training battle tier', 0, 10)}</label>
              <p>Applies across all chapters. Tier 0 draws skills from the current class only. WORLD rematches use the chapter’s scaled rating.</p>
            </div>
            <div class="cx-heading"><h3>Chapter ratings</h3>${reset('chapters', 'chapter ratings')}</div>
            <p>Use ratings from 0 to 10. Scaled battles set enemy levels from the party. Each chapter’s routes share the same settings. In the Battle Editor, set a battle rating or select an enemy and set its rating under Identity. A unit rating takes priority over the battle rating.</p>
            <table aria-label="Enemy class ratings by chapter">
              <thead><tr><th scope="col">Story progress</th><th scope="col">Fixed level</th><th scope="col">Scaled</th></tr></thead>
              <tbody>${ratingRows()}</tbody>
            </table>
            <details class="cx-tiers">
              <summary>Customize ratings 1–9</summary>
              <div class="cx-heading"><h3>Additional classes</h3>${reset('tiers', 'rating progression')}</div>
              <p>Choose up to 58 extra classes and set their levels to 1–100% of the enemy’s level. Levels round up. Each enemy draws only from its eligible classes.</p>
              <table aria-label="Enemy class progression">
                <thead><tr><th scope="col">Rating</th><th scope="col">Extra classes</th><th scope="col">Level (%)</th><th scope="col">At Lv. 20</th></tr></thead>
                <tbody>${progressionRows()}</tbody>
              </table>
            </details>
            <details class="cx-pool" ${mods.info.classLevelsVersion >= 3 ? '' : 'hidden'}>
              <summary>Class availability</summary>
              <div class="cx-heading"><h3>Minimum enemy ratings</h3>${reset('pool','class availability')}</div>
              <p>Enemies can draw only from classes allowed by their template, including edited class selections. Set a minimum rating to include a class. Excluded classes can still be assigned as the starting class.</p>
              <p>Templars follow the matching human thresholds. Rogue requires Rogue Reborn. Added classes start excluded and need a working class selection and skill list.</p>
              <label class="cx-search">Find a class <input type="search" data-cx-search placeholder="Name or ID"></label>
              <div class="cx-pool-scroll">
                <table aria-label="Class availability"><thead><tr><th scope="col">Class</th><th scope="col">Minimum rating</th></tr></thead><tbody data-cx-pool></tbody></table>
                <p data-cx-empty hidden>No matching classes.</p>
              </div>
            </details>
            <p>Rating 0 uses only the current class. Rating 10 gives all eligible classes the enemy’s level, up to 50.</p>
          </fieldset>
          <p><b>Recruits</b> keep the classes and skills they qualify for after joining. The character and Union Level caps still apply.</p>
        </section>
        <details class="cx-section cx-advanced"><summary>Existing saves</summary>
          <p>Existing units start with their active class at character level. Other classes start at 0 unless the unit already has retained levels. Check Kept class levels in the Save Editor.</p>
        </details>
        <details class="cx-section cx-advanced" ${mods.info.classLevelsVersion >= 4 ? '' : 'hidden'}>
          <summary>Enemy skill pool</summary>
          <fieldset data-cx-abilities>
            <div class="cx-heading"><h3>Skills available for random enemy slots</h3>${reset('abilities','enemy skill pool')}</div>
            <p>Checked skills can roll for enemies and tournament teams that meet their class, level and equipment requirements. Steal, traps and recruitment start excluded. Weapon proficiencies use their own settings.</p>
            <label class="cx-search">Find a skill <input type="search" data-cx-find-skill placeholder="Name or ID"></label>
            <div class="cx-pool-scroll"><table aria-label="Enemy skill pool"><thead><tr><th>Skill</th><th>In pool</th></tr></thead><tbody data-cx-skills></tbody></table>
              <p data-cx-no-skills hidden>No matching skills.</p>
            </div>
          </fieldset>
        </details>
      </fieldset>
    </div>`;

  const main = detail.querySelector('[data-cx-main]');
  const enemies = detail.querySelector('[data-cx-enemies]');
  const linked = detail.querySelector('[data-cx-linked]');
  const pool = detail.querySelector('[data-cx-pool]');
  const search = detail.querySelector('[data-cx-search]');
  const tables = ed.ctx.tables?.();
  const choices = ['Excluded','1 · Basic','2','3 · Intermediate','4','5','6 · Advanced','7','8','9','10'];
  if (mods.info.classLevelsVersion >= 3) {
    const classRows = tables?.tables?.class;
    for (let id = 1; id <= Math.min(255, (classRows?.count ?? 256) - 1); ++id) {
      if (id >= 81 && id <= 96) continue;
      if (classRows && !classRows.row(id)[0x55] && !value.enemyClassMinimums[id-1]) continue;
      const male = tables?.className?.(id), female = tables?.className?.(id, true);
      const names = [...new Set([male, female].filter(Boolean))].join(' / ');
      const label = (names || 'Class') + ' #' + id;
      const tr = pool.insertRow();
      const th = document.createElement('th');
      th.scope = 'row';
      th.textContent = label;
      tr.append(th);
      const select = document.createElement('select');
      select.dataset.cxPoolId = id;
      select.setAttribute('aria-label',label + ' minimum rating');
      choices.forEach((text, n) => select.add(new Option(text,String(n))));
      select.onchange = () => {
        if (!canEdit(select)) return;
        value.enemyClassMinimums[id-1] = Number(select.value);
        changed();
      };
      tr.insertCell().append(select);
    }
    search.oninput = () => {
      const term = search.value.trim().toLowerCase();
      let visible = 0;
      for (const row of pool.rows) {
        row.hidden = !row.cells[0].textContent.toLowerCase().includes(term);
        if (!row.hidden) visible++;
      }
      detail.querySelector('[data-cx-empty]').hidden = !!visible;
    };
  }
  const skillPool = detail.querySelector('[data-cx-skills]');
  const skillSearch = detail.querySelector('[data-cx-find-skill]');
  const skillRows = tables?.tables?.skill;
  const effects = tables?.tables?.effect;
  const rogueExcluded = new Set([228,243,244,245,246,247,248,249,250,272,274,327,346]);
  const skillInputs = [];
  if (mods.info.classLevelsVersion >= 4 && skillRows && effects) {
    for (let id = 1; id < Math.min(skillRows.count, 1024); id++) {
      const skill = skillRows.row(id);
      if (![1,2,4,5].includes(skill[2]) || (skill[7] >= 1 && skill[7] <= 21)) continue;
      const effectId = skill[4] | (skill[5] << 8);
      const effect = effectId < effects.count ? effects.row(effectId) : null;
      const allowed = !rogueExcluded.has(id) && ![0x2a,0x44,0x5e].some(offset => effect?.[offset] === 29);
      const label = (tables.skillName(id) || 'Skill') + ' #' + id;
      const row = skillPool.insertRow();
      row.insertCell().textContent = label;
      const input = document.createElement('input');
      input.type = 'checkbox';
      input.setAttribute('aria-label', label);
      row.insertCell().append(input);
      skillInputs.push({input, row, label:label.toLowerCase(), id, allowed});
      input.onchange = () => {
        if (!canEdit(input)) return;
        value.enemySkillRules[id-1] = input.checked === allowed ? 0 : input.checked ? 1 : 2;
        changed();
      };
    }
  }
  skillSearch.oninput = () => {
    const term = skillSearch.value.trim().toLowerCase();
    for (const entry of skillInputs) entry.row.hidden = !entry.label.includes(term);
    detail.querySelector('[data-cx-no-skills]').hidden = skillInputs.some(entry => !entry.row.hidden);
  };
  const controls = [...detail.querySelectorAll('[data-cx-field]')];
  const toggles = [...detail.querySelectorAll('[data-cx-toggle]')];
  const canEdit = input => !reason && !input.matches(':disabled');
  const rate = () => value.classXpCatchUpRate ?? value.classXpRate;
  const describe = n => n.toLocaleString('en-US');
  function sync() {
    for (const select of pool.querySelectorAll('select')) {
      const index = Number(select.dataset.cxPoolId) - 1;
      select.value = String(value.enemyClassMinimums[index]);
      select.disabled = index === 11 && !value.rougesReborn;
      select.title = select.disabled ? 'Enable Rogue Reborn to include Rogue.' : '';
    }
    main.disabled = !!reason || !value.classLevels;
    detail.querySelector('[data-cx-abilities]').disabled = !value.enemyClassLevels;
    for (const {input,id,allowed} of skillInputs) {
      const rule = value.enemySkillRules[id-1];
      input.checked = rule ? rule === 1 : allowed;
    }
    enemies.disabled = !value.enemyClassLevels;
    detail.querySelector('[data-class-levels]').disabled = !!reason;
    linked.checked = value.classXpCatchUpRate === null;
    for (const input of toggles) input.checked = !!value[input.dataset.cxToggle];
    for (const field of controls) {
      const {cxField: key, index} = field.dataset;
      const catchUp = key === 'classXpCatchUpRate';
      field.disabled = catchUp && linked.checked;
      field.value = String(catchUp ? rate() : index === '' ? value[key] : value[key][Number(index)]);
    }
    detail.querySelector('[data-cx-preview]').textContent =
      `A 200 EXP share grants ${describe(value.classXpRate * 2)} class EXP below Union Level or ${describe(rate() * 2)} at Union Level, before caps.`;
    for (const example of detail.querySelectorAll('[data-cx-example]')) {
      const i = Number(example.dataset.cxExample);
      const count = value.enemyClassCounts[i];
      example.textContent = count ? `${count} × Lv. ${Math.ceil(value.enemyClassPercents[i] / 5)}` : 'None';
    }
  }

  function changed() {
    sync();
    // Preserve keyboard focus, scroll position and the open rating table.
    onChange({keepDetail: true});
  }
  for (const input of toggles) input.onchange = () => {
    if (!canEdit(input)) return;
    value[input.dataset.cxToggle] = input.checked;
    if (input.dataset.cxToggle === 'classLevels') {
      value.classLevelsActiveAtCharLevel = input.checked;
      value.enemyClassLevels = input.checked;
    }
    changed();
  };
  linked.onchange = () => {
    if (!canEdit(linked)) return;
    value.classXpCatchUpRate = linked.checked ? null : value.classXpRate;
    changed();
  };
  for (const field of controls) field.onchange = () => {
    if (!canEdit(field)) return;
    const n = field.valueAsNumber;
    if (!Number.isInteger(n) || !field.checkValidity()) {
      field.reportValidity();
      sync();
      return;
    }
    const {cxField: key, index} = field.dataset;
    if (index === '') value[key] = n;
    else value[key] = value[key].map((old, i) => i === Number(index) ? n : old);
    changed();
  };
  const groups = {
    abilities: ['enemySkillRules'], pool: ['enemyClassMinimums'],
    rates: ['classXpRate', 'classXpCatchUpRate'], charms: ['classCharmAmounts'],
    chapters: ['enemyClassRatings'], tiers: ['enemyClassCounts', 'enemyClassPercents'],
  };
  for (const button of detail.querySelectorAll('[data-cx-reset]')) button.onclick = () => {
    if (!canEdit(button)) return;
    const clean = classExperienceDefaults();
    for (const key of groups[button.dataset.cxReset]) value[key] = clean[key];
    changed();
  };
  sync();
}

