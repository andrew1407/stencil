// CSS contracts (tests/helpers/cssContract.js): the incognito frame's four growing edges, as rows over the file-blind
// inventory. Clockwise on the way in; the rest state mirrors it, so the LAST edge drawn is the FIRST to retract.
import { cssContractTests } from '../../helpers/cssContract.js';

const DRAW = { t: '0ms', r: '110ms', b: '220ms', l: '330ms' };
const RETRACT = { t: '330ms', r: '220ms', b: '110ms', l: '0ms' };

cssContractTests({
  'incognito frame: four edges that grow, not a stretched outline': [
    { why: 'the all-at-once outline is gone', match: /^\|body\.incognito-mode \.canvas-viewport$/, min: 0, lacks: ['outline'] },
    { why: 'length is what animates', sel: '.ig-edge', has: { transition: /^width .*, height / } },
    { why: 'transform would smear the dashes into stripes', sel: '.ig-edge', lacks: ['transform'] },
    ...Object.entries(DRAW).map(([edge, ms]) => (
      { why: `edge ${edge} draws at ${ms}`, sel: `body.incognito-mode .ig-${edge}`, has: { '--ig-delay': ms } })),
    ...Object.entries(RETRACT).map(([edge, ms]) => (
      { why: `at rest edge ${edge} retracts at ${ms}`, sel: `.ig-${edge}`, has: { '--ig-delay': ms } })),
    { why: 'the on-canvas incognito pill is gone: the toolbar "?" bubble carries that fact', match: /ig-badge/, min: 0, absent: true },
  ],
});
