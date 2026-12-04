// css/vice/tiles.css: a hovered box, or the caption it sits in, never loses its tick or takes a fill (user report:
// a ticked box went plain pink under the pointer and blinked as the pointer crossed its caption).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const css = readFileSync(new URL('../../css/vice/tiles.css', import.meta.url), 'utf8').replace(/\/\*[\s\S]*?\*\//g, '');
const rules = [...css.matchAll(/([^{}]+)\{([^{}]*)\}/g)].map(([, sel, body]) => ({ sel: sel.trim(), body }));
// Any selector part that can match a hovered checkbox: a bare `input` one, or one naming the checkbox.
const reachesBox = (part) => /:hover/.test(part) &&
  (/input\[type="checkbox"\]/.test(part) || (/\binput\b(?!\[|:not\(\[type="checkbox"\]\))/.test(part)));

test('no vice hover rule strips a checkbox tick or paints its fill', () => {
  for (const { sel, body } of rules) {
    const parts = sel.split(/,(?![^(]*\))/);
    if (!parts.some(reachesBox)) continue;
    assert.doesNotMatch(body, /background(-image|-color)?\s*:/, `${sel} touches the box's fill or tick`);
  }
});

test('a hovered box only rings its rim', () => {
  const hover = rules.find((r) => /input\[type="checkbox"\]:hover/.test(r.sel));
  assert.ok(hover, 'the checkbox hover rule exists');
  assert.match(hover.body, /outline:/);
});
