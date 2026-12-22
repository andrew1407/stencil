// Direct pairing in real Chromium (contracts/pair): two pages pair over a real WebRTC data channel,
// once through the tab relay (one browser) and once through pasted codes (two isolated contexts),
// and a line drawn on either side lands on the other. No collaboration server anywhere.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { expectSeen, gotoApp, watchSeen } from '../../../helpers/boot.js';
import { pairTabs, storedPairAddresses, twoTabs } from '../../../helpers/pairing/tabs.js';

const hostBlank = (page) => page.evaluate(async () => {
  await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
  await window.stencil.pair.host();
  return window.stencil.pair.status;
});

// The guest opens the host's project from its Projects window, as a user would.
const openShared = async (page) => {
  const [shared] = await page.evaluate(() => window.stencil.serverProjects());
  await page.evaluate(() => window.stencil.openProjectsWindow());
  const row = page.locator('#projects-modal-overlay .project-row', { hasText: shared.name }).first();
  await row.dblclick();
  await expect.poll(() => page.evaluate(() => window.stencil.imageSize?.width ?? 0)).toBe(400);
  await page.evaluate(() => window.stencil.closeWindow());
};

const drawLine = (page, x) => page.evaluate((px) => window.stencil.applyLayout(
  { lines: [{ points: [{ x: px, y: 20 }, { x: px + 50, y: 120 }], color: '#ff0000' }] }, { mode: 'combine' }), x);
const lineCount = (page) => page.evaluate(() => window.stencil.lines.length);

const coEdit = async (host, guest) => {
  await openShared(guest);
  await drawLine(guest, 20);
  await expect.poll(() => lineCount(host), { timeout: 10_000 }).toBe(1);
  await drawLine(host, 200);
  await expect.poll(() => lineCount(guest), { timeout: 10_000 }).toBe(2);
};

test('two tabs of one browser pair through the tab relay and co-edit', async ({ context }) => {
  const host = await gotoApp(await context.newPage());
  const guest = await gotoApp(await context.newPage());
  guest.on('dialog', (d) => d.accept());
  expect(await hostBlank(host)).toBe('hosting');
  const tabs = await host.evaluate(() => window.stencil.pair.tabs());
  expect(tabs.length).toBe(1);
  const invited = host.evaluate((id) => window.stencil.pair.inviteTab(id, 'edit'), tabs[0].id);
  await guest.locator('button', { hasText: /^\s*Join\s*$/ }).filter({ visible: true }).first().click();
  const { verification } = await invited;
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
  expect(await guest.evaluate(() => window.stencil.pair.verification)).toBe(verification);
  await coEdit(host, guest);
  expect(await guest.evaluate(() => localStorage.getItem('drawingApp_servers') || '')).not.toContain('.pair.invalid');
});

test('two isolated browsers pair by invite and answer codes and co-edit', async ({ browser }) => {
  const { host, guest } = await twoTabs(browser);
  await hostBlank(host);
  const { offer, answer, accepted } = await pairTabs(host, guest);
  expect(offer).toMatch(/^STENCIL-OFFER-1:/);
  expect(answer).toMatch(/^STENCIL-ANSWER-1:/);
  expect(await guest.evaluate(() => window.stencil.pair.verification)).toBe(accepted.verification);
  await coEdit(host, guest);
  // The pair address is never saved, on either side: not as a server, not with the project.
  expect(await storedPairAddresses(host)).toEqual([]);
  expect(await storedPairAddresses(guest)).toEqual([]);
  await host.evaluate(() => window.stencil.pair.leave());
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('ended');
  await expect.poll(() => guest.evaluate(() => window.stencil.connections)).toEqual([]);
});

test('the Pairing window: each tab shows its own panel, and the Join tab is not left empty', async ({ page }) => {
  await gotoApp(page);
  await page.evaluate(() => window.stencil.openWindow('pair'));
  const overlay = page.locator('#pair-modal-overlay');
  await expect(overlay.locator('#pair-host-start')).toBeVisible();
  for (const [tab, field] of [['join', '#pair-offer-in'], ['advanced', '#pair-stun'], ['host', '#pair-invite-new']]) {
    await overlay.locator(`[role="tab"][data-tab="${tab}"]`).click();
    await expect(overlay.locator(field)).toBeVisible();
  }
  await expect(overlay.locator('#pair-offer-in')).toBeHidden();
  // Each tab settles at its own height, the same each time: Join no longer stands as tall as the
  // Advanced tab's relay fields, so it leaves no empty band.
  const box = overlay.locator('.app-modal');
  // A switch holds the window at an inline height while it slides, and drops it as it lands.
  const settled = async (tab) => {
    await overlay.locator(`[role="tab"][data-tab="${tab}"]`).click();
    await expect(overlay.locator(`[role="tab"][data-tab="${tab}"]`)).toHaveAttribute('aria-selected', 'true');
    await expect.poll(() => box.evaluate((b) => b.style.height)).toBe('');
    return (await box.boundingBox()).height;
  };
  const join = await settled('join');
  expect(join).toBeLessThan(await settled('advanced'));
  expect(await settled('join')).toBe(join);
});

test('an invite card that expires, or whose guest never connects, offers a new invite for that guest', async ({ browser }) => {
  const ctx = await browser.newContext({ permissions: ['clipboard-read', 'clipboard-write'] });
  const page = await ctx.newPage();
  await page.clock.install();
  const host = await gotoApp(page);
  // In 5 s steps, so the session's pings and their answers run between them as they would in real time.
  const advance = async (ms) => { for (let t = 0; t < ms; t += 5000) await host.clock.runFor(5000); };
  await host.evaluate(() => window.stencil.openWindow('pair'));
  const card = host.locator('#pair-invites .pair-invite').first();
  await host.locator('#pair-invite-new').click();
  await expect(card).toHaveAttribute('data-state', 'waiting');
  const ttl = await host.evaluate(() => fetch('/common/config/pair.json').then((r) => r.json()).then((p) => p.timing));
  await advance(ttl.inviteTtlMs + 1000);
  await expect(card).toHaveAttribute('data-state', 'expired');
  await expect(card.locator('[data-act="accept"]')).toBeHidden();
  const before = await card.locator('.pair-code-out').inputValue();
  await card.locator('[data-act="renew"]').click();
  await expect(card).toHaveAttribute('data-state', 'waiting');
  await expect(card.locator('.pair-code-out')).not.toHaveValue(before);
  // The guest answers, then goes away before the host lets it in: the decoded answer spent the invite.
  const guestCtx = await browser.newContext();
  const guest = await gotoApp(await guestCtx.newPage());
  const answer = await guest.evaluate((c) => window.stencil.pair.join(c), await card.locator('.pair-code-out').inputValue());
  await guestCtx.close();
  await card.locator('.pair-answer').fill(answer);
  await card.locator('[data-act="accept"]').click();
  await advance(ttl.helloTimeoutMs + 1000);
  await expect(card).toHaveAttribute('data-state', 'failed');
  await expect(card.locator('.pair-invite-note')).toContainText("couldn't connect");
  await card.locator('[data-act="renew"]').click();
  await expect(card).toHaveAttribute('data-state', 'waiting');
});

test('a host lists each guest with that guest\'s own verification code', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  await hostBlank(host);
  const codes = [];
  for (const name of ['Ann', 'Bob']) {
    const guest = await gotoApp(await (await browser.newContext()).newPage());
    const { accepted: { verification } } = await pairTabs(host, guest);
    expect(await guest.evaluate(() => window.stencil.pair.verification)).toBe(verification);
    codes.push(verification);
  }
  await expect.poll(() => host.evaluate(() => window.stencil.pair.peers.map((p) => p.verification))).toEqual(codes);
  await host.evaluate(() => window.stencil.openWindow('pair'));
  for (const code of codes) await expect(host.locator('#pair-guests')).toContainText(code);
  await expect(host.locator('#pair-verify-wrap')).toBeHidden();   // a host has no one code of its own
  // A pairing has its own window: the Servers list never shows its pair address, host or guest.
  await host.evaluate(() => window.stencil.openWindow('Servers'));
  await expect(host.locator('#connect-list')).toContainText('No servers connected.');
  await expect(host.locator('#connect-list')).not.toContainText('pair.invalid');
});

test('the Pairing buttons take the app\'s motion: Refresh turns its icon, a slow action shows the busy spin', async ({ browser }) => {
  const ctx = await browser.newContext({ permissions: ['clipboard-read', 'clipboard-write'] });
  const page = await gotoApp(await ctx.newPage());
  await page.evaluate(() => window.stencil.openWindow('pair'));
  const refresh = page.locator('#pair-tabs-refresh');
  await watchSeen(page, { classes: [['#pair-tabs-refresh', 'icm-spun']] });
  await refresh.click();
  await expectSeen(page, (r) => r.classes['#pair-tabs-refresh|icm-spun'] > 0, 'icons.js spinIconOnce: one clockwise turn');
  const sizes = await page.locator('#pair-modal-overlay [data-panel="host"] button:visible:not(.pair-fold)').evaluateAll((bs) => bs.map((b) => b.offsetHeight));
  expect(new Set(sizes).size, `one button height in the Host tab: ${sizes}`).toBe(1);
  const add = page.locator('#pair-invite-new');
  const busy = add.evaluate((b) => new Promise((resolve) => {
    new MutationObserver(() => { if (b.classList.contains('is-loading')) resolve(b.disabled); }).observe(b, { attributes: true });
  }));
  await add.click();
  expect(await busy, 'busy and unclickable while the invite is made').toBe(true);
  await expect(page.locator('#pair-invites .pair-invite')).toHaveCount(1);
  await expect(add).not.toHaveClass(/is-loading/);
  await expect(add).toBeDisabled();   // one invite at a time: the next waits for this one
});


test('the Pairing icon takes the toolbar gestures: a double-click opens the mini popup and leaves it open', async ({ page }) => {
  await page.clock.install();
  await gotoApp(page);
  const shape = () => page.evaluate(() => {
    const o = document.getElementById('pair-modal-overlay');
    return { open: o.classList.contains('modal-open'), popover: o.classList.contains('modal-popover') };
  });
  await page.dblclick('#pair-rtc-btn');
  await expect.poll(shape).toEqual({ open: true, popover: true });
  await page.clock.runFor(500);   // past the double-click interval a second toggle would have waited for
  await expect.poll(shape).toEqual({ open: true, popover: true });
  await page.keyboard.press('Escape');
  await expect.poll(async () => (await shape()).open).toBe(false);
  await page.click('#pair-rtc-btn');
  await expect.poll(shape).toEqual({ open: true, popover: false });
});

test('an invite card forms and leaves on the motion mode, and the empty line trades places with it', async ({ browser }) => {
  const ctx = await browser.newContext({ permissions: ['clipboard-read', 'clipboard-write'] });
  const page = await gotoApp(await ctx.newPage());
  await page.evaluate(() => window.stencil.openWindow('pair'));
  const CARD = '#pair-invites .pair-invite';
  await watchSeen(page, { added: [CARD], classes: [[CARD, 'leaving']] });
  await page.locator('#pair-invite-new').click();
  await expectSeen(page, (r) => r.animated[CARD] > 0, 'its height slides open under its cloud');
  await expect(page.locator('#pair-invites .pair-empty')).toHaveCount(0);
  const card = page.locator(CARD);
  await card.locator('[data-act="cancel"]').click();
  await expectSeen(page, (r) => r.classes[`${CARD}|leaving`] > 0, 'a Projects row\'s exit, not a snap');
  await expect(card).toHaveCount(0);
  await expect(page.locator('#pair-invites .pair-empty')).toBeVisible();
});

test('under Sliding an invite card pours out of the list\'s left edge and back into it, as a Projects row does', async ({ browser }) => {
  const ctx = await browser.newContext({ permissions: ['clipboard-read', 'clipboard-write'] });
  const page = await gotoApp(await ctx.newPage(), { motion: 'slide' });
  await page.evaluate(() => window.stencil.openWindow('pair'));
  const FLIGHT = 'canvas.genie-flight';
  const pours = () => page.evaluate((sel) => document.querySelectorAll(sel).length, FLIGHT);
  await watchSeen(page, { added: [FLIGHT] });
  await page.locator('#pair-invite-new').click();
  await expectSeen(page, (r) => r.added[FLIGHT] > 0, 'the arrival, once its height has opened');
  await expect.poll(pours).toBe(0);
  await expect(page.locator('#pair-invites .pair-invite')).toBeVisible();
  await watchSeen(page, { added: [FLIGHT] });
  await page.locator('#pair-invites [data-act="cancel"]').click();
  await expectSeen(page, (r) => r.added[FLIGHT] > 0, 'the leave, into the same edge');
  await expect(page.locator('#pair-invites .pair-invite')).toHaveCount(0);
});
