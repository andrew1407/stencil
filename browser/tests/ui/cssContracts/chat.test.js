// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The chat transcript's reveal, its row menu and the context menu's assistant.
import { cssContractTests } from '../../helpers/cssContract.js';

cssContractTests({
  // The transcript's smooth fade (js/ui/motion.js): one linear layer for text rows, the grain for the rest, and the
  // mask reaches the "…" trigger a row paints BESIDE its box — clipped to the box it is invisible and un-hittable.
  'chat reveal: the smooth mask on text rows, the grain elsewhere, never clipped to the box': [
    { why: 'text rows take one linear layer, stretched past the box', sel: '.reveal-item.reveal-smooth.reveal-masked',
      has: { 'mask-size': '300% 100%', 'mask-clip': 'no-clip' }, lacks: [/mask-composite/], values: /radial-gradient/ },
    { why: 'everything else keeps the grain; both spellings reach past the box, the wipe centred and top-anchored',
      sel: '.reveal-item.reveal-masked',
      has: { 'mask-image': /radial-gradient/, 'mask-clip': 'no-clip', '-webkit-mask-clip': 'no-clip',
        'mask-size': '4px 4px, 7px 7px, 11px 11px, 300% 100%', '-webkit-mask-size': '4px 4px, 7px 7px, 11px 11px, 300% 100%',
        'mask-position': '0 0, 2px 3px, 5px 1px, center top', '-webkit-mask-position': '0 0, 2px 3px, 5px 1px, center top' } },
    { why: 'a row that cannot place its trigger hides it outright', sel: '.chat-msg.reveal-no-trigger .chat-row-menu-btn',
      has: { display: 'none' } },
    { why: 'the trigger rides the visible slice plus the jump-pill lift, at the size the geometry assumes',
      sel: '.chat-row-menu-btn',
      has: { bottom: 'calc(var(--visible-bottom, 0px) + var(--row-menu-lift, 0px))', width: '21px', height: '21px' } },
    { why: 'hovering the ROW reveals the trigger', at: '@media (hover: hover)', sel: ':root:root .chat-msg:hover .chat-row-menu-btn',
      has: { opacity: '.7' } },
    { why: 'only the hovered trigger itself goes fully opaque', at: '@media (hover: hover)',
      sel: ':root:root .chat-msg:hover .chat-row-menu-btn:hover', has: { opacity: '1' } },
  ],
  // The chat row menu (chat/row/): aliased onto the projects row menu so the two can never drift, hugging its content,
  // its "…" trigger a hover-gated absolute chip, and the app's popup tier. Two guarantees, because one number in a
  // stylesheet is not a fix: an open menu STACKS above the jump pills, and the pills stand down while a menu is open.
  'chat row menu: the projects menu\'s chrome, hugging its content, on the app popup tier': [
    { why: 'one floating-menu block, themed: the background follows the face', sel: '.project-menu, .chat-row-menu',
      has: { background: 'var(--bg-container)' } },
    { why: 'the chat menu sheds the shared floor AFTER the aliased rule (projects keep it)', sel: '.chat-row-menu',
      has: { 'min-width': '0' }, after: '.project-menu, .chat-row-menu' },
    { why: 'one item treatment, in the theme\'s text', sel: '.project-menu-item, .chat-row-menu-item', has: { color: 'var(--text-main)' } },
    { why: 'the same hover accent', sel: '.project-menu-item:hover, .chat-row-menu-item:hover', has: { background: 'var(--accent)' } },
    { why: 'tighter items, chat only', sel: '.chat-row-menu-item', has: { padding: '7px 9px' } },
    { why: 'a placement class per side', sel: '.chat-row-menu-btn-left', has: { left: /\S/ } },
    { why: 'a placement class per side', sel: '.chat-row-menu-btn-right', has: { right: /\S/ } },
    { why: 'touch surfaces never see the hover trigger', at: '@media (hover: hover)', sel: ':root:root .chat-msg:hover .chat-row-menu-btn' },
    { why: 'the trigger anchors without moving the bubble; message text is selectable, WebKit included (the ctx flyout sits in a user-select:none ancestor)',
      sel: '.chat-msg', has: { position: 'relative', 'user-select': 'text', '-webkit-user-select': 'text' } },
    { why: 'the trigger floats beside the bubble and is never part of a text selection', sel: '.chat-row-menu-btn',
      has: { position: 'absolute', 'user-select': 'none' } },
    { why: 'the same tier as the tooltip', sel: '.project-menu, .chat-row-menu', cmp: { prop: 'z-index', op: '=', sel: '#app-tooltip' } },
    { why: 'the same tier as the confirm dialog', sel: '.project-menu, .chat-row-menu',
      cmp: { prop: 'z-index', op: '=', sel: '#confirm-modal-overlay.modal-open' } },
    { why: 'above every fullscreen panel (10000-10002)', sel: '.project-menu, .chat-row-menu', cmp: { prop: 'z-index', op: '>', value: 10002 } },
    { why: 'the pills are scoped inside the panel, so the panel is the ceiling', sel: 'stencil-chat-panel',
      cmp: { prop: 'z-index', op: '>', sel: '.chat-jumps' } },
    { why: 'fullscreen chrome is lower still, so the menu wins there too', match: /./,
      cmp: { prop: 'z-index', op: '<', sel: '.project-menu, .chat-row-menu', plus: 8, only: /^100\d\d$/ } },
  ],
  // The context menu's assistant section: a tall chat window sized for the menu, theme variables only, and the
  // flyout composer on the panel's own slider handle.
  'context-menu assistant: a tall themed chat window, and the panel\'s composer handle': [
    { why: 'chat text is selectable in the user-select:none menu, never wider than the viewport, a tall column',
      sel: '.ctx-assist', has: { 'user-select': 'text', 'max-width': 'calc(100vw - 40px)', height: 'min(72vh, 600px)',
        display: 'flex', 'flex-direction': 'column' } },
    { why: 'the transcript takes what the composer leaves, 300px up to ~60vh, then scrolls in place, never chaining',
      sel: '.ctx-assist-transcript', has: { flex: '1 1 0', 'min-height': '300px', 'max-height': 'min(60vh, 520px)',
        'overflow-y': 'auto', 'overscroll-behavior': 'contain' } },
    { why: 'theme variables only: light and dark both follow the menu', match: /^\|(?:\.ctx-assist\b|#ctx-assist)/,
      values: /#[0-9a-f]{6}/i },
    { why: 'the section paints from the theme', sel: '#ctx-assist-input',
      has: { 'background-color': 'var(--input-bg)', border: '1px solid var(--border-main)' } },
    { why: 'focus wears the accent', sel: '#ctx-assist-input:focus', has: { 'border-color': 'var(--accent)' } },
    { why: 'no native grip, a two-row floor, and a px cap: a percentage resolves against the content-sized row',
      sel: '#ctx-assist-input', has: { resize: 'none', 'min-height': '44px', 'max-height': '200px' } },
    { why: 'the flyout sizer shares the panel\'s pill affordance', sel: '.chat-input-sizer::before, .ctx-assist-sizer::before',
      has: { content: "''" } },
    { why: 'and its hover/drag accent',
      sel: '.chat-input-sizer.dragging::before, .ctx-assist-sizer.dragging::before, .ctx-assist-sizer:hover::before, stencil-chat-panel:not(.chat-gesturing) .chat-input-sizer:hover::before',
      has: { background: 'var(--accent)' } },
  ],
});
