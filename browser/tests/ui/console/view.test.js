// The scrollback view (js/ui/console/view.js): text only, a class per kind, the help's command
// gutter, the sweep cutting a print's rows together per jump and settling them whole, the clear.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, createStubDocument } from '../../helpers/dom.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { pace, createReveal } from '../../../js/ui/console/reveal.js';
import { wireConsoleInput } from '../../../js/ui/console/input.js';

installMemoryStorage();
const { createConsoleView } = await import('../../../js/ui/console/view.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

const pre = () => {
  const doc = createStubDocument();
  const el = createStubElement('pre', { ownerDocument: doc, scrollHeight: 100 });
  return el;
};
const timers = [];
const schedule = (fn, ms) => { timers.push([fn, ms]); return timers.length; };
const runTimers = () => { while (timers.length) timers.shift()[0](); };

test('lines are spans by kind; a help row carries its command in bold; nothing is markup', () => {
  setMotionPrefs({ mode: 'none' });
  const el = pre();
  const view = createConsoleView(el, { now: () => 0, schedule });
  view.print(['/status'], 'echo');
  view.print(['<b>x</b>'], 'error');
  view.print([{ kind: 'section', text: 'Image' }, { kind: 'row', text: '/crop <spec>           crop it', head: '/crop <spec>', help: 'crop it' }], 'help');
  assert.deepEqual(view.lines(), ['/status', '<b>x</b>', 'Image', '/crop <spec>           crop it']);
  assert.ok(el.children[0].className.includes('console-line-echo'));
  assert.ok(el.children[1].className.includes('console-line-error'));
  assert.equal(el.children[1].textContent, '<b>x</b>', 'escaped as text, never parsed');
  assert.ok(el.children[2].className.includes('console-line-section'));
  assert.equal(el.children[3].children[0].textContent, '/crop <spec>');
  view.clear();
  assert.deepEqual(view.lines(), []);
  setMotionPrefs({ mode: 'particles' });
});

test('a print is swept in row by row, top to bottom, each jump by jump; an echo is never swept', () => {
  setMotionPrefs({ mode: 'particles', consoleSpeed: 0.5 });
  const el = pre();
  let plans = 0;
  const view = createConsoleView(el, { now: () => 0, schedule, reveal: { plan: () => { plans += 1; return { jumps: 4, stepMs: 13 }; }, reset() {} } });
  view.print(['abcdefgh', 'xy'], 'plain');
  assert.equal(el.children[0].textContent, '', 'blank until the first jump');
  assert.equal(view.revealing(), true);
  assert.deepEqual(view.lines(), ['abcdefgh', 'xy'], 'the full text is known all along');
  timers.shift()[0]();
  assert.equal(el.children[0].textContent, 'ab');
  assert.equal(el.children[1].textContent, '', 'the next row waits for the first to settle, as the Zig console prints a block line by line');
  runTimers();
  assert.equal(el.children[0].textContent, 'abcdefgh');
  assert.equal(el.children[1].textContent, 'xy');
  assert.equal(view.revealing(), false);
  assert.equal(plans, 2, 'every row is its own sweep against the burst tracker');
  view.print(['/x'], 'echo');
  assert.equal(el.children[2].textContent, '/x');
});

test('help rows sweep in too, the bold command head first, and settle with their structure', () => {
  setMotionPrefs({ mode: 'particles', consoleSpeed: 0.5 });
  const el = pre();
  const view = createConsoleView(el, { now: () => 0, schedule, reveal: { plan: () => ({ jumps: 4, stepMs: 13 }), reset() {} } });
  view.print([{ kind: 'row', text: '/crop <spec>    crop it', head: '/crop <spec>', help: 'crop it' }], 'help');
  const row = el.children[0];
  assert.equal(row.children[0].textContent, '', 'blank until the first jump');
  timers.shift()[0]();
  assert.equal(row.children[0].textContent, '/crop ', 'the head types first');
  assert.equal(row.children[1].textContent, '');
  runTimers();
  assert.equal(row.children[0].textContent, '/crop <spec>');
  assert.equal(row.children[1].textContent, '    crop it');
  assert.equal(row.children[0].className, 'console-line-cmd', 'the head keeps its bold');
});

test('a decorator fills the accent runs — the help heads, the echo, the sections — as they type in, and every run can be re-dressed later', () => {
  setMotionPrefs({ mode: 'particles', consoleSpeed: 0.5 });
  const el = pre();
  el.querySelectorAll = (sel) => el.children.flatMap((line) => [line, ...line.children]).filter((n) => sel.split(', ').some((c) => n.className?.split(' ').includes(c.slice(1))));
  const view = createConsoleView(el, { now: () => 0, schedule, reveal: { plan: () => ({ jumps: 2, stepMs: 13 }), reset() {} } });
  const seen = [];
  view.setDecorator((run, shown, full) => { seen.push([shown, full]); run.textContent = shown.toUpperCase(); });
  view.print([{ kind: 'section', text: 'Edit' }, { kind: 'row', text: '/crop <spec>  crop it', head: '/crop <spec>', help: 'crop it' }], 'help');
  view.print([{ text: '> /x', head: '> /x' }], 'echo');
  view.print(['error: no'], 'error');
  runTimers();
  assert.equal(el.children[0].textContent, 'EDIT');
  assert.equal(el.children[1].children[0].textContent, '/CROP <SPEC>');
  assert.equal(el.children[2].children[0].textContent, '> /X');
  assert.equal(el.children[3].children[0].textContent, 'error: ', 'the error prefix is red, never the accent: no decorator');
  assert.ok(seen.some(([shown, full]) => shown.length < full.length && full === '/crop <spec>  crop it'), 'the head is decorated at every cut of the sweep');
  assert.deepEqual(view.runs().map((r) => r.dataset.shown), ['Edit', '/crop <spec>', '> /x'], 'every run knows what it shows, for a re-dress');
  view.setDecorator(null);
  setMotionPrefs({ mode: 'particles' });
});

// The reveal pace (js/ui/console/reveal.js, the port of reveal.zig): 0.5 keeps the tuned numbers, slower
// stretches every window to its floor and ceiling, 1 is instant, and a burst sweeps in fewer jumps.
test('pace: 0.5 is the tuned tempo, 0.25 three times it; slower stretches, the max is instant', () => {
  assert.deepEqual(pace(0.5), { stepMs: 13, quietMs: 250, burstMaxMs: 900, instant: false });
  assert.deepEqual(pace(0.25), { stepMs: 39, quietMs: 750, burstMaxMs: 2700, instant: false }, '0.25: factor 3');
  const slow = pace(0.1);
  assert.ok(slow.stepMs > 13 && slow.quietMs > 250 && slow.burstMaxMs > 900);
  assert.equal(pace(0.01).stepMs, 1287);
  assert.equal(pace(0.01).quietMs, 5000, 'the ceiling');
  const fast = pace(0.9);
  assert.equal(fast.quietMs, 250, 'the quiet window never shrinks under its floor');
  assert.equal(pace(1).instant, true);
  assert.equal(pace('junk').stepMs, 35, 'junk reads as the default 0.27: factor 2.7');
});

test('a lone line sweeps in 8 jumps, a burst in 2, a pouring burst lands at once', () => {
  const r = createReveal({ speed: () => 0.5 });
  assert.deepEqual(r.plan(1000), { jumps: 8, stepMs: 13 });
  assert.deepEqual(r.plan(1100), { jumps: 2, stepMs: 13 });
  for (const t of [1300, 1500, 1700, 1900]) assert.deepEqual(r.plan(t), { jumps: 2, stepMs: 13 });
  assert.deepEqual(r.plan(2000), { jumps: 0, stepMs: 0 }, 'past burstMax of continuous output');
  assert.deepEqual(r.plan(3000), { jumps: 8, stepMs: 13 }, 'after a pause the long form is back');
  r.done(3400);
  assert.deepEqual(r.plan(3600), { jumps: 2, stepMs: 13 }, 'the quiet window counts from the end of a sweep (reveal.zig stamps it on the way out)');
  assert.deepEqual(createReveal({ speed: () => 1 }).plan(0), { jumps: 0, stepMs: 0 });
});

// The prompt line (js/ui/console/input.js): Enter runs and clears, Tab completes the first word, Up and
// Down recall, the line being typed coming back past the newest entry.
test('Enter runs the line, Tab completes, the arrows recall history and give the typed line back', () => {
  const input = createStubElement('input');
  const ran = [];
  const past = ['/status', '/old'];
  let cursor = past.length;
  const history = {
    up: () => { if (cursor > 0) cursor--; return past[cursor]; },
    down: () => { if (cursor < past.length) cursor++; return past[cursor] ?? ''; },
    atEnd: () => cursor >= past.length,
    get entries() { return past; },
  };
  wireConsoleInput(input, { run: (l) => ran.push(l), complete: (line) => (line === '/con' ? '/conn' : line === '/connec' ? '/connect ' : null), history,
    classify: (line) => (line.startsWith('/status') ? 'cmd' : line === '/meow' ? 'secret' : '') });
  const key = (k) => input.dispatch('keydown', { key: k, preventDefault() {} });
  input.value = '/status';
  input.dispatch('input', {});
  assert.equal(input.dataset.word, 'cmd', 'a command word wears the accent while typed');
  input.value = '/meow';
  input.dispatch('input', {});
  assert.equal(input.dataset.word, 'secret');
  input.value = '/status';
  key('Enter');
  assert.deepEqual(ran, ['/status']);
  assert.equal(input.value, '');
  assert.equal(input.dataset.word, '', 'cleared with the line');
  input.value = '/con';
  key('Tab');
  assert.equal(input.value, '/conn', 'extended to the common prefix');
  input.value = '/connec';
  key('Tab');
  assert.equal(input.value, '/connect ', 'one match: filled in with a space after');
  input.value = '/zzz';
  key('Tab');
  assert.equal(input.value, '/zzz', 'nothing to complete leaves the line');
  input.value = '/typing';
  key('ArrowUp');
  assert.equal(input.value, '/old');
  key('ArrowUp');
  assert.equal(input.value, '/status');
  key('ArrowDown');
  assert.equal(input.value, '/old');
  key('ArrowDown');
  assert.equal(input.value, '/typing', 'past the newest entry the typed line comes back');
});
