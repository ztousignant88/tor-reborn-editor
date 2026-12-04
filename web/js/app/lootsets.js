import { lootSetModel } from '../game/lootsets.js';
import { touchBattleData } from '../game/battledata.js';
import { createPicker } from '../ui/picker.js';

export const LOOT_SET_CATEGORY = 36000;

function element(tag, text, className) {
  const el = document.createElement(tag);
  if (text) el.textContent = text;
  if (className) el.className = className;
  return el;
}

export class LootSetEditor {
  constructor(editor) { this.ed = editor; }

  model() { return lootSetModel(this.ed.dat, this.ed.ctx.tables()); }

  renderList(list, selected, filter, onSelect) {
    const model = this.model();
    if (!model) { list.append(element('p', 'The buried treasure table is unavailable.', 'muted')); return; }
    list.append(element('h3', 'Loot Sets', 'rule-topic'));
    const query = filter.trim().toLowerCase();
    const matches = model.options().filter(set => /^#?\d+$/.test(query)
      ? set.id === Number(query.replace('#', '')) : (set.name + ' ' + set.preview).toLowerCase().includes(query));
    for (const set of matches) {
      const button = element('button', '', 'data-item others-entry' + (selected === set.id ? ' active' : ''));
      button.type = 'button';
      button.dataset.index = String(LOOT_SET_CATEGORY + set.id);
      button.append(element('span', set.name, 'data-name'));
      button.title = set.preview;
      button.onclick = () => onSelect(set.id);
      list.append(button);
    }
    if (!matches.length) list.append(element('p', 'No matching loot sets.', 'muted'));
  }

  renderDetail(detail, id) {
    const model = this.model();
    detail.replaceChildren(element('h1', id ? 'Loot Set ' + id : 'Loot Sets'));
    if (!model) { detail.append(element('p', 'The buried treasure table is unavailable.', 'error')); return; }
    const set = model.describe(id);
    if (!set) {
      detail.append(element('p', 'Choose a set to edit its buried treasure. Search by set number, item name, “Unused” or “Empty”.'),
        element('p', 'Unused sets have no treasure spots assigned to them. Empty sets contain no rewards. Assign a set to a spot under Battles → Pre-battle conditions → Buried treasure.', 'muted'));
      return;
    }
    const usage = set.spots === null ? 'Stage usage is unavailable.' : set.spots === 0 ? 'No treasure spots use this set.'
      : set.spots + ' treasure spot' + (set.spots === 1 ? ' uses' : 's use') + ' this set. Edits affect each of them.';
    detail.append(element('p', usage), element('p', 'The finder’s Luck selects a tier. Each of its four slots has a 25% chance. Repeat an item to increase its chance or choose “No item” for an empty outcome. Cursed lowers the tier by one.', 'muted'));
    const options = [{id: 0, name: 'No item'}, ...this.ed.itemOptions().filter(o => o.id > 0 && o.id <= 65535)];
    const known = new Set(options.map(o => o.id));
    for (const item of set.items) {
      if (!known.has(item)) { options.push({id: item, name: model.itemName(item)}); known.add(item); }
    }
    model.bands.forEach((band, tier) => {
      const group = element('fieldset', '', 'loot-tier');
      group.disabled = !!this.ed.ctx.readOnly?.();
      group.append(element('legend', band));
      const grid = element('div', '', 'loot-rewards');
      for (let n = 0; n < 4; n++) {
        const slot = 4 * tier + n;
        const label = element('label', 'Reward ' + (n + 1), 'field');
        const picker = createPicker({options, value: set.items[slot], allowRaw: false, onChange: value => {
          if (this.ed.ctx.readOnly?.() || !model.write(id, slot, Number(value))) return;
          touchBattleData();
          this.ed.ctx.onChange();
          const list = this.ed.root.querySelector('#data-list');
          const scroll = list.scrollTop;
          this.ed.renderList();
          list.scrollTop = scroll;
        }});
        picker.setAttribute('aria-label', band + ' reward ' + (n + 1));
        label.append(picker);
        grid.append(label);
      }
      group.append(grid);
      detail.append(group);
    });
  }
}
