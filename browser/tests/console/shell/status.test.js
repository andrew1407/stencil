// The status line (js/console/shell/status.js): the Zig console's `image: …` line, with the
// history position, the temporary tag and the project's colour.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { statusLine, NO_IMAGE_STATUS, imageName } from '../../../js/console/shell/status.js';
import { padColumns, projectsRows, connectionsRows } from '../../../js/console/shell/format.js';

const app = (over = {}) => ({
  canvas: { width: 1280, height: 720 }, image: { width: 1280, height: 720 }, imageBaseName: 'photo', imageExt: 'jpg', pageSize: 'A4',
  customPageWidth: 0, customPageHeight: 0, activeProjectId: 'p1',
  storage: { incognito: false, store: { getMeta: (id) => (id === 'p1' ? { name: 'Plans', color: '#ff0000', imageExt: 'jpg' } : null) } },
  history: { history: [{}, {}], historyStep: 1 },
  ...over,
});

test('no image says so', () => {
  assert.deepEqual(statusLine(app({ image: null })), { text: NO_IMAGE_STATUS, name: '', color: '', temporary: false });
});

test('the line names the picture, its size, its page, and where the edits stand', () => {
  const s = statusLine(app());
  assert.equal(s.name, 'Plans.jpg');
  assert.equal(s.color, '#ff0000');
  assert.equal(s.temporary, false);
  assert.match(s.text, /^image: Plans\.jpg \(1280x720 px · A4 29\.7×21cm\)  \[3\/3\]$/);
});

test('an unsaved picture is temporary, at the original there is no position, a nameless one is "image"', () => {
  const s = statusLine(app({ activeProjectId: null, history: { history: [], historyStep: -1 } }));
  assert.equal(s.temporary, true);
  assert.match(s.text, /\[in-memory, temporary\]$/);
  assert.doesNotMatch(s.text, /\[\d+\/\d+\]/);
  assert.equal(imageName(app({ activeProjectId: null, imageBaseName: '', imageExt: '' })), 'image');
});

// The console's tables (js/console/shell/format.js): padded columns, the project rows local and
// remote, the active one marked, the long form with size, colour and date.
test('columns pad to the widest cell but the last', () => {
  assert.deepEqual(padColumns([['a', 'bb', 'c'], ['ddd', 'e', 'f']]), ['a    bb  c', 'ddd  e   f']);
});

test('projects: local rows then server rows, the active one starred, the long form adding columns', () => {
  const local = [{ id: 'p1', name: 'One', updatedAt: 0 }, { id: 'p2', name: 'Two', address: 'http://h', updatedAt: 0 }];
  const remote = [{ id: 'r1', name: 'Shared', serverUrl: 'http://s' }];
  const rows = projectsRows(local, remote, { activeId: 'p2' });
  assert.equal(rows.length, 3);
  assert.match(rows[0], /^ {2}One\s+local$/);
  assert.match(rows[1], /^\* Two\s+server http:\/\/h$/);
  assert.match(rows[2], /Shared\s+server http:\/\/s$/);
  const long = projectsRows([{ id: 'p1', name: 'One', imageWidth: 10, imageHeight: 5, color: '#ff0000', updatedAt: Date.UTC(2026, 0, 2, 3, 4) }], [], { long: true });
  assert.match(long[0], /10x5\s+#ff0000\s+2026-01-02 03:04$/);
  assert.deepEqual(projectsRows([], []), ['(no projects)']);
  assert.deepEqual(connectionsRows([]), ['(no server connections)']);
  assert.deepEqual(connectionsRows(['http://h']), ['  http://h']);
});
