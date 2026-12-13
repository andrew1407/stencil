// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The chat transcript's entries: the arrival veil, the reveal
// feathers, the motion settle, attachments and reply pictures.
import { cssContractTests } from '../../helpers/cssContract.js';

// A selector list holding `sel` as one of its members, whatever else shares the rule.
const member = (sel) => new RegExp(`^\\|(?:.*, )?${sel.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}(?:,|$)`);
const VEILED = { opacity: '0 !important', animation: 'none !important', transition: 'none !important' };

cssContractTests({
  // The arrival cloud (js/ui/motion.js): a veil, not a keyframed fade, so the animation can never play over an
  // already-visible message (the reported bug). Opacity only, never display/height: the transcript grows and
  // scrolls to the entry exactly as it always did.
  'chat arrival: the entry is veiled under its own dust, never faded up': [
    { why: 'an arriving entry is VEILED; the dust is a photograph of where it IS, so nothing may move under it',
      match: member('.chat-transcript > .chat-entering'), has: VEILED, lacks: [['display', /none/], ['height', /^0/]] },
    { why: 'the flyout transcript too', match: member('.ctx-assist-transcript > .chat-entering'), has: VEILED },
    { why: 'no fade-up keyframes survive: keeping them would re-introduce exactly the bug', match: /chatCardEnter/,
      min: 0, absent: true },
    { why: 'and nothing plays them', match: /./, values: /chatCardEnter/ },
  ],
  // The mask wipe reads the feathers the reveal observer publishes; a hard-coded 10% either side faded edges
  // nothing was cutting.
  'chat reveal feathers: the mask takes its widths as vars': [
    { why: 'both spellings of the mask (the -webkit- one included) take the widths as vars', sel: '.reveal-item.reveal-masked',
      has: { 'mask-image': /calc\(var\(--vis-start, 0%\) \+ var\(--fade-in, 10%\)\)[^]*calc\(var\(--vis-end, 100%\) - var\(--fade-out, 10%\)\)/,
        '-webkit-mask-image': /calc\(var\(--vis-start, 0%\) \+ var\(--fade-in, 10%\)\)[^]*calc\(var\(--vis-end, 100%\) - var\(--fade-out, 10%\)\)/ },
      values: /[+-] 10%\)/ },
    { why: 'the entering state softens both ways', sel: '.reveal-item', has: { '--fade-in': '10%', '--fade-out': '10%' } },
  ],
  'chat motion settle: never stills a move\'s own dust': [
    { why: 'the panel stood whole while its motes still flew: the settle skips a forming or leaving surface',
      match: /chat-motion-settled(?=.*:not\([^)]*\.surface-forming)(?=.*:not\([^)]*\.surface-leaving)/ },
  ],
  'chat attachments: the user\'s side, the glance preview, the reply pictures': [
    { why: 'the aux row is gone: neither does the stylesheet know it', match: /chat-aux/, min: 0, absent: true },
    { why: 'the strip sits on the user\'s side — assistant-side would read as the model\'s', sel: '.chat-attached',
      has: { 'align-self': 'flex-end' } },
    { why: 'the strip\'s thumbs crop, never squash', sel: '.chat-attached-thumb', has: { 'object-fit': 'cover' } },
    { why: 'the composer\'s queued picture crops', sel: '.chat-attach-thumb', has: { 'object-fit': 'cover' } },
    { why: 'the ellipsised name keeps the full one on the tooltip', sel: '.chat-attach-name', has: { 'text-overflow': 'ellipsis' } },
    { why: 'the hover glance floats, and must not steal its own hover', sel: '.chat-thumb-preview',
      has: { position: 'fixed', 'pointer-events': 'none' } },
    { why: 'a GLANCE, not a lightbox: the same clamp the projects modal\'s row zoom uses', sel: '.chat-thumb-preview img',
      has: { 'max-width': '25vw', 'max-height': '20vh' },
      same: { sel: '.project-thumb-zoom img', props: ['max-width', 'max-height'] } },
    { why: 'every skin: the reply\'s buttons are the CTA pills', sel: '.chat-config-cta, .chat-reconnect-cta, .chat-picture-cta' },
    { why: 'the picture fits the bubble, on the theme border', sel: '.chat-reply-picture-img',
      has: { 'max-width': '100%', height: 'auto', border: /var\(--border-main\)/ } },
    { why: 'theme vars only, so light and dark both follow', sel: '.chat-reply-picture-img', values: /#[0-9a-f]{3,6}\b/i },
  ],
});
