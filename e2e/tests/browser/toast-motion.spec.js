// A toast comes and goes at the free area's left edge on every motion mode, where Dust's cloud flies:
// Sliding pours it out of that edge and back into it (the genie), Transition slides along it.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../helpers/boot.js';

const toast = (page, text) => page.evaluate((t) => document.querySelector('stencil-notifications').toast(t, 'ok'), text);
// Four in a row retire the oldest at once (MAX_VISIBLE 3): its leave plays now, not after its timer.
const retireOldest = (page) => page.evaluate(() => {
  const n = document.querySelector('stencil-notifications');
  for (const t of ['b', 'c', 'd']) n.toast(t, 'ok');
});
const leaving = (page) => page.evaluate(() => {
  const t = document.querySelector('.notify-toast.notify-leaving');
  return t && { anim: getComputedStyle(t).animationName, hidden: t.style.visibility === 'hidden' };
});
const pours = (page) => page.evaluate(() => document.querySelectorAll('canvas.genie-flight').length);

test('under Sliding a toast pours out of the left edge and back into it', async ({ page }) => {
  await gotoApp(page, { motion: 'slide' });
  await toast(page, 'a');
  await expect(page.locator('.notify-toast').first()).toHaveClass(/genie-driven/);
  await expect.poll(() => pours(page)).toBeGreaterThan(0);
  await expect(page.locator('.notify-toast').first()).not.toHaveClass(/genie-driven/);   // landed
  await retireOldest(page);
  expect(await leaving(page)).toMatchObject({ hidden: true });   // the poured picture is the toast now
  expect(await pours(page)).toBeGreaterThan(0);
});

test('under Transition a toast slides in from the left edge and back out to it', async ({ page }) => {
  await gotoApp(page, { motion: 'transition' });
  await toast(page, 'a');
  expect(await page.locator('.notify-toast').first().evaluate((t) => getComputedStyle(t).animationName)).toBe('notifySlideIn');
  await retireOldest(page);
  expect(await leaving(page)).toMatchObject({ anim: 'notifySlideLeave', hidden: false });
  expect(await pours(page)).toBe(0);
});
