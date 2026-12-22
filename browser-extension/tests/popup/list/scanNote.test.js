// popup/list/scan.js in the panel rig, in editor mode over ticked pages: a partial read's note stands
// over the rows it drew, through a filter redraw and a passing status, until a scan that reads every page.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';

const EDITOR_TAB = { id: 1, url: 'http://localhost:8080/' };
const PAGES = { 5: { id: 5, url: 'https://a.example/' }, 6: { id: 6, url: 'https://b.example/' } };
const NOTE = 'Couldn’t read 1 of the ticked pages.';
const row = (src) => ({ kind: 'img', src, w: 10, h: 10, alt: '' });

let rig, scan, applyFilters, statusEl, state, blocked;
const status = () => rig.byId('status').textContent;

before(async () => {
  rig = installPopupRig({ page: 'src/sidepanel/sidepanel.html' });
  // Plain images in a ticked PNG pill pass the filters, so the scan draws rows.
  rig.byId('f-img').checked = true;
  const png = { value: 'png', checked: true, addEventListener() {} };
  rig.byId('f-formats').querySelectorAll = () => [png];
  globalThis.chrome.tabs.query = async () => [EDITOR_TAB];
  globalThis.chrome.tabs.get = async (id) => PAGES[id];
  globalThis.chrome.scripting.executeScript = async (call) => {
    if (!call.args) return [{ result: false }];
    if (blocked.has(call.target.tabId)) throw new Error('blocked');
    return [{ result: [row(`${PAGES[call.target.tabId].url}pic.png`)] }];
  };
  const { editorMode } = await import('../../../src/popup/editor/handle.js');
  Object.assign(editorMode, {
    available: true, isLiveEditor: async () => true, setEditorTab() {}, refresh() {},
    sourceTabs: () => [{ tabId: 5 }, { tabId: 6 }],
  });
  ({ scan } = await import('../../../src/popup/list/scan.js'));
  ({ applyFilters } = await import('../../../src/popup/list/filters.js'));
  ({ statusEl } = await import('../../../src/popup/panelDom.js'));
  ({ state } = await import('../../../src/popup/list/model.js'));
});
after(() => rig.restore());

test('a partial read keeps its note over the rows until a full read', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  blocked = new Set([6]);
  await scan();
  assert.deepEqual(state.filtered.map((r) => r.src), ['https://a.example/pic.png'], 'the read page draws its row');
  t.mock.timers.tick(1000);   // past the status line's fade
  assert.equal(status(), NOTE);

  applyFilters();
  t.mock.timers.tick(1000);
  assert.equal(status(), NOTE, 'a filter redraw keeps it');

  statusEl.textContent = 'Saved to server.example.';
  applyFilters();
  t.mock.timers.tick(1000);
  assert.equal(status(), NOTE, 'a passing status gives way to it');

  blocked = new Set();
  await scan();
  t.mock.timers.tick(1000);
  assert.equal(status(), '', 'a full read ends it');
});
