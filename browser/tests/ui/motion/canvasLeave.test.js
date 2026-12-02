// The emptied picture's exit (ui/motion/control/canvasLeave.js): copies of its layers only for an exit that
// waits — painted back over a repaint meanwhile, then given back at once rather than at GC — and none for one
// that plays at once or that a decoded picture replaces.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { takeCanvasLeave } from '../../../js/ui/motion/control/canvasLeave.js';

const layer = (name, drawn) => ({
  name, width: 4, height: 3,
  getContext: () => ({ clearRect() { drawn.push([name, 'clear']); }, drawImage(src) { drawn.push([name, src.from]); } }),
});

const withDocument = (t) => {
  const made = [];
  const prior = globalThis.document;
  globalThis.document = { createElement: () => { const c = { getContext: () => ({ drawImage(src) { c.from = `copy of ${src.name}`; } }) }; made.push(c); return c; } };
  t.after(() => { globalThis.document = prior; });
  return made;
};
const editor = (drawn) => ({ canvas: {}, renderer: { layers: () => [layer('base', drawn), layer('marks', drawn)] } });
// The copies still holding a backing store.
const held = (made) => made.filter((c) => c.width > 0 || c.height > 0).length;
const later = () => { let go; const after = new Promise((r) => { go = r; }); return { after, go: async () => { go(); await after; await null; } }; };

test('an exit that plays at once copies nothing', (t) => {
  const made = withDocument(t);
  const drawn = [];
  let settled = 0;
  takeCanvasLeave(editor(drawn), true, () => { settled += 1; })();
  assert.equal(made.length, 0, 'no full-size copy of any layer');
  assert.deepEqual(drawn, []);
  assert.equal(settled, 1);
});

test('an exit that waits copies each layer at the clear, paints them back as it plays, then frees them', async (t) => {
  const made = withDocument(t);
  const drawn = [];
  const { after, go } = later();
  let settled = 0;
  takeCanvasLeave(editor(drawn), true, () => { settled += 1; }, { after })();
  assert.deepEqual([made.length, held(made), settled], [2, 2, 0], 'copied, and nothing played yet');
  await go();
  assert.deepEqual(drawn, [['base', 'clear'], ['base', 'copy of base'], ['marks', 'clear'], ['marks', 'copy of marks']]);
  assert.equal(settled, 1);
  assert.equal(held(made), 0, 'every copy is given back once painted');
});

test('a picture landed in the wait, or a later leave, plays nothing and still frees the copies', async (t) => {
  const made = withDocument(t);
  const drawn = [];
  const app = editor(drawn);
  const landed = later();
  takeCanvasLeave(app, true, () => drawn.push('settled'), { after: landed.after })();
  app.image = {};
  await landed.go();
  const superseded = later();
  delete app.image;
  takeCanvasLeave(app, true, () => drawn.push('settled'), { after: superseded.after })();
  takeCanvasLeave(app, false, () => {})();
  await superseded.go();
  assert.deepEqual(drawn, []);
  assert.deepEqual([made.length, held(made)], [4, 0]);
});

test('a wait a decoded picture ends at once takes no copies (keep: false)', async (t) => {
  const made = withDocument(t);
  const { after, go } = later();
  takeCanvasLeave(editor([]), true, () => {}, { after, keep: false })();
  await go();
  assert.equal(made.length, 0);
});

test('a held card arrives as the exit plays, and not once a picture landed in the wait', async (t) => {
  withDocument(t);
  const classes = new Set();
  const wrap = { classList: { add: (...c) => c.forEach((k) => classes.add(k)), remove: (...c) => c.forEach((k) => classes.delete(k)),
    toggle: (c, on) => (on ? classes.add(c) : classes.delete(c)), contains: (c) => classes.has(c) }, addEventListener() {} };
  globalThis.document.getElementById = (id) => (id === 'idle-create-wrap' ? wrap : null);
  const tick = () => new Promise((r) => setTimeout(r, 5));
  const app = editor([]);
  const shown = later();
  takeCanvasLeave(app, true, () => {}, { after: shown.after })();
  assert.ok(classes.has('idle-held') && !classes.has('idle-arriving'), 'out of sight while held: nothing plays unseen');
  await shown.go();
  await tick();
  assert.ok(classes.has('idle-arriving') && !classes.has('idle-held'), 'the card grows in once the picture has gone');
  classes.clear();
  const landed = later();
  takeCanvasLeave(app, true, () => {}, { after: landed.after })();
  app.image = {};
  await landed.go();
  await tick();
  assert.ok(!classes.has('idle-arriving') && !classes.has('idle-held'), 'a picture that landed in the wait leaves it unheld, unplayed');
});

test('a later leave with no picture does not strand the held card out of sight', async (t) => {
  withDocument(t);
  const classes = new Set();
  const wrap = { classList: { add: (...c) => c.forEach((k) => classes.add(k)), remove: (...c) => c.forEach((k) => classes.delete(k)),
    toggle: (c, on) => (on ? classes.add(c) : classes.delete(c)), contains: (c) => classes.has(c) }, addEventListener() {} };
  globalThis.document.getElementById = (id) => (id === 'idle-create-wrap' ? wrap : null);
  const app = editor([]);
  takeCanvasLeave(app, true, () => {})();
  takeCanvasLeave(app, false, () => {})();
  await new Promise((r) => setTimeout(r, 5));
  assert.ok(classes.has('idle-arriving') && !classes.has('idle-held'), 'the first leave still brings the card in');
});
