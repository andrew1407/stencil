// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The chat composer: its action row, the drop cue, the popups
// that cover the panel, and the chat button's working dot.
import { cssContractTests } from '../../helpers/cssContract.js';

const PANEL = 'stencil-chat-panel';
const JUMPS = '.chat-jumps';
const MORE = '.chat-more-menu';
const Z = 'z-index';

cssContractTests({
  'chat composer: the flyout shares the panel\'s action row': [
    { why: 'the panel\'s 34px treatment, shared', sel: '.chat-abtn, .ctx-assist-abtn', has: { width: '34px', height: '34px' } },
    { why: 'no bespoke disabled rule: send inherits the app-wide `button:disabled`, so the two cannot drift',
      match: /ctx-assist-abtn:disabled/, min: 0, absent: true },
    { why: 'the shared disabled palette is what both surfaces use', match: /^\|(?:.*, )?button:disabled(?:,|$)/ },
    { why: 'the gear hosts the dot badge', sel: '.chat-config-btn, .ctx-assist-config', has: { position: 'relative' } },
    { why: 'the action row never wraps', sel: '.ctx-assist-actions', has: { 'flex-wrap': 'nowrap' } },
  ],
  // The drop target is the COMPOSER, cued by an animated icon over it (motion lives in animations.css).
  'chat drop cue: over the composer, animated, under the global overlay': [
    { why: 'a drag over the composer paints a labelled overlay that must not swallow the drop', sel: '.chat-drop-cue',
      has: { position: 'absolute', 'pointer-events': 'none' } },
    { why: 'shown only while the COMPOSER row is the drag target — not the whole panel',
      sel: '.chat-input-wrap.chat-drop-target .chat-drop-cue', has: { display: 'flex' } },
    { why: 'the whole-panel overlay is gone', sel: 'stencil-chat-panel.chat-drop-target::after', absent: true },
    { why: 'the icon bobs', sel: '.chat-drop-cue-icon', has: { animation: /^chat-drop-bob\b/ } },
    { why: 'on its own keyframes', match: /^@keyframes chat-drop-bob\|/ },
    { why: 'and holds still under reduced motion', at: '@media (prefers-reduced-motion: reduce)', sel: '.chat-drop-cue-icon',
      has: { animation: 'none' } },
    { why: 'the drop overlay clears the chat panel, or dragging an image in shows the transcript where the zones belong',
      sel: '#global-drop-overlay', has: { [Z]: '90002' }, cmp: { prop: Z, op: '>', sel: PANEL } },
    { why: 'and steps aside for a left-docked panel', at: '@media (min-width: 681px)',
      sel: 'body:not(.fullscreen-mode):has(stencil-chat-panel.chat-open.chat-dock-left) #global-drop-overlay',
      has: { left: 'calc(var(--chat-size, 340px) + var(--chat-rim, 0px))' } },
  ],
  // The audit of every popup that can cover the chat panel: a new popup has to be added here with a declared level.
  // Body-scoped ones form their own stacking context above the panel; panel-scoped ones compete with the jump pills.
  'chat popups: every one declares a level that clears the pills': [
    { why: '.chat-row-menu (per-message ⋯ / right-click) must clear the panel', sel: '.project-menu, .chat-row-menu',
      cmp: { prop: Z, op: '>', sel: PANEL } },
    { why: '.chat-status-tip (provider tooltip) must clear the panel', sel: '.chat-status-tip', cmp: { prop: Z, op: '>', sel: PANEL } },
    { why: '.chat-thumb-preview (attachment glance) must clear the panel', sel: '.chat-thumb-preview',
      cmp: { prop: Z, op: '>', sel: PANEL } },
    { why: '#app-tooltip (shared instant tooltip) must clear the panel', sel: '#app-tooltip', cmp: { prop: Z, op: '>', sel: PANEL } },
    { why: '.accent-dd-menu.dd-portal (select dropdowns, portaled to body) must clear the panel', sel: '.accent-dd-menu.dd-portal',
      cmp: { prop: Z, op: '>', sel: PANEL } },
    { why: '.chat-more-menu (composer ⋯) must clear the jump pills', sel: MORE, cmp: { prop: Z, op: '>', sel: JUMPS } },
    { why: '.chat-jumps stays below in-panel popups', sel: JUMPS, cmp: { prop: Z, op: '<', sel: MORE } },
    { why: '.chat-drop-cue stays below in-panel popups', sel: '.chat-drop-cue', cmp: { prop: Z, op: '<', sel: MORE } },
    { why: 'ask cards are flow content — no z-index, so they can never join this contest', sel: '.chat-ask', lacks: [Z] },
    { why: 'result cards are flow content', sel: '.chat-results', lacks: [Z] },
    { why: 'attachment chips are flow content', sel: '.chat-attach-chip', lacks: [Z] },
    // The composer's "…" menu is IN-PANEL, popping upward into the pills' corner — so it competes with them directly.
    { why: 'it pops UPWARD out of the composer — which is why it reaches the pills at all', sel: MORE,
      has: { bottom: 'calc(100% + 6px)' } },
    { why: 'its wrap is the positioning context, so the level is scoped to the panel', sel: '.chat-more-wrap',
      has: { position: 'relative' } },
  ],
  'chat button: the working dot is a pseudo-element': [
    { why: 'no unread rule is left in the stylesheet', match: /chat-unread/, min: 0, absent: true },
    { why: 'a pure pseudo-element dot, accent-coloured: the button\'s box never moves', sel: '#chat-btn.chat-working::before',
      has: { position: 'absolute', background: 'var(--accent)' } },
    { why: 'and it inverts on the accent fill', sel: '#chat-btn.active.chat-working::before' },
  ],
});
