// A guest's place in a pairing (contracts/pair §6a) in real Chromium: the Open Image window names
// the host and starts on it, the host's image is never the guest's to replace or remove, a blank the guest
// makes lands on the host as a project of its own, and the project menus offer the host but never its removal.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { pairTabs } from '../../../helpers/pairing/tabs.js';

const menuOf = async (page, row) => {
  await row.locator('.project-more').click();
  const labels = await page.locator('.project-menu-item').allTextContents();
  await page.keyboard.press('Escape');
  return labels.map((t) => t.trim());
};

test('a guest keeps the host\'s image the host\'s, and a new blank goes to the host', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
  });
  await pairTabs(host, guest);
  await expect.poll(() => guest.evaluate(() => window.stencil.imageSize?.width ?? 0), { timeout: 10_000 }).toBe(400);

  // The bin stays in sight for the guest, greyed with its reason; the host's is live.
  const bin = (page) => page.locator('#clear-storage');
  await expect(bin(guest)).toBeVisible();
  await expect(bin(guest)).toBeDisabled();
  await expect(bin(guest)).toHaveAttribute('data-tip', /Only the host can replace or remove the host's image/);
  await expect(bin(host)).toBeEnabled();
  // …and the scripting call says the same instead of removing it.
  expect(await guest.evaluate(() => { try { window.stencil.current.remove(); return 'removed'; } catch (e) { return e.message; } }))
    .toBe('Only the host can replace or remove the host\'s image');
  expect(await host.evaluate(() => window.stencil.pair.shared.length)).toBe(1);

  await guest.evaluate(() => window.stencil.openWindow('open-image'));
  const target = guest.locator('#open-image-target');
  await expect(guest.locator('#open-image-target-row')).toBeVisible();
  const address = await guest.evaluate(() => window.stencil.pair.address);
  await expect(target).toHaveValue(address);
  await expect(target.locator('option:checked')).toHaveText(/^Host · /);
  expect(await target.locator('option').allTextContents()).not.toContain(address);
  await expect(guest.locator('#open-image-replace')).toBeDisabled();

  await guest.locator('#oi-tab-blank').click();
  await guest.locator('#blank-image-create').click();
  await expect.poll(() => host.evaluate(() => window.stencil.pair.shared.length), { timeout: 10_000 }).toBe(2);
  expect(await guest.evaluate(() => window.stencil.pair.address)).toBe(address);
});

test('a guest recolours the host\'s blank: the colour goes, and the host redraws its picture', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
  });
  await pairTabs(host, guest);
  await expect.poll(() => guest.evaluate(() => window.stencil.imageSize?.width ?? 0), { timeout: 10_000 }).toBe(400);
  await guest.evaluate(() => {
    const input = document.getElementById('blank-color-input');
    input.value = '#00ff00';
    input.dispatchEvent(new Event('change'));
  });
  await expect.poll(() => host.evaluate(() => window.stencil.getProjects()[0]?.blankColor), { timeout: 10_000 }).toBe('#00ff00');
  const centre = (page) => page.evaluate(() => {
    const c = document.querySelector('#canvas-viewport canvas');
    const d = c.getContext('2d').getImageData(Math.floor(c.width / 2), Math.floor(c.height / 2), 1, 1).data;
    return [d[0], d[1], d[2]];
  });
  await expect.poll(() => centre(host), { timeout: 10_000 }).toEqual([0, 255, 0]);
  await expect.poll(() => centre(guest), { timeout: 10_000 }).toEqual([0, 255, 0]);
});

test('the Projects menus offer the host: save, move or copy a local project; a local copy of the host\'s', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(() => { window.stencil.pair.follow = false; });
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
  });
  await guest.evaluate(() => window.stencil.blank('#00ff00', { size: { width: 400, height: 300 } }));
  await pairTabs(host, guest);
  await guest.evaluate(() => window.stencil.openProjectsWindow());
  const rows = guest.locator('#projects-modal-overlay .project-row');
  await expect(rows).toHaveCount(2);

  const local = rows.filter({ hasNot: guest.locator('.project-remote') }).first();
  const localMenu = await menuOf(guest, local);
  for (const want of ['Save to host', 'Move to host', 'Copy to host']) expect(localMenu).toContain(want);
  expect(localMenu).not.toContain('Move to server');

  const hosted = rows.nth(1);
  // Ticked, the host's project greys Remove selected with the reason; the guest's own leaves it live.
  await hosted.locator('input[type="checkbox"]').check();
  const removeSel = guest.locator('#projects-batch-remove');
  await expect(removeSel).toBeDisabled();
  await expect(removeSel).toHaveAttribute('data-tip', /Only the host can replace or remove the host's image/);
  await hosted.locator('input[type="checkbox"]').uncheck();
  await local.locator('input[type="checkbox"]').check();
  await expect(removeSel).toBeEnabled();
  await local.locator('input[type="checkbox"]').uncheck();
  const hostMenu = await menuOf(guest, hosted);
  expect(hostMenu).toContain('Make a local copy');
  expect(hostMenu).not.toContain('Delete from server');
  expect(hostMenu).not.toContain('Move to local');
  await host.evaluate(() => { window.stencil.pair.follow = true; });
});
