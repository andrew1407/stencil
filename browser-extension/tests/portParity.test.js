// The extension can't import across subprojects, so a few browser modules are duplicated
// into src/ as rule-for-rule PORTS. Their behavioural cases live in browser/tests/; this
// is the drift guard that lets the extension drop those duplicated suites: whole-file pairs here,
// per-declaration ports in portParityFunctions.test.js. Body differences are never normalized
// away — a rewording in either copy fails the pair.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

// name → [browser copy, extension copy], both relative to this file.
const MANIFEST = [
  // The one HTML escaper both surfaces (and tipContent below) re-export.
  ['escapeHtml', '../../browser/js/ui/escapeHtml.js', '../src/lib/escapeHtml.js'],
  ['tipContent', '../../browser/js/ui/tip/content.js', '../src/lib/tip/content.js'],
  // tipContent's keys half: the key vocabulary and the keycaps it draws.
  ['tipKeys', '../../browser/js/ui/tip/keys.js', '../src/lib/tip/keys.js'],
  ['numericInput', '../../browser/js/ui/control/numericInput.js', '../src/lib/control/numericInput.js'],
  // The numeric field's evaluator, pure and DOM-free, so the copy is the whole file.
  ['numericExpr', '../../browser/js/ui/control/numericExpr.js', '../src/lib/control/numericExpr.js'],
  ['dropdownMenu', '../../browser/js/ui/control/dropdownMenu.js', '../src/lib/control/dropdownMenu.js'],
  // A popup's one Escape owner and a listbox's keyboard walk: pure DOM wiring, so each copy is the whole file.
  ['popupEscape', '../../browser/js/ui/popup/escape.js', '../src/lib/popup/escape.js'],
  ['popupListKeys', '../../browser/js/ui/popup/listKeys.js', '../src/lib/popup/listKeys.js'],
  ['popupEscapeDts', '../../browser/js/ui/popup/escape.d.ts', '../src/lib/popup/escape.d.ts'],
  ['popupListKeysDts', '../../browser/js/ui/popup/listKeys.d.ts', '../src/lib/popup/listKeys.d.ts'],
  ['controlTooltip', '../../browser/js/ui/tip/controlTooltip.js', '../src/lib/tip/controlTooltip.js'],
  // The hold a control drag puts on every tooltip, which the control tip asks: pure module state.
  ['tipHold', '../../browser/js/ui/tip/tipHold.js', '../src/lib/tip/tipHold.js'],
  // A written shortcut against a keystroke: pure, so the copy is the whole file.
  ['comboMatch', '../../browser/js/ui/control/comboMatch.js', '../src/lib/control/comboMatch.js'],
  ['scrollbarHover', '../../browser/js/ui/control/scrollbarHover.js', '../src/lib/control/scrollbarHover.js'],
  // A thumb's arithmetic and the menu bar it draws: pure, so each copy is the whole file.
  ['thumbMetrics', '../../browser/js/ui/control/thumbMetrics.js', '../src/lib/control/thumbMetrics.js'],
  ['menuScrollbar', '../../browser/js/ui/control/menuScrollbar.js', '../src/lib/control/menuScrollbar.js'],
  // The cloud's two halves: the flight table a grain is posed by, and the shape it wears.
  ['dustFlight', '../../browser/js/ui/dust/flight.js', '../src/lib/dust/flight.js'],
  ['dustGrain', '../../browser/js/ui/dust/grain.js', '../src/lib/dust/grain.js'],
  // The one-canvas dust cloud every element-sized flight rides: pure flight table +
  // painter, so the copy is the whole file.
  ['dustCloud', '../../browser/js/ui/dust/cloud.js', '../src/lib/dust/cloud.js'],
  // The motion modes' glyphs: pure SVG strings, so the copy is the whole file.
  ['motionIcons', '../../browser/js/ui/motion/icons.js', '../src/lib/motionIcons.js'],
  // The crop rect's flight between two shapes: a pure rAF ramp, so the copy is the whole file.
  ['rectTween', '../../browser/js/ui/motion/rectTween.js', '../src/lib/rectTween.js'],
  // A typed crop side, the other by the aspect: pure, over the ported cropGeometry, the whole file.
  ['cropSize', '../../browser/js/core/parse/cropSize.js', '../src/lib/image/cropSize.js'],
  ['cropSizeFields', '../../browser/js/ui/cropSize/fields.js', '../src/lib/image/cropSizeFields.js'],
  // A long list as a window of its on-screen rows: the shape comes from the caller, so the copy is the whole file.
  ['rowWindow', '../../browser/js/ui/panel/rowWindow.js', '../src/lib/virtualList/rowWindow.js'],
  // The picture's quarter turn: one WAAPI flight on the clock its caller hands it.
  ['quarterTurn', '../../browser/js/ui/motion/quarterTurn.js', '../src/lib/motion/quarterTurn.js'],
  // The Sliding mode's window flight vars: pure, so the copy is the whole file.
  ['genie', '../../browser/js/ui/motion/genie/vars.js', '../src/lib/motion/genie/vars.js'],
  ['genieWarp', '../../browser/js/ui/motion/genie/warp.js', '../src/lib/motion/genie/warp.js'],
  ['genieShot', '../../browser/js/ui/motion/genie/shot.js', '../src/lib/motion/genie/shot.js'],
  ['genieFlight', '../../browser/js/ui/motion/genie/flight.js', '../src/lib/motion/genie/flight.js'],
  ['genieNeon', '../../browser/js/ui/motion/genie/neon.js', '../src/lib/motion/genie/neon.js'],
  ['genieNeonLight', '../../browser/js/ui/motion/genie/neonLight.js', '../src/lib/motion/genie/neonLight.js'],
  ['genieNoise', '../../browser/js/ui/motion/genie/noise.js', '../src/lib/motion/genie/noise.js'],
  ['genieNeonRim', '../../browser/js/ui/motion/genie/neonRim.js', '../src/lib/motion/genie/neonRim.js'],
  // A surface held as a copy while it leaves (Sliding's fresh picture, Transition's exit): pure DOM, the whole file.
  ['leaveCopy', '../../browser/js/ui/motion/surface/leaveCopy.js', '../src/lib/motion/leaveCopy.js'],
  ['leaveCopyDts', '../../browser/js/ui/motion/surface/leaveCopy.d.ts', '../src/lib/motion/leaveCopy.d.ts'],
  // The retrowave lamps' flicker; each page's frames and blocking windows are its own lampFrames.js.
  ['retrowaveLamps', '../../browser/js/ui/retrowave/lamps.js', '../src/lib/retrowave/lamps.js'],
  ['retrowaveLampsDts', '../../browser/js/ui/retrowave/lamps.d.ts', '../src/lib/retrowave/lamps.d.ts'],
  // The destiny emblems' geometry and part lists: pure, so each copy is the whole file.
  ['destinyShapes', '../../browser/js/ui/destiny/runes/shapes.js', '../src/lib/destiny/runes/shapes.js'],
  ['destinyShapesDts', '../../browser/js/ui/destiny/runes/shapes.d.ts', '../src/lib/destiny/runes/shapes.d.ts'],
  ['destinyEditing', '../../browser/js/ui/destiny/runes/editing.js', '../src/lib/destiny/runes/editing.js'],
  ['destinyEditingDts', '../../browser/js/ui/destiny/runes/editing.d.ts', '../src/lib/destiny/runes/editing.d.ts'],
  ['destinyDocuments', '../../browser/js/ui/destiny/runes/documents.js', '../src/lib/destiny/runes/documents.js'],
  ['destinyDocumentsDts', '../../browser/js/ui/destiny/runes/documents.d.ts', '../src/lib/destiny/runes/documents.d.ts'],
  ['destinyChrome', '../../browser/js/ui/destiny/runes/chrome.js', '../src/lib/destiny/runes/chrome.js'],
  ['destinyChromeDts', '../../browser/js/ui/destiny/runes/chrome.d.ts', '../src/lib/destiny/runes/chrome.d.ts'],
  // The creed sea's math and the sky layer holding it; the sea's painter is a per-declaration port.
  ['creedField', '../../browser/js/ui/creed/field.js', '../src/lib/creed/field.js'],
  ['creedFieldDts', '../../browser/js/ui/creed/field.d.ts', '../src/lib/creed/field.d.ts'],
  ['creedSky', '../../browser/js/ui/creed/sky.js', '../src/lib/creed/sky.js'],
  ['creedSkyDts', '../../browser/js/ui/creed/sky.d.ts', '../src/lib/creed/sky.d.ts'],
  ['creedSeaDts', '../../browser/js/ui/creed/sea.d.ts', '../src/lib/creed/sea.d.ts'],
  // The playstencil sky layer holding the wave; the wave's painter is a per-declaration port.
  ['playStencilSky', '../../browser/js/ui/playstencil/sky.js', '../src/lib/playstencil/sky.js'],
  ['playStencilSkyDts', '../../browser/js/ui/playstencil/sky.d.ts', '../src/lib/playstencil/sky.d.ts'],
  ['playStencilWaveDts', '../../browser/js/ui/playstencil/wave.d.ts', '../src/lib/playstencil/wave.d.ts'],
  // The feelstencil light layer: CSS moves it, so the copy is the whole file.
  ['feelStencilSky', '../../browser/js/ui/feelstencil/sky.js', '../src/lib/feelstencil/sky.js'],
  ['feelStencilSkyDts', '../../browser/js/ui/feelstencil/sky.d.ts', '../src/lib/feelstencil/sky.d.ts'],
  // The shared LLM client: per-surface wording/token defaults live in surface.js,
  // so the client itself differs only in its header + providers.json import path.
  ['llmClient', '../../browser/js/llm/client.js', '../src/llm/client.js'],
  // The typed LlmError and the one JSON POST every provider goes through.
  ['llmHttp', '../../browser/js/llm/http.js', '../src/llm/http.js'],
  ['llmReplyImages', '../../browser/js/llm/replyImages.js', '../src/llm/replyImages.js'],
  // The §10 user-echo guard's whole-word rule and whose turns it reads: pure, so the copy is the whole file.
  ['llmUserEcho', '../../browser/js/llm/plan/userEcho.js', '../src/llm/plan/userEcho.js'],
  // The capped body read a server's and a provider's reply go through: pure, the whole file.
  ['cappedBody', '../../browser/js/net/cappedBody.js', '../src/lib/connection/cappedBody.js'],
  // The registry-driven validation engine: pure, registry-in/verdict-out, so the copy
  // is the whole file.
  ['opSchema', '../../browser/js/llm/plan/opSchema.js', '../src/llm/plan/schema.js'],
  // Its closure-free base: predicates, the SchemaError, message paths, the native rules.
  ['opSchemaBase', '../../browser/js/llm/plan/opSchemaBase.js', '../src/llm/plan/opSchemaBase.js'],
  // The §1 JSON caps over a parsed plan (E_JSON_LIMIT): pure, so the copy is the whole file.
  ['planCaps', '../../browser/js/llm/plan/planCaps.js', '../src/llm/plan/planCaps.js'],
  // The un-persisted "Swap message sides" preference: pure module state, so the copy is
  // the whole file.
  ['chatLayoutPrefs', '../../browser/js/ui/chat/layoutPrefs.js', '../src/lib/chat/layoutPrefs.js'],
  // The logo shows' pure half: the table's rules, the kinematics, the cloud, the painter, the
  // pointer memory and the notice's golden shining.
  ['stageRules', '../../browser/js/ui/logo/stageRules.js', '../src/lib/logo/stageRules.js'],
  ['stageMotion', '../../browser/js/ui/logo/stageMotion.js', '../src/lib/logo/stageMotion.js'],
  ['stageCloud', '../../browser/js/ui/logo/stageCloud.js', '../src/lib/logo/stageCloud.js'],
  ['stagePaint', '../../browser/js/ui/logo/stagePaint.js', '../src/lib/logo/stagePaint.js'],
  ['logoPointer', '../../browser/js/ui/logo/pointer.js', '../src/lib/logo/pointer.js'],
  ['toastGlow', '../../browser/js/ui/dust/toastGlow.js', '../src/lib/logo/toastGlow.js'],
  // A dropdown's Alt-hover peek, riding the mini window's gesture machine below.
  ['altPeek', '../../browser/js/ui/tip/altPeek.js', '../src/lib/tip/altPeek.js'],
  // The typed boundaries the extension copies unchanged from the browser's own .d.ts.
  ['dblResetDts', '../../browser/js/ui/control/reset/dblReset.d.ts', '../src/lib/control/dblReset.d.ts'],
  ['thumbMetricsDts', '../../browser/js/ui/control/thumbMetrics.d.ts', '../src/lib/control/thumbMetrics.d.ts'],
  ['menuScrollbarDts', '../../browser/js/ui/control/menuScrollbar.d.ts', '../src/lib/control/menuScrollbar.d.ts'],
  ['accentRowDts', '../../browser/js/ui/accent/row.d.ts', '../src/lib/accent/row.d.ts'],
  ['dustFlightDts', '../../browser/js/ui/dust/flight.d.ts', '../src/lib/dust/flight.d.ts'],
  ['dustGrainDts', '../../browser/js/ui/dust/grain.d.ts', '../src/lib/dust/grain.d.ts'],
  ['rectTweenDts', '../../browser/js/ui/motion/rectTween.d.ts', '../src/lib/rectTween.d.ts'],
  ['cropSizeDts', '../../browser/js/core/parse/cropSize.d.ts', '../src/lib/image/cropSize.d.ts'],
  ['cropSizeFieldsDts', '../../browser/js/ui/cropSize/fields.d.ts', '../src/lib/image/cropSizeFields.d.ts'],
  ['rowWindowDts', '../../browser/js/ui/panel/rowWindow.d.ts', '../src/lib/virtualList/rowWindow.d.ts'],
  ['quarterTurnDts', '../../browser/js/ui/motion/quarterTurn.d.ts', '../src/lib/motion/quarterTurn.d.ts'],
  ['genieDts', '../../browser/js/ui/motion/genie/vars.d.ts', '../src/lib/motion/genie/vars.d.ts'],
  ['genieWarpDts', '../../browser/js/ui/motion/genie/warp.d.ts', '../src/lib/motion/genie/warp.d.ts'],
  ['genieShotDts', '../../browser/js/ui/motion/genie/shot.d.ts', '../src/lib/motion/genie/shot.d.ts'],
  ['genieFlightDts', '../../browser/js/ui/motion/genie/flight.d.ts', '../src/lib/motion/genie/flight.d.ts'],
  ['genieNeonDts', '../../browser/js/ui/motion/genie/neon.d.ts', '../src/lib/motion/genie/neon.d.ts'],
  ['genieNeonLightDts', '../../browser/js/ui/motion/genie/neonLight.d.ts', '../src/lib/motion/genie/neonLight.d.ts'],
  ['genieNoiseDts', '../../browser/js/ui/motion/genie/noise.d.ts', '../src/lib/motion/genie/noise.d.ts'],
  ['genieNeonRimDts', '../../browser/js/ui/motion/genie/neonRim.d.ts', '../src/lib/motion/genie/neonRim.d.ts'],
  ['cappedBodyDts', '../../browser/js/net/cappedBody.d.ts', '../src/lib/connection/cappedBody.d.ts'],
  ['stageRulesDts', '../../browser/js/ui/logo/stageRules.d.ts', '../src/lib/logo/stageRules.d.ts'],
  ['stageMotionDts', '../../browser/js/ui/logo/stageMotion.d.ts', '../src/lib/logo/stageMotion.d.ts'],
  ['stageCloudDts', '../../browser/js/ui/logo/stageCloud.d.ts', '../src/lib/logo/stageCloud.d.ts'],
  ['logoPointerDts', '../../browser/js/ui/logo/pointer.d.ts', '../src/lib/logo/pointer.d.ts'],
  ['toastGlowDts', '../../browser/js/ui/dust/toastGlow.d.ts', '../src/lib/logo/toastGlow.d.ts'],
  ['altPeekDts', '../../browser/js/ui/tip/altPeek.d.ts', '../src/lib/tip/altPeek.d.ts'],
  ['planCapsDts', '../../browser/js/llm/plan/planCaps.d.ts', '../src/llm/plan/planCaps.d.ts'],
  ['escapeHtmlDts', '../../browser/js/ui/escapeHtml.d.ts', '../src/lib/escapeHtml.d.ts'],
  ['dustCloudDts', '../../browser/js/ui/dust/cloud.d.ts', '../src/lib/dust/cloud.d.ts'],
  ['comboMatchDts', '../../browser/js/ui/control/comboMatch.d.ts', '../src/lib/control/comboMatch.d.ts'],
  ['numericExprDts', '../../browser/js/ui/control/numericExpr.d.ts', '../src/lib/control/numericExpr.d.ts'],
  ['tipKeysDts', '../../browser/js/ui/tip/keys.d.ts', '../src/lib/tip/keys.d.ts'],
  ['tipHoldDts', '../../browser/js/ui/tip/tipHold.d.ts', '../src/lib/tip/tipHold.d.ts'],
  ['llmHttpDts', '../../browser/js/llm/http.d.ts', '../src/llm/http.d.ts'],
  ['llmReplyImagesDts', '../../browser/js/llm/replyImages.d.ts', '../src/llm/replyImages.d.ts'],
  ['llmUserEchoDts', '../../browser/js/llm/plan/userEcho.d.ts', '../src/llm/plan/userEcho.d.ts'],
  ['opSchemaBaseDts', '../../browser/js/llm/plan/opSchemaBase.d.ts', '../src/llm/plan/opSchemaBase.d.ts'],
];

const read = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');

// Drop the header: the leading run of `//` lines (and blanks) before the first line of
// code. Comments in the body are NOT touched — a divergence there must fail.
const stripHeader = (src) => {
  const lines = src.split('\n');
  let i = 0;
  while (i < lines.length && (/^\s*\/\//.test(lines[i]) || lines[i].trim() === '')) i++;
  return lines.slice(i).join('\n');
};

// Reduce import specifiers to their basename, so '../src/lib/tip/popover.js' compares equal from
// either directory layout.
const normalizeImports = (src) =>
  src.replace(/(from\s+['"])([^'"]+)(['"])/g, (_, pre, spec, post) => pre + spec.split('/').pop() + post);

const normalize = (src) => normalizeImports(stripHeader(src));

for (const [name, browserPath, extPath] of MANIFEST) {
  test(`${name}: the extension port matches the browser module rule-for-rule`, () => {
    // A row whose two columns name one file compares it to itself and proves nothing.
    assert.notEqual(browserPath, extPath, `${name}: both columns name the same file`);
    const browser = normalize(read(browserPath));
    const ext = normalize(read(extPath));
    assert.ok(browser.trim() && ext.trim(), 'both copies have a body');
    assert.equal(ext, browser,
      `${name} drifted from its browser original — change one, change the other `
      + '(only the header comment and import paths may differ)');
  });
}
