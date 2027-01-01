// The merge window: two projects become a new one. Whatever only one of them changes is simply taken;
// here somebody only decides what both change. The questions come in groups (Equipment, Battles, Story …),
// each with the two values side by side.

import { source } from '../game/source.js';

const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;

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

/** [[key, rows]] in the order in which the keys first appear. */
function grouped(rows, key) {
  const groups = new Map();
  for (const row of rows) {
    const name = key(row);
    if (!groups.has(name)) groups.set(name, []);
    groups.get(name).push(row);
  }
  return [...groups];
}

async function freeName(current) {
  const { projects } = await source.projects();
  const taken = new Set(projects.map(project => project.name.toLowerCase()));
  const base = `Merged - ${current}`;
  let name = base.slice(0, 60).trimEnd();
  for (let number = 2; taken.has(name.toLowerCase()); number++) {
    const suffix = ` ${number}`;
    name = base.slice(0, 60 - suffix.length).trimEnd() + suffix;
  }
  return name;
}

/** Opens the window. Resolves to the name of the new project, or undefined. */
export async function mergeProjects(current, incoming) {
  const choices = Object.create(null);
  const name = el('input', { name: 'project-name', maxlength: 60, required: true, autocomplete: 'off', value: await freeName(current) });
  const status = el('p', { class: 'hint merge-status', role: 'status' });
  const review = el('div', { class: 'merge-review' });
  const cancel = el('button', { type: 'button', class: 'ghost', onclick: () => dialog.close() }, 'Cancel');
  const create = el('button', { type: 'submit', class: 'primary', disabled: true }, 'Create project');
  const all = el('div', { class: 'merge-bulk', hidden: true }, el('span', { class: 'hint' }, 'Answer all with'),
    el('button', { type: 'button', class: 'ghost', onclick: () => answer(plan.conflicts, 'current') }, 'mine'),
    el('button', { type: 'button', class: 'ghost', onclick: () => answer(plan.conflicts, 'incoming') }, 'theirs'));
  const form = el('form', { method: 'dialog' }, el('h2', { id: 'merge-title' }, 'Merge Projects'),
    el('p', { class: 'hint' }, 'Adds ', el('b', {}, incoming), ' to ', el('b', {}, current), ' and saves the result as a new project. Both stay as they are.'),
    el('label', { class: 'merge-name' }, 'Name of the new project', name), status, all, review,
    el('div', { class: 'pd-actions' }, cancel, create));
  const dialog = el('dialog', { class: 'project-dialog merge-dialog', 'aria-labelledby': 'merge-title' }, form);
  let plan;                                             // the last answer of the server
  let busy = false;
  let settled = false;                                  // plan was made with the choices as they are now
  let warned = '';                                      // the Apply problem the user has already seen
  let created;

  const open = () => (plan?.conflicts ?? []).filter(row => !choices[row.id]).length;

  function update() {
    create.disabled = busy || !plan || open() > 0;
    cancel.disabled = name.disabled = busy;
    for (const control of dialog.querySelectorAll('.merge-review input, .merge-review button, .merge-bulk button')) control.disabled = busy;
  }

  function say(text, warn = false) {
    status.textContent = text;
    status.classList.toggle('warn', warn);
  }

  function count() {
    const left = open(), asked = plan.conflicts.length;
    say(!asked ? 'Nothing to decide: the two projects change different things.'
      : left ? `Both projects change the same thing in ${plural(asked, 'place')}. ${left === asked ? 'Choose which one counts.' : `${left} left.`}`
        : 'Everything is decided.');
    for (const box of review.querySelectorAll('[data-left]')) {
      const waiting = box.rows.filter(row => !choices[row.id]).length;
      box.textContent = waiting ? `${waiting} left` : 'done';
      box.classList.toggle('done', !waiting);
    }
  }

  function answer(rows, side) {
    for (const row of rows) {
      choices[row.id] = side;
      const input = review.querySelector(`input[name="${row.id}"][value="${side}"]`);
      if (input) input.checked = true;
    }
    settled = false;
    count();
    update();
  }

  const both = rows => [['mine', 'current'], ['theirs', 'incoming']].map(([text, side]) =>
    el('button', { type: 'button', class: 'ghost small', onclick: () => answer(rows, side) }, `all ${text}`));

  function question(row, field) {
    const labels = { current: 'Mine', incoming: 'Theirs', both: 'Both' };
    return el('fieldset', { class: 'merge-question' },
      el('legend', {}, field || 'Which one counts?', row.original !== null && row.original !== '' ? el('span', { class: 'muted' }, ` · in the game: ${row.original}`) : null),
      row.reason ? el('p', { class: 'hint' }, row.reason) : null,
      el('div', { class: 'merge-options' }, Object.entries(row.options).map(([side, value]) => el('label', { class: 'merge-option' },
        el('input', { type: 'radio', name: row.id, value: side, checked: choices[row.id] === side, onchange: () => answer([row], side) }),
        el('span', {}, el('b', {}, labels[side]), value ? el('span', { class: 'merge-value' }, value) : null)))));
  }

  function show() {
    const groups = grouped(plan.conflicts, row => row.location[0]).map(([title, rows]) => {
      const left = el('span', { class: 'merge-left', 'data-left': true });
      left.rows = rows;
      const things = grouped(rows, row => row.location[1] ?? '').map(([thing, parts]) => el('section', { class: 'merge-thing' },
        thing || parts.length > 1 ? el('div', { class: 'merge-head' }, el('h4', {}, thing), parts.length > 1 ? both(parts) : null) : null,
        parts.map(row => question(row, row.location.slice(2).join(' · ')))));
      return el('details', { class: 'merge-group', open: plan.conflicts.length <= 40 || undefined },
        el('summary', {}, el('span', { class: 'merge-title' }, title), left),
        rows.length > 1 ? el('div', { class: 'merge-all' }, both(rows)) : null, things);
    });
    const listed = (title, rows, note) => rows.length ? el('details', { class: 'merge-more' }, el('summary', {}, title),
      note ? el('p', { class: 'hint' }, note) : null, el('ul', {}, rows.map(row => el('li', {}, row)))) : null;
    all.hidden = plan.conflicts.length < 2;
    review.replaceChildren(...groups, ...[
      listed(`${plural(plan.renumbered.length, 'new number')}`, plan.renumbered, 'Both projects had used the same free numbers. These moved to other ones; everything that refers to them follows.'),
      listed(`Integrated mods in the new project (${plan.mods.length})`, plan.mods),
      listed(`Changed files (${plan.files.length})`, plan.files),
    ].filter(Boolean));
    if (groups.length === 1) review.querySelector('details').open = true;
    count();
  }

  /** Asks the server. An answer can bring up another question, so this runs again before the project is made. */
  async function ask({ check, commit } = {}) {
    const body = { current, incoming, name: name.value.trim(), choices, ...(check && { check }), ...(commit && { commit, token: plan.token }) };
    const result = await source.project('merge', body);
    if (commit) { created = result.project; return; }
    plan = result;
    settled = true;
    show();
  }

  async function run(work, text) {
    if (busy) return;
    busy = true;
    say(text);
    update();
    try { await work(); } catch (error) { say(error.message, true); } finally { busy = false; update(); }
  }

  form.addEventListener('submit', event => {
    event.preventDefault();
    if (create.disabled || !name.reportValidity()) return;
    run(async () => {
      if (!settled || !plan.checked) await ask({ check: true });
      if (open()) return;
      if (plan.applyIssue && plan.applyIssue !== warned) {
        warned = plan.applyIssue;
        say(`This project can be made, but it can't go into the game like this yet: ${warned} Press "Create project" again to make it anyway.`, true);
        return;
      }
      say('Creating the project…');
      await ask({ commit: true });
      dialog.close();
    }, 'Putting the projects together and checking them. This can take a minute or two…');
  });
  dialog.addEventListener('cancel', event => { if (busy) event.preventDefault(); });
  document.body.append(dialog);
  try {
    const closed = new Promise(resolve => dialog.addEventListener('close', resolve, { once: true }));
    dialog.showModal();
    run(() => ask(), 'Comparing the projects…');
    await closed;
    return created;
  } finally {
    dialog.remove();
  }
}
