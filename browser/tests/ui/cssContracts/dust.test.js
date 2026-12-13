// CSS contracts (tests/helpers/cssContract.js): the dust's theme tints, the closing bar and the one-canvas cloud, as
// rows over the file-blind inventory.
import { cssContractTests } from '../../helpers/cssContract.js';

const BAR_CLOSE = ['height', 'max-height', 'padding-top', 'padding-bottom', 'border-bottom-width'];

cssContractTests({
  // The neutral spark and the second accent tint follow the theme: white is lost on a pale surface, a deep accent on a dark one.
  'dust tints: the spark and the other accent follow the theme': [
    { why: 'light: soot, and the accent taken down to a deep one', sel: ':root',
      has: { '--dust-ink': '#1f1f1f', '--dust-accent-alt': 'color-mix(in srgb, var(--accent) 55%, #000000)' } },
    { why: 'dark: white, and the accent lifted to a pale one', sel: '[data-theme="dark"]',
      has: { '--dust-ink': '#ffffff', '--dust-accent-alt': 'color-mix(in srgb, var(--accent) 30%, #ffffff)' } },
  ],
  'closing bar: it zeroes its padding and divider, not just its height': [
    { why: 'the close takes every box edge with it', sel: '.bar-held.bar-closing',
      has: Object.fromEntries(BAR_CLOSE.map((p) => [p, '0'])) },
    ...BAR_CLOSE.map((p) => ({ why: `${p} is animated, not dropped`, sel: '.bar-held.bar-closing',
      has: { transition: new RegExp(`(^|, )${p} `) } })),
    { why: 'the held slot clips its contents', sel: '.bar-held', has: { overflow: 'hidden' } },
  ],
  // No node per grain: the layer holds ONE canvas (js/ui/dust/cloud.js) and the stage draws the theme wipe's grains.
  'dust cloud: one canvas, no rule per tile or grain': [
    { why: 'the cloud is one canvas', sel: '.disintegrate-host > canvas', has: { position: 'absolute', display: 'block' } },
    { why: 'no rule left per tile', match: /disintegrate-tile|@keyframes tile/, min: 0, absent: true },
    { why: 'no rule left per grain', match: /\.swap-dust-mote|swapDustMote/, min: 0, absent: true },
    { why: 'one layer for the whole wake, not one promoted per grain', sel: '.swap-dust', lacks: ['will-change'] },
  ],
});
