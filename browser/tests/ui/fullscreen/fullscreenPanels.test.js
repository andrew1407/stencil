// The fullscreen hover panels come and go as dust past their own edge (js/ui/fullscreen/panels.js):
// a panel keeps its box for the whole out-flight and drops the class with the last motes; with
// the dust declined the class flips at once and the CSS slide plays as before.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { createFsPanels, panelDust, POINTS_DUST_IN_MS } from '../../../js/ui/fullscreen/panels.js';
import { syncFsTriggers, FS_TRIGGER_PX, FS_TOP_TRIGGER_PX } from '../../../js/ui/fullscreen/triggers.js';
import { populateFsPoints } from '../../../js/ui/fullscreen/clones.js';
import { FOLD_DUST_OUT_MS, SURFACE_IN_MS } from '../../../js/ui/motion.js';

const GRACE_MS = 400;

const setup = (t, { plays = true } = {}) => {
  const doc = installDom({ autoCreateById: true });
  doc.getElementById('fs-selection-panel').style.display = 'none';
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });
  // The document's own elements: syncFsTriggers reads the panels' state back by id.
  const fsControlsPanel = doc.getElementById('fs-controls-panel');
  const fsPointsPanel = doc.getElementById('fs-points-panel');
  const calls = [];
  const dust = (panel, dock, hiding, inMs) => { calls.push({ id: panel.id, dock, hiding, inMs }); return plays; };
  const panels = createFsPanels({ fsControlsPanel, fsPointsPanel, showPoints: () => {}, dust });
  return { panels, fsControlsPanel, fsPointsPanel, calls };
};
const shown = (el) => el.classList.contains('fs-panel-visible');

test('a reveal dusts the strip in from the top edge and the list from the right, once', (t) => {
  const { panels, fsControlsPanel, fsPointsPanel, calls } = setup(t);
  panels.showControlsPanel();
  assert.ok(shown(fsControlsPanel));
  assert.deepEqual(calls, [{ id: 'fs-controls-panel', dock: 'top', hiding: false, inMs: SURFACE_IN_MS }]);
  panels.showControlsPanel();
  assert.equal(calls.length, 1, 'a strip already up does not form again');
  panels.showPointsPanel();
  assert.ok(shown(fsPointsPanel));
  assert.deepEqual(calls[1], { id: 'fs-points-panel', dock: 'right', hiding: false, inMs: 460 });
});

test('a hide waits out the grace, then the whole out-flight, before the class goes', (t) => {
  const { panels, fsControlsPanel, calls } = setup(t);
  panels.showControlsPanel();
  panels.hideControlsPanel();
  t.mock.timers.tick(GRACE_MS - 1);
  assert.equal(calls.length, 1, 'nothing leaves inside the grace');
  t.mock.timers.tick(1);
  assert.deepEqual(calls[1], { id: 'fs-controls-panel', dock: 'top', hiding: true, inMs: undefined });
  assert.ok(shown(fsControlsPanel), 'the box stays for the motes');
  t.mock.timers.tick(FOLD_DUST_OUT_MS - 1);
  assert.ok(shown(fsControlsPanel));
  t.mock.timers.tick(1);
  assert.ok(!shown(fsControlsPanel), 'the class goes with the last motes');
});

test('with the dust declined the class flips at once after the grace (the CSS slide)', (t) => {
  const { panels, fsPointsPanel } = setup(t, { plays: false });
  panels.showPointsPanel();
  panels.hidePointsPanel();
  t.mock.timers.tick(GRACE_MS);
  assert.ok(!shown(fsPointsPanel));
});

// Only its edge brings a panel back: a pointer resting where it stood re-formed it a second after it left (user report).
test('a cursor over a dissolving or gone panel never brings it back; within the grace it keeps it', (t) => {
  const { panels, fsPointsPanel, calls } = setup(t);
  panels.showPointsPanel();
  panels.hidePointsPanel();
  t.mock.timers.tick(GRACE_MS + 50);
  panels.pausePointsHide();
  assert.equal(calls.at(-1).hiding, true, 'the exit runs on');
  t.mock.timers.tick(FOLD_DUST_OUT_MS);
  assert.ok(!shown(fsPointsPanel), 'and it is gone');
  panels.pausePointsHide();
  assert.ok(!shown(fsPointsPanel), 'a hover where it stood brings nothing');
  panels.showPointsPanel();
  panels.hidePointsPanel();
  t.mock.timers.tick(100);
  panels.pausePointsHide();
  t.mock.timers.tick(GRACE_MS + FOLD_DUST_OUT_MS);
  assert.ok(shown(fsPointsPanel), 'back on it inside the grace, it stays');
});

test('a show inside the grace only cancels the hide', (t) => {
  const { panels, fsControlsPanel, calls } = setup(t);
  panels.showControlsPanel();
  panels.hideControlsPanel();
  t.mock.timers.tick(100);
  panels.showControlsPanel();
  t.mock.timers.tick(GRACE_MS + FOLD_DUST_OUT_MS);
  assert.equal(calls.length, 1);
  assert.ok(shown(fsControlsPanel));
});

test('reset settles both panels for the exit, so the next reveal forms again', (t) => {
  const { panels, fsControlsPanel, fsPointsPanel, calls } = setup(t);
  panels.showControlsPanel();
  panels.showPointsPanel();
  panels.reset();
  assert.ok(!shown(fsControlsPanel) && !shown(fsPointsPanel));
  panels.showControlsPanel();
  assert.equal(calls.length, 3);
  assert.equal(calls[2].hiding, false);
});

// The live coord panel, as a tree whose clones answer the id queries populateFsPoints makes.
const coordTree = () => {
  const withQueries = (el) => Object.assign(el, {
    querySelectorAll: (sel) => (sel === '[id]' ? kids(el).filter((k) => k.id) : []),
    querySelector: (sel) => kids(el).find((k) => sel === `#${k.id}`) ?? null,
  });
  const kids = (el) => el.children.flatMap((c) => [c, ...kids(c)]);
  const root = withQueries(createStubElement('div', { id: 'coord-panel' }));
  for (const id of ['coord-tab-points', 'coord-tab-lines', 'toggle-coord-panel', 'coordinates-table'])
    root.appendChild(withQueries(createStubElement('button', { id })));
  return root;
};

test('the cloned points panel drops its collapse chevron and relays a tab click to the original', (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  let clones = 0;
  doc.register('coord-panel', createStubElement('div', { cloneNode: () => { clones++; return coordTree(); } }));
  const clicked = [];
  for (const id of ['coord-tab-points', 'coord-tab-lines'])
    doc.register(id, createStubElement('button', { click: () => clicked.push([id, clones]) }));
  const host = createStubElement('div');
  populateFsPoints(host);
  const copy = host.children.at(-1);
  const ids = copy.querySelectorAll('[id]').map((el) => el.id);
  assert.equal(copy.id, 'fs-coord-panel-clone');
  assert.ok(!ids.includes('fs-clone-toggle-coord-panel'), 'the hover panel hides on its own, so the chevron goes');
  assert.ok(ids.includes('fs-clone-coordinates-table'), 'the rest of the copy stays, under prefixed ids');
  // A tab in the copy has no handler of its own: the original switches, then the copy is rebuilt.
  for (const tab of ['coord-tab-points', 'coord-tab-lines']) {
    const before = clones;
    host.children.at(-1).querySelector(`#fs-clone-${tab}`).dispatch('click');
    assert.deepEqual(clicked.at(-1), [tab, before], `${tab}: the original is clicked first`);
    assert.equal(clones, before + 1, `${tab}: then the copy is cloned again`);
  }
});

test('the reveal band is 10px (30px at the top) while a panel is away and shrinks into its padding once revealed', (t) => {
  const { panels, fsControlsPanel, fsPointsPanel } = setup(t);
  const top = document.getElementById('fs-top-trigger');
  const right = document.getElementById('fs-right-trigger');
  // The bands are the ones the stylesheet starts from, so a cold entry and a synced one agree.
  assert.equal(FS_TRIGGER_PX, 10);
  assert.equal(FS_TOP_TRIGGER_PX, 30, 'the top band clears the OS menu bar and the browser UI it would reveal');
  const css = readFileSync(new URL('../../../css/components/fullscreen.css', import.meta.url), 'utf8');
  assert.match(css, /#fs-top-trigger \{[^}]*height: 30px;/);
  assert.match(css, /#fs-right-trigger \{[^}]*width: 10px;/);
  syncFsTriggers();
  assert.equal(top.style.height, '30px');
  assert.equal(right.style.width, '10px');
  panels.showControlsPanel();
  assert.equal(top.style.height, '8px', 'a revealed strip is its own keep-zone');
  assert.equal(right.style.width, '10px');
  panels.showPointsPanel();
  assert.equal(right.style.width, '8px');
  panels.hideControlsPanel();
  panels.hidePointsPanel();
  t.mock.timers.tick(GRACE_MS);
  t.mock.timers.tick(FOLD_DUST_OUT_MS);
  assert.ok(!shown(fsControlsPanel) && !shown(fsPointsPanel));
  assert.equal(top.style.height, '30px');
  assert.equal(right.style.width, '10px');
});

test('the drag handle forms and leaves with the dusted list, on the list\'s own clock', () => {
  const css = readFileSync(new URL('../../../css/components/fullscreen.css', import.meta.url), 'utf8');
  assert.match(css, /#fs-points-panel\.dust-driven ~ #fs-panel-resizer \{ transition: right 0\.25s ease, top 0\.25s ease; \}/, 'no slide of its own, only the follow');
  assert.match(css, new RegExp(`#fs-points-panel\\.surface-forming ~ #fs-panel-resizer \\{ animation: surfaceForm ${POINTS_DUST_IN_MS}ms linear both; \\}`));
  assert.match(css, /#fs-points-panel\.surface-leaving ~ #fs-panel-resizer \{ opacity: 0; pointer-events: none; \}/);
});

test('panelDust declines a panel without a box and never throws', (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  assert.equal(panelDust(createStubElement('div'), 'top', false), false);
  assert.equal(panelDust(createStubElement('div'), 'right', true), false);
});

test('a poured hide keeps the panel until its picture lands, with no dust timer of its own', (t) => {
  const doc = installDom({ autoCreateById: true });
  doc.getElementById('fs-selection-panel').style.display = 'none';
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });
  let landed = null;
  const dust = (panel, dock, hiding, inMs, onLanded) => { if (hiding) landed = onLanded; return 'poured'; };
  const fsPointsPanel = doc.getElementById('fs-points-panel');
  const panels = createFsPanels({ fsControlsPanel: doc.getElementById('fs-controls-panel'), fsPointsPanel, showPoints: () => {}, dust });
  panels.showPointsPanel();
  panels.hidePointsPanel();
  t.mock.timers.tick(GRACE_MS + FOLD_DUST_OUT_MS * 3);
  assert.ok(shown(fsPointsPanel), 'still there while the picture flies');
  landed();
  assert.ok(!shown(fsPointsPanel), 'gone as it lands');
});

// A dust flight leaves `.dust-driven` on, which stills the transform: Transition (and motion off) slide again.
test('a panel the dust declines gets its own CSS slide back, revealed or leaving', (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  for (const hiding of [false, true]) {
    const el = createStubElement('div');
    el.classList.add('dust-driven', 'fs-panel-visible');
    assert.equal(panelDust(el, 'right', hiding), false);
    assert.ok(!el.classList.contains('dust-driven'), `hiding=${hiding}: the slide is live again`);
    assert.ok(el.classList.contains('fs-panel-visible'), `hiding=${hiding}: the caller still owns the reveal class`);
  }
});

// A close bound for a control in the strip reads this (modal/imageAnchor.js toolbarAway) and rises to the top edge.
test('the strip is marked leaving for its whole exit, a hover over it notwithstanding', (t) => {
  const { panels, fsControlsPanel } = setup(t);
  const leaving = () => fsControlsPanel.classList.contains('fs-panel-leaving');
  panels.showControlsPanel();
  panels.hideControlsPanel();
  t.mock.timers.tick(GRACE_MS);
  assert.ok(leaving() && shown(fsControlsPanel), 'leaving from the first beat of the exit, still on screen');
  t.mock.timers.tick(FOLD_DUST_OUT_MS);
  assert.ok(!leaving() && !shown(fsControlsPanel), 'gone, and the mark with it');
  panels.showControlsPanel();
  panels.hideControlsPanel();
  t.mock.timers.tick(GRACE_MS + 10);
  panels.pauseControlsHide();
  assert.ok(leaving(), 'a cursor over it as it leaves does not call it back');
});
