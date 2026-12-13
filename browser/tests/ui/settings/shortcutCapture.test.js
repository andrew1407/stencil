// The Keyboard Shortcuts window's capture (js/ui/settings/modal.js): a double-clicked cell waits for a combination,
// a free one is stored, one another action owns is refused as a failure, Escape or closing cancels, and the keys
// pressed meanwhile never reach the app's own shortcuts.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../helpers/menuDom.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import HOTKEY_DEFS from '../../../../common/config/hotkeysConfig.json' with { type: 'json' };

const doc = installMenuDom();
const storage = installMemoryStorage();
globalThis.window = { addEventListener() {}, removeEventListener() {}, innerWidth: 1000, innerHeight: 800, matchMedia: () => ({ matches: true }) };
globalThis.matchMedia = () => ({ matches: true });
globalThis.getComputedStyle = () => ({ display: 'block' });
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { StencilSettingsModal } = await import('../../../js/ui/settings/modal.js');
const { hotkeys } = await import('../../../js/core/settings/hotkeys.js');

const notes = [];
doc.body.innerHTML = `<button id="settings-btn"></button><div id="notify-balloon"></div>${StencilSettingsModal.template()}`;
doc.getElementById('notify-balloon').notify = (m, kind) => notes.push([m, kind]);
let confirms = true;
new StencilSettingsModal().wire({ confirm: async () => confirms });
const overlay = doc.getElementById('settings-modal-overlay');
const [FIRST, SECOND] = HOTKEY_DEFS.filter((d) => d.default);
const cell = (id) => doc.querySelector(`.hotkey-cell[data-id="${id}"]`);
const resetBtn = (id) => doc.querySelector(`.hotkey-reset-btn[data-id="${id}"]`);
const open = () => {
  hotkeys.resetAll();
  notes.length = 0;
  overlay.__stencilModal.open();
};
const press = (code, mods = {}) => doc.key(code.replace(/^Key|^Digit/, '').toLowerCase(), { code, ...mods });
const FREE = { code: 'KeyQ', mods: { ctrlKey: true, altKey: true, shiftKey: true }, combo: 'Ctrl+Alt+Shift+Q' };

test('every action is listed with its shortcut, and Reset All is off while nothing is changed', () => {
  open();
  assert.equal(doc.querySelectorAll('.hotkey-row').length, HOTKEY_DEFS.length);
  assert.equal(doc.getElementById('reset-all-hotkeys').disabled, true);
  assert.equal(resetBtn(FIRST.id).getAttribute('style'), 'visibility:hidden;', 'a default has nothing to reset');
});

test('a double-clicked cell waits; a bare modifier keeps it waiting; a free combination is stored and saved', () => {
  open();
  cell(FIRST.id).dispatch('dblclick');
  assert.ok(cell(FIRST.id).classList.contains('capturing'));
  assert.equal(cell(FIRST.id).textContent, 'press combination…');
  const mod = doc.key('Control', { code: 'ControlLeft', ctrlKey: true });
  assert.ok(!mod.prevented && cell(FIRST.id).classList.contains('capturing'), 'Ctrl alone is not a shortcut');
  const ev = press(FREE.code, FREE.mods);
  assert.ok(ev.prevented && ev.stopped, 'the keys go to the capture, not to the app');
  assert.equal(hotkeys.get(FIRST.id), FREE.combo);
  assert.equal(JSON.parse(storage.getItem('drawingApp_hotkeys'))[FIRST.id], FREE.combo);
  assert.ok(!cell(FIRST.id).classList.contains('capturing'), 'the row is drawn again');
  assert.equal(doc.getElementById('reset-all-hotkeys').disabled, false);
  assert.deepEqual(notes, []);
});

test('a combination another action owns is refused as a failure, and both shortcuts stay', () => {
  open();
  const taken = hotkeys.get(SECOND.id);
  cell(FIRST.id).dispatch('dblclick');
  const [mods, key] = [taken.split('+').slice(0, -1), taken.split('+').at(-1)];
  press(key.length === 1 ? (/\d/.test(key) ? `Digit${key}` : `Key${key}`) : key,
    { ctrlKey: mods.includes('Ctrl'), altKey: mods.includes('Alt'), shiftKey: mods.includes('Shift'), metaKey: mods.includes('Meta') });
  assert.deepEqual([hotkeys.get(FIRST.id), hotkeys.get(SECOND.id)], [hotkeys.getDefault(FIRST.id), taken]);
  assert.equal(notes.length, 1);
  assert.equal(notes[0][1], 'fail', 'a refusal wears the failure look, not the success tick');
  assert.ok(notes[0][0].includes(`already used by "${SECOND.label}"`));
  assert.ok(!cell(FIRST.id).classList.contains('capturing'));
});

test('the same keys are the same combination however a stored shortcut orders its modifiers, or cases its key', () => {
  open();
  hotkeys.set(SECOND.id, 'Shift+Alt+Ctrl+q');
  cell(FIRST.id).dispatch('dblclick');
  press(FREE.code, FREE.mods);
  assert.equal(hotkeys.get(FIRST.id), hotkeys.getDefault(FIRST.id), 'two actions never share one combination');
  assert.equal(notes.at(-1)?.[1], 'fail');
  cell(SECOND.id).dispatch('dblclick');
  press(FREE.code, FREE.mods);
  assert.equal(hotkeys.get(SECOND.id), 'Shift+Alt+Ctrl+q', 'its own combination pressed again is no change');
  assert.equal(notes.length, 1);
});

test('Escape cancels the capture and does not close the window; with no capture the keys are left alone', () => {
  open();
  cell(FIRST.id).dispatch('dblclick');
  const esc = doc.key('Escape');
  assert.ok(esc.prevented && esc.stopped);
  assert.equal(hotkeys.get(FIRST.id), hotkeys.getDefault(FIRST.id));
  assert.ok(overlay.classList.contains('modal-open') && !cell(FIRST.id).classList.contains('capturing'));
  const idle = press(FREE.code, FREE.mods);
  assert.ok(!idle.prevented, 'nothing is waiting: the key is the app\'s');
  assert.equal(hotkeys.get(FIRST.id), hotkeys.getDefault(FIRST.id));
});

test('a second cell takes the capture over, and closing the window drops it', () => {
  open();
  cell(FIRST.id).dispatch('dblclick');
  cell(SECOND.id).dispatch('dblclick');
  assert.ok(!cell(FIRST.id).classList.contains('capturing') && cell(SECOND.id).classList.contains('capturing'), 'one at a time');
  doc.getElementById('settings-close').click();
  press(FREE.code, FREE.mods);
  assert.equal(hotkeys.get(SECOND.id), hotkeys.getDefault(SECOND.id), 'a key after the close binds nothing');
});

test('a row\'s reset puts its default back; Reset All asks first', async () => {
  open();
  cell(FIRST.id).dispatch('dblclick');
  press(FREE.code, FREE.mods);
  assert.equal(resetBtn(FIRST.id).getAttribute('style'), null, 'a moved shortcut shows its reset');
  resetBtn(FIRST.id).click();
  assert.equal(hotkeys.get(FIRST.id), hotkeys.getDefault(FIRST.id));
  hotkeys.set(FIRST.id, FREE.combo);
  confirms = false;
  await doc.getElementById('reset-all-hotkeys').listeners('click')[0].fn();
  assert.equal(hotkeys.get(FIRST.id), FREE.combo, 'declined: nothing is reset');
  confirms = true;
  await doc.getElementById('reset-all-hotkeys').listeners('click')[0].fn();
  assert.equal(hotkeys.get(FIRST.id), hotkeys.getDefault(FIRST.id));
  assert.deepEqual(notes.at(-1), ['Hotkeys reset to defaults', 'ok']);
});
