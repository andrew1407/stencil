// A particle-mode drag look is the logo stage's shards (js/ui/drag/look/rimMotes.js over logo/stageCloud.js):
// born on a box's outline and thrown outward, in the mode's own shard shape, bounded per target and more when
// hovered; and every kind of lit target — titles, cells, fields, buttons, the canvas — wears its rim on the overlay.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

let strokes = 0;
const ctx = new Proxy({}, {
  get: (o, k) => (k in o ? o[k] : (k === 'stroke' ? () => { strokes += 1; } : () => {})),
  set: (o, k, v) => { o[k] = v; return true; },
});
installDom({ createElement: (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => ctx } : {}) });
Object.assign(globalThis, { innerWidth: 800, innerHeight: 600 });
const frames = new Map();
let nextFrame = 1, now = 1000;
globalThis.requestAnimationFrame = (cb) => { frames.set(nextFrame, cb); return nextFrame++; };
globalThis.cancelAnimationFrame = (id) => { frames.delete(id); };
const runFrames = (n) => {
  for (let i = 0; i < n; i++) { const due = [...frames.values()]; frames.clear(); now += 16; for (const cb of due) cb(now); }
};
globalThis.matchMedia = () => ({ matches: false });

const { setMotionOverride } = await import('../../../js/ui/motion/motionPrefs.js');
const { markDropTarget } = await import('../../../js/ui/drag/iconDrag.js');
const { LOOK_CLASS } = await import('../../../js/ui/drag/look/mode.js');
const { overlayState } = await import('../../../js/ui/drag/look/overlay.js');
const { litTargets, targetShards } = await import('../../../js/ui/drag/look/targets.js');
const { SHARDS, shardBudget, createShards, stepShards } = await import('../../../js/ui/drag/look/rimMotes.js');
const { newStageMote, styleStageMote } = await import('../../../js/ui/logo/stageCloud.js');
const { PARTICLE_STYLES } = await import('../../../js/ui/dust/flight.js');
const { SHAPE_DISC, SHAPE_OVAL, SHAPE_WAVE, SHAPE_TRIANGLE, SHAPE_STREAK } = await import('../../../js/ui/dust/grain.js');

const seeded = (s) => () => ((s = (s * 16807) % 2147483647) / 2147483647);
const BUTTON = { left: 300, top: 10, width: 28, height: 28 };
const FRAME = { left: 0, top: 80, width: 800, height: 500 };

test('a shard is born on the box\'s outline and thrown out of it', () => {
  const rnd = seeded(11);
  const { size, reach, rim } = shardBudget(BUTTON);
  for (let i = 0; i < 300; i++) {
    const m = newStageMote(size, reach, rnd, null, rim);
    const onSide = Math.abs(Math.abs(m.x) - rim.w / 2) < 1e-9 || Math.abs(Math.abs(m.y) - rim.h / 2) < 1e-9;
    assert.ok(onSide && Math.abs(m.x) <= rim.w / 2 + 1e-9 && Math.abs(m.y) <= rim.h / 2 + 1e-9, 'on the outline');
    const nx = Math.abs(m.x) >= rim.w / 2 - 1e-9 ? Math.sign(m.x) : 0, ny = nx ? 0 : Math.sign(m.y);
    assert.ok(m.vx * nx + m.vy * ny > 0, 'flying out of the box');
  }
  const cloud = createShards('fire');
  for (let i = 0; i < 20; i++) stepShards(cloud, 16, BUTTON, false, null, rnd);
  const outside = cloud.placed(0).filter((p) => Math.abs(p.x) > rim.w / 2 || Math.abs(p.y) > rim.h / 2);
  assert.ok(cloud.live > 20 && outside.length / cloud.live > 0.9, 'the cloud sits round the box, not on it');
});

test('a grain wears its mode\'s stage shape at the logo\'s size: dust as the logo\'s dots', () => {
  const want = { particles: [SHAPE_TRIANGLE], water: [SHAPE_OVAL, SHAPE_WAVE], fire: [SHAPE_TRIANGLE, SHAPE_STREAK] };
  const shapes = [];
  let corners = 0;
  const ctx2 = { beginPath() {}, moveTo() {}, lineTo() { corners += 1; }, closePath() {}, fill() {},
    arc() { shapes.push(SHAPE_DISC); }, ellipse() { shapes.push(SHAPE_OVAL); } };
  for (const [mode, kinds] of Object.entries(want)) {
    setMotionOverride({ mode });
    const cloud = createShards({ particles: 'dust', water: 'water', fire: 'fire' }[mode]);
    for (let i = 0; i < 20; i++) stepShards(cloud, 16, BUTTON, false, null, seeded(5));
    setMotionOverride(null);
    shapes.length = 0; corners = 0;
    cloud.draw(ctx2, null, 314, 24, 0);
    if (mode === 'particles') assert.ok(shapes.includes(SHAPE_DISC), 'dust: the logo\'s round dots');
    else if (mode === 'fire') assert.ok(corners > 20 && !shapes.length, 'fire: polygons only');
    else assert.ok(!shapes.includes(SHAPE_DISC), `${mode}: no discs`);
  }
  const rnd = seeded(5);
  const { size, reach, rim } = shardBudget(BUTTON);
  for (let i = 0; i < 200; i++) {
    const m = newStageMote(size, reach, rnd, null, rim);
    m.r *= SHARDS.grainScale;
    assert.ok(m.r >= 0.2 && m.r <= 2, `a ${m.r}px grain is a fine dot`);
  }
  const fire = Array.from({ length: 400 }, () => styleStageMote(newStageMote(size, reach, rnd, null, rim), PARTICLE_STYLES.fire));
  assert.ok(fire.filter((m) => m.shape === SHAPE_TRIANGLE).length > 200, 'fire flies triangle shards');
});

test('each target keeps its shard cap; hovered flies more, farther; the canvas frame stays light', () => {
  const spread = (cloud) => Math.max(...cloud.placed(0).map((p) => Math.hypot(p.x, p.y)));
  const fly = (rect, over) => {
    const cloud = createShards('fire'), rnd = seeded(3);
    let most = 0;
    for (let i = 0; i < 120; i++) most = Math.max(most, stepShards(cloud, 16, rect, over, null, rnd));
    return { cloud, most };
  };
  const rest = fly(BUTTON, false), over = fly(BUTTON, true), frame = fly(FRAME, false);
  assert.ok(rest.most <= shardBudget(BUTTON).cap && over.most <= shardBudget(BUTTON, true).cap, 'capped');
  assert.ok(over.cloud.live > rest.cloud.live * 1.3, 'hovered: more shards');
  assert.ok(spread(over.cloud) > spread(rest.cloud), 'hovered: thrown farther');
  assert.ok(frame.most <= SHARDS.capPx[1], 'the frame never passes the top cap');
  assert.ok(frame.most / (2 * (FRAME.width + FRAME.height)) < rest.most / (2 * (BUTTON.width + BUTTON.height)),
    'the frame is lighter per px of rim than a button');
});

test('every kind of lit target wears its rim on the overlay in every mode, and shards in a particle one', () => {
  const kinds = { th: BUTTON, td: { ...BUTTON, left: 340 }, input: { ...BUTTON, width: 60 }, button: BUTTON, div: FRAME };
  for (const mode of ['particles', 'water', 'fire', 'neon', 'slide', 'none']) {
    setMotionOverride({ mode });
    const els = Object.entries(kinds).map(([tag, rect]) => createStubElement(tag, { getBoundingClientRect: () => rect }));
    for (const el of els) markDropTarget(el, true, el.tagName === 'TD');
    strokes = 0;
    runFrames(4);
    assert.ok(strokes >= els.length * 4, `${mode}: every target's rim is stroked each frame`);
    for (const el of els) {
      assert.equal(Object.values(LOOK_CLASS).filter((c) => el.classes.has(c)).length, 1, `${mode} ${el.tagName}`);
      assert.equal(targetShards(el) > 0, ['particles', 'water', 'fire'].includes(mode), `${mode} ${el.tagName}: shards`);
    }
    for (const el of els) markDropTarget(el, false);
    setMotionOverride(null);
    assert.deepEqual(overlayState(), { painters: 0, mounted: false, frame: false }, `${mode}: overlay gone`);
    assert.equal(litTargets(), 0);
    assert.equal(frames.size, 0, `${mode}: no frame pending`);
  }
});
