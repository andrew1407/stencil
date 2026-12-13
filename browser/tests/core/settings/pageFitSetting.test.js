// The page fit as a setting: the registry validates and commits it, the toolbar slot follows
// it (crop button for Crop, the anchor for a Place fit), a stored layout restores it (absent =
// crop / center), an adopted one moves it only when it names one, and a saved layout measures by it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { makeApp, SettingsController } from '../../helpers/settingsControllerRig.js';

const { applyStoredPage } = await import('../../../js/core/storage/storedLayout.js');
const { adoptServerPageFormat } = await import('../../../js/ui/canvas/serverLayoutPaint.js');
const { layoutLineLengthCm } = await import('../../../js/core/settings/units.js');
const { buildLayoutState } = await import('../../../js/core/project/meta/projectMeta.js');

const slot = () => {
  const crop = document.register('crop-image', document.createElement('button'));
  const group = document.register('page-anchor-group', document.createElement('span'));
  group.style.display = 'none';
  const fit = document.register('page-fit', document.createElement('select'));
  const anchor = document.register('page-anchor', document.createElement('select'));
  return { crop, group, fit, anchor };
};

test('pageFit: any case of a table key, mirrored, and the slot follows it', () => {
  const els = slot();
  const app = makeApp({ pageFit: 'crop', pageAnchor: 'center' });
  const s = new SettingsController(app);
  s.set('pageFit', 'PLACEPORTRAIT');
  assert.equal(app.pageFit, 'placePortrait');
  assert.equal(els.fit.value, 'placePortrait');
  assert.equal(els.crop.style.display, 'none', 'the crop button leaves');
  assert.notEqual(els.group.style.display, 'none', 'the anchor takes its spot');
  assert.deepEqual([app.rec.coordUpdate, app.rec.redraw, app.rec.save, app.rec.remoteSync], [1, 1, 1, 1]);
  s.set('pageFit', 'fitLandscape');
  assert.equal(els.crop.style.display, 'none');
  assert.equal(els.group.style.display, 'none', 'a Fit mode shows neither');
  s.set('pageFit', 'crop');
  assert.notEqual(els.crop.style.display, 'none', 'Crop alone brings the button back');
  assert.throws(() => s.set('pageFit', 'stretch'), /Unknown page fit: stretch/);
  for (const inherited of ['constructor', '__proto__', 'toString'])
    assert.throws(() => s.set('pageFit', inherited), /Unknown page fit/, `${inherited} is no mode`);
  assert.equal(app.pageFit, 'crop');
});

test('pageAnchor: validated against the anchors, mirrored', () => {
  const els = slot();
  const app = makeApp({ pageFit: 'placeLandscape', pageAnchor: 'center' });
  const s = new SettingsController(app);
  s.set('pageAnchor', 'bottomright');
  assert.equal(app.pageAnchor, 'bottomRight');
  assert.equal(els.anchor.value, 'bottomRight');
  assert.throws(() => s.set('pageAnchor', 'middle'), /Unknown page anchor/);
  assert.equal(app.pageAnchor, 'bottomRight');
});

test('a stored layout restores its fit; one from before it, or with a stale value, reads as crop / center', () => {
  const app = makeApp({ pageFit: 'fitPortrait', pageAnchor: 'topLeft' });
  applyStoredPage(app, { pageFit: 'placeLandscape', pageAnchor: 'rightCenter' });
  assert.deepEqual([app.pageFit, app.pageAnchor], ['placeLandscape', 'rightCenter']);
  applyStoredPage(app, {});
  assert.deepEqual([app.pageFit, app.pageAnchor], ['crop', 'center']);
  applyStoredPage(app, { pageFit: 'zoom', pageAnchor: 42 });
  assert.deepEqual([app.pageFit, app.pageAnchor], ['crop', 'center']);
});

test('an adopted layout moves the fit only when it names one', () => {
  slot();
  const app = makeApp({ pageFit: 'fitPortrait', pageAnchor: 'topLeft' });
  adoptServerPageFormat(app, { pageSize: 'A4' });
  assert.deepEqual([app.pageFit, app.pageAnchor], ['fitPortrait', 'topLeft'], 'a layout from before it keeps ours');
  adoptServerPageFormat(app, { pageFit: 'placePortrait', pageAnchor: 'bogus' });
  assert.deepEqual([app.pageFit, app.pageAnchor], ['placePortrait', 'center']);
});

test('the session layout carries the fit', () => {
  const app = makeApp({ pageFit: 'placePortrait', pageAnchor: 'topRight', canvas: { width: 10, height: 10 } });
  const layout = buildLayoutState(app);
  assert.deepEqual([layout.pageFit, layout.pageAnchor], ['placePortrait', 'topRight']);
});

test('a picture at its fit saves no zoom, so it reopens as the fit; a zoom the user chose is saved as it stands', () => {
  const app = makeApp({ canvas: { width: 10, height: 10 }, scale: 0.42, zoomPan: { fitShown: 0.42 } });
  assert.equal(buildLayoutState(app).zoom, undefined, 'at its fit');
  assert.equal(JSON.parse(JSON.stringify(buildLayoutState(app))).zoom, undefined, 'and absent from the stored text');
  app.scale = 0.5;
  assert.equal(buildLayoutState(app).zoom, 0.5, 'zoomed away from it');
  assert.equal(buildLayoutState({ ...app, zoomPan: undefined }).zoom, 0.5, 'never fitted: the number');
});

test('layoutLineLengthCm measures by the layout fit', () => {
  // A 400 × 200 px image on A4 (21 × 29.7). Crop turns the page landscape: 29.7 / 400 cm per px.
  const base = { pageSize: 'A4', imageWidth: 400, imageHeight: 200, lines: [{ points: [{ x: 0, y: 0 }, { x: 100, y: 0 }] }] };
  const near = (a, b) => Math.abs(a - b) < 1e-9;
  assert.ok(near(layoutLineLengthCm(base), 100 * 29.7 / 400), 'crop as before');
  assert.ok(near(layoutLineLengthCm({ ...base, pageFit: 'fitPortrait' }), 100 * 21 / 400), 'stretched onto a portrait page');
  // Place: one scale, the smaller of 21/400 and 29.7/200.
  assert.ok(near(layoutLineLengthCm({ ...base, pageFit: 'placePortrait', pageAnchor: 'topLeft' }), 100 * 21 / 400));
  const tall = { ...base, lines: [{ points: [{ x: 0, y: 0 }, { x: 0, y: 100 }] }] };
  assert.ok(near(layoutLineLengthCm({ ...tall, pageFit: 'fitPortrait' }), 100 * 29.7 / 200), 'per axis');
  assert.ok(near(layoutLineLengthCm({ ...tall, pageFit: 'placePortrait' }), 100 * 21 / 400), 'uniform');
});
