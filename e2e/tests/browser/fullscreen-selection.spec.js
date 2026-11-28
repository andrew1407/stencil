// The fullscreen selection overlay in real Chromium (browser/js/ui/fullscreen/selectionBar.js): it comes up
// with fullscreen over a selected line, stays laid out for its whole Transition exit, hides at once under
// motion None, and leaving fullscreen drops it mid-exit.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../helpers/boot.js';

const LINE = [{ points: [{ x: 30, y: 30 }, { x: 200, y: 30 }, { x: 200, y: 150 }], color: '#ff0000', thickness: 3 }];
const bar = (page) => page.locator('#fs-selection-panel');
const display = (page) => bar(page).evaluate((p) => p.style.display);
const running = (page) => bar(page).evaluate((p) => p.getAnimations().length);

// The top band spans the overlay (fullscreen/triggers.js): a pointer reveals the strip first, which moves the
// overlay below it, and only then reaches the overlay's own buttons.
const deselect = async (page) => {
  const b = await bar(page).locator('#fs-sel-deselect').boundingBox();
  await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2);
  await expect(page.locator('#fs-controls-panel')).toHaveClass(/fs-panel-visible/);
  await expect.poll(() => page.evaluate(() => document.getElementById('fs-sel-deselect').getBoundingClientRect().top
    >= document.getElementById('fs-controls-panel').getBoundingClientRect().bottom - 1)).toBe(true);
  await expect.poll(() => page.evaluate(() => {
    const r = document.getElementById('fs-sel-deselect').getBoundingClientRect();
    return document.elementFromPoint(r.x + r.width / 2, r.y + r.height / 2)?.closest('#fs-sel-deselect') !== null;
  })).toBe(true);
  await bar(page).locator('#fs-sel-deselect').click();
};

// A selected line, then fullscreen: the overlay mirrors the selection once fullscreen has laid out.
const selectedInFullscreen = async (page, motion) => {
  await gotoApp(page, { motion });
  await page.evaluate(async (lines) => {
    await window.stencil.blank('#ffffff', { size: { width: 240, height: 200 } });
    window.stencil.setLines(lines, { history: false });
  }, LINE);
  await page.locator('#coord-tab-lines').click();
  await page.locator('#lines-list .lines-row td').first().click();
  await expect(page.locator('#selection-panel')).toBeVisible();
  await page.evaluate(() => { window.stencil.fullscreen = 'windowed'; });
  await expect(page.locator('body')).toHaveClass(/fullscreen-mode/);
  await expect.poll(() => display(page)).toBe('block');
  await expect(bar(page).locator('#fs-sel-deselect')).toBeVisible();
};

test('under Transition the overlay stays laid out while it shrinks, then hides', async ({ page }) => {
  await selectedInFullscreen(page, 'transition');
  await deselect(page);
  expect(await display(page), 'laid out for its exit').toBe('block');
  expect(await running(page), 'the shrink plays').toBeGreaterThan(0);
  await expect.poll(() => display(page)).toBe('none');
});

test('under motion None the overlay hides at once', async ({ page }) => {
  await selectedInFullscreen(page, 'none');
  await deselect(page);
  expect(await display(page)).toBe('none');
});

test('leaving fullscreen mid-exit drops the overlay at once', async ({ page }) => {
  await selectedInFullscreen(page, 'transition');
  await deselect(page);
  expect(await running(page)).toBeGreaterThan(0);
  await page.evaluate(() => { window.stencil.fullscreen = 'none'; });
  expect(await display(page)).toBe('none');
  expect(await running(page), 'nothing left in the air').toBe(0);
});
