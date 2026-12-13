// The filter rows' width contract, in two halves:
//   1. lib/highlight/fitWidest.js — a dropdown is pinned to the WIDEST of its own options so a label swap
//      cannot resize and shove the row; Node has no layout engine, so the stub below carries
//      exactly the surface the module touches, with a fake type metric for the font.
//   2. The options page calls it on its search-mode list.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { pinToWidestOption } from '../../src/lib/highlight/fitWidest.js';

// ── Stub DOM ────────────────────────────────────────────────────────────────
// A custom-select trigger whose label is 7px a character and re-syncs on value set.
const CHAR_PX = 7;

const makeSelect = (labels, { widthOf = (t) => t.length * CHAR_PX } = {}) => {
  const name = {
    text: '',
    styleAttr: '',
    style: { cssText: '', minWidth: '' },
    // A style write goes to the same place the attribute does, so restore/read agree.
    getAttribute: () => name.styleAttr,
    setAttribute: (_, v) => { name.styleAttr = v; name.style.cssText = v; },
    get offsetWidth() { return widthOf(name.text); },
  };
  const options = labels.map(([value, textContent]) => ({ value, textContent }));
  const select = {
    options,
    _value: options[0].value,
    get value() { return select._value; },
    set value(v) {
      select._value = v;
      const opt = options.find((o) => o.value === v);
      name.text = opt ? opt.textContent : '';
    },
    closest: (sel) => (sel === '.accent-dd' ? wrap : null),
  };
  const wrap = { querySelector: (sel) => (sel === '.accent-dd-name' ? name : null) };
  select.value = options[0].value;          // seed the label, as enhanceSelect's sync does
  return { select, name };
};

const MODES = [['common', 'Name + keywords'], ['names', 'Names only'], ['keywords', 'Keywords only']];

// One row per reason a guessed px floor fails: the showing label, the font, a translation.
const GERMAN = [['common', 'Name + keywords'], ['names', 'Nur Namen'], ['keywords', 'Schlüsselwörter und Namen']];
const WIDEST = [
  ['the widest option, not the showing one', MODES, 'names', 1, 'Name + keywords'],
  ['the widest label and not a pixel more', MODES, 'common', 1, 'Name + keywords'],
  ['wider at a bigger font', MODES, 'common', 2, 'Name + keywords'],
  ['a longer translated label, wherever it sits', GERMAN, 'common', 1, 'Schlüsselwörter und Namen'],
];
test('the pin is the widest option\'s own width at the real font', () => {
  for (const [what, labels, showing, scale, widest] of WIDEST) {
    const { select, name } = makeSelect(labels, { widthOf: (t) => t.length * CHAR_PX * scale });
    select.value = showing;
    const pinned = pinToWidestOption(select);
    assert.equal(pinned, widest.length * CHAR_PX * scale, what);
    assert.equal(name.style.minWidth, `${pinned}px`, what);
    select.value = labels.find(([, text]) => text === widest)[0];
    assert.equal(name.offsetWidth, pinned, `${what}: the widest label exactly fills it`);
  }
});

test('the width is stable across every label swap', () => {
  const { select, name } = makeSelect(MODES);
  const pinned = pinToWidestOption(select);
  // What the control ends up at: its own label, floored by the pin.
  const widthNow = () => Math.max(parseFloat(name.style.minWidth), name.offsetWidth);
  for (const [value] of MODES) {
    select.value = value;
    assert.equal(widthNow(), pinned, `${value} resized the control`);
  }
});

test('the walk leaves the selection and the inline style exactly as it found them', () => {
  const { select, name } = makeSelect(MODES);
  name.setAttribute('style', 'color: red;');
  select.value = 'keywords';
  pinToWidestOption(select);
  assert.equal(select.value, 'keywords', 'the user\'s choice survives the measurement');
  assert.match(name.styleAttr, /color: red;/, 'and so does whatever style was there');
  assert.doesNotMatch(name.styleAttr, /visibility:\s*hidden/, 'the measuring style is undone');
});

test('an un-enhanced select is a no-op, not a crash', () => {
  assert.equal(pinToWidestOption(null), 0);
  assert.equal(pinToWidestOption({ options: [], closest: () => null }), 0);
});

// ── The pages keep their side of it ─────────────────────────────────────────

// options.js is the boot module no rig loads; the filter row's CSS is held by tests/pins/css.json.
test('the options page pins the search-mode list', () => {
  const js = readFileSync(new URL('../../src/options/options.js', import.meta.url), 'utf8');
  assert.match(js, /pinToWidestOption\(pinSearchModeEl\)/, 'the fixed three-label list is pinned to its widest label');
});
