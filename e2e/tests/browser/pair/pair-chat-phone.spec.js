// Pairing and the shared chat on a phone (contracts/pair §6c), Chrome in device mode — a Pixel 5's
// screen, touch and no hover — under each motion mode: the Pairing window fits with its two host
// switches 10 px apart, a viewer guest's chat works by touch, the "…" menu says whose assistant answers
// and why Settings is greyed (no hover shows the tooltip), and unsharing gives the guest its own back.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp, settleModalAnimations } from '../../../helpers/boot.js';
import { startLlmStub } from '../../../helpers/llm-stub.js';
import { chatRows as rows, seedLlmSettings, openChatPanel, sendChat } from '../../../helpers/chat.js';

const PHONE = { viewport: { width: 393, height: 851 }, hasTouch: true, isMobile: true };   // Pixel 5

/** @type {Awaited<ReturnType<typeof startLlmStub>>} */
let stub;
test.beforeAll(async () => { stub = await startLlmStub(); });
test.afterAll(async () => { await stub?.close(); });
test.beforeEach(() => stub.reset());

// Anything of the open window drawn past the screen's sides.
const offscreen = (page, overlayId) => page.evaluate((id) => [...document.querySelectorAll(`#${id} *`)]
  .filter((el) => { const r = el.getBoundingClientRect(); return r.width > 0 && (r.right > innerWidth + 0.5 || r.left < -0.5); })
  .map((el) => el.id || el.className).slice(0, 5), overlayId);
// The "…" menu's status row, opened by a tap as a finger would.
const menuStatus = async (page) => {
  await page.locator('#chat-more-btn').tap();
  await expect(page.locator('#chat-more-menu')).toBeVisible();
  const row = page.locator('#chat-more-menu .chat-more-status');
  await expect(row).toBeVisible();
  const out = { text: await row.innerText(), settingsShown: await page.locator('#chat-settings-btn').isVisible() };
  await page.locator('#chat-more-btn').tap();
  return out;
};

for (const motion of ['particles', 'slide', 'transition', 'none']) {
  test(`on a phone the shared chat works by touch and says whose assistant answers (${motion})`, async ({ browser }) => {
    const host = await gotoApp(await (await browser.newContext(PHONE)).newPage(), { motion });
    const guest = await gotoApp(await (await browser.newContext(PHONE)).newPage(), { motion });
    expect(await guest.evaluate(() => matchMedia('(hover: none) and (pointer: coarse)').matches), 'device mode is a touch screen').toBe(true);
    await seedLlmSettings(host, stub.url);
    await host.addInitScript((url) => localStorage.setItem('drawingApp_llmSettings',
      JSON.stringify({ provider: 'openai-compat', baseUrl: url, model: 'e2e-model', apiKey: '', serverUrl: '' })), stub.url);
    await host.evaluate(async () => {
      await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
      await window.stencil.pair.host();
      window.stencil.openWindow('pair');
    });

    // The Pairing window fits the phone once its opening has played, its two host switches 10 px apart.
    await expect(host.locator('#pair-chat-share')).toBeVisible();
    await settleModalAnimations(host, 'pair-modal-overlay');
    expect(await offscreen(host, 'pair-modal-overlay')).toEqual([]);
    const gap = await host.evaluate(() => {
      const a = document.getElementById('pair-follow').getBoundingClientRect();
      const b = document.getElementById('pair-chat-share').getBoundingClientRect();
      return Math.round(b.top - a.bottom);
    });
    expect(gap).toBe(10);

    await host.locator('#pair-invite-new').tap();
    const card = host.locator('#pair-invites .pair-invite').first();
    await expect(card).toBeVisible();
    const code = await card.locator('.pair-code-out').inputValue();
    const answer = await guest.evaluate((c) => window.stencil.pair.join(c), code);
    await card.locator('.pair-answer').fill(answer);
    await card.locator('[data-act="accept"]').tap();
    await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout: 15_000 }).toBe('joined');

    await openChatPanel(guest);
    await host.locator('#pair-chat-share').tap();
    await expect.poll(() => guest.evaluate(() => document.getElementById('chat-status-dot').className), { timeout: 10_000 })
      .toContain('conn-status-connected');

    // No hover on a phone: the "…" menu itself says whose assistant answers, and why Settings is not there.
    const shared = await menuStatus(guest);
    expect(shared.text).toMatch(/'s assistant — connected/);
    expect(shared.text).toMatch(/settings are the host's until it stops sharing/);
    expect(shared.settingsShown, 'Settings is greyed out of the menu').toBe(false);

    // A viewer's request by touch: the host's assistant answers, nothing changes, and it says why.
    stub.queue({ version: 1, reply: 'Rotated.', actions: [{ op: 'rotate', dir: 'left' }], variants: [] });
    await sendChat(guest, 'rotate it');
    await expect.poll(() => rows(guest), { timeout: 15_000 }).toEqual([
      expect.stringMatching(/: rotate it$/), expect.stringMatching(/^Rotated\.[\s\S]*joined as a viewer, so nothing was changed/)]);
    expect(await host.evaluate(() => window.stencil.imageSize)).toEqual({ width: 400, height: 283 });

    // Unshared: its own chat, its own (unset) assistant, and Settings back in the menu.
    await host.locator('#pair-chat-share').tap();
    await expect.poll(() => rows(guest), { timeout: 10_000 }).toEqual([]);
    const own = await menuStatus(guest);
    expect(own.text).not.toMatch(/shared over the pairing/);
    expect(own.settingsShown).toBe(true);
    await host.evaluate(() => window.stencil.pair.leave());
  });
}
