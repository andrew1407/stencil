// Hotkeys pressed while the menus that hold their controls are away (browser/js/utils/onScreen.js): the toolbar
// folded, the points list shut or fullscreen's strips parked, the change plays nothing over the page.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../helpers/boot.js';

// Points, lines, two filters forward and four back (through the custom tint, whose fields come and go), compare.
const KEYS = ['Alt+KeyP', 'Alt+KeyL', 'Alt+KeyB', 'Alt+KeyB', 'Alt+Shift+KeyB', 'Alt+Shift+KeyB', 'Alt+Shift+KeyB',
  'Alt+Shift+KeyB', 'Alt+KeyO', 'Alt+KeyP', 'Alt+KeyL'];

const open = async (page, motion) => {
  await gotoApp(page, { motion });
  await page.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 240, height: 200 } });
    window.stencil.setLines([{ points: [{ x: 30, y: 30 }, { x: 200, y: 150 }], color: '#ff0000', thickness: 3 }], { history: false });
  });
};
// Every effect a press mounts on <body>: a cloud, a light, or Sliding's unnamed clip. The "Saved" toast's own
// cloud is no control's: on a slow machine the toast leaves and returns between two presses.
const watch = (page) => page.evaluate(() => {
  window.__fx = [];
  const isToasts = (n) => [...document.querySelectorAll('.notify-toast')].some((t) => t.__dustHost === n);
  new MutationObserver((ms) => {
    for (const n of ms.flatMap((m) => [...m.addedNodes]))
      if (n.matches?.('.disintegrate-host, .check-neon, .reveal-neon, div:not([class]):not([id])') && !isToasts(n)) window.__fx.push(n.className || 'clip');
  }).observe(document.body, { childList: true });
});
const press = async (page) => {
  await page.evaluate(() => { window.__fx.length = 0; });
  for (const k of KEYS) { await page.keyboard.press(k); await page.waitForTimeout(60); }
  // The formula fields come and go as a group, which Sliding flies as a picture.
  for (let i = 0; i < 2; i++) {
    await page.evaluate(() => document.getElementById('allow-formulas').click());
    await page.waitForTimeout(700);
  }
  await page.waitForTimeout(150);
  return page.evaluate(() => window.__fx);
};
const still = (page) => page.waitForTimeout(1300);   // the fold's own flight ends first

for (const motion of ['particles', 'slide', 'transition', 'neon']) {
  test(`${motion}: hotkeys play nothing for controls folded away or parked by fullscreen`, async ({ page }) => {
    await open(page, motion);
    await still(page);
    await watch(page);
    if (motion !== 'transition') expect((await press(page)).length, 'open menus still play their changes').toBeGreaterThan(0);
    await page.locator('#toggle-controls').click();
    await page.locator('#toggle-coord-panel').click();
    await still(page);
    expect(await press(page), 'the toolbar and the points list folded').toEqual([]);
    await page.evaluate(() => { window.stencil.fullscreen = 'windowed'; });
    await expect(page.locator('body')).toHaveClass(/fullscreen-mode/);
    await page.mouse.move(600, 400);
    await still(page);
    await expect(page.locator('#fs-controls-panel')).not.toHaveClass(/fs-panel-visible/);
    expect(await press(page), 'fullscreen, both strips away').toEqual([]);
  });
}
