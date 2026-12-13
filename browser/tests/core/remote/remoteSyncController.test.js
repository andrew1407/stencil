// Unit tests for RemoteSyncController (js/core/remote/syncController.js) — the live co-edit
// engine extracted out of DrawingApp. The debounce/conflict paths are timing+network heavy;
// here we pin the deterministic, side-effect-observable parts: the three server-layout
// adoption helpers (they restore filter/page/formula state into the app), the renderResultBytes
// no-image guard, and that scheduleRemoteSync is a clean no-op for a local-only session.

import { test } from 'node:test';
import assert from 'node:assert/strict';

// DOM is only touched for UI mirroring; the stub document returns null / empty for
// everything, so the guards short-circuit.
import { installDom } from '../../helpers/dom.js';

installDom();

const { RemoteSyncController } = await import('../../../js/core/remote/syncController.js');

const makeApp = (over = {}) => {
  const rec = { syncFormulaUI: [], showFormulaError: [] };
  return {
    rec,
    remoteLink: null,
    image: null,
    imageFilter: 'none', filterColor: '#7c3aed', filterDirty: true,
    pageSize: 'A3', customPageWidth: 21, customPageHeight: 29.7, unit: 'cm',
    allowFormulas: false, formulaX: '', formulaY: '',
    settings: {
      syncFormulaUI: (v) => rec.syncFormulaUI.push(v),
      showFormulaError: (v) => rec.showFormulaError.push(v),
    },
    ...over,
  };
};

test('scheduleRemoteSync: a local-only session (no remoteLink) arms no push and looks up no server', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now: 10_000 });
  let looked = 0;
  const app = makeApp({ remoteLink: null, connections: { get: () => { looked++; return null; } } });
  const sync = new RemoteSyncController(app);
  sync.scheduleRemoteSync();
  t.mock.timers.tick(5000);
  await new Promise((resolve) => setImmediate(resolve));
  assert.equal(looked, 0);
  assert.equal(await sync.saveToServer(), null, 'an explicit save has nowhere to go either');
  assert.equal(looked, 0);
});

test('adoptServerFilter: restores filter + tint and clears the dirty flag', () => {
  const app = makeApp({ imageFilter: 'none', filterDirty: true });
  new RemoteSyncController(app).adoptServerFilter({ imageFilter: 'custom', filterColor: '#010203' });
  assert.equal(app.imageFilter, 'custom');
  assert.equal(app.filterColor, '#010203');
  assert.equal(app.filterDirty, false);   // the server's filter is now ours
});

test('adoptServerFilter: legacy blackAndWhite maps to bw; missing layout is a no-op', () => {
  const app = makeApp({ imageFilter: 'sepia' });
  new RemoteSyncController(app).adoptServerFilter({ blackAndWhite: true });
  assert.equal(app.imageFilter, 'bw');
  const app2 = makeApp({ imageFilter: 'sepia' });
  new RemoteSyncController(app2).adoptServerFilter(null);
  assert.equal(app2.imageFilter, 'sepia');
});

test('adoptServerPageFormat: restores a named format + custom dims', () => {
  const app = makeApp();
  new RemoteSyncController(app).adoptServerPageFormat({ pageSize: 'a4', customPageWidth: 10, customPageHeight: 20 });
  assert.equal(app.pageSize, 'A4');
  assert.equal(app.customPageWidth, 10);
  assert.equal(app.customPageHeight, 20);
});

test('adoptServerFormulas: restores expressions + drives the formula UI', () => {
  const app = makeApp();
  new RemoteSyncController(app).adoptServerFormulas({ allowFormulas: true, formulaX: 'x*2', formulaY: 'y+1' });
  assert.equal(app.allowFormulas, true);
  assert.equal(app.formulaX, 'x*2');
  assert.equal(app.formulaY, 'y+1');
  assert.deepEqual(app.rec.syncFormulaUI, [true]);
  assert.deepEqual(app.rec.showFormulaError, [false]);
});

test('adoptServerFormulas: a peer formula past LIMITS.formulaMaxChars is not kept', () => {
  const app = makeApp();
  const long = 'x' + '+1'.repeat(600);
  new RemoteSyncController(app).adoptServerFormulas({ allowFormulas: true, formulaX: long, formulaY: 'y+1' });
  assert.equal(app.formulaX, '', 'it could never apply on any surface');
  assert.equal(app.formulaY, 'y+1');
});

test('renderResultBytes: no image → null', async () => {
  const bytes = await new RemoteSyncController(makeApp({ image: null })).renderResultBytes();
  assert.equal(bytes, null);
});
