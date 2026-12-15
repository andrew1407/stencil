// Alt+Shift+C (hotkeysConfig.json openToolbarLook) opens the Top menu look straight from the page, falling from above the
// top centre as no control was pressed, and works from inside its own rename field; the info window names it.
// Desktop twin: tests/app/toolbar/MainWindow.toolbarLookHotkey.gui.cpp.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installDom, createStubElement } from '../../../helpers/dom.js';

const read = (p) => JSON.parse(readFileSync(new URL(`../../../../../common/config/${p}`, import.meta.url)));
const asked = [];
const editor = { toggle: (from) => asked.push(from) };
const doc = installDom({ querySelector: (sel) => (sel === 'stencil-toolbar-look-modal' ? editor : null) },
  { window: { addEventListener() {} } });
doc.register('toggle-controls', createStubElement('button'));
const { hotkeyActions } = await import('../../../../js/ui/bindings/keys/hotkeyActions.js');
const { HOTKEYS_WHILE_TYPING } = await import('../../../../js/ui/bindings/keys/hotkeyRules.js');

test('its own chord, free of every other default', () => {
  const keys = read('hotkeysConfig.json');
  const mine = keys.find((k) => k.id === 'openToolbarLook');
  assert.equal(mine?.default, 'Alt+Shift+C');
  assert.equal(keys.filter((k) => k.default === mine.default).length, 1, 'no other action shares it');
});

test('the chord toggles the editor from above the top centre, out of no control', () => {
  hotkeyActions({}).HK_HANDLERS.openToolbarLook();
  assert.equal(asked.length, 1);
  assert.equal(asked[0], null, 'a key presses no control: modal/shell.js falls it from above and rises it back up');
});

test('it answers while a text box has focus, so it closes again from the rename field', () => {
  assert.ok(HOTKEYS_WHILE_TYPING.includes('openToolbarLook'));
});

test('Controls & Shortcuts Info names it with its chord', () => {
  const rows = read('infoConfig.json').flatMap(([, list]) => list);
  assert.ok(rows.some(([what]) => what.includes('Top menu look') && what.includes('Alt+Shift+C')));
});
