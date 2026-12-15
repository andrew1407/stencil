// The pairing connection clip under usecases/docs/browser/img: host on the left, guest on the right,
// each through its own Pairing window — Start hosting and New invite, the code pasted under Join, the
// answer pasted back and Let in — until both show one code and the host's picture opens on the guest.
import { recordPairGif } from '../../lib/shot/shots.mjs';
import { settle, waitForAnimations } from '../../lib/waits.mjs';

const OVERLAY = '#pair-modal-overlay';

// A field filled as a paste fills it: the whole code at once.
const paste = async (page, field, code, look) => {
  await page.locator(field).click();
  await settle(look.stepMs);
  await page.locator(field).fill(code);
};

const press = async (page, selector, look) => {
  await page.locator(selector).first().click();
  await settle(look.stepMs);
};

export function pairConnectStep({ config, browser, runner, pages, themed }) {
  const loadMs = config.get('timeouts.loadMs');
  const look = config.get('clips.pair-connect');
  return {
    name: 'pair-connect',
    run: (ctx, theme) => recordPairGif(browser, runner.out, 'pair-connect', async (host, guest, mark) => {
      for (const page of [host, guest]) {
        await themed(page, theme);
        await page.context().grantPermissions(['clipboard-read', 'clipboard-write'], { origin: new URL(page.url()).origin });
        await page.evaluate(() => window.stencil.apply({ showTooltip: false }));
      }
      await host.evaluate((pic) => window.stencil.load(pic, { name: 'Shared poster' }), pages.picture.url);
      await host.waitForFunction(() => window.stencil?.imageSize?.width > 0, null, { timeout: loadMs });
      await host.evaluate(() => window.stencil.zoomFit());
      await waitForAnimations(host);
      await settle(look.leadMs);
      await mark();
      try {
        await press(host, '#pair-rtc-btn', look);
        await host.locator(`${OVERLAY}.modal-open`).waitFor({ timeout: loadMs });
        await waitForAnimations(host, OVERLAY);
        await press(host, '#pair-host-start', look);
        await host.waitForFunction(() => window.stencil.pair.status === 'hosting', null, { timeout: loadMs });
        await press(host, '#pair-invite-new', look);
        const offerField = host.locator('#pair-invites .pair-invite .pair-code-out').first();
        await host.waitForFunction((el) => el.value.length > 0, await offerField.elementHandle(), { timeout: loadMs });
        const offer = await offerField.inputValue();
        await waitForAnimations(host, OVERLAY);
        await settle(look.pauseMs);

        await press(guest, '#pair-rtc-btn', look);
        await guest.locator(`${OVERLAY}.modal-open`).waitFor({ timeout: loadMs });
        await waitForAnimations(guest, OVERLAY);
        await press(guest, `${OVERLAY} .oi-tab[data-tab="join"]`, look);
        await paste(guest, '#pair-offer-in', offer, look);
        await press(guest, '#pair-join', look);
        await guest.locator('#pair-answer-wrap').waitFor({ state: 'visible', timeout: loadMs });
        await guest.waitForFunction(() => document.getElementById('pair-answer-out')?.value.length > 0, null, { timeout: loadMs });
        const answer = await guest.locator('#pair-answer-out').inputValue();
        await waitForAnimations(guest, OVERLAY);
        await settle(look.pauseMs);

        await paste(host, '#pair-invites .pair-invite .pair-answer', answer, look);
        await press(host, '#pair-invites [data-act="accept"]', look);
        await guest.waitForFunction(() => window.stencil.pair.status === 'joined', null, { timeout: loadMs });
        // The guest's band and the host's guest row carry the same eight digits.
        await guest.locator('#pair-verify-wrap:not([hidden])').waitFor({ timeout: loadMs });
        await host.locator('#pair-guests .pair-guest-row').first().waitFor({ state: 'attached', timeout: loadMs });
        await host.locator('#pair-guests-head').waitFor({ timeout: loadMs });
        const fold = host.locator('#pair-guests-fold');
        if (await fold.getAttribute('aria-expanded') !== 'true') await press(host, '#pair-guests-fold', look);
        await host.locator('#pair-guests .pair-guest-row').first().waitFor({ timeout: loadMs });
        for (const page of [host, guest]) await waitForAnimations(page, OVERLAY);
        await settle(look.holdMs);

        for (const page of [host, guest]) {
          await press(page, '#pair-close', look);
          await page.locator(`${OVERLAY}.modal-open`).waitFor({ state: 'detached', timeout: 5000 }).catch(() => {});
        }
        await guest.waitForFunction(() => window.stencil.current?.name === 'Shared poster' && window.stencil.imageSize?.width > 0,
          null, { timeout: loadMs });
        // Paired: the controls fold on both, the one picture what is left to see.
        for (const page of [host, guest]) {
          await press(page, '#toggle-controls', look);
          await waitForAnimations(page);
          await page.evaluate(() => window.stencil.zoomFit());
        }
        await waitForAnimations(guest);
        await settle(look.holdMs);
      } finally {
        await host.evaluate(() => window.stencil.pair.leave()).catch(() => {});
      }
    }, { ...config.gifLook, ...look }),
  };
}
