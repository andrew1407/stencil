// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The connections list.
import { cssContractTests } from '../../helpers/cssContract.js';

cssContractTests({
  // The connections list (connect/) borrows the projects modal's row idioms: a compact batch strip, a row that reads as a
  // sibling of a project row, row buttons that look enabled at rest, and a credential filter that never crowds its heading.
  'connections list: the projects modal\'s row idioms, compact controls': [
    { why: 'every batch button shares the compact padding, Reconnect/Disconnect one level down included, so the bar never grows',
      sel: '.connect-batch-actions button', has: { padding: '6px 10px' } },
    { why: 'a descendant rule, not direct children only', sel: '.connect-batch-actions > button', absent: true },
    { why: 'a connection row and a project row look like siblings', sel: '.project-row',
      has: { gap: '12px', padding: '8px 10px', border: '1px solid var(--border-main)', 'border-radius': '8px', 'margin-bottom': '8px',
        background: 'var(--input-bg)' } },
    { why: 'the connection row matches it declaration for declaration', sel: '.connect-row',
      same: { sel: '.project-row', props: ['gap', 'padding', 'border', 'border-radius', 'margin-bottom', 'background'] } },
    { why: 'and the same hover lift .project-row:hover has', sel: '.connect-row:hover', has: { background: 'var(--bg-info)' },
      same: { sel: '.project-row:hover', props: ['background'] } },
    { why: 'an idle row button only re-sizes the shared filled chrome: nothing mutes it at rest, no bordered ghost',
      sel: '.connect-row .connect-reconnect-one, .connect-row .connect-disconnect, .connect-row .connect-invite',
      has: { padding: '5px 8px' }, lacks: ['background', 'border'], values: /--disabled-bg|--disabled-text|--bg-info|--text-muted/ },
    { why: 'genuinely disabled still looks disabled, through the shared rule',
      sel: 'button:disabled, button.primary:disabled, button.danger:disabled, button.active:disabled', has: { background: 'var(--disabled-bg)' } },
    { why: 'the row buttons defer to it', sel: '.connect-row .connect-disconnect:disabled', absent: true },
    { why: 'the filter drops under the heading before it can overlap it', sel: '.connect-section-row', has: { 'flex-wrap': 'wrap' } },
    { why: 'a long heading shrinks rather than shoving the filter out of the modal', sel: '.connect-section-row .vs-section',
      has: { 'min-width': '0' } },
    { why: 'customSelect.js hides the native select behind its trigger, so the trigger is sized too: the heading\'s scale, never wider than the modal',
      sel: '.connect-section-row .modal-filter, .connect-section-row .cs-dd .accent-dd-trigger',
      has: { 'font-size': '12px', padding: '3px 8px', 'max-width': '100%' } },
  ],
  // The rows' motion (js/ui/motion.js materialize, tests/ui/connect/connectModalGather.test.js): the expand mirrors rowLeave's
  // collapse, the gather mirrors tileScatter; and the admin and expired rows' colours (connectModalRows, connectionsExpired).
  'connections list: rows materialize as the leave reversed, admin gold, expired amber': [
    { why: 'the box expands on the collapse’s own 220ms timer', sel: '.materializing', has: { animation: /^rowMaterialize 0\.22s/ } },
    { why: 'the expansion starts from the collapsed end-state of rowLeave', at: '@keyframes rowMaterialize', sel: 'from',
      has: { opacity: '0', 'max-height': '0' } },
    { why: 'the veil must outrank rowMaterialize’s animated opacity (author !important beats keyframes)', sel: '.materialize-veil',
      has: { opacity: '0 !important' } },
    { why: 'the transition lives on the lift, not the veil: a transition never starts on a property an animation is holding',
      sel: '.materialize-veil.materialize-lift',
      has: { opacity: 'var(--rest-opacity, 1) !important', transition: 'opacity var(--veil-fade, 0ms) linear' } },
    { why: 'under the veil the box keyframes run', sel: '.materializing.materialize-veil', has: { 'animation-name': 'rowMaterializeBox' } },
    { why: 'the box keyframes carry no alpha', match: /^@keyframes rowMaterializeBox\|/, min: 3, lacks: ['opacity'] },
    { why: 'the forming host lives the whole span', sel: '.disintegrate-host.dust-forming',
      has: { animation: /^dustHostOut var\(--host-ms, var\(--gather-ms, 420ms\)\)/ } },
    { why: 'nothing brings a curve of its own: the row and the surface flights each keep the one shared shape (connectModalDust)',
      match: /./, lacks: [/^--(row|gather)-ease$/], values: /--row-ease|--gather-ease/ },
    { why: 'the admin row reuses the server-projects gold, the custom property .project-row.project-remote uses',
      sel: '.connect-row.connect-admin', has: { 'border-color': 'var(--remote-gold)' } },
    { why: 'the admin badge in the same gold', sel: '.connect-admin-badge', has: { color: 'var(--remote-gold)' } },
    { why: 'declared after the admin row, so the transient expired state still wins the border', sel: '.connect-row.connect-expired',
      after: '.connect-row.connect-admin' },
    { why: 'amber, not the red of a dead server', sel: '.conn-status-expired', has: { background: '#e0a800' } },
    { why: 'the row’s Reconnect is amber-filled to match the row it fixes: an amber outline on an accent face was unreadable',
      sel: '.connect-row.connect-expired .connect-reconnect-one:not(:disabled)', has: { background: '#e0a800' } },
    { why: 'no corner badge on the servers icon (desktop parity): no badge rule survives', match: /conn-needs-auth/, min: 0, absent: true },
  ],
});
