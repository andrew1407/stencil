// Top menu look's e2e helpers (browser/js/ui/toolbarLook/): the board's parts by id, the live toolbar's shape,
// opening the editor over Visuals, and a real pointer drag that follows the board as the live gap reflows it.
import { expect } from '@playwright/test';
import { settleModalAnimations } from '../../../helpers/boot.js';

export const board = (page) => page.locator('#tl-board');
export const item = (page, id) => board(page).locator(`.tl-item[data-item="${id}"]`);
export const section = (page, id) => board(page).locator(`.tl-section[data-section="${id}"]`);
// The live toolbar's sections as "Caption: id,id" (the ids of its buttons, fields and selects).
export const toolbarShape = (page) => page.evaluate(() => [...document.querySelectorAll('#controls-body .controls > .ctrl-section')]
  .map((s) => `${s.querySelector('.ctrl-section-label').textContent}: ${[...s.querySelectorAll('.ctrl-section-row [id]')].map((e) => e.id).join(',')}`));
export const sectionOf = (page, id) => page.evaluate((i) => document.getElementById(i)?.closest('#controls-body .ctrl-section')
  ?.querySelector('.ctrl-section-label')?.textContent ?? null, id);

// Visuals stays open under the editor, so a second open only presses Edit… again.
export const openEditor = async (page) => {
  if (!(await page.locator('#visuals-modal-overlay').evaluate((o) => o.classList.contains('modal-open')))) {
    await page.locator('#visuals-btn').click();
    await settleModalAnimations(page, 'visuals-modal-overlay');
  }
  await page.locator('#vs-toolbar-look').click();
  await settleModalAnimations(page, 'toolbar-look-modal-overlay');
  await expect(section(page, 'image')).toBeVisible();
};

// A real pointer drag: press, travel past the 5px threshold, then over the target's left or right edge.
// `grip`: 'center' presses the source's middle, 'corner' its bottom-right padding (a section's own body).
export const drag = async (page, from, to, side = 'center', grip = 'center') => {
  const a = await from.boundingBox();
  const b = await to.boundingBox();
  const x = side === 'left' ? b.x + 3 : side === 'right' ? b.x + b.width - 3 : b.x + b.width / 2;
  const [ax, ay] = grip === 'corner' ? [a.x + a.width - 4, a.y + a.height - 4] : [a.x + a.width / 2, a.y + a.height / 2];
  await page.mouse.move(ax, ay);
  await page.mouse.down();
  await page.mouse.move(ax + 12, ay + 12, { steps: 3 });
  await page.mouse.move(x, b.y + b.height / 2, { steps: 6 });
  // The live gap reflows the board as the pointer travels, so the target is aimed at again where it now stands.
  for (let i = 0; i < 2; i++) {
    const c = await to.boundingBox();
    const cx = side === 'left' ? c.x + 3 : side === 'right' ? c.x + c.width - 3 : c.x + c.width / 2;
    await page.mouse.move(cx, c.y + c.height / 2, { steps: 3 });
  }
  await page.mouse.up();
};
