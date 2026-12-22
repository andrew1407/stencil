// The Open Image dialog's crop size READ-OUT ("900 x 1300 px · Portrait"): it slides into
// its place in the preview column and back out, so nothing under it is snapped by its
// height. Before this it was a display: none toggle — one 25px jump, gap included.
// Desktop twin: OpenImageDialog::slideCropDims, on the same clock.
import { test, expect } from '@playwright/test';
import { gotoApp, holdClock, stillBoxes } from '../../../helpers/boot.js';
import { pngFile } from '../../../helpers/png.js';

// Motion is ON: the slide is what is under test.
async function openWithPicture(page) {
  await gotoApp(page);
  await page.locator('#load-image-btn').click();
  // AFTER the shell is open: onOpen clears every field, the file input included.
  await expect(page.locator('#open-image-modal-overlay')).toHaveClass(/modal-open/);
  await page.setInputFiles('#open-image-file', pngFile(900, 1300));
  await expect(page.locator('#open-image-crop-row')).toBeVisible({ timeout: 10_000 });
  await stillBoxes(page, '#open-image-modal-overlay');   // the picture's own arrival, out of the way
}

// Click the toggle and sample the read-out's height across its slide, in the page: the flight is paused and
// read at eleven points of its own timeline, then played out, so a loaded renderer drops no sample.
const toggleAndSample = (page) => page.evaluate(async () => {
  const dims = document.getElementById('open-image-crop-dims');
  const slideOf = () => dims.getAnimations().find((a) => a.effect?.getKeyframes().some((k) => 'height' in k));
  document.getElementById('open-image-crop-toggle').click();
  // The slide starts with the click, or the read-out only snaps (a display toggle: no slide at all).
  const flight = slideOf();
  const out = [];
  if (flight) {
    const end = flight.effect.getComputedTiming().endTime, was = flight.currentTime;
    flight.pause();
    for (let i = 1; i < 12; i++) { flight.currentTime = (end * i) / 12; out.push(dims.offsetHeight); }
    flight.currentTime = was;
    flight.play();
    await flight.finished.catch(() => {});
  }
  out.push(dims.offsetHeight);
  return out;
});

test.describe('Open Image crop read-out', () => {
  test('the read-out slides in and out instead of appearing', async ({ page }) => {
    await openWithPicture(page);
    const inward = await toggleAndSample(page);
    const full = Math.max(...inward);
    expect(full).toBeGreaterThan(8);                     // it really arrived
    // The middle of the flight is what a display toggle cannot produce: heights strictly
    // between nothing and the whole line.
    expect(inward.filter((h) => h > 0 && h < full).length).toBeGreaterThanOrEqual(2);
    expect(inward[inward.length - 1]).toBe(full);        // …and it lands open

    const outward = await toggleAndSample(page);
    expect(outward.filter((h) => h > 0 && h < full).length).toBeGreaterThanOrEqual(2);
    expect(outward[outward.length - 1]).toBe(0);         // …and closed
    await expect(page.locator('#open-image-crop-dims')).toBeHidden();
  });

  // The Landscape/Portrait button must not display:none before its own cloud fires (a reflow with no
  // visible cause), nor stay opaque under the falling cloud for the whole flight.
  test('the Landscape/Portrait button reserves its space before showing, and fades WITH its own cloud', async ({ page }) => {
    await page.clock.install();
    await openWithPicture(page);
    const btn = page.locator('#open-image-crop-orientation');
    // The page's clock held from the toggle on: four looks 20 ms of its time apart, all inside CHIP_DUST_MS (630).
    const toggleAndLook = async () => {
      await holdClock(page);
      await page.evaluate(() => document.getElementById('open-image-crop-toggle').click());
      const out = [];
      for (let i = 0; i < 4; i++) {
        await page.clock.runFor(20);
        out.push(await btn.evaluate((el) => ({ w: el.offsetWidth, opacity: Number(getComputedStyle(el).opacity) })));
      }
      await page.clock.resume();
      return out;
    };

    const shown = await toggleAndLook();
    // Space is reserved from the FIRST sampled frame — no width jump once the cloud starts.
    expect(shown.every((s) => s.w === shown[0].w)).toBe(true);
    expect(shown[0].w).toBeGreaterThan(0);
    // …and invisible the whole time the cloud is still forming.
    expect(shown.every((s) => s.opacity === 0)).toBe(true);
    await expect(btn).toHaveCSS('opacity', '1', { timeout: 2000 });

    const hidden = (await toggleAndLook()).map((s) => s.opacity);
    // Faded out almost at once — never left fully opaque under its own falling cloud.
    expect(hidden[hidden.length - 1]).toBeLessThan(0.5);
  });
});
