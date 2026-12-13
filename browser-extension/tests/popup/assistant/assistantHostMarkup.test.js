// One controller (popup/assistant.js) drives three host pages — popup, side panel, DevTools
// panel — each with its own copy of the composer markup; nothing at runtime makes them agree.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { popupCss } from '../../helpers/sources.js';

const css = popupCss();

const HOSTS = {
  popup: 'src/popup/popup.html',
  sidepanel: 'src/sidepanel/sidepanel.html',
  devtools: 'src/devtools/panel.html',
};

// Every id popup/assistant.js resolves on its host page.
const REQUIRED_IDS = [
  'chat-transcript', 'chat-tray', 'chat-input', 'chat-send',
  'chat-more-btn', 'chat-more-menu', 'chat-status-dot',
  'chat-attach-btn', 'chat-attach-input', 'chat-clear', 'chat-open-options',
  'chat-jumps', 'chat-jump-top', 'chat-jump-bottom', 'chat-swap-sides',
];

const html = Object.fromEntries(
  Object.entries(HOSTS).map(([name, path]) => [name, readFileSync(new URL('../../../' + path, import.meta.url), 'utf8')]));

for (const [name, path] of Object.entries(HOSTS)) {
  test(`${name} (${path}) carries every id the assistant controller resolves`, () => {
    for (const id of REQUIRED_IDS) {
      assert.ok(html[name].includes(`id="${id}"`),
        `${path} is missing id="${id}" — the assistant section will throw on boot there`);
    }
  });
}

test('the composer keeps attach / clear / settings behind the … on every host', () => {
  for (const [name, path] of Object.entries(HOSTS)) {
    const menu = html[name].slice(html[name].indexOf('id="chat-more-menu"'));
    const body = menu.slice(0, menu.indexOf('</span>'));
    for (const id of ['chat-attach-btn', 'chat-clear', 'chat-open-options']) {
      assert.ok(body.includes(`id="${id}"`), `${path}: ${id} should live inside the … menu`);
    }
    // The menu ships closed, or it would cover the transcript on open.
    assert.match(menu.slice(0, 120), /hidden/, `${path}: the … menu should start hidden`);
  }
});

// A turn's side-notes are the .warn note; .msg.error is for failed turns (browser/desktop parity).
test('plan warnings render as neutral notes, never in the error style', () => {
  // Routed through addWarn, never the error bubble: transcriptFlow.test.js.
  const warn = /#sec-assistant \.warn \{([^}]*)\}/.exec(css);
  assert.ok(warn, 'the .warn note has its own rule');
  assert.match(warn[1], /var\(--yellow\)/, 'a warning is toned yellow…');
  assert.ok(!warn[1].includes('var(--danger)'), '…not the danger red');
});

// Unbounded, the Assistant squeezes the found-resources list to one clipped row.
test('the popup column keeps the resource list alive when the Assistant expands', () => {
  assert.match(css, /\.list \{ flex: 1 1 auto; min-height: 120px; \}/,
    'the list is content-sized so it ABSORBS the shrink (flex: 1 alone cannot), down to a floor');
  assert.match(css, /\.filters \{ flex: 0 0 auto; \}/,
    'the filter block keeps its natural height — shrinking it cut its chip rows in half');
  assert.match(css, /overflow-y: auto;\n\}/,
    'and the whole popup column scrolls as a last resort instead of clipping controls');
  assert.match(css, /#sec-assistant \{ flex: 0 0 auto; min-height: 0; max-height: min\(360px, 60vh\); \}/,
    'the Assistant is capped, and never squeezed — its composer must stay on screen');
  assert.match(css, /\.chat-transcript \{[^}]*flex: 1 1 auto; min-height: 56px;/,
    'inside it, the transcript is what gives up height — it scrolls');
});
