// What the pointer-gesture clips share (steps.mjs, valueDrags.mjs): a real-mouse drag through a
// path, the points it aims at, and a clip of the cat with the shots' lines filmed from its first press.
import { recordGif } from '../../lib/shot/shots.mjs';
import { settle, waitForAnimations } from '../../lib/waits.mjs';

export const centre = (box) => ({ x: box.x + box.width / 2, y: box.y + box.height / 2 });

export function makeGestureKit({ config, runner, browser, pages }) {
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
  const inView = (page, [fx, fy]) => {
    const v = page.viewportSize();
    return { x: Math.round(v.width * fx), y: Math.round(v.height * fy) };
  };
  // Off the controls, so no tooltip is up before a press or after a drop.
  const rest = async (page) => page.mouse.move(...Object.values(inView(page, [0.5, 0.97])));
  const at = async (page, selector) => centre(await page.locator(selector).first().boundingBox());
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
  return { drag, inView, rest, at, clip };
}
