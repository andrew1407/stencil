// The clip of a selected line turned by the wheel (js/ui/bindings/viewport/smoothZoom.js): Ctrl+Shift about its
// centre, the same about the point picked in the Points tab, then Ctrl+Alt about the cursor. Each turn goes out
// and comes back, so all three start from the same line; the desktop's twin is desktop/turn/line.cpp.
import { settle } from '../../lib/waits.mjs';
import { centre, makeGestureKit } from './kit.mjs';

export function makeLineTurnSteps({ config, runner, browser, pages }) {
  const { clip } = makeGestureKit({ config, runner, browser, pages });
  // The bar a selection opens moves the canvas, so a spot on it is found afresh each time.
  const onPicture = async (page, [fx, fy], look) => {
    const b = await page.locator('#canvas').boundingBox();
    await page.mouse.move(b.x + b.width * fx, b.y + b.height * fy, { steps: look.moveSteps });
    await settle(look.stepMs);
  };
  const turn = async (page, keys, look) => {
    for (const key of keys) await page.keyboard.down(key);
    for (const deltaY of [100, -100]) {
      for (let i = 0; i < look.ticks; i += 1) {
        await page.mouse.wheel(0, deltaY);
        await settle(look.tickMs);
      }
      await settle(look.pauseMs);
    }
    for (const key of keys) await page.keyboard.up(key);
  };

  return Object.freeze([
    clip('line-turn', async (page, look) => {
      await onPicture(page, look.selectAt, look);
      await page.mouse.down();
      await page.mouse.up();
      await page.locator('#selection-panel').waitFor();
      await onPicture(page, look.restAt, look);
      await turn(page, ['Control', 'Shift'], look);

      const row = centre(await page.locator(`#coordinates-body tr[data-pt-idx="${look.point}"] td`).first().boundingBox());
      await page.mouse.move(row.x, row.y, { steps: look.moveSteps });
      await page.mouse.down();
      await page.mouse.up();
      await page.locator(`#coordinates-body tr[data-pt-idx="${look.point}"].row-focused`).waitFor();
      await settle(look.stepMs);
      await onPicture(page, look.restAt, look);
      await turn(page, ['Control', 'Shift'], look);

      await onPicture(page, look.cursorAt, look);
      await turn(page, ['Control', 'Alt'], look);
    }, async (page) => {
      // The coordinate tip would cover the line it turns, and a "Saved" notice the picture.
      await page.evaluate(() => window.stencil.apply({ showTooltip: false }));
      await page.addStyleTag({ content: '.notify-toast { display: none !important; }' });
      await page.locator('#coord-tab-points').click();
    }),
  ]);
}
