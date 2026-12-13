// The Draw group's toggles: the other active controls' scoped green, their own lit states and the measured width
// pin. The accent styling and the swap's CSS are rows in tests/ui/cssContracts/ (draw toggle).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement, createStubDocument } from '../../helpers/dom.js';
import { swapContent, pinWidestFace } from '../../../js/ui/motion.js';
import { LAYOUT_CSS } from '../../helpers/css.js';

const layoutCss = LAYOUT_CSS;

// Every rule block in a sheet whose SELECTOR mentions `needle`.
const blocksFor = (css, needle) => [...css.matchAll(/([^{}]+)\{([^}]*)\}/g)]
  .filter((m) => m[1].includes(needle))
  .map((m) => ({ sel: m[1].trim(), body: m[2] }));

// ── 1. Styling: accent, never the green active light (the rest is in tests/ui/cssContracts/, draw toggle) ──

test('the OTHER active controls keep the green light — the repaint was scoped', () => {
  // The global active rule itself (a fixed green ground, white whatever the accent) is a row in
  // tests/ui/cssContracts/panel.test.js.
  for (const id of ['#fullscreen-toggle', '#incognito-toggle']) {
    assert.equal(blocksFor(layoutCss, `${id}.active`).length, 0, `${id} was not repainted`);
  }
});

test('the fullscreen and incognito toggles light through their own .active', async () => {
  const doc = installDom({}, {
    window: { innerWidth: 1000, innerHeight: 700, addEventListener() {} },
    location: { hash: '', pathname: '/app', search: '' }, history: { replaceState: () => {} },
    requestAnimationFrame: () => 1,
  });
  for (const id of ['fs-controls-panel', 'fs-points-panel', 'fs-top-trigger', 'fs-right-trigger',
    'fullscreen-toggle', 'canvas-viewport', 'incognito-toggle']) doc.register(id, doc.createElement('div'));
  try {
    const { StencilFullscreenLayer } = await import('../../../js/ui/fullscreen/layer.js');
    const { DrawingApp } = await import('../../../js/core/drawingApp.js');
    const app = { image: null, zoomPan: { syncViewportHeight() {} } };
    new StencilFullscreenLayer().wire(app);
    const fsBtn = doc.getElementById('fullscreen-toggle');
    const lit = [];
    for (let i = 0; i < 2; i++) { app.toggleFullscreen(); lit.push(fsBtn.classes.has('active')); }
    assert.deepEqual(lit, [true, false], 'fullscreen is lit exactly while it is on');
    const incognito = doc.getElementById('incognito-toggle');
    for (const on of [true, false]) {
      DrawingApp.prototype.updateIncognitoUI.call({
        canToggleIncognito: () => true, storage: { incognito: on }, updateInfo() {}, reportIncognitoSession() {},
      });
      assert.equal(incognito.classes.has('active'), on, `incognito ${on ? 'on' : 'off'} is ${on ? '' : 'un'}lit`);
    }
  } finally {
    doc.restore();
  }
});

// A button that measures a face the way a browser would: a fixed box plus the label's
// length. The two faces of a pair differ, which is the whole problem.
const measurableBtn = () => {
  const el = createStubElement('button');
  el.getBoundingClientRect = () => ({
    width: el.style.width === 'auto'
      ? 26.4 + 7 * (el.innerHTML.match(/<span>([^<]*)</)?.[1].length || 0)
      : parseFloat(el.style.width) || 0,
  });
  return el;
};

test('pinWidestFace pins the WIDER face, in px, and only measures once', () => {
  const doc = createStubDocument();
  const btn = measurableBtn();
  const faces = ['<svg></svg><span>Start</span>', '<svg></svg><span>Stop</span>'];
  btn.innerHTML = faces[0];
  const px = pinWidestFace(btn, faces, { doc });
  assert.equal(px, 62, '26.4 + 5 chars, rounded up — "Start", not "Stop"');
  assert.equal(btn.style.width, '62px');
  assert.equal(btn.innerHTML, faces[0], 'the face on show is put back after the probe');
  // Once per element: syncDrawToggleUI runs on every isDrawing change and must not
  // re-measure the world each time. A re-rendered toolbar hands over a NEW node.
  assert.equal(pinWidestFace(btn, faces, { doc }), 0, 'the second call is a no-op');
  assert.equal(pinWidestFace(btn, faces, { doc, force: true }), 62, 'unless forced (webfonts)');
  assert.equal(pinWidestFace(measurableBtn(), faces, { doc }), 62, 'a fresh node re-measures');
});

test('pinWidestFace leaves the CSS floor alone when it cannot measure', () => {
  const doc = createStubDocument();
  // No layout (a stub element measures 0) — pinning 0px would collapse the button.
  const flat = createStubElement('button');
  assert.equal(pinWidestFace(flat, ['<span>Start</span>'], { doc }), 0);
  assert.equal(flat.style.width, undefined, 'no inline width at all');
  assert.equal(pinWidestFace(null, ['x'], { doc }), 0);
  assert.equal(pinWidestFace(measurableBtn(), [], { doc }), 0);
});

test('a face swap never changes the button’s width', () => {
  const doc = createStubDocument();
  const btn = measurableBtn();
  const faces = ['<svg></svg><span>Start</span>', '<svg></svg><span>Stop</span>'];
  pinWidestFace(btn, faces, { doc });
  const pinned = btn.style.width;
  const win = installDom({}, {});
  try {
    swapContent(btn, faces[0], { key: 'start' });          // first paint
    swapContent(btn, faces[1], { key: 'stop', setTimer: () => 0 });
    assert.equal(btn.style.width, pinned, 'the box is the same after Start→Stop');
    swapContent(btn, faces[0], { key: 'start', setTimer: () => 0 });
    assert.equal(btn.style.width, pinned, 'and after Stop→Start');
  } finally { win.restore?.(); }
});

// A button whose measured width is its markup's length: every face measures differently.
const probedBtn = () => {
  const log = { probed: new Set(), writes: [] };
  let html = '';
  const btn = createStubElement('button', {
    getBoundingClientRect: () => ({ width: btn.style.width === 'auto' ? html.length / 2 : parseFloat(btn.style.width) || 0 }),
  });
  Object.defineProperty(btn, 'innerHTML', {
    get: () => html,
    set: (v) => { html = v; if (btn.style.width === 'auto') log.probed.add(v); else log.writes.push({ v, width: btn.style.width }); },
  });
  return { btn, log };
};

test('both Draw-group toggles pin themselves from their own two faces', async () => {
  const doc = installDom({}, {});
  try {
    const { syncDrawToggleUI, syncDrawModeUI } = await import('../../../js/ui/panel/drawToggleUI.js');
    for (const [id, sync, app] of [
      ['draw-toggle', syncDrawToggleUI, { isDrawing: true }],
      ['draw-mode-toggle', syncDrawModeUI, { drawMode: 'rect' }],
    ]) {
      const { btn, log } = probedBtn();
      doc.register(id, btn);
      sync(app);
      const faces = [...log.probed].filter(Boolean);
      assert.equal(faces.length, 2, `${id} pins from BOTH faces, not the one on show`);
      const shown = log.writes.at(-1);
      assert.ok(faces.includes(shown.v), `${id} shows one of the faces it measured`);
      assert.equal(shown.width, `${Math.ceil(Math.max(...faces.map((f) => f.length / 2)))}px`,
        `${id} pins the box to the wider face before the face moves into it`);
    }
  } finally {
    doc.restore();
  }
});

