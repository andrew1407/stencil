// The top reveal band against a shown selection overlay (js/ui/fullscreen/triggers.js, panels.js): with the strip away
// it spans the overlay at the top edge, so a hover there reveals the strip; revealed, it shrinks to its edge and the
// overlay keeps the strip up as the strip does, so the band never lies over the overlay's buttons.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';
import { createFsPanels } from '../../../js/ui/fullscreen/panels.js';
import { syncFsTriggers, FS_TOP_TRIGGER_PX } from '../../../js/ui/fullscreen/triggers.js';

const GRACE_MS = 400;

const setup = (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const raf = globalThis.requestAnimationFrame;
  globalThis.requestAnimationFrame = (fn) => { fn(); return 0; };
  t.after(() => { globalThis.requestAnimationFrame = raf; });
  const sel = doc.getElementById('fs-selection-panel');
  sel.style.display = 'block';
  sel.getBoundingClientRect = () => ({ top: 0, bottom: 52, left: 0, right: 1280, width: 1280, height: 52 });
  const fsControlsPanel = doc.getElementById('fs-controls-panel');
  const panels = createFsPanels({
    fsControlsPanel, fsPointsPanel: doc.getElementById('fs-points-panel'), showPoints: () => {}, dust: () => false,
  });
  return { doc, sel, fsControlsPanel, panels, band: () => doc.getElementById('fs-top-trigger').style.height };
};
const shown = (el) => el.classList.contains('fs-panel-visible');

test('the band spans the overlay while the strip is away, and shrinks to its edge once the strip is revealed', (t) => {
  const { sel, panels, band } = setup(t);
  syncFsTriggers();
  assert.equal(band(), '52px', 'the overlay at the top edge reveals the strip');
  panels.showControlsPanel();
  sel.getBoundingClientRect = () => ({ top: 280, bottom: 332, left: 0, right: 1280, width: 1280, height: 52 });
  syncFsTriggers();
  assert.equal(band(), '8px', 'the overlay under the strip is not covered (its buttons stay clickable)');
  sel.style.display = 'none';
  panels.hideControlsPanel();
  t.mock.timers.tick(GRACE_MS);
  assert.equal(band(), `${FS_TOP_TRIGGER_PX}px`);
});

test('the overlay keeps the revealed strip up, and leaving it lets the strip go', (t) => {
  const { sel, fsControlsPanel, panels } = setup(t);
  panels.showControlsPanel();
  panels.hideControlsPanel();   // the pointer left the strip…
  sel.dispatch('mouseenter');   // …for the overlay under it
  t.mock.timers.tick(GRACE_MS);
  assert.ok(shown(fsControlsPanel), 'the strip stays');
  sel.dispatch('mouseleave');
  t.mock.timers.tick(GRACE_MS);
  assert.ok(!shown(fsControlsPanel), 'the strip goes once the pointer leaves both');
});
