// A selector row dragged out of its list (js/ui/drag/listItemDrag.js over iconDrag.js): its ghost
// wears the row as the list shows it — the menu's opaque background under the row's own fill, its
// text colour and corners — at full opacity, while a toolbar button's ghost keeps its see-through look.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

const doc = installDom();
const win = createStubElement('window');
globalThis.window = win;
doc.elementFromPoint = () => null;
globalThis.getComputedStyle = (el) => el.look ?? { backgroundColor: 'rgba(0, 0, 0, 0)' };
const { alphaOf, layersOf, rowLook } = await import('../../../js/ui/drag/look/row.js');
const { listItemDrop } = await import('../../../js/ui/drag/listItemDrag.js');
const { wireCanvasDrop } = await import('../../../js/ui/drag/canvasDrop.js');
const { wireIconDrag, GHOST_OPACITY } = await import('../../../js/ui/drag/iconDrag.js');

test('alphaOf reads every form a computed colour takes', () => {
  const cases = [['transparent', 0], ['', 0], ['rgb(1, 2, 3)', 1], ['rgba(1, 2, 3, 0.5)', 0.5],
    ['rgba(0, 0, 0, 0)', 0], ['color(srgb 0.1 0.2 0.3 / 0.18)', 0.18], ['oklab(0.5 0.1 0.1 / 40%)', 0.4],
    ['color(srgb 0.1 0.2 0.3)', 1]];
  for (const [css, a] of cases) assert.equal(alphaOf(css), a, css);
});

const chain = (...looks) => {
  let parent = null;
  const nodes = looks.reverse().map((look) => {
    const n = { nodeType: 1, look, parentElement: parent };
    parent = n;
    return n;
  });
  return nodes.at(-1);
};
const ROW = { backgroundColor: 'rgba(0, 0, 0, 0)', color: 'rgb(230, 230, 230)', borderRadius: '5px', paddingLeft: '9px' };

test('a plain row takes the menu\'s opaque colour, its own text and corners, at opacity 1', () => {
  const li = chain(ROW, { backgroundColor: 'rgb(30, 32, 40)' }, { backgroundColor: 'rgb(255, 255, 255)' });
  const look = rowLook(li);
  assert.deepEqual([look.backgroundColor, look.backgroundImage, look.opacity], ['rgb(30, 32, 40)', 'none', '1']);
  assert.deepEqual([look.color, look.borderRadius, look.paddingLeft], ['rgb(230, 230, 230)', '5px', '9px']);
});

test('translucent fills stack, the row\'s on top, over the first opaque one; none opaque falls to Canvas', () => {
  const sel = 'color(srgb 0.5 0.2 0.9 / 0.18)';
  const glass = 'rgba(20, 20, 20, 0.6)';
  const li = chain({ ...ROW, backgroundColor: sel }, { backgroundColor: glass }, { backgroundColor: 'rgb(9, 9, 9)' });
  const look = rowLook(li);
  assert.equal(look.backgroundColor, 'rgb(9, 9, 9)');
  assert.equal(look.backgroundImage, `linear-gradient(${sel}, ${sel}), linear-gradient(${glass}, ${glass})`);
  assert.equal(rowLook(chain(ROW, { backgroundColor: glass })).backgroundColor, 'Canvas');
});

test('layersOf splits at the top level only', () => {
  assert.deepEqual(layersOf('linear-gradient(rgb(1, 2, 3), rgba(0, 0, 0, 0.5)), url("a.png")'),
    ['linear-gradient(rgb(1, 2, 3), rgba(0, 0, 0, 0.5))', 'url("a.png")']);
  assert.deepEqual(layersOf('none'), []);
});

test('a menu\'s gradient rides under the row\'s fill, sized to the menu and placed where the row sits in it', () => {
  const grad = 'linear-gradient(rgb(240, 240, 240), rgb(200, 200, 200))';
  const hover = 'rgba(0, 0, 0, 0.1)';
  const li = chain({ ...ROW, backgroundColor: hover },
    { backgroundColor: 'rgb(220, 220, 220)', backgroundImage: grad, backgroundSize: 'auto', backgroundPosition: '0% 0%',
      backgroundRepeat: 'no-repeat', backgroundOrigin: 'padding-box', borderTopWidth: '1px', borderLeftWidth: '1px',
      borderRightWidth: '1px', borderBottomWidth: '1px' });
  li.getBoundingClientRect = () => ({ left: 15, top: 70, width: 100, height: 24 });
  li.parentElement.getBoundingClientRect = () => ({ left: 10, top: 20, width: 122, height: 302 });
  const look = rowLook(li);
  assert.equal(look.backgroundColor, 'rgb(220, 220, 220)');
  assert.equal(look.backgroundImage, `linear-gradient(${hover}, ${hover}), ${grad}`);
  assert.equal(look.backgroundSize, 'auto, 120px 300px');
  assert.equal(look.backgroundPosition, '0px 0px, -4px -49px');
  assert.equal(look.backgroundRepeat, 'repeat, no-repeat');
  assert.deepEqual([look.backgroundOrigin, look.backgroundClip, look.opacity], ['border-box', 'border-box', '1']);
});

test('a centred gradient of its own size and a row\'s own gradient are placed by their percentages', () => {
  const bar = 'linear-gradient(to right, red, blue)';
  const li = chain({ ...ROW, backgroundImage: bar, backgroundSize: '50% 100%', backgroundPosition: '50% 0%',
    backgroundOrigin: 'border-box' }, { backgroundColor: 'rgb(9, 9, 9)' });
  li.getBoundingClientRect = () => ({ left: 0, top: 0, width: 100, height: 20 });
  const look = rowLook(li);
  assert.deepEqual([look.backgroundImage, look.backgroundSize, look.backgroundPosition], [bar, '50px 20px', '25px 0px']);
});

const copy = () => {
  const attrs = new Map();
  const classes = new Set();
  classes.remove = (...c) => c.forEach((x) => classes.delete(x));
  return { style: {}, classList: classes, querySelectorAll: () => [], remove() {},
    setAttribute: (k, v) => attrs.set(k, v), removeAttribute: (k) => attrs.delete(k), hasAttribute: (k) => attrs.has(k) };
};
const RECT = { left: 0, top: 0, right: 80, bottom: 24, width: 80, height: 24 };
const pointer = (x, y) => ({ pointerId: 1, isPrimary: true, button: 0, pointerType: 'mouse', clientX: x, clientY: y });
const ghostOf = (el) => {
  el.dispatch('pointerdown', pointer(10, 10));
  win.dispatch('pointermove', pointer(300, 300));
  const ghost = [...(doc.body.children ?? doc.body.childNodes ?? [])].findLast((n) => n.hasAttribute?.('data-drag-ghost'));
  const style = { ...ghost.style };
  win.dispatch('pointerup', pointer(300, 300));
  return style;
};

test('the dragged row\'s ghost is opaque on the menu\'s colour; a button\'s stays see-through', async () => {
  const menu = createStubElement('ul');
  menu.look = { backgroundColor: 'rgb(30, 32, 40)' };
  const li = createStubElement('li', { getBoundingClientRect: () => RECT, setPointerCapture() {}, cloneNode: () => copy() });
  li.look = ROW;
  li.parentElement = menu;
  li.nodeType = 1;
  menu.nodeType = 1;
  const vp = createStubElement('div');
  const app = { canvas: { closest: () => vp }, zoomPan: { viewAnchor: () => null }, settings: { preview() {} }, renderer: { redraw() {} } };
  wireCanvasDrop(li, listItemDrop(app, li, 'imageFilter', 'invert'));
  const row = ghostOf(li);
  assert.deepEqual([row.backgroundColor, row.opacity, row.color], ['rgb(30, 32, 40)', '1', 'rgb(230, 230, 230)']);
  const btn = createStubElement('button', { getBoundingClientRect: () => RECT, setPointerCapture() {}, cloneNode: () => copy() });
  wireIconDrag(btn, {});
  const plain = ghostOf(btn);
  assert.deepEqual([plain.backgroundColor, plain.opacity], [undefined, String(GHOST_OPACITY)]);
  await new Promise((r) => setTimeout(r, 0));
});
