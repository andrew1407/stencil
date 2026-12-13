// Per-declaration ports: a module that shares only PART of another lists the declarations it
// shares, each matched verbatim (mid-body comments included) against its original, through the
// same declaration() tools/syncTwins.mjs re-copies with. Indent and `export` are placement.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { declaration, declarationShape } from '../../tools/syncTwins.mjs';

const read = (rel) => readFileSync(new URL(rel, import.meta.url), 'utf8');

// [name, original, copy, declarations]; a wasm-routed original keeps a `JS` suffix.
const FUNCTIONS = [
  ['popover', '../../browser/js/ui/tip/popover.js', '../src/lib/tip/popover.js', ['popoverPosition', 'restingRect', 'anchorMoved',
    'DOUBLE_CLICK_MS', 'LONG_PRESS_MS', 'PRESS_SLOP_PX', 'LINGER_CLOSE_MS', 'glideRegistry',
    'createModalOpenGesture']],
  ['cropGeometry', '../../browser/js/core/parse/cropGeometry.js', '../src/lib/image/cropGeometry.js',
    ['isLandscapeOrientation', 'cropAspect', 'centeredCrop', 'resizeCropFromCorner',
     'moveCropClamped', 'scaleCropCentered']],
  // motion/ is the extension's own implementation, split along the browser's own file boundaries;
  // only what it shares to the letter with the app is listed.
  ['motion', '../../browser/js/ui/motion/', '../src/lib/motion/', [
    'REVEAL_ITEM_CLASS', 'REVEAL_IN_CLASS', 'REVEAL_ENTERING_CLASS', 'REVEAL_MASKED_CLASS',
    'revealDissolve', 'revealGrain',
    'LEAVING_CLASS', 'createListHold', 'emptyStateVisible',
    'TILE_GATHER_SHARE', 'TILE_JITTER_SHARE', 'tileNoise', 'tileWaypoint', 'reshapeGrid',
    'reintegrate', 'rectCenter',
    'MATERIALIZE_CLASS', 'MATERIALIZE_VEIL_CLASS', 'CHAT_ENTERING_CLASS', 'CHAT_SLIDE_CLASS',
    'SURFACE_FORMING_CLASS', 'SURFACE_LEAVING_CLASS', 'SURFACE_DRIVEN_CLASS',
  ]],
  // plan.js shares the §1 mechanics and then applies the extension's own §8/§11.2 rules, so
  // `validateAsk` and `parseOpPlan` stay out.
  ['planParser', '../../browser/js/llm/plan/parser.js', '../src/llm/plan/plan.js',
    ['firstJsonObject', 'askAnswerText']],
  ['typedWords', '../../browser/js/ui/bindings/keys/typedWords.js', '../src/options/secrets/typedWords.js',
    ['LONGEST', 'matchTypedWord', 'typedLetter']],
  ['typingTarget', '../../browser/js/utils/dom.js', '../src/options/secrets/typedWords.js', ['isTypingTarget']],
  // An accent option row in its own colour and ink; its ink rule is each side's own module.
  ['accentRow', '../../browser/js/ui/accent/row.js', '../src/lib/accent/row.js', ['accentRow']],
  ['stageAccents', '../../browser/js/core/settings/accents.js', '../src/lib/accent/ink.js', ['normalizeHex',
    'srgbToLinear', 'relativeLuminance', 'ON_ACCENT_LIGHT', 'ON_ACCENT_DARK', 'needsDarkGlyph', 'onAccentInk']],
  // The aqua gel an accent paints, its mark and its icons; the DOM halves stay each side's.
  ['aquaRules', '../../browser/js/ui/aqua/rules.js', '../src/lib/aqua/rules.js', ['channels', 'mixHex', 'gelTokens']],
  ['aquaLogo', '../../browser/js/ui/aqua/logo.js', '../src/lib/aqua/rules.js', ['GEL', 'aquaLogoArt', 'aquaFavicon']],
  ['aquaIcons', '../../browser/js/ui/aqua/icons.js', '../src/lib/aqua/rules.js', ['aquaIconArt']],
  // The retrowave tube every glyph becomes and its mark.
  ['retrowaveIcons', '../../browser/js/ui/retrowave/icons.js', '../src/lib/retrowave/rules.js', ['OWN_WIDTH', 'layer', 'retrowaveIconArt']],
  ['retrowaveLogo', '../../browser/js/ui/retrowave/logo.js', '../src/lib/retrowave/rules.js', ['retrowaveLogoArt', 'retrowaveFavicon']],
  // The vice weapon card every glyph becomes and its mark.
  ['viceIcons', '../../browser/js/ui/vice/icons.js', '../src/lib/vice/rules.js', ['ROUND', 'sheen', 'fillRule', 'outlines',
    'tubeShine', 'bodies', 'viceIconArt']],
  ['viceRound', '../../browser/js/ui/skin/rules.js', '../src/lib/vice/rules.js', ['round2']],
  ['viceLogo', '../../browser/js/ui/vice/logo.js', '../src/lib/vice/rules.js', ['viceLogoArt', 'viceFavicon']],
  // The destiny emblem every glyph becomes and its mark.
  ['destinyIcons', '../../browser/js/ui/destiny/icons.js', '../src/lib/destiny/rules.js', ['LOOK', 'DESTINY_RUNES', 'sheen', 'INK',
    'paintPart', 'destinyIconArt']],
  ['destinyLogo', '../../browser/js/ui/destiny/logo.js', '../src/lib/destiny/rules.js', ['destinyLogoArt', 'destinyFavicon']],
  // The creed mote sheet, the ramp and noise its sea is drawn with, its mark, and the sea's painter.
  ['creedRules', '../../browser/js/ui/creed/rules.js', '../src/lib/creed/rules.js', ['noise', 'lerp', 'span', 'sheetDiscs',
    'sheetSvg', 'svgUrl', 'sheetUrl']],
  ['creedSkinRules', '../../browser/js/ui/skin/rules.js', '../src/lib/creed/rules.js', ['round2', 'colorAt']],
  ['creedLogo', '../../browser/js/ui/creed/logo.js', '../src/lib/creed/rules.js', ['CREST_PATHS', 'creedLogoArt', 'creedFavicon']],
  ['creedSea', '../../browser/js/ui/creed/sea.js', '../src/lib/creed/sea.js', ['SPRITE_PX', 'POSED', 'sprite', 'paintSea', 'hexOf',
    'themedStops', 'startSea']],
  // The playstencil ground, wave and sparkles, its mark, its bold glyphs and the wave's painter.
  ['playStencilRules', '../../browser/js/ui/playstencil/rules.js', '../src/lib/playstencil/rules.js', ['PLAYSTENCIL', 'OFF_TOAST',
    'WAVE', 'TAU', 'lerp', 'noise', 'channels', 'groundHex', 'isPale', 'centreAt', 'spreadAt', 'strandAt', 'turnAt', 'lagOf', 'strandPoints',
    'sparkleSeeds', 'sparkleAt']],
  ['playStencilSkinRules', '../../browser/js/ui/skin/rules.js', '../src/lib/playstencil/rules.js', ['round2']],
  ['playStencilLogo', '../../browser/js/ui/playstencil/logo.js', '../src/lib/playstencil/rules.js', ['PLAYSTENCIL_LOGO', 'PALE_INK',
    'playStencilLogoArt', 'playStencilFavicon']],
  ['playStencilIcons', '../../browser/js/ui/playstencil/icons.js', '../src/lib/playstencil/icons.js', ['CUT', 'circlePath', 'r2',
    'cogPath', 'DOTS', 'PLAYSTENCIL_SOLIDS', 'light', 'playStencilIconArt']],
  ['playStencilWave', '../../browser/js/ui/playstencil/wave.js', '../src/lib/playstencil/wave.js', ['FRAME_MS', 'GLOW', 'rowsFor', 'strokeLine', 'edgeFade',
    'paintWave', 'waveInk', 'startWave']],
  ['playStencilToggle', '../../browser/js/ui/playstencil/toggle.js', '../src/lib/playstencil/skin.js', ['GROUND_VAR', 'PALE_ATTR',
    'setGround']],
  // The feelstencil tile colour and its ink, its mark, its flat pictograms and the tile vars it stamps.
  ['feelStencilRules', '../../browser/js/ui/feelstencil/rules.js', '../src/lib/feelstencil/rules.js', ['FEELSTENCIL', 'OFF_TOAST',
    'DEFAULT_TILE', 'tileHex', 'MIN_WHITE_CONTRAST', 'tileInk']],
  ['feelStencilLogo', '../../browser/js/ui/feelstencil/logo.js', '../src/lib/feelstencil/rules.js', ['FEELSTENCIL_LOGO',
    'ORB_LUMINANCE', 'MIN_MARK_CONTRAST', 'markInk', 'feelStencilLogoArt', 'feelStencilFavicon']],
  ['feelStencilIcons', '../../browser/js/ui/feelstencil/icons.js', '../src/lib/feelstencil/icons.js', ['circlePath', 'r2', 'cogPath',
    'DOTS', 'CUT', 'FEELSTENCIL_SOLIDS', 'feelStencilIconArt']],
  ['feelStencilToggle', '../../browser/js/ui/feelstencil/toggle.js', '../src/lib/feelstencil/skin.js', ['TILE_VAR', 'ON_TILE_VAR',
    'ON_TILE_SHADOW_VAR', 'tileVars', 'setTile']],
  // A selector's list waits out the double-click window: the dblclick reset's other half.
  ['dblReset', '../../browser/js/ui/control/reset/dblReset.js', '../src/lib/control/dblReset.js', ['deferSelectOpens']],
  // The stage's lock and lifecycle; only the bare-window test and the mark's selector are the page's own.
  ['logoStage', '../../browser/js/ui/logo/stage.js', '../src/lib/logo/stage.js', [
    'STAGE_CLASS', 'OPEN_CLASS', 'logoStageOpen', 'SWALLOWED', 'closeLogoStage', 'openLogoStage', 'currentLogoStage']],
  // Unpinned on purpose: pixelIconSvg (an opts bag), stageLook (an observer, not the bus), gearStatusRows
  // (labels passed in), enhanceSelect itself (own face, row match, hover delay), swapGeometry bezierY (function form).
  ['webcoreIcons', '../../browser/js/ui/webcore/icons.js', '../src/lib/webcore/icons.js', ['pixelRects', 'themeInk']],
  ['glyphNames', '../../browser/js/ui/skin/glyphs.js', '../src/lib/skin/page.js', ['NAME_RE']],
  ['urlRules', '../../browser/js/core/connection/urlRules.js', '../src/lib/connection/model.js', ['isLoopbackHost', 'normalizeUrl', 'parseInviteUrl']],
  ['nameEditor', '../../browser/js/utils/nameEditor.js', '../src/lib/displayName.js', ['NAME_DISPLAY_CHARS', 'shortName']],
  ['chatTurn', '../../browser/js/llm/chat/turn.js', '../src/llm/chatController.js', ['HISTORY_LIMIT', 'MAX_ATTACHMENTS', 'splitDataUrl', 'replayMessages']],
  ['chatGeometry', '../../browser/js/ui/chat/geometry.js', '../src/lib/chat/statusTip.js', ['gearTipFootText']],
  ['deepLink', '../../browser/js/core/launch/deepLink.js', '../src/lib/menu/openIn.js', ['buildStencilSchemeUrl', 'TELEGRAM_START_LIMIT', 'compressOrigin', 'toBase64', 'encodeTelegramStartPayload', 'buildTelegramLink']],
  ['listPaging', '../../browser/js/net/listPaging.js', '../src/lib/connection/rest.js', ['MAX_LIST_PAGES', 'nextPageCursor']],
  ['chatRowMenu', '../../browser/js/ui/chat/row/chatRowMenuModel.js', '../src/lib/chat/msgMenu.js', ['CHAT_ROW_MENU_JUMP_GAP', 'rowMenuLiftPx', 'rowMenuLiftFits']],
  // enhanceSelect's menu half, over an explicit state object; the face, row match and hover delay stay each side's.
  ['customSelectMenu', '../../browser/js/ui/control/customSelect.js', '../src/lib/control/customSelect.js', ['applySearch', 'buildOptions', 'openMenu', 'closeMenu']],
  ['softKeyboard', '../../browser/js/utils/dom.js', '../src/lib/popup/softKeyboard.js', ['SOFT_KEYBOARD_MEDIA', 'KEYBOARD_FIELDS', 'opensSoftKeyboard']],
  // In-extension inline copies: a content script or an injected function cannot import.
  ['pageImagesEditorApi', '../src/lib/image/pageImages.js', '../src/content/editorApiMain.js', ['nameFromUrl']],
  ['pageImagesMedia', '../src/lib/image/pageImages.js', '../src/content/pageApiMedia.js', ['cssImageUrls', 'nameFromUrl']],
  ['pageImagesScan', '../src/lib/image/pageImages.js', '../src/content/pageKit/kit.js', ['cssImageUrls', 'srcsetUrls']],
  ['filtersKit', '../src/lib/highlight/filters.js', '../src/content/pageKit/kit.js', ['extractCssUrls']],
  ['highlightRgb', '../src/lib/highlight/color.js', '../src/content/pageApiHighlight.js', ['toRgb']],
];

// A port as one string: a file, or every .js under a directory — either side may hold its
// modules in feature folders, so the walk is recursive.
const jsUnder = (dir) => readdirSync(dir, { withFileTypes: true }).sort((a, b) => (a.name < b.name ? -1 : 1))
  .flatMap((e) => (e.isDirectory()
    ? jsUnder(new URL(`${e.name}/`, dir))
    : (e.name.endsWith('.js') ? [readFileSync(new URL(e.name, dir), 'utf8')] : [])));

const sourceOf = (rel) => {
  if (!rel.endsWith('/')) return read(rel);
  return jsUnder(new URL(rel, import.meta.url)).join('\n');
};

for (const [name, browserPath, extPath, fns] of FUNCTIONS) {
  test(`${name}: every ported function matches its browser original`, () => {
    assert.notEqual(browserPath, extPath, `${name}: both columns name the same file`);
    const browser = sourceOf(browserPath);
    const ext = sourceOf(extPath);
    for (const fn of fns) {
      const mine = declarationShape(declaration(ext, fn));
      assert.ok(mine, `${name}: the extension no longer declares ${fn}`);
      const theirs = declarationShape(declaration(browser, `${fn}JS`)?.replace(`${fn}JS`, fn) ?? declaration(browser, fn));
      assert.ok(theirs, `${name}: ${fn} has no original (nor a ${fn}JS reference)`);
      assert.equal(mine, theirs,
        `${name}.${fn} drifted from its browser original — change one, change the other`);
    }
  });
}
