// Import-direction lint for browser/js. The layer order (ARCHITECTURE.md) is config/ + utils → core
// (no DOM) → eventBus → net → llm → console → ui → render; a layer may use everything to its left.
// Text-only rules: js/core touches no `document`/`window`; nothing left of ui/ imports it; core imports
// no net/; only js/console may say `window.stencil`; the network is reached through net/'s guard and a
// reply read through cappedBody. Every site today's tree still crosses is a frozen allowance that only shrinks.
import test from 'node:test';
import assert from 'node:assert/strict';
import { walk, measure, ratchet, stripSource } from './helpers/layerLint.js';

// A ratchet over nothing passes: the walk must see every layer, and the scanner must keep its place.
test('the lint walks every layer, and reads code inside a template while dropping the prose around it', () => {
  for (const dir of ['config', 'core', 'eventBus', 'net', 'llm', 'console', 'ui', 'utils', 'worker']) {
    assert.ok(walk(dir).length > 0, `js/${dir} has no file to lint`);
  }
  assert.ok(walk('').length > 500, 'the walk reaches the whole tree');
  const src = "const a = `window ${cond ? `b ${fetch(u)} document` : 'window'} {x} // not a comment`;\n"
    + "const re = /`/g; /* window */ const b = { c: `}` }; // document\nfetch(v);\n";
  const code = stripSource(src);
  assert.equal((code.match(/fetch\(/g) || []).length, 2, 'the call inside the nested template and the one after it');
  assert.doesNotMatch(code, /window|document|not a comment/);
  assert.match(code, /const b = \{ c: ``/, 'a brace inside a string closes no template hole');
  assert.match(stripSource(src, true), /'window'/, 'keepStrings keeps the bodies');
});

// A bare global, not a property (`app.window`) and not an object key (`{ window: … }`).
const DOM_GLOBAL = /(?<![\w$.])(?:window|document)\b(?!\s*:)/g;
const UI_IMPORT = /(?:from|import\s*\()\s*'(?:\.\.\/)+ui\//g;
const FACADE = /\b(?:window|globalThis)\.stencil\b/g;

// Rule 1 — js/core is DOM-free: these files still reach for the DOM (the view paints, the storage
// adapter reads localStorage's window, the coordinators listen on window). Nothing may join them.
const CORE_DOM_ALLOWANCE = {
  'core/settings/accents.js': 1, 'core/image/blankImage.js': 1, 'core/drawingApp.js': 9,
  'core/export/service.js': 2, 'core/launch/extensionBridge.js': 2, 'core/settings/hotkeys.js': 4,
  'core/image/filterCanvas.js': 1, 'core/image/model.js': 2, 'core/image/settle.js': 1,
  'core/launch/controller.js': 4, 'core/layoutInstall.js': 1,
  'core/line/selection.js': 1, 'core/project/fileIO.js': 2,
  'core/project/filePicker.js': 6, 'core/project/meta/projectMeta.js': 1, 'core/project/serverTransfer.js': 1, 'core/project/transferController.js': 2,
  'core/storage/quotaWriter.js': 1, 'core/remote/stencilSync.js': 2,
  'core/launch/tabsCoordinator.js': 3, 'core/export/videoFrame.js': 1,
  'core/zoom/animation.js': 2, 'core/zoom/pan.js': 1,
};

test('js/core touches no document/window beyond the frozen allowance', () => {
  ratchet('core DOM', measure(walk('core'), DOM_GLOBAL), CORE_DOM_ALLOWANCE);
});

// Rule 2 — core, llm and net import nothing from ui: core still pulls the paint helpers it drives, each
// leaving as the controller behind it gains a view seam. llm and net are clean.
const UI_IMPORT_ALLOWANCE = {
  'core/drawingApp.js': 10, 'core/settings/hotkeys.js': 1, 'core/image/settle.js': 1,
  'core/launch/controller.js': 1, 'core/layoutInstall.js': 1, 'core/project/filePicker.js': 1,
  'core/remote/syncController.js': 1, 'core/settings/controller.js': 3, 'core/settings/registry.js': 1,
  'core/line/shapeBuilder.js': 1, 'core/storage/storage.js': 3, 'core/line/strokeFx.js': 2,
};

test('js/core, js/llm and js/net import nothing from js/ui beyond the frozen allowance', () => {
  const files = [...walk('core'), ...walk('llm'), ...walk('net')];
  ratchet('ui import', measure(files, UI_IMPORT, true), UI_IMPORT_ALLOWANCE);
});

// Rule 3 — only the console layer speaks `window.stencil`: index.js installs it by defineProperty and
// never reads it back; the sites below should be handed the facade instead.
const FACADE_ALLOWANCE = { 'llm/adapters/media.js': 1, 'llm/chat/session.js': 1, 'ui/chat/row/chatCards.js': 1 };

test('window.stencil appears outside js/console only in the frozen allowance', () => {
  const files = walk('').filter((rel) => !rel.startsWith('console/'));
  ratchet('facade', measure(files, FACADE), FACADE_ALLOWANCE);
});

// Rule 4 — a region owns its own subtree: `ui/` resolves nodes through StencilElement's scoped
// `this.$(id)`, not the document. Every file that still reaches globally is frozen here, so a
// new one, or an old one reaching further, fails. (`ui/base.js` is the one `$` definition.)
const GLOBAL_ID = /(?<![\w$.])(?:document\.getElementById|\$)\(/g;

const UI_ID_ALLOWANCE = {
  'ui/base.js': 1, 'ui/bindings/viewport/arrowPan.js': 1, 'ui/bindings/controls/blankColorButton.js': 2, 'ui/bindings/canvasPointer.js': 1,
  'ui/bindings/dropPaste.js': 1, 'ui/bindings/controls/formula.js': 1, 'ui/bindings/keys/hotkeyActions.js': 7,
  'ui/bindings/index.js': 1, 'ui/bindings/controls/pageAndDisplay.js': 1, 'ui/bindings/controls/projectColorButton.js': 3,
  'ui/bindings/controls/projectNameField.js': 6, 'ui/bindings/viewport/scrollPersist.js': 1, 'ui/bindings/selectionPanel.js': 10,
  'ui/bindings/viewport/smoothZoom.js': 1, 'ui/bindings/viewport/viewportSync.js': 2,
  'ui/bindings/pointer/controller.js': 1, 'ui/bindings/pointer/inputController.js': 1, 'ui/app/shell.js': 3, 'ui/bindings/controls/styleControls.js': 13, 'ui/bindings/theme.js': 1,
  'ui/bindings/controls/toolbarButtons.js': 20, 'ui/bindings/viewport/zoom.js': 2, 'ui/chat/row/chatCards.js': 1, 'ui/chat/panel.js': 3,
  'ui/modal/confirmModal.js': 9, 'ui/connect/modal.js': 19, 'ui/contextMenu/contextMenu.js': 3, 'ui/control/state.js': 5,
  'ui/modal/cropModal.js': 11, 'ui/ctx/actions.js': 3, 'ui/ctx/assistant.js': 1, 'ui/ctx/assistantChat.js': 2,
  'ui/ctx/script.js': 1, 'ui/ctx/styleActions.js': 6,
  'ui/panel/drawToggleUI.js': 2, 'ui/meta/expirationModal.js': 2, 'ui/fullscreen/layer.js': 7,
  'ui/fullscreen/panels.js': 1, 'ui/fullscreen/triggers.js': 1, 'ui/shell/imageMissingBanner.js': 3, 'ui/meta/infoModal.js': 5, 'ui/meta/keywordChips.js': 5,
  'ui/panel/layoutControls.js': 1, 'ui/panel/lines/list.js': 2, 'ui/meta/linksModal.js': 10, 'ui/llmSettings/modal.js': 21,
  'ui/panel/mainContent.js': 9, 'ui/modal/imageAnchor.js': 1, 'ui/openImage/modal.js': 4, 'ui/modal/openInModal.js': 12,
  'ui/meta/projectMetaModal.js': 7, 'ui/projects/window/projectTitle.js': 10, 'ui/projects/list/batchActions.js': 1, 'ui/projects/list/selection.js': 8,
  'ui/projects/window/projectsModal.js': 13, 'ui/script/editor.js': 11, 'ui/script/modal.js': 9, 'ui/panel/selectionPanel.js': 16,
  'ui/canvas/serverLayoutPaint.js': 3, 'ui/settings/settingMirrors.js': 1, 'ui/settings/modal.js': 5, 'ui/toolbar/toolbar.js': 7,
  'ui/panel/unitDisplay.js': 5, 'ui/visuals/modal.js': 18, 'ui/visuals/rows.js': 1, 'ui/visuals/notifyRow.js': 1,
};

test('js/ui reaches the document by id only in the frozen allowance', () => {
  ratchet('ui id lookup', measure(walk('ui'), GLOBAL_ID), UI_ID_ALLOWANCE);
});

// Rule 5 — the layers left of ui/ import none of it: console drives the view through the capabilities
// index.js hands createStencil (ui/app/consolePorts.js), and core reaches the network only through the
// `net` capability index.js hands DrawingApp (net/ports.js). Below ui, the layers import utils/*.js,
// never the utils.js aggregator.
const ANY_UI_IMPORT = /(?:from|import\s*\()\s*'(?:\.\.?\/)+ui\//g;
const NET_IMPORT = /(?:from|import\s*\()\s*'(?:\.\.\/)+net\//g;
const AGGREGATOR = /(?:from|import\s*\()\s*'(?:\.\.\/)+utils\.js'/g;

test('console and utils import nothing from js/ui, and core nothing from js/net', () => {
  ratchet('console → ui', measure(walk('console'), ANY_UI_IMPORT, true), {});
  ratchet('utils → ui', measure(['utils.js', ...walk('utils')], ANY_UI_IMPORT, true), {});
  ratchet('core → net', measure(walk('core'), NET_IMPORT, true), {});
  const below = ['eventBus', 'net', 'llm', 'console', 'worker'].flatMap((d) => walk(d));
  ratchet('utils.js aggregator', measure(below, AGGREGATOR, true), {});
});

// Rule 6 — a request leaves through net/fetchGuard.js (or a connection's injected fetch), and a reply
// is read through net/cappedBody.js. A method named `fetch` is no call. config/ sits below net/.
const BARE_FETCH = /(?<![\w$.#])fetch\s*\((?![^)]*\)\s*\{)|\b(?:globalThis|window|self)\.fetch\s*\(|\bnew\s+WebSocket\s*\(/g;
// A Blob or a File is read whole on purpose, so `.text()` / `.arrayBuffer()` count only on a reply's name.
const UNCAPPED_BODY = /\.(?:blob|json)\(\s*\)|\b(?:res|resp|response|reply)\.(?:text|arrayBuffer)\(\s*\)/g;
const FETCH_ALLOWANCE = {
  'config/openInConfig.js': 1, 'core/export/videoFrame.js': 1, 'core/launch/incognitoFlow.js': 1,
  'core/project/fileIO.js': 1, 'core/project/serverTransfer.js': 1, 'core/project/store/imageBlobs.js': 1,
};
const BODY_ALLOWANCE = {
  'config/openInConfig.js': 1, 'core/export/videoFrame.js': 1, 'core/launch/incognitoFlow.js': 1,
  'core/project/fileIO.js': 1, 'core/project/serverTransfer.js': 1,
  'core/project/store/imageBlobs.js': 1, 'ui/skin/scene.js': 1, 'ui/vice/image.js': 1,
};

test('no bare fetch or WebSocket, and no uncapped reply body, beyond the frozen allowance', () => {
  ratchet('bare fetch', measure(walk(''), BARE_FETCH), FETCH_ALLOWANCE);
  ratchet('uncapped body', measure(walk('').filter((rel) => rel !== 'net/cappedBody.js'), UNCAPPED_BODY), BODY_ALLOWANCE);
});
