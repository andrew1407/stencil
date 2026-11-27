// Direct pairing across every app (contracts/pair): two browser tabs, two desktop windows and two CLI
// consoles, one of them hosting and the other five joining by invite and answer codes over WebRTC. A
// host's line reaches every guest, a line from each kind of guest reaches the host and the others, a
// guest of each kind made a viewer (§6b) is told so and refused its line while an editor's still lands,
// and the host's project taken away (removed, or the CLI host leaving) leaves every guest's Projects list.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { openPeers } from '../../helpers/pairing/peers.js';
import { SYNC, needsApps, pairAll } from '../../helpers/pairing/setup.js';

const KINDS = ['browser', 'desktop', 'cli'];

const allHave = (peers, n) => Promise.all(peers.map((p) =>
  expect.poll(() => p.lines(), { ...SYNC, message: `${p.name} holds ${n} line(s)` }).toBe(n)));

test.describe('pairing across the apps', () => {
  needsApps(test);

  for (const hostKind of ['desktop', 'browser', 'cli']) {
    test(`a ${hostKind} host with two browsers, two desktops and two CLIs: joins, lines both ways, viewers kept off, and its project leaving`,
      async ({ browser, hold }, testInfo) => {
        test.setTimeout(300_000);
        const peers = await openPeers(browser, testInfo.outputPath(), undefined, hold);
        const host = peers.find((p) => p.kind === hostKind);
        const guests = peers.filter((p) => p !== host);
        await pairAll(host, guests);
        await Promise.all(guests.map((g) =>
          expect.poll(() => g.listed(), { ...SYNC, message: `${g.name} lists the host's project` }).toBe(1)));

        await host.draw(40);
        await allHave(peers, 1);
        // One guest of each kind draws; every peer ends with the same four lines.
        let y = 80;
        for (const kind of KINDS) {
          const g = guests.find((p) => p.kind === kind);
          const before = await host.lines();
          await g.draw(y);
          y += 40;
          await expect.poll(() => host.lines(), { ...SYNC, message: `${g.name}'s line reaches the host` }).toBe(before + 1);
        }
        await allHave(peers, 4);

        // Viewers: one guest of each kind is told it views, draws anyway and is refused.
        const viewers = KINDS.map((kind) => guests.find((p) => p.kind === kind));
        const editors = peers.filter((p) => !viewers.includes(p));
        for (const g of viewers) await host.setAccess(guests.indexOf(g) + 1, 'view');
        await Promise.all(viewers.map((g) =>
          expect.poll(() => g.access(), { ...SYNC, message: `${g.name} hears it is a viewer` }).toBe('view')));
        for (const g of viewers) await g.drawRefused((y += 40));
        await expect.poll(() => host.lines(), { ...SYNC, message: 'no viewer\'s line reached the host' }).toBe(4);
        // An editor's line still lands, on the host and on every other editor: five, never a viewer's sixth.
        await editors.find((p) => p !== host).draw((y += 40));
        await allHave(editors, 5);
        expect(await host.lines(), 'the host holds the editors\' lines alone').toBe(5);
        for (const g of viewers) await host.setAccess(guests.indexOf(g) + 1, 'edit');
        await Promise.all(viewers.map((g) =>
          expect.poll(() => g.access(), { ...SYNC, message: `${g.name} hears it edits again` }).toBe('edit')));

        await host.remove();
        await Promise.all(guests.map((g) =>
          expect.poll(() => g.listed(), { ...SYNC, message: `${g.name} no longer lists it` }).toBe(0)));
      });
  }
});
