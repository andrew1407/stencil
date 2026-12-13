// The projects list's multi-select (js/ui/projects/list/selection.js): which batch buttons a selection offers,
// what Select all counts, and a row whose removal is still playing — on screen, but no longer selectable.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../../helpers/dom.js';

const doc = installDom({ autoCreateById: true }, { matchMedia: () => ({ matches: true }) });
const { setMotionPrefs } = await import('../../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { createProjectSelection } = await import('../../../../js/ui/projects/list/selection.js');
const { HOST_OWNS } = await import('../../../../js/net/pair/links.js');
const { pairAddress } = await import('../../../../js/core/connection/urlRules.js');
const PAIRED = pairAddress('0123456789abcdef');

const label = createStubElement('span');
doc.register('projects-select-all', createStubElement('button', { querySelector: (sel) => (sel === 'span' ? label : null) }));

const make = ({ servers = true } = {}) => {
  const batchBar = createStubElement('div');
  batchBar.style.display = 'none';
  const batchCount = createStubElement('span');
  const s = createProjectSelection({ batchBar, batchCount, hasServers: () => servers });
  return { s, batchBar, batchCount };
};
const local = (id, extra = {}) => ({ kind: 'local', id, isServer: false, meta: { id }, ...extra });
const remote = (id, serverUrl = 'http://srv:1') => ({ kind: 'remote', id, serverUrl, meta: { id, serverUrl } });
const shown = (s) => Object.entries(s.batchBtns).filter(([, b]) => b.style.display !== 'none').map(([k]) => k).sort();
const DIRECTIONS = ['moveServer', 'copyServer', 'moveLocal', 'copyLocal'];
const offered = (s) => shown(s).filter((k) => DIRECTIONS.includes(k));

// [the case, the selection, whether a server is connected, the directions offered]
const OFFERS = [
  ['local rows with a server connected', [local('a'), local('b')], true, ['copyServer', 'moveServer']],
  ['local rows with no server', [local('a')], false, []],
  ['remote rows', [remote('r1'), remote('r2')], true, ['copyLocal', 'moveLocal']],
  ['a local copy of a server project', [local('a', { isServer: true })], true, []],
  ['a mix of local and remote', [local('a'), remote('r1')], true, []],
  ['nothing', [], true, []],
];
for (const [name, picks, servers, want] of OFFERS) {
  test(`${name}: the bar offers ${want.length ? want.join(' and ') : 'no direction'}`, () => {
    const { s, batchCount } = make({ servers });
    picks.forEach((p, i) => s.toggleSelect(`k${i}`, p, true));
    s.updateBatchBar();
    assert.deepEqual(offered(s), want);
    assert.equal(batchCount.textContent, `${picks.length} selected`);
  });
}

test('the keys tell a local row from a remote one of the same id, and one server from another', () => {
  const { s } = make();
  assert.equal(s.localKey('7'), 'local:7');
  assert.notEqual(s.remoteKey({ serverUrl: 'http://a:1', id: '7' }), s.remoteKey({ serverUrl: 'http://b:1', id: '7' }));
  assert.deepEqual([s.isServerMeta({ remoteId: 'r', address: 'http://a:1' }), s.isServerMeta({ remoteId: 'r' }), s.isServerMeta(null)], [true, false, false]);
});

test('Select all reads Deselect all only when every row on offer is checked', () => {
  const { s, batchBar } = make();
  s.selectables.set('a', local('a'));
  s.selectables.set('b', local('b'));
  s.updateBatchBar();
  assert.notEqual(batchBar.style.display, 'none', 'rows to select: the bar is up before anything is checked');
  assert.deepEqual([s.allSelected(), label.textContent], [false, 'Select all']);
  s.toggleSelect('a', local('a'), true);
  assert.equal(s.allSelected(), false);
  s.toggleSelect('b', local('b'), true);
  assert.deepEqual([s.allSelected(), label.textContent], [true, 'Deselect all']);
  s.toggleSelect('b', null, false);
  assert.deepEqual([s.selected.size, label.textContent], [1, 'Select all']);
  s.clearSelection();
  assert.deepEqual([s.selected.size, s.sel()], [0, []]);
});

test('a row being removed leaves the selection and the pool at once, and comes back to the pool only when released', () => {
  const { s, batchCount } = make();
  s.selectables.set('a', local('a'));
  s.selectables.set('b', local('b'));
  s.toggleSelect('a', local('a'), true);
  s.toggleSelect('b', local('b'), true);
  const release = s.retireKey('a');
  assert.deepEqual([[...s.selected.keys()], batchCount.textContent], [['b'], '1 selected']);
  assert.equal(s.allSelected(), true, 'the leaving row does not hold Select all back');
  s.retireKey('b');
  assert.deepEqual([s.anyLiveSelectable(), s.allSelected()], [false, false], 'only leaving rows: nothing to select, nothing selected');
  release();
  assert.equal(s.anyLiveSelectable(), true);
  assert.equal(s.selected.has('a'), false, 'released, not re-checked');
});

test('a paired host\'s project greys Remove with the reason; a server\'s or a local one does not', () => {
  const { s } = make();
  s.toggleSelect('r', remote('r1'), true);
  assert.equal(s.batchBtns.remove.disabled, false);
  s.toggleSelect('p', remote('p1', PAIRED), true);
  assert.deepEqual([s.batchBtns.remove.disabled, s.batchBtns.remove.dataset.disabledReason], [true, HOST_OWNS]);
  s.toggleSelect('p', null, false);
  assert.equal(s.batchBtns.remove.disabled, false);
  s.toggleSelect('l', local('a', { meta: { id: 'a', address: PAIRED } }), true);
  assert.equal(s.batchBtns.remove.disabled, true, 'a local copy of the host\'s image is the host\'s too');
});
