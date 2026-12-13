// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The logo's accent menu and the anchored menu motion.
import { cssContractTests } from '../../helpers/cssContract.js';

const REDUCED = '@media (prefers-reduced-motion: reduce)';
const ENTRANCE = 'menuFromAnchor 0.26s cubic-bezier(0.22, 0.61, 0.36, 1) both';

cssContractTests({
  // The logo loop keys on the .logo-hover latch: a :hover-gated animation is cancelled by the accent view transition.
  'logo accent menu: the loop rides the latch, the menu grows out of its control and back into it': [
    { why: 'the pulse is keyed on .logo-hover', sel: '.app-logo-wrap.logo-hover .app-logo', has: { animation: /^logoPulse\b/ } },
    { why: 'the rays ride the same latch', sel: '.app-logo-wrap.logo-hover::before' },
    { why: 'no :hover-gated animation on the logo remains', sel: '.app-logo:hover', lacks: [/^animation/] },
    { why: 'it starts as a speck at the mark, fully opaque while still small: you watch it grow, not fade',
      at: '@keyframes menuFromAnchor', sel: '0%', has: { opacity: '0', transform: /scale\(0\.05\)/ } },
    { why: 'full opacity at 8%', at: '@keyframes menuFromAnchor', sel: '8%', has: { opacity: '1' } },
    { why: 'the exit is the reverse, back into it', at: '@keyframes menuToAnchor', sel: '100%', has: { transform: /scale\(0\.05\)/ } },
    { why: 'the shrink stays visible before the fade takes over', at: '@keyframes menuToAnchor', sel: '60%', has: { opacity: '0.85' } },
    { why: 'the shared copy scales out of its trigger\'s corner', sel: '.accent-dd-menu', has: { 'transform-origin': 'right top' } },
    { why: 'the left-aligned copies scale out of theirs (a centred origin read as no motion)',
      sel: '.logo-accent-menu, .cs-dd .accent-dd-menu', has: { 'transform-origin': 'left top' } },
    { why: 'entrance: the modals\' unhurried easing, the zoom presets too',
      sel: '.accent-dd-menu:not([hidden]), .zoom-menu.dd-portal:not([hidden])', has: { animation: ENTRANCE } },
    { why: 'exit: the reverse, on the pop-outs\' easing', sel: '.logo-accent-menu.dd-closing', has: { animation: /^menuToAnchor 0\.18s ease\b/ } },
    { why: 'reduced motion neutralises entrance and exit alike (toolbar.js then hides it outright), the zoom presets too',
      at: REDUCED, sel: '.accent-dd-menu:not([hidden]), .logo-accent-menu.dd-closing, .zoom-menu.dd-portal:not([hidden])',
      has: { animation: 'none' } },
    { why: 'the shared 280px cap is lifted for the logo menu (toolbar.js re-caps per open), or the presets scroll in a tall window',
      sel: '.logo-accent-menu', has: { 'max-height': 'none' } },
  ],
  // The context menu and the chat row menu pop out of the click point on the shared menuPop keyframe.
  'context menu: the pop, the keyboard row, the dust and the plain items': [
    { why: 'the pop scales up from the origin', at: '@keyframes menuPop', sel: '0%', has: { opacity: '0', transform: 'scale(0.05)' } },
    { why: 'opaque by 8%', at: '@keyframes menuPop', sel: '8%', has: { opacity: '1' } },
    { why: 'and settles in place', at: '@keyframes menuPop', sel: '100%', has: { opacity: '1', transform: 'none' } },
    { why: 'the chat row menu plays the shared pop', sel: '.chat-row-menu',
      has: { animation: 'menuPop 0.26s cubic-bezier(0.22, 0.61, 0.36, 1)' } },
    { why: 'the pop is still there, and still not `both`-filled: the entry settles before a flyout is placed',
      sel: '#ctx-menu.ctx-open', has: { animation: /^menuPop\b/ }, lacks: [['animation', /\bboth\b/]] },
    { why: 'both menus opt out under prefers-reduced-motion', at: REDUCED, sel: '#ctx-menu.ctx-open, .chat-row-menu',
      has: { animation: 'none' } },
    { why: 'the keyboard row wears the hover look', sel: '.ctx-item:hover, .ctx-item.ctx-open-sub, .ctx-item.ctx-kb',
      has: { background: 'var(--bg-coord-hover)' } },
    { why: 'and plays the hover motion: icon', match: /\.ctx-item:not\(\.is-loading\):not\(\.swapping\):not\(\[id\^="toggle-"\]\)\.ctx-kb > :is\(\.ctx-icon, \.ctx-check\)/,
      has: { '--ic-on': '1' } },
    { why: 'the row nudge', sel: '.ctx-item:hover, .ctx-item.ctx-kb', has: { 'padding-left': '17px', 'padding-right': '11px' } },
    { why: 'the keycap shake', match: /^\|(?:.*, )?\.ctx-item\.ctx-kb > \.ctx-hotkey \.tip-key(?:,|$)/, has: { animation: /^keycapShake\b/ } },
    // The pop the dust replaces set a transform, which would make the menu the containing block for its fixed flyouts.
    { why: 'surfaceForm animates opacity alone', match: /^@keyframes surfaceForm\|/, min: 2, has: { opacity: /./ }, lacks: ['transform'] },
    { why: 'the forming class plays it', sel: '.dust-driven.surface-forming', has: { animation: /^surfaceForm / } },
    { why: 'plain mode drops the assistant\'s caret', sel: '.ctx-assist-plain .ctx-arrow', has: { display: 'none' } },
    { why: 'and hard-blocks its flyout', sel: '.ctx-assist-plain > .ctx-sub', has: { display: 'none !important' } },
    { why: 'the script item\'s flyout is blocked in plain mode too', sel: '.ctx-script-plain > .ctx-sub', has: { display: 'none !important' } },
    { why: 'a tall editor box, scaled to the viewport; the menu is user-select:none, code is not', sel: '.ctx-script',
      has: { height: /^min\(\d+vh, \d+px\)$/, 'user-select': 'text' } },
    { why: 'the editor takes what is left over', sel: '#ctx-script-wrap', has: { flex: '1 1 0' } },
  ],
});
