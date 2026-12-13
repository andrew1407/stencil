// popup/list/scan.js in the panel rig: two scans racing over gated page reads, the older one
// answering last, and only the newer tab's list surviving; plus the turn token on its own.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { createScanTurns } from '../../../src/popup/list/scanTurns.js';

const gate = () => { let open; const p = new Promise((r) => { open = r; }); return { p, open }; };
const settle = async () => { for (let i = 0; i < 10; i++) await new Promise((r) => setImmediate(r)); };
const row = (src) => ({ kind: 'img', src, w: 10, h: 10, alt: '' });

test('an older scan that answers last never overwrites the newer tab\'s list', async () => {
  const rig = installPopupRig();
  const tabs = { 1: { id: 1, url: 'https://a.example/' }, 2: { id: 2, url: 'https://b.example/' } };
  const reads = { 1: gate(), 2: gate() };
  let active = tabs[1];
  globalThis.chrome.tabs.query = async () => [active];
  // The scan's own injected call is the gated read; the kit files and the highlight probe answer at once.
  globalThis.chrome.scripting.executeScript = async (call) => {
    if (!call.args) return [{ result: false }];
    await reads[call.target.tabId].p;
    return [{ result: [row(`${tabs[call.target.tabId].url}pic.png`)] }];
  };
  try {
    // The panel fills the editor-mode handle at boot; here it is a plain page, never an editor.
    const { editorMode } = await import('../../../src/popup/editor/handle.js');
    Object.assign(editorMode, { available: false, setEditorTab() {}, sourceTabs: () => [], refresh() {} });
    const { scan } = await import('../../../src/popup/list/scan.js');
    const { state } = await import('../../../src/popup/list/model.js');
    const first = scan();
    await settle();
    active = tabs[2];
    const second = scan();
    await settle();
    reads[2].open();
    await second;
    assert.deepEqual(state.all.map((r) => r.src), ['https://b.example/pic.png']);
    reads[1].open();
    await first;
    await settle();
    assert.deepEqual(state.all.map((r) => [r.src, r.sourceTabId]), [['https://b.example/pic.png', 2]]);
    assert.equal(state.activeUrl, 'https://b.example/');
  } finally { rig.restore(); }
});

test('a lone scan stays current; each begin retires the one before', () => {
  const turns = createScanTurns();
  const a = turns.begin();
  assert.equal(a(), true);
  const b = turns.begin();
  assert.equal(a(), false);
  assert.equal(b(), true);
});
