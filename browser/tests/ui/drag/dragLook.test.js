// A drag's look follows the Interface animation mode (js/ui/drag/look/): the target's class, its rim on the
// overlay and its shards, the ghost's trail or neon rim, a static look under reduced motion, and every overlay, frame and listener
// back to baseline on each way a drag ends (drop, cancel, Escape, the source removed).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

let fills = 0;
let strokes = 0;
const ctx = new Proxy({}, {
  get: (o, k) => (k in o ? o[k] : (k === 'fill' ? () => { fills += 1; } : k === 'stroke' ? () => { strokes += 1; } : () => {})),
  set: (o, k, v) => { o[k] = v; return true; },
});
const doc = installDom({
  createElement: (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => ctx } : {}),
});
const win = createStubElement('window');
Object.assign(globalThis, { window: win, innerWidth: 800, innerHeight: 600 });
doc.elementFromPoint = () => null;
const frames = new Map();
let nextFrame = 1;
let now = 1000;
globalThis.requestAnimationFrame = (cb) => { frames.set(nextFrame, cb); return nextFrame++; };
globalThis.cancelAnimationFrame = (id) => { frames.delete(id); };
const runFrames = (n) => {
  for (let i = 0; i < n; i++) {
    const due = [...frames.values()];
    frames.clear();
    now += 16;
    for (const cb of due) cb(now);
  }
};
let reduced = false;
globalThis.matchMedia = () => ({ matches: reduced });

const { setMotionOverride } = await import('../../../js/ui/motion/motionPrefs.js');
const { wireIconDrag, markDropTarget } = await import('../../../js/ui/drag/iconDrag.js');
const { dragLook, LOOK_CLASS, GHOST_NEON_CLASS } = await import('../../../js/ui/drag/look/mode.js');
const { overlayState } = await import('../../../js/ui/drag/look/overlay.js');
const { litTargets } = await import('../../../js/ui/drag/look/targets.js');
const { createStageCloud, outlinePoint } = await import('../../../js/ui/logo/stageCloud.js');

const MODES = { particles: 'motes', water: 'motes', fire: 'motes', neon: 'neon',
  slide: 'outline', transition: 'outline', none: 'outline' };
const withMode = (mode, fn, still = false) => {
  setMotionOverride({ mode });
  reduced = still;
  try { return fn(); } finally { reduced = false; setMotionOverride(null); }
};
const canvases = () => doc.body.children.filter((n) => n.tagName === 'CANVAS').length;
const idle = () => {
  assert.deepEqual(overlayState(), { painters: 0, mounted: false, frame: false }, 'the overlay is gone');
  assert.equal(canvases(), 0, 'no canvas is left on the page');
  assert.equal(frames.size, 0, 'no frame is pending');
  assert.equal(litTargets(), 0, 'no target keeps a look');
};

const ICON = { left: 100, top: 10, right: 128, bottom: 38, width: 28, height: 28 };
const pointer = (x, y) => ({ pointerId: 1, isPrimary: true, button: 0, pointerType: 'mouse', clientX: x, clientY: y });
const tick = () => new Promise((r) => setTimeout(r, 0));
// A control whose copy rides the pointer, with a target lit under every move.
const rig = (target) => {
  const el = createStubElement('button', { getBoundingClientRect: () => ICON, setPointerCapture() {},
    cloneNode: () => {
      const copy = createStubElement('button');
      copy.classList = Object.assign(copy.classes, { remove: (...cs) => cs.forEach((c) => copy.classes.delete(c)),
        contains: (c) => copy.classes.has(c) });
      copy.getBoundingClientRect = () => ({ left: parseFloat(copy.style.left) || 0, top: parseFloat(copy.style.top) || 0,
        width: 28, height: 28 });
      return copy;
    } });
  const drops = [];
  let cancels = 0;
  wireIconDrag(el, { move: () => markDropTarget(target, true, true), drop: () => { drops.push(1); markDropTarget(target, false); },
    cancel: () => { cancels += 1; markDropTarget(target, false); } });
  const ghost = () => doc.body.children.find((n) => n.hasAttribute?.('data-drag-ghost')) ?? null;
  return { el, drops, ghost, get cancels() { return cancels; } };
};
const targetEl = () => createStubElement('button', { getBoundingClientRect: () => ({ left: 300, top: 10, width: 28, height: 28 }) });

test('each motion mode picks its look; any reduced motion is the static outline', () => {
  for (const [mode, look] of Object.entries(MODES)) {
    assert.equal(withMode(mode, dragLook), look, mode);
    assert.equal(withMode(mode, dragLook, true), 'outline', `${mode} under reduced motion`);
  }
});

test('a lit target wears its mode\'s class and its rim on the overlay; only a particle mode flies shards', () => {
  for (const [mode, look] of Object.entries(MODES)) {
    const t = targetEl();
    withMode(mode, () => markDropTarget(t, true));
    assert.ok(t.classes.has('icon-drop-target') && t.classes.has(LOOK_CLASS[look]), `${mode}: ${look}`);
    assert.equal(Object.values(LOOK_CLASS).filter((c) => t.classes.has(c)).length, 1, 'one look at a time');
    assert.equal(overlayState().mounted, true, `${mode}: the rim is drawn on the overlay`);
    fills = 0; strokes = 0;
    markDropTarget(t, true, true);
    runFrames(3);
    assert.ok(strokes >= 3, `${mode}: the rim is stroked every frame`);
    assert.equal(fills > 0, look === 'motes', `${mode}: shards only under a particle mode`);
    markDropTarget(t, false);
    assert.equal(t.classes.has(LOOK_CLASS[look]), false);
    idle();
  }
});

test('a target that is laid out but unseen (visibility:hidden) draws no rim', () => {
  const t = targetEl();
  t.checkVisibility = () => false;
  withMode('neon', () => markDropTarget(t, true));
  assert.equal(Object.values(LOOK_CLASS).some((c) => t.classes.has(c)), false);
  assert.equal(overlayState().mounted, false, 'nothing joins the overlay for it');
  markDropTarget(t, false);
  idle();
});

test('a mode changed mid-drag is worn by the next drag, not the lit target', () => {
  const t = targetEl();
  withMode('neon', () => markDropTarget(t, true));
  withMode('fire', () => markDropTarget(t, true, true));
  assert.ok(t.classes.has(LOOK_CLASS.neon) && !t.classes.has(LOOK_CLASS.motes));
  markDropTarget(t, false);
  idle();
});

test('the ghost sheds a cloud only in a particle mode, glows only in neon, and is left alone otherwise', async () => {
  for (const [mode, look] of Object.entries(MODES)) {
    for (const still of [false, true]) {
      const want = still ? 'outline' : look;
      const target = targetEl();
      const r = rig(target);
      await withMode(mode, async () => {
        r.el.dispatch('pointerdown', pointer(110, 20));
        win.dispatch('pointermove', pointer(300, 300));
        const g = r.ghost();
        assert.equal(g.classes.has(GHOST_NEON_CLASS), want === 'neon', `${mode}${still ? ' (reduced)' : ''}: neon rim`);
        assert.equal(overlayState().painters, want === 'motes' ? 2 : 1, `${mode}: the target's rim (+ the ghost's shards)`);
        fills = 0;
        runFrames(4);
        if (want === 'motes') assert.ok(fills > 0, `${mode}: grains painted`);
        win.dispatch('pointerup', pointer(320, 310));
        await tick();
      }, still);
      idle();
    }
  }
});

test('every way a drag ends takes the overlay, its frame, its listeners and the targets\' looks back to baseline', async () => {
  const count = (type) => win.listeners[type]?.length ?? 0;
  const words = ['pointermove', 'pointerup', 'pointercancel', 'lostpointercapture', 'keydown'];
  const baseline = words.map(count);
  const ENDS = {
    drop: () => win.dispatch('pointerup', pointer(320, 310)),
    cancel: () => win.dispatch('pointerup', pointer(110, 20)),
    escape: () => win.dispatch('keydown', { key: 'Escape', preventDefault() {}, stopImmediatePropagation() {} }),
    removed: (r) => { r.el.isConnected = false; win.dispatch('pointermove', pointer(310, 300)); },
  };
  for (const mode of ['particles', 'neon', 'slide']) {
    for (const [how, end] of Object.entries(ENDS)) {
      const target = targetEl();
      const r = rig(target);
      await withMode(mode, async () => {
        r.el.dispatch('pointerdown', pointer(110, 20));
        win.dispatch('pointermove', pointer(300, 300));
        runFrames(2);
        assert.ok(litTargets() === 1);
        end(r);
        win.dispatch('pointerup', pointer(320, 310));
        runFrames(2);
        await tick();
      });
      assert.equal(r.ghost(), null, `${mode} ${how}: the ghost is gone`);
      assert.equal(Object.values(LOOK_CLASS).some((c) => target.classes.has(c)), false, `${mode} ${how}: target plain`);
      assert.deepEqual(words.map(count), baseline, `${mode} ${how}: listeners`);
      idle();
    }
  }
});

test('a lit target removed from the page leaves the overlay at the next frame', () => {
  const t = targetEl();
  withMode('water', () => markDropTarget(t, true));
  assert.equal(overlayState().mounted, true);
  t.isConnected = false;
  runFrames(1);
  idle();
});

test('the outline runs clockwise round the centred box, its normal pointing out', () => {
  const pick = (u) => { const p = outlinePoint(40, 20, u); return [p.x, p.y, p.nx, p.ny]; };
  assert.deepEqual(pick(0), [-20, -10, 0, -1]);
  assert.deepEqual(pick(40 / 120), [20, -10, 1, 0]);
  assert.deepEqual(pick(70 / 120), [10, 10, 0, 1]);
  assert.deepEqual(pick(110 / 120), [-20, 0, -1, 0]);
});

test('a value chip riding the pointer wears the ghost\'s look: shards in a particle mode, a neon rim in neon', async () => {
  const { createValueChip } = await import('../../../js/ui/drag/value/session.js');
  for (const [mode, look] of Object.entries(MODES)) {
    withMode(mode, () => {
      const chip = createValueChip('Dashed');
      chip.move(200, 200);
      const el = doc.body.children.find((n) => n.className === 'value-drag-chip' || n.classes?.has?.('value-drag-chip'));
      assert.equal(!!el?.classes?.has(GHOST_NEON_CLASS), look === 'neon', `${mode}: neon rim on the chip`);
      assert.equal(overlayState().painters, look === 'motes' ? 1 : 0, `${mode}: the chip's shards`);
      chip.destroy();
    });
    idle();
  }
});
