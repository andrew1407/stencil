// CSS contracts (tests/helpers/cssContract.js): the shared controls — the portaled select menu, a mark forming
// under its motes, the reveal group's slot collapse — as rows over the file-blind inventory.
import { cssContractTests } from '../../helpers/cssContract.js';

const REDUCED = '@media (prefers-reduced-motion: reduce)';
const FILLS = '.ctx-check.mark-forming, input[type=checkbox].mark-forming:checked, input[type=radio].mark-forming:checked';

cssContractTests({
  'select dropdown: the portaled menu is placed in the viewport': [
    { why: 'the portaled menu is viewport-positioned, anchored from the left it was given',
      sel: '.accent-dd-menu.dd-portal', has: { position: 'fixed', right: 'auto' } },
  ],
  'mark dust: the veil hides the MARK, never the control around it': [
    { why: 'the real mark waits until the motes have very nearly landed', match: /^@keyframes markForm\|0%, 6\d%$/,
      has: { opacity: '0' } },
    { why: 'then shows in full', at: '@keyframes markForm', sel: '100%', has: { opacity: '1' } },
    { why: 'a checkbox\'s fill and tick come in with the motes', sel: FILLS, has: { animation: /^markFill / } },
    { why: 'no opacity fade on the box: that would blink the border', sel: FILLS, lacks: [/opacity/], values: /markForm/ },
    { why: 'held back only at the start, then the box\'s own checked paint', match: /^@keyframes markFill\|0%, \d+%$/,
      has: { 'background-color': 'transparent', 'background-image': 'none' } },
    { why: 'reduced motion: no veil', at: REDUCED, sel: '.mark-forming', has: { animation: 'none' } },
  ],
  'reveal group: the slot collapse is a real transition, reduced motion off': [
    { why: 'both axes ride the one class', sel: '.reveal-group-transition',
      has: { transition: /^max-width var\(--reveal-ms.*, max-height var\(--reveal-ms/ } },
    { why: 'reduced motion: no slide', at: REDUCED, sel: '.reveal-group-transition', has: { transition: 'none' } },
  ],
});
