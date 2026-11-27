// A guest's access in real Chromium (contracts/pair §6b): the host picks Viewer on the invite card before
// Cancel, the guest's toolbar tip says it views, its editing controls grey with the reason and its facade
// refuses an edit by name, and the host's guest row (its select before the code) makes it an editor again;
// new work a viewer names for the host is refused in its own tab, before any request, and the host keeps one project.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { pairTabs, pick } from '../../../helpers/pairing/tabs.js';

const toast = (page, text) => page.locator('#notify-balloon .notify-toast', { hasText: text }).first();

test('the host makes a guest a viewer on its invite card, the guest is told and locked, and the guest row frees it', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
    window.stencil.openWindow('pair');
  });
  await host.locator('#pair-invite-new').click();
  const card = host.locator('#pair-invites .pair-invite').first();
  await expect(card).toBeVisible();
  // The access select sits before the card's Cancel.
  expect(await card.evaluate((c) => {
    const kids = [...c.querySelector('.pair-actions').children];
    const sel = kids.findIndex((k) => k.matches('select[data-invite-access]') || k.querySelector?.('select[data-invite-access]'));
    return sel >= 0 && sel < kids.findIndex((k) => k.matches('[data-act="cancel"]'));
  })).toBe(true);
  await pick(host, '#pair-invites select[data-invite-access]', 'view');
  const code = await card.locator('.pair-code-out').inputValue();
  const answer = await guest.evaluate((c) => window.stencil.pair.join(c), code);
  await card.locator('.pair-answer').fill(answer);
  await card.locator('[data-act="accept"]').click();
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout: 15_000 }).toBe('joined');
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.access)).toBe('view');
  await expect.poll(() => guest.evaluate(() => !!window.stencil.imageSize?.width), { timeout: 10_000 }).toBe(true);

  await expect(guest.locator('#pair-rtc-btn')).toHaveAttribute('data-title', /Connected as a client · viewer/);
  for (const id of ['crop-image', 'rotate-left', 'undo']) {
    await expect(guest.locator(`#${id}`)).toBeDisabled();
    await expect(guest.locator(`#${id}`)).toHaveAttribute('data-tip', /View only — the host lets you look, not edit/);
  }
  // A line the viewer draws anyway (its script facade) is refused here, by name, and changes nothing.
  expect(await guest.evaluate(() => {
    try {
      window.stencil.applyLayout({ lines: [{ points: [{ x: 20, y: 20 }, { x: 120, y: 20 }], color: '#ff0000' }] }, { mode: 'combine' });
      return '';
    } catch (e) { return e.message; }
  })).toMatch(/View only — the host lets you look, not edit/);
  expect(await guest.evaluate(() => window.stencil.lines.length)).toBe(0);
  await expect.poll(() => host.evaluate(() => window.stencil.lines.length)).toBe(0);

  // The host's guest row carries the same choice, before its verification code.
  const row = host.locator('#pair-guests .pair-guest-row').first();
  await expect(row.locator('select[data-access]')).toHaveValue('view');
  await pick(host, '#pair-guests select[data-access]', 'edit');
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.access)).toBe('edit');
  await expect(guest.locator('#pair-rtc-btn')).toHaveAttribute('data-title', /Connected as a client · editor/);
  await expect(guest.locator('#crop-image')).toBeEnabled();
});

test('new work a viewer names for the host is refused before it is sent: the host keeps one project', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
  });
  await pairTabs(host, guest, { access: 'view' });
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.access), { timeout: 15_000 }).toBe('view');
  await expect.poll(() => guest.evaluate(() => window.stencil.imageSize?.width ?? 0), { timeout: 10_000 }).toBe(400);
  // New work named for the host (§6a, §6b): the viewer's own facade refuses it by name, sending nothing.
  const said = await guest.evaluate(async () => {
    try { await window.stencil.blank('#00ff00', { size: { width: 200, height: 100 }, address: window.stencil.pair.address }); return ''; }
    catch (e) { return String(e?.message || e); }
  });
  expect(said).toMatch(/View only — the host lets you look, not edit/);
  await expect(toast(guest, /Could not save to server/)).toHaveCount(0);
  expect(await guest.evaluate(() => window.stencil.imageSize?.width ?? 0), 'the editor is untouched').toBe(400);
  await expect.poll(() => guest.evaluate(async () => (await window.stencil.serverProjects()).length)).toBe(1);
  await expect.poll(() => host.evaluate(() => window.stencil.pair.shared.length)).toBe(1);
  expect(await host.evaluate(() => window.stencil.getProjects({ archived: true }).length)).toBe(1);
});
