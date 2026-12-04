// The context menu's Close Project row (js/ui/ctx/actions.js wireCtxCloseProject): found inside the menu it was
// handed, it closes the menu first, then asks before closing the project open here.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { installDom } from '../../helpers/dom.js';

installMemoryStorage();
installDom({ autoCreateById: true }, { window: { addEventListener() {}, removeEventListener() {}, dispatchEvent: () => true } });
const { wireCtxCloseProject } = await import('../../../js/ui/ctx/actions.js');

test('the row is resolved through its own menu, closes it, then asks and closes the project', async () => {
  const log = [];
  const row = { addEventListener: (type, fn) => { row[type] = fn; } };
  const menu = { querySelector: (sel) => (sel === '#ctx-close-project' ? row : null) };
  const app = {
    activeProjectId: 'p1', storage: { store: { getMeta: () => ({ name: 'Plan' }) } },
    confirm: async (msg) => { log.push(['ask', /Plan/.test(msg)]); return true; },
    closeProject: (id) => log.push(['close', id]),
  };
  wireCtxCloseProject(app, { menu, closeMenu: () => log.push(['menu shut']) });
  row.click();
  await new Promise((r) => setImmediate(r));
  assert.deepEqual(log, [['menu shut'], ['ask', true], ['close', 'p1']]);
  assert.doesNotThrow(() => wireCtxCloseProject(app, { menu: { querySelector: () => null }, closeMenu() {} }), 'a menu without the row wires nothing');
});
