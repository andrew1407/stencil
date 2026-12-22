// Visuals ▸ Top menu look's feel in real Chromium (browser/js/ui/toolbarLook/): an icon takes the pointing hand,
// a left-out one answers a hover as the menu's disabled controls do, a click fades rather than snaps (and only
// while motion is on), and a window opens scrolled to its start. Desktop twin: MainWindow.toolbarLookFlows.gui.cpp.
import { test, expect } from '@playwright/test';
import { gotoApp, settleModalAnimations, stillBoxes } from '../../../helpers/boot.js';
import { item, section, openEditor } from './board.js';

// A box to press at, read once the board holds still: a re-render or reflow mid-read would aim at a stale spot.
const boxAtRest = async (page, loc) => { await stillBoxes(page, '#tl-board', { frames: 3 }); return loc.boundingBox(); };
// The fade runs 150 ms, so it is read in the click's own task: a listener on the document runs after the
// board's, which re-renders the icon and starts the fade. Each opacity animation's keyframes, or [] for a snap.
const watchFade = (page, id) => page.evaluate((key) => {
  window.__e2eFade = null;
  document.addEventListener('click', () => {
    const el = document.querySelector(`#tl-board .tl-item[data-item="${key}"]`);
    window.__e2eFade = el.getAnimations().filter((a) => a.effect?.getKeyframes().some((k) => 'opacity' in k))
      .map((a) => a.effect.getKeyframes().map((k) => Number(k.opacity)));
  }, { once: true });
}, id);
const fades = (page) => page.evaluate(() => window.__e2eFade);

test.describe('Top menu look feel', () => {
  test('an icon points, a section grabs, and a left-out icon stays still under the pointer', async ({ page }) => {
    await gotoApp(page, { motion: 'slide' });
    await openEditor(page);
    expect(await item(page, 'redo').evaluate((el) => getComputedStyle(el).cursor)).toBe('pointer');
    expect(await section(page, 'edit').evaluate((el) => getComputedStyle(el).cursor)).toBe('grab');
    await watchFade(page, 'redo');
    await item(page, 'redo').click();
    await expect(item(page, 'redo')).toHaveClass(/tl-off/);
    const fade = await fades(page);
    expect(fade.length, 'a click fades it, not snaps it').toBeGreaterThan(0);
    expect(fade[0], 'from its shown face down to its faded one, never backwards (a blink)').toEqual([1, 0.7]);
    const rest = await item(page, 'redo').evaluate(async (el) => {
      await Promise.all(el.getAnimations().map((a) => a.finished));
      return { bg: getComputedStyle(el).backgroundColor, ring: getComputedStyle(el).boxShadow };
    });
    expect(rest.ring, 'a left-out icon wears a pale accent ring').toMatch(/inset/);
    await item(page, 'redo').hover();
    // Whatever the hover starts runs out before its look is read (an endless one would be the sweep, read below).
    await item(page, 'redo').evaluate((el) => Promise.all(el.getAnimations({ subtree: true })
      .filter((a) => a.effect?.getComputedTiming().endTime !== Infinity).map((a) => a.finished)));
    const hovered = await item(page, 'redo').evaluate((el) => {
      const s = getComputedStyle(el);
      return { bg: s.backgroundColor, lift: s.transform, glow: s.boxShadow, sweep: getComputedStyle(el, '::after').animationName };
    });
    expect(hovered).toEqual({ bg: rest.bg, lift: 'none', glow: rest.ring, sweep: 'none' });
    // The hint above says what a click and a drag do, so a section carries no tip and an icon only its name.
    expect(await section(page, 'edit').getAttribute('data-title')).toBeNull();
    expect(await item(page, 'redo').getAttribute('data-title')).toBe('Redo');
  });

  test('in a left-out section an icon is not its own: it grabs, and its click shows the section', async ({ page }) => {
    await gotoApp(page, { motion: 'none' });
    await openEditor(page);
    const b = await boxAtRest(page, section(page, 'meta'));
    await page.mouse.click(b.x + b.width - 4, b.y + b.height - 4);
    await expect(section(page, 'meta')).toHaveClass(/tl-off/);
    expect(await item(page, 'links').evaluate((el) => getComputedStyle(el).cursor)).toBe('grab');
    await item(page, 'links').click();
    await expect(section(page, 'meta')).not.toHaveClass(/tl-off/);
    await expect(item(page, 'links')).not.toHaveClass(/tl-off/);
  });

  test('a left-out section is not renamed, and a press away from a name field only ends the rename', async ({ page }) => {
    await gotoApp(page, { motion: 'none' });
    await openEditor(page);
    const b = await boxAtRest(page, section(page, 'meta'));
    await page.mouse.click(b.x + b.width - 4, b.y + b.height - 4);
    await expect(section(page, 'meta')).toHaveClass(/tl-off/);
    await section(page, 'meta').locator('.tl-rename').click({ force: true });
    await expect(page.locator('.tl-rename-input')).toHaveCount(0);
    await expect(section(page, 'meta'), 'its pencil\'s click is the section\'s').not.toHaveClass(/tl-off/);
    await section(page, 'meta').locator('.tl-rename').click();
    await page.locator('.tl-rename-input').fill('About');
    const img = await boxAtRest(page, section(page, 'image'));
    await page.mouse.click(img.x + img.width - 4, img.y + img.height - 4);
    await expect(section(page, 'meta').locator('.tl-sec-title')).toHaveText('About');
    await expect(section(page, 'image'), 'the press only ended the rename').not.toHaveClass(/tl-off/);
    const now = await boxAtRest(page, section(page, 'image'));   // the shorter name reflowed the board
    await page.mouse.click(now.x + now.width - 4, now.y + now.height - 4);
    await expect(section(page, 'image'), 'and the next click is a click again').toHaveClass(/tl-off/);
  });

  test('a double click on a section shows it and everything in it, on an icon too', async ({ page }) => {
    await gotoApp(page, { motion: 'none' });
    await openEditor(page);
    for (const id of ['lineColor', 'lineThickness', 'lineStyle']) await item(page, id).click();   // a swatch, a number, a select
    const b = await boxAtRest(page, section(page, 'line'));
    await page.mouse.click(b.x + b.width - 4, b.y + b.height - 4);
    await expect(section(page, 'line')).toHaveClass(/tl-off/);
    await page.mouse.dblclick(b.x + b.width - 4, b.y + b.height - 4);
    await expect(section(page, 'line')).not.toHaveClass(/tl-off/);
    await expect(section(page, 'line').locator('.tl-item.tl-off')).toHaveCount(0);
    await item(page, 'lineColor').click();
    await item(page, 'lineThickness').dblclick();
    await expect(section(page, 'line').locator('.tl-item.tl-off'), 'the double is the section\'s: no icon toggles back').toHaveCount(0);
  });

  test('with motion off a click changes it at once', async ({ page }) => {
    await gotoApp(page, { motion: 'none' });
    await openEditor(page);
    await watchFade(page, 'redo');
    await item(page, 'redo').click();
    await expect(item(page, 'redo')).toHaveClass(/tl-off/);
    expect(await fades(page)).toEqual([]);
  });

  test('a window opens scrolled to its start, not where it was left', async ({ page }) => {
    await page.setViewportSize({ width: 700, height: 420 });
    await gotoApp(page, { motion: 'none' });
    await openEditor(page);
    const scrolled = (overlay) => page.evaluate((o) => [...document.querySelectorAll(`#${o} *`)].filter((el) => el.scrollTop > 0).length, overlay);
    const moved = await page.evaluate(() => {
      const els = [...document.querySelectorAll('#toolbar-look-modal-overlay *, #visuals-modal-overlay *')].filter((el) => el.scrollHeight > el.clientHeight + 4);
      for (const el of els) el.scrollTop = el.scrollHeight;
      return els.length;
    });
    expect(moved, 'something in the windows scrolls at this size').toBeGreaterThan(0);
    expect(await scrolled('toolbar-look-modal-overlay') + await scrolled('visuals-modal-overlay')).toBeGreaterThan(0);
    await page.locator('#tl-cancel').click();
    await page.keyboard.press('Escape');
    await expect(page.locator('#visuals-modal-overlay')).not.toHaveClass(/modal-open/);
    await page.locator('#visuals-btn').click();
    await settleModalAnimations(page, 'visuals-modal-overlay');
    expect(await scrolled('visuals-modal-overlay'), 'Visuals opens at its start').toBe(0);
    await page.locator('#vs-toolbar-look').click();   // scrolled into view to be pressed
    await settleModalAnimations(page, 'toolbar-look-modal-overlay');
    expect(await scrolled('toolbar-look-modal-overlay'), 'and so does the editor').toBe(0);
  });
});
