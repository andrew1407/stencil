// The phone clip under usecases/docs/browser/img: the editor on a narrow touch screen, where the
// toolbar folds behind Controls, the picture takes the width under it and the points table sits
// below with a fold of its own; and a line drawn, picked and read with taps alone, a double tap showing a point's
// or a line's coordinate tooltip above the finger. Touch and a coarse pointer are emulated, so the app takes its touch paths.
import { recordGif } from '../lib/shot/shots.mjs';
import { settle, waitForAnimations } from '../lib/waits.mjs';

export function makePhoneSteps({ config, runner, browser, pages }) {
  const clips = config.get('clips');
  // A phone's screen: touch input, and the media a soft-keyboard screen answers (hover: none, pointer: coarse).
  const phone = async (page) => {
    const cdp = await page.context().newCDPSession(page);
    await cdp.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 1 });
    await cdp.send('Emulation.setEmulatedMedia', { features: [{ name: 'hover', value: 'none' }, { name: 'pointer', value: 'coarse' }] });
  };
  // One finger down and up: the tap a phone sends, through CDP as e2e's finger does; `stepMs` paces the clip.
  const tapper = async (page, look) => {
    const f = await pages.finger(page);
    return async (x, y) => { await f.down(x, y); await f.up(x, y); await settle(look.stepMs); };
  };
  const centre = async (page, selector) => {
    const b = await page.locator(selector).boundingBox();
    return [b.x + b.width / 2, b.y + b.height / 2];
  };
  const clip = (name, drive) => ({
    name,
    run: () => recordGif(browser, runner.out, name,
      (page, mark) => drive(page, mark, clips[name]), { ...config.gifLook, ...clips[name] }),
  });

  return Object.freeze([
    // A picture with its points open under the folded toolbar: the toolbar shown and folded again, the page
    // scrolled down to the points table, the table folded and brought back.
    clip('phone-layout', async (page, mark, look) => {
      await page.emulateMedia({ colorScheme: runner.themeOf('phone-layout') });
      await phone(page);
      await pages.gotoApp(page);
      await pages.loadPicture(page);
      await page.evaluate((lines) => window.stencil.setLines(lines, { history: false }), config.get('canvas.lines'));
      // The arrival scrolled the frame into view: back to the top, where Controls is, before the fold.
      await page.evaluate(() => window.scrollTo(0, 0));
      const tap = await tapper(page, look);
      await tap(...await centre(page, '#toggle-controls'));
      await page.locator('#controls-body.hidden').waitFor();
      await waitForAnimations(page);
      await page.evaluate(() => {
        document.querySelectorAll('.notify-toast').forEach((t) => t.remove());
        window.scrollTo(0, 0);
        window.__docsPointer?.hide();
      });
      await settle(look.leadMs);
      await mark();
      await tap(...await centre(page, '#toggle-controls'));
      await page.locator('#controls-body:not(.hidden)').waitFor();
      await settle(look.foldMs);
      await tap(...await centre(page, '#toggle-controls'));
      await page.locator('#controls-body.hidden').waitFor();
      await settle(look.foldMs);
      await page.evaluate(() => document.getElementById('coord-panel').scrollIntoView({ block: 'end', behavior: 'smooth' }));
      await settle(look.scrollMs);
      await tap(...await centre(page, '#toggle-coord-panel'));
      await page.locator('#coord-panel.coord-collapsed').waitFor();
      await settle(look.foldMs);
      await tap(...await centre(page, '#toggle-coord-panel'));
      await settle(look.holdMs);
    }),
    // Editing with a finger on the cat, cut to a portrait frame so it fills the phone's width: Start, three taps
    // along the left ear, a double tap that ends the line (no tooltip while drawing); a single tap selecting the
    // line once the double-tap window passes; a double tap on its tip and one on the line raising their tooltips
    // above the finger, selecting nothing; a last touch clearing it.
    clip('touch-edit', async (page, mark, look) => {
      await page.emulateMedia({ colorScheme: runner.themeOf('touch-edit') });
      await phone(page);
      await pages.gotoApp(page);
      // The cat's head cut to a portrait frame, which a phone's tall canvas shows large.
      await page.evaluate(([url, crop]) => window.stencil.load(url, { crop }), [pages.picture.url, look.pictureCrop]);
      await page.waitForFunction(() => window.stencil.imageSize?.width > 0);
      await page.evaluate(([color, thickness]) => { window.stencil.lineColor = color; window.stencil.thickness = thickness; },
        [look.lineColor, look.thickness]);
      const f = await pages.finger(page);
      const tap = async (x, y) => { await f.down(x, y); await settle(look.pressMs); await f.up(x, y); };
      const doubleTap = async (x, y) => { await tap(x, y); await settle(look.gapMs); await tap(x, y); };
      // The arrival scrolled the picture into view: back to the top, where Controls is.
      await page.evaluate(() => window.scrollTo(0, 0));
      await tap(...await centre(page, '#toggle-controls'));
      await page.locator('#controls-body.hidden').waitFor({ state: 'attached' });
      // No "Saved" notice over the clip, and no arrow: a phone shows only the fingertip.
      await page.addStyleTag({ content: '.notify-toast { display: none !important; }' });
      await page.evaluate(() => { window.scrollTo(0, 0); window.__docsPointer?.hide(); });
      await waitForAnimations(page);
      await settle(look.leadMs);
      let box = await page.locator('#canvas').boundingBox();
      const at = ([fx, fy]) => [box.x + box.width * fx, box.y + box.height * fy];
      const mid = (a, b) => at([(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]);
      const tipUp = () => page.waitForFunction(() => document.getElementById('tooltip')?.style.display === 'block');
      const [p1, p2, p3] = look.ear;
      // Drawing is started and stopped the way a phone does it: Controls opened, Start/Stop tapped,
      // Controls folded again. The fold moves the canvas back, so its box is measured afresh.
      const drawToggle = async () => {
        await tap(...await centre(page, '#toggle-controls'));
        await page.locator('#controls-body:not(.hidden)').waitFor();
        await page.locator('#draw-toggle').scrollIntoViewIfNeeded();
        await settle(look.stepMs);
        await tap(...await centre(page, '#draw-toggle'));
        await settle(look.stepMs);
        await page.evaluate(() => window.scrollTo(0, 0));
        await tap(...await centre(page, '#toggle-controls'));
        await page.locator('#controls-body.hidden').waitFor();
        await waitForAnimations(page);
        box = await page.locator('#canvas').boundingBox();
      };
      await mark();
      await drawToggle();
      await page.waitForFunction(() => window.stencil.drawing);
      await tap(...at(p1));
      await settle(look.stepMs);
      await tap(...at(p2));
      await settle(look.stepMs);
      await tap(...at(p3));
      await settle(look.stepMs);
      // The double tap ends the line, raising no tooltip, and drawing stays on for a next line (as a
      // double-click does); Stop is tapped, so the next taps pick and read it.
      await doubleTap(...at(p3));
      await settle(look.stepMs);
      await drawToggle();
      await page.waitForFunction(() => !window.stencil.drawing);
      await tap(...mid(p1, p2));
      await page.locator('#selection-panel').waitFor();
      await waitForAnimations(page);
      // The selected-line bar opened above the canvas and moved it down.
      box = await page.locator('#canvas').boundingBox();
      await settle(look.stepMs);
      await doubleTap(...at(p2));
      await tipUp();
      await settle(look.tipMs);
      await doubleTap(...mid(p2, p3));
      await tipUp();
      await settle(look.tipMs);
      await tap(...at(look.clearAt));
      await settle(look.holdMs);
    }),
  ]);
}
