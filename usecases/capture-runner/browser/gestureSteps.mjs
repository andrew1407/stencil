// The pointer-gesture clips under usecases/docs/browser/img: a toolbar icon, the logo, the theme
// switch and a colour swatch dragged with the real mouse, so the app's own gesture machines run
// (js/ui/drag/), and fullscreen's side edges bringing their panels in. The pointer is drawn over
// each frame (lib/shot/pointer.mjs), a closed hand on the ghost, chip or lens while the app drags it.
import { recordGif } from '../lib/shot/shots.mjs';
import { settle, waitForAnimations } from '../lib/waits.mjs';

const centre = (box) => ({ x: box.x + box.width / 2, y: box.y + box.height / 2 });

export function makeGestureSteps({ config, runner, browser, pages }) {
  const clips = config.get('clips');

  // A press on `from`, a glide through each point of `path`, a release; `look.stepMs` paces it.
  const drag = async (page, from, path, look) => {
    await page.mouse.move(from.x, from.y);
    await page.mouse.down();
    let at = from;
    for (const to of path) {
      for (let i = 1; i <= look.steps; i += 1) {
        await page.mouse.move(at.x + ((to.x - at.x) * i) / look.steps, at.y + ((to.y - at.y) * i) / look.steps);
        await settle(look.stepMs);
      }
      at = to;
      await settle(look.pauseMs ?? 0);
    }
    await page.mouse.up();
  };
  // Off the controls, so no tooltip is up before a press or after a drop.
  const rest = async (page) => page.mouse.move(...Object.values(inView(page, [0.5, 0.97])));
  const at = async (page, selector) => centre(await page.locator(selector).first().boundingBox());
  const inView = (page, [fx, fy]) => {
    const v = page.viewportSize();
    return { x: Math.round(v.width * fx), y: Math.round(v.height * fy) };
  };
  // The cat at its full frame with the shots' ear and jaw lines on it.
  const setup = async (page, look) => {
    await page.emulateMedia({ colorScheme: look.theme });
    await pages.gotoApp(page);
    await pages.loadPicture(page);
    await page.evaluate((lines) => window.stencil.setLines(lines, { history: false }), config.get('canvas.lines'));
    if (look.filter) await page.evaluate((f) => { window.stencil.filter = f; }, look.filter);
    await page.evaluate(() => window.stencil.zoomFit());
    await rest(page);
    await waitForAnimations(page);
    await settle(look.leadMs);
  };
  // `prep` readies the page off camera, after the setup.
  const clip = (name, drive, prep) => ({
    name,
    run: () => recordGif(browser, runner.out, name, async (page, mark) => {
      const look = { ...clips[name], theme: runner.themeOf(name) };
      await setup(page, look);
      await prep?.(page, look);
      await mark();
      await drive(page, look);
      await rest(page);
      await settle(look.holdMs);
    }, { ...config.gifLook, ...clips[name] }),
  });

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
    clip('drag-color', async (page, look) => {
      await page.locator('#coord-tab-lines').click();
      const row = page.locator('#lines-list .lines-row .lines-swatch').first();
      await row.waitFor();
      await drag(page, await at(page, '#line-color'), [centre(await row.boundingBox())], look);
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
