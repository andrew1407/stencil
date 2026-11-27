// Following the host's editor (contracts/pair §6a) in real Chromium: a guest opens what the host's
// editor shows as it joins, follows each switch and replace, and clears when the host clears; a
// guest with work of its own is asked first. Once the pairing ends, the guest keeps nothing that only
// showed the host's. Two isolated contexts, paired by codes.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { centre, pairTabs } from '../../../helpers/pairing/tabs.js';

const blankHost = (page, color) => page.evaluate(async (c) => {
  await window.stencil.blank(c, { size: { width: 400, height: 300 }, confirm: false });
}, color);

test('a guest opens and follows what the host\'s editor shows, and clears with it', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await blankHost(host, '#ff0000');
  await host.evaluate(() => window.stencil.pair.host());
  await pairTabs(host, guest);
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('255,0,0');

  // A replace in place reaches the guest; nothing forks into a local copy.
  await blankHost(host, '#ffffff');
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('255,255,255');

  // A new project of the host's is shared and followed.
  await host.evaluate(() => window.stencil.newEditor());
  await blankHost(host, '#0000ff');
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('0,0,255');
  expect(await host.evaluate(() => window.stencil.pair.shared.length)).toBe(2);

  // The host clears its editor: so does the guest.
  await host.evaluate(() => window.stencil.newEditor());
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBeNull();
});

test('a guest with its own work open is asked before following, and may keep it', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await blankHost(host, '#ff0000');
  await host.evaluate(() => window.stencil.pair.host());
  await blankHost(guest, '#00ff00');
  await pairTabs(host, guest);
  const ask = guest.locator('#confirm-modal-overlay.modal-open');
  await expect(ask).toBeVisible();
  await expect(guest.locator('#confirm-modal-title-text')).toHaveText('Follow the host');
  await guest.locator('#confirm-modal-cancel').click();
  // The no is taken: the question closes, the guest stays joined and lists the host's project, its own still open.
  await expect(ask).toBeHidden();
  await expect.poll(() => guest.evaluate(async () => (await window.stencil.serverProjects()).length)).toBe(1);
  expect(await guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
  await expect.poll(() => centre(guest)).toBe('0,255,0');

  // Declining is for the join only: the host's next project is followed.
  await host.evaluate(() => window.stencil.newEditor());
  await blankHost(host, '#0000ff');
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('0,0,255');
});

test('with following off, the guest keeps its own editor', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(() => { window.stencil.pair.follow = false; });
  await blankHost(host, '#ff0000');
  await host.evaluate(() => window.stencil.pair.host());
  await pairTabs(host, guest);
  // The guest is past its welcome and hears of the host's project, yet opens nothing.
  await expect.poll(() => guest.evaluate(async () => (await window.stencil.serverProjects()).length)).toBe(1);
  await expect.poll(() => centre(guest)).toBeNull();
  // Leading again sends the focus that was held back: only now does the guest open the host's picture.
  await host.evaluate(() => { window.stencil.pair.follow = true; });
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('255,0,0');
});

test('the host leaves: the guest\'s editor and address bar clear, and the host\'s project leaves no copy behind', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await blankHost(host, '#ff0000');
  await host.evaluate(() => window.stencil.pair.host());
  await pairTabs(host, guest);
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('255,0,0');
  expect(await guest.evaluate(() => window.stencil.getProjects().length)).toBe(1);
  await expect.poll(() => new URL(guest.url()).searchParams.has('project')).toBe(true);

  await host.evaluate(() => window.stencil.pair.leave());
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('ended');
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBeNull();
  expect(await guest.evaluate(() => window.stencil.getProjects().length)).toBe(0);
  await expect.poll(() => new URL(guest.url()).search, { message: 'the address bar names no project gone' }).toBe('');
  expect(await host.evaluate(() => window.stencil.getProjects().length)).toBe(1);
});
