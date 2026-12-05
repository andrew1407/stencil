// An enhanced select from the keyboard (js/ui/control/customSelect.js over js/ui/popup/): ArrowDown on the face
// opens it on the committed row, arrows/Home/End walk the rows named through aria-activedescendant, Enter picks,
// and Escape closes the list alone — the window or fullscreen under it never hears that press.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const element = (tag) => {
  const memo = new Map();
  const node = createStubElement(tag, {
    querySelector: (sel) => memo.get(sel) ?? memo.set(sel, node.appendChild(element('span'))).get(sel),
    click: () => node.dispatch('click', { preventDefault() {} }),
    querySelectorAll: (sel) => (sel === '.accent-dd-opt' ? node.children.filter((c) => c.classList.contains('accent-dd-opt')) : []),
  });
  return node;
};
const doc = installDom({ createElement: element }, {
  window: { innerWidth: 1200, innerHeight: 800, addEventListener() {}, removeEventListener() {} },
  HTMLSelectElement: class { get value() { return this._value; } set value(v) { this._value = v; } },
});
const { enhanceSelect } = await import('../../../js/ui/control/customSelect.js');
const { escapeDepth } = await import('../../../js/ui/popup/escape.js');

const build = () => {
  const host = element('div');
  const select = host.appendChild(element('select'));
  const picked = [];
  Object.assign(select, { _value: 'b', options: ['a', 'b', 'c'].map((v) => ({ value: v, textContent: v.toUpperCase() })) });
  select.dispatchEvent = () => picked.push(select._value);
  enhanceSelect(select);
  const [trigger, menu] = select.parentNode.children.slice(-2);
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
  trigger.dispatch('keydown', key(trigger, 'ArrowDown'));
  assert.equal(menu.hidden, false);
  assert.equal(active(menu), 'b', 'opens on the value it holds, as a native select does');
  const row = menu.children.find((li) => li.dataset.value === 'b');
  assert.equal(trigger.getAttribute('aria-activedescendant'), row.id);
  doc.dispatch('keydown', key(trigger, 'ArrowDown'));
  assert.equal(active(menu), 'c');
  doc.dispatch('keydown', key(trigger, 'ArrowDown'));
  assert.equal(active(menu), 'c', 'the last row holds');
  doc.dispatch('keydown', key(trigger, 'Home'));
  assert.equal(active(menu), 'a');
  doc.dispatch('keydown', key(trigger, 'End'));
  doc.dispatch('keydown', key(trigger, 'ArrowUp'));
  assert.equal(active(menu), 'b');
  const enter = key(trigger, 'Enter');
  doc.dispatch('keydown', enter);
  assert.ok(enter.prevented, 'the face\'s own Enter click does not reopen it');
  assert.deepEqual(picked, ['b']);
  assert.equal(menu.hidden, true);
  assert.equal(trigger.getAttribute('aria-activedescendant'), null, 'the closed list names no row');
});

test('Escape closes the open list alone and hands focus back to its face', () => {
  const { trigger, menu } = build();
  trigger.dispatch('click', { preventDefault() {} });
  assert.equal(escapeDepth(), 1, 'the open list holds Escape');
  const esc = key(trigger, 'Escape');
  doc.dispatch('keydown', esc);
  assert.equal(menu.hidden, true);
  assert.ok(esc.stopped, 'the window or fullscreen under the list never hears it');
  assert.ok(trigger.focused);
  assert.equal(escapeDepth(), 0, 'and lets go of the key');
  const after = key(trigger, 'Escape');
  doc.dispatch('keydown', after);
  assert.equal(after.stopped, false, 'with nothing open, Escape passes on');
});

test('two popups: the one opened last owns Escape', async () => {
  const { escapeLayer } = await import('../../../js/ui/popup/escape.js');
  const closed = [];
  const lower = escapeLayer(() => { closed.push('lower'); lower.off(); });
  const upper = escapeLayer(() => { closed.push('upper'); upper.off(); });
  lower.on();
  upper.on();
  doc.dispatch('keydown', key(doc.body, 'Escape'));
  doc.dispatch('keydown', key(doc.body, 'Escape'));
  assert.deepEqual(closed, ['upper', 'lower']);
  assert.equal(escapeDepth(), 0);
});
