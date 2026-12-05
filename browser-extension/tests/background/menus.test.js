// The context menu across worker starts (src/background/menus.js): a wake rebuilds it only when
// this browser session has none, and a probe that lands mid-rebuild updates the menu after it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../helpers/chromeStub.js';

const rig = (session) => {
  const stub = installChromeStub({ session });
  const log = [];
  let finishRemove = null;
  chrome.tabs = { onRemoved: { addListener() {} } };
  chrome.contextMenus = {
    removeAll: (cb) => { log.push('removeAll'); finishRemove = cb; },
    create: () => { log.push('create'); },
    update: (id) => { log.push(`update:${id}`); },
  };
  return { stub, log, finish: () => finishRemove && finishRemove() };
};
const load = (n) => import(`../../src/background/menus.js?m=${n}`);

test('a wake in a session that already built the menu leaves it alone', async () => {
  const { stub, log } = rig({ 'stencil-menus-built': true });
  try {
    const menus = await load(1);
    await menus.ensureMenus();
    assert.ok(!log.includes('removeAll') && !log.includes('create'));
    assert.equal(menus.menusPending, false);
  } finally { stub.restore(); }
});

test('a session with no menu builds it once, and marks it built', async () => {
  const { stub, log, finish } = rig({});
  try {
    const menus = await load(2);
    const done = menus.ensureMenus();
    await new Promise((r) => setTimeout(r, 0));
    assert.equal(menus.menusPending, true);
    finish();
    await done;
    assert.equal(log.filter((x) => x === 'removeAll').length, 1);
    assert.ok(log.includes('create'));
    assert.equal(stub.peekSession()['stencil-menus-built'], true);
    assert.equal(menus.menusPending, false);
  } finally { stub.restore(); }
});

test('a probe landing mid-rebuild updates the menu only after the rebuild', async () => {
  const { stub, log, finish } = rig({});
  try {
    const { buildMenus } = await import('../../src/background/menus.js');
    const { ctxProbeHandlers } = await import('../../src/background/handlers/ctxProbe.js');
    const { MSG } = await import('../../src/lib/messages.js');
    const done = buildMenus();
    ctxProbeHandlers[MSG.CTX]({ data: { url: 'https://cdn.example/bg.png' } }, { tab: { id: 3, url: 'https://site.example/' } });
    assert.ok(!log.some((x) => x.startsWith('update:')), 'nothing updated before the rebuild');
    finish();
    await done;
    await new Promise((r) => setTimeout(r, 0));
    const firstUpdate = log.findIndex((x) => x.startsWith('update:'));
    assert.ok(firstUpdate > log.lastIndexOf('create'), 'updates follow the creates');
  } finally { stub.restore(); }
});
