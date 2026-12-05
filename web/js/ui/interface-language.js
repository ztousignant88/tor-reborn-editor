import { localeNames, messages } from './interface-messages.js';

const english = 'en-us';
let current = english;

export function interfaceLanguage() {
  return current;
}

export function uiText(message, values = {}) {
  if (typeof message !== 'string') return message;
  const translated = messages.get(message)?.[current] ?? message;
  return translated.replace(/\{(\w+)\}/g, (token, key) =>
    Object.hasOwn(values, key) ? String(values[key]) : token);
}

// Capture only the original page markup. Live game data and project names
// are rendered separately and must never be looked up as interface strings.
export function bindInterfaceMarkup(root) {
  const bindings = [];
  const walker = root.ownerDocument.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  for (let node = walker.nextNode(); node; node = walker.nextNode()) {
    if (node.parentElement.closest('script, style, [data-i18n-dynamic]')) continue;
    const original = node.data;
    const key = original.trim();
    if (messages.has(key)) {
      let last = original;
      bindings.push(() => {
        if (node.isConnected && node.data === last) {
          last = original.replace(key, () => uiText(key));
          node.data = last;
        }
      });
    }
  }
  for (const node of root.querySelectorAll('[title], [placeholder], [aria-label]')) {
    if (node.closest('[data-i18n-dynamic]')) continue;
    for (const attr of ['title', 'placeholder', 'aria-label']) {
      const key = node.getAttribute(attr);
      if (messages.has(key)) {
        let last = key;
        bindings.push(() => {
          if (node.isConnected && node.getAttribute(attr) === last) {
            last = uiText(key);
            node.setAttribute(attr, last);
          }
        });
      }
    }
  }
  const update = () => bindings.forEach(apply => apply());
  update();
  return update;
}

export function setInterfaceLanguage(lang) {
  current = Object.hasOwn(localeNames, lang) ? lang : english;
}
