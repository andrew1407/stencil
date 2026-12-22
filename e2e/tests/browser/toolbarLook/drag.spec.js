// Top menu look's drags in real Chromium (browser/js/ui/toolbarLook/boardDrag.js, boardSlot.js): an item lands
// exactly where it is dropped — the gap between two icons, a section's free space — with the dashed gap and the
// ghost showing it on the way, and the cursor points over an icon, is an open hand over a section and a closed one for a whole drag.
// Desktop twin: desktop/tests/app/toolbar/MainWindow.toolbarLookDrag.gui.cpp.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../../helpers/boot.js';
import { item, section, openEditor } from './board.js';

test.describe('Top menu look drags', () => {
  test.beforeEach(async ({ page }) => { await gotoApp(page, { motion: 'none' }); });

  test('an item lands exactly where it is dropped: in the gap between two icons, or in the free space of a section', async ({ page }) => {
    await openEditor(page);
    const ids = (sec) => section(page, sec).locator('.tl-item').evaluateAll((els) => els.map((e) => e.dataset.item));
    // Into the 6px gap between Copy image and Share image, the placeholder opening there while the button is held.
    const from = await item(page, 'showPoints').boundingBox();
    const left = await item(page, 'copyImage').boundingBox();
    const right = await item(page, 'shareImage').boundingBox();
    const gapX = (left.x + left.width + right.x) / 2;
    await page.mouse.move(from.x + from.width / 2, from.y + from.height / 2);
    await page.mouse.down();
    await page.mouse.move(from.x + from.width / 2 + 15, from.y + 10, { steps: 3 });
    await page.mouse.move(gapX, left.y + left.height / 2, { steps: 10 });
    await expect(section(page, 'image').locator('.tl-placeholder')).toHaveCount(1);
    await expect(page.locator('.tl-ghost')).toHaveCount(1);
    await page.mouse.up();
    await expect(page.locator('.tl-placeholder, .tl-ghost')).toHaveCount(0);
    expect((await ids('image')).slice(0, 3)).toEqual(['saveImage', 'copyImage', 'showPoints']);
    // Into the empty space after the last icon of Description & attributes: it joins the end of that row.
    const u = await item(page, 'undo').boundingBox();
    await page.mouse.move(u.x + u.width / 2, u.y + u.height / 2);
    await page.mouse.down();
    await page.mouse.move(u.x + u.width / 2 + 15, u.y + 10, { steps: 3 });
    for (let i = 0; i < 3; i++) {   // aimed again as the gap reflows the board
      const meta = await section(page, 'meta').boundingBox();
      const last = await item(page, 'links').boundingBox();
      expect(last.x + last.width).toBeLessThan(meta.x + meta.width - 20);
      await page.mouse.move(meta.x + meta.width - 12, last.y + last.height / 2, { steps: 5 });
    }
    await page.mouse.up();
    await expect.poll(() => ids('meta')).toEqual(['description', 'keywords', 'links', 'undo']);
  });

  test('the cursor points over an icon, is an open hand over a section, and a closed hand for the whole of a drag', async ({ page }) => {
    await openEditor(page);
    const cursorAt = (x, y) => page.evaluate(([px, py]) => getComputedStyle(document.elementFromPoint(px, py)).cursor, [x, y]);
    const it = await item(page, 'console').boundingBox();
    const sec = await section(page, 'meta').boundingBox();
    expect(await cursorAt(it.x + it.width / 2, it.y + it.height / 2)).toBe('pointer');
    expect(await cursorAt(sec.x + sec.width - 4, sec.y + sec.height - 4)).toBe('grab');
    await page.mouse.move(it.x + it.width / 2, it.y + it.height / 2);
    await page.mouse.down();
    await page.mouse.move(it.x + it.width / 2 + 20, it.y + 20, { steps: 4 });
    await expect.poll(() => cursorAt(sec.x + sec.width / 2, sec.y + sec.height / 2)).toBe('grabbing');
    await expect.poll(() => cursorAt(5, 5)).toBe('grabbing');
    await page.mouse.up();
    await expect.poll(() => cursorAt(5, 5)).not.toBe('grabbing');
  });
});
