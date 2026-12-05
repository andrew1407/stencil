// An enhanced select from the keyboard (src/lib/control/customSelect.js over the byte-pinned src/lib/popup/ ports):
// ArrowDown on the face opens it on the committed row, arrows/Home/End walk the rows named through
// aria-activedescendant, Enter picks, and Escape closes the list alone, the press going no further.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { stubEl, stubDoc, stubWin, installDom } from '../../helpers/domStub.js';

const element = (tag) => {
  const memo = new Map();
  const node = stubEl(tag, {
    parentNode: null,
    querySelector: (sel) => memo.get(sel) ?? memo.set(sel, node.appendChild(element('span'))).get(sel),
    querySelectorAll: (sel) => (sel === '.accent-dd-opt' ? node.children.filter((c) => c.classList.contains('accent-dd-opt')) : []),
    focus: () => { node.focused = true; },
    scrollIntoView() {},
  });
  const appendChild = node.appendChild;
  node.appendChild = (c) => { c.parentNode = node; return appendChild(c); };
  node.append = (...cs) => { for (const c of cs) node.appendChild(c); };
  node.insertBefore = (c) => node.appendChild(c);
  node.click = () => node.fire('click', { preventDefault() {} });
  return node;
};
const doc = stubDoc({ createElement: element });
installDom({
  document: doc, window: stubWin(),
  MutationObserver: class { observe() {} disconnect() {} },
  HTMLSelectElement: class { get value() { return this._value; } set value(v) { this._value = v; } },
});
const { enhanceSelect } = await import('../../../src/lib/control/customSelect.js');
const { escapeDepth } = await import('../../../src/lib/popup/escape.js');

const build = () => {
  const host = element('div');
  const select = host.appendChild(element('select'));
  const picked = [];
  Object.assign(select, { _value: 'b', options: ['a', 'b', 'c'].map((v) => ({ value: v, textContent: v.toUpperCase() })) });
  select.dispatchEvent = () => picked.push(select._value);
  enhanceSelect(select);
  const wrap = host.children.at(-1);
  const [trigger, menu] = wrap.children.slice(-2);
  return { trigger, menu, picked };
};
const key = (target, k) => {
  const ev = { key: k, target, stopped: false, prevented: false };
  ev.stopPropagation = () => { ev.stopped = true; };
  ev.preventDefault = () => { ev.prevented = true; };
  return ev;
};
const active = (menu) => menu.children.find((li) => li.classList.contains('dd-hover'))?.dataset.value ?? null;

test('ArrowDown opens on the committed row; arrows, Home and End walk; Enter picks and closes', () => {
  const { trigger, menu, picked } = build();
  const before = doc.on('keydown').length;
  trigger.fire('keydown', key(trigger, 'ArrowDown'));
  assert.equal(menu.hidden, false);
  assert.equal(active(menu), 'b', 'opens on the value it holds, as a native select does');
  const row = menu.children.find((li) => li.dataset.value === 'b');
  assert.equal(trigger.getAttribute('aria-activedescendant'), row.id);
  doc.fire('keydown', key(trigger, 'ArrowDown'));
  assert.equal(active(menu), 'c');
  doc.fire('keydown', key(trigger, 'Home'));
  assert.equal(active(menu), 'a');
  doc.fire('keydown', key(trigger, 'End'));
  doc.fire('keydown', key(trigger, 'ArrowUp'));
  assert.equal(active(menu), 'b');
  doc.fire('keydown', key(trigger, 'Enter'));
  assert.deepEqual(picked, ['b']);
  assert.equal(menu.hidden, true);
  assert.equal(trigger.getAttribute('aria-activedescendant'), null, 'the closed list names no row');
    assert.equal(doc.on('keydown').length, before + 1, 'the walk lets go of the keys; the escape stack\'s one listener stays');
});

test('Escape closes the open list alone and hands focus back to its face', () => {
  const { trigger, menu } = build();
  trigger.fire('click', { preventDefault() {} });
  assert.equal(escapeDepth(), 1, 'the open list holds Escape');
  const esc = key(trigger, 'Escape');
  doc.fire('keydown', esc);
  assert.equal(menu.hidden, true);
  assert.ok(esc.stopped, 'nothing under the list hears it');
  assert.ok(trigger.focused);
  assert.equal(escapeDepth(), 0, 'and lets go of the key');
  const after = key(trigger, 'Escape');
  doc.fire('keydown', after);
  assert.equal(after.stopped, false, 'with nothing open, Escape passes on');
});
