// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The control tooltip (js/ui/tip/controlTooltip.js): its sand,
// its motion, its keycaps and its content markup.
import { cssContractTests } from '../../helpers/cssContract.js';

const TIP = '#app-tooltip';
const REDUCED = '@media (prefers-reduced-motion: reduce)';
const STOP = String.raw`#000 max\(0%, calc\(120% - var\(--dissolve\) \* `;
// Exactly three dot grids, each solid at --dissolve 0 (120% of the half-diagonal is 0.85 of the cell, well past the
// 0.707 that covers it) — a tooltip you cannot read is not decoration.
const THREE_SOLID = new RegExp(String.raw`^(?:(?:(?!radial-gradient)[^])*radial-gradient\(circle at 50% 50%, ${STOP}\d+%\)\)){3}(?![^]*radial-gradient)`);
// Each grid dies at a different rate, so they thin out in sequence, not together.
const DISTINCT_RATES = new RegExp(String.raw`${STOP}(\d+)%[^]*${STOP}(?!\1%)(\d+)%[^]*${STOP}(?!\1%|\2%)\d+%`);

cssContractTests({
  // It forms from sand and disperses again on a TRANSITION: keyframes restart mid-flight across a control sweep.
  'tooltip motion: sand before it is a box, on a transition': [
    { why: 'hidden at rest, fully grained, offset toward the cursor so the grain gathers out of it', sel: TIP,
      has: { opacity: '0', '--dissolve': '1', transform: 'translate(3px, 6px) scale(0.96)' } },
    { why: 'all three transition — the grain included', sel: TIP,
      has: { transition: /^opacity \d+ms .*, transform \d+ms.*, --dissolve \d+ms/ } },
    { why: 'no keyframes — a sweep across many controls would restart one mid-flight', sel: TIP, lacks: ['animation'] },
    { why: '`.visible` is the whole of the shown state, so removing it plays the exit', sel: `${TIP}.visible`,
      has: { opacity: '1', transform: 'none', '--dissolve': '0' } },
    { why: 'the tooltip grows away from the cursor it is anchored to', sel: TIP, has: { 'transform-origin': 'top left' } },
  ],
  // Re-pointed many times a second, a mote layer would be stranded a frame later: the tip wears the sand as a MASK.
  'tooltip sand: the app\'s own grain, three coprime dot grids, unioned': [
    { why: 'three grids, solid when settled, in both mask spellings', sel: TIP,
      has: { 'mask-image': THREE_SOLID, '-webkit-mask-image': THREE_SOLID } },
    { why: 'three distinct death rates', sel: TIP, has: { 'mask-image': DISTINCT_RATES, '-webkit-mask-image': DISTINCT_RATES } },
    { why: 'coprime cells, like the row grain, at three phases so no lattice forms; UNION — an intersect would punch holes',
      sel: TIP, has: { 'mask-size': '4px 4px, 7px 7px, 11px 11px', 'mask-position': '0 0, 2px 3px, 5px 1px', 'mask-composite': 'add' } },
    { why: 'the flat-text fallback is gone — the tooltip is real markup now', sel: TIP, lacks: [['white-space', /pre-line/]] },
  ],
  'tooltip keycaps: one brief shake, and reduced motion': [
    { why: 'the keycap shake is one brief pass', sel: '.tip-key.key-shake', has: { animation: /^keycapShake 0\.32s [^;]*both$/ },
      values: /infinite|alternate/ },
    { why: 'the cap shakes and nothing else: no repaint, so it reads as the same key throughout', sel: '.tip-key.key-shake',
      lacks: [/color|background/] },
    { why: 'it starts and ends put', at: '@keyframes keycapShake', sel: '0%, 100%', has: { transform: 'none' } },
    { why: 'reduced motion: the tooltip lands in its end state at once, the grain off outright, not merely settled',
      at: REDUCED, sel: TIP, has: { transition: 'none', transform: 'none', '--dissolve': '0', 'mask-image': 'none' } },
    { why: 'and the cap answers without moving', at: REDUCED, sel: '.tip-key.key-shake', has: { animation: 'none' } },
  ],
  'tooltip content: every block of the content model is styled': [
    ...['.tip-head', '.tip-title', '.tip-keys', '.tip-key', '.tip-plus', '.tip-rows', '.tip-term', '.tip-desc',
      '.tip-bullets', '.tip-hint', '.tip-note'].map((sel) => ({ why: `${sel} is styled`, sel })),
    { why: 'a STATUS_MARK line is a status: bold and gold', sel: '.tip-status',
      has: { color: /^var\(--remote-gold/, 'font-weight': '700' } },
  ],
});
