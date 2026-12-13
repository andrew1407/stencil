// A picture landing in a window too narrow for the canvas beside the toolbar: the page scrolls the canvas into
// view once, and stays there. The toolbar's groups re-wrap a moment later, and the page that followed one of
// them moved the canvas a row and closed a menu just opened on it.
import { test, expect } from '@playwright/test';
import { gotoApp, stillBoxes } from '../../../helpers/boot.js';

test.use({ viewport: { width: 390, height: 780 } });   // phone width: the panel stacks under the canvas

test('a picture landing on a narrow page scrolls it once, to the canvas', async ({ page }) => {
  await gotoApp(page);
  await page.evaluate(() => {
    const seen = /** @type {number[]} */ ([]);
    Object.assign(window, { pageScrolls: seen });
    document.addEventListener('scroll', (e) => { if (e.target === document) seen.push(Math.round(window.scrollY)); }, true);
  });
  await page.evaluate(() => window.stencil.blank('#ffffff', { size: { width: 200, height: 150 } }));
  await expect.poll(() => page.evaluate(() => window.scrollY)).toBeGreaterThan(0);
  // The toolbar's groups land (their width transitions run ~0.6 s after the picture) and hold still: a
  // second scroll would have come with that re-wrap.
  await stillBoxes(page, '.controls-wrapper');
  const scrolls = await page.evaluate(() => /** @type {any} */ (window).pageScrolls);
  expect(new Set(scrolls).size, `the page's scroll positions: ${scrolls.join(', ')}`).toBe(1);
});
