// A guest's pairing ends (contract §7): the projects that only stood for the host's go, the editor
// clearing when it shows one, while a project the guest saved to the host and its copies stay.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { PairLinks } from '../../../js/net/pair/links.js';
import { dropStandIns } from '../../../js/net/pair/guestEnd.js';

const HOST = 'https://abcd1234.pair.invalid';
const live = () => new PairLinks(() => ({ role: 'guest', active: true, address: HOST }));

const fakeApp = (active, remoteLink) => {
  const app = {
    activeProjectId: active, remoteLink, removed: [], cleared: 0, detached: 0,
    remoteSync: { detach: () => { app.detached += 1; } },
    projectTransfer: { removeProject: (id) => app.removed.push(id) },
    storage: { newTemporary: () => { app.cleared += 1; app.activeProjectId = null; } },
    zoomPan: { syncViewportHeight() {} }, tabs: { reportActive() {} },
    updateProjectTitle() {}, updateButtons() {},
  };
  return app;
};

test('a stand-in the editor shows clears it and goes, with every other stand-in', () => {
  const links = live();
  links.note('a', { address: HOST, remoteId: 'h1' });
  links.note('b', { address: HOST, remoteId: 'h2' });
  links.note('mine', { address: HOST, remoteId: 'h3' }, { own: true });
  assert.deepEqual(links.standIns(), ['a', 'b']);
  const app = fakeApp('a', { address: HOST, remoteId: 'h1', version: 0 });
  dropStandIns(app, links);
  assert.equal(app.cleared, 1);
  assert.equal(app.remoteLink, null);
  assert.deepEqual(app.removed, ['a', 'b']);
});

test('the guest\'s own project saved to the host stays open, unlinked; a later note keeps it its own', () => {
  const links = live();
  links.note('mine', { address: HOST, remoteId: 'h3' }, { own: true });
  links.note('mine', { address: HOST, remoteId: 'h3' });
  assert.equal(links.isOwn('mine'), true);
  links.note('x', { address: HOST, remoteId: 'h4' });
  const app = fakeApp('mine', { address: HOST, remoteId: 'h3', version: 2 });
  dropStandIns(app, links);
  assert.equal(app.cleared, 0);
  assert.equal(app.activeProjectId, 'mine');
  assert.equal(app.remoteLink, null);
  assert.equal(app.detached, 1);
  assert.deepEqual(app.removed, ['x']);
});

test('a local project of the guest\'s own, never on the host, is left alone', () => {
  const links = live();
  links.note('s', { address: HOST, remoteId: 'h5' });
  const app = fakeApp('local', null);
  dropStandIns(app, links);
  assert.equal(app.cleared, 0);
  assert.equal(app.activeProjectId, 'local');
  assert.deepEqual(app.removed, ['s']);
});
