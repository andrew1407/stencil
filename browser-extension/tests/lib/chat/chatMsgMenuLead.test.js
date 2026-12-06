// src/lib/chat/msgMenu.js `lead` entries — a pictured reply's two saves above the message's own
// items with no separator (llm-chat.md §14.2); a destination list is a hover flyout.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createMsgMenu } from '../../../src/lib/chat/msgMenu.js';
import { stubDoc, stubEl } from '../../helpers/domStub.js';

const msgDoc = () => stubDoc({ createElement: (t) => stubEl(t, { offsetWidth: 120, offsetHeight: 80 }) });
const place = (x = 10) => ({ x, y: 10, viewport: { width: 400, height: 600 } });
const textOf = (btn) => btn.children[1].text ?? btn.children[1].textContent;

test('lead entries come first, then the role\'s own items, no separator', () => {
  const ran = [];
  const menu = createMsgMenu({ doc: msgDoc(), actions: {} });
  menu.openFor({ role: 'assistant', text: 'x' }, { ...place(), lead: [
    { label: 'Save image as project', icon: 'download', run: () => ran.push('save') },
    { label: 'Save image as project and open', icon: 'download', run: () => ran.push('open') },
  ] });
  const kids = menu.el.children;
  assert.deepEqual([textOf(kids[0]), textOf(kids[1])], ['Save image as project', 'Save image as project and open']);
  assert.ok(kids.every((c) => c.className !== 'sep'));
  assert.deepEqual(kids.slice(2).map(textOf), ['Copy message', 'Insert into prompt']);
  kids[1].click();
  assert.deepEqual(ran, ['open']);
  assert.equal(menu.isOpen(), false, 'a lead action closes the menu like any item');
});

test('no lead: an unpictured bubble\'s menu is unchanged', () => {
  const menu = createMsgMenu({ doc: msgDoc(), actions: {} });
  menu.openFor({ role: 'assistant', text: 'x' }, place());
  assert.ok(menu.el.children.every((c) => c.className !== 'sep'));
  assert.equal(menu.el.children.length, 2);
});

test('an entry with children is a submenu: head with caret, a flyout of destinations, text-only labels', () => {
  const ran = [];
  const menu = createMsgMenu({ doc: msgDoc(), renderIcon: (n) => `<${n}>`, actions: {} });
  const lead = [{ label: 'Save image as project', icon: 'download', children: [
    { label: 'Locally', icon: 'monitor', run: () => ran.push('local') },
    { label: '<b>evil.test</b>', icon: 'server', run: () => ran.push('server') },
  ] }];
  menu.openFor({ role: 'assistant', text: 'x' }, { ...place(), lead });
  const wrap = menu.el.children[0];
  assert.equal(wrap.className, 'submenu');
  const [head, fly] = wrap.children;
  assert.equal(head.className, 'submenu-head');
  assert.equal(head.children[1].textContent, 'Save image as project');
  assert.equal(head.children[2].innerHTML, '<chevron-right>');
  assert.equal(fly.className, 'flyout');
  assert.deepEqual(fly.children.map(textOf), ['Locally', '<b>evil.test</b>']);
  assert.equal(fly.children[1].children[0].innerHTML, '<server>');
  fly.children[1].click();
  assert.deepEqual(ran, ['server']);
  assert.equal(menu.isOpen(), false);
});

test('opened right of centre, a flyout opens to the left', () => {
  const menu = createMsgMenu({ doc: msgDoc(), actions: {} });
  menu.openFor({ role: 'assistant', text: 'x' }, { ...place(300), lead: [{ label: 'S', icon: 'download', children: [] }] });
  assert.equal(menu.el.children[0].className, 'submenu open-left');
});
