// The shared assistant chat between unlike apps (contracts/pair §6c): a browser host with a CLI guest,
// then a CLI host with a browser guest. The guest's message lands in the host's transcript under the
// guest's name, the host's assistant answers it (the harness's stub: no key or endpoint crosses the
// link), and both entries come back to the guest; then a desktop host with a CLI guest, and a CLI host
// with a desktop guest.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { gotoApp } from '../../helpers/boot.js';
import { openConsole } from '../../helpers/cli/session.js';
import { startLlmStub } from '../../helpers/llm-stub.js';
import { chatRows as rows, contentText, seedLlmSettings, openChatPanel, sendChat } from '../../helpers/chat.js';
import { needsApps } from '../../helpers/pairing/setup.js';
import { openDesktop } from '../../helpers/desktop/driver.js';

const asked = (stub) => stub.requests.map((r) => contentText(r.body.messages.at(-1).content));

test.describe('the shared chat across the apps', () => {
  /** @type {Awaited<ReturnType<typeof startLlmStub>>} */
  let stub;
  test.beforeAll(async () => { stub = await startLlmStub(); });
  test.afterAll(async () => { await stub?.close(); });
  test.beforeEach(() => stub.reset());

  test.describe('a browser and a CLI', () => {
    needsApps(test, { desktop: false });

    test('a CLI guest\'s message reaches a browser host\'s transcript, and the host\'s answer comes back to the console', async ({ browser, hold }, testInfo) => {
      const host = await gotoApp(await (await browser.newContext()).newPage());
      const cli = hold(openConsole(testInfo.outputPath()));
      await seedLlmSettings(host, stub.url);
      const offer = await host.evaluate(async () => {
        await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
        await window.stencil.pair.host();
        window.stencil.pair.shareChat = true;
        return window.stencil.pair.invite('edit');
      });
      cli.send(`/pair join ${offer}`);
      const [, answer] = await cli.until(/(STENCIL-ANSWER-1:\S+)/, { nudge: false });
      await host.evaluate((code) => window.stencil.pair.accept(code), answer);
      await cli.until(/shares its assistant chat — your prompts go to its assistant/);

      stub.queue('Seen on the browser host.');
      const from = cli.mark();
      cli.send('/prompt hello from the console');
      // Both entries are the host's, sent back: the guest's own words under its name, then the answer.
      await cli.until(/^.*\S: hello from the console$/m, { from });
      await cli.until(/assistant: Seen on the browser host\./, { from });
      await openChatPanel(host);
      await expect.poll(() => rows(host)).toEqual([expect.stringMatching(/\S: hello from the console$/), 'Seen on the browser host.']);
      expect(asked(stub), 'the host\'s assistant was asked once, the guest\'s words').toEqual([expect.stringContaining('hello from the console')]);
    });

    test('a browser guest\'s message reaches a CLI host\'s transcript, and the host\'s answer comes back to the tab', async ({ browser, hold }, testInfo) => {
      const guest = await gotoApp(await (await browser.newContext()).newPage());
      guest.on('dialog', (d) => d.accept());
      const cli = hold(openConsole(testInfo.outputPath(), {
        env: { STENCIL_LLM_PROVIDER: 'openai-compat', STENCIL_LLM_BASE_URL: stub.url, STENCIL_LLM_MODEL: 'e2e-model' },
      }));
      // The console acts on its pairing at each prompt: a status line lets it take what the guest sent.
      const nudged = (read) => async () => { cli.send('/pair status'); return read(); };
      cli.send('/blank 400 300 white');
      cli.send('/pair invite edit');
      const [, offer] = await cli.until(/(STENCIL-OFFER-1:\S+)/, { nudge: false });
      cli.send('/pair chat on');
      await cli.until(/sharing the assistant chat: on/, { nudge: false });
      const answer = await guest.evaluate((code) => window.stencil.pair.join(code), offer);
      cli.send(`/pair accept ${answer}`);
      await expect.poll(nudged(() => guest.evaluate(() => window.stencil.pair.status)), { timeout: 20_000 }).toBe('joined');

      await openChatPanel(guest);
      stub.queue('Seen on the console host.');
      const from = cli.mark();
      await sendChat(guest, 'hello from the browser');
      await cli.until(/" asks: hello from the browser/, { from });
      await expect.poll(nudged(() => rows(guest)), { timeout: 20_000 })
        .toEqual([expect.stringMatching(/\S: hello from the browser$/), 'Seen on the console host.']);
      expect(asked(stub), 'the host\'s assistant was asked once, the guest\'s words').toEqual([expect.stringContaining('hello from the browser')]);
    });
  });

  test.describe('a desktop and a CLI', () => {
    needsApps(test);

    test('a CLI guest\'s message reaches a desktop host\'s transcript, and the host\'s answer comes back to the console', async ({ hold }, testInfo) => {
      const host = hold(await openDesktop());
      const cli = hold(openConsole(testInfo.outputPath()));
      await host.ask({ cmd: 'llm', url: stub.url });
      await host.ask({ cmd: 'blank', color: '#ffffff', w: 400, h: 300 });
      await host.ask({ cmd: 'host' });
      await host.ask({ cmd: 'chatShare', on: true });
      const { invite, code } = await host.ask({ cmd: 'invite', access: 'edit' });
      cli.send(`/pair join ${code}`);
      const [, answer] = await cli.until(/(STENCIL-ANSWER-1:\S+)/, { nudge: false });
      await host.ask({ cmd: 'accept', invite, code: answer });
      await cli.until(/shares its assistant chat — your prompts go to its assistant/);

      stub.queue('Seen on the desktop host.');
      const from = cli.mark();
      cli.send('/prompt hello from the console');
      await cli.until(/^.*\S: hello from the console$/m, { from });
      await cli.until(/assistant: Seen on the desktop host\./, { from });
      await expect.poll(async () => (await host.ask({ cmd: 'transcript' })).rows)
        .toEqual([expect.stringMatching(/\S: hello from the console$/), 'Seen on the desktop host.']);
      expect(asked(stub), 'the host\'s assistant was asked once, the guest\'s words').toEqual([expect.stringContaining('hello from the console')]);
    });

    test('a desktop guest\'s message reaches a CLI host\'s transcript, and the host\'s answer comes back to the window', async ({ hold }, testInfo) => {
      const guest = hold(await openDesktop());
      const cli = hold(openConsole(testInfo.outputPath(), {
        env: { STENCIL_LLM_PROVIDER: 'openai-compat', STENCIL_LLM_BASE_URL: stub.url, STENCIL_LLM_MODEL: 'e2e-model' },
      }));
      const nudged = (read) => async () => { cli.send('/pair status'); return read(); };
      cli.send('/blank 400 300 white');
      cli.send('/pair invite edit');
      const [, offer] = await cli.until(/(STENCIL-OFFER-1:\S+)/, { nudge: false });
      cli.send('/pair chat on');
      await cli.until(/sharing the assistant chat: on/, { nudge: false });
      const { code: answer } = await guest.ask({ cmd: 'join', code: offer });
      cli.send(`/pair accept ${answer}`);
      await expect.poll(nudged(async () => (await guest.ask({ cmd: 'state' })).status), { timeout: 20_000 }).toBe('joined');

      stub.queue('Seen on the console host.');
      const from = cli.mark();
      await guest.ask({ cmd: 'chat', text: 'hello from the desktop' });
      await cli.until(/" asks: hello from the desktop/, { from });
      await expect.poll(nudged(async () => (await guest.ask({ cmd: 'transcript' })).rows), { timeout: 20_000 })
        .toEqual([expect.stringMatching(/\S: hello from the desktop$/), 'Seen on the console host.']);
      expect(asked(stub), 'the host\'s assistant was asked once, the guest\'s words').toEqual([expect.stringContaining('hello from the desktop')]);
    });
  });
});
