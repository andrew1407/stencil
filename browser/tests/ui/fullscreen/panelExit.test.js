// A fullscreen panel on its way out is out of reach until its exit has played (js/ui/fullscreen/panels.js):
// a band hovered mid-exit used to call it back, and the exit's own end then dropped it — a blink in and out. The top
// band spans a shown selection overlay while the strip is away, and the overlay keeps the revealed strip up.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';
import { createFsPanels } from '../../../js/ui/fullscreen/panels.js';
import { FOLD_DUST_OUT_MS } from '../../../js/ui/motion.js';
import { syncFsTriggers, FS_TOP_TRIGGER_PX } from '../../../js/ui/fullscreen/triggers.js';

const GRACE_MS = 400;
const shown = (el) => el.classList.contains('fs-panel-visible');

const setup = (t, poured) => {
  const doc = installDom({ autoCreateById: true });
  doc.getElementById('fs-selection-panel').style.display = 'none';
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const calls = [];
  let landed = null;
  const dust = (panel, dock, hiding, inMs, onLanded) => {
    calls.push(hiding);
    if (hiding) landed = onLanded;
    return poured ? 'poured' : true;
  };
  const fsControlsPanel = doc.getElementById('fs-controls-panel');
  const panels = createFsPanels({ fsControlsPanel, fsPointsPanel: doc.getElementById('fs-points-panel'), dust });
  return { panels, strip: fsControlsPanel, calls, land: () => landed() };
};

for (const poured of [false, true]) {
  test(`a band hovered mid-exit reveals nothing until the exit has played (${poured ? 'poured' : 'dust'})`, (t) => {
    const { panels, strip, calls, land } = setup(t, poured);
    panels.showControlsPanel();
    panels.hideControlsPanel();
    t.mock.timers.tick(GRACE_MS + 10);
    panels.showControlsPanel();
    assert.deepEqual(calls, [false, true], 'no second flight in mid-exit');
    assert.ok(strip.classList.contains('fs-panel-leaving'), 'still leaving');
    panels.hideControlsPanel();   // the pointer off the band again: the exit is not cut short
    t.mock.timers.tick(GRACE_MS);
    assert.ok(shown(strip), 'the first exit plays on');
    if (poured) land(); else t.mock.timers.tick(FOLD_DUST_OUT_MS);
    assert.ok(!shown(strip) && !panels.controls.isShown(), 'gone once it has played');
    panels.showControlsPanel();
    assert.ok(shown(strip) && panels.controls.isShown(), 'the band reveals it again after');
    assert.deepEqual(calls, [false, true, false]);
  });
}

test('settling mid-exit lets the next reveal through, and the old exit\'s late end drops nothing', (t) => {
  const { panels, strip, land } = setup(t, true);
  panels.showControlsPanel();
  panels.hideControlsPanel();
  t.mock.timers.tick(GRACE_MS);
  panels.controls.settle();
  panels.showControlsPanel();
  land();
  assert.ok(shown(strip), 'the late landing of the settled exit leaves the new reveal alone');
});

// A pinned chat docked at the panel's edge stands between it and the window's edge: the motes start at its foot.
test('a pinned chat at the edge brings the motes to the edge itself; elsewhere they leave far past it', async () => {
  const { awayFrom } = await import('../../../js/ui/fullscreen/panels.js');
  const chat = (...cls) => ({ classList: { contains: (c) => cls.includes(c) }, offsetWidth: 400, offsetHeight: 320 });
  const box = { left: 0, top: 320, width: 1000, height: 200 };
  assert.deepEqual(awayFrom(box, 'top', chat('chat-open', 'chat-dock-top')), { x: 500, y: 320 }, 'at the chat\'s foot');
  assert.ok(awayFrom(box, 'top', chat('chat-open', 'chat-dock-left')).y < box.top - 100, 'a chat at another edge changes nothing');
  assert.ok(awayFrom(box, 'top', chat('chat-open', 'chat-dock-top', 'chat-fs-autohide')).y < box.top - 100, 'nor one that hides with it');
  assert.ok(awayFrom(box, 'top', null).y < box.top - 100);
  const list = { left: 1000, top: 0, width: 400, height: 800 };
  assert.deepEqual(awayFrom(list, 'right', chat('chat-open', 'chat-dock-right')), { x: 1400, y: 400 }, 'the list at the chat\'s side');
});

// The overlay at the top edge, under the strip once it is revealed.
const overlaySetup = (t) => {
  const doc = installDom({ autoCreateById: true });
  doc.body.classList.add('fullscreen-mode');   // the overlay and the bands are placed in fullscreen alone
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
    fsControlsPanel, fsPointsPanel: doc.getElementById('fs-points-panel'), dust: () => false,
  });
  return { doc, sel, fsControlsPanel, panels, band: () => doc.getElementById('fs-top-trigger').style.height };
};

test('the band spans the overlay while the strip is away, and shrinks to its edge once the strip is revealed', (t) => {
  const { sel, panels, band } = overlaySetup(t);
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
  const { sel, fsControlsPanel, panels } = overlaySetup(t);
  panels.showControlsPanel();
  panels.hideControlsPanel();   // the pointer left the strip…
  sel.dispatch('mouseenter');   // …for the overlay under it
  t.mock.timers.tick(GRACE_MS);
  assert.ok(shown(fsControlsPanel), 'the strip stays');
  sel.dispatch('mouseleave');
  t.mock.timers.tick(GRACE_MS);
  assert.ok(!shown(fsControlsPanel), 'the strip goes once the pointer leaves both');
});
