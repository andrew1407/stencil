// A browser's own looks follow across its tabs: the light/dark theme, the motion and an easter-egg skin
// with the look it brings (webcore's still motion, aqua's Sliding) one tab chooses are worn by the others,
// each switch in turn, the stored skin staying the one chosen and the skin's look handed back when it lifts.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../helpers/boot.js';

const type = async (page, word) => {
  await page.bringToFront();
  await page.locator('body').click({ position: { x: 4, y: 4 } });
  await page.keyboard.type(word);
};
const html = (page) => page.locator('html');

test('the theme and the skins one tab wears, the other tabs wear too', async ({ context }) => {
  const one = await gotoApp(await context.newPage());
  const two = await gotoApp(await context.newPage());
  const before = await html(two).getAttribute('data-theme');
  await one.evaluate(() => document.getElementById('theme-toggle').click());
  await expect(html(two)).not.toHaveAttribute('data-theme', before);
  await expect(html(two)).toHaveAttribute('data-theme', await html(one).getAttribute('data-theme'));

  await one.evaluate(() => { window.stencil.motionMode = 'transition'; });
  await expect(html(two)).toHaveAttribute('data-motion', 'transition');

  for (const [word, skin, motion] of [['webcore', 'webcore', 'none'], ['somefruitcompany', 'aqua', 'slide'], ['webcore', 'webcore', 'none']]) {
    await type(one, word);
    await expect(html(one)).toHaveAttribute('data-skin', skin);
    await expect(html(two)).toHaveAttribute('data-skin', skin);
    await expect(html(one)).toHaveAttribute('data-motion', motion);
    await expect(html(two)).toHaveAttribute('data-motion', motion);
    expect(await two.evaluate(() => localStorage.getItem('drawingApp_skin'))).toBe(skin);
  }
  await type(one, 'webcore');
  await expect(html(one)).not.toHaveAttribute('data-skin', /./);
  await expect(html(two)).not.toHaveAttribute('data-skin', /./);
  await expect(html(two)).toHaveAttribute('data-motion', await html(one).getAttribute('data-motion'));
  expect(await two.evaluate(() => localStorage.getItem('drawingApp_skin'))).toBeNull();
});
