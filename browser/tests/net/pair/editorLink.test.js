// The host's own editor on a shared project (js/net/pair/host/editorLink.js): linked to its
// responder while the project is shared, and back on the link it had — a server's, or none —
// when the pairing ends. A project the host never shared keeps its link untouched.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { EditorLink } from '../../../js/net/pair/host/editorLink.js';
import { PairHostStore } from '../../../js/net/pair/host/store.js';
import { isPairAddress, pairAddress } from '../../../js/core/connection/urlRules.js';

const ADDRESS = pairAddress('k3j9x2m4q7');
const SERVER = { address: 'https://s.example', remoteId: 'r1', version: 7 };

const rig = (remoteLink = null) => {
  const store = new PairHostStore();
  store.share({ record: { id: 'p1', name: 'One', createdAt: 1, updatedAt: 1, hasImage: true, imageW: 4, imageH: 3 }, layout: {} });
  const seen = { detached: 0, noted: [], titles: 0 };
  const app = {
    remoteLink,
    remoteSync: { detach: () => { seen.detached++; }, noteServerImage: (rec) => seen.noted.push(rec.id) },
    updateProjectTitle: () => { seen.titles++; },
  };
  let session = { address: ADDRESS, store };
  return { app, seen, store, link: new EditorLink(app, () => session), end: () => { session = null; } };
};

test('a shared project is linked to the responder at its stored version; any other project keeps its link', () => {
  const { app, seen, link, store } = rig(SERVER);
  link.relink('other');
  link.relink(null);
  assert.equal(app.remoteLink, SERVER);
  assert.equal(seen.detached, 0);
  link.relink('p1');
  assert.deepEqual(app.remoteLink, { address: ADDRESS, remoteId: 'p1', version: store.version('p1') });
  assert.ok(isPairAddress(app.remoteLink.address));
  assert.deepEqual([seen.detached, seen.noted, seen.titles], [1, ['p1'], 1], 'the old link\'s round trips are dropped first');
});

test('unlink puts back the link the editor had, once — a server\'s or none', () => {
  for (const before of [SERVER, null]) {
    const { app, seen, link } = rig(before);
    link.unlink();
    assert.equal(seen.detached, 0, 'never relinked: nothing to put back');
    link.relink('p1');
    link.relink('p1');
    link.unlink();
    assert.equal(app.remoteLink, before, 'a second relink does not save the pairing\'s own link');
    link.unlink();
    assert.equal(seen.detached, 3, 'two relinks and one unlink');
  }
});

test('a project opened meanwhile owns its link: ending the pairing puts nothing back over it', () => {
  const { app, link, end } = rig(SERVER);
  link.relink('p1');
  const mine = { address: 'https://s.example', remoteId: 'r9', version: 1 };
  app.remoteLink = mine;
  link.opened('other');
  link.unlink();
  assert.equal(app.remoteLink, mine);
  link.opened('p1');
  assert.ok(isPairAddress(app.remoteLink.address), 'opening a shared one links it');
  link.unlink();
  assert.equal(app.remoteLink, mine, 'and its own link comes back');
  end();
  link.relink('p1');
  assert.equal(app.remoteLink, mine, 'with no session nothing is linked');
});
