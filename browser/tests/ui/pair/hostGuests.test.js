// The Host tab's rows built from what a peer or a stored project says (js/ui/pair/host/guests.js, host/access.js,
// hostTab.js): a guest's name, kind, id and code, a tab's name and a project's name reach the page as text.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom, descendants } from '../../helpers/menuDom.js';

const doc = installMenuDom();
globalThis.window = { addEventListener() {}, removeEventListener() {} };
globalThis.HTMLSelectElement = class { get value() { return this._value; } set value(v) { this._value = v; } };
globalThis.getComputedStyle = () => ({ display: 'block', paddingTop: '0', paddingBottom: '0', marginBottom: '0', flexDirection: 'row' });

const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { wireGuests } = await import('../../../js/ui/pair/host/guests.js');
const { accessSelect } = await import('../../../js/ui/pair/host/access.js');

const HOSTILE = '"><img src=x onerror=alert(1)>';
const made = (root) => descendants(root).filter((n) => n.tagName === 'IMG');

const guestsOn = (peers) => {
  const els = new Map();
  const byId = (id) => {
    if (!els.has(id)) { const el = doc.createElement(id === 'pair-guests' ? 'ul' : 'div'); doc.body.appendChild(el); els.set(id, el); }
    return els.get(id);
  };
  const calls = [];
  const ctl = {
    active: true, state: { role: 'host', peers },
    setGuestAccess: (id, access) => calls.push(['access', id, access]),
    removeGuest: (id) => calls.push(['remove', id]),
  };
  const guests = wireGuests(ctl, byId);
  guests.render(ctl.state, false);
  return { list: byId('pair-guests'), byId, calls, ctl, guests };
};

test('a guest row prints a hostile name, kind, id and code as text', () => {
  const { list } = guestsOn([{ id: HOSTILE, name: HOSTILE, kind: HOSTILE, verification: HOSTILE, access: 'edit' }]);
  const [li] = list.children;
  assert.deepEqual(made(list), [], 'no element is made from what a guest sent');
  assert.equal(list.children.length, 1);
  const escaped = '&quot;&gt;&lt;img src=x onerror=alert(1)&gt;';
  assert.equal(li.querySelector('.pair-peer-name').textContent, escaped);
  assert.equal(li.querySelector('.pair-kind').textContent, escaped);
  assert.equal(li.querySelector('.pair-peer-code').textContent, escaped);
  assert.equal(li.querySelector('.pair-peer-code').getAttribute('aria-label'), `Verification code ${escaped}`);
  assert.equal(li.querySelector('select.pair-access').dataset.access, escaped);
  assert.equal(li.querySelector('select.pair-access').getAttribute('aria-label'), `What ${escaped} may do`);
  assert.equal(li.querySelector('.pair-peer-remove').dataset.remove, escaped);
  assert.equal(li.querySelector('.pair-peer-remove').getAttribute('aria-label'), `Remove ${escaped}`);
});

test('a guest row names an unnamed guest, counts the guests and acts on the one it belongs to', () => {
  const { list, byId, calls, ctl, guests } = guestsOn([
    { id: 'g1', name: '', kind: 'rtc', verification: '123456', access: 'view' },
    { id: 'g2', name: 'Phone', kind: 'loopback', tabId: 't1', access: 'edit' },
  ]);
  assert.deepEqual(list.children.map((li) => li.querySelector('.pair-peer-name').textContent), ['Unnamed', 'Phone']);
  assert.deepEqual(list.children.map((li) => li.querySelector('.pair-kind').textContent), ['WebRTC', 'tab of this browser']);
  assert.equal(list.children[1].querySelector('.pair-peer-code'), null, 'a tab of this browser has no code to compare');
  assert.equal(byId('pair-guests-count').textContent, '2');
  const select = list.children[0].querySelector('select[data-access]');
  select.value = 'edit';
  list.dispatch('change', { target: select });
  list.dispatch('click', { target: list.children[1].querySelector('.pair-peer-remove') });
  assert.deepEqual(calls, [['access', 'g1', 'edit'], ['remove', 'g2']]);
  ctl.state = { role: 'host', peers: [ctl.state.peers[1]] };
  guests.render(ctl.state, false);
  assert.deepEqual(list.children.map((li) => li.querySelector('.pair-peer-name').textContent), ['Phone'], 'a guest that left takes its row');
  assert.equal(byId('pair-guests-count').textContent, '1');
});

test('the access select names its guest in an escaped label and selects what the guest may do', () => {
  const host = doc.createElement('div');
  host.innerHTML = accessSelect('view', 'data-access="g1"', HOSTILE) + accessSelect('edit', 'data-access="g2"');
  assert.deepEqual(made(host), []);
  const [view, edit] = host.children;
  assert.equal(view.getAttribute('aria-label'), 'What &quot;&gt;&lt;img src=x onerror=alert(1)&gt; may do');
  assert.equal(edit.getAttribute('aria-label'), 'What this guest may do');
  const chosen = (s) => s.children.filter((o) => o.hasAttribute('selected')).map((o) => o.getAttribute('value'));
  assert.deepEqual([chosen(view), chosen(edit)], [['view'], ['edit']]);
});
