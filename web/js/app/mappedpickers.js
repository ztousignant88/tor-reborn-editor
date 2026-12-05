import { parseXlce, view } from '../lib/pakd.js';
import { STATUS_NAMES } from '../game/aistatusnames.js';
import { FORMULA_DOMAINS, formulaTable } from '../game/formulas.js';
import { itemIcon, loadIconArchive, statusIcon } from '../game/icons.js';
import { statusGlyph } from '../game/rule-tables.js';
import { knownFlag } from '../game/storyflags.js';
import { textureCanvas } from '../ui/texcanvas.js';

const table = (ed, entry) => parseXlce(ed.dat.pakd.entries[entry].data);
const none = name => ({id: 0, name});
const toOptions = values => values.map(([id, name]) => ({id, name}));

export function operationFormula(ed, row, offset) {
  if (row[offset - 1] !== 3) return null;
  const domain = FORMULA_DOMAINS.find(candidate => candidate.process === row[offset - 9]);
  if (!domain) return null;
  const profiles = formulaTable(ed.dat, domain);
  return {
    label: `${domain.label} formula`,
    options: [none('Default / no explicit profile'), ...Array.from(
      {length: Math.floor((Math.min(profiles.count, 256) - 1) / 2)},
      (_, index) => {
        const id = 2 * index + 1;
        return {id, name: ed.panels.others.formulas.profileName(domain, id)};
      },
    )],
  };
}

function storyOptions(ed, shiftstone) {
  const sheets = ed.tables.template;
  const names = new Map();
  for (let index = 1; index < sheets.count; index++) {
    const sheet = sheets.row(index);
    const id = shiftstone ? view(sheet).getUint16(0x4e, true) : sheet[0x2f];
    const name = ed.name('template', index);
    if (id && name && !names.has(id)) names.set(id, name);
  }
  return [none('None'), ...toOptions([...names].sort(([a], [b]) => a - b))];
}

export function mappedPicker(ed, field, row, value) {
  const lang = ed.ctx.lang?.();
  switch (field.ref) {
    case 'class':
      return { options: [none('Any class'), ...ed.ctx.tables().lists.class.filter(option => option.id)] };
    case 'statusArgument': {
      const statuses = table(ed, 26);
      return { options: [none('None'), ...Array.from({length: statuses.count - 1}, (_, index) => {
        const id = index + 1;
        const name = STATUS_NAMES[id] ?? `Status ${id}`;
        return {id, name, art: async () => {
          const icon = await statusIcon(statusGlyph(id, statuses.row(id)), lang);
          return icon ? textureCanvas(icon, 0.5) : null;
        }};
      })] };
    }
    case 'storyCharacter':
    case 'shiftstoneLine':
      return { options: storyOptions(ed, field.ref === 'shiftstoneLine'), allowRaw: true };
    case 'voice':
    case 'statistic':
      return { options: toOptions(field.options) };
    case 'shopFlag': {
      const flags = [none('None')];
      for (let id = 1; id <= 1801; id++) {
        const name = knownFlag(id);
        if (name) flags.push({id, name});
      }
      return { options: flags, allowRaw: true };
    }
    case 'skillAiRule': {
      const rules = table(ed, 43);
      const names = new Map();
      for (let i = 1; i < ed.tables.skill.count; i++) {
        const id = view(ed.tables.skill.row(i)).getUint16(0x50, true);
        const name = ed.name('skill', i);
        if (id && name && !names.has(id)) names.set(id, name);
      }
      return { options: [none('None'), ...Array.from({length: rules.count - 1}, (_, index) => {
        const id = index + 1;
        return {id, name: names.get(id) || `Rule row ${id}`};
      })] };
    }
    case 'weaponSound': {
      const sounds = table(ed, 42);
      const examples = new Map();
      for (let i = 1; i < ed.tables.armament.count; i++) {
        const id = ed.tables.armament.row(i)[0x67];
        const name = ed.name('armament', i);
        if (name && !examples.has(id)) examples.set(id, name);
      }
      return { options: Array.from({length: sounds.count}, (_, id) => ({
        id, name: examples.has(id) ? `Used by ${examples.get(id)}` : `Hit sound set ${id}`,
        help: `Sound bank #${view(sounds.row(id)).getUint16(0, true)}`,
      })) };
    }
    case 'dropBattle': {
      const stages = table(ed, 17);
      const labels = ed.ctx.stageLabels?.() ?? new Map();
      return { options: [none('None'), ...Array.from({length: stages.count - 1}, (_, index) => {
        const id = index + 1;
        return {id, name: labels.get(id) || `Battle stage ${id}`};
      })] };
    }
    case 'inventoryIcon': {
      const palette = row[field.offset === 0x70 ? 0x73 : 0x18];
      const option = id => ({id, name: `Inventory icon ${id}`, art: async () => {
        const {texture, missing} = await itemIcon(id, palette, lang);
        return texture && !missing ? textureCanvas(texture, 0.5) : null;
      }});
      return {
        options: [option(value)], allowRaw: true,
        beforeOpen: async () => {
          const bank = await loadIconArchive('itemicon', lang);
          const ids = new Set([value]);
          for (const key of bank.keys()) {
            const match = /^item_icon_(\d+)_(\d+)$/i.exec(key);
            if (match) ids.add(Number(match[1]));
          }
          return [...ids].sort((a, b) => a - b).map(option);
        },
      };
    }
    default: return null;
  }
}
