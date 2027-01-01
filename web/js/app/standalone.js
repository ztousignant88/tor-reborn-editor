// "Build Standalone Project": a project as one ZIP that other players extract beside the game, like Rush Mode.
// The server does the work in a process of its own (backend/standalone); this is the window: questions, progress, report.

import { source } from '../game/source.js';

const HEADERS = { 'X-TOR-Editor': '1' };

async function call(route, body) {
  const res = await fetch(`/api/standalone${route}`, body === undefined ? { headers: HEADERS, cache: 'no-store' } : {
    method: 'POST', headers: { ...HEADERS, 'Content-Type': 'application/json' }, body: JSON.stringify(body),
  });
  const data = await res.json().catch(() => ({}));
  if (!res.ok) throw new Error(data.error || `${res.status} ${res.statusText}`);
  return data;
}

function el(tag, attrs = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(attrs)) {
    if (key === 'class') node.className = value;
    else if (key.startsWith('on')) node.addEventListener(key.slice(2), value);
    else if (value !== false && value != null) node.setAttribute(key, value === true ? '' : value);
  }
  node.append(...children.flat().filter(child => child != null && child !== false));
  return node;
}

const plural = (n, word) => `${n.toLocaleString('en')} ${word}${n === 1 ? '' : 's'}`;
const megabytes = bytes => `${(bytes / 1e6).toFixed(bytes < 1e7 ? 1 : 0)} MB`;
const wait = ms => new Promise(resolve => setTimeout(resolve, ms));

const called = mod => `${mod.name} ${mod.version ?? ''}`.trim();

/**
 * A standalone mod somebody extracted beside the game would run instead of the project.
 * Returns '' when there is none, the folder it was moved to, or null to stop.
 */
export async function switchOffStandalone(act, what) {
  const mod = await source.standaloneInstalled();
  if (!mod) return '';
  const name = called(mod);
  if (!confirm(`The standalone mod "${name}" is in this game. While it is there, the game plays it and not ${what}.\n\nSwitch it off and ${act}? Nothing is deleted: its files go into the folder "Switched off - ${name}" beside the game. Move them back to play it again.\n\nOK: switch it off and go on. Cancel: stop, nothing is changed.`)) return null;
  return source.standaloneSwitch(false);
}

/** The line under the top bar while a standalone mod is in the game. */
export function standaloneNotice(bar, info, { restore, refresh, toast }) {
  const mod = info?.standaloneMod;
  bar.hidden = !mod || bar.dataset.closed === called(mod);
  if (bar.hidden) return;
  const act = (text, work) => el('button', { type: 'button', class: 'ghost', onclick: () => work().catch(error => toast(error.message, true)) }, text);
  bar.replaceChildren(el('span', {}, 'The standalone mod ', el('b', {}, called(mod)), ' is in the game. The game plays it, not what you change here.',
    info.applied ? ` It needs the original game files, and “${info.applied}” is still applied.` : ''),
  ...(info.readOnly ? [] : [
    info.applied ? act('Restore originals…', async () => restore()) : null,
    act('Switch the mod off', async () => {
      const folder = await source.standaloneSwitch(false);
      await refresh();
      toast(`${called(mod)} is switched off. Its files are in the folder "${folder}" beside the game. Move them back to play it again.`);
    })].filter(Boolean)),
  el('button', { type: 'button', class: 'ghost', 'aria-label': 'Close', onclick: () => { bar.dataset.closed = called(mod); bar.hidden = true; } }, '×'));
}

/**
 * Asks for the ZIP of a standalone project (or takes the mod beside the game) and opens it as a project.
 * Resolves to { project, about, again }, or null when it was cancelled.
 */
export async function openStandalone({ title, hint }) {
  const beside = await source.standaloneInstalled();
  const status = el('p', { class: 'hint', role: 'status' });
  const picker = el('input', { type: 'file', accept: '.zip,.dat', hidden: true, onchange: () => { if (picker.files[0]) open(picker.files[0]); } });
  const choose = el('button', { type: 'button', class: 'primary', onclick: () => picker.click() }, 'Choose ZIP…');
  const use = beside ? el('button', { type: 'button', onclick: () => open(null) }, `Use the mod in the game: ${called(beside)}`) : null;
  const cancel = el('button', { type: 'button', class: 'ghost', onclick: () => dialog.close() }, 'Cancel');
  const dialog = el('dialog', { class: 'project-dialog', 'aria-labelledby': 'standalone-open-title' }, el('form', { method: 'dialog', onsubmit: event => event.preventDefault() },
    el('h2', { id: 'standalone-open-title' }, title), el('p', { class: 'hint' }, hint), picker, status,
    el('div', { class: 'pd-actions' }, [cancel, use, choose])));
  let result = null, busy = false;
  async function open(file) {
    if (busy) return;
    busy = true;
    status.classList.remove('warn');
    status.textContent = `Opening ${file ? `“${file.name}”` : called(beside)}… Large mods take about 15 seconds.`;
    for (const button of [choose, use, cancel]) if (button) button.disabled = true;
    try {
      result = await source.standaloneOpen(file);
      dialog.close();
    } catch (error) {
      status.textContent = error.message;
      status.classList.add('warn');
    } finally {
      busy = false;
      picker.value = '';
      for (const button of [choose, use, cancel]) if (button) button.disabled = false;
    }
  }
  dialog.addEventListener('cancel', event => { if (busy) event.preventDefault(); });
  document.body.append(dialog);
  try {
    const closed = new Promise(resolve => dialog.addEventListener('close', resolve, { once: true }));
    dialog.showModal();
    choose.focus();
    await closed;
    return result;
  } finally {
    dialog.remove();
  }
}

/** Opens the window for a saved project. Resolves when it is closed. */
export async function buildStandalone(project) {
  const details = await call(`?project=${encodeURIComponent(project)}`);
  const title = el('h2', { id: 'standalone-title' }, 'Build Standalone Project');
  const body = el('div', { class: 'standalone-body' });
  const buttons = el('div', { class: 'pd-actions' });
  const form = el('form', { method: 'dialog' }, title, body, buttons);
  const dialog = el('dialog', { class: 'project-dialog standalone-dialog', 'aria-labelledby': 'standalone-title' }, form);
  let running = false;
  dialog.addEventListener('cancel', event => { if (running) event.preventDefault(); });
  const closed = new Promise(resolve => dialog.addEventListener('close', resolve, { once: true }));
  const button = (text, action, main = false, type = 'button') =>
    el('button', { type, class: main ? 'primary' : 'ghost', ...(action ? { onclick: action } : {}) }, text);
  const close = () => dialog.close();
  const show = (...nodes) => { body.replaceChildren(...nodes.filter(Boolean)); body.scrollTop = 0; };
  let fields = details.fields;

  function questions(problem = '') {
    title.textContent = 'Build Standalone Project';
    const line = (key, label, extra = {}) => el('label', { class: `standalone-${key}` }, label,
      el('input', { name: key, value: fields[key], maxlength: details.limits[key], autocomplete: 'off', spellcheck: 'false', ...extra }));
    const text = (key, label, rows, placeholder = '') => {
      const area = el('textarea', { name: key, rows, maxlength: details.limits[key], placeholder });
      area.value = fields[key];
      return el('label', {}, label, area);
    };
    show(
      el('p', { class: 'hint' }, 'Makes a ZIP of ', el('b', {}, project), ' that you can share. Players extract it beside the game and start playing. '
        + "It holds your changes, never the game's own files."),
      el('div', { class: 'standalone-line' }, line('name', 'Mod name', { required: true }), line('version', 'Version', { required: true }),
        line('author', 'Author', { placeholder: 'The name players see' })),
      text('description', 'Description', 4, 'What is your mod about? This goes into the read me.'),
      text('news', "What's new (optional)", 2),
      line('link', 'Link (optional)', { placeholder: 'https://', inputmode: 'url' }),
      text('credits', 'Other credits (optional)', 2, "What doesn't come from this editor, for example sprites by somebody else"),
      el('section', { class: 'standalone-mods' }, el('h3', {}, 'Integrated mods it uses'),
        details.mods.length ? el('ul', {}, details.mods.map(mod => el('li', {}, mod))) : el('p', { class: 'hint' }, 'None.'),
        el('p', { class: 'hint' }, `The read me says "Built with TO:R Editor"${details.mods.length ? ' and has this list' : ''}.`)),
      details.contains.length ? el('section', { class: 'standalone-mods' }, el('h3', {}, 'Mods by others in it'),
        el('ul', {}, details.contains.map(mod => el('li', {}, mod))), el('p', { class: 'hint' }, 'The read me names them and their authors.')) : null,
      details.leftOut.length ? el('p', { class: 'standalone-note' }, `${details.leftOut.join(' and ')} can't be part of a standalone project and will be left out.`) : null,
      problem ? el('p', { class: 'standalone-note error', role: 'alert' }, problem) : null);
    buttons.replaceChildren(button('Cancel', close), button('Build ZIP', null, true, 'submit'));
  }

  form.addEventListener('submit', event => {
    event.preventDefault();
    if (running) return;
    fields = Object.fromEntries(new FormData(form));
    build(() => call('/build', { project, fields }));
  });

  async function build(start) {
    running = true;
    title.textContent = 'Building the ZIP';
    const meter = el('progress', { value: 0, max: 100, 'aria-label': 'Build progress' });
    const percent = el('span', { class: 'apply-percent' }, '0%');
    const phase = el('p', { class: 'apply-phase', role: 'status' }, 'Starting');
    const stop = button('Cancel', () => { stop.disabled = true; if (id) call('/cancel', { id }).catch(() => {}); });
    let id;
    show(el('p', {}, el('b', {}, project)), el('div', { class: 'apply-progress-row' }, meter, percent), phase,
      el('p', { class: 'hint' }, 'Small projects take a few seconds, large ones up to three minutes. The game is not changed.'));
    buttons.replaceChildren(stop);
    try {
      ({ id } = await start());
      if (stop.disabled) call('/cancel', { id }).catch(() => {});
      for (let missed = 0; ;) {
        let state;
        try { state = await call(`/status?id=${id}`); missed = 0; } catch (error) {
          if (++missed > 20) throw error;
          await wait(500);
          continue;
        }
        if (state.state === 'failed') throw new Error(state.message);
        meter.value = state.percent;
        percent.textContent = `${state.percent}%`;
        if (phase.textContent !== state.message) phase.textContent = state.message;
        if (state.state === 'complete') { running = false; return report(state.result, id); }
        await wait(300);
      }
    } catch (error) {
      running = false;
      questions(error.message);
      body.lastElementChild?.scrollIntoView({ block: 'end' });
    }
  }

  function report(result, id) {
    title.textContent = 'Your ZIP is ready';
    const page = el('textarea', { readonly: true, rows: Math.min(10, result.page.split('\n').length + 1), 'aria-label': 'Text for your mod page' });
    page.value = result.page;
    const copied = el('span', { class: 'hint', role: 'status' });
    const copy = button('Copy', async () => {
      try { await navigator.clipboard.writeText(result.page); } catch { page.select(); document.execCommand('copy'); }
      copied.textContent = 'Copied.';
    });
    const said = el('p', { class: 'standalone-note error', role: 'alert', hidden: true });
    const folder = button('Open folder', () => call('/reveal', { id }).catch(error => { said.textContent = error.message; said.hidden = false; }), true);
    show(
      el('p', { class: 'standalone-file' }, el('b', {}, result.file.split(/[\\/]/).pop()), ` (${megabytes(result.size)})`, el('br'),
        el('span', { class: 'muted' }, result.file)),
      result.published ? null : el('p', { class: 'standalone-note' }, "Test build: the loader in this ZIP hasn't been published yet. Try it yourself, but don't share it."),
      result.private.length ? el('div', { class: 'standalone-note' }, el('b', {}, 'Look at this before you share it.'),
        ' These texts could say something about you or your computer:',
        el('ul', {}, result.private.map(([where, text]) => el('li', {}, el('code', {}, text), ` in ${where}`)))) : null,
      result.leftOut.length ? el('p', { class: 'standalone-note' }, `Left out: ${result.leftOut.join(', ')}.`) : null,
      el('ul', { class: 'standalone-facts' },
        el('li', {}, `It changes ${plural(result.changed - result.new, 'game file')}${result.new ? ` and adds ${plural(result.new, 'new one')}` : ''}.`),
        el('li', {}, `Test build passed: all ${plural(result.compared, 'file')} made from the ZIP are the same as with "Apply project to the game".`),
        el('li', {}, `Players need ${megabytes(result.space)} of free space for the changed files. Their original files stay as they are.`),
        el('li', {}, 'To try it yourself, first use "Restore originals…" in the Files menu, then extract the ZIP beside the game.')),
      el('section', { class: 'standalone-mods' }, el('h3', {}, 'For your mod page'),
        el('p', { class: 'hint' }, 'Please put this text on the page where you share the mod.'), page, el('div', { class: 'standalone-copy' }, copy, copied)),
      said);
    buttons.replaceChildren(button('Back', () => questions()), button('Done', close), folder);
    folder.focus();
  }

  document.body.append(dialog);
  try {
    questions();
    dialog.showModal();
    form.elements.name.select();
    // The page was reloaded while a build was going on: show that one again.
    if (details.running) build(async () => ({ id: details.running }));
    await closed;
  } finally {
    dialog.remove();
  }
}
