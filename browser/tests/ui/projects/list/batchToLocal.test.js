// The batch bar's "Move to local" over a paired host's rows (js/ui/projects/list/batchActions.js): the
// host's project is copied, never removed, and the question and the toast say that.
import test from 'node:test';
import assert from 'node:assert/strict';
import { mountProjectsModal } from '../../../helpers/projectsModalRig.js';

const SERVER = 'https://srv.example';
const HOST = 'https://ab12cd34.pair.invalid';
const flush = async () => { for (let i = 0; i < 20; i++) await Promise.resolve(); };
const record = (id, serverUrl) => ({ id, name: id, serverUrl, hasImage: false, createdAt: 1, updatedAt: 1, version: 1 });

const run = async (t, records) => {
  const asked = [], notes = [], calls = [];
  const app = {
    confirm: async (message, opts) => { asked.push([message, opts.confirmLabel]); return true; },
    connections: { urls: [SERVER, HOST], has: () => true, get: () => null, remoteProjects: async () => records },
    projectTransfer: new Proxy({}, { get: (_, name) => async (meta) => { calls.push([name, meta.id]); } }),
  };
  const m = await mountProjectsModal(t, { metas: [], mode: 'none', app });
  m.doc.body.insertAdjacentHTML('beforeend', '<div id="notify-balloon"></div>');
  m.$('notify-balloon').notify = (text, kind) => notes.push([text, kind]);
  m.change('projects-filter', 'all');
  await flush();
  m.change('projects-filter', 'all');
  for (const row of m.rows()) {
    const box = row.children.find((c) => c.classList.contains('project-select'));
    box.checked = true;
    box.dispatch('change');
  }
  m.$('projects-batch-move-local').dispatch('click');
  await flush();
  return { asked, notes, calls };
};

test('a paired host\'s rows are copied, and the question and the toast say so', async (t) => {
  const { asked, notes, calls } = await run(t, [record('h1', HOST), record('h2', HOST)]);
  assert.deepEqual(asked, [['Copy 2 project(s) of the paired host to local? They stay with the host.', 'Copy']]);
  assert.deepEqual(calls.map(([name]) => name), ['copyServerProjectToLocal', 'copyServerProjectToLocal']);
  assert.deepEqual(notes, [['Copied to local (2)', 'ok']]);
});

test('a server\'s rows are moved as before, and a mixed selection names both', async (t) => {
  const moved = await run(t, [record('s1', SERVER)]);
  assert.deepEqual(moved.asked, [['Move 1 server project(s) to local? They will be removed from the server.', 'Move']]);
  assert.deepEqual(moved.notes, [['Moved to local (1)', 'ok']]);
  const mixed = await run(t, [record('s1', SERVER), record('h1', HOST)]);
  assert.match(mixed.asked[0][0], /^Move 1 server project\(s\) to local and copy 1 of the paired host\?/);
  assert.deepEqual(mixed.calls.map(([name]) => name).sort(), ['copyServerProjectToLocal', 'moveProjectToLocal']);
  assert.deepEqual(mixed.notes, [['Moved or copied to local (2)', 'ok']]);
});
