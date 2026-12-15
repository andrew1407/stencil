// The top menu editor's clips under usecases/docs/browser/img, each saved so the toolbar takes it: sections and
// icons reordered, section titles coloured, icons and sections left out and brought back, and sections emptied
// away before Reset All puts the menu back. Desktop twin: usecases/capture-runner/desktop/topMenu/clips.cpp.
import { recordGif } from '../../lib/shot/shots.mjs';
import { settle } from '../../lib/waits.mjs';
import { makeBoard, item, section } from './board.mjs';

export function makeToolbarLookClips({ config, runner, pages, browser }) {
  const { openEditor, drag, corner, click, tryColors, saveAndShow } = makeBoard({ config, pages });

  const clip = (name, drive) => ({
    name,
    run: () => recordGif(browser, runner.out, name, async (page, mark) => {
      const look = config.get(`clips.${name}`);
      await page.emulateMedia({ colorScheme: runner.themeOf(name) });
      await pages.gotoApp(page);
      await page.addStyleTag({ content: '.notify-toast { display: none !important; }' });
      await openEditor(page);
      await settle(look.leadMs);
      await mark();
      await drive(page, look);
      await saveAndShow(page, look);
    }, { ...config.gifLook, ...config.get(`clips.${name}`) }),
  });

  return Object.freeze([
    // Draw to the front, Redo before Undo, Show lines over into Line.
    clip('toolbar-look-reorder', async (page, look) => {
      await drag(page, await corner(page, 'draw'), section(page, 'image'), look);
      await drag(page, item(page, 'redo'), item(page, 'undo'), look);
      await drag(page, item(page, 'showLines'), item(page, 'lineStyle'), look);
    }),
    // Image warmed through two tries to orange, Line pink then back to the theme's by its reset chip, Edit green.
    clip('toolbar-look-color', async (page, look) => {
      await tryColors(page, 'image', look.image, look);
      await tryColors(page, 'line', look.line, look);
      await click(page, section(page, 'line').locator('.tl-color-reset'), look);
      await tryColors(page, 'edit', look.edit, look);
    }),
    // Three icons and two sections left out; a double click brings the Image section back whole, and one icon goes again.
    clip('toolbar-look-hide', async (page, look) => {
      for (const id of ['shareImage', 'openIn', 'copyProject']) await click(page, item(page, id), look);
      for (const id of ['meta', 'formula']) await click(page, section(page, id).locator('.tl-sec-title'), look);
      const head = await section(page, 'image').locator('.tl-sec-title').boundingBox();
      await page.mouse.move(head.x + head.width / 2, head.y + head.height / 2, { steps: look.moveSteps });
      await page.mouse.dblclick(head.x + head.width / 2, head.y + head.height / 2);
      await settle(look.stepMs * 2);
      await click(page, item(page, 'openIn'), look);
    }),
    // Zoom and Formula emptied into their neighbours go from the board; saved, then Reset All brings them back.
    clip('toolbar-look-remove', async (page, look) => {
      await drag(page, item(page, 'zoom'), item(page, 'clearLines'), look);
      await section(page, 'zoom').waitFor({ state: 'detached' });
      await drag(page, item(page, 'formula'), item(page, 'units'), look);
      await section(page, 'formula').waitFor({ state: 'detached' });
      await saveAndShow(page, look);
      await openEditor(page);
      await settle(look.stepMs);
      await click(page, page.locator('#tl-reset'), look);
      await page.locator('#confirm-modal-overlay.modal-open').waitFor();
      await settle(look.stepMs);
      await click(page, page.locator('#confirm-modal-confirm'), look);
      await section(page, 'zoom').waitFor();
      await settle(look.stepMs);
    }),
  ]);
}
