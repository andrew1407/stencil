// Visuals ▸ Top menu look in real Chromium (browser/js/ui/toolbarLook/, ui/toolbar/arrange.js): a click leaves an
// icon or a whole section out, drags reorder and grow a new section (their detail: drag.spec.js), the pencil renames, the editor's
// icon never leaves, Save moves the live toolbar and survives a reload, Cancel drops the edit, and Reset All asks
// first. Desktop twin: desktop/tests/app/toolbar/MainWindow.toolbarLook*.gui.cpp.
import { test, expect } from '@playwright/test';
import { gotoApp, APP_URL } from '../../../helpers/boot.js';
import { board, item, section, toolbarShape, sectionOf, openEditor, drag } from './board.js';

test.describe('Top menu look', () => {
  test.beforeEach(async ({ page }) => { await gotoApp(page, { motion: 'none' }); });

  test('edits on the board, then Save moves the live toolbar and a reload keeps it', async ({ page }) => {
    const built = await toolbarShape(page);
    await openEditor(page);
    await expect(page.locator('#tl-save')).toBeDisabled();

    await item(page, 'rotateLeft').click();
    await expect(item(page, 'rotateLeft')).toHaveClass(/tl-off/);
    await drag(page, item(page, 'console'), board(page).locator('.tl-new'));
    await expect(section(page, 'custom1').locator('.tl-sec-title')).toHaveText('New Section');
    await drag(page, item(page, 'chat'), item(page, 'console'), 'left');
    await expect.poll(() => section(page, 'custom1').locator('.tl-item').evaluateAll((els) => els.map((e) => e.dataset.item))).toEqual(['chat', 'console']);
    await drag(page, item(page, 'script'), board(page).locator('.tl-new'));
    await expect(section(page, 'custom2').locator('.tl-sec-title')).toHaveText('New Section 1');
    await drag(page, section(page, 'settings'), section(page, 'image'), 'left', 'corner');
    await expect(board(page).locator('.tl-section').first()).toHaveAttribute('data-section', 'settings');
    await section(page, 'formula').locator('.tl-sec-head').click({ position: { x: 8, y: 8 } });   // on its caption
    await expect(section(page, 'formula')).toHaveClass(/tl-off/);

    await section(page, 'custom1').locator('.tl-rename').click();
    const field = section(page, 'custom1').locator('.tl-rename-input');
    await field.fill('Talk & tools');
    await field.press('Enter');
    await expect(section(page, 'custom1').locator('.tl-sec-title')).toHaveText('Talk & tools');

    await item(page, 'visuals').click();
    await expect(item(page, 'visuals')).not.toHaveClass(/tl-off/);

    await page.locator('#tl-save').click();
    await expect(page.locator('#toolbar-look-modal-overlay')).not.toHaveClass(/modal-open/);
    const shaped = await toolbarShape(page);
    expect(shaped[0]).toMatch(/^Settings:/);
    expect(shaped).toContain('Talk & tools: chat-btn,console-btn');
    expect(shaped).toContain('New Section 1: script-btn');
    expect(shaped.join('|')).not.toContain('allow-formulas');
    await expect(page.locator('#rotate-left')).toBeHidden();
    expect(shaped).not.toEqual(built);

    // A fresh tab of the same browser: gotoApp's start-clean script belongs to the first page only.
    const again = await page.context().newPage();
    await again.goto(APP_URL);
    await again.waitForFunction(() => !!window.stencil);
    expect(await toolbarShape(again)).toEqual(shaped);
  });

  test('Cancel drops the edit; Reset All asks first, then Save puts the toolbar back as written', async ({ page }) => {
    const built = await toolbarShape(page);
    await openEditor(page);
    await item(page, 'undo').click();
    await page.locator('#tl-cancel').click();
    expect(await toolbarShape(page)).toEqual(built);

    await openEditor(page);
    await drag(page, item(page, 'flip'), board(page).locator('.tl-new'));
    await page.locator('#tl-save').click();
    await expect.poll(() => sectionOf(page, 'flip-horizontal')).toBe('New Section');

    await openEditor(page);
    await page.locator('#tl-reset').click();
    await expect(page.locator('#confirm-modal-overlay')).toHaveClass(/modal-open/);
    await page.locator('#confirm-modal-cancel').click();
    await expect(section(page, 'custom1')).toBeVisible();
    await page.locator('#tl-reset').click();
    await page.locator('#confirm-modal-confirm').click();
    await expect(section(page, 'custom1')).toHaveCount(0);
    await page.locator('#tl-save').click();
    await expect.poll(() => toolbarShape(page)).toEqual(built);
    await expect.poll(() => page.evaluate(() => localStorage.getItem('drawingApp_toolbarLayout'))).toBeNull();
  });

  test('an image-only icon moved out of Image still waits for an image', async ({ page }) => {
    await openEditor(page);
    await drag(page, item(page, 'saveImage'), item(page, 'console'), 'left');
    await page.locator('#tl-save').click();
    await expect.poll(() => sectionOf(page, 'save-image')).toBe('Data');
    await expect(page.locator('#save-image')).toBeHidden();
    await page.evaluate(() => window.stencil.blank('#ffffff', { size: { width: 200, height: 150 } }));
    await expect(page.locator('#save-image')).toBeVisible();
    expect(await sectionOf(page, 'save-image')).toBe('Data');
    await expect(page.locator('#load-image-btn')).toBeHidden();
  });

  test('a look saved in fullscreen restyles the hosted strip', async ({ page }) => {
    await page.evaluate(() => { window.stencil.fullscreen = 'windowed'; });
    await expect(page.locator('body')).toHaveClass(/fullscreen-mode/);
    await page.evaluate(async () => {
      const m = await import('/js/core/settings/toolbarLayout.js');
      const { TOOLBAR_ITEM_IDS: known } = await import('/js/ui/toolbar/arrange.js');
      m.saveToolbarLayout(m.newToolbarSection(m.defaultToolbarLayout(known), 'help'), known);
    });
    await expect.poll(() => page.evaluate(() => [...document.querySelectorAll('#fs-controls-panel .ctrl-section-label')]
      .map((l) => l.textContent).at(-1))).toBe('New Section');
  });

  test('a click anywhere on a section shows or hides it; a click on an icon is the icon only', async ({ page }) => {
    await openEditor(page);
    const corner = async () => {
      const b = await section(page, 'meta').boundingBox();
      await page.mouse.click(b.x + b.width - 4, b.y + b.height - 4);
    };
    const titleColor = (id) => section(page, id).locator('.tl-sec-title').evaluate((t) => getComputedStyle(t).color);
    const rest = await titleColor('meta');
    const b = await section(page, 'meta').boundingBox();
    await page.mouse.move(b.x + b.width - 4, b.y + b.height - 4);
    await expect.poll(() => titleColor('meta'), { message: 'the caption lights with its section' }).not.toBe(rest);
    expect(await titleColor('projects')).toBe(rest);
    expect(await section(page, 'meta').locator('.tl-sec-title').evaluate((t) => getComputedStyle(t).pointerEvents),
      'the caption has no hover of its own').toBe('none');
    await corner();
    await expect(section(page, 'meta')).toHaveClass(/tl-off/);
    await corner();
    await expect(section(page, 'meta')).not.toHaveClass(/tl-off/);
    await item(page, 'links').click();
    await expect(item(page, 'links')).toHaveClass(/tl-off/);
    await expect(section(page, 'meta')).not.toHaveClass(/tl-off/);
  });

  test('a long section wraps its items under its one caption', async ({ page }) => {
    await page.setViewportSize({ width: 900, height: 800 });
    await page.evaluate(async () => {
      const m = await import('/js/core/settings/toolbarLayout.js');
      const { TOOLBAR_ITEM_IDS: known } = await import('/js/ui/toolbar/arrange.js');
      let l = m.defaultToolbarLayout(known);
      for (const id of ['console', 'script', 'filter', 'compare', 'showPoints', 'lineColor', 'pageSize', 'units', 'flip', 'undo', 'redo', 'help'])
        l = m.moveToolbarItem(l, id, 'image');
      m.saveToolbarLayout(l, known);
    });
    await openEditor(page);
    const tops = await section(page, 'image').locator('.tl-item').evaluateAll((els) => new Set(els.map((e) => Math.round(e.getBoundingClientRect().top))).size);
    expect(tops).toBeGreaterThan(1);
    await expect(section(page, 'image').locator('.tl-sec-title')).toHaveCount(1);
    const [secRight, boardRight] = await page.evaluate(() => [document.querySelector('[data-section="image"]').getBoundingClientRect().right,
      document.getElementById('tl-board').getBoundingClientRect().right]);
    expect(secRight).toBeLessThanOrEqual(boardRight + 1);
  });

  test('controls are drawn as the menu draws them: a select arrow, a tick, a swatch', async ({ page }) => {
    await openEditor(page);
    await expect(item(page, 'filter').locator('.tl-select svg')).toHaveCount(1);
    await expect(item(page, 'showPoints').locator('.tl-check')).toHaveCount(1);
    await expect(item(page, 'lineColor').locator('.tl-swatch')).toHaveCount(1);
    await expect(item(page, 'lineThickness').locator('.tl-number')).toHaveText('2');
  });

  test('on a phone the board stacks one section per line', async ({ page }) => {
    await page.setViewportSize({ width: 390, height: 844 });
    await openEditor(page);
    const widths = await board(page).locator('.tl-section').evaluateAll((els) => els.map((e) => e.getBoundingClientRect().width));
    const full = await board(page).evaluate((b) => b.getBoundingClientRect().width);
    for (const w of widths) expect(Math.abs(w - full)).toBeLessThan(2);
  });
});
