// CSS contracts (tests/helpers/cssContract.js): the theme swap's wipe (js/ui/motion.js drives the clip), as rows
// over the file-blind inventory.
import { cssContractTests } from '../../helpers/cssContract.js';

const SWAPPING = 'html.theme-swapping, html.theme-swapping *, html.theme-swapping *::before, html.theme-swapping *::after';

cssContractTests({
  'theme swap: the wipe is declarative, and the fallback transitions colours': [
    { why: 'the OLD snapshot keeps no default animation', sel: '::view-transition-old(root)', has: { 'z-index': '0', animation: 'none' } },
    // swapEase (js/ui/motion.js) walks this curve: the JS and the declared reveal share one set of control points.
    { why: 'the reveal is a CSS animation, on the curve swapEase walks', sel: '::view-transition-new(root)',
      has: { animation: /^themeSwapReveal var\(--swap-ms, 280ms\) cubic-bezier\(0\.4, 0\.25, 0\.95, 1\)/ } },
    { why: 'collapsing from the ragged start, a circle only as fallback', at: '@keyframes themeSwapReveal', sel: 'from',
      has: { 'clip-path': /^var\(--swap-clip-from, circle\(0%/ } },
    { why: 'growing to the ragged ring motion.js supplies', at: '@keyframes themeSwapReveal', sel: 'to',
      has: { 'clip-path': /^var\(--swap-clip-to, circle\(var\(--swap-r/ } },
    { why: 'every colour consumer eases, not just the body', sel: SWAPPING,
      has: { transition: /(^|, )background-color 0\.45s.*(^|, )color 0\.45s.*(^|, )border-color 0\.45s/ } },
  ],
});
