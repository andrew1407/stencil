// Browser-app AI assistant e2e, a reply's pictures (llm-providers.md §6.6, llm-chat.md §14): the stub's
// openai-compat reply carries a real PNG and a picture by URL; the PNG shows in the answer's bubble at
// its own size, the URL is never fetched and counts as dropped, and Open & replace makes the PNG the
// open image.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../../helpers/boot.js';
import { startLlmStub } from '../../../helpers/llm-stub.js';
import { seedLlmSettings, openChatPanel, sendChat } from '../../../helpers/chat.js';
import { solidPng } from '../../../helpers/png.js';

test.describe('AI assistant reply pictures', () => {
  /** @type {Awaited<ReturnType<typeof startLlmStub>>} */
  let stub;
  test.beforeAll(async () => { stub = await startLlmStub(); });
  test.afterAll(async () => { await stub?.close(); });
  test.beforeEach(() => stub.reset());

  test('a reply\'s picture shows in its bubble, a picture by URL is dropped unfetched, and Open & replace opens it', async ({ page }) => {
    await gotoApp(page);
    await seedLlmSettings(page, `${stub.url}/v1`);
    await page.evaluate(() => window.stencil.blank('#ffffff', { size: { width: 200, height: 150 } }));
    const remote = `${stub.url}/never-fetched.png`;
    const fetched = [];
    page.on('request', (r) => { if (r.url().includes('never-fetched')) fetched.push(r.url()); });

    stub.queue({ version: 1, reply: 'Here is the picture.', actions: [], variants: [] }, {
      images: [{ mediaType: 'image/png', data: solidPng(64, 48, [0xe0, 0x20, 0x20]).toString('base64') }, { url: remote }],
    });
    await openChatPanel(page);
    await sendChat(page, 'draw me a red box');

    const bubble = page.locator('#chat-transcript .chat-msg').filter({ hasText: 'Here is the picture.' });
    const img = bubble.locator('.chat-reply-picture-img');
    await expect(img).toHaveCount(1);
    await expect(img).toHaveAttribute('alt', 'Picture 1 from the assistant');
    await expect.poll(() => img.evaluate((el) => (el.complete ? [el.naturalWidth, el.naturalHeight] : null))).toEqual([64, 48]);
    await expect(bubble).toContainText('1 picture from the model was dropped');
    expect(fetched, 'a reply picture by URL is never fetched').toEqual([]);

    await bubble.locator('[data-act="openReplace"]').click();
    // The editor's default crop takes the page's shape inside the 64×48 picture, so its full width shows it.
    await expect.poll(() => page.evaluate(() => window.stencil.imageSize?.width)).toBe(64);
    expect((await page.evaluate(() => window.stencil.cropRect)).h).toBeLessThanOrEqual(48);
    expect(stub.requests.length, 'one model call').toBe(1);
  });
});
