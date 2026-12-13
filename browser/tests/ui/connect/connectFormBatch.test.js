// The Servers window's connect form and batch bar (js/ui/connect/form.js, batch.js): what a connect says — the
// plaintext-http warning included — and that a batch reconnect or disconnect acts on the ticked servers alone,
// a disconnect only after its question is answered yes.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { conn, openModal, rows, find } from '../../helpers/connectModalRig.js';
import { until } from '../../helpers/timers.js';

const INSECURE = 'Insecure connection: plaintext http — your access token and images are sent unencrypted. Use https on untrusted networks.';
const form = (mgrExtra = {}) => {
  const asked = [];
  const m = openModal([], { mgrExtra: { connect: async (target) => { asked.push(target); }, isExpired: () => false, ...mgrExtra } });
  const $ = (id) => m.doc.getElementById(id);
  const connect = async (url, token = '') => {
    $('connect-url').value = url;
    $('connect-token').value = token;
    $('connect-add').dispatch('click');
    await until(() => $('connect-add').disabled === false && m.notes.length > 0, 'the connect settled');
  };
  return { ...m, $, asked, connect };
};

// [the address typed, whether the plaintext warning follows "Connected"]
const ADDRESSES = [
  ['http://192.168.1.20:8090', true],
  ['http://stencil.example', true],
  ['https://stencil.example', false],
  ['http://localhost:8090', false],
  ['http://127.0.0.1:8090', false],
];
for (const [url, warned] of ADDRESSES) {
  test(`connecting to ${url} ${warned ? 'warns that the token and images travel in the clear' : 'says Connected and no more'}`, async () => {
    const f = form();
    await f.connect(`  ${url}  `, ' secret ');
    assert.deepEqual(f.asked, [{ url, token: 'secret' }], 'trimmed, the token riding along');
    assert.deepEqual(f.notes, warned ? [['Connected', 'ok'], [INSECURE, 'fail']] : [['Connected', 'ok']]);
    assert.deepEqual([f.$('connect-url').value, f.$('connect-token').value], ['', ''], 'the form is emptied');
  });
}

test('an empty address asks for one; a refused connect says why and keeps what was typed', async () => {
  const f = form({ connect: async () => { throw new Error('401 bad token'); } });
  f.$('connect-add').dispatch('click');
  assert.deepEqual(f.notes, [['Enter a server URL', 'fail']]);
  await f.connect('http://192.168.1.20:8090');
  assert.deepEqual(f.notes.at(-1), ['Could not connect — 401 bad token', 'fail']);
  assert.ok(!f.notes.some(([text]) => text === INSECURE), 'no warning for a connection that was never made');
  assert.equal(f.$('connect-url').value, 'http://192.168.1.20:8090');
});

test('Enter in either field connects, without a token as a bare address', async () => {
  const f = form();
  let prevented = 0;
  f.$('connect-url').value = 'https://a.example';
  f.$('connect-url').dispatch('keydown', { key: 'Enter', preventDefault() { prevented += 1; } });
  await until(() => f.notes.length === 1, 'the first connect');
  f.$('connect-url').value = 'https://b.example';
  f.$('connect-token').dispatch('keydown', { key: 'Enter', preventDefault() { prevented += 1; } });
  f.$('connect-token').dispatch('keydown', { key: 'a', preventDefault() { prevented += 1; } });
  await until(() => f.notes.length === 2, 'the second connect');
  assert.deepEqual(f.asked, ['https://a.example', 'https://b.example']);
  assert.equal(prevented, 2);
});

const A = 'https://a.example', B = 'https://b.example', C = 'https://c.example';
const batch = ({ answer = true, mgrExtra = {} } = {}) => {
  const asked = [], calls = [];
  const m = openModal([conn(A, ''), conn(B, ''), conn(C, '')], {
    mgrExtra: { reconnectOne: async (u) => { calls.push(['reconnect', u]); }, disconnect: (u) => { calls.push(['disconnect', u]); }, ...mgrExtra },
    appExtra: { confirm: async (message, opts) => { asked.push([message, opts.confirmLabel, opts.cancelLabel]); return answer; } },
  });
  for (const row of rows(m.list).filter((r) => r.dataset.url !== C)) {
    const pick = find(row, 'connect-select');
    pick.checked = true;
    pick.dispatch('change');
  }
  return { ...m, asked, calls, press: (id) => m.doc.getElementById(id).dispatch('click') };
};

test('batch Reconnect signs the ticked servers back in, names the one that failed, and counts the rest', async () => {
  const b = batch({ mgrExtra: { reconnectOne: async (u) => { if (u === A) throw new Error('offline'); } } });
  b.press('connect-batch-reconnect');
  await until(() => b.notes.length === 2, 'both toasts');
  assert.deepEqual(b.notes, [[`Reconnect failed ${A} — offline`, 'fail'], [`Reconnected to ${B}`, 'ok']]);
  assert.equal(rows(b.list).filter((r) => find(r, 'connect-select').checked).length, 0, 'the selection is let go');
});

test('batch Disconnect asks first: No forgets nothing and keeps the ticks', async () => {
  const b = batch({ answer: false });
  b.press('connect-batch-disconnect');
  await until(() => b.asked.length === 1, 'the question');
  await new Promise((r) => setImmediate(r));
  assert.deepEqual(b.asked, [['Disconnect and forget 2 selected server(s)?', 'Yes', 'No']]);
  assert.deepEqual(b.calls, []);
  assert.equal(rows(b.list).filter((r) => find(r, 'connect-select').checked).length, 2);
});

test('batch Disconnect, answered Yes, forgets the ticked servers and leaves the others', async () => {
  const b = batch();
  b.press('connect-batch-disconnect');
  await until(() => b.calls.length === 2, 'both disconnects');
  assert.deepEqual(b.calls, [['disconnect', A], ['disconnect', B]]);
  assert.deepEqual(b.notes, [], 'the rows leaving are the notice');
});
