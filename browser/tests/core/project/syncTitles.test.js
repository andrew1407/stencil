// The live-sync and delete-file buttons (fileIO.js updateStencilSyncUI) keep saying what they do while greyed: the
// reason line alone says why (user report: the title and the reason read the same sentence twice).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { updateStencilSyncUI } from '../../../js/core/project/fileIO.js';

const dom = installDom();
const sync = dom.register('live-sync-btn', createStubElement('button'));
const del = dom.register('delete-project-btn', createStubElement('button'));
del.dataset.disabledReason = 'Open or save a .stencil file first';

test('unlinked, both buttons are greyed with their own action as the title, not the reason', () => {
  for (const supported of [true, false]) {
    updateStencilSyncUI({ stencilSync: { supported, linked: false, liveSync: false, name: '' } });
    for (const btn of [sync, del]) {
      assert.equal(btn.disabled, true);
      assert.notEqual(btn.dataset.title, btn.dataset.disabledReason);
      assert.ok(!btn.dataset.title.startsWith('Open or save'), btn.dataset.title);
    }
    assert.match(sync.dataset.title, /^Live sync this project/);
    assert.match(del.dataset.title, /^Delete the linked \.stencil file/);
  }
});

test('linked, the titles name the file', () => {
  updateStencilSyncUI({ stencilSync: { supported: true, linked: true, liveSync: true, name: 'demo.stencil' } });
  assert.equal(del.disabled, false);
  assert.match(del.dataset.title, /demo\.stencil/);
  assert.match(sync.dataset.title, /^Live sync ON — auto-saving to demo\.stencil/);
});
