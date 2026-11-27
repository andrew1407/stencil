// A guest made a viewer mid-drag in real Chromium (contracts/pair §6b, ui/bindings/pointer/viewerOvertake.js):
// the vertex it holds goes back where it was, the release that follows commits nothing, and the host's line
// never moves.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { pairTabs, pick } from '../../../helpers/pairing/tabs.js';

const LINE = [{ points: [{ x: 100, y: 100 }, { x: 300, y: 100 }], color: '#ff0000', thickness: 4 }];
const first = (page) => page.evaluate(() => {
  const p = window.stencil.lines[0]?.points[0];
  return p ? { x: Math.round(p.x), y: Math.round(p.y) } : null;
});

// Image px → client px through the canvas's live box (core/pointer/canvasCoords.js, inverted).
const onScreen = (page, x, y) => page.evaluate(([ix, iy]) => {
  const c = document.querySelector('canvas#canvas');
  const r = c.getBoundingClientRect();
  return { x: r.left + (ix * r.width) / c.width, y: r.top + (iy * r.height) / c.height };
}, [x, y]);

test('a guest made a viewer mid-drag drops the drag: its vertex returns and the host keeps its line', async ({ browser }) => {
  const host = await gotoApp(await (await browser.newContext()).newPage());
  const guest = await gotoApp(await (await browser.newContext()).newPage());
  await host.evaluate(async (lines) => {
    await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
    window.stencil.setLines(lines);
    await window.stencil.pair.host();
    window.stencil.openWindow('pair');
  }, LINE);
  await pairTabs(host, guest, { access: 'edit' });
  await expect.poll(() => guest.evaluate(() => window.stencil.lines.length), { timeout: 10_000 }).toBe(1);
  await expect(host.locator('#pair-guests .pair-guest-row select[data-access]')).toHaveValue('edit');

  const from = await onScreen(guest, 100, 100);
  const to = await onScreen(guest, 160, 200);
  // Alt+left on a vertex drags it (ui/bindings/pointer/controller.js).
  await guest.mouse.move(from.x, from.y);
  await guest.keyboard.down('Alt');
  await guest.mouse.down();
  await guest.mouse.move((from.x + to.x) / 2, (from.y + to.y) / 2, { steps: 4 });
  await expect.poll(() => first(guest), 'the drag is live before the lock').not.toEqual({ x: 100, y: 100 });

  await pick(host, '#pair-guests select[data-access]', 'view');
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.access)).toBe('view');
  await expect.poll(() => first(guest), 'the vertex goes back').toEqual({ x: 100, y: 100 });

  await guest.mouse.move(to.x, to.y, { steps: 4 });
  await guest.mouse.up();
  await guest.keyboard.up('Alt');
  expect(await first(guest), 'the release commits nothing').toEqual({ x: 100, y: 100 });
  expect(await first(host), 'the host never moved').toEqual({ x: 100, y: 100 });
});
