// An enhanced select by pointer (src/lib/control/customSelect.js over the ported dropdownMenu.js):
// its list portals to <body> while open, an outside press closes it but a press in the list or on
// its face does not, the wrapper follows the select's `hidden`, and press-drag-release picks a row.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { stubEl, stubDoc, stubWin, installDom } from '../../helpers/domStub.js';

const element = (tag) => {
  const memo = new Map();
  const node = stubEl(tag, {
    parentNode: null,
    querySelector: (sel) => memo.get(sel) ?? memo.set(sel, node.appendChild(element('span'))).get(sel),
    querySelectorAll: (sel) => (sel === '.accent-dd-opt' ? node.children.filter((c) => c.classList.contains('accent-dd-opt')) : []),
    focus() {}, scrollIntoView() {},
  });
  const appendChild = node.appendChild;
  node.appendChild = (c) => { c.parentNode?.children && (c.parentNode.children = c.parentNode.children.filter((x) => x !== c)); c.parentNode = node; c.parentElement = node; return appendChild(c); };
  node.append = (...cs) => { for (const c of cs) node.appendChild(c); };
  node.insertBefore = (c) => node.appendChild(c);
  node.contains = (n) => n === node || node.children.some((c) => c.contains?.(n));
  node.click = () => node.fire('click', { preventDefault() {}, stopPropagation() {} });
  return node;
};
const observed = [];
const doc = stubDoc({ createElement: element, body: element('body') });
const win = stubWin();
installDom({
  document: doc, window: win,
  MutationObserver: class { constructor(fn) { this.fn = fn; observed.push(this); } observe(target) { this.target = target; } disconnect() {} },
  HTMLSelectElement: class { get value() { return this._value; } set value(v) { this._value = v; } },
});
const { enhanceSelect } = await import('../../../src/lib/control/customSelect.js');

const build = () => {
  const host = element('div');
  const select = host.appendChild(element('select'));
  const picked = [];
  Object.assign(select, { _value: 'b', options: ['a', 'b', 'c'].map((v) => ({ value: v, textContent: v.toUpperCase() })) });
  select.dispatchEvent = () => picked.push(select._value);
  enhanceSelect(select);
  const wrap = host.children.at(-1);
  const [trigger, menu] = wrap.children.slice(-2);
  return { select, wrap, trigger, menu, picked };
};

test('the open list is portaled to <body>, and an outside press is the only press that closes it', () => {
  const { wrap, trigger, menu } = build();
  trigger.click();
  assert.equal(menu.hidden, false);
  assert.equal(menu.parentNode, doc.body);
  assert.ok(menu.classList.contains('dd-portal'));
  for (const inside of [menu.children[0] ?? menu, trigger, wrap]) {
    doc.fire('pointerdown', { target: inside });
    doc.fire('mousedown', { target: inside });
    assert.equal(menu.hidden, false, 'a press on its own list or face leaves it open');
  }
  doc.fire('pointerdown', { target: element('div') });
  doc.fire('mousedown', { target: element('div') });
  assert.equal(menu.hidden, true);
  assert.equal(menu.parentNode, wrap, 'put back where it came from');
});

test('the wrapper follows the select\'s hidden, which pages toggle at runtime', () => {
  const { select, wrap } = build();
  const mo = observed.find((o) => o.target === select);
  assert.ok(mo, 'the select is observed');
  select.hidden = true;
  mo.fn([]);
  assert.equal(wrap.hidden, true);
  select.hidden = false;
  mo.fn([]);
  assert.equal(wrap.hidden, false);
});

test('press, drag past the slop and release over a row picks it', () => {
  const { trigger, menu, picked } = build();
  trigger.fire('pointerdown', { button: 0, isPrimary: true, pointerType: 'mouse', pointerId: 1, clientX: 10, clientY: 10 });
  win.fire('pointermove', { pointerId: 1, clientX: 10, clientY: 40 });
  assert.equal(menu.hidden, false, 'the drag opened it');
  menu.rect = { left: 0, top: 30, right: 100, bottom: 120, width: 100, height: 90 };
  const rows = menu.children.filter((c) => c.classList.contains('accent-dd-opt'));
  rows.forEach((li, i) => { li.rect = { left: 0, top: 30 + i * 30, right: 100, bottom: 60 + i * 30, width: 100, height: 30 }; });
  win.fire('pointermove', { pointerId: 1, clientX: 20, clientY: 100 });
  assert.ok(rows[2].classList.contains('dd-hover'), 'the row under the drag wears the hover');
  win.fire('pointerup', { type: 'pointerup', pointerId: 1, clientX: 20, clientY: 100 });
  assert.deepEqual(picked, ['c']);
  assert.equal(menu.hidden, true);
});

// openMenu/closeMenu are the app's bodies (portParityFunctions): every `st.*` hook they call has to be
// handed over by this page's enhanceSelect, or a select throws on its first open — so each path runs here.
test('with search, icons and preview, every open/close path runs: a rest previews, a dismissal reverts', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const host = element('div');
  const select = host.appendChild(element('select'));
  const previews = [];
  Object.assign(select, { _value: 'a', options: ['a', 'b'].map((v) => ({ value: v, textContent: v })) });
  select.dispatchEvent = () => {};
  enhanceSelect(select, { search: true, icons: (v) => `<svg data-v="${v}"></svg>`, preview: (v) => previews.push(v) });
  const [trigger, menu] = host.children.at(-1).children.slice(-2);
  trigger.click();
  const rows = menu.children.filter((c) => c.classList.contains('accent-dd-opt'));
  assert.equal(rows[1].children[0].className, 'cs-opt-icon');
  rows[1].fire('pointerenter');
  t.mock.timers.tick(300);
  assert.deepEqual(previews, ['b'], 'resting on a row previews it');
  doc.fire('pointerdown', { target: element('div') });
  doc.fire('mousedown', { target: element('div') });
  assert.equal(menu.hidden, true);
  assert.deepEqual(previews, ['b', 'a'], 'closing without a pick reverts to the committed value');
  trigger.click();
  menu.children.filter((c) => c.classList.contains('accent-dd-opt'))[1].click();
  assert.equal(select._value, 'b');
  assert.equal(menu.hidden, true);
});
