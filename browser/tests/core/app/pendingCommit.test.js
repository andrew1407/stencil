// The debounced edit commit (js/core/app/pendingCommit.js): a burst commits once, an undo lands it
// before stepping back, and a commit whose picture or project changed under it is dropped.
import test from 'node:test';
import assert from 'node:assert/strict';
import constants from '../../../../common/config/constants.json' with { type: 'json' };
import { commitLater, dropCommits, flushCommits, pendingCommits } from '../../../js/core/app/pendingCommit.js';
import { EditingBase } from '../../../js/core/app/editing.js';
import { HistoryStack } from '../../../js/core/historyStack.js';
import { installDom } from '../../helpers/dom.js';

installDom();

const ms = constants.DEBOUNCE.editCommitMs;

test('a burst commits once, after it goes quiet', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const app = { originalImage: {}, activeProjectId: 'a' };
  let n = 0;
  for (let i = 0; i < 5; i++) commitLater(app, 'turn', () => { n += 1; });
  assert.equal(pendingCommits(app), 1);
  t.mock.timers.tick(ms);
  assert.deepEqual([n, pendingCommits(app)], [1, 0]);
});

test('a flush lands the commit now, and its timer never fires again', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const app = { originalImage: {}, activeProjectId: 'a' };
  let n = 0;
  commitLater(app, 'turn', () => { n += 1; });
  commitLater(app, 'transform', () => { n += 10; });
  flushCommits(app);
  assert.deepEqual([n, pendingCommits(app)], [11, 0]);
  t.mock.timers.tick(ms);
  assert.equal(n, 11);
});

test('a commit whose picture or project changed under it is dropped', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const app = { originalImage: {}, activeProjectId: 'a' };
  let n = 0;
  commitLater(app, 'turn', () => { n += 1; });
  app.activeProjectId = 'b';
  t.mock.timers.tick(ms);
  commitLater(app, 'turn', () => { n += 1; });
  app.originalImage = {};
  flushCommits(app);
  assert.deepEqual([n, pendingCommits(app)], [0, 0]);
});

test('an undo during a burst takes the burst back, not the step before it', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const history = new HistoryStack();
  history.reset({ lines: [], tag: 'opened' }, 0);
  const restored = [];
  const app = Object.assign(Object.create(EditingBase.prototype), {
    history, originalImage: {}, activeProjectId: 'a', isDrawing: false, lines: [{ points: [] }], selectedLineIdx: 0, showSelectionPanel() {}, coordTable: { update() {} },
    restoreHistoryStep: (m) => restored.push(m.tag), renderer: { redraw() {}, effectiveCompareMode: () => 'none' },
    pairing: null, changes: { emit() {} },
  });
  history.push({ lines: [], tag: 'cropped' });
  commitLater(app, 'turn', () => history.push({ lines: [], tag: 'tilted' }));
  app.undo();
  assert.deepEqual(restored, ['cropped']);
  assert.equal(pendingCommits(app), 0);
});

test('a step pushed mid-burst supersedes the burst: no second push of the same state', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const history = new HistoryStack();
  history.reset({ lines: [], tag: 'opened' }, 0);
  const app = { originalImage: {}, activeProjectId: 'a' };
  commitLater(app, 'turn', () => history.push({ lines: [], tag: 'tilted' }));
  dropCommits(app);
  history.push({ lines: [], tag: 'drew' });
  t.mock.timers.tick(ms);
  assert.deepEqual([history.history.length, pendingCommits(app)], [2, 0]);
});

test('a flushed commit that pushes a step drops the ones still pending: one step, not two', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const app = { originalImage: {}, activeProjectId: 'a' };
  const pushed = [];
  commitLater(app, 'transform', () => { pushed.push('transform'); dropCommits(app); });
  commitLater(app, 'turn', () => pushed.push('turn'));
  flushCommits(app);
  t.mock.timers.tick(ms);
  assert.deepEqual([pushed, pendingCommits(app)], [['transform'], 0]);
});
