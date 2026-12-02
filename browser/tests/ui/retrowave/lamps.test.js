// The retrowave lamps (js/ui/retrowave/lamps.js): random on-screen elements flicker, at most MAX_LIT at once, each
// relighting after its run; a still interface or an element mid-motion is skipped; stop clears every timer and tube.
import { test } from 'node:test';
import assert from 'node:assert/strict';

import { fileURLToPath } from 'node:url';
import { inventory, sheetsOf } from '../../../../tools/repo/cssInventory.mjs';

const { startLamps, litSelector, FLICKER_CLASS, FLICKER_NAMES, FLICKER_MS, WAIT_MS, MAX_LIT, FRAME_SHARE } = await import('../../../js/ui/retrowave/lamps.js');
const { FRAME_SELECTOR, OPEN_WINDOW_SELECTOR, LAMP_PAGE } = await import('../../../js/ui/retrowave/lampFrames.js');
// One sheet lighting a tube by --rw-on: the stub documents' querySelectorAll answers the elements whatever it is asked.
const LIT_SHEETS = [{ cssRules: [{ selectorText: '.tube', style: { cssText: 'opacity: calc(0.5 + 0.5 * var(--rw-on));' } }] }];

const element = ({ rect = { top: 10, left: 10, bottom: 50, right: 90, width: 80, height: 40 }, running = false } = {}) => {
  const classes = new Set(), props = new Map();
  return {
    classes, props,
    classList: { add: (c) => classes.add(c), remove: (c) => classes.delete(c) },
    style: { setProperty: (k, v) => props.set(k, v), removeProperty: (k) => props.delete(k) },
    getBoundingClientRect: () => rect,
    getAnimations: () => (running ? [{ playState: 'running' }] : []),
  };
};

const rig = (els, motion = 'neon') => {
  const doc = {
    documentElement: { getAttribute: (k) => (k === 'data-motion' ? motion : null) },
    defaultView: { innerWidth: 1000, innerHeight: 800 },
    styleSheets: LIT_SHEETS,
    querySelectorAll: () => els,
  };
  const pending = new Map();
  let next = 1;
  const clock = {
    timers: pending,
    scheduler: null,   // the first timer set is the flicker scheduler's; every other is a relight
    setTimer: (fn, ms) => { clock.scheduler ??= fn; const id = next++; pending.set(id, { fn, ms }); return id; },
    clearTimer: (id) => pending.delete(id),
    run: (pick) => { for (const [id, t] of [...pending]) if (pick(t.fn === clock.scheduler, t.ms)) { pending.delete(id); t.fn(); } },
  };
  return { doc, clock };
};
const isWait = (scheduler, ms) => scheduler && ms >= WAIT_MS[0] && ms <= WAIT_MS[1];
const lit = (els) => els.filter((e) => e.classes.has(FLICKER_CLASS)).length;

test('random elements flicker, never more than MAX_LIT at once, and each relights after its run', () => {
  const els = Array.from({ length: 8 }, () => element());
  const { doc, clock } = rig(els);
  let r = 0;
  const stop = startLamps(doc, { random: () => ((r = (r + 0.37) % 1)), ...clock });
  for (let i = 0; i < MAX_LIT + 3; i++) clock.run(isWait);
  assert.equal(lit(els), MAX_LIT, 'capped');
  const one = els.find((e) => e.classes.has(FLICKER_CLASS));
  const ms = parseInt(one.props.get('--rw-flicker-ms'), 10);
  assert.ok(ms >= FLICKER_MS[0] && ms <= FLICKER_MS[1]);
  assert.ok(FLICKER_NAMES.includes(one.props.get('--rw-flicker-name')), 'one of the failing-lamp patterns');
  clock.run((scheduler) => !scheduler);
  assert.equal(lit(els), 0, 'every tube relit');
  assert.equal(one.props.size, 0);
  stop();
});

test('a still interface, an off-screen element and one mid-motion never flicker', () => {
  const lone = element();
  const quiet = rig([lone], 'none');
  const stopQuiet = startLamps(quiet.doc, { random: () => 0, ...quiet.clock });
  quiet.clock.run(isWait);
  assert.equal(lone.classes.size, 0);
  stopQuiet();
  const off = element({ rect: { top: 900, left: 0, bottom: 950, right: 50, width: 50, height: 50 } }), moving = element({ running: true });
  const { doc, clock } = rig([off, moving]);
  const stop = startLamps(doc, { random: () => 0, ...clock });
  clock.run(isWait);
  assert.equal(off.classes.size + moving.classes.size, 0);
  stop();
});

test('a frame on screen takes its share of the picks over the many buttons', () => {
  const frame = { ...element(), matches: (sel) => sel === FRAME_SELECTOR };
  const buttons = Array.from({ length: 30 }, () => ({ ...element(), matches: () => false }));
  const { doc, clock } = rig([...buttons, frame]);
  let calls = 0;
  const stop = startLamps(doc, { ...LAMP_PAGE, random: () => (calls++ % 2 ? 0 : FRAME_SHARE / 2), ...clock });
  clock.run(isWait);
  assert.ok(frame.classes.has(FLICKER_CLASS), 'the frame was picked');
  stop();
});

test('while a window blocks the app, only that window and what is inside it flicker', () => {
  const inside = element(), behind = element();
  const overlay = { querySelectorAll: () => [inside] };
  const els = [behind, inside];
  const doc = {
    documentElement: { getAttribute: (k) => (k === 'data-motion' ? 'neon' : null), hasAttribute: (k) => k === 'data-modal-backdrop' },
    defaultView: { innerWidth: 1000, innerHeight: 800 },
    styleSheets: LIT_SHEETS,
    querySelectorAll: (sel) => (sel === OPEN_WINDOW_SELECTOR ? [overlay] : els),
  };
  const timers = [];
  const stop = startLamps(doc, { ...LAMP_PAGE, random: () => 0, setTimer: (fn) => { timers.push(fn); return timers.length; }, clearTimer: () => {} });
  timers.shift()();
  assert.ok(inside.classes.has(FLICKER_CLASS), 'the window\'s own element lit');
  assert.equal(behind.classes.size, 0, 'the blurred app behind never flickers');
  stop();
});

test('only a seen element flickers: a hidden, see-through or covered one is passed over', () => {
  const play = (el, top) => {
    const { doc, clock } = rig([el]);
    doc.elementFromPoint = () => top;
    const stop = startLamps(doc, { random: () => 0, ...clock });
    clock.run(isWait);
    const litNow = el.classes.has(FLICKER_CLASS);
    stop();
    return litNow;
  };
  const hidden = { ...element(), checkVisibility: () => false };
  assert.equal(play(hidden, hidden), false, 'hidden or see-through');
  const covered = { ...element(), contains: () => false };
  assert.equal(play(covered, {}), false, 'under something else');
  const shown = element();
  assert.equal(play(shown, shown), true, 'topmost at its centre');
});

test('stop clears every timer and relights every tube mid-flicker', () => {
  const els = [element(), element()];
  const { doc, clock } = rig(els);
  let r = 0;
  const stop = startLamps(doc, { random: () => ((r = (r + 0.5) % 1)), ...clock });
  clock.run(isWait); clock.run(isWait);
  assert.equal(lit(els), 2);
  stop();
  assert.equal(clock.timers.size, 0, 'no timer left behind');
  assert.equal(lit(els), 0, 'lit again');
});

test('the tubes are every rule the retrowave sheets light by --rw-on, nested or not; a flicker\'s own rules are not', () => {
  const rule = (selectorText, cssText) => ({ selectorText, style: { cssText } });
  const sheets = [
    { cssRules: [rule('.a', 'opacity: var(--rw-on);'), rule('.b', 'color: red;'), rule('.c.rw-flicker', 'opacity: var(--rw-on);')] },
    { cssRules: [{ cssRules: [rule('.d', 'border-color: color-mix(in srgb, red calc(40% * var(--rw-on)), transparent);')] }] },
    { get cssRules() { throw new Error('cross-origin'); } },
  ];
  assert.equal(litSelector(sheets), '.a, .d');
  assert.equal(litSelector(null), '');
  const none = rig([element()]);
  none.doc.styleSheets = [];
  const stop = startLamps(none.doc, { random: () => 0, ...none.clock });
  none.clock.run(isWait);
  assert.equal(lit(none.doc.querySelectorAll()), 0, 'no sheet lights a tube: nothing to flicker');
  stop();
});

test('the shipped sheets light every frame the picks favour, and nothing a tile rule leaves out', () => {
  const root = fileURLToPath(new URL('../../../', import.meta.url));
  const { rules } = inventory(sheetsOf(`${root}index.html`, root).filter((s) => s.name.startsWith('css/retrowave/')));
  const sheet = { cssRules: Object.entries(rules).filter(([key]) => key.startsWith('|')).map(([key, decls]) => ({
    selectorText: key.slice(1), style: { cssText: Object.entries(decls).map(([k, v]) => `${k}: ${v};`).join(' ') } })) };
  const tubes = litSelector([sheet]);
  for (const frame of FRAME_SELECTOR.split(',').map((s) => s.trim())) assert.ok(tubes.includes(frame), `${frame} is lit`);
  for (const lit of ['.pill-toggle', '#app-tooltip', '.ctx-preview-tip', '.ctx-sub-label']) assert.ok(tubes.includes(lit), `${lit} can flicker`);
  assert.doesNotMatch(tubes, /rw-flicker/, 'a flicker never picks its own effect');
});


test('a tube whose sheet declares an animation of its own never flickers: the relight would replay it', () => {
  const popping = element();
  const { doc, clock } = rig([popping]);
  doc.defaultView.getComputedStyle = () => ({ animationName: 'action-menu-pop' });
  const stop = startLamps(doc, { random: () => 0, ...clock });
  clock.run(isWait);
  assert.equal(popping.classes.size, 0);
  stop();
});
