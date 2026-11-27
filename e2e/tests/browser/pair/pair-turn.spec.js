// A TURN relay in real Chromium (contracts/pair §8): with the right login the host gathers a relay
// candidate and its code carries it but never the login; with a wrong one there is no relay and the
// direct path still pairs. The relay is this machine's own (helpers/ice.js); the login is session-only.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { pairTabs, sdpOf } from '../../../helpers/pairing/tabs.js';
import { startTurn } from '../../../helpers/ice.js';

const pairWith = async (browser, turn, password) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async ([url, pw]) => {
    window.stencil.pair.setTurn(url, 'relay-user-x9q', pw);
    await window.stencil.blank('#ffffff', { size: { width: 200, height: 100 } });
    await window.stencil.pair.host();
  }, [turn.url, password]);
  const { offer } = await pairTabs(host, guest);
  return { host, offer, sdp: await sdpOf(host, offer) };
};

test('with the right login the host gathers a relay, its code carries it but not the login', async ({ browser, hold }) => {
  const turn = hold(await startTurn({ username: 'relay-user-x9q', password: 'relay-pass-k7w' }));
  const { host, offer, sdp } = await pairWith(browser, turn, 'relay-pass-k7w');
  expect(turn.allocated).toBeGreaterThanOrEqual(1);
  expect(sdp).toContain('typ relay');
  for (const secret of ['relay-user-x9q', 'relay-pass-k7w']) { expect(sdp).not.toContain(secret); expect(offer).not.toContain(secret); }
  expect(await host.evaluate(() => window.stencil.pair.turn)).toMatchObject({ url: turn.url, username: 'relay-user-x9q' });
  expect(JSON.stringify(await host.evaluate(() => window.stencil.pair.turn))).not.toContain('relay-pass-k7w');
  expect(await host.evaluate(() => JSON.stringify(localStorage))).not.toContain('relay-pass-k7w');
});

test('with a wrong password there is no relay, and the direct path still pairs', async ({ browser, hold }) => {
  const turn = hold(await startTurn({ username: 'relay-user-x9q', password: 'relay-pass-k7w' }));
  const { sdp } = await pairWith(browser, turn, 'relay-pass-bad');
  // The relay was asked and said no: an allocation it refused, never one it was not asked for.
  await expect.poll(() => turn.refused, { message: 'the relay refused a wrong login' }).toBeGreaterThanOrEqual(1);
  expect(turn.allocated).toBe(0);
  expect(sdp).not.toContain('typ relay');
});

test('the Advanced tab holds a relay login for the session, never shows the password back, and forgets it', async ({ page }) => {
  await gotoApp(page);
  await page.evaluate(() => window.stencil.openWindow('pair'));
  await page.locator('.oi-tab[data-tab="advanced"]').click();
  await expect(page.locator('#pair-turn-forget')).toBeDisabled();
  await page.locator('#pair-turn').fill('turns:relay.example.org');
  await page.locator('#pair-turn').press('Tab');
  expect(await page.evaluate(() => window.stencil.pair.turn)).toBeNull();
  await page.locator('#pair-turn').fill('turn:relay.example.org:3478');
  await page.locator('#pair-turn-user').fill('relay-user-x9q');
  await page.locator('#pair-turn-pass').fill('relay-pass-k7w');
  await page.locator('#pair-turn-pass').press('Tab');
  await expect.poll(() => page.evaluate(() => window.stencil.pair.turn?.username)).toBe('relay-user-x9q');
  await expect(page.locator('#pair-turn-pass')).toHaveValue('');
  await expect(page.locator('#pair-turn-pass')).toHaveAttribute('placeholder', 'Held for this session');
  expect(await page.evaluate(() => JSON.stringify(localStorage))).not.toContain('relay-pass-k7w');
  await page.locator('#pair-turn-forget').click();
  expect(await page.evaluate(() => window.stencil.pair.turn)).toBeNull();
  await expect(page.locator('#pair-turn')).toHaveValue('');
});
