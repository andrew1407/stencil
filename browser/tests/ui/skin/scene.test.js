// A skin's picture for an empty editor (js/ui/skin/scene.js): a versioned scene reopens only the project it made
// for that version of the picture; anything else — an older version, a removed project, a broken record — paints
// afresh. An unversioned one reopens the local project of its name.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

const storage = installMemoryStorage();
const reads = [];
// The file is taken and never decoded here: each case lands the picture itself, as the load would.
globalThis.FileReader = class { readAsDataURL(file) { reads.push(file); } };
const { settleSkinScene, createSkinScene, openSkinProject } = await import('../../../js/ui/skin/scene.js');

const KEY = 'drawingApp_skinScene_Neon';
const scene = (version) => ({ imageName: 'neon.png', projectName: 'Neon', version, image: { width: 40, height: 20 },
  blob: async () => new Blob(['png']), wordLines: (w, h) => [{ points: [{ x: 0, y: 0 }, { x: w, y: h }] }] });
const editor = (metas = []) => {
  const seen = { switched: [], filter: [], incognitoUi: 0 };
  const app = {
    image: null, activeProjectId: null, imageFilter: 'none',
    storage: { incognito: false, store: { list: () => metas } },
    settings: { setImageFilter: (f) => seen.filter.push(f) },
    updateIncognitoUI: () => { seen.incognitoUi += 1; },
    projectTransfer: { switchToProject: (id) => { seen.switched.push(id); app.image = { of: id }; app.activeProjectId = id; return true; } },
  };
  return { app, seen };
};
// Settles `sc` on `app`; a load it starts lands as the project `madeId`.
const settle = async (app, sc, madeId = 'made') => {
  reads.length = 0;
  const done = settleSkinScene(app, sc);
  for (let i = 0; i < 50 && !reads.length && !app.image; i++) await new Promise((r) => setImmediate(r));
  if (reads.length) { app.image = { of: madeId }; app.activeProjectId = madeId; }
  await done;
  return reads.slice();
};

test('a versioned scene with no record paints the picture under its name and remembers the project it became', async () => {
  storage.clear();
  const { app, seen } = editor();
  const files = await settle(app, scene(2));
  assert.deepEqual(files.map((f) => [f.name, f.type]), [['neon.png', 'image/png']]);
  assert.deepEqual(seen.switched, []);
  assert.deepEqual(JSON.parse(storage.getItem(KEY)), { id: 'made', version: 2 });
});

// [the case, the stored record, the projects in the list, whether the recorded project is reopened]
const RECORDS = [
  ['the same version, its project still here', { id: 'p1', version: 2 }, [{ id: 'p1', name: 'Renamed by the user' }], true],
  ['an older version of the picture', { id: 'p1', version: 1 }, [{ id: 'p1', name: 'Neon' }], false],
  ['a project since removed', { id: 'gone', version: 2 }, [{ id: 'p1', name: 'Neon' }], false],
  ['a project since moved to a server', { id: 'p1', version: 2 }, [{ id: 'p1', name: 'Neon', remoteId: 'r1' }], false],
  ['a record that is not JSON', '{oops', [{ id: 'p1', name: 'Neon' }], false],
  ['a record of another shape', [1, 2], [{ id: 'p1', name: 'Neon' }], false],
];
for (const [name, record, metas, reopened] of RECORDS) {
  test(`${name}: ${reopened ? 'that project is reopened' : 'the picture is painted afresh, the old project left alone'}`, async () => {
    storage.clear();
    storage.setItem(KEY, typeof record === 'string' ? record : JSON.stringify(record));
    const { app, seen } = editor(metas);
    const files = await settle(app, scene(2), 'fresh');
    assert.deepEqual([seen.switched, files.length], reopened ? [['p1'], 0] : [[], 1]);
    assert.deepEqual(JSON.parse(storage.getItem(KEY)), reopened ? record : { id: 'fresh', version: 2 });
  });
}

test('a picture that lands without becoming a project records nothing', async () => {
  storage.clear();
  const { app } = editor();
  await settle(app, scene(2), null);
  assert.equal(storage.getItem(KEY), null, 'no project to remember');
});

test('an unversioned scene reopens the local project of its name, whatever its case, never a server-linked one', async () => {
  storage.clear();
  const local = editor([{ id: 's1', name: 'neon', remoteId: 'r1' }, { id: 'l1', name: '  NEON ' }]);
  assert.deepEqual([(await settle(local.app, scene(undefined))).length, local.seen.switched], [0, ['l1']]);
  const server = editor([{ id: 's1', name: 'Neon', remoteId: 'r1' }]);
  assert.equal(openSkinProject(server.app, 'Neon'), false);
  assert.deepEqual([(await settle(server.app, scene(undefined))).length, server.seen.switched], [1, []]);
  assert.equal(storage.getItem(KEY), null, 'no version, no record');
});

test('painting leaves incognito and drops the filter before the file is read', async () => {
  const { app, seen } = editor();
  app.storage.incognito = true;
  app.imageFilter = 'sepia';
  reads.length = 0;
  const made = createSkinScene(app, scene(2));
  for (let i = 0; i < 50 && !reads.length; i++) await new Promise((r) => setImmediate(r));
  assert.deepEqual([app.storage.incognito, seen.incognitoUi, seen.filter], [false, 1, ['none']]);
  app.image = {};
  assert.equal(await made, true);
});
