// The pointer-gesture clips under usecases/docs/browser/img: a toolbar icon, the logo and the theme
// switch dragged with the real mouse, so the app's own gesture machines run
// (js/ui/drag/), and fullscreen's side edges bringing their panels in. The pointer is drawn over
// each frame (lib/shot/pointer.mjs), a closed hand on the ghost, chip or lens while the app drags it.
import { settle, waitForAnimations } from '../../lib/waits.mjs';
import { makeGestureKit } from './kit.mjs';

export function makeGestureSteps({ config, runner, browser, pages }) {
  const { drag, inView, at, clip } = makeGestureKit({ config, runner, browser, pages });

  return Object.freeze([
    clip('drag-icon-window', async (page, look) => {
      await drag(page, await at(page, '#projects-btn'), [inView(page, look.dropAt)], look);
      await page.locator('#projects-modal-overlay.modal-open').waitFor();
    }),
    clip('drag-icon-zoom', async (page, look) => {
      const from = await at(page, '#zoom-in');
      await drag(page, from, look.glide.map(([dx, dy]) => ({ x: from.x + dx, y: from.y + dy })), look);
    }),
    clip('drag-icon-canvas', async (page, look) => {
      await drag(page, await at(page, '#rotate-right'), [inView(page, look.dropAt)], look);
    }),
    clip('drag-logo-clean', async (page, look) => {
      await drag(page, await at(page, '.app-logo'), look.path.map((p) => inView(page, p)), look);
    }),
    clip('theme-lens', async (page, look) => {
      await drag(page, await at(page, '#theme-toggle'), look.path.map((p) => inView(page, p)), look);
    }),
    // Fullscreen with the chat docked left and unpinned: the left edge brings the chat in, the right edge
    // the points list, each leaving once the pointer is back on the canvas.
    clip('fullscreen-edges', async (page, look) => {
      const v = page.viewportSize(), away = inView(page, look.parkAt);
      for (const [x, panel] of [[look.edgeInset, '#chat-panel'], [v.width - look.edgeInset, '#fs-points-panel']]) {
        await page.mouse.move(x, v.height / 2, { steps: look.moveSteps });
        await page.locator(`${panel}.fs-panel-visible`).waitFor();
        await settle(look.holdMs);
        await page.mouse.move(away.x, away.y, { steps: look.moveSteps });
        await page.waitForFunction((sel) => !document.querySelector(sel)?.classList.contains('fs-panel-visible'), panel);
        await settle(look.pauseMs ?? look.leadMs);
      }
    }, async (page, look) => {
      await page.evaluate((side) => { window.stencil.chat.open(); window.stencil.chat.dock(side); }, look.chatDock);
      // The lock shows in fullscreen only; unpinned, the chat leaves for its edge at once.
      await page.evaluate(() => { window.stencil.fullscreen = 'windowed'; });
      await waitForAnimations(page);
      await page.locator('#chat-fs-lock-btn[aria-pressed="true"]').click();
      await page.locator('#chat-panel.chat-fs-autohide').waitFor();
      // No line tip under the pointer on its way, and no "Saved" notice over the chat each time it comes in.
      await page.evaluate(() => window.stencil.apply({ showTooltip: false }));
      await page.addStyleTag({ content: '.notify-toast { display: none !important; }' });
      const away = inView(page, look.parkAt);
      await page.mouse.move(away.x, away.y);
      await waitForAnimations(page);
      await settle(look.leadMs);
    }),
  ]);
}
