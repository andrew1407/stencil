// Which stored file a server-project row asks for (js/ui/projects/row/remoteThumb.js): the record
// carries flags, never storage paths, so the choice reads `hasResult` and `hasImage`; the cache stays bounded.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { remoteThumbBlob, forgetRemoteThumbs, remoteThumbCount, REMOTE_THUMB_CAP } from '../../../../js/ui/projects/row/remoteThumb.js';

let seq = 0;
const rig = (fail = new Set()) => {
  const asked = [];
  const conn = {
    fetchFile: async (id, kind) => {
      asked.push(kind);
      if (fail.has(kind)) throw new Error('404');
      return `${id}:${kind}`;
    },
  };
  const meta = (extra) => ({ id: `p${++seq}`, serverUrl: 'https://s', version: 1, ...extra });
  return { asked, conn, meta };
};

test('an edited project shows its stored result', async () => {
  const { asked, conn, meta } = rig();
  const m = meta({ hasImage: true, hasResult: true });
  assert.equal(await remoteThumbBlob(conn, m), `${m.id}:result`);
  assert.deepEqual(asked, ['result']);
});

test('a project with only an original shows the original', async () => {
  const { asked, conn, meta } = rig();
  const m = meta({ hasImage: true });
  assert.equal(await remoteThumbBlob(conn, m), `${m.id}:original`);
  assert.deepEqual(asked, ['original']);
});

test('a result that fails to load falls back to the original', async () => {
  const { asked, conn, meta } = rig(new Set(['result']));
  const m = meta({ hasImage: true, hasResult: true });
  assert.equal(await remoteThumbBlob(conn, m), `${m.id}:original`);
  assert.deepEqual(asked, ['result', 'original']);
});

test('a project with no stored file makes no request', async () => {
  const { asked, conn, meta } = rig();
  assert.equal(await remoteThumbBlob(conn, meta({ hasImage: false })), null);
  assert.deepEqual(asked, []);
});

test('a failed fetch is not remembered: the next render asks again', async () => {
  const { asked, conn, meta } = rig(new Set(['original']));
  const m = meta({ hasImage: true });
  assert.equal(await remoteThumbBlob(conn, m), null);
  assert.equal(await remoteThumbBlob(conn, m), null);
  assert.deepEqual(asked, ['original', 'original']);
});

test('the cache holds at most its cap, dropping the least recently used', async () => {
  forgetRemoteThumbs();
  const { asked, conn, meta } = rig();
  const first = meta({ hasImage: true });
  await remoteThumbBlob(conn, first);
  for (let i = 0; i < REMOTE_THUMB_CAP; i++) {
    await remoteThumbBlob(conn, meta({ hasImage: true }));
    if (i === 10) await remoteThumbBlob(conn, first);   // used again: it moves to the young end
  }
  assert.equal(remoteThumbCount(), REMOTE_THUMB_CAP);
  const before = asked.length;
  await remoteThumbBlob(conn, first);
  assert.equal(asked.length, before, 'a recently used thumbnail survived the cap');
});

test('a server that went away takes its thumbnails with it', async () => {
  forgetRemoteThumbs();
  const { conn, meta } = rig();
  await remoteThumbBlob(conn, meta({ hasImage: true }));
  await remoteThumbBlob(conn, meta({ hasImage: true, serverUrl: 'https://other' }));
  forgetRemoteThumbs((url) => url === 'https://other');
  assert.equal(remoteThumbCount(), 1);
  forgetRemoteThumbs();
  assert.equal(remoteThumbCount(), 0);
});
