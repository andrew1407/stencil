// The pairing shots under usecases/docs/browser/img: two browsers paired with no server — the host's
// Pairing window with its guest and the code both sides show, a viewer guest's locked editor, the host's
// assistant answering in the guest's chat, and the two editing one picture at once.
import { recordPairGif } from '../lib/shot/shots.mjs';
import { waitForAnimations } from '../lib/waits.mjs';
import { editBothWays } from './serverSteps.mjs';

export function makePairSteps({ config, runner, pages, browser, stub }) {
  const { fresh, blank, openModal, closeModal, gotoApp, loadPicture, seedLlm, send } = pages;
  const loadMs = config.get('timeouts.loadMs');
  const look = config.get('clips.coedit');

  // Invite code over, answer code back: the hand-over a person does by copy and paste.
  const pairUp = async (host, guest, access = 'edit') => {
    await host.evaluate(() => window.stencil.pair.host());
    const offer = await host.evaluate((a) => window.stencil.pair.invite(a), access);
    const answer = await guest.evaluate((code) => window.stencil.pair.join(code), offer);
    await host.evaluate((code) => window.stencil.pair.accept(code), answer);
    await guest.waitForFunction(() => window.stencil.pair.status === 'joined', null, { timeout: loadMs });
  };
  // Host and guest paired over the host's picture; both leave and close on every path.
  const withPair = async (theme, access, body, { llm = false } = {}) => {
    const host = await fresh(theme);
    let guest;
    try {
      guest = await fresh(theme);
      if (llm) await seedLlm(host, `${stub.url}/v1`);
      await loadPicture(host);
      await pairUp(host, guest, access);
      await guest.waitForFunction(() => window.stencil.imageSize?.width > 0, null, { timeout: loadMs });
      await body(host, guest);
    } finally {
      await host.evaluate(() => window.stencil.pair.leave()).catch(() => {});
      await host.close();
      await guest?.close();
    }
  };
  const themed = async (page, theme) => {
    await page.emulateMedia({ colorScheme: theme });
    await gotoApp(page);
    await page.evaluate((dark) => { window.stencil.darkTheme = dark; }, theme === 'dark');
  };

  return Object.freeze([
    { name: 'pair-modal', run: async (ctx, theme) => {
      const host = await fresh(theme);
      let guest;
      try {
        guest = await fresh(theme);
        await blank(host);
        await pairUp(host, guest);
        await openModal(host, 'pair', 'pair-modal-overlay');
        // The guest under its Connected guests fold, opened if the window kept it shut.
        await host.locator('#pair-guests-head').waitFor({ timeout: loadMs });
        const fold = host.locator('#pair-guests-fold');
        if (await fold.getAttribute('aria-expanded') !== 'true') await fold.click();
        await host.locator('#pair-guests .pair-guest-row').first().waitFor({ timeout: loadMs });
        await waitForAnimations(host, '#pair-modal-overlay');
        await runner.shot(host, 'pair-modal');
        await closeModal(host, 'pair-modal-overlay');
      } finally {
        await host.evaluate(() => window.stencil.pair.leave()).catch(() => {});
        await host.close();
        await guest?.close();
      }
    } },
    // A viewer guest on the host's picture: the editing controls greyed, the Pairing button's tip naming the role.
    { name: 'pair-viewer', run: (ctx, theme) => withPair(theme, 'view', async (host, guest) => {
      await guest.locator('#crop-image').waitFor({ state: 'attached' });
      await guest.waitForFunction(() => document.getElementById('crop-image')?.disabled, null, { timeout: loadMs });
      await guest.locator('#pair-rtc-btn').hover();
      await guest.locator('#app-tooltip.visible').waitFor({ timeout: loadMs });
      await waitForAnimations(guest, '#app-tooltip');
      await runner.shot(guest, 'pair-viewer');
    }) },
    // The host shares its assistant chat: a viewer guest's request is answered by the host's assistant.
    { name: 'pair-chat', run: (ctx, theme) => withPair(theme, 'view', async (host, guest) => {
      await openModal(host, 'pair', 'pair-modal-overlay');
      await host.locator('#pair-chat-share').check();
      await closeModal(host, 'pair-modal-overlay');
      await guest.waitForFunction(() => document.getElementById('chat-status-dot')?.className.includes('conn-status-connected'),
        null, { timeout: loadMs });
      stub.queue(config.stubPlan('pairViewer'));
      await guest.evaluate(() => window.stencil.chat.open());
      await guest.locator('#chat-input').waitFor();
      await send(guest, config.prompt('pair'));
      await guest.locator('#chat-transcript .chat-msg-assistant', { hasText: /quarter to the left/ }).first()
        .waitFor({ timeout: loadMs });
      await waitForAnimations(guest, '#chat-panel');
      await runner.shot(guest, 'pair-chat');
    }, { llm: true }) },
    // The host shares its picture and the guest, following, opens it by itself; then the server
    // clip's edits, each landing on the other side.
    { name: 'pair-coedit', run: (ctx, theme) => recordPairGif(browser, runner.out, 'pair-coedit', async (left, right, mark) => {
      await themed(left, theme);
      await themed(right, theme);
      await left.evaluate((pic) => window.stencil.load(pic, { name: 'Shared poster' }), config.url('botIcon'));
      await left.waitForFunction(() => window.stencil?.imageSize?.width > 0, null, { timeout: loadMs });
      await pairUp(left, right);
      await right.waitForFunction(() => window.stencil.current?.name === 'Shared poster' && window.stencil.imageSize?.width > 0,
        null, { timeout: loadMs });
      try {
        await editBothWays(left, right, mark, look, loadMs);
      } finally {
        await left.evaluate(() => window.stencil.pair.leave()).catch(() => {});
      }
    }, { ...config.gifLook, ...look }) },
  ]);
}
