// The editor on a phone, Chrome in device mode (a Pixel 5's screen, touch, no hover): the toolbar fits
// with no sideways scroll and every control on screen and big enough for a finger, Controls folds it;
// the canvas menu a long press opens sits inside the screen, its Assistant entry opening the chat; and a
// dimmed window holds the page still under a finger, its backdrop over the whole screen, until it closes.
import { test, expect } from '@playwright/test';
import { gotoApp, settleModalAnimations, stillScroll } from '../../../helpers/boot.js';

test.use({ viewport: { width: 393, height: 851 }, hasTouch: true, isMobile: true });   // Pixel 5

const blank = (page) => page.evaluate(() => window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } }));
// Every rect of `sel`'s visible matches drawn past the screen's sides, or under a finger's size.
// A checkbox is measured by its label, the target a finger has; a 1 px input is hidden by design.
const misfits = (page, sel, minSide) => page.evaluate(([s, min]) => [...document.querySelectorAll(s)]
  .map((el) => (el.matches('input[type=checkbox]') ? el.closest('label') || el : el))
  .filter((el) => el.offsetParent !== null && getComputedStyle(el).visibility !== 'hidden')
  .map((el) => ({ el, r: el.getBoundingClientRect() }))
  .filter(({ r }) => r.width > 1 && (r.left < -0.5 || r.right > innerWidth + 0.5 || Math.min(r.width, r.height) < min))
  .map(({ el, r }) => `${el.id || el.className} ${Math.round(r.left)}…${Math.round(r.right)} ${Math.round(r.width)}×${Math.round(r.height)}`), [sel, minSide]);
const inside = (r, w, h) => r.left >= -0.5 && r.top >= -0.5 && r.right <= w + 0.5 && r.bottom <= h + 0.5;
// A finger's swipe over the toolbar (the canvas keeps a finger for itself), by Chrome's own touch scroll
// gesture: a script's scrollTo would pass any lock.
const swipe = async (page, dy) => {
  const cdp = await page.context().newCDPSession(page);
  await cdp.send('Input.synthesizeScrollGesture', { x: 200, y: 180, yDistance: dy, gestureSourceType: 'touch', speed: 1200 });
  await cdp.detach();
};

test('the toolbar fits a phone: no sideways scroll, every control on screen and finger-sized; Controls folds it', async ({ page }) => {
  await gotoApp(page, { motion: 'none' });
  await blank(page);
  expect(await page.evaluate(() => document.documentElement.scrollWidth - innerWidth), 'no sideways scroll').toBeLessThanOrEqual(1);
  expect(await misfits(page, '#controls-body button, #controls-body input, #controls-body select, #toggle-controls', 24)).toEqual([]);
  await page.locator('#toggle-controls').tap();
  await expect(page.locator('#controls-body')).toHaveClass(/hidden/);
  await page.locator('#toggle-controls').tap();
  await expect(page.locator('#controls-body')).not.toHaveClass(/hidden/);
  expect(await misfits(page, '#controls-body button', 24)).toEqual([]);
});

// Device mode sends a long press's touches but not the contextmenu a phone follows them with, so that one
// event is sent here as the phone would: what is proved is the menu a long press opens, on a phone's screen.
test('the canvas menu a long press opens sits inside the screen, and its Assistant entry opens the chat', async ({ page }) => {
  await gotoApp(page, { motion: 'none' });
  await blank(page);
  // The open menu follows the canvas as the page moves, so the press waits for the page to stop scrolling.
  await stillScroll(page);
  const box = await page.locator('#canvas').boundingBox();
  const at = { x: Math.round(box.x + box.width / 2), y: Math.round(box.y + Math.min(box.height / 2, 200)) };
  await page.evaluate(({ x, y }) => document.getElementById('canvas').dispatchEvent(
    new MouseEvent('contextmenu', { clientX: x, clientY: y, button: 2, bubbles: true, cancelable: true })), at);
  const menu = page.locator('#ctx-menu');
  await expect(menu).toHaveClass(/ctx-open/);
  const view = page.viewportSize();
  await expect.poll(async () => inside(await menu.evaluate((el) => el.getBoundingClientRect().toJSON()), view.width, view.height),
    { message: 'the menu is on screen' }).toBe(true);
  // On a touch screen the Assistant entry has no flyout (ui/ctx/assistant.js): a tap closes the menu and
  // opens the chat panel instead.
  await page.locator('#ctx-assist-menu').tap();
  await expect(menu).not.toHaveClass(/ctx-open/);
  await expect(page.locator('#chat-panel')).toHaveClass(/chat-open/);
  expect(inside(await page.locator('#chat-panel').evaluate((el) => el.getBoundingClientRect().toJSON()), view.width, view.height),
    'the chat panel is on screen').toBe(true);
});

test('a dimmed window holds the page still under a finger, its backdrop over the whole screen; closing frees it', async ({ page }) => {
  await gotoApp(page, { motion: 'none' });
  await blank(page);
  expect(await page.evaluate(() => document.scrollingElement.scrollHeight > innerHeight + 50), 'the page scrolls on a phone').toBe(true);
  await page.evaluate(() => scrollTo(0, 0));
  await page.evaluate(() => window.stencil.openWindow('visuals'));
  await settleModalAnimations(page, 'visuals-modal-overlay');
  expect(await page.evaluate(() => document.getElementById('visuals-modal-overlay').classList.contains('modal-popover'))).toBe(false);
  expect(await page.evaluate(() => getComputedStyle(document.documentElement).overflow)).toBe('hidden');
  const before = await page.evaluate(() => scrollY);
  await swipe(page, -400);
  expect(await page.evaluate(() => scrollY), 'a swipe behind the window moves nothing').toBe(before);
  const r = await page.evaluate(() => document.getElementById('visuals-modal-overlay').getBoundingClientRect().toJSON());
  const view = page.viewportSize();
  expect(r.top <= 0.5 && r.left <= 0.5 && r.bottom >= view.height - 0.5 && r.right >= view.width - 0.5, 'the backdrop covers the screen').toBe(true);
  await page.evaluate(() => window.stencil.closeWindow());
  await expect(page.locator('#visuals-modal-overlay')).not.toHaveClass(/modal-open/);
  // The swipe runs on the compositor: it scrolls only once a frame without the lock has been committed.
  await expect.poll(() => page.evaluate(() => getComputedStyle(document.documentElement).overflow)).not.toBe('hidden');
  await page.evaluate(() => new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(done))));
  await swipe(page, -400);
  await expect.poll(() => page.evaluate(() => scrollY), { timeout: 3000 }).toBeGreaterThan(before);
});
