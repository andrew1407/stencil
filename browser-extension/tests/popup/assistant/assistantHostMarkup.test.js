// One controller (popup/assistant.js) drives three host pages — popup, side panel, DevTools
// panel — each with its own copy of the composer markup; nothing at runtime makes them agree.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { animationsCss, popupCss } from '../../helpers/sources.js';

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

// Attachments belong to the user's turn (browser view.js parity).
test('user attachments render as thumbnails on the user side, not as assistant cards', () => {
  // The strip itself and its alt-only filename: tests/popup/assistant/sendLoop.test.js.
  assert.match(css, /#sec-assistant \.chat-attached \{[^}]*align-self: flex-end/);
  assert.match(css, /#sec-assistant \.chat-attached-thumb \{[^}]*object-fit: cover/);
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

// Only the composer takes a drop (browser .chat-drop-cue parity).
test('the drop target is the composer, cued by an animated icon over it', () => {
  const cue = /#sec-assistant \.chat-drop-cue \{([^}]*)\}/.exec(css);
  assert.ok(cue, 'the drop-over state paints an overlay in the composer');
  assert.match(cue[1], /position: absolute;/);
  assert.match(cue[1], /z-index: 5;/);
  // The overlay must never swallow the drag events the composer itself handles.
  assert.match(cue[1], /pointer-events: none;/);
  assert.match(cue[1], /color-mix\(in srgb, var\(--accent[^)]*\) 16%, var\(--panel\)\)/);
  assert.match(css, /#sec-assistant \.chat-composer\.drop-over \.chat-drop-cue \{ display: flex; \}/);
  // Neither the under-the-content tint nor the whole-section overlay remains.
  assert.ok(!/#sec-assistant\.drop-over/.test(css));
  assert.match(css, /^\.list\.drag-over \{/m, 'the list keeps its own outline+tint cue');
  // The composer as the target and its cue's parts: assistantBoot.test.js.
  const anims = animationsCss();
  assert.match(anims, /\.chat-drop-cue-icon \{ animation: chat-drop-bob/);
  assert.match(anims, /@keyframes chat-drop-bob/);
});

// A 28–56px thumbnail can't tell two screenshots apart.
test('hovering a small attachment thumbnail shows it large', () => {
  // The strip and the chips preview on <body>, captioned as data: transcriptFlow.test.js.
  assert.match(css, /\.chat-thumb-preview \{[^}]*position: fixed;/);
  assert.match(css, /\.chat-thumb-preview \{[^}]*pointer-events: none;/);
  // A GLANCE, not a lightbox — clamped so the surface underneath stays readable.
  assert.match(css, /\.chat-thumb-preview img \{[^}]*max-width: 220px;[^}]*max-height: 220px;/);
});

// The leave's mesh, its clock and Sliding's fade-out: transcriptFlow.test.js; the mask skipping the
// dust: assistantBoot.test.js. Opacity + transform only — an animated blur was the jank in the removal.
test('a chat entry leaves without an animated blur', () => {
  const anims = animationsCss();
  assert.match(anims, /@keyframes chatCardLeave/);
  assert.ok(!/chatCardLeave[\s\S]*?filter: blur/.test(anims), 'no blur in the leave keyframes');
});
