// A reply picture saved as a NEW project (llm-chat.md §14.1/§14.2, core/project/copy/picture.js): a fresh
// local row or a server project from its bytes alone, the open project untouched, opened only when asked.
import { test } from 'node:test';
import assert from 'node:assert';
import { makeCopyRig, makeServer } from '../../../helpers/projectCopyRig.js';

const PIC = 'data:image/png;base64,iVBORw0KGgo=';

test('locally: a new row with the settled name, description and size; nothing opens', async () => {
  const { ctrl, calls, store } = makeCopyRig();
  const id = await ctrl.savePicture({ dataUrl: PIC, name: 'Cat (generated)', description: 'Generated from "Cat"', width: 4, height: 3 });
  const meta = store.getMeta(id);
  assert.deepStrictEqual([meta.name, meta.description, meta.imageW, meta.imageH], ['Cat (generated)', 'Generated from "Cat"', 4, 3]);
  assert.ok(store.getMeta('p1'), 'the original is untouched');
  assert.ok(!calls.some(([k]) => k === 'loadProject'), 'Save a copy never opens it');
  assert.deepStrictEqual((await ctrl.pictureNames()).sort(), ['Cat', 'Cat (generated)']);
});

test('locally and open: switches to the saved project', async () => {
  const { ctrl, calls } = makeCopyRig();
  const id = await ctrl.savePicture({ dataUrl: PIC, name: 'Generated image', open: true });
  assert.ok(calls.some(([k, v]) => k === 'loadProject' && v === id));
});

test('on a server: created there with its bytes, opened as that remote project when asked', async () => {
  const conn = makeServer('https://srv.example', ['Taken']);
  const { ctrl, calls } = makeCopyRig({ conn });
  assert.deepStrictEqual(await ctrl.pictureNames(conn.url), ['Taken']);
  const remoteId = await ctrl.savePicture({ dataUrl: PIC, name: 'Cat (generated)', description: 'Generated from "Cat"',
    width: 4, height: 3, address: conn.url, open: true });
  assert.strictEqual(remoteId, 'r9');
  const [, body] = conn.calls.find(([k]) => k === 'createProject');
  assert.deepStrictEqual([body.name, body.description, body.hasImage], ['Cat (generated)', 'Generated from "Cat"', true]);
  const put = conn.calls.find(([k]) => k === 'putFile');
  assert.deepStrictEqual([put[2], put[3]], ['original', { ext: 'png', w: 4, h: 3 }]);
  assert.ok(calls.some(([k, m]) => k === 'openRemote' && m.id === 'r9' && m.serverUrl === conn.url));
});
