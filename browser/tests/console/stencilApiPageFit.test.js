// window.stencil's page fit: pageFit / pageAnchor route through the settings registry, and
// px2Page / page2Px follow the fit's affine map (page = o + s·pixel) both ways.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStencil, makeApp } from '../helpers/stencilApiRig.js';

test('pageFit and pageAnchor read the app and write through settings.set', () => {
  const app = makeApp({ pageFit: 'crop', pageAnchor: 'center' });
  const sets = [];
  app.settings.set = (k, v) => sets.push([k, v]);
  const stencil = createStencil(app);
  assert.equal(stencil.pageFit, 'crop');
  assert.equal(stencil.settings.pageAnchor, 'center');
  stencil.pageFit = 'placeLandscape';
  stencil.settings.pageAnchor = 'topLeft';
  assert.deepEqual(sets, [['pageFit', 'placeLandscape'], ['pageAnchor', 'topLeft']]);
});

test('px2Page / page2Px invert each other under a place fit', () => {
  // A 200 × 300 px canvas placed on a landscape 30 × 20 cm page: s = min(30/200, 20/300) = 1/15,
  // the image 13⅓ cm wide, so a bottom-right anchor offsets it by 16⅔ cm.
  const app = makeApp({ pageSize: 'custom', customPageWidth: 20, customPageHeight: 30,
    pageFit: 'placeLandscape', pageAnchor: 'bottomRight' });
  const stencil = createStencil(app);
  const p = stencil.px2Page({ x: 0, y: 300 });
  assert.ok(Math.abs(p.x - (30 - 200 / 15)) < 1e-9 && Math.abs(p.y - 20) < 1e-9, JSON.stringify(p));
  const px = stencil.page2Px(p);
  assert.ok(Math.abs(px.x) < 1e-9 && Math.abs(px.y - 300) < 1e-9, JSON.stringify(px));
  const back = stencil.page2Px({ x: 30, y: 0 });
  assert.ok(Math.abs(back.x - 200) < 1e-9 && Math.abs(back.y) < 1e-9, 'the page corner is the image corner');
});

test('page2Px on an empty canvas maps to 0 rather than Infinity', () => {
  const app = makeApp({ pageFit: 'fitPortrait', pageAnchor: 'center', canvas: { width: 0, height: 0 } });
  assert.deepEqual(createStencil(app).page2Px({ x: 5, y: 5 }), { x: 0, y: 0 });
});

test('a page fit never moves a cm crop: edits measure on the crop-mode page', () => {
  const cropUnder = (pageFit) => {
    const app = makeApp({
      pageSize: 'A4', pageFit, pageAnchor: 'bottomLeft', originalImage: {},
      cropRect: { x: 0, y: 0, width: 300, height: 200 },
      effectiveOriginalDims: () => ({ width: 300, height: 200 }),
      canvas: { width: 300, height: 200 },
      defaultCropRect: () => ({ x: 0, y: 0, width: 300, height: 200 }),
      applyCrop: function (rect) { this.calls.push(['applyCrop', rect]); },
    });
    createStencil(app).crop({ x1: '2cm', x2: '-2cm', y1: '1cm', y2: '-1cm' });
    return app.calls.filter((c) => c[0] === 'applyCrop').at(-1)[1];
  };
  const base = cropUnder('crop');
  for (const fit of ['fitPortrait', 'fitLandscape', 'placePortrait', 'placeLandscape'])
    assert.deepEqual(cropUnder(fit), base, fit);
});
