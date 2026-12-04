// js/ui/settings/modal.js hotkeysAtDefaults: Reset All is off while every shortcut is its default, as Visuals ▸ Reset
// All is (user request); one moved or cleared binding turns it on.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import HOTKEY_DEFS from '../../../../common/config/hotkeysConfig.json' with { type: 'json' };

const { hotkeysAtDefaults } = await import('../../../js/ui/settings/modal.js');

// A registry stand-in: every id at a default of its own, `moved` holding the ones the user changed.
const keysWith = (moved = {}) => ({
  getDefault: (id) => `Alt+${id}`,
  get: (id) => (id in moved ? moved[id] : `Alt+${id}`),
});

test('every shortcut at its default: Reset All would change nothing', () => {
  assert.equal(hotkeysAtDefaults(keysWith()), true);
});

test('one rebound or cleared shortcut turns Reset All on', () => {
  const id = HOTKEY_DEFS[0].id;
  assert.equal(hotkeysAtDefaults(keysWith({ [id]: 'Ctrl+Q' })), false);
  assert.equal(hotkeysAtDefaults(keysWith({ [id]: null })), false, 'an unset binding is not its default');
});
