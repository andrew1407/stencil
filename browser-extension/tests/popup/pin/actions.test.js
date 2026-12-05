// popup/pin/actions.js in the side-panel rig: a row's pin writes the (site, source) pin the other
// surfaces read, a toggle undoes it, and a URL dropped on the list pins it — reusing a scanned
// row, refusing a page that cannot be scanned, and never claiming a pin storage refused.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';

const PAGE = 'https://site.example/page';
let rig, state, actions;
const settle = async () => { for (let i = 0; i < 6; i++) await new Promise((r) => setImmediate(r)); };
const pins = () => rig.chrome.peek()['stencil-pinned'] || [];
const drop = (url, extra = {}) => rig.doc.fire('drop', {
  target: { closest: () => null }, preventDefault() {}, relatedTarget: null,
  dataTransfer: { types: ['text/uri-list'], getData: (t) => (t === 'text/uri-list' ? url : '') }, ...extra,
});

before(async () => {
  rig = installPopupRig({ page: 'src/sidepanel/sidepanel.html', sync: { showPinned: true } });
  actions = await import('../../../src/popup/pin/actions.js');
  ({ state } = await import('../../../src/popup/list/model.js'));
});
after(() => rig.restore());

test('pinning a row stores it under the row\'s own page, and the toggle takes it back', async () => {
  state.activeUrl = PAGE;
  const image = { src: 'https://cdn.example/a.png', kind: 'img', name: 'a.png', resource: 'https://other.example/x' };
  await actions.setPinnedState(image, true);
  assert.equal(image.pinned, true);
  assert.deepEqual(pins().map((p) => [p.site, p.source]), [['https://other.example', 'https://cdn.example/a.png']]);
  await actions.togglePin(image);
  assert.equal(image.pinned, false);
  assert.deepEqual(pins(), []);
});

test('a dropped URL matching a scanned row pins that row; an unknown one becomes a pinned row', async () => {
  state.activeUrl = PAGE;
  const row = { src: 'https://cdn.example/b.png', kind: 'img', name: 'b.png', resource: PAGE };
  state.all = [row];
  drop('https://cdn.example/b.png');
  await settle();
  assert.equal(row.pinned, true);
  drop('https://cdn.example/new.png');
  await settle();
  assert.ok(state.all.some((im) => im.src === 'https://cdn.example/new.png' && im.pinned));
  assert.ok(pins().some((p) => p.source === 'https://cdn.example/new.png' && p.site === 'https://site.example'));
  assert.match(rig.byId('status').textContent, /^Pinned: /);
});

test('a page that cannot be scanned takes no pin, and a drag from the panel itself is not a drop', async () => {
  state.activeUrl = '';
  const before = pins().length;
  drop('https://cdn.example/c.png');
  await settle();
  assert.equal(pins().length, before);
  assert.match(rig.byId('status').textContent, /can’t pin here/i);
  state.activeUrl = PAGE;
  drop('https://cdn.example/d.png', { dataTransfer: { types: ['application/x-stencil-drag', 'text/uri-list'], getData: () => 'https://cdn.example/d.png' } });
  await settle();
  assert.equal(pins().some((p) => p.source === 'https://cdn.example/d.png'), false);
});

test('a pin storage refused is withdrawn and said so', async () => {
  state.activeUrl = PAGE;
  const realSet = chrome.storage.local.set;
  chrome.storage.local.set = async () => { throw new Error('quota'); };
  try {
    drop('https://cdn.example/e.png');
    await settle();
    assert.equal(state.all.some((im) => im.src === 'https://cdn.example/e.png'), false);
    assert.match(rig.byId('status').textContent, /Couldn’t save the pin/);
  } finally { chrome.storage.local.set = realSet; }
});

test('dragging over the list cues the drop only for a URL payload', () => {
  const list = rig.byId('list');
  const over = (types) => rig.doc.fire('dragover', { target: { closest: () => null }, preventDefault() {}, dataTransfer: { types } });
  over(['Files']);
  assert.equal(list.classList.contains('drag-over'), false);
  over(['text/uri-list']);
  assert.equal(list.classList.contains('drag-over'), true);
  rig.doc.fire('dragend');
  assert.equal(list.classList.contains('drag-over'), false);
});
