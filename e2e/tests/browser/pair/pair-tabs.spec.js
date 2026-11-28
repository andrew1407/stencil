// The Pairing window's "Tabs in this browser" list in real Chromium (ui/pair/hostTab.js): a tab
// invited in one click stands aside while it is a guest, and comes back once it leaves; the guest's
// "Join?" prompt is raised by no gesture of its own page, so it falls in from above, and closes when
// the host withdraws the invite, or ends as "the host removed you" when the host removes it. Every
// opening starts with its folds shut (user report); the projects to share tick or untick together.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../../helpers/boot.js';

test('a tab that joined stands aside in the host\'s tab list until it leaves', async ({ context }) => {
  const host = await gotoApp(await context.newPage());
  const guest = await gotoApp(await context.newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
    window.stencil.openWindow('pair');
  });
  await host.locator('#pair-tabs-fold').click();   // every opening starts with its folds shut
  const list = host.locator('#pair-tabs');
  const row = list.locator('li[data-tab-row]');
  const empty = list.locator('.pair-empty');
  await expect(row).toHaveCount(1);
  await expect(row).toBeVisible();
  await expect(empty).toBeHidden();

  await expect(row.locator('select[data-tab-access]'), 'a new guest is a viewer unless chosen').toHaveValue('view');
  await row.locator('button[data-tab-id]').click();
  const prompt = guest.locator('#confirm-modal-overlay.modal-open');
  await expect(prompt).toBeVisible();
  await expect(guest.locator('#confirm-modal-cancel-text'), 'the invited tab joins or declines').toHaveText('Decline');
  await guest.locator('#confirm-modal-confirm').click();
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
  expect(await guest.evaluate(() => window.stencil.pair.access)).toBe('view');

  await expect(row).toBeHidden();
  await expect(empty).toHaveText('Every other tab has joined');
  await expect(empty).toBeVisible();

  await guest.evaluate(() => window.stencil.pair.leave());
  await expect(row).toBeVisible({ timeout: 10_000 });
  await expect(empty).toBeHidden();
});

// Each tab has the invite card's Viewer / Editor before its Invite, as tall as the button (user report).
test('a tab invited as an editor joins as one', async ({ context }) => {
  const host = await gotoApp(await context.newPage());
  const guest = await gotoApp(await context.newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
    window.stencil.openWindow('pair');
  });
  await host.locator('#pair-tabs-fold').click();   // every opening starts with its folds shut
  const row = host.locator('#pair-tabs li[data-tab-row]');
  const select = row.locator('select[data-tab-access]');
  await expect(row).toBeVisible();
  const box = (sel) => host.evaluate((s) => document.querySelector(s).closest('.custom-select, .cs-dd, select')?.getBoundingClientRect().height ?? 0, sel);
  expect(Math.abs(await box('#pair-tabs select[data-tab-access]') - await box('#pair-tabs button[data-tab-id]'))).toBeLessThan(2);
  await select.evaluate((el) => { el.value = 'edit'; el.dispatchEvent(new Event('change', { bubbles: true })); });
  await row.locator('button[data-tab-id]').click();
  await guest.locator('#confirm-modal-confirm').click();
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
  expect(await guest.evaluate(() => window.stencil.pair.access)).toBe('edit');
});

test('a tab invite still waiting can be withdrawn: the other tab\'s prompt closes', async ({ context }) => {
  const host = await gotoApp(await context.newPage());
  const guest = await gotoApp(await context.newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
    window.stencil.openWindow('pair');
  });
  await host.locator('#pair-tabs-fold').click();   // every opening starts with its folds shut
  const row = host.locator('#pair-tabs li[data-tab-row]');
  const invite = row.locator('button[data-tab-id]');
  const cancel = row.locator('button[data-tab-cancel]');
  await expect(cancel).toBeHidden();
  await invite.click();
  const prompt = guest.locator('#confirm-modal-overlay.modal-open');
  await expect(prompt).toBeVisible();
  await expect(cancel).toBeVisible();

  await cancel.click();
  await expect(prompt).toBeHidden();
  await expect(cancel).toBeHidden();
  await expect(invite).toBeEnabled();
  expect(await guest.evaluate(() => window.stencil.pair.status)).toBe('idle');
});

test('more than five projects to share start folded under a header that counts them', async ({ page }) => {
  await gotoApp(page);
  await page.evaluate(async () => {
    for (let i = 0; i < 6; i += 1) { await window.stencil.newEditor(); await window.stencil.blank('#ffffff', { size: { width: 100, height: 80 } }); }
    window.stencil.openWindow('pair');
  });
  const fold = page.locator('#pair-share-fold');
  await expect(fold).toHaveAttribute('aria-expanded', 'false');
  await expect(page.locator('#pair-share-count')).toHaveText(/^1 of \d+$/);
  await expect(page.locator('#pair-share-list')).toBeHidden();
  await fold.click();
  await expect(fold).toHaveAttribute('aria-expanded', 'true');
  await expect(page.locator('#pair-share-list')).toBeVisible();
  const first = await page.locator('#pair-follow').evaluate((el) => el.closest('.pair-panel').firstElementChild.contains(el));
  expect(first).toBe(true);
  const all = page.locator('#pair-share-all');
  await expect(all).toHaveText('Select all');
  await all.click();
  await expect(page.locator('#pair-share-count')).toHaveText(/^(\d+) of \1$/);
  await expect(all).toHaveText('Clear all');
  await all.click();
  await expect(page.locator('#pair-share-count')).toHaveText(/^0 of \d+$/);
  await expect(all).toHaveText('Select all');
});

test('the host removes a joined tab: that tab\'s pairing ends, its double gold frame goes, the host hosts on', async ({ context }) => {
  const host = await gotoApp(await context.newPage());
  const guest = await gotoApp(await context.newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
    window.stencil.openWindow('pair');
  });
  await host.locator('#pair-tabs-fold').click();   // every opening starts with its folds shut
  await host.locator('#pair-tabs button[data-tab-id]').click();
  await guest.locator('#confirm-modal-overlay.modal-open #confirm-modal-confirm').click();
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('joined');
  const peer = host.locator('#pair-guests li');
  await expect(peer).toHaveCount(1);
  await host.locator('#pair-guests-fold').click();
  await expect(peer.locator('.pair-peer-code')).toHaveAttribute('data-title', /Verification code/);
  const frame = guest.locator('#canvas-viewport');
  await expect(frame).toHaveClass(/\bpair-editing\b/);
  await peer.locator('.pair-peer-remove').click();
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status)).toBe('ended');
  await expect(frame).not.toHaveClass(/\bremote-editing\b/);
  await expect(peer).toHaveCount(0);
  expect(await host.evaluate(() => window.stencil.pair.status)).toBe('hosting');
  await guest.evaluate(() => window.stencil.openWindow('pair'));
  await expect(guest.locator('#pair-status')).toHaveText('Pairing ended — the host removed you');
});

test('more than three other tabs start folded under a header that counts them', async ({ context }) => {
  const host = await gotoApp(await context.newPage());
  for (let i = 0; i < 4; i++) await gotoApp(await context.newPage());
  await host.evaluate(() => window.stencil.openWindow('pair'));
  await host.locator('#pair-tabs-refresh').click();
  const fold = host.locator('#pair-tabs-fold');
  await expect(host.locator('#pair-tabs-count')).toHaveText('4');
  await expect(fold).toHaveAttribute('aria-expanded', 'false');
  await expect(host.locator('#pair-tabs')).toBeHidden();
  await fold.click();
  await expect(fold).toHaveAttribute('aria-expanded', 'true');
  await expect(host.locator('#pair-tabs li[data-tab-row]')).toHaveCount(4);
  const list = await host.locator('#pair-tabs').evaluate((l) => ({ h: l.clientHeight, sh: l.scrollHeight }));
  expect(list.sh, 'past three rows the open list scrolls').toBeGreaterThan(list.h);
});

// A closed Pairing window keeps nothing (user report): its waiting invite is withdrawn, its folds shut again, and
// the next opening offers New invite as a fresh window would.
test('a closed Pairing window keeps nothing: the open invite goes and every fold is shut again', async ({ page }) => {
  await gotoApp(page);
  await page.evaluate(async () => { await window.stencil.pair.host(); window.stencil.openWindow('pair'); });
  const fold = page.locator('#pair-tabs-fold');
  await fold.click();
  await expect(fold).toHaveAttribute('aria-expanded', 'true');
  await page.locator('#pair-invite-new').click();
  await expect(page.locator('.pair-invite[data-state="waiting"]')).toHaveCount(1);
  await page.locator('#pair-close').click();
  await expect(page.locator('#pair-modal-overlay.modal-open')).toHaveCount(0);
  await page.evaluate(() => window.stencil.openWindow('pair'));
  await expect(page.locator('.pair-invite')).toHaveCount(0);
  await expect(fold).toHaveAttribute('aria-expanded', 'false');
  await expect(page.locator('#pair-guests-fold')).toHaveAttribute('aria-expanded', 'false');
  await expect(page.locator('#pair-invite-new')).toBeEnabled();
});
