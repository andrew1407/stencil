// js/net/fetchGuard.js — the one browser fetch guard, and the two call paths that used to
// re-derive a request around it: stencil.load / fetchUrlToFile, and the fallback DELETE.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { guardedFetch, isFetchable, FETCHABLE_SCHEMES } from '../../js/net/fetchGuard.js';
import { deleteRemoteProject } from '../../js/net/remoteSync.js';
import { fetchUrlToFile, fetchDraggedMediaFile } from '../../js/net/mediaFetch.js';
import { NET_TIMEOUT_MS } from '../../js/net/abortable.js';
import { installFetchStub } from '../helpers/fetchStub.js';
import { installMemoryStorage } from '../helpers/memoryStorage.js';
import { makeMockServer } from '../helpers/connectionsRig.js';

test('only the fetchable schemes pass; a local path or a file: URL never reaches fetch', async () => {
  assert.deepEqual(FETCHABLE_SCHEMES, ['http:', 'https:', 'data:', 'blob:']);
  for (const ok of ['http://h/i.png', 'HTTPS://h/i.png', 'data:image/png;base64,AA', 'blob:http://h/1']) {
    assert.equal(isFetchable(ok), true, ok);
  }
  for (const no of ['file:///etc/passwd', 'javascript:alert(1)', 'chrome-extension://x/y', '/local/path', '']) {
    assert.equal(isFetchable(no), false, no);
  }
  const stub = installFetchStub({ blob: new Blob(['x']) });
  try {
    await assert.rejects(() => guardedFetch('file:///etc/passwd'), /Refused to fetch .* http\(s\) only/);
    await assert.rejects(() => guardedFetch('../secret.png'), /no scheme/);
    assert.equal(stub.calls.length, 0, 'a refused URL is never handed to fetch');
  } finally { stub.restore(); }
});

test("every guarded request carries a deadline, and a caller's signal joins it rather than replacing it", async () => {
  const stub = installFetchStub({ blob: new Blob(['x']) });
  try {
    await guardedFetch('https://h/i.png');
    assert.ok(stub.calls[0].options.signal, `a bare call is bounded (${NET_TIMEOUT_MS}ms)`);
    const own = new AbortController();
    await guardedFetch('https://h/i.png', { mode: 'cors', signal: own.signal });
    const sent = stub.calls[1].options.signal;
    assert.equal(stub.calls[1].options.mode, 'cors');
    assert.notEqual(sent, own.signal, 'the deadline still applies');
    assert.equal(sent.aborted, false);
    own.abort();
    assert.equal(sent.aborted, true, "the caller's abort still stops it");
  } finally { stub.restore(); }
});

test('the Open-Image URL path is guarded, and keeps taking the data: URLs that field allows', async () => {
  const stub = installFetchStub({ blob: new Blob(['x'], { type: 'image/png' }) });
  try {
    await assert.rejects(() => fetchUrlToFile('file:///etc/passwd'), /Refused to fetch/);
    assert.equal(stub.calls.length, 0);
    const file = await fetchUrlToFile('https://pics.example/cat.png');
    assert.equal(file.name, 'cat.png');
    assert.ok(stub.calls[0].options.signal, 'and it is bounded');
    assert.equal((await fetchUrlToFile('data:image/png;base64,AA')).name, 'image.png', 'a data: URL names nothing: never its payload');
  } finally { stub.restore(); }
});

test('a dragged media URL leaves through the guard too', async () => {
  const stub = installFetchStub({ blob: new Blob(['x'], { type: 'image/png' }) });
  try {
    await assert.rejects(() => fetchDraggedMediaFile('file:///etc/passwd'), /refused the request/);
    assert.equal(stub.calls.length, 0, 'a scheme the guard refuses is never requested');
    const file = await fetchDraggedMediaFile('https://pics.example/50%off.png');
    assert.equal(file.name, '50%off.png', 'a stray % in the name does not throw after the bytes arrived');
    assert.equal(stub.calls[0].options.mode, 'cors');
    assert.ok(stub.calls[0].options.signal, 'and it is bounded');
  } finally { stub.restore(); }
});

test('the fallback DELETE goes through a ServerConnection, not a hand-built request', async () => {
  const server = makeMockServer({ projects: [{ id: 'p_srv1_a', name: 'A', version: 0 }] });
  const storage = installMemoryStorage({
    drawingApp_servers: JSON.stringify([{ url: 'http://a:1', token: 'tkn-a' }]),
  });
  const stub = installFetchStub((url, init) => server.fetchImpl(url, init));
  try {
    await deleteRemoteProject(null, 'http://a:1', 'p_srv1_a');
    assert.equal(server.state.projects.size, 0);
    assert.deepEqual(server.state.calls, ['DELETE /projects/p_srv1_a']);
    assert.ok(stub.calls[0].options.signal, 'bounded like every other connection request');
    assert.equal(stub.calls[0].options.headers.Authorization, 'Bearer tkn-a');
    // already-gone still counts as removed
    await deleteRemoteProject(null, 'http://a:1', 'p_srv1_a');
    await assert.rejects(() => deleteRemoteProject(null, 'http://b:2', 'p_x'), /not connected/);
  } finally { stub.restore(); storage.restore(); }
});

// The caller's init (its AbortSignal) reaches the fetch, so closing the dialog stops the download.
test('fetchUrlToFile passes its init through to the fetch', async (t) => {
  const seen = [];
  t.mock.method(globalThis, 'fetch', async (url, init) => {
    seen.push(init);
    return new Response(new Blob([new Uint8Array([1, 2])], { type: 'image/png' }), { status: 200 });
  });
  const ctl = new AbortController();
  const file = await fetchUrlToFile('https://example.test/a/pic.png?x=1', { signal: ctl.signal });
  assert.equal(seen[0].signal.aborted, false);
  ctl.abort();
  assert.equal(seen[0].signal.aborted, true, "the caller's abort reaches the fetch");
  assert.equal(file.name, 'pic.png');
  assert.equal(file.size, 2);
});

test('an aborted signal rejects the download', async (t) => {
  t.mock.method(globalThis, 'fetch', (url, init) => (init.signal.aborted
    ? Promise.reject(new DOMException('aborted', 'AbortError')) : Promise.resolve(new Response('x'))));
  const ctl = new AbortController();
  ctl.abort();
  await assert.rejects(fetchUrlToFile('https://example.test/p.png', { signal: ctl.signal }), { name: 'AbortError' });
});
