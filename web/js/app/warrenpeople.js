// Warren Report People entries for project characters (Others → Warren Report → New People).
// Saved with the project as customPeople (backend/custom_people.py) and shown in game by the
// Steam loader (loader-source/steam/modules/custom_people.c) after the game's own People.
import { parseXlce, view } from '../lib/pakd.js';

export const PEOPLE_SECTION = 11; // Others ids 30000-31999, below the formula pages at 32000
const esc = s => String(s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const characters = report => report.ed.ctx.tables()?.customCharacters ?? [];
const people = report => report.ed.menuMods?.customPeople;
const entryFor = (report, template) => people(report)?.find(p => p.template === template) ?? null;

function pictures(report) {
  if (report.peoplePictures) return report.peoplePictures;
  const out = new Map(), section = report.model.section(1);
  try {
    const table = parseXlce(report.model.files[0].pakd.entries[3].data);
    for (const entry of section.entries) {
      const key = view(table.row(entry.id)).getUint16(10, true);
      if (key && !out.has(key)) out.set(key, `${report.name(section, entry).replace(/\{Leader\}/gi, 'Denam (the player)')} · picture ${key - 3000}`);
    }
  } catch { /* pictures stay unavailable */ }
  return report.peoplePictures = [...out].sort((a, b) => a[1].localeCompare(b[1]));
}

export function peopleCategory(report, list, query) {
  const name = 'New People (project characters)';
  if (query && !name.toLowerCase().includes(query)) return;
  const b = document.createElement('button');
  b.className = 'data-item others-category';
  b.innerHTML = `<span class="data-name">${esc(name)}</span><span class="picker-id">${people(report)?.length ?? 0}</span>`;
  b.onclick = () => report.nav(PEOPLE_SECTION * 2000);
  list.append(b);
}

export function peopleList(report, list, selected, query, onSelect) {
  const back = document.createElement('button');
  back.type = 'button';
  back.className = 'others-back ghost';
  back.textContent = '← Warren Report sections';
  back.onclick = () => report.nav(0);
  const title = document.createElement('p');
  title.className = 'muted';
  title.textContent = 'New People (project characters)';
  list.append(back, title);
  const all = characters(report);
  if (!all.length) {
    const p = document.createElement('p');
    p.className = 'muted';
    p.textContent = 'No project characters yet. Make one with Art → Create an independent character.';
    list.append(p);
  }
  all.forEach((c, index) => {
    if (query && !`${c.name} #${c.template}`.toLowerCase().includes(query)) return;
    const id = PEOPLE_SECTION * 2000 + index, has = !!entryFor(report, c.template);
    const b = document.createElement('button');
    b.className = `data-item others-entry${selected === id ? ' active' : ''}`;
    b.dataset.index = String(8000 + id);
    b.innerHTML = `<span class="thumb"></span><span class="data-name">${esc(c.name)}${has ? ' <span class="muted">· in People</span>' : ''}</span><span class="picker-id">#${c.template}</span>`;
    b.onclick = () => onSelect(id);
    list.append(b);
  });
}

export function peopleDetail(report, detail, index) {
  const c = characters(report)[index], mods = report.ed.menuMods;
  if (!c) { detail.innerHTML = '<h1>New People</h1><p class="muted">Choose a project character on the left.</p>'; return; }
  if (!mods?.info?.project || !Array.isArray(mods.customPeople)) {
    detail.innerHTML = `<h1>${esc(c.name)}</h1><p class="muted">Open a project to add Warren Report People entries.</p>`;
    return;
  }
  const readOnly = !!report.ed.ctx.readOnly?.();
  const entry = entryFor(report, c.template);
  const options = pictures(report).map(([key, name]) => `<option value="${key}">${esc(name)}</option>`).join('');
  detail.innerHTML = `<div class="data-head"><div><h1>People entry — ${esc(c.name)}</h1><p class="muted">Project character · sheet #${c.template}</p></div></div>
    <p class="hint">Adds this character to the Warren Report’s People list, after the game’s own entries. Needs Steam 1.0.8.0. Save, then Apply project. The game keeps no read mark for these entries, so they never show the “new” badge. Up to 76 can show at once.</p>
    <label class="toggle"><input type="checkbox" data-on ${entry ? 'checked' : ''} ${readOnly ? 'disabled' : ''}> Add a People entry for ${esc(c.name)}</label>
    <div data-fields ${entry ? '' : 'hidden'}>
      <label class="field"><span>List name</span><input type="text" data-k="name" maxlength="40"></label>
      <label class="field"><span>Full name / age</span><input type="text" data-k="full" maxlength="120" placeholder="Ravness Loxaerion, age 24"></label>
      <label class="field"><span>Biography</span><textarea data-k="bio" rows="12" maxlength="4000"></textarea></label>
      <p class="hint">Line breaks are kept. Type {Leader} for the player’s chosen name.</p>
      <label class="field"><span>Show the entry</span><select data-k="show"><option value="army">While ${esc(c.name)} is in the army</option><option value="always">Always</option></select></label>
      <label class="field"><span>Picture</span><select data-k="picture"><option value="0">None</option>${options}</select></label>
      <p class="hint">Pictures come from the game’s own People entries. The character’s own portrait isn’t supported yet.</p>
    </div><p role="alert" class="error"></p>`;
  const fields = detail.querySelector('[data-fields]'), error = detail.querySelector('[role=alert]');
  const changed = () => { report.ed.ctx.onChange(); report.ed.renderList(); };
  const fill = e => {
    for (const input of fields.querySelectorAll('[data-k]')) {
      input.value = String(e?.[input.dataset.k] ?? '');
      input.disabled = readOnly;
    }
  };
  fill(entry);
  detail.querySelector('[data-on]').onchange = event => {
    if (readOnly) return;
    const list = mods.customPeople, at = list.findIndex(p => p.template === c.template);
    if (event.target.checked && at < 0) list.push({ template: c.template, name: c.name.slice(0, 40), full: '', bio: '', show: 'army', picture: 0 });
    if (!event.target.checked && at >= 0) list.splice(at, 1);
    const order = new Map(characters(report).map((x, i) => [x.template, i]));
    list.sort((a, b) => (order.get(a.template) ?? 1e9) - (order.get(b.template) ?? 1e9));
    fields.hidden = !event.target.checked;
    fill(entryFor(report, c.template));
    changed();
  };
  for (const input of fields.querySelectorAll('[data-k]')) {
    input.oninput = input.onchange = () => {
      const e = entryFor(report, c.template);
      if (!e || readOnly) return;
      const key = input.dataset.k;
      e[key] = key === 'picture' ? Number(input.value) : input.value;
      error.textContent = key === 'name' && !input.value.trim() ? 'Enter a list name.' : '';
      changed();
    };
  }
}
