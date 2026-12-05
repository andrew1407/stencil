// src/lib/control/dropdownMenu.js is a rule-for-rule PORT of browser/js/ui/control/dropdownMenu.js. Its
// behavioural cases (placement, flip, clamp, height cap, portal + put-back) live in
// browser/tests/ui/control/dropdownMenu.test.js; portParity.test.js pins the two sources identical,
// so the extension no longer duplicates that suite. What remains here is the stylesheet the list
// leans on; the select's behaviour runs in customSelectWiring.test.js and customSelectKeys.test.js.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { themeCss } from '../../helpers/sources.js';

// The list portaled while open, the outside press, the `hidden` mirror and press-drag-release run in
// customSelectWiring.test.js; every page enhancing its selects in pageSelects.test.js.
test('the enhanced list is themed and viewport-positioned while portaled', () => {
  const css = themeCss();
  assert.match(css, /\.cs-native \{ display: none; \}/, 'the native control is hidden, not removed');
  assert.match(css, /\.accent-dd-menu\.dd-portal \{[^}]*position: fixed/, 'the portaled menu is viewport-positioned');
  assert.match(css, /\.accent-dd-menu\.dd-portal \{[^}]*right: auto/, 'and anchored from the left it was given');
  // An in-flow list spans its TRIGGER, the way a native <select>'s does (user report). Only the
  // logo's badge menu, which hangs off a 26px mark, sizes to its rows instead.
  assert.match(css, /\.accent-dd-menu \{[^}]*left: 0; right: 0/, 'the list spans its trigger');
  assert.ok(!/\.accent-swatch-menu/.test(css), 'no per-picker width override survives');
  const options = readFileSync(new URL('../../../src/options/options.js', import.meta.url), 'utf8');
  assert.ok(!/accent-swatch-menu/.test(options), '…and nothing asks for one');
  assert.match(css, /\.logo-accent-menu \{[^}]*min-width: 168px/, 'the logo badge menu keeps its own size');
});

// The row under a press-drag (customSelectWiring.test.js, options/accentPicker.test.js) wears the
// latched hover the select sheet already paints.
test('a press-dragged row is painted like a hovered one', () => {
  assert.match(themeCss(), /\.accent-dd-opt:hover, \.accent-dd-opt\.dd-hover \{/);
});
