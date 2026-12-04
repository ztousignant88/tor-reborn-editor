// Only interpret the annotation on editor-authored labels. Names supplied by
// the game or a project can contain parentheses of their own.
export function displayLabel(label) {
  return label.replace(/\s*\(likely\)/gi, '').replace(/,\s*likely\)/gi, ')');
}

export function labelHelp(label, help = '') {
  if (displayLabel(label) === label || /\blikely\b/i.test(help)) return help;
  return [help, 'Likely interpretation.'].filter(Boolean).join('\n');
}
