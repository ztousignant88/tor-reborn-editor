import { isXlce, parseXlce, view } from '../lib/pakd.js';
import { touchBattleData } from '../game/battledata.js';
import { itemOptionArt } from '../ui/iconart.js';
import { addLook } from '../ui/picker.js';

export const STAT_CARD_CATEGORY = 34100;
const CARD_COUNT = 22;
const STATS = [
  'Max HP', 'Max MP', 'Strength (STR)', 'Vitality (VIT)', 'Dexterity (DEX)',
  'Agility (AGI)', 'Avoidance (AVD)', 'Intelligence (INT)', 'Mind (MND)',
  'Resistance (RES)', 'Luck', 'Loyalty',
];
const STOCK_STATS = [7, 8, 1, 0, 8, 11, 2, 2, 7, 6, 6, 3, 10, 9, 10, 3, 4, 5, 5, 4, 9, 11];

function cardTable(dat) {
  const data = dat.pakd.entries[40]?.data;
  if (!data || !isXlce(data)) throw new Error('The Stat Card table is unavailable.');
  const table = parseXlce(data);
  const headerSize = view(data).getUint32(8, true);
  if (table.rowSize !== 10 || table.count <= CARD_COUNT || headerSize + (CARD_COUNT + 1) * table.rowSize > data.length) {
    throw new Error('The Stat Card table has an unsupported layout.');
  }
  return table;
}

function readCard(row) {
  return {
    item: row.getUint16(0, true),
    stat: row.getUint8(4),
    min: row.getInt16(6, true) / 10,
    max: row.getInt16(8, true) / 10,
  };
}

function stockCard(id) {
  const stat = STOCK_STATS[id - 1];
  if (stat <= 1) return { stat, min: 1, max: 5 };
  if (stat === 10) return { stat, min: 0.3, max: 20 };
  if (stat === 11) return { stat, min: 2, max: 5 };
  return { stat, min: 0.3, max: 0.7 };
}

function rangeText({ stat, min, max }) {
  const range = min === max ? `${min}` : `${min} to ${max}`;
  return `${STATS[stat] ?? `Stat #${stat}`} · ${range}`;
}

function displayError(host, error) {
  const warning = document.createElement('p');
  warning.className = 'hint warn';
  warning.textContent = error.message;
  host.append(warning);
}

export class StatCardEditor {
  constructor(editor) {
    this.editor = editor;
  }

  renderList(list, selected, filter, onSelect) {
    try {
      const table = cardTable(this.editor.dat);
      const tables = this.editor.ctx.tables();
      const search = filter.trim().toLowerCase();
      for (let id = 1; id <= CARD_COUNT; id++) {
        const card = readCard(view(table.row(id)));
        const name = tables.itemName(card.item) || `Stat Card ${id}`;
        const stat = rangeText(card);
        if (search && !`${name} ${stat} #${id}`.toLowerCase().includes(search)) continue;
        const button = document.createElement('button');
        button.type = 'button';
        button.className = `data-item others-entry${id === selected ? ' active' : ''}`;
        button.dataset.index = String(STAT_CARD_CATEGORY + id);
        button.innerHTML = '<span class="thumb" aria-hidden="true"></span><span class="data-name"></span><span class="picker-id"></span>';
        const label = button.querySelector('.data-name');
        label.textContent = name;
        const secondary = document.createElement('small');
        secondary.className = 'muted';
        secondary.textContent = stat;
        label.append(document.createElement('br'), secondary);
        button.querySelector('.picker-id').textContent = `#${id}`;
        button.onclick = () => onSelect(id);
        const thumb = button.firstElementChild;
        addLook(thumb, { art: () => itemOptionArt(tables, card.item, this.editor.ctx.lang?.()) }, thumb);
        list.append(button);
      }
    } catch (error) {
      displayError(list, error);
    }
  }

  renderDetail(detail, id) {
    if (id < 1 || id > CARD_COUNT) {
      detail.innerHTML = '<h1>Stat Cards</h1><p class="muted">Select one of the 22 green cards that can drop from defeated units.</p>';
      return;
    }
    const { editor } = this;
    let row;
    try {
      row = view(cardTable(editor.dat).row(id));
    } catch (error) {
      detail.replaceChildren();
      displayError(detail, error);
      return;
    }
    const card = readCard(row);
    detail.innerHTML = `<div class="data-head"><div><h1></h1><p class="muted">Stat Cards · #${id}</p></div></div>
      <fieldset class="others-settings" ${editor.ctx.readOnly?.() ? 'disabled' : ''}>
        <legend>Pickup effect</legend>
        <label class="field"><span class="field-label">Stat boosted</span><select data-stat-card-stat></select></label>
        <div class="pair">
          <label class="field"><span class="field-label">Minimum gain</span><input data-stat-card-min type="number" min="-3276.8" max="3276.7" step="0.1" required></label>
          <label class="field"><span class="field-label">Maximum gain</span><input data-stat-card-max type="number" min="-3276.8" max="3276.7" step="0.1" required></label>
        </div>
        <p class="muted" data-stat-card-stock></p>
        <p class="hint" data-stat-card-units></p>
        <p class="error" role="alert" data-stat-card-error hidden></p>
      </fieldset>
      <p class="hint">The card’s name comes from its linked item. Valid edits are included in Save and take effect after Apply Project.</p>`;
    detail.querySelector('h1').textContent = editor.ctx.tables().itemName(card.item) || `Stat Card ${id}`;
    detail.querySelector('[data-stat-card-stock]').textContent = `Stock · ${rangeText(stockCard(id))}`;
    const stat = detail.querySelector('[data-stat-card-stat]');
    stat.append(...STATS.map((name, index) => new Option(name, index)));
    if (card.stat >= STATS.length) stat.append(new Option(`Stat #${card.stat}`, card.stat));
    stat.value = card.stat;
    const min = detail.querySelector('[data-stat-card-min]');
    const max = detail.querySelector('[data-stat-card-max]');
    const error = detail.querySelector('[data-stat-card-error]');
    const hint = detail.querySelector('[data-stat-card-units]');
    min.value = card.min;
    max.value = card.max;
    const updateHint = () => {
      hint.textContent = Number(stat.value) >= 10
        ? 'The game converts the rolled gain to a whole point amount and caps this stat at 100.'
        : 'Fractional gains accumulate across pickups. The game treats a zero roll as 0.1.';
    };
    updateHint();
    const edit = () => {
      updateHint();
      const low = Math.round(min.valueAsNumber * 10);
      const high = Math.round(max.valueAsNumber * 10);
      const statId = Number(stat.value);
      let message = '';
      if (!min.validity.valid || !max.validity.valid) message = 'Enter both gains in steps of 0.1 within the displayed range.';
      else if (low > high) message = 'Minimum gain must be at most the maximum gain.';
      else if (high - low >= 32768) message = 'The gain range must fit in the game’s random roll.';
      error.textContent = message;
      error.hidden = !message;
      if (message) return;
      if (row.getUint8(4) === statId && row.getInt16(6, true) === low && row.getInt16(8, true) === high) return;
      row.setUint8(4, statId);
      row.setInt16(6, low, true);
      row.setInt16(8, high, true);
      touchBattleData();
      editor.ctx.onChange();
      editor.renderList();
    };
    for (const input of [stat, min, max]) input.onchange = edit;
  }
}
