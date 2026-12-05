// src/lib/tip/content.js is a rule-for-rule PORT of browser/js/ui/tip/content.js. Its
// behavioural cases (parse/render, keycaps, platform key vocabulary) live in
// browser/tests/ui/tip/tipContent.test.js; portParity.test.js pins the two sources identical.
// What remains here is the extension's wiring: every page shows its controls' tips as that markup.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { themeCss } from '../../helpers/sources.js';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';
import { renderTip } from '../../../src/lib/tip/content.js';

test('the tooltip CSS styles every part the content model renders, as markup, never flat text', () => {
  const css = themeCss();
  for (const cls of ['.tip-head', '.tip-title', '.tip-keys', '.tip-key', '.tip-plus',
    '.tip-rows', '.tip-term', '.tip-desc', '.tip-bullets', '.tip-hint', '.tip-note']) {
    assert.ok(css.includes(cls), `${cls} is styled`);
  }
  assert.ok(!/#app-tooltip\s*\{[^}]*white-space:\s*pre-line/.test(css),
    'the flat-text fallback is gone — the tooltip is real markup now');
});

// The one shared tooltip node, once the first page has made it.
let tipEl = null;
const hoverShows = async (rig, text) => {
  const el = stubEl('button');
  el.dataset.title = text;
  el.closest = (sel) => (sel.includes('[data-title]') ? el : null);
  rig.doc.fire('pointerover', { target: el, clientX: 5, clientY: 5 });
  await new Promise((r) => setTimeout(r, 400));
  tipEl ||= rig.doc.body.children.find((c) => c.id === 'app-tooltip');
  return tipEl;
};

// Every page of the extension has to wire it up, or its controls keep the native popup.
for (const [page, setup] of [
  ['popup/popup', () => {}],
  ['crop/crop', () => {}],
  ['options/options', (rig) => { rig.byId('pin-show-server').closest = () => ({}); }],
]) {
  test(`${page}: hovering a control shows its tip rendered through the content model`, async () => {
    const rig = installPopupRig({ page: `src/${page}.html` });
    try {
      setup(rig);
      await import(`../../../src/${page}.js`);
      const text = `Rescan ${page} (Ctrl+R)`;
      const tip = await hoverShows(rig, text);
      assert.ok(tip, 'a tooltip node exists');
      assert.equal(tip.innerHTML, renderTip(text));
      assert.match(tip.innerHTML, /class="tip-/);
      assert.ok(tip.classList.contains('visible'));
      rig.doc.fire('pointerdown', {});
    } finally {
      await new Promise((r) => setTimeout(r, 50));
      rig.restore();
    }
  });
}
