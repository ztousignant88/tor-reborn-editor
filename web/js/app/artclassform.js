import { CHARACTER_TYPES } from '../game/artnewcharacter.js';
import { source } from '../game/source.js';
import { artFiles } from '../game/artassets.js';

function option(select, value, label) {
  select.add(new Option(label, value));
}

export async function classForm(importer, host) {
  const info = await source.info();
  if (!info.classImportVersion) throw new Error('Restart the updated editor to create classes.');
  const tables = importer.viewer.ctx.tables();
  host.innerHTML = `<div class="art-import-fields">
    <label>Class name<input data-character-name maxlength="80" placeholder="Samurai" required></label>
    <label>Female class name (optional)<input data-female-name maxlength="80" placeholder="Same as class name"></label>
    <label>Copy class rules from<select data-class></select></label>
    <label>Class description<textarea data-class-description maxlength="1000" rows="3" required></textarea></label>
    <label>Artwork<select data-class-look><option value="base">Keep the base class artwork</option>
      <option value="saved">Use a project character’s artwork</option><option value="import">Import my own artwork</option></select></label>
    <label data-saved-look hidden>Project character<select data-saved-character></select></label></div>
    <label class="check"><input type="checkbox" data-share-mark checked> Use the base class mark when its mark can be assigned</label>
    <section data-upload-look hidden><div class="art-import-fields">
      <label>Body layout<select data-character-type></select></label>
      <label data-other-appearance hidden>Base appearance<select data-actor></select></label>
      <label>Palette<select data-palette></select></label>
      <input type="hidden" data-template></div>
      <p class="hint">Use sheets laid out for the selected body. The importer creates a project appearance for the class and generates its class-list icon from the standing pose.</p>
      <div data-new-art-inputs></div>
      <label class="check"><input type="checkbox" data-keep-body> Use the base appearance for any body sheets I leave empty</label></section>
    <button type="button" data-build>Preview new class</button>`;
  const $ = s => host.querySelector(s);
  const donor = $('[data-class]'), type = $('[data-character-type]'), actors = $('[data-actor]');
  for (const c of tables.lists.class) {
    if (c.id > 0 && tables.className(c.id)) option(donor, c.id, tables.className(c.id) + ' (#' + c.id + ')');
  }
  const saved = info.customCharacters ?? [];
  for (const c of saved) option($('[data-saved-character]'), c.template, c.name + ' (#' + c.template + ')');
  $('[data-class-look] option[value=saved]').disabled = !saved.length;
  for (const t of CHARACTER_TYPES) option(type, t.id, t.label);
  tables.palettes.forEach((p, i) => option($('[data-palette]'), i, i ? 'Palette ' + i : 'Player palette'));
  let files;
  const updateBody = async () => {
    const layout = CHARACTER_TYPES.find(t => t.id === type.value);
    $('[data-other-appearance]').hidden = !!layout.actor;
    if (layout.actor) actors.value = layout.actor;
    await importer.loadNewCharacterArt(files);
  };
  const updateMode = async () => {
    importer.invalidate();
    const mode = $('[data-class-look]').value;
    $('[data-saved-look]').hidden = mode !== 'saved';
    $('[data-upload-look]').hidden = mode !== 'import';
    if (mode !== 'import') return;
    if (!files) {
      files = await artFiles('characters');
      for (const f of files.filter(f => !/\d\d\.dat$/i.test(f.path))) {
        const actor = f.path.split('/').pop().replace(/\.dat$/i, '');
        option(actors, actor, actor.replace(/_/g, ' '));
      }
    }
    await updateBody();
  };
  for (const field of host.querySelectorAll('input,select,textarea')) {
    field.addEventListener(field.matches('textarea,input:not([type=checkbox])') ? 'input' : 'change', () => importer.invalidate());
  }
  const run = fn => async () => { try { await fn(); } catch (e) { importer.status(e.message, true); } };
  $('[data-class-look]').onchange = run(updateMode);
  type.onchange = run(updateBody);
  actors.onchange = run(() => importer.loadNewCharacterArt(files));
  $('[data-build]').onclick = () => importer.build();
  importer.status('Choose a base class, enter the in-game text and preview the result.');
}
