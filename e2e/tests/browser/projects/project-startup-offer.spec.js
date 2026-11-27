// The Projects window a new, empty tab offers (ui/projects/list/liveRefresh.js opensAtBoot): it opens
// while a saved project is open in no tab, and stays shut once every saved project is open in one.
import { test, expect } from '@playwright/test';
import { APP_URL, gotoApp } from '../../../helpers/boot.js';

const offered = (page) => page.evaluate(() => document.getElementById('projects-modal-overlay').classList.contains('modal-open'));
// A later tab of the same profile: gotoApp would clear the storage the projects live in.
const newTab = async (context) => {
  const page = await context.newPage();
  await page.goto(APP_URL);
  await page.waitForFunction(() => !!window.stencil, null, { timeout: 15_000 });
  return page;
};
// A tab decides on the roster its tabs' handshake brings (liveRefresh.js whenReady), so once its facade lists
// `open` saved projects as open in some tab, that handshake and its decision are behind it.
const staysShut = async (page, open) => {
  await expect.poll(() => page.evaluate(() => window.stencil.getProjects().length)).toBe(open);
  expect(await offered(page)).toBe(false);
};

test('a new tab offers the projects no tab holds, and not once every one is open somewhere', async ({ context }) => {
  await context.clock.install();
  const a = await gotoApp(await context.newPage());
  await a.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 40, height: 30 } });
    window.stencil.newEditor();
    await window.stencil.blank('#000000', { size: { width: 40, height: 30 } });
  });

  const b = await newTab(context);   // two saved, one open in A: one is left to open
  await expect.poll(() => offered(b), { timeout: 5000 }).toBe(true);
  const free = b.locator('#projects-modal-overlay .project-row[data-id]').filter({ hasNotText: 'opened in another tab' });
  await expect(free).toHaveCount(1);
  await free.dblclick();
  await expect.poll(() => offered(b)).toBe(false);
  await staysShut(a, 2);   // the first tab made both; it opened with none saved, and hears B open the other

  await staysShut(await newTab(context), 2);   // both are open now, in A and in B
  // B's opening left a trailing view save and its tab broadcast: run them now, so B goes with nothing in flight.
  await b.clock.runFor(2000);
  await b.close();   // its tab gone, B's project is free again
  const d = await newTab(context);
  await expect.poll(() => offered(d), { timeout: 5000 }).toBe(true);
});
