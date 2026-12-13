// The shared assistant chat between unlike apps (contracts/pair §6c), every host and guest pair of a
// browser tab, a desktop window and a CLI console: the host shares its chat, the guest's message lands in
// the host's transcript under the guest's name, the host's assistant answers it (the harness's stub: no
// key or endpoint crosses the link), and both entries come back to the guest.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { startLlmStub } from '../../helpers/llm-stub.js';
import { contentText } from '../../helpers/chat.js';
import { openPeers } from '../../helpers/pairing/peers.js';
import { chatOf, stubEnv } from '../../helpers/pairing/chat.js';
import { SYNC, needsApps } from '../../helpers/pairing/setup.js';

const asked = (stub) => stub.requests.map((r) => contentText(r.body.messages.at(-1).content));

const PAIRS = [
  ['browser', 'cli'], ['cli', 'browser'],
  ['desktop', 'cli'], ['cli', 'desktop'],
  ['browser', 'desktop'], ['desktop', 'browser'],
];

test.describe('the shared chat across the apps', () => {
  /** @type {Awaited<ReturnType<typeof startLlmStub>>} */
  let stub;
  test.beforeAll(async () => { stub = await startLlmStub(); });
  test.afterAll(async () => { await stub?.close(); });
  test.beforeEach(() => stub.reset());

  for (const [hostKind, guestKind] of PAIRS) {
    test.describe(`a ${hostKind} host and a ${guestKind} guest`, () => {
      needsApps(test, { desktop: hostKind === 'desktop' || guestKind === 'desktop' });

      test(`a ${guestKind} guest's message reaches a ${hostKind} host's transcript, and the host's answer comes back`,
        async ({ browser, hold }, testInfo) => {
          const dir = testInfo.outputPath();
          const [host] = await openPeers(browser, dir, [hostKind], hold, { env: stubEnv(stub.url) });
          const [guest] = await openPeers(browser, dir, [guestKind], hold);
          const h = chatOf(host);
          const g = chatOf(guest);
          const nudged = (read) => async () => { await h.nudge(); return read(); };

          await h.useAssistant(stub.url);
          await host.blank();
          await host.host();
          const invite = await host.invite('edit');
          await h.share();
          await invite.accept(await guest.join(invite.code));
          await expect.poll(nudged(() => guest.joined()), { ...SYNC, message: `${guest.name} joins` }).toBe(true);
          await expect.poll(nudged(() => g.hearsShare()), { ...SYNC, message: `${guest.name} hears the chat is shared` }).toBe(true);

          const text = `hello from the ${guestKind}`;
          const answer = `Seen on the ${hostKind} host.`;
          stub.queue(answer);
          await g.say(text);
          await expect.poll(nudged(() => h.heard(text, answer)), { ...SYNC, message: `${host.name} answers ${guest.name}` }).toBe(true);
          // Both entries are the host's, sent back: the guest's own words under its name, then the answer.
          await expect.poll(nudged(() => g.rows()), { ...SYNC, message: `${guest.name} reads both entries back` })
            .toEqual([expect.stringMatching(new RegExp(`\\S: ${text}$`)), answer]);
          expect(asked(stub), 'the host\'s assistant was asked once, the guest\'s words').toEqual([expect.stringContaining(text)]);
        });
    });
  }
});
