// CSS contracts (tests/helpers/cssContract.js): the header mark's hover and the logo stage's cursor, as rows over the
// file-blind inventory. The mark loops under every motion mode, "none" included; only webcore stills it.
import { cssContractTests } from '../../helpers/cssContract.js';

const NONE = ':root[data-motion="none"] .app-logo-wrap.logo-hover';
const WEBCORE = ':root[data-skin="webcore"]';
const AIM = 'body:not(.canvas-empty):not(.canvas-readonly) canvas';

cssContractTests({
  'logo hover: motion "none" keeps the loop, the webcore skin stills it to a grow and a glow': [
    { why: 'the pulse runs at its own beat under motion "none"', sel: `${NONE} .app-logo`,
      has: { 'animation-duration': '1.2s !important', 'animation-iteration-count': 'infinite !important' } },
    { why: 'and so do the rays', sel: `${NONE}::before`,
      has: { 'animation-duration': '8s, 1.2s !important', 'animation-iteration-count': 'infinite !important' } },
    { why: 'webcore: no loop, a small grow, an accent glow', sel: `${WEBCORE} .app-logo-wrap.logo-hover .app-logo`,
      has: { animation: 'none !important', transform: 'scale(1.08) !important', filter: /^drop-shadow\([^;]*var\(--accent\)/ } },
    { why: 'webcore: no rays', sel: `${WEBCORE} .app-logo-wrap::before`, has: { content: 'none' } },
    { why: 'webcore stills the resting mark\'s filter', sel: `${WEBCORE} .app-logo-wrap:not(.logo-hover) .app-logo, ${WEBCORE} .draw-mode-icon, ${WEBCORE} .ic`,
      has: { filter: 'none !important' } },
    { why: 'a webcore filter stop on the bare mark would block the hover glow: it must name the resting mark only',
      match: /\|(?:[^|]*, )?:root\[data-skin="webcore"\] (?!\.app-logo-wrap:not\(\.logo-hover\) )[^,]*\.app-logo(?:,|$)/, min: 0,
      lacks: [['filter', /none !important/]] },
  ],
  'logo stage: its canvas takes the stage\'s hand, not the editor\'s crosshair': [
    { why: 'the editor\'s crosshair the stage must beat', sel: AIM, has: { cursor: 'crosshair' } },
    { why: 'the stage canvas inherits the stage\'s hand at the crosshair\'s own specificity',
      sel: `.logo-stage canvas, body:not(.canvas-empty):not(.canvas-readonly) .logo-stage canvas`, has: { cursor: 'inherit' }, after: AIM },
  ],
});
