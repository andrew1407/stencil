// A STUN address in real Chromium (contracts/pair §8): both sides ask it as they gather, each code
// carries the address it saw (a srflx candidate) and the pairing still opens. The STUN responder is
// this machine's own (helpers/ice.js), never a public one.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { pairTabs, sdpOf } from '../../../helpers/pairing/tabs.js';
import { startStun } from '../../../helpers/ice.js';

test('two browsers with a STUN address ask it, carry what it saw in their codes, and pair', async ({ browser, hold }) => {
  const stun = hold(await startStun());
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  for (const p of [host, guest]) await p.evaluate((s) => { window.stencil.pair.stun = s; }, stun.url);
  await host.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 200, height: 100 } });
    await window.stencil.pair.host();
  });
  const { offer, answer } = await pairTabs(host, guest);
  expect(stun.asked).toBeGreaterThanOrEqual(2);
  // A code is gathered once, so a reply a loaded worker answers late is missed by it; a fresh invite gathers again.
  const carried = `${await sdpOf(host, offer)}\n${await sdpOf(guest, answer)}`;
  if (!carried.includes('typ srflx')) {
    await expect.poll(async () => sdpOf(host, await host.evaluate(() => window.stencil.pair.invite('view'))),
      { timeout: 20_000, message: 'a code carries the srflx address the STUN responder saw' }).toContain('typ srflx');
  }
});

// What is and is not a STUN address is the corpus's (addresses.json, walked by the unit suites); this is the field.
test('the Advanced tab refuses a STUN address that is not one and keeps the last good one', async ({ page }) => {
  await gotoApp(page);
  await page.evaluate(() => { window.stencil.pair.stun = 'stun:stun.example.org:3478'; });
  await page.evaluate(() => window.stencil.openWindow('pair'));
  await page.locator('.oi-tab[data-tab="advanced"]').click();
  await page.locator('#pair-stun').fill('turn:relay.example.org');
  await page.locator('#pair-stun').press('Enter');
  await page.locator('#pair-stun').blur();
  await expect(page.locator('#pair-stun')).toHaveValue('stun:stun.example.org:3478');
  expect(await page.evaluate(() => window.stencil.pair.stun)).toBe('stun:stun.example.org:3478');
});
