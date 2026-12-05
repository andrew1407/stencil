// The dev server (tools/serve.js): a path that does not percent-decode is a 400, never an
// exception that takes the server down, and the server keeps answering after it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { request } from 'node:http';
import { server, resolveTarget } from '../../tools/serve.js';

const get = (port, path) => new Promise((resolve, reject) => {
  const req = request({ host: '127.0.0.1', port, path, method: 'GET' }, (res) => { res.resume(); resolve(res.statusCode); });
  req.on('error', reject);
  req.end();
});

test('a path that does not decode answers 400 and the dev server stays up', async () => {
  assert.equal(resolveTarget('/%'), undefined);
  assert.equal(resolveTarget('/../../etc/passwd'), resolveTarget('/etc/passwd'));
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  try {
    const { port } = server.address();
    assert.equal(await get(port, '/%'), 400);
    assert.equal(await get(port, '/%E0%A4%A'), 400);
    assert.equal(await get(port, '/index.html'), 200);
  } finally { await new Promise((r) => server.close(r)); }
});
