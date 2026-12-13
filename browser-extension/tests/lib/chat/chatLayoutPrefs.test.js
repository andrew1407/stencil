import { test } from 'node:test';
import assert from 'node:assert';
import { assistantSrc } from '../../helpers/sources.js';
import { readFileSync } from 'node:fs';

// "Swap message sides" on the extension's own pages. lib/chat/layoutPrefs.js is a byte-pinned copy
// (tests/portParity.test.js) whose behaviour browser/tests/ui/chat/chatLayoutPrefs.test.js holds.

// ── The menu item itself: between Clear history and Settings, in all three surfaces ──
test('"Swap message sides" sits between Clear history and Settings in every host page', () => {
  for (const rel of ['../../../src/popup/popup.html', '../../../src/sidepanel/sidepanel.html', '../../../src/devtools/panel.html']) {
    const html = readFileSync(new URL(rel, import.meta.url), 'utf8');
    const clear = html.indexOf('id="chat-clear"');
    const swap = html.indexOf('id="chat-swap-sides"');
    const settings = html.indexOf('id="chat-open-options"');
    assert.ok(clear > -1 && swap > -1 && settings > -1, `${rel} is missing one of the three items`);
    assert.ok(clear < swap && swap < settings, `${rel}: swap must sit between clear and settings`);
    assert.match(html, /id="chat-swap-sides"[^>]*>Swap message sides</);
  }
});

test('assistant.js wires the icon and the click — no cross-page watch (each page is its own session)', () => {
  const js = assistantSrc();
  assert.match(js, /\['chat-swap-sides', 'swap'\]/, 'the menu item gets the swap glyph');
  assert.match(js, /applyChatSide\(transcriptEl\)/, 'applied on mount');
  assert.match(js, /applyChatSide\(transcriptEl, toggleChatSide\(\)\)/, 'click flips + re-applies');
  assert.doesNotMatch(js, /watchChatSide/, 'no persisted state left to watch another page for');
});
