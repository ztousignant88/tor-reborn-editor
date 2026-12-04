import { GAME_RULES, cardOwner, gameRulesModel, searchRules } from '../game/gamerules.js';
import { touchBattleData } from '../game/battledata.js';
import { BUFF_CARD_CATEGORY } from './buffcards.js';

export const GAME_RULE_CATEGORY = 35000;
export const AI_HEALING_TOPIC = 'AI healing thresholds';
function element(tag, text, className) {
  const node = document.createElement(tag);
  if (text !== undefined) node.textContent = text;
  if (className) node.className = className;
  return node;
}

export class GameRulesEditor {
  constructor(editor) { this.editor = editor; }

  renderList(list, selected, filter, onSelect, aiHealing = false) {
    let model;
    try { model = gameRulesModel(this.editor.dat); }
    catch (error) { list.append(element('p', error.message, 'error')); return; }
    const matches = searchRules(filter).filter(rule => (rule.topic === AI_HEALING_TOPIC) === aiHealing);
    if (!matches.length) list.append(element('p', 'No matching game rules.', 'muted'));
    let topic;
    for (const rule of matches) {
      if (rule.topic !== topic) {
        topic = rule.topic;
        list.append(element('h3', topic, 'rule-topic'));
      }
      const current = model.read(rule.id);
      const local = rule.id + 1;
      const button = element('button', undefined, 'data-item others-entry rule-entry' + (selected === local ? ' active' : ''));
      button.type = 'button';
      button.dataset.index = String(GAME_RULE_CATEGORY + local);
      button.append(element('span', rule.name, 'data-name'), element('span', String(current), 'picker-id'));
      button.title = 'Rule #' + rule.id + ' · Stock ' + rule.stock + ' · ' + rule.confidence;
      button.onclick = () => onSelect(local);
      list.append(button);
    }
  }

  renderDetail(detail, local) {
    detail.replaceChildren();
    const rule = GAME_RULES.find(row => row.id === local - 1);
    if (!rule) {
      detail.append(element('h1', 'Game Rules'), element('p', 'Browse the rules by topic on the left, or search by name, topic or rule number. The number beside each rule is its current project value.'));
      return;
    }
    let model;
    try { model = gameRulesModel(this.editor.dat); }
    catch (error) { detail.append(element('p', error.message, 'error')); return; }
    const heading = element('h1', rule.name);
    const likely = rule.confidence === 'Likely';
    const meta = element('p', rule.topic + ' · Rule #' + rule.id + (likely ? '' : ' · ' + rule.confidence), 'muted');
    if (likely) heading.title = meta.title = 'Likely interpretation.';
    detail.append(heading, meta);
    const current = model.read(rule.id);
    const bounds = model.bounds(rule.id);
    const values = element('p', 'Stock value ' + rule.stock + ' · Project value ' + current);
    detail.append(values);
    if (rule.topic === 'Used in PSP version') detail.append(element('p', 'Stock Reborn does not use this value. Mods restoring PSP behavior can read it here.'));
    if (rule.id === 259) {
      const cap99 = !!this.editor.menuMods?.value?.levelCap99;
      detail.append(element('p', 'Integrated Mods → Cheats → Raise player level cap to 99 controls this rule and its experience curve.' + (cap99 ? ' Enabled in this project.' : '')));
      return;
    }
    if (cardOwner.has(rule.id)) {
      const open = element('button', 'Edit in Buff Cards', 'ghost');
      open.onclick = () => this.editor.openOtherCategory(BUFF_CARD_CATEGORY + cardOwner.get(rule.id));
      detail.append(open);
      return;
    }
    if (model.experimental(rule.id)) {
      heading.title = [heading.title, 'Experimental. The game reads a signed 32-bit integer here. Its supported gameplay range has not been verified.'].filter(Boolean).join(' ');
    }
    const fieldset = element('fieldset', undefined, 'others-settings');
    fieldset.disabled = !!this.editor.ctx.readOnly?.();
    const field = element('label', undefined, 'field');
    field.append(element('span', 'Project value', 'field-label'));
    const input = element('input');
    input.type = 'number'; input.step = '1'; input.min = bounds[0]; input.max = bounds[1]; input.value = current;
    if (model.experimental(rule.id)) input.title = heading.title;
    const restore = element('button', 'Use stock value', 'ghost');
    restore.type = 'button'; restore.disabled = current === rule.stock;
    const error = element('p', '', 'error'); error.setAttribute('role', 'alert');
    const commit = value => {
      if (this.editor.ctx.readOnly?.()) return;
      try {
        // Resolve again in case another panel rebuilt the shared archive.
        if (gameRulesModel(this.editor.dat).write(rule.id, value)) {
          touchBattleData(); this.editor.ctx.onChange();
        }
        const list = this.editor.root.querySelector('#data-list');
        const pos = list.scrollTop;
        this.editor.renderList(); list.scrollTop = pos;
        input.value = value; input.removeAttribute('aria-invalid'); error.textContent = '';
        values.textContent = 'Stock value ' + rule.stock + ' · Project value ' + value;
        restore.disabled = value === rule.stock;
      } catch (err) {
        error.textContent = err.message; input.setAttribute('aria-invalid', 'true');
      }
    };
    input.onchange = () => commit(input.valueAsNumber);
    restore.onclick = () => commit(rule.stock);
    field.append(input);
    fieldset.append(field, restore, error);
    detail.append(fieldset, element('p', 'Changes apply throughout the project. Use Save, then Apply Project.', 'muted'));
  }
}

