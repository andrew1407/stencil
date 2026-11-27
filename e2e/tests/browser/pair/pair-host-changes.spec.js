// What a host changes reaches its guests in real Chromium (contracts/pair §6a, §7): a recoloured blank, and a
// shared project the host deletes or stops sharing, which leaves the guest's editor and address bar too. One
// pairing at a time: the window greys out the other role's tab, and a pairing tab declines another invite;
// and one invite at a time, its fields answering Enter as their buttons do.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { centre, pairTabs } from '../../../helpers/pairing/tabs.js';

const paired = async (browser) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
  });
  await pairTabs(host, guest);
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('255,0,0');
  return { host, guest };
};

test('a blank the host recolours reaches the guest', async ({ browser }) => {
  const { host, guest } = await paired(browser);
  await host.evaluate(() => { window.stencil.current.blankColor = '#00ff00'; });
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toBe('0,255,0');
});

// The guest's address bar names the host's project while it shows, and nothing once the host takes it away.
const named = (guest) => new URL(guest.url()).searchParams.get('project');
// Through its bin the host clears its own project (its pairing is no server to keep it) and stops sharing it,
// so no guest lists it after (user report: a desktop guest's Projects kept the row).
const binRemove = async (host) => {
  await host.locator('#clear-storage').click();
  await expect(host.locator('.app-modal-overlay.modal-open')).toContainText('Clear project');
  await host.locator('.app-modal-overlay.modal-open button.danger').first().click();
};
for (const [how, take] of [['deletes', (p) => p.evaluate(() => window.stencil.current.remove())],
  ['removes with its bin', binRemove],
  ['stops sharing', (p) => p.evaluate(() => window.stencil.pair.unshare(window.stencil.current.id))]]) {
  test(`a shared project the host ${how} clears the guest's editor and address bar, and leaves it no copy`, async ({ browser }) => {
    const { host, guest } = await paired(browser);
    expect(await guest.evaluate(() => window.stencil.getProjects().length)).toBe(1);
    await expect.poll(() => named(guest)).toBeTruthy();
    await take(host);
    await expect.poll(() => host.evaluate(() => window.stencil.pair.shared.length), { message: 'no longer shared' }).toBe(0);
    await expect.poll(() => centre(guest), { timeout: 10_000 }).toBeNull();
    await expect.poll(() => guest.evaluate(() => window.stencil.getProjects().length)).toBe(0);
    await expect.poll(() => new URL(guest.url()).search).toBe('');
    expect(await guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
    });
}

test('the window greys out the other role\'s tab: a host cannot join, a guest cannot host', async ({ browser }) => {
  const { host, guest } = await paired(browser);
  await host.evaluate(() => window.stencil.openWindow('pair'));
  await expect(host.locator('.oi-tab[data-tab="join"]')).toBeDisabled();
  await expect(host.locator('.oi-tab[data-tab="host"]')).toBeEnabled();
  await expect(host.locator('#pair-guests li')).toHaveCount(1);
  await guest.evaluate(() => window.stencil.openWindow('pair'));
  await expect(guest.locator('.oi-tab[data-tab="host"]')).toBeDisabled();
  await expect(guest.locator('.oi-tab[data-tab="advanced"]')).toBeDisabled();
  await expect(guest.locator('[data-panel="join"]')).toBeVisible();
});

test('a tab that is already pairing declines another tab\'s invite without asking', async ({ context }) => {
  const busy = await gotoApp(await context.newPage());
  await busy.evaluate(() => window.stencil.pair.host());
  const host = await gotoApp(await context.newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 200, height: 100 } });
    await window.stencil.pair.host();
  });
  const tabs = await host.evaluate(() => window.stencil.pair.tabs());
  const err = await host.evaluate((id) => window.stencil.pair.inviteTab(id).then(() => '', (e) => e.message), tabs[0].id);
  expect(err).toMatch(/already pairing/);
  await expect(busy.locator('#confirm-modal-overlay.modal-open')).toHaveCount(0);
});

test('the Host tab offers one invite at a time: its card lets the guest in, then New invite returns', async ({ browser }) => {
  const ctx = await browser.newContext({ permissions: ['clipboard-read', 'clipboard-write'] });
  const host = await gotoApp(await ctx.newPage());
  await host.evaluate(() => window.stencil.openWindow('pair'));
  const newInvite = host.locator('#pair-invite-new');
  const cards = host.locator('#pair-invites .pair-invite');
  await newInvite.click();
  await expect(cards).toHaveCount(1);
  await expect(newInvite).toBeDisabled();
  expect(await newInvite.getAttribute('data-tip')).toContain('Finish the open invite first');
  const code = await host.evaluate(() => document.querySelector('#pair-invites .pair-invite .pair-code-out').value);
  // Enter does what the button beside the field does: Join on the guest, Let in on the host's card.
  const guest = await gotoApp(await (await browser.newContext({ permissions: ['clipboard-read', 'clipboard-write'] })).newPage());
  await guest.evaluate(() => window.stencil.openWindow('pair'));
  await guest.locator('.pair-modal [data-tab="join"]').click();
  await guest.locator('#pair-offer-in').fill(code);
  await guest.locator('#pair-offer-in').press('Enter');
  await expect(guest.locator('#pair-answer-out')).not.toHaveValue('');
  const answer = await guest.locator('#pair-answer-out').inputValue();
  await cards.first().locator('.pair-answer').fill(answer);
  await cards.first().locator('.pair-answer').press('Enter');
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
  await expect(cards).toHaveCount(0);
  await expect(newInvite).toBeEnabled();
  await newInvite.click();
  await expect(cards).toHaveCount(1);
  await cards.first().locator('[data-act="cancel"]').click();
  await expect(newInvite).toBeEnabled();   // a cancelled invite frees the next one
});

// A host's drawing reaches its guest as lines on the picture it holds (peerLayout.js): the shared record names
// its original by hash (pair/entries.js), so the guest never re-downloads it and its appear animation never
// replays on an edit (user report: every new line made the guest's picture reappear).
test('the host drawing lines reaches the guest without reloading its picture', async ({ browser }) => {
  const { host, guest } = await paired(browser);
  await guest.evaluate(async () => {
    const { RemotePull } = await import('/js/core/remote/pull.js');
    window.__reloads = 0;
    const orig = RemotePull.prototype.reloadPicture;
    RemotePull.prototype.reloadPicture = function (...a) { window.__reloads += 1; return orig.apply(this, a); };
  });
  for (const y of [60, 140]) {
    await host.evaluate((v) => window.stencil.applyLayout(
      { lines: [{ points: [{ x: 20, y: v }, { x: 220, y: v }], color: '#0000ff' }] }, { mode: 'combine' }), y);
  }
  await expect.poll(() => guest.evaluate(() => window.stencil.lines.length), { timeout: 10_000 }).toBe(2);
  expect(await guest.evaluate(() => window.__reloads)).toBe(0);
});

// A host whose page closes leaves first (ui/shell/unloadFlush.js): its guest hears the session end at once,
// not a dropped link half a minute later, closes the host's project and says so (user report).
test('a host closing its page ends the session for its guest, whose editor lets the host\'s project go', async ({ browser }) => {
  const { host, guest } = await paired(browser);
  await host.close({ runBeforeUnload: true });
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout: 5_000 }).toBe('ended');
  await expect(guest.locator('#notification-stack, .notify-stack, body')).toContainText('ended the pairing session');
  await expect.poll(() => centre(guest), { timeout: 5_000 }).not.toBe('255,0,0');
});
