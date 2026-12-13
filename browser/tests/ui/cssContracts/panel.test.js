// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The coordinate panel's fold, its drag handles, the selection
// panel and the global active light.
import { cssContractTests } from '../../helpers/cssContract.js';
import { PANEL_CLOCK_VARS } from '../../../js/ui/panel/coordFold.js';

const WIDE = '@media (min-width: 961px)';
const CARD = ':is(#coord-panel, .coordinates-panel)';

cssContractTests({
  // js/ui/panel/coordFold.js (tests/ui/panel/coordFold.test.js): the id outranks any skin's card; the open card's look stands
  // pinned under the picture, so nothing pops after.
  'coordinate panel fold: the veil, the stand-in card, the chevron': [
    { why: 'the veiled panel goes see-through, and keeps the slide its rail takes', at: WIDE, sel: `${CARD}.coord-veiled`,
      has: { background: 'transparent !important' }, lacks: ['transition'] },
    { why: 'the stand-in card stands where the open card stood, in its look', at: WIDE, sel: `${CARD}.coord-veiled::before`,
      has: { left: /^var\(--pin-card-left\)/, background: 'var(--veil-background)' } },
    { why: 'under the copy the card drops its border', at: WIDE, sel: `${CARD}.coord-under-copy`,
      has: { 'border-color': 'transparent !important' } },
    { why: 'the fold curve, as panelSlideEase', sel: ':root', has: { '--fold-ease': 'cubic-bezier(0.39, 0.575, 0.565, 1)' } },
    { why: 'the opening picture is taken with transitions off: the chevron is photographed turned, not mid-spin',
      match: /\.coordinates-panel\.fold-instant #toggle-coord-panel \.ic\b/, has: { transition: 'none !important' } },
    { why: 'as the desktop\'s: the folded chevron keeps its square', match: /coord-collapsed #toggle-coord-panel$/, min: 0,
      lacks: [['border', /^none/]] },
    { why: 'its keyboard ring drawn inside its edge, which the narrow rail cannot clip', sel: '#toggle-coord-panel:focus-visible',
      has: { 'outline-offset': '-2px' } },
    { why: 'leaving, a grain shows at full strength as it goes: no ramp over a picture already fading (user report)',
      sel: '.disintegrate-host.dust-leaving.dust-over-picture', has: { animation: 'none' } },
    { why: 'forming over a picture, the cloud holds then fades', at: '@keyframes dustHostSettle', sel: '0%, 55%', has: { opacity: '1' } },
    { why: 'and is gone by 80%', at: '@keyframes dustHostSettle', sel: '80%, 100%', has: { opacity: '0' } },
    { why: 'the panel clocks are motion.json PANEL_*, set on the panel by coordFold.js: CSS never gives one a value',
      match: /./, lacks: Object.keys(PANEL_CLOCK_VARS) },
  ],
  // Both drag handles must kill .coordinates-panel's width transition: an easing curve between the pointer and the panel
  // edge reads as lag, not polish (tests/ui/bindings/panelResizer.test.js keeps the hooks' markup).
  'panel drag handles: the width never eases under a drag': [
    { why: 'the suppression rule names both handles: the in-flow .panel-resizer and the fullscreen #fs-panel-resizer',
      match: /^\|(?=.*\.panel-resizer\.dragging)(?=.*#fs-panel-resizer\.dragging)[^,]*\.coordinates-panel/, has: { transition: 'none' } },
  ],
  'selection panel and the active light': [
    { why: 'the old plain fadeIn stays as the reduced-motion / dust-declined fallback: settleSurface() never adds '
      + 'SURFACE_DRIVEN_CLASS, so without it a bar whose dust declined would snap in', sel: '#selection-panel',
      has: { animation: 'fadeIn 0.15s ease' } },
    { why: 'the global active rule is untouched (tests/ui/panel/drawToggle.test.js): a fixed green ground, so white whatever the accent',
      sel: 'button.active', has: { background: 'var(--success)', color: '#fff' } },
  ],
});
