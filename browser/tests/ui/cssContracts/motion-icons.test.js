// CSS contracts (tests/helpers/cssContract.js): the motion-mode glyphs (js/ui/motion/icons.js) playing on hover, and
// the tips' grow and shrink, as rows over the file-blind inventory.
import { cssContractTests } from '../../helpers/cssContract.js';
import { genieGlyphKeyframes } from '../../../js/ui/motion/icons.js';

// The trigger's glyph plays too: on hover, and once when the value just changed.
const play = (part) => `.accent-dd-opt:hover .${part}, .accent-dd-trigger:hover .${part}, .mm-play .${part}`;
const kf = (name, sel, has, why) => ({ why, at: `@keyframes ${name}`, sel, has });

cssContractTests({
  'motion icons: each mode plays on hover, in the direction asked for': [
    ...['mm-line', 'mm-genie', 'mm-shaft', 'mm-head', 'mm-drop', 'mm-flame', 'mm-mote'].map((part) => (
      { why: `${part} plays on hover and on a fresh pick`, sel: play(part), has: { animation: /./ } })),
    { why: 'the line draws', sel: play('mm-line'), has: { animation: /^mmLineDraw\b/ } },
    kf('mmLineDraw', 'from', { 'stroke-dashoffset': '11.4' }, 'drawn from the top-right end'),
    kf('mmLineDraw', 'to', { 'stroke-dashoffset': '0' }, 'to the full line'),
    // Every keyframe is the warp's own outline at that point of the flight's curve, from in the dock to the rest.
    ...genieGlyphKeyframes().map(({ at, d }) => kf('mmGenie', `${at}%`, { d: `path("${d}")` }, `genie keyframe ${at}%`)),
    { why: 'quick, its curve in its keyframes', sel: play('mm-genie'), has: { animation: 'mmGenie 0.45s linear both' } },
    kf('mmShaft', 'from', { 'stroke-dashoffset': '9.9' }, 'the arrow drawn from the bottom-left end'),
    kf('mmShaft', 'to', { 'stroke-dashoffset': '0' }, 'to the full shaft'),
    kf('mmHead', '0%, 65%', { opacity: '0' }, 'the head appears last'),
    kf('mmHead', '100%', { opacity: '1' }, 'and then in full'),
    kf('mmDrop', '0%', { transform: /^translateY\(-9px\)/ }, 'the drop falls in from the top'),
    { why: 'the flame grows from its base', sel: '.mm-flame', has: { 'transform-box': 'fill-box', 'transform-origin': '50% 100%' } },
    kf('mmDust', 'from', { transform: 'translateY(-7px)', opacity: '0' }, 'the specks settle from the top'),
    { why: 'one after another', sel: '.mm-mote:nth-of-type(5)', has: { 'animation-delay': '0.36s' } },
    // The drop and flame take 1.5x the line and arrow, the specks 1.5x faster again: the desktop's motionIconMs.
    { why: 'the drop takes 1.125s', sel: play('mm-drop'), has: { animation: /^mmDrop 1\.125s/ } },
    { why: 'the flame 0.9s', sel: play('mm-flame'), has: { animation: /^mmFlame 0\.9s/ } },
    { why: 'each speck 0.825s', sel: play('mm-mote'), has: { animation: /^mmDust 0\.825s/ } },
  ],
  'transition tips: the grow and the shrink outrank .dust-driven': [
    { why: 'the cancel the rules must beat', sel: '.dust-driven', has: { animation: 'none !important' } },
    { why: 'the grow beats it', sel: '.dust-driven.tip-grow-in', has: { animation: /^tipGrowIn .*!important$/ } },
    { why: 'and so does the shrink', sel: '.dust-driven.tip-shrink-out', has: { animation: /^tipShrinkOut .*!important$/ } },
  ],
});
