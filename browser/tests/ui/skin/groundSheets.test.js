// The skins' ground sheets (css/<skin>/ground.css): a skin that takes the accent's ring off the chat's jump pills by id
// gives the keyboard its ring back (the id outranks the skin's general :focus-visible rule), and destiny's smoke covers a narrow window.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const sheet = (skin) => readFileSync(new URL(`../../../css/${skin}/ground.css`, import.meta.url), 'utf8');
const PILLS = ':is(#chat-jump-top, #chat-jump-bottom)';

for (const skin of ['destiny', 'creed']) {
  test(`${skin}: the jump pills lose the pointer's outline and keep a keyboard ring`, () => {
    const css = sheet(skin);
    const at = (text) => css.indexOf(`:root[data-skin="${skin}"] ${PILLS}${text}`);
    assert.ok(at(',') >= 0 && /outline: none;/.test(css.slice(at(','), css.indexOf('}', at(',')))), 'the resting rule drops the outline');
    const ring = at(':focus-visible {');
    assert.ok(ring > at(','), 'a :focus-visible rule follows it, at the same weight');
    assert.match(css.slice(ring, css.indexOf('}', ring)), /outline: 1px solid var\(--\w+-frame\); outline-offset: 2px;/);
  });
}

// Destiny's smoke slides one tile right a loop: its sheets overhang the left edge by the wider tile, whatever the window's width.
test('destiny: the smoke sheets overhang the left edge by a whole far tile in a narrow window too', () => {
  const css = sheet('destiny');
  const far = Number(/@keyframes ds-smoke-far\s*\{[^}]*\}[^}]*translate3d\((\d+)px/.exec(css)[1]);
  const left = /body::after \{\s*content: ''; position: fixed; inset: -20% -10% -20% ([^;]+);/.exec(css)[1];
  assert.equal(left, `min(-60%, -${far}px)`);
});
