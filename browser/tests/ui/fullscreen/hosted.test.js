// The fullscreen strips show the live tool rows and points list (js/ui/fullscreen/hosted.js): moved in on entry,
// home on exit to the very place they left, so a gate written in the mode lands on the control on screen.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { hostIn, dressPointsList, isHosted } from '../../../js/ui/fullscreen/hosted.js';

// `node` between two siblings under `parent`, as it stands in the page.
const placed = () => {
  const parent = createStubElement('div');
  const [before, node, after] = ['p', 'div', 'p'].map((tag) => createStubElement(tag));
  parent.append(before, node, after);
  node.nextSibling = after;
  return { parent, before, node, after };
};

test('hostIn moves the node into the strip and back to its own place, once', () => {
  const { parent, before, node, after } = placed();
  const strip = createStubElement('div');
  const back = hostIn(node, strip);
  assert.deepEqual(strip.children, [node]);
  assert.deepEqual(parent.children, [before, after]);
  back();
  assert.deepEqual(parent.children, [before, node, after], 'between the same two siblings');
  assert.deepEqual(strip.children, []);
  back();
  assert.deepEqual(parent.children, [before, node, after], 'a second move back changes nothing');
});

test('hostIn puts a node back last when the sibling it stood before has gone', () => {
  const { parent, before, node, after } = placed();
  const back = hostIn(node, createStubElement('div'));
  after.remove();
  back();
  assert.deepEqual(parent.children, [before, node]);
});

test('hostIn without a node or a strip moves nothing and returns a no-op', () => {
  const strip = createStubElement('div');
  hostIn(null, strip)();
  const { parent, node } = placed();
  hostIn(node, null)();
  assert.deepEqual(strip.children, []);
  assert.ok(parent.children.includes(node));
});

test('the dress runs on the way in and is undone before the move back', () => {
  const { parent, node } = placed();
  const seen = [];
  const back = hostIn(node, createStubElement('div'), (n) => {
    seen.push(['dress', n.parentNode === parent]);
    return () => seen.push(['undress', n.parentNode === parent]);
  });
  back();
  assert.deepEqual(seen, [['dress', true], ['undress', false]], 'dressed at home, undressed still in the strip');
});

// The live points panel, folded mid-flight, its chevron shown and its own inline room set.
const pointsPanel = () => {
  const chevron = createStubElement('button', { id: 'toggle-coord-panel' });
  const panel = createStubElement('div', {
    id: 'coord-panel', querySelector: (sel) => (sel === '#toggle-coord-panel' ? chevron : null),
  });
  panel.classList.add('coordinates-panel', 'coord-collapsed', 'coord-veiled', 'surface-forming');
  panel.style.maxHeight = '612px';
  panel.style.minWidth = '';
  return { panel, chevron };
};

test('the strip wears the points panel open, still and chevronless, as the copy it replaces did', () => {
  const { panel, chevron } = pointsPanel();
  dressPointsList(panel);
  assert.deepEqual([...panel.classes], ['coordinates-panel'], 'no fold, no flight');
  assert.equal(chevron.style.display, 'none', 'the strip hides on its own');
  assert.deepEqual(['minWidth', 'maxWidth', 'maxHeight', 'marginTop', 'background'].map((k) => panel.style[k]),
    ['0', '100%', '100%', '0', 'transparent']);
});

test('undressed, the panel has its own inline room and its fold back; a flight it was in is not replayed', () => {
  const { panel, chevron } = pointsPanel();
  chevron.style.display = '';
  const undress = dressPointsList(panel);
  undress();
  assert.deepEqual([...panel.classes].sort(), ['coord-collapsed', 'coordinates-panel']);
  assert.equal(panel.style.maxHeight, '612px');
  assert.equal(panel.style.maxWidth, '');
  assert.equal(chevron.style.display, '');
});

test('isHosted: a node under either strip stands there, any other in its own place', () => {
  const inStrip = createStubElement('button', { closest: (sel) => (sel.includes('#fs-controls-panel') ? {} : null) });
  assert.equal(isHosted(inStrip), true);
  assert.equal(isHosted(createStubElement('button')), false);
  assert.equal(isHosted(null), false);
});

// The layer over a page holding the live rows and list: entry moves them, exit brings them home.
test('the layer moves the live rows and list into the strips for the mode and home when it ends', async () => {
  const doc = installDom({}, {
    window: { innerWidth: 1000, innerHeight: 700, addEventListener() {} },
    requestAnimationFrame: () => 1,
  });
  for (const id of ['fs-controls-panel', 'fs-points-panel', 'fs-top-trigger', 'fs-right-trigger',
    'fullscreen-toggle', 'canvas-viewport']) doc.register(id, doc.createElement('div'));
  const body = doc.register('controls-body', doc.createElement('div'));
  const controls = doc.createElement('div');
  body.appendChild(controls);
  const main = doc.createElement('div');
  const { panel } = pointsPanel();
  main.appendChild(panel);
  doc.register('coord-panel', panel);
  doc.querySelector = (sel) => (sel === '#controls-body .controls' ? controls : null);
  try {
    const { StencilFullscreenLayer } = await import('../../../js/ui/fullscreen/layer.js');
    const app = { image: null, zoomPan: { syncViewportHeight() {} } };
    new StencilFullscreenLayer().wire(app);
    app.toggleFullscreen('window');
    assert.equal(controls.parentNode, doc.getElementById('fs-controls-panel'), 'the strip holds the live rows');
    assert.equal(panel.parentNode, doc.getElementById('fs-points-panel'), 'the list holds the live panel');
    assert.ok(!panel.classList.contains('coord-collapsed'));
    app.toggleFullscreen('window');
    assert.equal(controls.parentNode, body, 'home again');
    assert.equal(panel.parentNode, main);
    assert.ok(panel.classList.contains('coord-collapsed'), 'folded as it was left');
    app.toggleFullscreen('window');
    app.toggleFullscreen('window');
    assert.deepEqual([body.children.length, main.children.length], [1, 1], 'a second round leaves one of each');
  } finally {
    doc.restore();
  }
});
