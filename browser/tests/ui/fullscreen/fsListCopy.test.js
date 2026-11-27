// The fullscreen points list is a copy of the live coord panel (js/ui/fullscreen/clones.js): each copy is
// handed to the live tables' own handlers, so a delete, a pick or a rename made in it acts (user report: a
// point could not be removed there), keeps the list's scroll, and is not replaced under a field being typed.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { dropTypingHolds, populateFsPoints } from '../../../js/ui/fullscreen/clones.js';

const coordTree = () => {
  const kids = (el) => el.children.flatMap((c) => [c, ...kids(c)]);
  const withQueries = (el) => Object.assign(el, {
    querySelectorAll: (sel) => (sel === '[id]' ? kids(el).filter((k) => k.id) : []),
    querySelector: (sel) => kids(el).find((k) => sel === `#${k.id}`) ?? null,
  });
  const root = withQueries(createStubElement('div', { id: 'coord-panel' }));
  for (const id of ['coord-tab-points', 'coord-tab-lines', 'coordinates-body', 'lines-body'])
    root.appendChild(withQueries(createStubElement('tbody', { id })));
  return root;
};

// A host whose clearing drops its rows and its scroll, as a real one does once it has no height.
const listHost = () => {
  const host = createStubElement('div');
  Object.defineProperty(host, 'innerHTML', { set() { host.children.length = 0; host.scrollTop = 0; } });
  return host;
};

const setup = (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  doc.register('coord-panel', createStubElement('div', { cloneNode: () => coordTree() }));
  for (const id of ['coord-tab-points', 'coord-tab-lines']) doc.register(id, createStubElement('button', { click() {} }));
  const wired = [];
  const host = listHost();
  const fill = () => populateFsPoints(host, (copy) => wired.push(copy));
  return { doc, host, wired, fill };
};

test('every copy is handed to the live handlers, its points and lines bodies under their prefixed ids', (t) => {
  const { host, wired, fill } = setup(t);
  fill();
  fill();
  assert.equal(wired.length, 2);
  assert.equal(wired[1], host.children.at(-1), 'the copy on screen, not a stale one');
  assert.ok(wired[1].querySelector('#fs-clone-coordinates-body'));
  assert.ok(wired[1].querySelector('#fs-clone-lines-body'));
  wired[1].querySelector('#fs-clone-coord-tab-lines').dispatch('click');
  assert.equal(wired.length, 3, 'a tab switch re-copies and wires the new copy too');
});

test('a fresh copy keeps the list where it was scrolled', (t) => {
  const { host, fill } = setup(t);
  fill();
  host.scrollTop = 140;
  fill();
  assert.equal(host.scrollTop, 140);
});

test('a field typed in the copy holds it until Enter, Escape or a blur, then one fresh copy follows', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { doc, host, wired, fill } = setup(t);
  fill();
  const field = createStubElement('input');
  host.children.at(-1).appendChild(field);
  doc.activeElement = field;
  fill();
  fill();
  assert.equal(wired.length, 1, 'the copy under the field stays');
  host.dispatch('keydown', { key: 'a' });
  t.mock.timers.tick(0);
  assert.equal(wired.length, 1, 'typing is no release');
  host.dispatch('keydown', { key: 'Enter' });
  t.mock.timers.tick(0);
  assert.equal(wired.length, 2);
  assert.equal((host.listeners.keydown ?? []).length + (host.listeners.focusout ?? []).length, 0, 'the hold lets go of the list');
  doc.activeElement = null;
  fill();
  assert.equal(wired.length, 3, 'with nothing typed, a change copies at once');
});

test('the screen left with a field still focused: the hold lets go, nothing refreshed after', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const { doc, host, wired, fill } = setup(t);
  fill();
  const field = createStubElement('input');
  host.children.at(-1).appendChild(field);
  doc.activeElement = field;
  fill();
  dropTypingHolds();
  t.mock.timers.tick(0);
  assert.equal((host.listeners.keydown ?? []).length + (host.listeners.focusout ?? []).length, 0);
  host.dispatch('focusout', {});
  t.mock.timers.tick(0);
  assert.equal(wired.length, 1, 'a later blur refreshes no copy of a gone screen');
});
