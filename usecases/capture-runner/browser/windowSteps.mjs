// The window shots under usecases/docs/browser/img: the console beside the editor after /help, the
// top menu editor (Visuals ▸ Edit…) as a still and as a clip of an edit saved to the toolbar, and a
// reply that brought a picture and a clip into the chat. The stills share the pass's page, after
// the still shots, so the editor holds a picture to report on.
import fs from 'node:fs';
import { recordGif } from '../lib/shot/shots.mjs';
import { chatOnlyPlan } from '../lib/llmStub.mjs';
import { settle, waitForAnimations, waitForStable } from '../lib/waits.mjs';

const item = (page, id) => page.locator(`#tl-board .tl-item[data-item="${id}"]`);
const section = (page, id) => page.locator(`#tl-board .tl-section[data-section="${id}"]`);

export function makeWindowSteps({ config, runner, pages, browser, stub, clipFile }) {
  const { shared, fresh, loadPicture, openModal, closeModal, settleModalAnimations } = pages;
  const loadMs = config.get('timeouts.loadMs');

  // Visuals stays open under the editor, which its Edit… opens.
  const openEditor = async (page) => {
    await page.locator('#visuals-btn').click();
    await settleModalAnimations(page, 'visuals-modal-overlay');
    await page.locator('#vs-toolbar-look').click();
    await settleModalAnimations(page, 'toolbar-look-modal-overlay');
    await section(page, 'image').waitFor();
  };
  // A real pointer drag onto `to`'s middle, re-aimed as the board's live gap reflows it; `look` paces it.
  const drag = async (page, from, to, look) => {
    const a = await from.boundingBox();
    const [ax, ay] = [a.x + a.width / 2, a.y + a.height / 2];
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
  const base64 = (file) => fs.readFileSync(file).toString('base64');

  return [
    { name: 'console-modal', run: async (ctx, theme) => {
      const page = await shared(ctx, theme);
      await loadPicture(page);
      await openModal(page, 'console', 'console-overlay');
      await page.locator('#console-input').fill('/help');
      await page.locator('#console-input').press('Enter');
      // The answer types itself in at the console text speed; the shot waits until it stops.
      await waitForStable(page, () => document.getElementById('console-overlay')?.innerText ?? '', { idleMs: 600 });
      await runner.shot(page, 'console-modal');
      await closeModal(page, 'console-overlay');
    } },
    { name: 'toolbar-look-modal', run: async (ctx, theme) => {
      const page = await shared(ctx, theme);
      await openEditor(page);
      await runner.shot(page, 'toolbar-look-modal');
      await page.locator('#tl-cancel').click();
      await closeModal(page, 'visuals-modal-overlay');
    } },
    // Chat and the console dragged into a new section, renamed, saved: the toolbar takes the new shape.
    { name: 'toolbar-look-edit', run: () => recordGif(browser, runner.out, 'toolbar-look-edit', async (page, mark) => {
      const look = config.get('clips.toolbar-look-edit');
      await page.emulateMedia({ colorScheme: runner.themeOf('toolbar-look-edit') });
      await pages.gotoApp(page);
      await openEditor(page);
      await settle(look.leadMs);
      await mark();
      await drag(page, item(page, 'chat'), page.locator('#tl-board .tl-new'), look);
      await section(page, 'custom1').waitFor();
      await drag(page, item(page, 'console'), item(page, 'chat'), look);
      await section(page, 'custom1').locator('.tl-rename').click();
      await page.keyboard.type(look.title, { delay: look.typeDelayMs });
      await page.keyboard.press('Enter');
      await settle(look.stepMs);
      await page.locator('#tl-save').click();
      await page.locator('#toolbar-look-modal-overlay.modal-open').waitFor({ state: 'detached', timeout: loadMs }).catch(() => {});
      await page.evaluate(() => window.stencil.closeWindow());
      await page.locator('#visuals-modal-overlay.modal-open').waitFor({ state: 'detached', timeout: loadMs }).catch(() => {});
      await page.mouse.move(...look.restAt.map((f, i) => f * page.viewportSize()[i ? 'height' : 'width']), { steps: look.moveSteps });
      await settle(look.holdMs);
    }, { ...config.gifLook, ...config.get('clips.toolbar-look-edit') }) },
    // A reply carrying a picture and a clip: each stands in the answer's bubble with its own buttons.
    { name: 'assistant-pictures', run: async (ctx, theme) => {
      const look = config.get('replyPictures');
      const page = await fresh(theme);
      await loadPicture(page);
      await pages.seedLlm(page, `${stub.url}/v1`);
      stub.queue(chatOnlyPlan(look.reply), { images: [
        { mediaType: 'image/png', data: base64(pages.picture.file) },
        { mediaType: 'video/mp4', data: base64(clipFile) },
      ] });
      await page.evaluate(() => window.stencil.chat.open());
      await pages.send(page, look.prompt);
      await page.locator('#chat-transcript .chat-reply-picture-img').first().waitFor({ timeout: config.get('timeouts.stubReplyMs') });
      // A clip's <video> wears the picture class too: it is ready once it holds a frame.
      await page.waitForFunction(() => [...document.querySelectorAll('#chat-transcript .chat-reply-picture-img')]
        .every((el) => (el.tagName === 'VIDEO' ? el.readyState >= 2 : el.complete)), null, { timeout: loadMs });
      // The answer from its first line: its words over the picture and the clip.
      await page.locator('#chat-transcript .chat-msg-assistant').last().evaluate((el) => el.scrollIntoView({ block: 'start' }));
      await waitForAnimations(page, '#chat-panel');
      await runner.shot(page, 'assistant-pictures');
      await page.close();
    } },
  ];
}
