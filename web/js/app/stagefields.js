import { displayLabel, labelHelp, pspSection } from '../ui/research-label.js';
import { PSP_GROUP } from '../game/legacyfields.js';
import { lootSetModel } from '../game/lootsets.js';
import { createPicker } from '../ui/picker.js';
import { stageFieldGroups, reinforcementFields, treasureFields, stageValue } from '../game/stagefields.js';

export function stageFieldPanel(data, stage, tables, changes) {
  const row = data.stage(stage);
  const panel = document.createElement('details');
  const summary = document.createElement('summary');
  summary.textContent = 'Stage settings, reinforcements and buried treasure';
  panel.append(summary);

  function control(field, prefix = '', options = field.options) {
    const value = stageValue(row, field);
    const label = document.createElement('label');
    label.textContent = displayLabel(field.label);
    label.title = labelHelp(field.label, field.help);
    const input = document.createElement(options ? 'select' : 'input');
    if (options) {
      for (const [id, name] of options) input.add(new Option(name, id));
      if (!options.some(([id]) => id === value)) input.add(new Option('Stored value ' + value, value));
    } else {
      input.type = 'number';
      input.min = field.signed ? -128 : 0;
      input.max = field.max ?? (field.size === 2 ? 65535 : field.signed ? 127 : 255);
    }
    input.value = value;
    input.setAttribute('aria-label', prefix + displayLabel(field.label));
    input.oninput = () => {
      const next = input.value === '' ? NaN : Number(input.value);
      if (next === value) changes.delete(field.at);
      else changes.set(field.at, next);
    };
    label.append(input);
    return label;
  }

  function section(title, help) {
    const heading = document.createElement('h4');
    heading.textContent = displayLabel(title);
    heading.title = labelHelp(title, help);
    panel.append(heading);
    if (help) {
      const p = document.createElement('p');
      p.className = 'muted';
      p.textContent = help;
      panel.append(p);
    }
  }

  function fieldRow(controls, title, parent=panel) {
    const grid = document.createElement('div');
    grid.className = title ? 'stage-point-row' : 'conditions-defeats';
    if (title) {
      const name = document.createElement('span');
      name.textContent = title;
      grid.append(name);
    }
    grid.append(...controls);
    parent.append(grid);
  }

  for (const group of stageFieldGroups) {
    if (group.title===PSP_GROUP) continue;
    section(group.title, group.help);
    fieldRow(group.fields.map(field => control(field)));
  }
  section('Reinforcement entry points', 'The game chooses a free entry point and draws a unit from the same team’s random pool.');
  reinforcementFields.forEach((fields, i) => fieldRow(fields.map(field => control(field, 'Entry ' + (i + 1) + ' ')), 'Entry ' + (i + 1)));

  section('Buried treasure', 'A player-controlled unit finds a spot by ending its turn there. Clear the cover first on a covered spot. Hover over a loot set or use the arrow keys to preview its rewards. Edit the sets under Others → Loot Sets.');
  const loot = lootSetModel(data.dat, tables);
  const options = loot && [{id: 0, name: 'No treasure', preview: 'Set 0 disables this spot.'}, ...loot.options()];
  treasureFields.forEach((fields, i) => {
    const prefix = 'Treasure ' + (i + 1) + ' ';
    const controls = fields.map(field => {
      if (!options || field.label !== 'Loot set') return control(field, prefix);
      const current = stageValue(row, field);
      const choices = current >= options.length ? [...options, {id: current, name: 'Stored set ' + current, preview: 'This set is missing from the loot table.'}] : options;
      const label = document.createElement('label');
      label.textContent = displayLabel(field.label);
      const picker = createPicker({options: choices, value: current, allowRaw: false, onChange: value => {
        if (value === current) changes.delete(field.at);
        else changes.set(field.at, value);
      }});
      picker.setAttribute('aria-label', prefix + displayLabel(field.label));
      label.append(picker);
      return label;
    });
    fieldRow(controls, 'Spot ' + (i + 1));
  });
  const legacy=stageFieldGroups.find(group=>group.title===PSP_GROUP);
  if(legacy){
    const section=pspSection();
    const help=document.createElement('p');
    help.className='muted';
    help.textContent=legacy.help;
    section.append(help);
    fieldRow(legacy.fields.map(field=>control(field)),undefined,section);
    panel.append(section);
  }
  return panel;
}
