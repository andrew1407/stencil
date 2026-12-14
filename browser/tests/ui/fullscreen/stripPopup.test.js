// A list a fullscreen strip or the points list opened (control/dropdownMenu.js portals it to <body>) holds that panel
// up while it is open: the pointer moving onto a list that hangs past the panel never takes the panel, nor the
// trigger the list is placed against, away under it. Desktop twin: MainWindow.fullscreenReveals.gui.cpp.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { createFsPanels } from '../../../js/ui/fullscreen/panels.js';

const GRACE_MS = 400;

const setup = (t) => {
  const portals = [];
  const doc = installDom({ autoCreateById: true, querySelectorAll: (sel) => (sel === 'body > .dd-portal' ? portals : []) });
  doc.body.classList.add('fullscreen-mode');
  doc.getElementById('fs-selection-panel').style.display = 'none';
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const fsControlsPanel = doc.getElementById('fs-controls-panel');
  const fsPointsPanel = doc.getElementById('fs-points-panel');
  const panels = createFsPanels({ fsControlsPanel, fsPointsPanel, dust: () => false });
  // A trigger inside `panel` whose list is open on <body>; the returned close hides it.
  const openFrom = (panel) => {
    const trigger = createStubElement('button');
    panel.appendChild(trigger);
    const menu = createStubElement('ul', { hidden: false, __ddTrigger: trigger });
    portals.push(menu);
    return () => { menu.hidden = true; };
  };
  return { panels, fsControlsPanel, fsPointsPanel, openFrom };
};
const shown = (el) => el.classList.contains('fs-panel-visible');

test('the strip stays up while a list it opened is open, and goes once it shuts', (t) => {
  const { panels, fsControlsPanel, openFrom } = setup(t);
  panels.showControlsPanel();
  const close = openFrom(fsControlsPanel);
  panels.hideControlsPanel();
  t.mock.timers.tick(GRACE_MS * 5);
  assert.ok(shown(fsControlsPanel), 'the pointer on the list left the strip, which stays');
  close();
  t.mock.timers.tick(GRACE_MS);
  assert.ok(!shown(fsControlsPanel), 'with the list shut the pending hide goes through');
});

test('the points list stays up while a list it opened is open, as the strip does', (t) => {
  const { panels, fsPointsPanel, openFrom } = setup(t);
  panels.showPointsPanel();
  const close = openFrom(fsPointsPanel);
  panels.hidePointsPanel();
  t.mock.timers.tick(GRACE_MS * 5);
  assert.ok(shown(fsPointsPanel), 'the list stays under its open menu');
  close();
  t.mock.timers.tick(GRACE_MS);
  assert.ok(!shown(fsPointsPanel));
});

test('a list another panel opened holds neither', (t) => {
  const { panels, fsControlsPanel, fsPointsPanel, openFrom } = setup(t);
  panels.showPointsPanel();
  openFrom(fsControlsPanel);
  panels.hidePointsPanel();
  t.mock.timers.tick(GRACE_MS);
  assert.ok(!shown(fsPointsPanel), "the strip's list is not the points list's to hold");
});
