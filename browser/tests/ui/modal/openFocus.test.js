// A window opening puts the caret in a field only through modal/shell.js focusOnOpen, which leaves it out where a
// focused field raises a soft keyboard (utils/dom.js opensSoftKeyboard). Pinned: no wireModalShell onOpen focuses
// anything itself; the chat panel's open and a dropdown's search ask the same rule.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync } from 'node:fs';
import { join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';

const UI = fileURLToPath(new URL('../../../js/ui/', import.meta.url));
const walk = (dir) => readdirSync(dir, { withFileTypes: true })
  .flatMap((d) => (d.isDirectory() ? walk(join(dir, d.name)) : d.name.endsWith('.js') ? [join(dir, d.name)] : []));

// The arrow body after `onOpen:`, braces balanced; a bare expression body runs to the line's end.
const onOpenBodies = (src) => {
  const out = [];
  for (let at = src.indexOf('onOpen:'); at !== -1; at = src.indexOf('onOpen:', at + 1)) {
    const arrow = src.indexOf('=>', at);
    let i = arrow + 2;
    while (src[i] === ' ') i++;
    if (src[i] !== '{') { out.push(src.slice(i, src.indexOf('\n', i))); continue; }
    let depth = 0;
    const start = i;
    for (; i < src.length; i++) {
      if (src[i] === '{') depth++;
      else if (src[i] === '}' && --depth === 0) break;
    }
    out.push(src.slice(start, i + 1));
  }
  return out;
};

test('no window focuses a field from its onOpen: the caret goes in through focusOnOpen', () => {
  const offenders = [];
  for (const file of walk(UI)) {
    const src = readFileSync(file, 'utf8');
    if (!src.includes('wireModalShell(')) continue;
    for (const body of onOpenBodies(src)) if (/\.focus\(/.test(body)) offenders.push(relative(UI, file));
  }
  assert.deepEqual(offenders, []);
});

for (const [file, field] of [['chat/panel/openState.js', 'input'], ['control/customSelect.js', 'st.searchInput']]) {
  test(`${file} opens without the caret where a focused field raises a soft keyboard`, () => {
    const src = readFileSync(join(UI, file), 'utf8');
    const call = `${field}.focus()`;
    const lines = src.split('\n').filter((l) => l.includes(call));
    assert.ok(lines.length > 0, `${file} still focuses ${field}`);
    assert.deepEqual(lines.filter((l) => !l.includes(`opensSoftKeyboard(${field})`)), []);
  });
}
