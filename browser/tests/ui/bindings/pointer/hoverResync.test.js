// A hover the pointer did not end (js/ui/bindings/pointer/hoverResync.js): a focus loss, a fullscreen switch or a
// hidden page holds every element off the pointer until it moves again, and the teardown takes it all back.
import test from 'node:test';
import assert from 'node:assert/strict';
import { HOVER_STALE_CLASS, clearStuckHovers, wireHoverResync } from '../../../../js/ui/bindings/pointer/hoverResync.js';

const target = (extra = {}) => {
  const on = new Map();
  return {
    ...extra,
    addEventListener: (t, fn, opts) => {
      const once = opts?.once ? (e) => { on.set(t, on.get(t).filter((f) => f !== once)); fn(e); } : fn;
      on.set(t, [...(on.get(t) ?? []), once]);
    },
    removeEventListener: (t, fn) => on.set(t, (on.get(t) ?? []).filter((f) => f !== fn)),
    fire: (t, e = {}) => { for (const fn of on.get(t) ?? []) fn({ type: t, ...e }); },
    count: () => [...on.values()].reduce((n, l) => n + l.length, 0),
  };
};
const setup = ({ webdriver = false, hit = null } = {}) => {
  const classes = new Set();
  const body = { classList: { add: (c) => classes.add(c), remove: (c) => classes.delete(c), contains: (c) => classes.has(c) } };
  const win = target({ navigator: { webdriver } });
  const doc = target({ body, visibilityState: 'visible', elementFromPoint: () => hit && { closest: () => hit }, querySelectorAll: () => [] });
  const off = wireHoverResync(win, doc);
  return { win, doc, off, stale: () => classes.has(HOVER_STALE_CLASS) };
};

test('a focus loss, a fullscreen switch or a hidden page holds hover off until the pointer moves or presses', () => {
  const { win, doc, stale } = setup();
  for (const [node, type, fresh] of [[win, 'blur', 'pointermove'], [doc, 'fullscreenchange', 'pointerdown']]) {
    node.fire(type);
    assert.ok(stale(), `${type}: hover held off`);
    win.fire(fresh);
    assert.ok(!stale(), `${fresh}: hover back`);
  }
  doc.fire('visibilitychange');
  assert.ok(!stale(), 'a page made visible holds nothing off');
  doc.visibilityState = 'hidden';
  doc.fire('visibilitychange');
  assert.ok(stale(), 'a hidden page does');
});

// A drag from another window and a wheel turn send no pointermove: a drop zone or a scroller held off never hears them.
test('a file dragged in or a wheel turn ends the hold too', () => {
  const { win, stale } = setup();
  for (const type of ['dragenter', 'wheel']) {
    win.fire('blur');
    assert.ok(stale());
    win.fire(type);
    assert.ok(!stale(), `${type}: hover back`);
  }
});

test('the teardown removes every listener and clears the hold', () => {
  const { win, doc, off, stale } = setup();
  win.fire('blur');
  off();
  assert.equal(win.count() + doc.count(), 0);
  assert.ok(!stale());
});

test('a press with no move first hands its click on to the control under the pointer, once', () => {
  let clicks = 0;
  const button = { contains: (n) => n === button, click: () => { clicks++; } };
  const { win, stale } = setup({ hit: button });
  win.fire('blur');
  win.fire('pointerdown', { clientX: 5, clientY: 5 });
  assert.ok(!stale(), 'the press ends the hold');
  let stopped = false;
  win.fire('click', { target: 'body', stopPropagation: () => { stopped = true; } });
  assert.ok(stopped && clicks === 1, 'the body\'s click went on to the button');
  win.fire('click', { target: 'body', stopPropagation: () => {} });
  assert.equal(clicks, 1, 'only that one click');
});

test('a driven browser gets no hold, only the sweep of stuck hovers', () => {
  const { win, doc, off, stale } = setup({ webdriver: true });
  win.fire('blur');
  assert.ok(!stale());
  assert.equal(win.count() + doc.count(), 1);
  off();
  assert.equal(win.count(), 0);
});

// Chrome's stuck :hover after a display:none ancestor (the tool rows entering fullscreen): only a re-insert clears it.
const node = (name, parent = null) => {
  const n = { localName: name, parentNode: parent, kids: [], moved: 0 };
  n.contains = (o) => o === n || n.kids.some((k) => k.contains(o));
  n.querySelectorAll = () => n.kids.flatMap((k) => [k, ...k.querySelectorAll()]);
  n.querySelector = () => null;
  n.matches = () => false;
  n.insertBefore = (el) => { el.moved++; };
  if (parent) parent.kids.push(n);
  return n;
};

test('a hovered element off the pointer\'s path is re-inserted, its stale ancestors and the real path left alone', () => {
  const body = node('body'), row = node('div', body), btn = node('button', row), icon = node('svg', btn);
  const canvas = node('div', body), widget = node('stencil-dial', body);
  const doc = { activeElement: body, querySelectorAll: () => [body, row, btn, icon, canvas, widget] };
  assert.equal(clearStuckHovers(doc, [canvas, body]), 1);
  assert.equal(icon.moved, 1, 'the deepest stuck one');
  assert.equal(btn.moved + row.moved + canvas.moved + body.moved, 0);
  assert.equal(widget.moved, 0, 'a custom element keeps its own wiring');
  doc.activeElement = icon;
  assert.equal(clearStuckHovers(doc, [canvas, body]), 0, 'nor one holding the focus');
});
