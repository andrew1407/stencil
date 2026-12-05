// Every page that owns a <select> enhances it at load — one native list left behind is one
// OS-drawn popup covering the panel. Each page module runs in the rig over a document holding one
// select, and must have wrapped it (src/lib/control/customSelect.js marks what it enhanced).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';

const nativeSelect = () => {
  const host = stubEl('div');
  const select = stubEl('select', { _value: 'a', options: [{ value: 'a', textContent: 'A' }], parentNode: host });
  host.insertBefore = () => {};
  return select;
};

for (const [page, setup] of [
  ['popup/popup', () => {}],
  ['crop/crop', () => {}],
  ['options/options', (rig) => { rig.byId('pin-show-server').closest = () => ({}); }],
]) {
  test(`${page} enhances the selects on its page`, async () => {
    const rig = installPopupRig({ page: `src/${page}.html` });
    try {
      setup(rig);
      const select = nativeSelect();
      const docQsa = rig.doc.querySelectorAll;
      rig.doc.querySelectorAll = (sel) => (sel === 'select' ? [select] : docQsa(sel));
      await import(`../../../src/${page}.js`);
      assert.equal(select.dataset.csEnhanced, '1');
      assert.ok(select.classList.contains('cs-native'), 'the native control is kept, hidden by the theme');
    } finally {
      await new Promise((r) => setTimeout(r, 50));
      rig.restore();
    }
  });
}
