// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The chrome the markup suites build: the status row, the
// points-table ring, the row menus, Deselect, and the listening mic.
import { cssContractTests } from '../../helpers/cssContract.js';

cssContractTests({
  // The status row is the same box with the incognito tag and without it. A FLEX row is what guarantees it: measured,
  // an inline tag with vertical-align:middle still stretched the line box by ~1.4px however tightly its height was pinned.
  'status row: one box with the incognito tag and without it': [
    { why: 'the row is not a line box', sel: '.info', has: { display: 'flex', 'align-items': 'center' } },
    { why: 'a floor so the empty and tagged states agree: 27 + 2×10 padding is the desktop\'s 47px bar', sel: '.info',
      has: { 'line-height': '27px', 'min-height': '27px' } },
    { why: 'no second line to grow onto at a narrow width', sel: '.info', has: { 'white-space': 'nowrap', overflow: 'hidden' } },
    { why: 'the tag is locked to that same height rather than stretching it, and never grows or shrinks as a flex item',
      sel: '.info-incognito', has: { 'line-height': '27px', height: '27px', flex: '0 0 auto' } },
    { why: 'the divider never grows or shrinks either', sel: '.info-divider', has: { flex: '0 0 auto' } },
    { why: 'the glyph is a block: no inline baseline/descender space, the pixel-or-two that moved the canvas on the desktop',
      sel: '.info-incognito .ic', has: { display: 'block', flex: '0 0 auto' } },
    { why: 'incognito must not resize the canvas to make room: the frame is an overlay',
      match: /\|[^|]*body\.incognito-mode[^|]*\.canvas-(viewport|container)/, min: 0,
      lacks: [/height|width|margin|padding/], values: /\b(height|width|margin|padding)\b/ },
  ],
  // An outline paints outside the border box, where the sticky column header covers it, so the points-row ring is
  // inset by its own width — as the desktop's delegate does.
  'points table: the row ring drawn inside the row': [
    ...['row-highlighted', 'row-focused'].map((cls) => ({
      why: `${cls} still rings the row, and draws that ring inside it`, sel: `.coordinates-table tbody tr.${cls}`,
      has: { outline: /^2px solid/, 'outline-offset': '-2px' } })),
    { why: 'the header really is the thing that would cover it, so the rule earns its keep',
      sel: '.coordinates-table thead th', has: { position: 'sticky' } },
  ],
  // The project-row "…" menu is content-sized, with a smaller floor for short menus and a cap so a long label cannot
  // run away; Deselect wears the bar's own amber token.
  'row menus and Deselect: content-sized, and the bar\'s own token': [
    { why: 'the menu hugs its widest row, and a long label is capped rather than unbounded', sel: '.project-menu, .chat-row-menu',
      has: { width: 'max-content', 'max-width': /^min\(/ } },
    { why: 'the floor must not exceed what the items need', sel: '.project-menu, .chat-row-menu',
      cmp: { prop: 'min-width', op: '<=', value: 150 } },
    { why: 'the same token its sibling buttons use, and no hardcoded orange left', sel: '.deselect-btn',
      has: { background: /var\(--bg-sel-btn\)/ }, values: /#e67e22/i },
  ],
  // A listening mic uncovers its ray ring: no overflow clip, isolated stacking, level-sized. The glass sweep's pseudo
  // becomes the tile's halo: the logo's breathing glow, alive at silence and widened by the voice, spelled to outrank
  // layout.css's hover sweep. The ring itself is no longer CSS — it rides the dust canvas (voiceDust.test.js).
  'listening mic: the halo, and no CSS ring': [
    { why: 'no overflow clip, isolated stacking',
      sel: '#voice-chat-btn.active, .chat-abtn.chat-voice-listening, .ctx-assist-abtn.chat-voice-listening',
      has: { overflow: 'visible', isolation: 'isolate' } },
    { why: 'the halo grows with the voice, and breathes',
      sel: '#voice-chat-btn.active::after, .btn-icon.chat-abtn.chat-voice-on.chat-voice-listening::after, '
        + '.btn-icon.ctx-assist-abtn.chat-voice-on.chat-voice-listening::after',
      has: { content: '""', 'box-shadow': /^0 0 calc\(7px \+ 14px \* var\(--voice-level, 0\)\)/, animation: /^micHaloPulse/ } },
    { why: 'the halo breathes from .55 to full', at: '@keyframes micHaloPulse', sel: '0%, 100%', has: { opacity: '0.55' } },
    { why: 'the halo breathes from .55 to full', at: '@keyframes micHaloPulse', sel: '50%', has: { opacity: '1' } },
    { why: 'the mic tiles wear no browser focus ring over it', match: /^\|#voice-chat-btn:focus, #voice-chat-btn:focus-visible,/,
      has: { outline: 'none' } },
    { why: 'no CSS ring on the toolbar mic', match: /#voice-chat-btn(\.active)?::before/, min: 0, absent: true },
    { why: 'no CSS ring on the composer mics', match: /chat-voice-(on|listening)::before/, min: 0, absent: true },
    { why: 'the old ray shimmer is gone', match: /micRaysShimmer/, min: 0, absent: true },
    { why: 'the old ray shimmer is gone', match: /./, values: /micRaysShimmer/ },
    { why: 'activating the microphone never latches the logo shine: no voice rule targets the logo', match: /voice-live/,
      min: 0, absent: true },
    { why: '…nor names it', match: /./, values: /voice-live/ },
  ],
});
