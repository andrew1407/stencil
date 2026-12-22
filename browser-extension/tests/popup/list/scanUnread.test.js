// popup/list/scan.js in the panel rig: a re-scan that reads no page (the panel's own tab coming to
// front) draws the count, the list and the note together, the same state a later applyFilters draws;
// its note is the panel's one message and it keeps no earlier page to pin onto; and a scan that
// reads a page with no images ends its "Scanning…".
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';

const row = (src) => ({ kind: 'img', src, w: 10, h: 10, alt: '' });
const PANEL_TAB = { id: 2, url: 'chrome-extension://stencil-ext/src/sidepanel/sidepanel.html' };
const NONE_FOUND = '<li class="empty">No images found on this page.</li>';

let rig, scan, applyFilters, state, active, found;
const panel = () => ({
  count: rig.byId('count').textContent, list: rig.byId('list').innerHTML,
  status: rig.byId('status').textContent, filtered: state.filtered.length,
});

before(async () => {
  rig = installPopupRig({ page: 'src/sidepanel/sidepanel.html' });
  globalThis.chrome.tabs.query = async () => [active];
  globalThis.chrome.scripting.executeScript = async (call) => {
    if (call.args && found instanceof Error) throw found;
    return call.args ? [{ result: found }] : [{ result: false }];
  };
  const { editorMode } = await import('../../../src/popup/editor/handle.js');
  Object.assign(editorMode, { available: false, setEditorTab() {}, sourceTabs: () => [], refresh() {} });
  ({ scan } = await import('../../../src/popup/list/scan.js'));
  ({ applyFilters } = await import('../../../src/popup/list/filters.js'));
  ({ state } = await import('../../../src/popup/list/model.js'));
  await import('../../../src/popup/pin/actions.js');
});
after(() => rig.restore());

test('an unscannable re-scan empties the count with the rows, and a later redraw changes nothing', async () => {
  active = { id: 1, url: 'https://a.example/' };
  found = [row('https://a.example/one.png'), row('https://a.example/two.png')];
  await scan();
  // The rig's filter checkboxes stand unticked, so both rows are counted and none passes.
  assert.equal(rig.byId('count').textContent, '(0/2)');

  active = PANEL_TAB;
  await scan();
  const settled = panel();
  assert.deepEqual(settled, { count: '', list: '', status: 'This page can’t be scanned.', filtered: 0 });
  applyFilters();
  assert.deepEqual(panel(), settled);
});

test('a page that could not be read says so once: the status names it and the list adds no "No images found"', async () => {
  active = { id: 4, url: 'https://c.example/' };
  found = new Error('blocked');
  await scan();
  assert.equal(rig.byId('status').textContent, 'Could not read c.example (blocked).');
  assert.equal(rig.byId('list').innerHTML, '');
  applyFilters();
  assert.equal(rig.byId('list').innerHTML, '', 'a later redraw keeps it one message');
});

test('a page read with no images ends "Scanning…" and lists that none were found', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  active = { id: 3, url: 'https://b.example/' };
  found = [];
  await scan();
  assert.equal(rig.byId('list').innerHTML, NONE_FOUND);
  t.mock.timers.tick(1000);   // past the status line's fade
  assert.equal(rig.byId('status').textContent, '');
});

test('a URL dropped on an unscannable page is refused, not pinned onto the page scanned before', async () => {
  active = { id: 5, url: 'https://d.example/' };
  found = [row('https://d.example/one.png')];
  await scan();
  active = PANEL_TAB;
  await scan();
  rig.doc.fire('drop', {
    target: { closest: () => null }, preventDefault() {}, relatedTarget: null,
    dataTransfer: { types: ['text/uri-list'], getData: (t) => (t === 'text/uri-list' ? 'https://cdn.example/x.png' : '') },
  });
  for (let i = 0; i < 6; i++) await new Promise((r) => setImmediate(r));
  assert.deepEqual(rig.chrome.peek()['stencil-pinned'] || [], []);
  assert.match(rig.byId('status').textContent, /^Can’t pin here/);
  assert.equal(state.activeTabId, null, 'nor anything mounted on that page');
});
