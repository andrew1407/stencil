// A standalone checkbox ticked under creed, destiny, playstencil or feelstencil (lib/skin/checks.css under each skin's
// chrome.css) draws its tick and its lit rim, as the browser's css/skin/checks.css does: the skin's :checked rule
// outranks the shared slot's `background` shorthand, which would otherwise clear the tick image and the rim colour.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, topLevel } from '../../helpers/skinSheets.js';

// [ids, classes/attributes/pseudo-classes, types/pseudo-elements]; :is/:not/:has take their most specific argument.
const specificity = (sel) => {
  const s = [0, 0, 0];
  let i = 0;
  const add = (v) => { for (let k = 0; k < 3; k++) s[k] += v[k]; };
  const max = (list) => topLevel(list).map(specificity).reduce((a, b) => (a.join() >= b.join() ? a : b), [0, 0, 0]);
  while (i < sel.length) {
    const c = sel[i];
    if (c === '#') { s[0]++; i++; while (/[\w-]/.test(sel[i] ?? '')) i++; }
    else if (c === '.') { s[1]++; i++; while (/[\w-]/.test(sel[i] ?? '')) i++; }
    else if (c === '[') { s[1]++; i = sel.indexOf(']', i) + 1; }
    else if (c === ':') {
      const el = sel[i + 1] === ':';
      const name = /^::?([\w-]+)/.exec(sel.slice(i))[1];
      i += name.length + (el ? 2 : 1);
      let arg = null;
      if (sel[i] === '(') {
        let depth = 0, j = i;
        for (; j < sel.length; j++) { depth += sel[j] === '(' ? 1 : sel[j] === ')' ? -1 : 0; if (!depth) break; }
        arg = sel.slice(i + 1, j); i = j + 1;
      }
      if (el) s[2]++;
      else if (['is', 'not', 'has'].includes(name)) add(max(arg));
      else if (name !== 'where') s[1]++;
    } else if (/[a-z*]/i.test(c)) { if (c !== '*') s[2]++; i++; while (/[\w-]/.test(sel[i] ?? '')) i++; }
    else i++;
  }
  return s;
};
const outranks = (a, b) => a.join(',').localeCompare(b.join(','), undefined, { numeric: true }) > 0;

// The one rule whose selector list holds `sel`, with its declarations.
const ruleOf = (css, sel) => {
  const flat = css.replace(/\/\*[\s\S]*?\*\//g, '');
  for (const [, head, body] of flat.matchAll(/([^{}]+)\{([^{}]*)\}/g))
    if (topLevel(head.replace(/\s+/g, ' ')).includes(sel)) return { sel, body };
  return null;
};

test('specificity reads :where as nothing and :not/:is as their argument', () => {
  assert.deepEqual(specificity('input[type="checkbox"]:not(.chk > input)'), [0, 2, 2]);
  assert.deepEqual(specificity('input[type="checkbox"]:where(:not(.chk > input))'), [0, 1, 1]);
  assert.deepEqual(specificity(':root:is([data-skin="creed"], [data-skin="destiny"]) input:not(#_)'), [1, 2, 1]);
});

for (const skin of ['creed', 'destiny', 'playstencil', 'feelstencil']) {
  test(`${skin}: a ticked standalone checkbox draws its tick and its lit rim`, () => {
    const shared = read('src/lib/skin/checks.css');
    const base = topLevel(shared.match(/([^{}]+)\{[^{}]*vertical-align/)[1].replace(/\s+/g, ' ').trim())[0];
    assert.match(ruleOf(shared, base).body, /background:/, 'the slot paints its well with the shorthand');
    const checked = ruleOf(read(`src/lib/${skin}/chrome.css`), `:root[data-skin="${skin}"] input[type="checkbox"]:checked`);
    assert.ok(checked, 'the skin ticks a checkbox');
    assert.match(checked.body, /--box-tick: (url\("data:image\/svg\+xml|var\(--(ps|fl)-tick\))/, 'the tick');
    assert.match(checked.body, /background(-image)?: [^;]*var\(--box-tick\)/, '…drawn');
    assert.match(checked.body, /border-color: var\(--(cr-frame|ds-glow|ps-ink|fl-tile-lo)\)/, 'the lit rim');
    // skin/checks.css loads after the skin's chrome.css, so the :checked rule must outrank it outright.
    assert.ok(outranks(specificity(checked.sel), specificity(base)),
      `${checked.sel} ${specificity(checked.sel)} must outrank ${base} ${specificity(base)}`);
  });
}

// The dead tile's `background: … !important` drops every image, so the shared rule puts the mark back over it.
test('a disabled box or radio that is on keeps its mark over the dead tile', () => {
  const shared = read('src/lib/skin/checks.css');
  const on = (type) => `:root:is([data-skin="creed"], [data-skin="destiny"], [data-skin="playstencil"], [data-skin="feelstencil"]) input[type="${type}"]:checked:disabled`;
  assert.match(ruleOf(shared, on('checkbox')).body, /background-image: var\(--box-tick\) !important/);
  assert.match(ruleOf(shared, on('radio')).body, /background-image: var\(--box-dot\) !important/);
  for (const skin of ['creed', 'destiny', 'playstencil', 'feelstencil']) {
    const chosen = ruleOf(read(`src/lib/${skin}/chrome.css`), `:root[data-skin="${skin}"] input[type="radio"]:checked:not(#_)`);
    assert.match(chosen.body, /--box-dot: radial-gradient/, skin);
  }
});
