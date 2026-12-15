// Edits beyond a bare line across the apps (contracts/pair): with each kind as host, a browser tab, a desktop
// window and a CLI console each run a `.stc` edit as their user would type it — a guest's coloured line and
// a tint filter — and every peer ends showing the same line colours and the same filter.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { openPeers } from '../../helpers/pairing/peers.js';
import { lookOf } from '../../helpers/pairing/look.js';
import { SYNC, needsApps, pairAll } from '../../helpers/pairing/setup.js';

const KINDS = ['browser', 'desktop', 'cli'];
// One colour and one filter per kind, so a peer showing another's edit is told apart from its own.
const EDIT = {
  browser: { color: '#0000ff', filter: 'sepia' },
  desktop: { color: '#00aa00', filter: 'bw' },
  cli: { color: '#aa00aa', filter: 'invert' },
};

const allLook = (peers, want, what) => Promise.all(peers.map((p) =>
  expect.poll(async () => {
    const l = await lookOf(p).look();
    return { colors: [...l.colors].sort(), filter: l.filter };
  }, { ...SYNC, message: `${p.name} shows ${what}` }).toEqual({ colors: [...want.colors].sort(), filter: want.filter })));

test.describe('edits across the apps', () => {
  needsApps(test);

  for (const hostKind of KINDS) {
    test(`a ${hostKind} host and a guest of each kind: each one's coloured line and filter reach every peer`,
      async ({ browser, hold }, testInfo) => {
        test.setTimeout(240_000);
        const kinds = [hostKind, ...KINDS];
        const peers = await openPeers(browser, testInfo.outputPath(), kinds, hold);
        const [host, ...guests] = peers;
        await pairAll(host, guests);
        await allLook(peers, { colors: [], filter: 'none' }, 'the host\'s blank');

        const colors = [];
        let shown = 'none';   // the filter last set, by whichever peer
        let y = 40;
        for (const g of guests) {
          const { color, filter } = EDIT[g.kind];
          await lookOf(g).script(`@use line ${color}; @line (20, ${y}) (120, ${y})`);
          colors.push(color);
          y += 40;
          await allLook(peers, { colors, filter: shown }, `${g.name}'s ${color} line`);
          await lookOf(g).script(`@filter ${filter}`);
          shown = filter;
          await allLook(peers, { colors, filter }, `${g.name}'s ${filter} filter`);
        }
      });
  }
});
