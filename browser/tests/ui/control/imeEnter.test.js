// Enter in a field that takes free text, pressed while an input method is composing, confirms the candidate and
// nothing else: no keyword is added (js/ui/meta/keywordChips.js) and no line is renamed (js/ui/panel/lines/nameEdit.js)
// from a half-composed word. The same key outside a composition commits, as it always did.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../helpers/menuDom.js';

const doc = installMenuDom();
globalThis.window = { addEventListener() {}, removeEventListener() {} };
globalThis.matchMedia = () => ({ matches: true });
globalThis.getComputedStyle = () => ({ display: 'block' });
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { keywordChipsField } = await import('../../../js/ui/meta/keywordChips.js');
const { editLineName } = await import('../../../js/ui/panel/lines/nameEdit.js');

// Each field: mounted holding a half-composed word, with `key(ev)` to press on it and `held()` what it has committed.
const FIELDS = {
  'the keywords field': () => {
    const field = keywordChipsField({ placeholder: 'word' });
    doc.body.innerHTML = `<div>${field.markup('kw')}${field.footer('kw')}</div>`;
    const api = field.wire('kw');
    api.set([]);
    const input = doc.getElementById('kw-input');
    input.value = 'にほん';
    return { key: (ev) => input.dispatch('keydown', ev), held: () => doc.getElementById('kw-chips').children.length };
  },
  'a line\'s name': () => {
    doc.body.innerHTML = '<div><span class="lines-name"></span></div>';
    const cell = doc.querySelector('.lines-name');
    const app = { lines: [{ points: [], name: '' }], compareReadOnly: () => false, saveHistory() {}, renderer: { redraw() {} },
      lineList: { update() {} }, storage: { saveSoon() {} }, updateButtons() {} };
    editLineName(app, cell, 0);
    const input = cell.querySelector('input');
    input.value = 'にほん';
    return { key: (ev) => input.dispatch('keydown', ev), held: () => (app.lines[0].name ? 1 : 0) };
  },
};

for (const [name, mount] of Object.entries(FIELDS)) {
  test(`${name}: Enter during a composition commits nothing and is left to the input method`, () => {
    const f = mount();
    const ev = f.key({ key: 'Enter', isComposing: true, preventDefault() { this.prevented = true; } });
    assert.equal(f.held(), 0, 'the half-composed word is not taken');
    assert.ok(!ev.prevented, 'the candidate is confirmed by the browser');
  });
  test(`${name}: Enter with nothing composing commits what is typed`, () => {
    const f = mount();
    f.key({ key: 'Enter', isComposing: false });
    assert.equal(f.held(), 1);
  });
}
