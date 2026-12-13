// The console window (js/ui/console/modal.js): composed once (its ids: ui-markup.test.js), the console icon ahead
// of the script one (its stylesheet, which never dims the page: tests/ui/cssContracts/core.test.js). The aside shell
// it rides is tests/ui/modal/multiWindow.test.js.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { layout } from '../../../js/ui/layout.js';
import { consoleModalInner } from '../../../js/ui/console/markup.js';

const MARKUP = layout();
const count = (needle) => MARKUP.split(needle).length - 1;

test('the window is composed once, the console icon before the script one', () => {
  assert.equal(count('<stencil-console-modal'), 1);
  assert.ok(MARKUP.indexOf('id="console-btn"') < MARKUP.indexOf('id="script-btn"'));
  assert.match(consoleModalInner(), /data-min-w="420" data-min-h="240"/);
  assert.match(consoleModalInner(), /accept="[^"]*\.stencil"/, 'a bare /upload takes a project file too');
});
