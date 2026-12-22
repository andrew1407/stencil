// The box's own height ease must never FIGHT a row's own animation (the crop read-out's
// slide): a ResizeObserver notification mid-slide used to cancel-and-restart the box's
// flight on every one of the row's own frames, extending one 380ms ease into ~700ms+ of
// visibly janky, self-correcting motion. Desktop twin: the analogous scroll-bar fight in
// OpenImageDialog::animateHeightTo, fixed alongside this.
import { test, expect } from '@playwright/test';
import { gotoApp, stillBoxes } from '../../../helpers/boot.js';
import { pngFile } from '../../../helpers/png.js';

test('toggling crop never starts a competing box ease while the read-out is sliding', async ({ page }) => {
  await gotoApp(page);
  await page.locator('#load-image-btn').click();
  await expect(page.locator('#open-image-modal-overlay')).toHaveClass(/modal-open/);
  await page.setInputFiles('#open-image-file', pngFile(2400, 1700));
  await expect(page.locator('#open-image-crop-row')).toBeVisible({ timeout: 10_000 });
  await stillBoxes(page, '#open-image-modal-overlay');   // the arrival's own flights, out of the way

  // Each box flight the toggle starts is counted as it starts (box.animate), until the box and the read-out
  // both stand still: a count does not stretch on a loaded machine the way a wall-clock span does.
  const flights = await page.evaluate(() => new Promise((resolve) => {
    const box = document.querySelector('#open-image-modal-overlay .app-modal');
    let starts = 0;
    box.animate = function (...args) { starts += 1; return Element.prototype.animate.apply(this, args); };
    document.getElementById('open-image-crop-toggle').click();
    const dims = document.getElementById('open-image-crop-dims');
    const check = () => {
      if (box.getAnimations().length || dims.getAnimations().length) { requestAnimationFrame(check); return; }
      delete box.animate;
      resolve(starts);
    };
    requestAnimationFrame(() => requestAnimationFrame(check));   // past the ResizeObserver's first turn
  }));
  // A fight cancels and restarts the box's flight on the row's own frames; without one the box eases
  // once, or not at all (the row's own slide was smooth enough on its own).
  expect(flights).toBeLessThanOrEqual(1);
});

// The generic `button { transition: color, … }` tripped the guard above on every tab switch, so
// the height snapped instead of easing: only the read-out's scripted flight may count.
test('a tab switch still eases the box, even though its own tab button is transitioning', async ({ page }) => {
  await gotoApp(page);
  await page.locator('#load-image-btn').click();
  await expect(page.locator('#open-image-modal-overlay')).toHaveClass(/modal-open/);
  await page.setInputFiles('#open-image-file', pngFile(2400, 1700));
  await expect(page.locator('#open-image-crop-row')).toBeVisible({ timeout: 10_000 });
  await stillBoxes(page, '#open-image-modal-overlay');

  // The box's flight is caught as it starts (box.animate) and, once the box stands still, read halfway along
  // its own timeline: a loaded renderer that paints no frame mid-flight still shows where the ease passes.
  const midFlightHeights = await page.evaluate(() => new Promise((resolve) => {
    const box = document.querySelector('#open-image-modal-overlay .app-modal');
    const before = box.getBoundingClientRect().height;
    const flights = [];
    box.animate = function (...args) { const f = Element.prototype.animate.apply(this, args); flights.push(f); return f; };
    document.getElementById('oi-tab-blank').click();
    const check = () => {
      if (box.getAnimations().length) { requestAnimationFrame(check); return; }
      delete box.animate;
      const after = box.getBoundingClientRect().height;
      const samples = flights.map((f) => {
        const end = f.effect.getComputedTiming().endTime;
        f.currentTime = end / 2;
        const h = box.getBoundingClientRect().height;
        f.currentTime = end;
        return h;
      });
      resolve({ before, after, samples });
    };
    requestAnimationFrame(() => requestAnimationFrame(check));   // past the ResizeObserver's first turn
  }));
  // A snap shows only the start and end height; an ease passes through values strictly
  // between them on the way.
  const { before, after, samples } = midFlightHeights;
  expect(after).not.toBeCloseTo(before, 0);
  expect(samples.some((h) => h > Math.min(before, after) + 2 && h < Math.max(before, after) - 2))
    .toBe(true);
});
