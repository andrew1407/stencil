// A guest's pairing ended by its host, across the apps (contracts/pair §5): a host removes one guest and
// only that one ends, told why, while the rest stay and still receive its lines; and a guest whose invite
// carries a secret the host never made is turned away at its hello, never counted as a guest.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { openPeers } from '../../helpers/pairing/peers.js';
import { SYNC, needsApps, pairAll } from '../../helpers/pairing/setup.js';
import { withWrongSecret } from '../../helpers/pairing/codes.js';

test.describe('a guest ended by its host, across the apps', () => {
  needsApps(test);

  // The last guest goes each time: a host numbers its guests as its list stands, and a list may close a gap
  // either way.
  for (const hostKind of ['browser', 'desktop', 'cli']) {
    test(`a ${hostKind} host removes its CLI guest, then its desktop guest: each ends alone and the others stay`, async ({ browser, hold }, testInfo) => {
      test.setTimeout(120_000);
      const peers = await openPeers(browser, testInfo.outputPath(), [hostKind, 'browser', 'desktop', 'cli'], hold);
      const [host, tab, desktop, cli] = peers;
      await pairAll(host, [tab, desktop, cli]);
      await expect.poll(() => host.guests(), SYNC).toBe(3);

      await host.removeGuest(3);
      await expect.poll(() => cli.ended('removed'), { ...SYNC, message: 'the CLI guest\'s pairing ends, removed' }).toBe(true);
      await expect.poll(() => host.guests(), SYNC).toBe(2);
      await host.draw(40);
      for (const g of [desktop, tab]) {
        await expect.poll(() => g.lines(), { ...SYNC, message: `${g.name} still receives the host's line` }).toBe(1);
        expect(await g.joined(), `${g.name} stays joined`).toBe(true);
      }

      await host.removeGuest(2);
      await expect.poll(() => desktop.ended('removed'), { ...SYNC, message: 'the desktop guest\'s pairing ends' }).toBe(true);
      await expect.poll(() => host.guests(), SYNC).toBe(1);
      await host.draw(80);
      await expect.poll(() => tab.lines(), { ...SYNC, message: 'the browser guest still receives the host\'s lines' }).toBe(2);
      expect(await tab.joined()).toBe(true);
    });
  }

  for (const hostKind of ['browser', 'desktop', 'cli']) {
    test(`a ${hostKind} host turns away a CLI, a browser and a desktop guest whose invite carries another secret`, async ({ browser, hold }, testInfo) => {
      test.setTimeout(120_000);
      const peers = await openPeers(browser, testInfo.outputPath(), [hostKind, 'cli', 'browser', 'desktop'], hold);
      const [host, ...guests] = peers;
      await host.blank();
      await host.host();
      for (const g of guests) {
        const invite = await host.invite();
        // The same offer under a secret of the harness's own: the link opens, the hello is refused.
        await invite.accept(await g.join(withWrongSecret(invite.code)));
        await expect.poll(() => g.ended('badSecret'), { ...SYNC, message: `${g.name} is told its invite did not match` }).toBe(true);
        expect(await g.joined(), `${g.name} never joined`).toBe(false);
      }
      expect(await host.guests(), 'the host counts none of them').toBe(0);
      // The host is still open to a guest with the invite it made.
      const invite = await host.invite();
      await invite.accept(await guests[0].join(invite.code));
      await expect.poll(() => guests[0].joined(), { ...SYNC, message: 'the real invite still lets a guest in' }).toBe(true);
      await expect.poll(() => host.guests(), SYNC).toBe(1);
    });
  }
});
