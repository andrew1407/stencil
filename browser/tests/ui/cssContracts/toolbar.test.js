// CSS contracts (tests/helpers/cssContract.js): the toolbar's buttons, separators, info line and the incognito frame,
// as rows over the file-blind inventory. Desktop twins: MainWindowTheme.cpp toolFill / toolGhostBox.
import { cssContractTests } from '../../helpers/cssContract.js';

const GHOSTS = '#settings-btn, #visuals-btn, #info-btn, #fullscreen-toggle, #incognito-toggle';
const FILLED = { background: 'var(--accent)', color: 'var(--on-accent)' };
const CHEVRON = '#toggle-coord-panel';

cssContractTests({
  // A Settings-row button that acts on the spot wears the accent FILL; incognito, the one real TOGGLE, stays a ghost.
  'settings row: what a button looks like says what it does': [
    { why: 'the dialog-openers are filled, the glyph in the accent\'s own ink', sel: '#settings-btn, #visuals-btn, #info-btn', has: FILLED },
    { why: 'and so is the theme switch', sel: '#theme-toggle', has: { background: 'var(--accent)' } },
    { why: 'no accent on an idle GLYPH anywhere: that read as everything being on',
      match: /#settings-btn:not\(:disabled\):not\(\.active\)/, min: 0, lacks: [['color', /var\(--accent\)/]] },
    { why: 'fullscreen is filled at rest too: its glyph says which way the click goes', sel: '#fullscreen-toggle', has: FILLED },
    { why: 'incognito\'s resting border is itself !important, so the hover must be',
      sel: '#incognito-toggle:not(.active):not(:disabled):hover', has: { 'border-color': 'var(--accent) !important' } },
    { why: 'the two that ring with an inset shadow take the accent there',
      sel: '#chat-btn:not(.active):not(:disabled):hover, #voice-chat-btn:not(.active):not(:disabled):hover',
      has: { 'box-shadow': 'inset 0 0 0 1px var(--accent)' } },
    { why: 'fit-to-window acts, so it is filled; its ring is an inset shadow, a border would move the row', sel: '#zoom-fit',
      has: { background: 'var(--accent)', 'box-shadow': 'inset 0 0 0 1px var(--accent)' } },
  ],
  // The 1px border is why the padding is 7/11, not the borderless 8/12: 16 + 14 + 2 = 32, 16 + 22 + 2 = 40.
  'icon box: the ghost buttons box to the same 40x32 as the other icon buttons': [
    { why: 'with its 1px border that is the 40x32 box', sel: GHOSTS, has: { padding: '7px 11px' } },
    { why: 'the theme toggle agrees with the ghosts', sel: '#theme-toggle', same: { sel: GHOSTS, props: ['padding'] } },
  ],
  // The box comes from the RULE, not font metrics: a 16px glyph in a line box gave a 30x22 pill open, a 28x28 square shut.
  'points-panel chevron: one centred square in both states': [
    { why: 'laid out as a centred flex box with no padding', sel: CHEVRON,
      has: { display: 'flex', 'align-items': 'center', 'justify-content': 'center', padding: '0', 'line-height': '1' } },
    { why: 'an explicit square box, not one whose height follows the font', sel: CHEVRON, has: { width: '28px', height: '28px' } },
    { why: 'a folded-state rule must not re-open the box', match: /^\|\.coordinates-panel\.coord-collapsed #toggle-coord-panel$/,
      min: 0, lacks: ['width', 'height', 'padding', 'font-size', 'display'] },
  ],
  'floating chat: it animates from the toolbar icon': [
    { why: 'float open flies out of the icon', sel: 'stencil-chat-panel.chat-open.chat-dock-float', has: { animation: /modalFromIcon/ } },
    { why: 'float close shrinks back into it', sel: 'stencil-chat-panel.chat-open.chat-closing.chat-dock-float',
      has: { animation: /modalToIcon/ } },
  ],
  // Marking a wrapped section must not move the wrap it is deciding, or the answer oscillates.
  'separators: the hairline is painted out of flow': [
    { why: 'out of flow', sel: '.ctrl-section + .ctrl-section::before', has: { position: 'absolute' } },
    { why: 'a wrapped section drops it', sel: '.ctrl-section.ctrl-sep-wrapped::before', has: { content: 'none' } },
    { why: 'no separator element is styled', match: /^\|\.ctrl-sep$/, min: 0, absent: true },
  ],
  'info line: the size line folds away, the incognito tag reads like the bubble line': [
    { why: 'the size line folds away with the rows it belongs to', sel: 'body.controls-collapsed .info',
      has: { height: '0', visibility: 'hidden' } },
    { why: 'the glyph sits on the words, in the accent (currentColor)', sel: '.info-incognito',
      has: { display: 'inline-flex', gap: '5px', color: 'var(--accent)' } },
    { why: 'the divider is muted and unselectable', sel: '.info-divider', has: { color: 'var(--text-muted)', 'user-select': 'none' } },
    { why: 'the bubble\'s line lays out the same way', sel: '.hints-incognito', has: { display: 'flex', gap: '5px' } },
  ],
  // Sticky and sized in pixels from the viewport's own box (js/ui/panel/mainContent.js publishes --vp-w/--vp-h).
  'incognito frame: it traces the canvas VIEWPORT, not the picture': [
    { why: 'sticky: the viewport edge stays put however far the picture scrolls; a percentage would track the image',
      sel: '.incognito-frame', has: { position: 'sticky', top: '0', left: '0', width: 'var(--vp-w, 100%)',
        height: 'var(--vp-h, 100%)', 'margin-bottom': 'calc(-1 * var(--vp-h, 0px))', 'pointer-events': 'none' } },
    { why: 'the empty-state stretch is obsolete now the frame owns the viewport',
      match: /body\.incognito-mode\.canvas-empty \.canvas-container/, min: 0, absent: true },
    { why: 'the container still shrink-wraps the canvas: a flex item with no width of its own', sel: '.canvas-container',
      has: { flex: 'none' }, lacks: [/width/] },
  ],
});
