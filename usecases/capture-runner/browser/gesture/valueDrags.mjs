// The value-drag clips under usecases/docs/browser/img: a colour, a selector's value, a check and a number
// dragged with the real mouse (js/ui/drag/value/), each onto the canvas, the Lines table or another control,
// the target previewing it while the pointer is over and taking it on the release.
import { settle, waitForAnimations } from '../../lib/waits.mjs';
import { centre, makeGestureKit } from './kit.mjs';

const ROW = (i) => `#lines-list .lines-row[data-idx="${i}"]`;

export function makeValueDragSteps({ config, runner, browser, pages }) {
  const { drag, at, clip } = makeGestureKit({ config, runner, browser, pages });
  // A spot of clear picture: the bar a selection opens moves the canvas, so it is found afresh each drag.
  const canvas = async (page, look) => {
    const b = await page.locator('#canvas').boundingBox();
    return { x: b.x + b.width * look.canvasAt[0], y: b.y + b.height * look.canvasAt[1] };
  };
  // The face a custom select draws over its hidden <select>.
  const face = async (page, id) => {
    const own = page.locator(`#${id}`).locator('xpath=..').locator('.accent-dd-trigger');
    return centre(await ((await own.count()) ? own.first() : page.locator(`#${id}`)).boundingBox());
  };
  const linesTab = async (page) => {
    await page.locator('#coord-tab-lines').click();
    await page.locator(ROW(1)).waitFor();
    await waitForAnimations(page);
  };
  const breathe = (look) => settle(look.betweenMs);

  return Object.freeze([
    // One line's colour onto another's swatch, then the toolbar's colour onto the canvas: every line takes it.
    clip('drag-color', async (page, look) => {
      await drag(page, await at(page, `${ROW(0)} .lines-swatch`), [await at(page, `${ROW(1)} .lines-swatch`)], look);
      await breathe(look);
      await drag(page, await at(page, '#line-color'), [await canvas(page, look)], look);
    }, async (page, look) => {
      await page.evaluate((c) => window.stencil.apply({ lineColor: c, showTooltip: false }), look.lineColor);
      await linesTab(page);
    }),
    // The closed Line style lifts its value onto the selected line's Style; a row of its open list lands on the canvas.
    clip('drag-select', async (page, look) => {
      await page.locator(`${ROW(0)} td`).first().click();
      await page.locator('#sel-style').locator('xpath=..').waitFor({ state: 'visible' });
      await waitForAnimations(page);
      await breathe(look);
      await drag(page, await face(page, 'line-style'), [await face(page, 'sel-style')], look);
      await breathe(look);
      await page.locator('#sel-deselect').click().catch(() => {});
      await waitForAnimations(page);
      await page.mouse.click(...Object.values(await face(page, 'line-style')));
      const row = page.locator('.accent-dd-opt', { hasText: look.rowText }).last();
      await row.waitFor();
      await waitForAnimations(page);
      await drag(page, centre(await row.boundingBox()), [await canvas(page, look)], look);
    }, async (page, look) => {
      await page.evaluate((s) => window.stencil.apply({ lineStyle: s, showTooltip: false }), look.lineStyle);
      await linesTab(page);
    }),
    // Points dropped on the canvas hide; Lines held over it preview hidden and, taken back, change nothing.
    clip('drag-check', async (page, look) => {
      await drag(page, await at(page, 'label:has(#show-points)'), [await canvas(page, look)], look);
      await breathe(look);
      const lines = await at(page, 'label:has(#show-lines)');
      await drag(page, lines, [await canvas(page, look), lines], look);
    }, async (page) => page.evaluate(() => window.stencil.apply({ showTooltip: false }))),
    // A row's thickness onto another row's cell, then the toolbar's Thickness onto the Line title: every line takes it.
    clip('drag-number', async (page, look) => {
      const cell = (i) => at(page, `${ROW(i)} .lines-num[data-prop="thickness"]`);
      await drag(page, await cell(1), [await cell(0)], look);
      await breathe(look);
      await drag(page, await at(page, '#line-thickness'), [await canvas(page, look), await at(page, '#lines-list th[data-col="line"]')], look);
    }, async (page, look) => {
      await page.evaluate(([t, j]) => {
        window.stencil.apply({ thickness: t, showTooltip: false });
        window.stencil.lines[1].thickness = j;
      }, [look.thickness, look.rowThickness]);
      await linesTab(page);
    }),
  ]);
}
