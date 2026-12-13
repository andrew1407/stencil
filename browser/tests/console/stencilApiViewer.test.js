// window.stencil for a viewer guest on its host's project (pair contract §6b): every member that would
// change the project throws the gate's reason and reaches nothing; an editor guest, a viewer on its
// own local project and a viewer the host made an editor all write as before.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStencil, makeApp, called } from '../helpers/stencilApiRig.js';
import { VIEW_ONLY } from '../../js/core/app/viewerLock.js';

const HOST = 'https://abcd1234.pair.invalid';
const SAID = { message: `stencil: ${VIEW_ONLY}` };
const LAYOUT = { imageWidth: 200, imageHeight: 300, lines: [{ points: [{ x: 1, y: 2 }, { x: 3, y: 4 }] }] };

// The controller's own rule (net/pair/controller.js viewing): a joined view guest, and the link is the host's.
const guestApp = (access, link = { address: HOST, remoteId: 'r1', version: 1 }) => {
  const app = makeApp({
    activeProjectId: 1, remoteLink: link, selectedLineIdx: 0,
    lines: [{ color: '#111111', thickness: 1, points: [{ x: 10, y: 20 }, { x: 30, y: 40 }] }],
    _metas: [{ id: 1, name: 'Shared', blank: true, blankColor: '#ffffff' }],
    _projects: { 1: { meta: { id: 1, name: 'Shared' }, payload: { layout: {} } } },
    originalImage: { width: 200, height: 300 }, image: { width: 200, height: 300 },
    cropRect: { x: 0, y: 0, width: 200, height: 300 }, showSelectionPanel() {},
  });
  app.renameProject = (id, name) => { app.calls.push(['renameProject', id, name]); return { id, name }; };
  app.pairing = { access, viewing: (l) => app.pairing.access === 'view' && !!l?.address && l.address === HOST };
  return app;
};

// name → the write, each through the facade a script or the console drives.
const WRITES = {
  rotateLeft: (s) => s.rotateLeft(),
  rotateRight: (s) => s.rotateRight(),
  flipImage: (s) => s.flipImage(),
  flipH: (s) => s.flipH(),
  rotate90: (s) => s.rotate90(),
  undo: (s) => s.undo(),
  redo: (s) => s.redo(),
  clearLines: (s) => s.clearLines(),
  startDrawing: (s) => s.startDrawing(),
  'drawing = true': (s) => { s.drawing = true; },
  'layout =': (s) => { s.layout = LAYOUT; },
  applyLayout: (s) => s.applyLayout(LAYOUT),
  setLines: (s) => s.setLines(LAYOUT.lines),
  crop: (s) => s.crop({ scale: 0.5 }),
  'apply({ filter })': (s) => s.apply({ filter: 'bw' }),
  'filter =': (s) => { s.filter = 'sepia'; },
  'settings.filterColor =': (s) => { s.settings.filterColor = '#00ff00'; },
  'pageSize =': (s) => { s.pageSize = 'A3'; },
  'formulaX =': (s) => { s.formulaX = 'x*2'; },
  'projectColor =': (s) => { s.projectColor = '#ff5623'; },
  'description =': (s) => { s.settings.description = 'mine now'; },
  'project.name =': (s) => { s.getProjectByName('Shared').name = 'Renamed'; },
  'project.color =': (s) => { s.getProjectByName('Shared').color = '#ff5623'; },
  'project.keywords =': (s) => { s.getProjectByName('Shared').keywords = ['a']; },
  'project.addKeywords': (s) => s.getProjectByName('Shared').addKeywords('a'),
  'project.blankColor =': (s) => { s.getProjectByName('Shared').blankColor = '#000000'; },
  'line.color =': (s) => { s.lines[0].color = '#00ff00'; },
  'line.thickness =': (s) => { s.lines[0].thickness = 9; },
  'line.name =': (s) => { s.lines[0].name = 'edge'; },
  'line.hide': (s) => s.lines[0].hide(),
  'line.apply': (s) => s.lines[0].apply({ style: 'dashed' }),
  'line.move': (s) => s.lines[0].move({ x: 5 }),
  'line.rotate': (s) => s.lines[0].rotate(90),
  'line.add': (s) => s.lines[0].add({ x: 1, y: 1 }),
  'line.remove': (s) => s.lines[0].remove(0),
  'point.x =': (s) => { s.lines[0].points[0].x = 99; },
  'point.move': (s) => s.lines[0].points[0].move({ x: 1 }),
  'point.apply': (s) => s.lines[0].points[0].apply({ size: 9 }),
  'point.remove': (s) => s.lines[0].points[0].remove(),
};

const snapshot = (app) => JSON.stringify([app.lines, app._metas, app.calls.length, app.isDrawing]);

test('a viewer on its host\'s project: every write throws the gate\'s reason and changes nothing', () => {
  for (const [name, write] of Object.entries(WRITES)) {
    const app = guestApp('view');
    const stencil = createStencil(app);
    const before = snapshot(app);
    assert.throws(() => write(stencil), SAID, name);
    assert.equal(snapshot(app), before, `${name} reached the editor`);
  }
});

// Every setting the shared project carries (console/settingsFacade.js PROJECT_SETTINGS) and every project member
// that writes it (console/project.js SHARED_WRITES), each tried — on the settings object and on the facade itself.
const SHARED_SETTINGS = {
  filter: 'sepia', filterColor: '#00ff00', pageSize: 'A3', pageWidth: 10, pageHeight: 12, pageFit: 'fitPortrait',
  pageAnchor: 'top', allowFormulas: true, formulaX: 'x*2', formulaY: 'y+1', projectColor: '#ff5623',
  description: 'mine now', keywords: ['a'],
};
const PROJECT_WRITES = {
  name: (p) => { p.name = 'Renamed'; }, color: (p) => { p.color = '#ff5623'; }, description: (p) => { p.description = 'd'; },
  keywords: (p) => { p.keywords = ['a']; }, blankColor: (p) => { p.blankColor = '#000000'; },
  addKeywords: (p) => p.addKeywords('a'), removeKeywords: (p) => p.removeKeywords('a'),
};

test('a viewer sets none of the shared project\'s settings, by either spelling, nor any of its project fields', () => {
  for (const [key, value] of Object.entries(SHARED_SETTINGS)) {
    for (const where of ['settings', 'facade']) {
      const app = guestApp('view');
      const stencil = createStencil(app);
      const target = where === 'settings' ? stencil.settings : stencil;
      if (!(key in target)) { assert.equal(where, 'facade', `settings.${key} exists`); continue; }
      const before = snapshot(app);
      assert.throws(() => { target[key] = value; }, SAID, `${where}.${key}`);
      assert.equal(snapshot(app), before, `${where}.${key} reached the editor`);
    }
  }
  for (const [name, write] of Object.entries(PROJECT_WRITES)) {
    const app = guestApp('view');
    const before = snapshot(app);
    assert.throws(() => write(createStencil(app).getProjectByName('Shared')), SAID, `project.${name}`);
    assert.equal(snapshot(app), before, `project.${name} reached the editor`);
  }
});

test('reading, zooming and copying stay a viewer\'s', () => {
  const app = guestApp('view');
  const stencil = createStencil(app);
  assert.equal(stencil.lines[0].color, '#111111');
  assert.equal(stencil.lines[0].points[0].x, 10);
  assert.equal(stencil.getProjectByName('Shared').name, 'Shared');
  stencil.zoomFit().copyLayout();
  stencil.lineColor = '#00ff00';   // what a NEW line would be drawn with: this editor's own
  assert.equal(called(app, 'fitToWindow').length, 1);
  assert.equal(called(app, 'copyLayoutToClipboard').length, 1);
  assert.equal(called(app, 'setColor').length, 1);
});

// The four the brief names, through to the recorded editor call.
const reaches = (app) => {
  const stencil = createStencil(app);
  stencil.rotateLeft();
  stencil.layout = LAYOUT;
  stencil.getProjectByName('Shared').name = 'Renamed';
  stencil.undo();
  stencil.filter = 'bw';
  stencil.lines[0].move({ x: 5 });
  assert.deepEqual(called(app, 'rotateImage'), [['rotateImage', -1]]);
  assert.equal(called(app, 'applyPastedLayout').length, 1);
  assert.deepEqual(called(app, 'renameProject'), [['renameProject', 1, 'Renamed']]);
  assert.equal(called(app, 'undo').length, 1);
  assert.deepEqual(called(app, 'setImageFilter'), [['setImageFilter', 'bw']]);
  assert.equal(app.lines[0].points[0].x, 15);
};

test('an editor guest writes as before', () => reaches(guestApp('edit')));

test('a viewer whose editor shows its own local project writes as before', () => reaches(guestApp('view', null)));

test('a viewer on another server\'s project writes as before', () => {
  reaches(guestApp('view', { address: 'https://srv.example', remoteId: 'r9', version: 3 }));
});

test('once the host makes the viewer an editor, the same facade writes', () => {
  const app = guestApp('view');
  const stencil = createStencil(app);
  assert.throws(() => stencil.rotateLeft(), SAID);
  app.pairing.access = 'edit';
  stencil.rotateLeft();
  assert.deepEqual(called(app, 'rotateImage'), [['rotateImage', -1]]);
  app.pairing.access = 'view';
  assert.throws(() => stencil.undo(), SAID, 'and a viewer again is refused again');
});

test('a viewer\'s write to a stored project of the host is refused by that project\'s own link', () => {
  const app = guestApp('view', null);
  app.activeProjectId = 2;
  app._metas.push({ id: 2, name: 'Mine' });
  app.pairing.links = { withLink: (m) => (m.id === 1 ? { ...m, address: HOST, remoteId: 'r1' } : m) };
  const stencil = createStencil(app);
  assert.throws(() => { stencil.getProjectByName('Shared').name = 'Renamed'; }, SAID);
  stencil.getProjectByName('Mine').name = 'Still mine';
  assert.deepEqual(called(app, 'renameProject'), [['renameProject', 2, 'Still mine']]);
});
