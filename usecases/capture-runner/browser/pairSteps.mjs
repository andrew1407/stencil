// The pairing shots under usecases/docs/browser/img: two browsers paired with no server — the host's
// Pairing window with its guest and the code both sides show, another tab of the same browser waiting to be
// invited, a viewer guest's locked editor, the host's assistant answering in the guest's chat (the cat
// attached to the guest's message), and the two editing one picture at once.
import { recordPairGif } from '../lib/shot/shots.mjs';
import { applyAppTheme } from '../lib/theme/page.mjs';
import { waitForAnimations } from '../lib/waits.mjs';
import { freezeMotion } from './pageTools.mjs';
import { editBothWays } from './serverSteps.mjs';

export function makePairSteps({ config, runner, pages, browser, stub }) {
  const { fresh, openModal, closeModal, gotoApp, loadPicture, seedLlm, send } = pages;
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

  // Two tabs of one browser: the host's Pairing window lists the other under Tabs in this browser.
  const sameBrowser = async (theme) => {
    const context = await browser.newContext({ viewport: config.get('viewports.app'), deviceScaleFactor: config.get('dpr') });
    const [host, other] = [await context.newPage(), await context.newPage()];
    for (const page of [host, other]) {
      await gotoApp(page);
      await freezeMotion(page);
      await applyAppTheme(page, theme);
    }
    return { context, host };
  };

  return Object.freeze([
    { name: 'pair-modal', run: async (ctx, theme) => {
      const host = await fresh(theme);
      let guest;
      try {
        guest = await fresh(theme);
        await loadPicture(host);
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
    // The host's own other tab under Tabs in this browser, unfolded (every opening starts shut), its Invite ready.
    { name: 'pair-tabs', run: async (ctx, theme) => {
      const { context, host } = await sameBrowser(theme);
      try {
        await loadPicture(host);
        // The load's "Saved" notice is not this window's subject.
        await host.addStyleTag({ content: '.notify-toast { display: none !important; }' });
        await host.evaluate(() => window.stencil.pair.host());
        await openModal(host, 'pair', 'pair-modal-overlay');
        const fold = host.locator('#pair-tabs-fold');
        if (await fold.getAttribute('aria-expanded') !== 'true') await fold.click();
        await host.locator('#pair-tabs li[data-tab-row] button[data-tab-id]').first().waitFor({ timeout: loadMs });
        await waitForAnimations(host, '#pair-modal-overlay');
        await runner.shot(host, 'pair-tabs');
        await closeModal(host, 'pair-modal-overlay');
      } finally {
        await host.evaluate(() => window.stencil.pair.leave()).catch(() => {});
        await context.close();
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
      // The cat goes with the guest's message, and the shared chat shows it to everyone.
      await guest.setInputFiles('#chat-attach-input', pages.picture.file);
      await guest.locator('#chat-attachments .chat-attach-chip').first().waitFor({ timeout: loadMs });
      await send(guest, config.prompt('pair'));
      await guest.locator('#chat-transcript .chat-msg-assistant', { hasText: /quarter to the left/ }).first()
        .waitFor({ timeout: loadMs });
      await guest.waitForFunction(() => [...document.querySelectorAll('#chat-transcript img')].some((i) => i.complete && i.naturalWidth > 0),
        null, { timeout: loadMs });
      await waitForAnimations(guest, '#chat-panel');
      await runner.shot(guest, 'pair-chat');
    }, { llm: true }) },
    // The host shares its picture and the guest, following, opens it by itself; then the server
    // clip's edits, each landing on the other side.
    { name: 'pair-coedit', run: (ctx, theme) => recordPairGif(browser, runner.out, 'pair-coedit', async (left, right, mark) => {
      await themed(left, theme);
      await themed(right, theme);
      await left.evaluate((pic) => window.stencil.load(pic, { name: 'Shared poster' }), pages.picture.url);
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
