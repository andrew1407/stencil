// Each tab wears its own look, and with "Sync visuals across tabs" on, one: the light/dark theme, the motion and an easter-egg skin
// with the look it brings (webcore's still motion, aqua's Sliding) one tab chooses are worn by the others,
// each switch in turn, the stored skin staying the one chosen and the skin's look handed back when it lifts.
import { test, expect } from '@playwright/test';
import { gotoApp, APP_URL } from '../../helpers/boot.js';

const type = async (page, word) => {
  await page.bringToFront();
  await page.locator('body').click({ position: { x: 4, y: 4 } });
  await page.keyboard.type(word);
};
const html = (page) => page.locator('html');

test('the theme and the skins one tab wears, the other tabs wear too', async ({ context }) => {
  const one = await gotoApp(await context.newPage());
  const two = await gotoApp(await context.newPage());
  await one.evaluate(() => { window.stencil.settings.syncVisuals = true; });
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

const look = (page) => page.evaluate(() => {
  const { settings: s } = window.stencil;
  return { theme: document.documentElement.getAttribute('data-theme'), accent: s.mainTheme, motion: s.motionMode, speed: s.motionSpeed,
    drawing: s.drawingAnimations, thickness: s.thickness, fill: s.fillColor, hold: s.holdDrawDelay, synced: s.syncVisuals };
});
const dress = (page) => page.evaluate(() => {
  document.getElementById('theme-toggle').click();
  Object.assign(window.stencil.settings, { motionMode: 'none', motionSpeed: 0.8, drawingAnimations: 'neon', thickness: 9, fillColor: '#112233', holdDrawDelay: 900 });
  window.stencil.settings.mainTheme = 'pink';
});

test('by default a look stays in its tab, over a reload too; the check in Visuals gives it to every tab and off keeps each', async ({ context }) => {
  // gotoApp clears the store on every load, which a reload here must not.
  const open = async () => {
    const page = await context.newPage();
    await page.goto(APP_URL);
    await page.waitForFunction(() => !!window.stencil);
    return page;
  };
  const one = await open(), two = await open();
  const plain = await look(two);
  expect(plain.synced).toBe(false);
  await dress(one);
  await expect.poll(async () => (await look(one)).theme).not.toBe(plain.theme);
  const dressed = await look(one);
  await two.waitForTimeout(500);
  expect(await look(two)).toEqual(plain);
  await two.reload();
  await two.waitForFunction(() => !!window.stencil);
  expect((await look(two)).theme).toBe(plain.theme);
  expect((await look(two)).motion).toBe(plain.motion);

  await one.bringToFront();
  await one.locator('#visuals-btn').click();
  await one.locator('#vs-sync-look').check();
  await expect.poll(() => look(two)).toEqual({ ...dressed, synced: true });
  await two.evaluate(() => { window.stencil.settings.thickness = 5; window.stencil.settings.mainTheme = '#123456'; });
  await expect.poll(async () => { const l = await look(one); return [l.thickness, l.accent]; }).toEqual([5, (await look(two)).accent]);

  await one.locator('#vs-sync-look').uncheck();
  await expect.poll(async () => (await look(two)).synced).toBe(false);
  await one.evaluate(() => { window.stencil.settings.motionMode = 'fire'; window.stencil.settings.thickness = 3; });
  await two.waitForTimeout(500);
  const last = await look(two);
  expect([last.motion, last.thickness]).toEqual(['none', 5]);
});
