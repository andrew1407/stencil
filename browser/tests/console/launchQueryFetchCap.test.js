// applyLaunchQuery (js/console/launchQuery.js): what a launch link fetches is read under a cap —
// a project file under the project-file cap, a layout under the fetch cap — and a body past it is
// dropped unread, opens nothing and is one notice.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { boot, decodeTo, texts, called, installFetchStub, applyLaunchQuery } from '../helpers/launchQueryRig.js';
import { MAX_PROJECT_FILE_CHARS } from '../../js/core/project/file.js';
import { MAX_FETCH_BYTES } from '../../js/net/cappedBody.js';

// A reply that declares `length` bytes; reading or cancelling its body is counted.
const declared = (length) => {
  const seen = { read: 0, cancelled: 0 };
  const resp = {
    ok: true, status: 200,
    headers: { get: (name) => (name.toLowerCase() === 'content-length' ? String(length) : null) },
    body: { cancel: async () => { seen.cancelled++; }, getReader: () => ({ read: async () => { seen.read++; return { done: true }; }, cancel: async () => {} }) },
    arrayBuffer: async () => { seen.read++; return new ArrayBuffer(0); },
  };
  return { resp, seen };
};

test('project=<url>.stencil past the project-file cap is refused before a byte is read', async () => {
  const opened = [];
  const rig = boot('?project=https://cdn.example/huge.stencil', '', {}, (app) => {
    app.export = { ...app.export, openProjectFile: async (text) => { opened.push(text); } };
  });
  const { resp, seen } = declared(MAX_PROJECT_FILE_CHARS + 1);
  const fetchStub = installFetchStub(() => Promise.resolve(resp));
  try { await applyLaunchQuery(rig); } finally { fetchStub.restore(); }
  assert.deepEqual(opened, []);
  assert.deepEqual([seen.read, seen.cancelled], [0, 1]);
  assert.deepEqual(texts(), [`Launch link: picture — response exceeds the ${MAX_PROJECT_FILE_CHARS}-byte fetch cap`]);
});

test('a project file that streams past the cap it never declared is cut off, not opened', async () => {
  const opened = [];
  const rig = boot('?project=https://cdn.example/stream.stencil', '', {}, (app) => {
    app.export = { ...app.export, openProjectFile: async (text) => { opened.push(text); } };
  });
  const chunk = new Uint8Array(8 * 1024 * 1024);
  const seen = { chunks: 0, cancelled: 0 };
  const reader = { read: async () => { seen.chunks++; return { done: false, value: chunk }; }, cancel: async () => { seen.cancelled++; } };
  const fetchStub = installFetchStub(() => Promise.resolve({ ok: true, status: 200, headers: { get: () => null }, body: { getReader: () => reader } }));
  try { await applyLaunchQuery(rig); } finally { fetchStub.restore(); }
  assert.deepEqual(opened, []);
  assert.equal(seen.chunks, MAX_PROJECT_FILE_CHARS / chunk.byteLength + 1, 'the read stops at the first chunk past the cap');
  assert.equal(seen.cancelled, 1);
  assert.match(texts()[0], /exceeds the \d+-byte fetch cap/);
});

test('layout= past the fetch cap is refused and no layout is drawn', async () => {
  const rig = boot('?blank=white&layout=https://cdn.example/huge.json');
  const { resp, seen } = declared(MAX_FETCH_BYTES + 1);
  const fetchStub = installFetchStub(() => Promise.resolve(resp));
  const decode = decodeTo(rig.app);
  try { await applyLaunchQuery(rig); } finally { fetchStub.restore(); decode.restore(); }
  assert.equal(called(rig.app, 'installLayout').length, 0);
  assert.deepEqual([seen.read, seen.cancelled], [0, 1]);
  assert.deepEqual(texts(), [`Launch link: layout — response exceeds the ${MAX_FETCH_BYTES}-byte fetch cap`]);
});
