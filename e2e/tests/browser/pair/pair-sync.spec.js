// A paired project's list rows and its edits in real Chromium (contracts/pair §6–§7): the guest
// lists it once, linked to its host row with the paired double outline, the host lists its own
// plainly, and a rename, colour, description or keywords made on either side reach the other.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { pairTabs } from '../../../helpers/pairing/tabs.js';

const active = (page) => page.evaluate(() => {
  const p = window.stencil.current;
  return p ? { name: p.name, color: p.color, description: p.description, keywords: [...(p.keywords || [])] } : null;
});

const edit = (page, fields) => page.evaluate((f) => {
  if (f.name) window.stencil.current.name = f.name;
  if (f.color) window.stencil.projectColor = f.color;
  if (f.description) window.stencil.description = f.description;
  if (f.keywords) window.stencil.keywords = f.keywords;
}, fields);

test('a paired project is one row on each side, and its edits travel both ways', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async () => {
    await window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } });
    await window.stencil.pair.host();
  });
  await pairTabs(host, guest);
  await expect.poll(() => guest.evaluate(() => window.stencil.imageSize?.width ?? 0), { timeout: 10_000 }).toBe(400);

  await guest.evaluate(() => window.stencil.openProjectsWindow());
  const guestRows = guest.locator('#projects-modal-overlay .project-row:not(.project-skeleton)');
  await expect(guestRows).toHaveCount(1);
  await expect(guestRows.first()).toHaveClass(/project-paired/);
  await expect(guestRows.first().locator('.project-remote-badge')).toHaveText(/^Host · /);
  expect(await guestRows.first().evaluate((r) => getComputedStyle(r).outlineStyle)).toBe('solid');
  await guest.evaluate(() => window.stencil.closeWindow());

  await host.evaluate(() => window.stencil.openProjectsWindow());
  const hostRows = host.locator('#projects-modal-overlay .project-row:not(.project-skeleton)');
  await expect(hostRows).toHaveCount(1);
  await expect(hostRows.first()).not.toHaveClass(/project-remote|project-paired/);
  await host.evaluate(() => window.stencil.closeWindow());

  await edit(guest, { name: 'From guest', color: '#ff8800', description: 'guest words', keywords: ['alpha', 'beta'] });
  await expect.poll(() => active(host), { timeout: 10_000 }).toEqual({ name: 'From guest', color: '#ff8800', description: 'guest words', keywords: ['alpha', 'beta'] });

  await edit(host, { name: 'From host', color: '#0088ff', description: 'host words', keywords: ['gamma'] });
  await expect.poll(() => active(guest), { timeout: 10_000 }).toEqual({ name: 'From host', color: '#0088ff', description: 'host words', keywords: ['gamma'] });
});
