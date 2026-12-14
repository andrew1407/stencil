// Download, share and make-a-copy dragged off the toolbar (js/ui/popup/pointMenu.js over
// triggerMenu.js and control/dropdownMenu.js): released away, the icon's own list opens with its
// top-left corner on the release point, the rows its double-click shows; released back on the
// icon, or Escape mid-drag, opens nothing; a disabled icon or one with no picture does not drag.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

const doc = installDom();
const win = createStubElement('window', { innerWidth: 1200, innerHeight: 800 });
globalThis.window = win;
doc.elementFromPoint = () => null;
doc.querySelector = () => null;
const { wireIconDrag } = await import('../../../js/ui/drag/iconDrag.js');
const { pointMenuDragHooks, pointMenuFor } = await import('../../../js/ui/popup/pointMenu.js');
const { wireCopyProjectMenu } = await import('../../../js/ui/toolbar/copyMenu.js');
const { wireExportOptionsMenu } = await import('../../../js/ui/export/optionsMenu.js');

const ICON = { left: 10, top: 10, right: 40, bottom: 40, width: 30, height: 30 };
const pointer = (x, y) => ({ pointerId: 1, isPrimary: true, button: 0, pointerType: 'mouse', clientX: x, clientY: y });
const tick = () => new Promise((r) => setTimeout(r, 0));

const makeTrigger = () => {
  let menu = null;
  const el = doc.createElement('button');
  Object.assign(el, {
    insertAdjacentElement: (_pos, node) => { menu = node; },
    matches: () => false,
    contains: (t) => t === el,
    setPointerCapture() {},
    getBoundingClientRect: () => ICON,
  });
  wireIconDrag(el, { ...pointMenuDragHooks(el), ghost: false });
  return { el, menuOf: () => menu };
};
const drag = (el, to, end = 'pointerup') => {
  el.dispatch('pointerdown', pointer(20, 20));
  win.dispatch('pointermove', pointer(to.x, to.y));
  if (end === 'Escape') win.dispatch('keydown', { key: 'Escape', preventDefault() {}, stopImmediatePropagation() {} });
  win.dispatch('pointerup', pointer(to.x, to.y));
};
const rowsOf = (menu) => menu.children.map((r) => r.innerHTML);
const close = () => doc.dispatch('keydown', { key: 'Escape', stopPropagation() {} });

test('make a copy dropped away opens its list at the release point, the rows its click shows', async () => {
  const { el, menuOf } = makeTrigger();
  wireCopyProjectMenu(el, { image: {} });
  el.dispatch('click');
  const shown = rowsOf(menuOf());
  close(menuOf());
  assert.equal(menuOf().hidden, true);
  drag(el, { x: 300, y: 400 });
  await tick();
  const menu = menuOf();
  assert.equal(menu.hidden, false, 'the drop opened the list');
  assert.deepEqual([menu.style.left, menu.style.top], ['300px', '400px'], 'its top-left corner on the release point');
  assert.deepEqual(rowsOf(menu), shown);
  assert.equal(menu.style.transformOrigin, '0px 0px', 'it grows out of the release point');
  close(menu);
  assert.equal(menu.hidden, true, 'Escape shuts it as it shuts the popover');
});

test('download dropped away opens the double-click list there, hotkey hints and all', async () => {
  const { el, menuOf } = makeTrigger();
  const app = { image: {}, imageFilter: 'sepia', lines: [{ points: [] }] };
  wireExportOptionsMenu(el, app, { run() {}, currentIcon: 'download', hotkeyIds: { current: 'saveImage' } });
  el.dispatch('dblclick', { preventDefault() {} });
  const shown = rowsOf(menuOf());
  close(menuOf());
  menuOf().children.length = 0;   // the stub's innerHTML = '' keeps its children; the real one empties the list
  drag(el, { x: 1190, y: 790 });
  await tick();
  assert.equal(menuOf().hidden, false);
  assert.deepEqual(rowsOf(menuOf()), shown);
  assert.ok(shown.length >= 3 && shown.some((h) => h.includes('ctx-hotkey')), 'the hotkey hint rides along');
  assert.deepEqual([menuOf().style.left, menuOf().style.top], ['1190px', '790px']);
  close(menuOf());
});

test('released back on the icon, or Escape mid-drag, opens nothing', async () => {
  const { el, menuOf } = makeTrigger();
  wireCopyProjectMenu(el, { image: {} });
  el.dispatch('pointerdown', pointer(20, 20));
  win.dispatch('pointermove', pointer(300, 300));
  win.dispatch('pointerup', pointer(25, 25));
  await tick();
  assert.equal(menuOf().hidden, true, 'back on the icon is a cancel');
  drag(el, { x: 300, y: 400 }, 'Escape');
  await tick();
  assert.equal(menuOf().hidden, true, 'Escape mid-drag drops nothing');
});

test('a disabled icon, or one with no picture, does not drag', async () => {
  const { el, menuOf } = makeTrigger();
  const app = { image: null };
  wireCopyProjectMenu(el, app);
  drag(el, { x: 300, y: 400 });
  await tick();
  assert.equal(menuOf().hidden, true, 'no picture refuses the drag');
  assert.equal(pointMenuFor(el).canOpen(), false);
  app.image = {};
  el.disabled = true;
  drag(el, { x: 300, y: 400 });
  await tick();
  assert.equal(menuOf().hidden, true, 'a disabled icon takes no drag');
});

test('the hooks refuse a trigger with no list and open the registered one at the drop', () => {
  const calls = [];
  const menu = { canOpen: () => true, openAt: (p) => calls.push(p) };
  const hooks = pointMenuDragHooks({}, () => menu);
  assert.equal(hooks.start(), true);
  hooks.drop({ x: 5, y: 6, overOrigin: false, target: null });
  assert.deepEqual(calls, [{ x: 5, y: 6 }]);
  assert.equal(pointMenuDragHooks({}, () => null).start(), false);
});
