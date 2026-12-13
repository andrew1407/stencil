// The batch bar's Remove (js/ui/projects/list/batchActions.js): it asks first, a local row is removed here and a
// server row deleted from its server, and a row that could not go is named and comes back.
import test from 'node:test';
import assert from 'node:assert/strict';
import { mountProjectsModal } from '../../../helpers/projectsModalRig.js';

const SERVER = 'https://srv.example';
const flush = async () => { for (let i = 0; i < 20; i++) await Promise.resolve(); };
const record = (id) => ({ id, name: `Server ${id}`, serverUrl: SERVER, hasImage: false, createdAt: 1, updatedAt: 1, version: 1 });

const mount = async (t, { answer = true, refuse = [] } = {}) => {
  const asked = [], notes = [], removed = [], deleted = [];
  const metas = [{ id: 'a', name: 'Alpha', updatedAt: 3 }, { id: 'b', name: 'Beta', updatedAt: 2 }];
  let records = [record('r1'), record('r2')];
  const conn = { deleteProject: async (id) => {
    if (refuse.includes(id)) throw new Error('offline');
    deleted.push(id);
    records = records.filter((r) => r.id !== id);
  } };
  const app = {
    confirm: async (message, opts) => { asked.push([message, opts.title, !!opts.danger]); return answer; },
    connections: { urls: [SERVER], has: () => true, get: () => conn, remoteProjects: async () => records },
    projectTransfer: { removeProject: (id) => { removed.push(id); metas.splice(metas.findIndex((x) => x.id === id), 1); } },
  };
  const m = await mountProjectsModal(t, { metas, mode: 'none', app });
  m.doc.body.insertAdjacentHTML('beforeend', '<div id="notify-balloon"></div>');
  m.$('notify-balloon').notify = (text, kind) => notes.push([text, kind]);
  m.change('projects-filter', 'all');
  await flush();
  m.change('projects-filter', 'all');
  const tick = (keys) => {
    for (const row of m.rows().filter((r) => keys.includes(r.dataset.filterKey))) {
      const box = row.children.find((c) => c.classList.contains('project-select'));
      box.checked = true;
      box.dispatch('change');
    }
  };
  const settle = async () => { for (let i = 0; i < 8; i++) { await flush(); for (const { fn } of m.timers.splice(0)) fn(); } await flush(); };
  const remove = async () => { m.$('projects-batch-remove').dispatch('click'); await settle(); };
  return { m, asked, notes, removed, deleted, tick, remove };
};

test('Remove asks first, saying server projects are deleted; declined, nothing goes', async (t) => {
  const { m, asked, notes, removed, deleted, tick, remove } = await mount(t, { answer: false });
  tick(['local:a', `remote:${SERVER}:r1`]);
  await remove();
  assert.deepEqual(asked, [['Remove 2 selected project(s)? Server projects are deleted from the server.', 'Remove projects', true]]);
  assert.deepEqual([removed, deleted, notes], [[], [], []]);
  assert.equal(m.rows().length, 4, 'every row is still listed');
});

test('a local row is removed here, a server row deleted from its server, and the rest stay', async (t) => {
  const { m, notes, removed, deleted, tick, remove } = await mount(t);
  tick(['local:a', `remote:${SERVER}:r1`]);
  await remove();
  assert.deepEqual([removed, deleted], [['a'], ['r1']]);
  assert.deepEqual(m.keys().sort(), ['local:b', `remote:${SERVER}:r2`]);
  assert.deepEqual(notes, [['Projects cleared', 'ok']], 'said as the rest of the window says a removal');
});

test('a server that refuses one delete is named, the others go, and the refused row comes back', async (t) => {
  const { m, notes, removed, deleted, tick, remove } = await mount(t, { refuse: ['r1'] });
  tick(['local:a', `remote:${SERVER}:r1`, `remote:${SERVER}:r2`]);
  await remove();
  assert.deepEqual([removed, deleted], [['a'], ['r2']]);
  assert.deepEqual(notes, [['Removed 2 of 3 — failed on "Server r1": offline', 'fail']]);
  assert.deepEqual(m.keys().sort(), ['local:b', `remote:${SERVER}:r1`], 'the refused project is listed again');
});

test('when nothing could be removed the toast says so, and with nothing ticked Remove asks nothing', async (t) => {
  const { asked, notes, tick, remove } = await mount(t, { refuse: ['r1', 'r2'] });
  await remove();
  assert.deepEqual(asked, [], 'nothing ticked: no question');
  tick([`remote:${SERVER}:r1`, `remote:${SERVER}:r2`]);
  await remove();
  assert.deepEqual(notes, [['Could not remove "Server r1", "Server r2" — offline', 'fail']]);
});
