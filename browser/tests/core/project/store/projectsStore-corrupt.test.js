// A registry or payload the store did not write (js/core/project/store/projectsStore.js): text that
// is no JSON, JSON that is no array, rows that are no project — each reads as nothing instead of
// throwing, and the next save writes a clean registry over it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { ProjectsStore, REGISTRY_KEY, PROJECT_PREFIX } from '../../../../js/core/project/store/projectsStore.js';
import { createMemoryStorage } from '../../../helpers/memoryStorage.js';

const GOOD = { id: 'ok', name: 'Fine', updatedAt: 5 };
const seeded = (registry, payload = '{"image":null,"layout":{"lines":[]}}') =>
  new ProjectsStore(createMemoryStorage({ [REGISTRY_KEY]: registry, [PROJECT_PREFIX + 'ok']: payload }));

test('a registry that is no JSON array reads as empty, and the next save replaces it', () => {
  for (const raw of ['{not json', '{"a":1}', '"text"', '7', 'null', '']) {
    const store = seeded(raw);
    assert.deepEqual(store.list(), [], raw);
    assert.equal(store.getMeta('ok'), null, raw);
    assert.equal(store.get('ok'), null, raw);
    assert.equal(store.rename('ok', 'New'), null, raw);
    assert.equal(store.defaultName(), 'Untitled 1', raw);
    store.upsert({ id: 'n', name: 'N', updatedAt: 9 }, { image: null, layout: {} });
    assert.deepEqual(store.list().map((m) => m.id), ['n'], raw);
  }
});

test('rows that are no project are skipped; the real one beside them still lists, opens and renames', () => {
  const store = seeded(JSON.stringify([null, 'x', 7, [], {}, { name: 'no id' }, GOOD]));
  assert.deepEqual(store.list().map((m) => m.id), ['ok']);
  assert.equal(store.nameExists('fine'), true);
  assert.deepEqual(store.get('ok').payload.layout, { lines: [] });
  assert.equal(store.rename('ok', 'New').name, 'New');
  store.remove('ok');
  assert.deepEqual(store.list(), []);
});

test('a payload that is no JSON opens as a missing project; its row stays listed', () => {
  for (const payload of ['{broken', 'null', '']) {
    const store = seeded(JSON.stringify([GOOD]), payload);
    assert.equal(store.get('ok'), null, payload);
    assert.deepEqual(store.list().map((m) => m.name), ['Fine'], payload);
  }
});

test('a row whose fields are the wrong type is normalised where the store owns the field', () => {
  const store = seeded(JSON.stringify([{ id: 'ok', name: 'Fine', keywords: 'a,b', description: 7, autoRefresh: 'yes', refreshPeriod: 'aeon' }]));
  const meta = store.getMeta('ok');
  assert.deepEqual(meta.keywords, []);
  assert.equal(typeof meta.description, 'string');
  assert.equal(store.isExpired(meta, Date.now() + 1e12), false, 'no usable expiry never expires');
});
