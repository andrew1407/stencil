// The shared chat in real Chromium (contracts/pair §6c), under each motion mode: the host ticks *Share the
// assistant chat*, the guest's own transcript leaves and the host's arrives, a viewer guest's request is
// answered by the host's assistant with nothing changed, an editor's edits, and unticking puts the guest's
// own transcript back — every row settled, none left veiled or half-arrived.
import { test, expect } from '../../../helpers/pairing/contexts.js';
import { gotoApp } from '../../../helpers/boot.js';
import { startLlmStub } from '../../../helpers/llm-stub.js';
import { chatRows as rows, seedLlmSettings, openChatPanel, sendChat } from '../../../helpers/chat.js';
import { pick } from '../../../helpers/pairing/tabs.js';

/** @type {Awaited<ReturnType<typeof startLlmStub>>} */
let stub;
test.beforeAll(async () => { stub = await startLlmStub(); });
test.afterAll(async () => { await stub?.close(); });
test.beforeEach(() => stub.reset());

// Whether any row is still mid-entrance (veiled, gathering or pending).
const unsettled = (page) => page.evaluate(() => [...document.querySelectorAll('#chat-transcript .chat-msg')]
  .filter((el) => el.matches('.chat-entering, .materializing, .materialize-veil') || el.querySelector('.chat-typing')
    || getComputedStyle(el).visibility === 'hidden' || Number(getComputedStyle(el).opacity) < 0.99).length);
const ownRow = (page, text) => page.evaluate(async (t) => {
  (await import('/js/llm/chat/session.js')).appendChatRow({ role: 'user', text: t });
}, text);

for (const motion of ['particles', 'slide', 'transition', 'none']) {
  test(`the host shares its chat with a guest and stops (${motion})`, async ({ browser }) => {
    const host = await gotoApp(await (await browser.newContext()).newPage(), { motion });
    const guest = await gotoApp(await (await browser.newContext()).newPage(), { motion });
    await seedLlmSettings(host, stub.url);
    // gotoApp's own script clears the storage on every load of the page; the stub's settings survive one.
    await host.addInitScript((url) => localStorage.setItem('drawingApp_llmSettings',
      JSON.stringify({ provider: 'openai-compat', baseUrl: url, model: 'e2e-model', apiKey: '', serverUrl: '' })), stub.url);
    await host.evaluate(async () => {
      await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
      await window.stencil.pair.host();
      window.stencil.openWindow('pair');
    });
    await host.locator('#pair-invite-new').click();
    const card = host.locator('#pair-invites .pair-invite').first();
    await expect(card).toBeVisible();
    const code = await card.locator('.pair-code-out').inputValue();
    const answer = await guest.evaluate((c) => window.stencil.pair.join(c), code);
    await card.locator('.pair-answer').fill(answer);
    await card.locator('[data-act="accept"]').click();
    await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout: 15_000 }).toBe('joined');
    expect(await guest.evaluate(() => window.stencil.pair.access)).toBe('view');

    await ownRow(guest, 'my own note');
    await openChatPanel(guest);
    await expect.poll(() => rows(guest)).toEqual(['my own note']);
    await ownRow(host, 'host asked earlier');

    await host.locator('#pair-chat-share').check();
    await expect.poll(() => rows(guest), { timeout: 10_000 }).toEqual([expect.stringMatching(/: host asked earlier$/)]);
    await expect.poll(() => unsettled(guest), { timeout: 5_000 }).toBe(0);

    // The host's assistant stands in for its own: green once the host's answers, its own settings locked with why
    // from the menu, the shortcut and scripting alike.
    await expect.poll(() => guest.evaluate(() => document.getElementById('chat-status-dot').className), { timeout: 10_000 })
      .toContain('conn-status-connected');
    expect(await guest.evaluate(() => document.getElementById('chat-settings-btn').disabled)).toBe(true);
    expect(await guest.evaluate(() => { try { window.stencil.openWindow('assistant-settings'); return 'opened'; } catch (e) { return e.message; } }))
      .toMatch(/shares its assistant chat/);
    expect(await guest.evaluate(() => { try { window.stencil.llm.model = 'mine'; return 'set'; } catch (e) { return e.message; } }))
      .toMatch(/shares its assistant chat/);
    await guest.keyboard.press('Alt+Shift+G');
    expect(await guest.evaluate(() => window.stencil.openedWindow)).toBe(null);

    // A viewer asks for an edit: the host's assistant answers it, changes nothing, and says why.
    const before = await host.evaluate(() => window.stencil.imageSize);
    stub.queue({ version: 1, reply: 'Rotated.', actions: [{ op: 'rotate', dir: 'left' }], variants: [] });
    await sendChat(guest, 'rotate it');
    await expect.poll(() => rows(guest), { timeout: 15_000 }).toEqual([
      expect.stringMatching(/: host asked earlier$/), expect.stringMatching(/: rotate it$/),
      expect.stringMatching(/^Rotated\.[\s\S]*joined as a viewer, so nothing was changed/)]);
    expect(await host.evaluate(() => window.stencil.imageSize)).toEqual(before);
    expect(stub.requests.length, 'the host\'s assistant answered').toBe(1);
    await expect.poll(() => unsettled(guest), { timeout: 5_000 }).toBe(0);

    // Made an editor, the same request edits.
    await pick(host, '#pair-guests select[data-access]', 'edit');
    await expect.poll(() => guest.evaluate(() => window.stencil.pair.access)).toBe('edit');
    stub.queue({ version: 1, reply: 'Rotated.', actions: [{ op: 'rotate', dir: 'left' }], variants: [] });
    await sendChat(guest, 'rotate it again');
    await expect.poll(() => host.evaluate(() => window.stencil.imageSize), { timeout: 15_000 })
      .toEqual({ width: before.height, height: before.width });

    await host.locator('#pair-chat-share').uncheck();
    await expect.poll(() => rows(guest), { timeout: 10_000 }).toEqual(['my own note']);
    expect(await guest.evaluate(() => document.getElementById('chat-settings-btn').disabled), 'its own settings are its own again').toBe(false);
    await expect.poll(() => unsettled(guest), { timeout: 5_000 }).toBe(0);
    await host.evaluate(() => window.stencil.pair.leave());
  });
}
