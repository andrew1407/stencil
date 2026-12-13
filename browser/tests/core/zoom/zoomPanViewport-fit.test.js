// ZoomPan.fitToWindow and clampPanelWidth (js/core/zoom/pan.js): the fit is measured off the
// viewport box, and the panel width is one token every fallback reads.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { ZoomPan } from '../../../js/core/zoom/pan.js';
import { installDom, ROOMY, ROOMY_AVAIL } from '../../helpers/zoomPanViewportDom.js';


// fitToWindow() sizes the fit off the MEASURED availContentHeight(), not fixed window insets:
// with the toolbar expanded a guess runs ~240px generous and the fit clips (user report).

const fitApp = (width, height) => ({
  image: { width, height },
  canvas: { width, height, style: {} },
  storage: { save() {} },
});

test('fit uses the measured viewport box, so the image is never clipped', () => {
  const vp = installDom({ ...ROOMY, containerBottom: 933 });
  vp.clientWidth = 1061;
  const app = fitApp(438, 619);          // the reported portrait image
  const zp = new ZoomPan(app);
  zp.fitToWindow();

  // availContentHeight() is 460; the old guess said 953-220=733 and fit at 100%.
  assert.equal(zp.availContentHeight(), ROOMY_AVAIL);
  assert.equal(app.scale, 0.73);         // floor((460 - 4px frame)/619 * 100)/100
  // The scaled image fits the viewport's CONTENT box — max-height less its 2px frame —
  // which is the comparison the scrollbar actually makes.
  const contentH = parseFloat(vp.style.maxHeight) - zp.viewportChromeY();
  assert.ok(app.canvas.height * app.scale <= contentH, 'fitted image must not overflow');
});

test('fit is bounded by width when the image is wide', () => {
  const vp = installDom({ ...ROOMY, containerBottom: 933 });
  vp.clientWidth = 600;
  const app = fitApp(2000, 400);
  new ZoomPan(app).fitToWindow();
  assert.equal(app.scale, 0.3);          // floor(600/2000 * 100)/100
});

test('fit magnifies a small image to fill the frame, as the desktop does', () => {
  const vp = installDom({ ...ROOMY, containerBottom: 933 });
  vp.clientWidth = 1061;
  const app = fitApp(120, 90);
  const zp = new ZoomPan(app);
  zp.fitToWindow();
  assert.ok(app.scale > 1, 'a small picture is magnified');
  assert.ok(app.canvas.height * app.scale <= zp.availContentHeight() - zp.viewportChromeY(), 'and still fits');
  assert.ok(app.canvas.width * app.scale <= 1061, 'on both axes');
});

test('fit falls back to the window inset when the viewport has no width yet', () => {
  const vp = installDom({ ...ROOMY, containerBottom: 933 });
  vp.clientWidth = 0;                    // pre-layout: measurement is not available
  const app = fitApp(4000, 100);
  new ZoomPan(app).fitToWindow();
  assert.equal(app.scale, 0.32);         // floor((1728-420)/4000 * 100)/100
});

// The coordinates panel's width is PERSISTED, so a width dragged in a large window comes back
// into a small one and must be clamped, or the layout grows wider than the viewport.
test('clampPanelWidth: never leaves the canvas less than its minimum', async () => {
  const { clampPanelWidth, MIN_CANVAS_WIDTH } = await import('../../../js/ui/bindings/panelResizer.js');
  // Room for it → the stored preference is honoured exactly.
  assert.equal(clampPanelWidth(640, 1990), 640);
  assert.equal(clampPanelWidth(400, 1990), 400);
  // The regression: 640 restored into a window that cannot fit it beside the canvas.
  assert.equal(clampPanelWidth(640, 900), 900 - MIN_CANVAS_WIDTH);
  assert.ok(clampPanelWidth(640, 900) + MIN_CANVAS_WIDTH <= 900, 'the canvas keeps its minimum');
  // The 0.7 window fraction and the 640 ceiling still apply…
  assert.equal(clampPanelWidth(9999, 800), Math.min(640, Math.round(800 * 0.7), 800 - MIN_CANVAS_WIDTH));
  // …and the 240 floor wins on a very narrow window, where something has to give.
  assert.equal(clampPanelWidth(400, 300), 240);
  assert.equal(clampPanelWidth(10, 1990), 240);
});

// The drag and its re-clamp on a window resize are driven in tests/ui/bindings/panelResizer.test.js; the one
// --coord-panel-default token and the shrinkable .container are rows in tests/ui/cssContracts/core.test.js.

// followFit: a row above that grows after the load (a skin's toolbar wrapping) shrinks the room; a picture still at the
// fit it was given refits, a zoom the user chose stays (user report: the picture hung past the frame's bottom).
test('a picture still at its fit follows a late change of room; a chosen zoom stays', () => {
  const vp = installDom({ ...ROOMY, containerBottom: 933 });
  vp.clientWidth = 1061;
  const app = fitApp(438, 619);
  const zp = new ZoomPan(app);
  zp.fitToWindow();
  const first = app.scale;
  vp.clientWidth = 300;                  // the room shrank under it
  zp.followFit();
  assert.ok(app.scale < first, 'refitted to the smaller room');
  assert.equal(zp.fitShown, app.scale);
  zp.setZoom(1.5);                        // the user's own zoom
  vp.clientWidth = 1061;
  zp.followFit();
  assert.equal(app.scale, 1.5, 'left alone');
});

// syncRoom sizes the viewport and refits off ONE availContentHeight(): the viewport's max-height write moves neither
// its top nor the rows below it, so the fit takes the room syncViewportHeight() measured instead of forcing a second
// layout read; a sliding control group still makes the fit measure the settled room itself.
test('syncRoom reads the room once and fits to it; a refit still lands where a fresh measure would', () => {
  const vp = installDom({ ...ROOMY, containerBottom: 933 });
  vp.clientWidth = 1061;
  const app = fitApp(438, 619);
  const zp = new ZoomPan(app);
  zp.fitToWindow();
  const rect = vp.getBoundingClientRect;
  let reads = 0;
  vp.getBoundingClientRect = () => { reads++; return rect(); };
  zp.syncRoom();
  assert.equal(reads, 1, 'one layout read of the viewport for the size and the fit');
  assert.equal(vp.style.maxHeight, `${ROOMY_AVAIL}px`);
  assert.equal(app.scale, 0.73, 'still at the fit the measured room gives');
  vp.clientWidth = 300;                   // the room narrowed: the shared read still refits
  zp.syncRoom();
  assert.equal(app.scale, zp.fitScale(), 'the refit is the fit a fresh measure gives');
});
