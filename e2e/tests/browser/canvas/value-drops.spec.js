// Toolbar values dragged onto the canvas with a real mouse (js/ui/drag/): an icon's action, the closed
// Line style, the Points / Lines checks and a Lines-table number each preview over the canvas, take
// nothing back when released off it, and land once when released on it. The unit suites prove the
// hooks; this proves the browser's own pointer pipeline reaches them.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../../helpers/boot.js';

const LINES = [
  { points: [{ x: 40, y: 40 }, { x: 160, y: 90 }], style: 'solid', thickness: 2, pointSize: 4 },
  { points: [{ x: 60, y: 200 }, { x: 300, y: 240 }], style: 'solid', thickness: 6, pointSize: 4 },
];

const seed = (page) => page.evaluate(async (lines) => {
  await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
  const s = window.stencil.imageSize;
  window.stencil.layout = { imageWidth: s.width, imageHeight: s.height, lines };
}, LINES);

const center = async (loc) => {
  const b = await loc.boundingBox();
  expect(b, 'the drag source is on screen').not.toBeNull();
  return { x: b.x + b.width / 2, y: b.y + b.height / 2 };
};

// Press on `from`, glide in steps (one jump would skip the slop and the hover), hover `to`, then `end`.
const drag = async (page, from, to, { hover = null, end = 'up' } = {}) => {
  await page.mouse.move(from.x, from.y);
  await page.mouse.down();
  for (let i = 1; i <= 8; i++) await page.mouse.move(from.x + ((to.x - from.x) * i) / 8, from.y + ((to.y - from.y) * i) / 8);
  if (hover) await hover();
  if (end === 'escape') await page.keyboard.press('Escape');
  await page.mouse.up();
};

const canvasMid = (page) => center(page.locator('#canvas'));
const offCanvas = async (page) => center(page.locator('#line-thickness'));
const state = (page) => page.evaluate(() => {
  const s = window.stencil;
  return {
    size: s.imageSize, styles: s.lines.map((l) => l.style || 'solid'), thick: s.lines.map((l) => l.thickness),
    showPoints: s.settings.showPoints, showLines: s.settings.showLines,
  };
});
const undoDepth = (page) => page.evaluate(() => {
  let n = 0;
  while (n < 50) { const before = JSON.stringify(window.stencil.layout); window.stencil.undo(); if (JSON.stringify(window.stencil.layout) === before) break; n++; }
  for (let i = 0; i < n; i++) window.stencil.redo();
  return n;
});

test.beforeEach(async ({ page }) => {
  await gotoApp(page, { motion: 'none' });
  await seed(page);
});

test('an icon: rotate right previews over the canvas, nothing off it, one turn on the drop', async ({ page }) => {
  const icon = await center(page.locator('#rotate-right'));
  const before = await state(page);
  let mid = null;
  await drag(page, icon, await canvasMid(page), { hover: async () => { mid = await state(page); } });
  expect(mid.size, 'the turn shows while it hovers').toEqual({ width: before.size.height, height: before.size.width });
  const after = await state(page);
  expect(after.size).toEqual(mid.size);
  await page.evaluate(() => window.stencil.undo());
  expect((await state(page)).size, 'one undo takes the one turn back').toEqual(before.size);

  await drag(page, icon, await offCanvas(page));
  expect((await state(page)).size, 'released off the canvas, nothing turns').toEqual(before.size);
});

test('the closed Line style onto the canvas restyles every line in one step', async ({ page }) => {
  await page.evaluate(() => { window.stencil.lineStyle = 'dashed'; });
  const face = page.locator('#line-style').locator('xpath=..').locator('.accent-dd-trigger');
  const from = await center((await face.count()) ? face : page.locator('#line-style'));
  const depth = await undoDepth(page);

  await drag(page, from, await canvasMid(page), { end: 'escape' });
  expect((await state(page)).styles, 'Escape restyles nothing').toEqual(['solid', 'solid']);

  let mid = null;
  await drag(page, from, await canvasMid(page), { hover: async () => { mid = await state(page); } });
  expect(mid.styles, 'every line previews the style').toEqual(['dashed', 'dashed']);
  expect((await state(page)).styles).toEqual(['dashed', 'dashed']);
  expect(await undoDepth(page), 'one history step').toBe(depth + 1);
});

for (const [id, key] of [['show-points', 'showPoints'], ['show-lines', 'showLines']]) {
  test(`the ${key === 'showPoints' ? 'Points' : 'Lines'} check previews toggled and toggles on the drop`, async ({ page }) => {
    const label = page.locator(`label:has(#${id})`);
    const box = page.locator(`#${id}`);
    const from = await center(label);
    const on = (await state(page))[key];
    const depth = await undoDepth(page);

    let mid = null;
    await drag(page, from, await canvasMid(page), { hover: async () => { mid = { s: await state(page), box: await box.isChecked() } } });
    expect(mid.s[key], 'the canvas shows it toggled').toBe(!on);
    expect(mid.box, 'the box itself waits for the drop').toBe(on);
    expect(await box.isChecked()).toBe(!on);
    expect((await state(page))[key]).toBe(!on);

    await drag(page, from, await offCanvas(page));
    expect((await state(page))[key], 'released off the canvas, nothing toggles').toBe(!on);
    expect(await undoDepth(page), 'a view switch, never an undo step').toBe(depth);
  });
}

test('a Lines-table thickness onto another row\'s cell, then onto the canvas', async ({ page }) => {
  await page.locator('#coord-tab-lines').click();
  const cell = (row) => page.locator(`#lines-list .lines-row[data-idx="${row}"] .lines-num[data-prop="thickness"]`);
  await expect(cell(0)).toBeVisible();
  await expect(cell(1)).toBeVisible();

  let mid = null;
  await drag(page, await center(cell(1)), await center(cell(0)), { hover: async () => { mid = await state(page); } });
  expect(mid.thick, 'the target row previews the number').toEqual([6, 6]);
  expect((await state(page)).thick).toEqual([6, 6]);
  await page.evaluate(() => window.stencil.undo());
  expect((await state(page)).thick, 'one step').toEqual([2, 6]);

  await page.evaluate(() => { window.stencil.lines[1].thickness = 9; });
  await drag(page, await center(cell(1)), await canvasMid(page), { hover: async () => { mid = await state(page); } });
  expect(mid.thick, 'every line previews it').toEqual([9, 9]);
  expect((await state(page)).thick).toEqual([9, 9]);
});
