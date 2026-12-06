import { GAME_RULES, cardOwner, gameRulesModel, searchRules } from '../game/gamerules.js';
import { touchBattleData } from '../game/battledata.js';
import { BUFF_CARD_CATEGORY } from './buffcards.js';
import { PSP_GROUP, PSP_HELP } from '../game/legacyfields.js';
import { pspSection } from '../ui/research-label.js';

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
    const legacy=matches.filter(rule=>rule.topic===PSP_GROUP);
    const regular=matches.filter(rule=>rule.topic!==PSP_GROUP);
    if (!matches.length) list.append(element('p', 'No matching game rules.', 'muted'));
    const appendRule=(parent,rule)=>{
      const current = model.read(rule.id);
      const local = rule.id + 1;
      const button = element('button', undefined, 'data-item others-entry rule-entry' + (selected === local ? ' active' : ''));
      button.type = 'button';
      button.dataset.index = String(GAME_RULE_CATEGORY + local);
      button.append(element('span', rule.name, 'data-name'), element('span', String(current), 'picker-id'));
      button.title = 'Rule #' + rule.id + ' · Stock ' + rule.stock + ' · ' + rule.confidence;
      button.onclick = () => onSelect(local);
      parent.append(button);
    };
    let topic;
    for(const rule of regular){
      if(rule.topic!==topic){
        topic=rule.topic;
        list.append(element('h3',topic,'rule-topic'));
      }
      appendRule(list,rule);
    }
    if(legacy.length){
      if(!regular.length){
        const hint=element('p','Matching PSP rules are hidden in Settings.','muted');
        hint.dataset.pspHiddenMessage='';
        list.append(hint);
      }
      const section=pspSection();
      for(const rule of legacy)appendRule(section,rule);
      list.append(section);
    }
  }

  renderDetail(detail, local) {
    detail.replaceChildren();
    const rule = GAME_RULES.find(row => row.id === local - 1);
    if (!rule) {
      detail.append(element('h1', 'Game Rules'), element('p', 'Browse the rules by topic on the left, or search by name, topic or rule number. The number beside each rule is its current project value.'));
      return;
    }
    if(rule.topic===PSP_GROUP){
      const section=element('div');
      section.dataset.pspSection='';
      detail.append(section);
      detail=section;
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
    if(rule.topic===PSP_GROUP)detail.append(element('p',PSP_HELP));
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
        const active = gameRulesModel(this.editor.dat);
        const previous = active.read(rule.id);
        if (active.write(rule.id, value)) {
          this.editor.rememberDataEdit(redo => {
            const latest = gameRulesModel(this.editor.dat);
            if (latest.read(rule.id) !== (redo ? previous : value)) return false;
            latest.write(rule.id, redo ? value : previous);
            touchBattleData();
            return true;
          });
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

