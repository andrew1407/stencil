// The extension's "Open in…" deep-link builders (src/lib/menu/openIn.js). Its builders are the
// browser's, byte for byte (tests/portParityFunctions.test.js), and the Telegram golden vectors are
// walked from the shared corpus (tests/llm/plan/fixtureWalkers.test.js); browser/tests/core/launch/
// deepLink.test.js holds their behaviour. Here: the two forms only the extension hands off, and its caps.

import { test } from 'node:test';
import assert from 'node:assert/strict';

import { buildStencilSchemeUrl, INLINE_WARN_CHARS, INLINE_MAX_CHARS } from '../../../src/lib/menu/openIn.js';

test('buildStencilSchemeUrl honours a custom scheme (operator config)', () => {
  assert.equal(
    buildStencilSchemeUrl({ scheme: 'stencil-dev', src: 'a.png' }),
    'stencil-dev://open?src=a.png'
  );
});

test('buildStencilSchemeUrl embeds a data: URL inline (the extension hand-off path)', () => {
  const url = buildStencilSchemeUrl({ src: 'data:image/png;base64,AAA', incognito: true });
  assert.equal(url, 'stencil://open?src=data%3Aimage%2Fpng%3Bbase64%2CAAA&incognito=1');
});

// ── Inline size guards (mirror browser/js/ui/modal/openInModal.js) ─────

test('inline size guards match the browser app', () => {
  assert.equal(INLINE_WARN_CHARS, 200_000);
  assert.equal(INLINE_MAX_CHARS, 1_000_000);
});
