// The console's handlers (js/console/shell/handlers*.js) over the facade rig: each command
// reaches the facade member a click would, and a bad argument throws the message to show.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStencil, makeApp, lastCall, called, withProjects } from '../../helpers/stencilApiRig.js';
import { createHandlers } from '../../../js/console/shell/handlers.js';
import { parseBlank } from '../../../js/console/shell/handlersEdit.js';

const rig = (over = {}) => {
  const app = { ...withProjects(), ...over };
  app.accents.themeMode = 'system';
  app.accents.setThemeMode = (m) => { app.calls.push(['setThemeMode', m]); app.accents.themeMode = m; };
  app.history = { canUndo: () => app.calls.filter((c) => c[0] === 'undo').length < 2 };
  const stencil = createStencil(app);
  const picked = [];
  const host = { pickFile: () => picked.push(1), clear() {}, close() {}, cliMode: () => false, secret: () => false };
  return { app, stencil, host, picked, h: createHandlers({ app, stencil }) };
};

test('every browser row of the table has a handler and every handler a row', async () => {
  const { COMMANDS } = await import('../../../js/console/shell/table.js');
  const { h } = rig();
  const windowRows = COMMANDS.filter((c) => !c.cliMode).map((c) => c.name).sort();
  assert.deepEqual(Object.keys(h).sort(), windowRows);
});

test('rotate turns a quarter at a time, a full turn changes nothing, a non-integer throws', () => {
  const { app, h } = rig({ image: { width: 4, height: 2 } });
  assert.equal(h.rotate('1'), 'rotated 90°');
  assert.deepEqual(lastCall(app, 'rotateImage'), ['rotateImage', 1]);
  assert.equal(h.rotate('-1'), 'rotated -90°');
  assert.deepEqual(lastCall(app, 'rotateImage'), ['rotateImage', -1], '-1 is one turn left, one history step');
  assert.equal(h.rotate('3'), 'rotated 270°');
  assert.equal(called(app, 'rotateImage').length, 3, 'three right is one left');
  assert.equal(h.rotate('4'), 'no change (a full turn)');
  assert.throws(() => h.rotate('x'), /whole number/);
  assert.throws(() => rig().h.rotate('1'), /no image loaded/);
});

test('tilt turns about the centre or a pixel, says where the edge stopped it, and refuses a non-number', () => {
  const { app, h } = rig({ image: { width: 4, height: 2 } });
  let stop = Infinity;   // stands in for the edge: the most degrees one tilt may turn
  app.imageModel.turnImage = (deg, at) => {
    app.calls.push(['turnImage', deg, at]);
    const applied = Math.sign(deg) * Math.min(Math.abs(deg), stop);
    app.imageTurn = { degrees: (app.imageTurn?.degrees ?? 0) + applied, dx: 0, dy: 0 };
  };
  assert.equal(h.tilt('7.5'), 'tilted 7.5°');
  assert.deepEqual(lastCall(app, 'turnImage'), ['turnImage', 7.5, null]);
  assert.equal(h.tilt('-30 1 2'), 'tilted -30°');
  assert.deepEqual(lastCall(app, 'turnImage'), ['turnImage', -30, { x: 1, y: 2 }]);
  stop = 4;
  assert.equal(h.tilt('10'), 'tilted 4° (stopped at the edge)');
  for (const bad of ['', '  ', 'x', '400', '5 1', '5 1 2 3']) assert.throws(() => h.tilt(bad), /tilt takes degrees/);
  assert.throws(() => rig().h.tilt('1'), /no image loaded/);
});

test('rotate-line turns the one line it names, says where the edge stopped it, and refuses the rest', () => {
  const { app, h } = rig({ image: { width: 200, height: 300 }, lines: [
    { points: [{ x: 10, y: 10 }, { x: 30, y: 10 }] }, { points: [{ x: 50, y: 50 }, { x: 90, y: 50 }] }] });
  const near = (i, want) => app.lines[i].points.forEach((p, k) => assert.ok(
    Math.abs(p.x - want[k][0]) < 1e-6 && Math.abs(p.y - want[k][1]) < 1e-6, `${p.x},${p.y}`));
  assert.equal(h['rotate-line']('-1 90 50 50'), 'rotated line -1 by 90°');
  near(1, [[50, 50], [50, 90]]);
  near(0, [[10, 10], [30, 10]]);
  assert.equal(called(app, 'saveHistory').length, 1);
  assert.equal(h['rotate-line']('1 90'), 'rotated line 1 by 90°');
  near(0, [[20, 0], [20, 20]]);
  assert.equal(h['rotate-line']('1 90 0 0'), 'rotated line 1 by 45° (stopped at the edge)');
  assert.throws(() => h['rotate-line']('3 10'), /there is no line 3 — the picture has 2/);
  for (const bad of ['', '1', '0 30', '1.5 30', '1 400', '1 x', '1 30 5', '1 30 5 5 5'])
    assert.throws(() => h['rotate-line'](bad), /rotate-line takes a line and degrees/);
  assert.throws(() => rig().h['rotate-line']('1 30'), /no image loaded/);
});

test('theme: dark/light/auto set the mode, anything else the accent, and a bad accent throws', () => {
  const { app, h, stencil } = rig();
  assert.equal(h.theme('dark'), 'theme: dark');
  assert.deepEqual(lastCall(app, 'setThemeMode'), ['setThemeMode', 'dark']);
  assert.equal(h.theme('auto'), 'theme: system');
  h.theme('sky');
  assert.deepEqual(lastCall(app, 'setAccent'), ['setAccent', 'sky']);
  h.theme('#ff5623');
  assert.deepEqual(lastCall(app, 'setCustomAccent'), ['setCustomAccent', '#ff5623']);
  assert.throws(() => h.theme('nope'), /Unknown theme/);
  assert.match(h.theme('')[1], new RegExp(stencil.mainThemes[0]));
});

test('filter, color, crop and flip reach their setters; upload with no URL asks the host for a file', async () => {
  const { app, h, host, picked } = rig({ image: { width: 4, height: 2 }, originalImage: { width: 4, height: 2 } });
  assert.equal(h.filter('bw'), 'filter: bw');
  assert.deepEqual(lastCall(app, 'setImageFilter'), ['setImageFilter', 'bw']);
  h.filter('#00ff00');
  assert.deepEqual(lastCall(app, 'setFilterColor'), ['setFilterColor', '#00ff00']);
  h.color('#112233');
  assert.deepEqual(lastCall(app, 'setColor'), ['setColor', '#112233']);
  h.flip();
  assert.ok(lastCall(app, 'flipImage'));
  assert.throws(() => h.crop('nonsense'), /crop takes edges/);
  await h.upload('', host);
  assert.equal(picked.length, 1);
});

test('open switches to a saved project by name or id; a missing one throws; projects lists them', async () => {
  const { app, h, host } = rig();
  assert.equal(await h.open('beta', host), 'opened Beta');
  assert.deepEqual(lastCall(app, 'switchToProject'), ['switchToProject', 2]);
  assert.equal(await h.open('1', host), 'opened Alpha');
  await assert.rejects(() => h.open('zeta', host), /no project called 'zeta'/);
  const rows = await h.projects('');
  assert.ok(rows.some((r) => /Alpha/.test(r)) && rows.some((r) => /Beta/.test(r)));
  assert.equal(h.undo(), 'undone');
  assert.match(h.reset(), /reset: \d edit/);
});

test('parseBlank: a format or a pixel pair, then a colour; never both, never junk', () => {
  assert.deepEqual(parseBlank('b5 pink'), { format: 'B5', width: null, height: null, color: 'pink' });
  assert.deepEqual(parseBlank('800 600'), { format: null, width: 800, height: 600, color: '#ffffff' });
  assert.equal(parseBlank('a4 800 600'), null);
  assert.equal(parseBlank('800'), null);
  assert.equal(parseBlank('white extra'), null);
  assert.deepEqual(parseBlank(''), { format: null, width: null, height: null, color: '#ffffff' });
});

test('apply <url> draws the fetched layout as an object, and a body that is not JSON throws', async () => {
  const { app, h } = rig({ image: { width: 4, height: 2 } });
  const layout = { imageWidth: 4, imageHeight: 2, lines: [{ points: [{ x: 1, y: 1 }] }] };
  const real = globalThis.fetch;
  try {
    globalThis.fetch = async () => new Response(JSON.stringify(layout));
    assert.equal(await h.apply('https://example.com/l.json'), 'layout drawn');
    assert.deepEqual(lastCall(app, 'installLayout')[1], layout);
    globalThis.fetch = async () => new Response('<html>');
    await assert.rejects(() => h.apply('https://example.com/l.json'), /is not a layout/);
  } finally { globalThis.fetch = real; }
});

test('apply refuses a binary layout and a layout it could not draw instead of printing "drawn"', async () => {
  const { stencil } = rig({ image: { width: 4, height: 2 } });
  assert.throws(() => stencil.applyLayout(new ArrayBuffer(8)), /object or its JSON text/);
  const bare = rig();
  bare.app.export.installLayout = () => false;
  assert.throws(() => bare.stencil.applyLayout({ lines: [] }), /not drawn/);
});
