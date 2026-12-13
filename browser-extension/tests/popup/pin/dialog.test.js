// popup/pin/dialog.js in the panel rig: the pin prompt offers local and each saved server; Cancel
// pins nothing, "locally" pins only here, and a server choice also stores the image there.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';

const SRV = 'https://srv.example';
let rig, state, pinWithPrompt;
const posted = [];
const savedFetch = globalThis.fetch;
const settle = async () => { for (let i = 0; i < 6; i++) await new Promise((r) => setImmediate(r)); };

// The dialog's last-mounted box: [title, select, actions row].
const dialog = () => {
  const back = rig.doc.body.children.at(-1);
  const [title, sel, row] = back.children[0].children;
  const [cancel, ok] = row.children;
  return { title, sel, cancel, ok };
};

before(async () => {
  rig = installPopupRig();
  globalThis.fetch = async (url, init = {}) => {
    if (init.method === 'POST') posted.push([String(url), JSON.parse(init.body)]);
    return new Response(JSON.stringify(init.method === 'POST' ? { id: 'p9', name: 'x' } : { projects: [] }),
      { status: init.method === 'POST' ? 201 : 200, headers: { 'content-type': 'application/json' } });
  };
  ({ pinWithPrompt } = await import('../../../src/popup/pin/dialog.js'));
  ({ state } = await import('../../../src/popup/list/model.js'));
  state.activeUrl = 'https://site.example/page';
  state.connections = [{ url: SRV, token: 'tk', credentialKind: '' }];
});
after(() => { globalThis.fetch = savedFetch; rig.restore(); });

const image = () => ({ src: 'https://cdn.example/a.png', kind: 'img', name: 'a.png', resource: 'https://site.example/page' });

test('the prompt offers local and every saved server, escaping the address and the host', async () => {
  const saved = state.connections;
  state.connections = [...saved, { url: '"><img src=x onerror=alert(1)>', token: 't' }];
  try {
    const done = pinWithPrompt(image(), null);
    const d = dialog();
    assert.equal(d.title.textContent, 'Where do you want to pin this image?');
    assert.equal(d.sel.innerHTML, '<option value="">Pin locally only</option><option value="https://srv.example">Pin &amp; store on srv.example</option>'
      + '<option value="&quot;&gt;&lt;img src=x onerror=alert(1)&gt;">Pin &amp; store on &quot;&gt;&lt;img src=x onerror=alert(1)&gt;</option>');
    d.cancel.fire('click');
    await done;
  } finally { state.connections = saved; }
});

test('Cancel pins nothing', async () => {
  const im = image();
  const done = pinWithPrompt(im, null);
  dialog().cancel.fire('click');
  await done;
  assert.equal(im.pinned, undefined);
  assert.deepEqual(rig.chrome.peek()['stencil-pinned'] || [], []);
});

test('"locally" pins here and stores nothing on a server', async () => {
  const im = image();
  const done = pinWithPrompt(im, null);
  const d = dialog();
  d.sel.value = '';
  d.ok.fire('click');
  await done;
  assert.equal(im.pinned, true);
  assert.equal(posted.length, 0);
});

test('a server choice pins here and stores the image on that server', async () => {
  const im = { ...image(), src: 'https://cdn.example/b.png', name: 'b.png' };
  const done = pinWithPrompt(im, null);
  const d = dialog();
  d.sel.value = SRV;
  d.ok.fire('click');
  await done;
  await settle();
  assert.equal(im.pinned, true);
  assert.equal(posted.length, 1);
  assert.equal(new URL(posted[0][0]).pathname, '/projects');
  assert.equal(posted[0][1].source, 'https://cdn.example/b.png');
  assert.equal(rig.byId('status').textContent, 'Saved to srv.example.');
});
