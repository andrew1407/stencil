// js/ui/icons.js — one glyph per interface-motion mode, and the dropdown that
// wears them (customSelect.js `icons`): the row shows its glyph before the label, the
// trigger the current one, and the CSS plays each mode on hover.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { extensionAnimationsCss } from '../../helpers/css.js';
import { installVisualsDom, mountVisuals, selectOf, faceOf, frames } from '../../helpers/visualsModalRig.js';

const doc = installVisualsDom();
const { MOTION_ICONS, motionModeIcon, NONE_LINE_LEN, GENIE_GLYPH_REST_P, genieGlyphPath, genieGlyphKeyframes } = await import('../../../js/ui/motion/icons.js');
const { MOTION_MODES } = await import('../../../js/ui/motion/motionPrefs.js');
const { enhanceSelect } = await import('../../../js/ui/control/customSelect.js');

test('every motion mode has a glyph, and only the modes do', () => {
  assert.deepEqual(Object.keys(MOTION_ICONS).sort(), [...MOTION_MODES].sort());
  for (const m of MOTION_MODES) {
    const svg = motionModeIcon(m);
    assert.match(svg, new RegExp(`^<svg class="mm-icon mm-${m}" viewBox="0 0 16 16"`), m);
    assert.match(svg, /aria-hidden="true"/);
  }
  assert.equal(motionModeIcon('sparkles'), '', 'a stale key shows nothing');
  // The animated parts carry the classes the CSS keys on.
  assert.match(MOTION_ICONS.none, /<circle[^>]*\/><line class="mm-line"[^>]*x1="12\.05" y1="3\.95" x2="3\.95" y2="12\.05"/, 'the line runs top-right → bottom-left');
  assert.match(MOTION_ICONS.none, new RegExp(`stroke-dasharray="${NONE_LINE_LEN}"`));
  assert.ok(Math.abs(Math.hypot(12.05 - 3.95, 12.05 - 3.95) - NONE_LINE_LEN) < 0.1, 'the dash is the line');
  assert.ok(MOTION_ICONS.slide.includes(`<path class="mm-genie" d="${genieGlyphPath(GENIE_GLYPH_REST_P)}"/><path class="mm-dock"`),
    'the genie at its rest pour, over its dock');
  assert.match(MOTION_ICONS.transition, /<path class="mm-shaft" d="M4\.5 11\.5 L11\.5 4\.5" stroke-dasharray="9\.9"\/><path class="mm-head"/, 'the shaft runs bottom-left → top-right, then the head');
  assert.match(MOTION_ICONS.water, /class="mm-drop"/);
  assert.match(MOTION_ICONS.fire, /class="mm-flame"/);
  assert.equal((MOTION_ICONS.particles.match(/class="mm-mote"/g) || []).length, 5);
});

// The hover play itself is rows in tests/ui/cssContracts/motion-icons.test.js; the genie's keyframes there are these.
test('the genie keyframes run from in the dock to the glyph at rest, and the extension keeps every keyframe set', () => {
  const frames = genieGlyphKeyframes();
  assert.equal(frames[0].d, genieGlyphPath(1), 'it starts in the dock');
  assert.equal(frames.at(-1).d, genieGlyphPath(GENIE_GLYPH_REST_P), '…and lands on the glyph at rest');
  const ext = extensionAnimationsCss();
  for (const k of ['mmLineDraw', 'mmGenie', 'mmShaft', 'mmHead', 'mmDrop', 'mmFlame', 'mmDust']) assert.ok(ext.includes(`@keyframes ${k}`), `extension ${k}`);
});

test('the Visuals dropdown wears the glyphs; the dropdown puts them before the label and on the trigger', async () => {
  await mountVisuals(doc, MOTION_MODES);
  const motion = doc.getElementById('vs-motion-mode');
  const [trigger, menu] = faceOf(motion);
  const curIcon = trigger.querySelector('.cs-cur-icon');
  assert.equal(curIcon.innerHTML, motionModeIcon('particles'), 'the trigger wears the current mode');
  for (const id of ['vs-appearance', 'vs-style'])
    assert.equal(faceOf(doc.getElementById(id))[0].querySelector('.cs-cur-icon').innerHTML, '', `${id} wears none`);
  trigger.dispatch('click', { preventDefault() {} });
  for (const [i, li] of menu.children.filter((c) => c.className === 'accent-dd-opt').entries()) {
    const [slot, label] = li.children;
    assert.deepEqual([slot.className, slot.innerHTML], ['cs-opt-icon', motionModeIcon(MOTION_MODES[i])], 'the glyph first');
    assert.deepEqual([label.className, label.textContent], ['cs-opt-label', MOTION_MODES[i]], 'then the label');
  }
  // A changed value plays its glyph in (the svg the trigger now holds wears .mm-play).
  Object.defineProperty(curIcon, 'innerHTML', { set(html) { this._html = html; this.children.length = 0; if (html) this.appendChild(doc.createElement('svg')); }, get() { return this._html; } });
  frames.splice(0).forEach((fn) => fn());
  motion.value = 'water';
  assert.equal(curIcon.innerHTML, motionModeIcon('water'));
  assert.ok(curIcon.firstElementChild.classes.has('mm-play'));
});

test('a pick is applied before the list leaves and the value swaps, so both play in the new mode', () => {
  const select = selectOf(['a', 'b']);
  enhanceSelect(select);
  const [trigger, menu] = faceOf(select);
  let seen = null;
  select.addEventListener('change', () => { seen = { value: select.value, open: !menu.hidden, label: trigger.querySelector('.cs-cur').textContent }; });
  trigger.dispatch('click', { preventDefault() {} });
  menu.children.find((li) => li.dataset.value === 'b').dispatch('click');
  assert.deepEqual(seen, { value: 'b', open: true, label: 'a' }, 'change handlers run with the list still up and the old word shown');
  assert.equal(menu.hidden, true, '…then the exit');
  assert.equal(trigger.querySelector('.cs-cur').textContent, 'b', '…then the trigger swaps its value');
});
