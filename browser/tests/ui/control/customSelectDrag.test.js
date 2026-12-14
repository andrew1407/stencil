// An enhanced select's rows under the pointer (js/ui/control/customSelect.js): resting on a row
// previews it only while "Preview on hover in selectors" is on, read live; a row dragged out onto
// the canvas (js/ui/drag/listItemDrag.js) previews there in either mode, the list staying open
// until a drop on the canvas picks the row, and a drop anywhere else, or of the value already held, changes nothing.
import { test, mock } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const element = (tag) => {
  const memo = new Map();
  const node = createStubElement(tag, {
    querySelector: (sel) => memo.get(sel) ?? memo.set(sel, node.appendChild(element('span'))).get(sel),
    click: () => node.dispatch('click', { preventDefault() {} }),
    querySelectorAll: (sel) => (sel === '.accent-dd-opt' ? node.children.filter((c) => c.classList.contains('accent-dd-opt')) : []),
  });
  return node;
};
installDom({ createElement: element }, {
  window: { innerWidth: 1200, innerHeight: 800, addEventListener() {}, removeEventListener() {} },
  HTMLSelectElement: class { get value() { return this._value; } set value(v) { this._value = v; } },
});
const { enhanceSelect } = await import('../../../js/ui/control/customSelect.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { createIconDrag } = await import('../../../js/ui/drag/iconDrag.js');
const { canvasDropHooks } = await import('../../../js/ui/drag/canvasDrop.js');
const { listItemDrop } = await import('../../../js/ui/drag/listItemDrag.js');

const build = (opts = {}) => {
  const host = element('div');
  const select = host.appendChild(element('select'));
  const picked = [];
  Object.assign(select, { _value: 'none', options: ['none', 'bw', 'sepia'].map((v) => ({ value: v, textContent: v })) });
  select.dispatchEvent = () => picked.push(select._value);
  const rows = new Map();
  enhanceSelect(select, { ...opts, dragOut: (li, v, st) => rows.set(v, { li, st }) });
  const [trigger, menu] = select.parentNode.children.slice(-2);
  trigger.dispatch('click', { preventDefault() {} });
  return { menu, picked, rows, row: (v) => menu.children.find((li) => li.dataset.value === v) };
};

test('resting on a row previews it only while the setting is on, and the toggle is read live', () => {
  mock.timers.enable({ apis: ['setTimeout'] });
  try {
    const shown = [];
    const { row } = build({ preview: (v) => shown.push(v) });
    setMotionPrefs({ hoverPreview: true });
    row('bw').dispatch('pointerenter', {});
    mock.timers.tick(constants.DEBOUNCE.previewHoverMs);
    assert.deepEqual(shown, ['bw']);
    setMotionPrefs({ hoverPreview: false });
    row('sepia').dispatch('pointerenter', {});
    mock.timers.tick(constants.DEBOUNCE.previewHoverMs * 2);
    assert.deepEqual(shown, ['bw'], 'off: hovering previews nothing');
    row('sepia').click();
    setMotionPrefs({ hoverPreview: true });
  } finally { mock.timers.reset(); }
});

const ICON = { left: 0, top: 0, right: 40, bottom: 20 };
const dragRig = (imageFilter = 'none') => {
  const list = build();
  const vp = createStubElement('div');
  const page = createStubElement('div');
  const app = { imageFilter, canvas: { closest: () => vp }, settings: { preview: (k, v) => { app[k] = v; } },
    renderer: { redraw() {} }, zoomPan: { viewAnchor: () => null } };
  const { li, st } = list.rows.get('sepia');
  const m = createIconDrag({
    ...canvasDropHooks(listItemDrop(app, li, 'imageFilter', 'sepia', { calm: () => st.restorePreview() })),
    originRect: () => ICON,
    targetAt: (x) => (x >= 400 ? vp : page),
  });
  return { ...list, app, m };
};

test('a row dragged out previews over the canvas, the list stays open, and a drop elsewhere changes nothing', () => {
  setMotionPrefs({ hoverPreview: false });
  const { menu, picked, app, m } = dragRig();
  m.press(10, 10);
  m.move(500, 300);
  assert.equal(app.imageFilter, 'sepia', 'previewed over the canvas, the setting off');
  assert.equal(menu.hidden, false, 'the list stays open during the drag');
  m.move(200, 300);
  assert.equal(app.imageFilter, 'none', 'taken back on leaving');
  m.move(500, 300);
  m.release(200, 300);
  assert.equal(app.imageFilter, 'none');
  assert.deepEqual(picked, []);
  assert.equal(menu.hidden, false, 'still open after a drop elsewhere');
  setMotionPrefs({ hoverPreview: true });
});

test('a row dropped on the canvas is picked as a click picks it, and the list closes', () => {
  const { menu, picked, app, m } = dragRig();
  m.press(10, 10);
  m.move(500, 300);
  m.release(500, 300);
  assert.equal(app.imageFilter, 'none', 'the preview is taken back before the pick commits');
  assert.deepEqual(picked, ['sepia']);
  assert.equal(menu.hidden, true);
});

test('a row the editor already holds, dropped on the canvas, is not picked again', () => {
  const { picked, app, m } = dragRig('sepia');
  m.press(10, 10);
  m.move(500, 300);
  assert.equal(app.imageFilter, 'sepia', 'the hover preview shows no change');
  m.release(500, 300);
  assert.equal(app.imageFilter, 'sepia');
  assert.deepEqual(picked, [], 'no change event');
});
