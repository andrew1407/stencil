// applyLaunchQuery (js/console/launchQuery.js) over the facade rig — the servers and the chat: a
// credential rides only the fragment, an unknown server asks first, and a project locator connects
// then opens by id or name. The assistant keys are launchQueryAssistant.test.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { boot, connected, notices, texts, called, lastCall, applyLaunchQuery } from '../helpers/launchQueryRig.js';

const SRV = 'https://srv.example';

test('connect= pairs its fragment token and asks before an unknown server; a refusal connects nothing', async () => {
  for (const answer of [true, false]) {
    const { app, stencil } = boot('', `#connect=${SRV}&token=abc`, {
      confirm(msg, opts) { this.calls.push(['confirm', msg, opts.title]); return Promise.resolve(answer); },
    }, connected(false));
    await applyLaunchQuery({ app, stencil });
    assert.deepEqual(lastCall(app, 'confirm'),
      ['confirm', `This link connects to ${SRV}. Connect to that server?`, 'Connect to server']);
    assert.deepEqual(called(app, 'connect'), answer ? [['connect', { url: SRV, token: 'abc' }]] : []);
    assert.deepEqual(notices, []);
  }
});

test('a server already connected is neither asked about nor reconnected', async () => {
  const { app, stencil } = boot(`?connect=${SRV}`, '', {
    confirm() { this.calls.push(['confirm']); return Promise.resolve(true); },
  }, connected(true));
  await applyLaunchQuery({ app, stencil });
  assert.equal(called(app, 'confirm').length, 0);
  assert.equal(called(app, 'connect').length, 0);
});

test('a link token for a saved server asks first, then connects for this session only; the saved credential stays', async () => {
  localStorage.setItem('drawingApp_servers', JSON.stringify([{ url: SRV, token: 'mine' }]));
  try {
    for (const answer of [true, false]) {
      const { app, stencil } = boot('', `#connect=${SRV}&token=theirs`, {
        confirm(msg, opts) { this.calls.push(['confirm', msg, opts.title]); return Promise.resolve(answer); },
      }, connected(false));
      await applyLaunchQuery({ app, stencil });
      assert.deepEqual(called(app, 'confirm'), [['confirm',
        `This link signs in to ${SRV} with a token other than the one saved for it. Connect with the link's token for this session?`,
        'Connect with another token']], 'a differing token is asked about');
      assert.deepEqual(called(app, 'connect'),
        answer ? [['connect', { url: SRV, token: 'theirs', saved: { token: 'mine', kind: '' } }]] : [],
        answer ? 'agreed: session only' : 'declined: nothing connects');
      assert.equal(JSON.parse(localStorage.getItem('drawingApp_servers'))[0].token, 'mine');
    }

    const same = boot('', `#connect=${SRV}&token=mine`, {
      confirm() { this.calls.push(['confirm']); return Promise.resolve(true); },
    }, connected(false));
    await applyLaunchQuery(same);
    assert.equal(called(same.app, 'confirm').length, 0, 'the saved token is not asked about');
    assert.deepEqual(called(same.app, 'connect'), [['connect', { url: SRV, token: 'mine' }]]);
  } finally {
    localStorage.removeItem('drawingApp_servers');
  }
});

test('server=&id= opens the shared project through the server launch, incognito as an unlinked copy', async () => {
  for (const incognito of [false, true]) {
    const { app, stencil } = boot(`?server=${SRV}&id=r1&version=3${incognito ? '&incognito' : ''}`, '', {
      openRemoteProject(meta) { this.calls.push(['openRemoteProject', meta]); return Promise.resolve(); },
      copyServerProjectToIncognito(meta, opts) { this.calls.push(['copyServerProjectToIncognito', meta, opts]); return Promise.resolve(); },
    }, connected(true));
    await applyLaunchQuery({ app, stencil });
    const meta = { serverUrl: SRV, id: 'r1' };
    if (incognito) assert.deepEqual(lastCall(app, 'copyServerProjectToIncognito'), ['copyServerProjectToIncognito', meta, {}]);
    else assert.deepEqual(lastCall(app, 'openRemoteProject'), ['openRemoteProject', meta]);
    assert.deepEqual(notices, []);
  }
});

test('project= with a server locator connects (pairing its token), finds the project by id or name and opens it', async () => {
  const listing = [{ serverUrl: SRV, id: 'r1', name: 'Sketch', version: 4 }];
  for (const ref of ['r1', 'sketch']) {
    const { app, stencil } = boot('', `#project=${SRV}/projects/${ref}&connect=${SRV}&token=abc`, {
      confirm() { this.calls.push(['confirm']); return Promise.resolve(true); },
      openRemoteProject(meta) { this.calls.push(['openRemoteProject', meta]); return Promise.resolve(); },
    }, connected(false, listing));
    await applyLaunchQuery({ app, stencil });
    assert.deepEqual(called(app, 'connect'), [['connect', { url: SRV, token: 'abc' }]], ref);
    assert.deepEqual(lastCall(app, 'openRemoteProject'), ['openRemoteProject', { serverUrl: SRV, id: 'r1' }], ref);
    assert.deepEqual(notices, [], ref);
  }
});

test('a server declined at connect= is not asked about again for the picture it holds', async () => {
  for (const hash of [`#project=${SRV}/projects/r1&connect=${SRV}&token=abc`, `#connect=${SRV}&token=abc&server=${SRV}&id=r1`]) {
    const { app, stencil } = boot('', hash, {
      confirm() { this.calls.push(['confirm']); return Promise.resolve(false); },
      openRemoteProject(meta) { this.calls.push(['openRemoteProject', meta]); return Promise.resolve(); },
    }, connected(false, [{ serverUrl: SRV, id: 'r1', name: 'Sketch', version: 4 }]));
    await applyLaunchQuery({ app, stencil });
    assert.equal(called(app, 'confirm').length, 1, `${hash}: asked once`);
    assert.deepEqual([called(app, 'connect'), called(app, 'openRemoteProject')], [[], []], 'and nothing connected or opened');
    assert.deepEqual(notices, []);
  }
});

test('a shared project on an unknown server asks by name; declined, nothing connects or opens', async () => {
  for (const search of [`?server=${SRV}&id=r1`, `?project=${SRV}/projects/r1`]) {
    const { app, stencil } = boot(search, '', {
      confirm(msg, opts) { this.calls.push(['confirm', msg, opts.title]); return Promise.resolve(false); },
      openRemoteProject(meta) { this.calls.push(['openRemoteProject', meta]); return Promise.resolve(); },
    }, connected(false, [{ serverUrl: SRV, id: 'r1', name: 'Sketch' }]));
    await applyLaunchQuery({ app, stencil });
    assert.deepEqual(called(app, 'confirm'),
      [['confirm', `This link opens a shared project on ${SRV}. Connect to that server?`, 'Open shared project']], search);
    assert.deepEqual([called(app, 'connect'), called(app, 'openRemoteProject')], [[], []], search);
    assert.deepEqual(notices, [], search);
  }
});

test('a token belongs to the server it was paired with: a project on another origin connects without it', async () => {
  const OTHER = 'https://other.example';
  for (const hash of [`#project=${OTHER}/projects/r1&connect=${SRV}&token=abc`, `#connect=${SRV}&token=abc&server=${OTHER}&id=r1`]) {
    const { app, stencil } = boot('', hash, {
      confirm() { return Promise.resolve(true); },
      openRemoteProject(meta) { this.calls.push(['openRemoteProject', meta]); return Promise.resolve(); },
    }, (host) => {
      const live = new Set();
      host.connections = {
        has: (url) => live.has(url),
        connect: async (spec) => { live.add(spec.url); host.calls.push(['connect', spec]); },
        remoteProjects: async () => [{ serverUrl: OTHER, id: 'r1', name: 'Sketch' }],
      };
    });
    await applyLaunchQuery({ app, stencil });
    assert.deepEqual(called(app, 'connect'),
      [['connect', { url: SRV, token: 'abc' }], ['connect', { url: OTHER, token: '' }]], hash);
    assert.deepEqual(lastCall(app, 'openRemoteProject'), ['openRemoteProject', { serverUrl: OTHER, id: 'r1' }], hash);
  }
});

test('project= without any server opens a local project by name, else by id, else is one notice', async () => {
  const named = boot('?project=Alpha', '', { activeProjectId: null, _metas: [{ id: 'p9', name: 'Alpha' }] });
  await applyLaunchQuery(named);
  assert.deepEqual(lastCall(named.app, 'switchToProject'), ['switchToProject', 'p9']);

  const byId = boot('?project=p7', '', { switchToProject(id) { this.calls.push(['switchToProject', id]); return true; } });
  await applyLaunchQuery(byId);
  assert.deepEqual(lastCall(byId.app, 'switchToProject'), ['switchToProject', 'p7']);

  const missing = boot('?project=nowhere', '', { switchToProject() { return false; } });
  await applyLaunchQuery(missing);
  assert.deepEqual(texts(), ['Launch link: picture — no local project "nowhere"']);
});

test('project= naming a project the server lacks is one notice', async () => {
  const { app, stencil } = boot(`?project=${SRV}/projects/ghost`, '', {}, connected(true, []));
  await applyLaunchQuery({ app, stencil });
  assert.deepEqual(texts(), [`Launch link: picture — no project "ghost" on ${SRV}`]);
});

test('chat-dock= and chat=open reach the panel through the facade, dock first', async () => {
  const log = [];
  const { app, stencil } = boot('?chat=open&chat-dock=left', '', {
    chat: { open() { log.push('open'); }, dock(m) { log.push(`dock:${m}`); }, isOpen: () => false },
  });
  await applyLaunchQuery({ app, stencil });
  assert.deepEqual(log, ['dock:left', 'open']);
  assert.deepEqual(notices, []);
});
