import { BUFF_CARDS, buffCardParameters, cardOptions, cardTextKey, dropParameter, strengthParameter } from '../game/buffcards.js';
import { touchBattleData } from '../game/battledata.js';
import { addLook } from '../ui/picker.js';

export const BUFF_CARD_CATEGORY = 34000;

export class BuffCardEditor {
  constructor(editor) {
    this.editor = editor;
  }

  options() {
    return cardOptions(key => this.editor.editText(key), 'all').slice(1);
  }

  renderList(list, selected, filter, onSelect) {
    const query = filter.trim().toLowerCase();
    for (const option of this.options()) {
      const { id, name } = option;
      if (query && String(id) !== query && !`${name} #${id}`.toLowerCase().includes(query)) continue;
      const button = document.createElement('button');
      button.type = 'button';
      button.className = `data-item others-entry${id === selected ? ' active' : ''}`;
      button.dataset.index = String(BUFF_CARD_CATEGORY + id);
      const thumb = document.createElement('span');
      thumb.className = 'thumb';
      const label = document.createElement('span');
      label.className = 'data-name';
      label.textContent = name;
      const number = document.createElement('span');
      number.className = 'picker-id';
      number.textContent = `#${id}`;
      button.append(thumb, label, number);
      button.onclick = () => onSelect(id);
      addLook(thumb, option, thumb);
      list.append(button);
    }
  }

  renderDetail(detail, id) {
    const { editor } = this;
    const card = BUFF_CARDS[id - 1];
    const option = this.options()[id - 1];
    if (!card) {
      detail.innerHTML = '<h1>Buff Cards</h1><p class="muted">Select a card to see its artwork, text and battle settings.</p>';
      return;
    }
    detail.innerHTML = `<div class="data-head"><div><h1></h1><p class="muted">Buff Cards · #${id}</p></div><div data-buff-art></div></div>
      <p class="hint">These settings apply to the card throughout the project. Use Save, then Apply Project.</p>
      <fieldset class="others-settings" ${editor.ctx.readOnly?.() ? 'disabled' : ''}>
        <legend>In-game text</legend>
        <label class="field"><span class="field-label">Name</span><input type="text" data-card-name></label>
        <label class="field"><span class="field-label">Description</span><textarea rows="2" data-card-help></textarea></label>
        <p class="muted"><span data-card-language></span> ·
          <label class="inline"><input type="checkbox" class="all-langs" ${editor.allLanguages ? 'checked' : ''}> Same text in every language</label>
        </p>
      </fieldset>
      <fieldset class="others-settings" ${editor.ctx.readOnly?.() ? 'disabled' : ''}>
        <legend>Battle settings</legend><div data-card-parameters></div>
        <p class="hint">Spawn weights are relative and affect recurring battlefield drops. A zero weight normally leaves a card out. The native draw can still roll Physical at zero weight.</p>
        <p class="error" role="alert" data-card-error hidden></p>
      </fieldset>`;
    const title = detail.querySelector('h1');
    title.textContent = option.name;
    const art = detail.querySelector('[data-buff-art]');
    addLook(art, option, art);
    detail.querySelector('[data-card-language]').textContent = `Text language · ${editor.localize.lang}`;
    detail.querySelector('.all-langs').onchange = event => { editor.allLanguages = event.target.checked; };
    for (const [selector, suffix] of [['[data-card-name]', 'NAME'], ['[data-card-help]', 'HELP']]) {
      const key = cardTextKey(card, suffix);
      const input = detail.querySelector(selector);
      input.value = editor.editText(key) ?? '';
      input.disabled = !editor.localize.has(key);
      input.onchange = () => {
        editor.rename(key, input.value);
        if (suffix === 'NAME') {
          title.textContent = input.value || card.name;
          editor.renderList();
        }
      };
    }
    const container = detail.querySelector('[data-card-parameters]');
    const error = detail.querySelector('[data-card-error]');
    try {
      const params = buffCardParameters(editor.dat);
      const bonus = strengthParameter(id);
      for (const parameter of [bonus, dropParameter(card)].filter(Boolean)) {
        const field = document.createElement('label');
        field.className = 'field';
        field.innerHTML = `<span class="field-label"></span><input type="number" min="0" max="${parameter.max}" step="1"><small class="muted">Stock ${parameter.stock}</small>`;
        field.querySelector('.field-label').textContent = parameter.label;
        const input = field.querySelector('input');
        input.value = params.read(parameter.index);
        input.onchange = () => {
          try {
            if (params.write(parameter, input.valueAsNumber)) {
              touchBattleData();
              editor.ctx.onChange();
            }
            error.hidden = true;
          } catch (err) {
            error.textContent = err.message;
            error.hidden = false;
            input.value = params.read(parameter.index);
          }
        };
        container.append(field);
      }
      if (!bonus) {
        const hint = document.createElement('p');
        hint.className = 'hint';
        hint.textContent = 'This card has a pickup action with no strength setting.';
        container.prepend(hint);
      }
    } catch (err) {
      error.textContent = err.message;
      error.hidden = false;
    }
  }
}
