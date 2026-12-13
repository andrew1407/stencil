// popup/pin/sharedPins.js in the panel rig: each saved server's projects become shared rows, the
// server filter follows the connections, a row's bytes are fetched once per kind, and the
// panel's feeds stop when it hides.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';

const SRV = 'https://srv.example';
let rig, state, shared;
const requests = [];
const projects = [
  { id: 'p1', name: 'Hero', hasImage: true, source: 'https://cdn.example/hero.png', resource: 'https://site.example/', color: '#ff0000' },
  { id: 'p2', name: 'Empty', hasImage: false },
];
const savedFetch = globalThis.fetch;

before(async () => {
  rig = installPopupRig({ local: { 'stencil-connections': [{ url: SRV, token: 'tk', credentialKind: '' }] } });
  globalThis.fetch = async (url) => {
    requests.push(String(url));
    const path = new URL(url).pathname;
    if (path === '/projects') return new Response(JSON.stringify({ projects }), { status: 200, headers: { 'content-type': 'application/json' } });
    if (path.endsWith('/files/result')) return new Response('nope', { status: 404 });
    if (path.endsWith('/files/original')) return new Response(new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]), { status: 200, headers: { 'content-type': 'image/png' } });
    return new Response('', { status: 404 });
  };
  shared = await import('../../../src/popup/pin/sharedPins.js');
  ({ state } = await import('../../../src/popup/list/model.js'));
});
after(() => { globalThis.fetch = savedFetch; rig.restore(); });

test('a shared pin becomes a row with no bare src: its bytes need the bearer token', () => {
  const row = shared.sharedToImage({ name: 'n', serverUrl: SRV, projectId: 'p', source: 's', color: '#00f' });
  assert.equal(row.src, '');
  assert.equal(row.shared, true);
  assert.equal(row.measured, true);
  assert.deepEqual([row.serverUrl, row.projectId, row.source, row.color, row.resource], [SRV, 'p', 's', '#00f', '']);
});

test('loading lists each server\'s imaged projects as rows and shows the server filter', async () => {
  const changed = await shared.loadShared();
  assert.equal(changed, true);
  assert.deepEqual(state.shared.map((r) => [r.name, r.projectId]), [['Hero', 'p1']]);
  assert.deepEqual([...state.serverByOrigin.get('https://cdn.example/hero.png')], [SRV]);
  assert.equal(rig.byId('f-server-pins-wrap').hidden, false);
  assert.match(rig.byId('f-server-store').innerHTML, /<option value="https:\/\/srv\.example">srv\.example<\/option>/);
});

test('a row\'s thumbnail falls back to the original, and a second ask joins the first fetch', async () => {
  const [row] = state.shared;
  const before = requests.length;
  const [a, b] = await Promise.all([shared.sharedThumbUrl(row), shared.sharedThumbUrl(row)]);
  assert.match(a, /^data:image\/png;base64,/);
  assert.equal(a, b);
  const fetched = requests.slice(before).map((u) => new URL(u).pathname);
  assert.deepEqual(fetched, ['/projects/p1/files/result', '/projects/p1/files/original']);
  const thumb = { style: {} };
  await shared.resolveSharedThumb(row, thumb);
  assert.equal(thumb.style.visibility, 'visible');
});

test('a row whose server is gone hides its thumbnail rather than throwing', async () => {
  const thumb = { style: {} };
  await shared.resolveSharedThumb({ serverUrl: 'https://gone.example', projectId: 'x' }, thumb);
  assert.equal(thumb.style.visibility, 'hidden');
});

test('a server address reaches the filter as text, never as markup', () => {
  state.serverHosts = ['"><img src=x onerror=alert(1)>'];
  shared.syncServerFilterUI();
  assert.equal(rig.byId('f-server-store').innerHTML, '<option value="all">Any server</option>'
    + '<option value="&quot;&gt;&lt;img src=x onerror=alert(1)&gt;">&quot;&gt;&lt;img src=x onerror=alert(1)&gt;</option>');
});

test('with no connections the server filter hides', () => {
  state.serverHosts = [];
  shared.syncServerFilterUI();
  assert.equal(rig.byId('f-server-pins-wrap').hidden, true);
  assert.equal(rig.byId('f-server-store').hidden, true);
});

test('the panel hiding stops the shared feeds', () => {
  assert.ok((rig.win.listeners.pagehide || []).includes(shared.stopSharedPolling));
});
