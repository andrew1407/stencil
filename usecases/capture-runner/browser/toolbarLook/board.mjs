// The top menu editor's board as the browser clips work it (windowSteps.mjs, clips.mjs): Visuals ▸ Edit…
// opened, an icon or a section dragged by the real mouse, a title's colour picked on Chrome's picker (picker.mjs),
// and Save with Visuals closed, so the toolbar shows what the board became.
import { settle } from '../../lib/waits.mjs';
import { pickColors } from './picker.mjs';

export const item = (page, id) => page.locator(`#tl-board .tl-item[data-item="${id}"]`);
export const section = (page, id) => page.locator(`#tl-board .tl-section[data-section="${id}"]`);

export function makeBoard({ config, pages }) {
  const loadMs = config.get('timeouts.loadMs');
  const gone = (page, overlay) => page.locator(`#${overlay}.modal-open`).waitFor({ state: 'detached', timeout: loadMs }).catch(() => {});

  // Visuals stays open under the editor, which its Edit… opens.
  const openEditor = async (page) => {
    await page.locator('#visuals-btn').click();
    await pages.settleModalAnimations(page, 'visuals-modal-overlay');
    await page.locator('#vs-toolbar-look').click();
    await pages.settleModalAnimations(page, 'toolbar-look-modal-overlay');
    await section(page, 'image').waitFor();
  };

  // A real pointer drag from `grip` (a point, or a locator's middle) onto `to`'s middle, re-aimed as the board's live gap
  // reflows it; `look` paces it.
  const drag = async (page, grip, to, look) => {
    const a = typeof grip.boundingBox === 'function' ? await grip.boundingBox() : null;
    const [ax, ay] = a ? [a.x + a.width / 2, a.y + a.height / 2] : [grip.x, grip.y];
    await page.mouse.move(ax, ay, { steps: look.moveSteps });
    await page.mouse.down();
    await page.mouse.move(ax + 12, ay + 12, { steps: 3 });
    for (let i = 0; i < 3; i += 1) {
      const b = await to.boundingBox();
      await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2, { steps: i ? 3 : look.moveSteps });
    }
    await settle(look.stepMs);
    await page.mouse.up();
    await settle(look.stepMs);
  };

  // A section is held by its free corner: a press on an icon would carry the icon.
  const corner = async (page, id) => {
    const b = await section(page, id).boundingBox();
    return { x: b.x + b.width - 6, y: b.y + b.height - 6 };
  };

  const click = async (page, target, look) => {
    const b = await target.boundingBox();
    const [x, y] = [b.x + b.width / 2, b.y + b.height / 2];
    await page.mouse.move(x, y, { steps: look.moveSteps });
    await settle(look.stepMs / 2);
    await page.mouse.click(x, y);
    await settle(look.stepMs);
  };

  // The palette opens the picker, each colour dragged in on it (the caption repainted live), and the last kept (`change`).
  const tryColors = async (page, id, colors, look) => {
    const palette = section(page, id).locator('.tl-color');
    const under = await palette.boundingBox();
    // The drawn picker stands in for Chrome's: an unseen real one would put its own value back when a press closed it.
    await page.evaluate(() => { document.getElementById('tl-color-input').showPicker = () => {}; });
    await click(page, palette, look);
    await pickColors(page, under, colors, look);
    await page.evaluate(() => document.getElementById('tl-color-input').dispatchEvent(new Event('change', { bubbles: true })));
    await settle(look.stepMs);
  };

  // Save, then Visuals closed: the toolbar in its new shape, the pointer parked off it.
  const saveAndShow = async (page, look) => {
    await click(page, page.locator('#tl-save'), look);
    await gone(page, 'toolbar-look-modal-overlay');
    await page.evaluate(() => window.stencil.closeWindow());
    await gone(page, 'visuals-modal-overlay');
    const v = page.viewportSize();
    await page.mouse.move(v.width * look.restAt[0], v.height * look.restAt[1], { steps: look.moveSteps });
    await settle(look.holdMs);
  };

  return { openEditor, drag, corner, click, tryColors, saveAndShow };
}
