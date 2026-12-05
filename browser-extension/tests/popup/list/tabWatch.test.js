// popup/list/tabWatch.js — the side panel rescans for its own window's tab events only.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../../helpers/chromeStub.js';
import { watchOwnWindowTabs } from '../../../src/popup/list/tabWatch.js';

const rig = () => {
  const stub = installChromeStub();
  const on = { activated: [], updated: [] };
  chrome.tabs = {
    onActivated: { addListener: (fn) => on.activated.push(fn) },
    onUpdated: { addListener: (fn) => on.updated.push(fn) },
  };
  return { stub, on };
};

test('a tab switch or load in another window does not rescan; one in the panel\'s own does', async () => {
  const { stub, on } = rig();
  try {
    let scans = 0;
    watchOwnWindowTabs(() => { scans++; }, Promise.resolve(1));
    await on.activated[0]({ tabId: 5, windowId: 2 });
    await on.updated[0](5, { status: 'complete' }, { active: true, windowId: 2 });
    assert.equal(scans, 0);
    await on.activated[0]({ tabId: 6, windowId: 1 });
    await on.updated[0](6, { status: 'complete' }, { active: true, windowId: 1 });
    await on.updated[0](6, { status: 'loading' }, { active: true, windowId: 1 });
    assert.equal(scans, 2);
  } finally { stub.restore(); }
});

test('a panel whose window cannot be read hears every window, as before', async () => {
  const { stub, on } = rig();
  try {
    let scans = 0;
    watchOwnWindowTabs(() => { scans++; }, Promise.reject(new Error('no window')));
    await on.activated[0]({ tabId: 5, windowId: 9 });
    assert.equal(scans, 1);
  } finally { stub.restore(); }
});
