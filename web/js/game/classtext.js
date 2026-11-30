import { view } from '../lib/pakd.js';

export const CLASS_TEXT_ENTRY = 15;
export const CLASS_TEXT_PREFIX = 'CLASS_TEXT_DATA_CLASS';

export function classTextCount(data) {
  if (!data || data.length < 16) return 0;
  const header = view(data);
  const count = header.getUint32(4, true);
  const start = header.getUint32(8, true);
  return start >= 16 && header.getUint32(12, true) === 40 && start + count * 40 <= data.length ? count : 0;
}

/** Find saved or newly authored strings the game's class index cannot yet find. */
export function missingClassTextLinks(data, classes, hasText) {
  const count = classTextCount(data);
  if (!count) return [];
  const index = view(data);
  const start = index.getUint32(8, true);
  const names = new Set(), descriptions = new Set();
  for (let i = 0; i < classes.count; i++) {
    const row = view(classes.row(i));
    names.add(row.getUint16(0xB2, true));
    descriptions.add(row.getUint16(0xB4, true));
  }
  const links = [];
  for (const [ids, offset, suffix] of [[names, 8, 'MALE'], [names, 16, 'FEMALE'], [descriptions, 24, 'HELP']]) {
    for (const id of ids) {
      if (id >= count) continue;
      const record = start + id * 40;
      const pointer = index.getBigUint64(record + offset, true);
      if (pointer >= BigInt(data.length) || (pointer && data[Number(pointer)] !== 0)) continue;
      const key = CLASS_TEXT_PREFIX + String(id).padStart(4, '0') + '_' + suffix;
      if (hasText(key)) links.push({ record, offset, key });
    }
  }
  return links;
}

/** Append only missing keys so existing strings and other class metadata stay intact. */
export function linkClassText(data, links) {
  const encoder = new TextEncoder();
  const strings = links.map(({ key }) => encoder.encode(key + '\0'));
  const size = data.length + strings.reduce((total, bytes) => total + bytes.length, 0);
  const out = new Uint8Array(Math.ceil(size / 16) * 16);
  out.set(data);
  const index = view(out);
  let cursor = data.length;
  links.forEach(({ record, offset }, i) => {
    // Stock placeholders use 15 in their first word. Named records use zero.
    if (index.getBigUint64(record, true) === 15n) index.setBigUint64(record, 0n, true);
    index.setBigUint64(record + offset, BigInt(cursor), true);
    out.set(strings[i], cursor);
    cursor += strings[i].length;
  });
  return out;
}
