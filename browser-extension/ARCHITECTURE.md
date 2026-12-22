# Extension architecture

The system-wide design — the parity contract, canonical data, the layer model, the pattern vocabulary — is in the root [`ARCHITECTURE.md`](../ARCHITECTURE.md).

The extension is a Chrome MV3 adapter: it scans the images on any page, lists them in a
popup, side panel or DevTools panel, and hands one to the `browser/` editor through a URL
fragment. It runs no `core/`, parses no `.stencil` file and never reads `../browser` at runtime.

```mermaid
graph TD
    subgraph EXT["browser-extension/ (MV3)"]
      SCAN["lib/scan.js"]
      SURF["popup · side panel · devtools"]
      CROP["crop/"]
      CONN["lib/connections.js"]
      PAGEAPI["content/pageApiMain.js"]
      EDITREL["content/editorBridge.js"]
    end
    WEB["browser/"]
    SRV["server/"]

    SCAN --> SURF
    PAGEAPI --> SURF
    SURF -->|"URL fragment"| WEB
    SURF -->|"import"| EDITREL
    CROP -->|"URL fragment"| WEB
    EDITREL <-->|"postMessage"| WEB
    CONN -.->|"REST"| SRV
```

## Layers

`config/` → `lib/` → `llm/` → `background/` → `content/` → `popup/`, `options/`, `crop/`.
`config/` holds tables only, and `lib/` is the bottom of the code. `tests/layerBoundary.test.js` lints every relative
import in `src/`.

## Where things go

| Path | Holds | Rule |
|---|---|---|
| `manifest.json` | MV3 manifest | strict CSP; `web_accessible_resources` is exactly `src/crop/crop.html` (`tests/manifestSecurity.test.js`) |
| `src/config/` | copies of `common/config/{,llm/}` tables | byte-pinned to the originals by `tests/dataParity.test.js` |
| `src/lib/` | the shared bottom, one folder per feature: the fetch guard (`connection/urlGuard.js`), `stencil.js` (the editor launch), the scanner, pins, connections, menus, drop zones, the ported browser modules, the UI kits | pure where possible and node-tested; a ported file stays byte-identical to its original (`tests/portParity.test.js`) |
| `src/llm/` | settings, client, the session key, the registry-driven validator, executors, the chat controller; a reply's pictures: `replyImages.js` (the §6.6 wire read, a port) and `replyPictures.js` (names, destinations, menu entries) | plans validate before any executor runs; the Anthropic key lives in `chrome.storage.session` only; a picture never enters the history |
| `src/background/` | the service worker: `background.js` is wiring only; `registrars.js` holds the content-script registration and the settings keys that re-run it; `handlers/` holds one module per message group | every function handed to `chrome.scripting.executeScript` closes over nothing but the page kit (`tests/injectedFuncs.test.js`) |
| `src/content/` | `orphan.js` (loaded first in every ISOLATED registration), `ctxResolve.js` + `ctxTarget.js` (the one always-on content script), the `pageApi` files (`window.stencil`), `editorApiMain` + `editorBridge` (editor origin only, `stencil.extension`), `pageKit/` (the page kit and the injected page scripts: scanner, modal, drop zones, highlight) | content scripts cannot import modules: a multi-file one is one ordered registration (`CTX_PROBE_FILES`, `PAGE_API_MAIN_FILES`) or one `files` injection (`lib/pageKit/inject.js`) sharing one namespace object; none touches `chrome.storage` |
| `src/popup/` | the panel controller (`popup.js`, wiring only), the editor mode, the assistant; `assistant/pictures/` draws a reply's pictures and runs their saves and downloads (`view.js`, `bubble.js`, `actions.js`), and plays its clips (`clipProbe.js` measures, `clipMedia.js` the `<video>` or ImageDecoder GIF, `clipPlayer.js` the play/pause, scrub bar and Frame field, `clipTimeline.js` the 30 frames/s arithmetic) | the same controller runs the popup, the side panel and the DevTools panel; a picture goes locally by the editor hand-off, to a server by its REST |
| `src/sidepanel/`, `src/devtools/` | the docked and the DevTools surfaces | reuse `popup.js` and the popup CSS; DevTools targets `inspectedWindow.tabId` |
| `src/crop/` | the quick-crop tool | the only web-accessible resource |
| `src/offscreen/` | the offscreen document the worker writes the clipboard through (`background/clipboard.js`, the `offscreen` + `clipboardWrite` permissions) | imports nothing: its one channel is a mirror of `lib/messages.js` (`tests/messages.test.js`) |
| `src/options/` | one section file per group behind a boot-order-only `options.js`; `secrets/`, the logo shows | the Provider list is built from `config/providers.json`; the shows run on this page only |
| `tests/` | `node --test` suites, `helpers/` (chrome/DOM stubs), pins | |

## Entities

```mermaid
classDiagram
    class PanelState { +PopupImage[] all; +PopupImage[] filtered; +string mode; +number sourceTabId; +PopupImage[] shared }
    class ScanEntry { +string src; +ScanKind kind; +number w; +number h; +string alt; +string videoUrl }
    class PopupImage { +boolean pinned; +boolean shared; +string serverUrl; +string projectId; +string resource }
    class PinEntry { +string source; +string site; +string resource; +string name; +number t }
    class SharedPin { +string serverUrl; +string projectId; +string source; +string color; +boolean shared }
    class StoredConnection { +string url; +string token; +string credentialKind }
    class EditorState { +string projectId; +string projectName; +boolean hasImage; +boolean incognito; +Project[] projects }
    class EditorHandoffPayload { +string dataUrl; +string name; +PageSpec page; +CropRect crop; +boolean incognito }
    class CropState { +string srcUrl; +string dataUrl; +string page; +boolean landscape; +CropRect crop; +number zoom }
    class TargetRecord { +string url; +string imgUrl; +boolean video; +string poster; +string videoUrl }
    class StencilMessage { +string type; +Answer reply }
    class OpPlan { +string reply; +PlanAction[] actions; +PlanAsk ask; +string[] warnings; +boolean chatOnly }
    class ChatMessage { +string role; +string text; +ChatImage[] images }
    class LlmSettings { +LlmProvider provider; +string baseUrl; +string model; +string serverUrl; +boolean shareTabs }
    class HeldSessionKey { +string key; +number expiresAt }

    ScanEntry <|-- PopupImage
    PanelState *-- "0..*" PopupImage : all, filtered, shared
    PopupImage --> "0..1" PinEntry : pinned
    PopupImage o-- "0..1" SharedPin : sharedToImage
    SharedPin --> "1" StoredConnection : serverUrl
    PopupImage --> EditorHandoffPayload : buildHandoff
    CropState --> EditorHandoffPayload : buildHandoffPayload
    TargetRecord --> EditorHandoffPayload : context click
    StencilMessage --> "0..1" EditorState : EDITOR_STATE reply
    ChatMessage --> "0..1" OpPlan : parseOpPlan
    OpPlan --> "0..*" ScanEntry : listing index
    LlmSettings --> "0..1" StoredConnection : serverTokenFor
    LlmSettings ..> "0..1" HeldSessionKey : withSessionKey
```

| Entity | What it is | Owned by / lifetime | Relates to |
|---|---|---|---|
| `PanelState` (`popup/list/model.js`) | the one live state of a panel document | module singleton `state`, for the document's life | composes `PopupImage`; refreshed by `popup/list/scan.js` |
| `ScanEntry` (`lib/image/scan.js`) | one image or video the injected scanner found, deduped by `src` across frames | produced per scan by `scanPageForImages`, merged by `mergeScanFrames` | base of `PopupImage`; the model's listing indexes into it |
| `PopupImage` (`popup/list/model.js`) | a `ScanEntry` annotated with its tab and pin/opened state, or a server project standing in for one | `PanelState.all`, rebuilt on every scan | `PinEntry`, `SharedPin`, `EditorHandoffPayload` |
| `PinEntry` (`lib/prefs/pins.js`) | a pinned source URL keyed by (site, source), with keywords and a colour | `chrome.storage` under `PINS_KEY` | annotates `PopupImage`; mirrored on a server as `SharedPin` |
| `SharedPin` (`lib/connection/model.js`) | a server project projected onto the pin shape; `ServerProject` is canonical in `server/internal/protocol` | derived on each `refreshSharedPins`, never stored | `StoredConnection`; becomes a `PopupImage` via `sharedToImage` |
| `StoredConnection` (`lib/connection/store.js`) | a server URL and its bearer token | `chrome.storage` under `CONNECTIONS_KEY`, edited from `options/connections.js` | `SharedPin`, `LlmSettings` (`stencil-server` token) |
| `EditorState` (`lib/messages.js`) | what one editor tab reports: project, image, incognito, its project list | answered by `content/editorBridge.js` per request | `StencilMessage` (`EDITOR_STATE`, `EDITOR_LIST`) |
| `EditorHandoffPayload` (`lib/stencil.js`) | the `#stencil=` fragment body; the editor's launch controller is canonical | built by `buildHandoff`/`buildHandoffPayload` per launch, capped at `MAX_PAYLOAD` | `PopupImage`, `CropState`, `TargetRecord`, `OpenLaunch` (`llm/openActions.js`) |
| `CropState` (`crop/handoff.js`) | the quick-crop page's whole mutable state | one per `crop.html` document, seeded from `chrome.storage.session` | `EditorHandoffPayload` |
| `TargetRecord` (`background/tabState.js`) | what the `ctxTarget.js` probe last resolved under the cursor in one tab | `lastTargetByTab` in the worker, mirrored into `storage.session`, overwritten per probe | the context-menu click handlers (`background/ctxActions.js`) |
| `StencilMessage` (`lib/messages.js`) | a `chrome.runtime` message tagged by its `MSG` channel | transient; one handler per `type` in `background/handlers/` | `EditorState`, every popup and content module |
| `OpPlan` (`llm/plan/plan.js`) | a validated model reply; `common/config/llm/opRegistry.json` is canonical | per model round inside `ChatController.send` | `ChatMessage`, `ScanEntry` (index-bound), `ExecContext` (`llm/plan/executors.js`) |
| `ChatMessage` (`llm/client.js`) | one replayed turn with base64 `ChatImage`s | `ChatController.history`, in memory only, trimmed to `HISTORY_LIMIT` | `OpPlan`, `LlmSettings` |
| `ReplyPicture` (`popup/assistant/pictures/view.js`) | one decoded picture a reply carried (llm-chat §14): media type, base64, size; a clip (§14.6) also its `seconds` and a GIF's `delays` | the bubble's `msgMeta` entry, a `WeakMap` gone with the bubble; never in `ChatController.history` | `ChatMessage` (whose text alone replays), `EditorHandoffPayload`, `StoredConnection` |
| `LlmSettings` (`llm/settings.js`) | the explicit provider configuration | `chrome.storage` under `LLM_SETTINGS_KEY`, edited from `options/llm.js` | `StoredConnection`; `createLlmClient` reads it |
| `HeldSessionKey` (`llm/sessionKey.js`) | the user's own Anthropic key and when it lapses (llm-providers §5) | `chrome.storage.session`, trusted contexts only (`lockSessionKeyArea`), until browser close, extension reload, `ttlMinutes` or Forget | joined to one request by `withSessionKey`; never in `storage.local` |

## Patterns

| Pattern | Where | Notes |
|---|---|---|
| Facade | `window.stencil` (`content/pageApiMain.js`, a frozen `Proxy` via `guard`) and `stencil.extension` (`content/editorApiMain.js`, `StencilExtensionApi`) | No core behind it: every page-side call is a `MSG` relay; nothing else is reachable from a page. |
| Mediator | `background/background.js` `messageHandlers` + `resolveClickHandler`; `llm/chatController.js` over `ChatCapabilities` | The worker routes by `msg.type` and menu id, so the popup, bridges and editor never address each other; the controller calls injected capabilities only. |
| Strategy | `llm/client.js` over `providers.json` `wire`; `lib/drop/zones.js` `mountDropZones` (its injected `quadAt`) → `background/handlers/dropZones.js` | The provider and the drop action are picked by table lookup. |
| Observer | `chrome.storage.onChanged` in `background.js` and `popup/storageSync.js`; each server's `/ws` project feed (`lib/connection/events.js`, driven by `popup/pin/sharedLive.js`); `lib/pollClock.js`; `watchAccentActionIcon` | Feeds live only while a panel document is open (Rule 7). |
| Repository | `lib/prefs/{pins,ledger,settings}.js`, `lib/connection/store.js`, `llm/settings.js` | Each wraps one `chrome.storage` key behind load/save/upsert functions; callers never touch storage. A key with writers in several contexts writes through `lib/prefs/writeChain.js`. |
| Chain of Responsibility | `urlGuard` → `fetchAsDataUrl` → `lib/image/rasterize.js`; `background/frameCapture.js` routes, tried in order | Each step runs only if the one before passed or failed over to it. |
| Adapter | `llm/openActions.js` `translateOpenActions`; `popup/pin/sharedPins.js` `sharedToImage`; `lib/menu/editorTabs.js` `editorRow` | Each maps an outside shape onto one the panel already handles. |
| MAIN ⇄ ISOLATED bridge | `pageApiMain` ↔ `pageApiBridge`; `editorApiMain` ↔ `editorBridge` (`SRC.EXT_API`/`EXT_API_RES`, `SRC.EXT_REQ`/`EXT_RES`) | Id-correlated `postMessage` envelopes, same window only; the ISOLATED half owns `chrome.*`. |
| Injected function | `scanPageForImages`, `mountDropZones`, `mountStencilModal`, `toggleStencilHighlight` over `content/pageKit/`; the probe in `registrars.js` | `executeWithKit` loads the kit and the entry as files into the ISOLATED world, then runs the `func`, which closes over nothing but the kit; the page scripts carry their own mirror of `MSG`. |
| Table-driven validator | `llm/plan/schema.js` `createSchema` + `llm/plan/validate.js` `OP_REGISTRY` / `EXT_VALIDATORS` | The op registry is the schema; per-op code adds only listing-bound rules. |
| Double-click reset | `installDblReset` (`lib/control/dblReset.js`) | A control returns to its default through `change` |
| Gesture machines | `wireAltPeek` (`lib/tip/altPeek.js`), `wireDragPick` (`lib/control/dropdownMenu.js`) over ported pure machines | A pure machine under thin DOM wiring; only the release acts |

## Design

- **A page scan.** `popup/list/scan.js` runs `scanPageForImages` in every frame of the source
  tab; `mergeScanFrames` dedupes the `ScanEntry`s into `PopupImage`s in `PanelState.all`, and
  `annotatePinned`/`annotateOpened` join pins and the ledger; the worker scans another tab on
  `MSG.SCAN_TAB`. A scan that reads no page (a blocked scheme, a failed read) still draws through
  `applyFilters` with `PanelState.unread` set and no active page, so its status-line note is the panel's one message
  and a dropped URL has no site to pin onto; that note, or a partial read's, is `PanelState.scanNote`, which every
  redraw keeps until the next scan. On the right-click path `ctxTarget.js` resolves (via `ctxResolve.js`) the element
  under a resting pointer, and `handlers/ctxProbe.js` stores the `TargetRecord` that relabels the
  menu.
- **The hand-off.** `fetchAsDataUrl` fetches through `urlGuard`, `buildHandoff` folds
  provenance into an `EditorHandoffPayload`, and `buildLaunchUrl` appends it as the `#stencil=`
  fragment. The editor opens in a tab (`openEditorTab`) or framed in the page
  (`launchEditorModal`); an open editor tab takes `MSG.EDITOR_SWITCH` or `MSG.EDITOR_IMPORT`.

  ```
  { dataUrl, name, page: { size, width?, height? }, source, resource, incognito,
    open?: 'resume' | 'copy', crop?: { x, y, w, h } }
  ```
- **The crop page.** `launchCrop` seeds one `chrome.storage.session` entry named by a nonce
  that rides in `crop.html?k=` and frames the page through `mountStencilModal`; the page takes
  the entry once (`takeCropHandoff`), and a refused write arrives as `?error=`. There `CropState` is edited, and `buildHandoffPayload` keeps the original
  plus the rect (`apply`) or bakes the region (`cut`).
- **A copied Stencil link.** A *Copy Stencil link* item resolves the element's source as *Open*
  does (`srcUrl`, a background's probed URL), `lib/menu/shareLink.js` puts it on the Options share
  URL as the launch URI's `source` (plus `incognito=true`), `background/clipboard.js` hands it to
  the one offscreen document, and an injected note in the clicked frame says copied, refused or
  failed. Only an http(s) source is linked.
- **An LLM turn.** `popup/assistant/turnRunner.js` drains the attachment tray into
  `ChatController.send`. One round: the `opPrompt` system prompt with the `ScanEntry` listing;
  `LlmClient.chat` over the provider wire (`anthropic` only with the `HeldSessionKey` from
  `withSessionKey`, never over plain http off loopback); `parseOpPlan` against the listing; the
  executors run each `PlanAction` through injected capabilities. A context-only round
  (`continuationOnly`) earns one more. `LlmClient.chatReply` also returns the reply's pictures,
  which `assistant/pictures/` decodes under `replyImages.maxSide` and draws under the bubble with
  Open & replace and Save a copy; its menu leads with Download picture, then Save as project (and
  open), a submenu of Locally and each saved server once one is live. A clip (GIF, MP4, WebM) stands
  paused on frame 0 with a play/pause button left of its scrub bar and a Frame field, all in step
  (Play runs it muted and looping; a scrub or a Frame edit stops it); its buttons and saves take the frame on
  screen as a PNG, and its menu leads with Download video and Download current frame. A download is
  `chrome.downloads` over an object URL revoked once it settles; a clip that does not play here (no
  `ImageDecoder` for a GIF) is dropped and counted, and clearing the chat disposes every player. Locally is the `#stencil=` hand-off, in a
  background tab to save and a focused one to open; a server save is `POST /projects` then its original.
- **The session skins.** `StencilSkin` stores one skin at a time and stamps `<html data-skin>`
  pre-paint; turning one on stores its look as the user's (`webcore` None and Gray, `aqua` Sliding
  and Blue, `retrowave` Neon, Violet and the dark face, `vice` Neon, Pink and the dark face, `destiny` Fire, Crimson and the dark face, `creed` Water, Aqua and the light face, `playstencil` Transition, Blue and the light face, `feelstencil` Transition, Grass and the light face), and an off on the same page gives back what the look replaced unless the user moved it. A skin on wears its motion on every page load, unless the user picked one under it (`stencil_skin_motion_pick` holds the skin the pick was made under; where it was never written, a stored motion that differs from the skin's counts as that pick). A skin's sheets and painters are fetched on its first wear: a page's classic `lib/skin/sheets.js`, its tag standing after the page's own sheets and before `lib/skin/`'s shared ones, links the stored skin's render-blocking before first paint and any other's through `StencilSkinSheets.wear`, and `StencilSkin` stamps a skin not yet fetched only once its sheets and painters are in, so no frame wears it unstyled (a flood out of the mark waits for that fetch before it starts). `installSkins` (`lib/skin/install.js`) is the one watch over the stamp,
  the face and the accent: it wears the skin stamped, sheds the one that left and dresses what is
  added meanwhile, each skin a `SessionSkin` of painters (`lib/webcore/skin.js` swaps the glyphs to
  the pinned `iconsWebcore.json` copy; `lib/aqua/skin.js` repaints its gel in the accent on screen over the pinned `aqua.json` tint
  and swaps the glyphs, the mark and the favicon to the pinned `iconsAqua.json` and `svgArt.json`
  art; `lib/retrowave/skin.js` redraws every glyph as a neon tube and the mark as the pinned `retrowave.json` night
  panel, and runs `lib/retrowave/lamps.js`, the flicker, over the page's `lampFrames.js` from enter to leave; its neon is `lib/retrowave/*.css`, lit
  from the accent by the browser's formulas; `lib/vice/skin.js` redraws every glyph as a weapon card from the pinned
  `iconsVice.json` and the mark as the pinned `vice.json` script S, its pink night `lib/vice/*.css`, the browser's tokens
  token for token; `lib/destiny/skin.js` redraws every glyph `lib/destiny/runes/` has as a silver emblem and the mark as
  the pinned `destiny.json` orb, its smoky night `lib/destiny/*.css`; `lib/creed/skin.js` keeps the line-art, swaps the
  mark for the pinned `creed.json` crest and puts `lib/creed/sky.js` behind the page, the canvas sea of `sea.js` under
  fog and rising motes, its glass and gold `lib/creed/*.css`; `lib/playstencil/skin.js` stamps the accent's ground on
  `<html>` (`--ps-ground`, a pale one `data-ps-pale`), redraws every glyph bold white and the mark as the pinned
  `playstencil.json` tile, and puts `lib/playstencil/sky.js` behind the page, the canvas ribbons and sparkles of `wave.js`,
  its glass `lib/playstencil/*.css`; `lib/feelstencil/skin.js` stamps the tile colour and its ink (`--fl-tile`,
  `--fl-on-tile`), redraws every glyph a flat pictogram and the mark as the pinned `feelstencil.json` orb, and puts the
  CSS-moved studio light of `lib/feelstencil/sky.js` behind the page, its tiles `lib/feelstencil/*.css`; every glyph swap
  but webcore's and aqua's goes through one `lib/skin/artSwap.js`, and the assistant and radio/checkbox slots of
  destiny, creed, playstencil and feelstencil are one `lib/skin/chat.css` and `lib/skin/checks.css` over each skin's
  values). The page draws no lines, so the hold takes Neon, Transition and None motion as their own drawing and every
  other mode as Particles. The header mark's hold (`lib/skin/hold.js`) flips whichever skin the accent on screen, the
  stored motion and the theme resolve to, through `lib/skin/switch.js`. What a page asks of a skin by name (its favicon, its off
  notice, whether it has a switch) is one table, `lib/skin/registry.js`. The toolbar icon wears the skin's mark too: a
  page rasterizes the favicon it sets into `stencil_action_icon` (`lib/skin/actionIcon.js`), and the service worker
  paints that ahead of its accent badge (`lib/control/actionIcon.js`), the badge back once no skin is stored.
- **The logo shows.** On the options page every trigger reaches `activateShow`
  (`secrets/trigger.js`), which toggles a skin or opens `lib/logo/stage.js`'s canvas,
  resolved from the pinned `logoStage.json` copy.
- **A server connection.** `addServer(rawUrl, token)` (`lib/connection/connections.js`)
  opens and proves a session, then persists a `StoredConnection`. `refreshSharedPins` pages each
  connection's projects into `SharedPin`s; `fetchProjectImage` pulls bytes with the bearer
  token; `sharedLive` refreshes on each server's `/ws` `project-event`.
- **The message contract.** `MSG` names every `chrome.runtime` channel and `SRC` every
  `window.postMessage` envelope; each handler lives in one `background/handlers/` module.
  Fire-and-forget channels return nothing; the editor-mode group is request/response, where
  `answers` guarantees `{ ok:true, … } | { ok:false, error }`. A two-hop channel keeps one
  name on both legs. The groups: probe, page API, drop zones, editor mode, store writes.
- **A content script's storage.** No content script or page script reads `chrome.storage`: the
  LLM keys and server tokens live in `storage.local`. A content script asks the worker
  (`MSG.STORE_READ`, `background/handlers/pageStore.js`), which answers only the keys in
  `CONTENT_KEYS`; the page API's filter write is `MSG.PAGE_SET_FILTERS`, bounded there; and each
  change to a content-visible key reaches every tab as `MSG.STORE_CHANGED`, secrets cut out and
  pin and ledger rows cut to that tab's own site. The
  worker asks Chrome to restrict `local` and `sync` to trusted contexts where it allows that.
- **The editor-origin trust boundary.** Every worker-bound `MSG` passes one gate first,
  `SENDER_CLASS` (`background/senderTrust.js`): an extension-page type is refused from a content
  script, and a type it does not list is refused from anyone. `privileged` (`background/editorRelay.js`)
  then judges each editor-class type per call: it admits the extension's own pages and, while `editorPageApi` is on, any page on the configured editor
  origin: every page served from that origin can list editor and source tabs, scan another tab
  and import into an editor, whose fetch is then `imagesOnly`. It is on only once the user has saved an
  editor URL of their own; the fallback `http://localhost:8080/` never earns that trust.
- **A cross-context write.** `chrome.storage` has no atomic read-modify-write. A pin or ledger
  write from the popup, side panel, DevTools panel, options or crop page goes to the worker as
  `MSG.STORE_WRITE` (`routeStoreWrites`), which only the extension's own pages may send; the
  worker runs it on that key's one `writeChain`, reading the list inside its turn, so every
  context's writes are one serial sequence. A document whose worker does not answer writes on
  its own chain.

## Concurrency

Every context is one JavaScript event loop, and they share nothing but `chrome.storage` and
messages. The MV3 service worker starts on an event and is terminated when idle, losing its
module state: `background/tabState.js`'s per-tab maps and pins cache, `menus.js`'s
`desktopSchemeSet` and `registrars.js`'s `registrationQueue`. Each start re-asserts what it
needs — the menus are rebuilt only when `storage.session` holds no built marker, a content-script
registration is touched only when it differs from what is registered, the pins cache is re-read,
the session-key area is locked — and each probe is mirrored into `storage.session`, where a click
that wakes a fresh worker reads it back. Each panel document
(popup, side panel, DevTools panel), the options page and the crop page live only while open.

| Owner | Runs on | Shares | Guard | On overflow or teardown |
|---|---|---|---|---|
| `registrationQueue` (`background/registrars.js`) | the worker | content-script registrations | one pass at a time, the settings read inside the pass | a rejected pass does not stop the next; dies with the worker, the next start updates only a registration that differs |
| `PINS_KEY` writers (`lib/prefs/pins.js`) | the worker (context menu, page API); panels and options through `MSG.STORE_WRITE` | `chrome.storage.local` `stencil-pinned` | the worker's `writeChain`, read inside each turn | a rejected write does not stop the chain; with no answering worker a document writes on its own chain |
| `LEDGER_KEY` writers (`lib/prefs/ledger.js`) | the worker (hand-offs, drops, `pruneLedger` on `MSG.REGISTRY`); panels and the crop page through `MSG.STORE_WRITE` | `chrome.storage.local` `stencil-opened` | the worker's `writeChain`, read inside each turn | as for pins; capped at 500 entries, oldest dropped |
| `pinsCache` (`background/tabState.js`) | the worker | the pins list, read synchronously by the CTX handler | `storage.onChanged` replaces it; a cold worker's first relabel waits for the start-up read up to `PIN_CACHE_WAIT_MS` (the probe's 150 ms dwell) | dies with the worker; re-read at start |
| Panel scan (`popup/list/scan.js`) | the panel document | `PanelState.all` | `createScanTurns`: a later scan retires every earlier one, which then writes nothing | — |
| Project feeds (`popup/pin/sharedLive.js`) | the panel document | one `/ws` socket per server per panel document | a burst of events coalesces into one refresh after 250 ms; a refresh mid-refresh runs once more | closed on `pagehide`; a dropped feed falls back to the poll |
| `pollClock` (`lib/pollClock.js`) | each document | one 8 s interval for every periodic job | the one timer in a document | ticks skip while hidden and run once on `resume`; no jobs, no timer |
| Bridge legs | worker → tab (`editorRelay.js`), bridge → page (`editorBridge.js`), page → bridge (`editorApiMain.js`) | id-correlated requests | timeouts of 1.5 s, 1.5 s, then 4 s (30 s for the slow calls), each longer than the leg it wraps | a timeout answers `{ ok:false }`; a late answer finds no pending id and is dropped |
| `ChatController` (`llm/chatController.js`) | the panel document | the replayed history | `state.busy` admits one turn; the send button aborts the running one | a turn that ends with no reply drops its user turn |
| Content-script copies (`content/orphan.js`) | each ISOLATED script in a tab | its guard flag on `window` and its listeners | one live copy per flag; a reload's re-injected copy says `stencil-ext-orphan` before it claims | a copy whose `chrome.runtime.id` is gone (the extension reloaded) unhooks its listeners and frees its flag at that word or its own next event |
| The creed and playstencil skies (`lib/creed/sky.js`, `sea.js`; `lib/playstencil/sky.js`, `wave.js`) | each document wearing the skin | one animation frame loop and one coalesced `resize` listener (`lib/skin/resize.js`) over the sky's canvas | one sky per document: a wear or an accent pick first stops the loop it replaces | the shed, a leave or the dispose cancels the frame, removes the listener and takes the layer out; reduced motion paints one still frame |
| In-page overlays (`lib/drop/overlay.js`, `zones.js`, `choice.js`) | the host page, injected by the worker | the page's `window` and `document` listeners | one overlay per host id; a later mount replaces the earlier | `stencil-teardown` on the host unhooks every listener and timer before the node goes; a replaced chooser answers `cancel` |

## Rules

1. **Two classes of fetch.** A page-derived URL (a scanned image, a page-API target, a drop,
   a context click) is fetched only through `lib/connection/urlGuard.js`, which refuses
   non-`http(s)`, a percent-escaped host and the address classes of `common/config/net/blockedRanges.json` (also
   embedded in IPv6 literals); `data:`/`blob:` pass. `guardedFetch` follows no redirect and
   `readCapped` (`cappedBody.js`) caps every body. `allowSameHostAs` (a scanned page's own
   origin: scheme, host and port) and `allowLoopback` (a URL the user typed) are the two narrow
   unlocks; neither unlocks the metadata IP. A page-API open fetches `imagesOnly`: a body that is
   neither `image/*` nor an image signature is refused, since the page could read it back. A user-configured endpoint (a server connection's REST client
   `lib/connection/rest.js`, its `/ws` feed `lib/connection/events.js`, the LLM client
   `llm/http.js`) is dialled directly, since its URL is explicit user configuration and never
   read out of content; those clients follow no redirect and read replies through
   `cappedBody.js`.
2. **The hand-off is a fragment.** Bytes are fetched here (host permissions bypass page
   CORS), converted to a `data:` URL and passed in the `#stencil=` fragment, which never
   reaches a server; the editor's `applyExternalLaunch` consumes and strips it. The in-page
   modal's frame is the one exception: a host page reads every frame `src` back through Resource
   Timing, so it loads on `#stencil-await` and the payload is posted to the editor's origin once
   the frame says `ready` (`browser/js/prePaintTheme.js` writes it into the fragment).
3. **Ports stay byte-identical.** Every module `tools/twins.json` copies from the
   browser, `.d.ts` copies included, is pinned byte-equal by `tests/portParity.test.js`; it is edited at
   its original. A module that shares only some declarations is pinned per declaration by
   `tests/portParityFunctions.test.js`: `lib/logo/stage.js` (the bare-window test and the mark's
   selector are the page's own) and `lib/control/customSelect.js` (its menu helpers; its face, row
   match and hover delay are its own). `lib/logo/stageLook.js` (motion read from `StencilMotion`, a
   `MutationObserver` on `<html>` where the app subscribes to its event bus) is an extension-owned
   module derived from its browser namesake, not a port.
4. **Bridges share one shape.** A MAIN-world script defines a hard-guarded, non-enumerable
   object and postMessages requests to an ISOLATED script that relays them to the worker and
   answers on the same id. "Is this the editor?" is an origin match against the configured
   editor URL (`lib/menu/editorTabs.js` `isEditorTab`), which also scopes the content script.
   What the page-API bridge tells a page is that page's own: its site's pins and opened-ledger
   entries, never another site's, and a filter write it accepts is the popup's shape, bounded.
   The text search is the popup's alone: never pushed to a page, never written by one.
   A desktop hand-off asked through either bridge needs the user's own click or key press.
5. **Imports into an editor go through the editor's own flows** (`loadImageFromFile`,
   `replaceProjectImage`, `projectTransfer.switchToProject`); the extension never touches its
   project registry; "New project" is the fallback whenever the editor's state is unknown.
6. **Two context-menu roots.** The static root declares only `action`/`image`/`video`
   contexts so Chrome hides it itself; the `ctxTarget.js` probe reveals the dynamic root
   *with* its children, so a failure is no entry, never an empty submenu.
7. **Feeds, then one poll.** Shared pins follow one `/ws` feed per server per open panel
   document, closed on `pagehide`; everything else rides the single `lib/pollClock.js`
   heartbeat, skipped while hidden — never a background socket, never a second periodic timer.
8. **No native `title`.** Tooltips come from `data-title` via `lib/tip/controlTooltip.js`. The
   injected modal shell (`lib/drop/overlay.js`) carries `data-title` too, and shows no tooltip
   over the host page, where that module never runs.
9. **Attachments are rasterised** to PNG (`lib/image/rasterize.js`) before they are sent.
10. **Motion** mirrors `browser/js/ui/motion/` value for value; `tests/portParity.test.js`
    pins the ports.
11. **The editor page API waits for the user's editor URL.** `getSettings().editorPageApi` is
    the Options toggle AND a saved `editorUrl`; until the user sets one, `privileged` admits only
    the extension's own pages and the editor bridge relays no privileged type. A saved URL and
    toggle are honoured as saved.
12. **Typed boundaries are a pinned allowlist.** `tests/helpers/dtsDocumented.js` lists every
    `src/` module that carries a `.d.ts`, and `tests/dts.test.js` holds the tree to exactly that
    list and every declaration to a real export. A ported module carries its original's `.d.ts`
    as a port; `lib/motion.js`, a re-export barrel, carries none.
13. **An injected overlay unhooks itself whatever removes it.** The modal, the drop zones and
    the drop chooser each listen on their own host for `stencil-teardown`; a later mount and
    `unmountDropZones` dispatch it before removing the node, and the modal and the chooser watch
    their parent for the page removing it, so no page listener, fallback timer or unanswered
    chooser outlives the overlay it belonged to. The page highlight's teardown is the
    `stencil-hl-teardown` DOM event, which the panel's and the page API's highlights both hear.
    The drop zones act only on a trusted drag, never on one the page dispatched.
14. **Decoded media is released.** Every `ImageBitmap` is closed in a `finally`, every object URL
    is revoked once read, and a `<video>` made to read one frame is emptied (`src` removed, then
    `load()`) once it answers. The panel's hover memo holds at most `PREVIEW_MEMO_LIMIT` sources.
    A reply clip's player gives back its object URL or closes its `ImageDecoder` (and every decoded
    frame) on dispose, which the chat's clear runs; a download's object URL goes once it settles.
15. **Page-side code holds no secret.** `src/content/` and every injected function reach storage
    through the worker only (`tests/content/pageKit.test.js`, `tests/injectedFuncs.test.js`), and
    `CONTENT_KEYS` names no LLM setting or connection key.

## Tests

`tests/` runs under `node --test`, offline and without Chrome: stubs in `helpers/` stand in
for `chrome.*` and the document, and every REST and LLM function takes an injected `fetch`.
Cross-surface drift is pinned, not re-tested: the ported modules, the `src/config/` copies and the MAIN-world inline helpers stay byte-equal
to their originals. The fixture walkers run the shared corpora under `common/fixtures/`, measured
divergences in `fixtureOverrides.json`; `tests/lib/connection/serverCorpus.test.js` holds the REST client and the feed to the server wire corpus `common/fixtures/server/`. Source text
asserts the import direction, every `.d.ts`, self-contained injected functions, every `MSG`
mirror, the manifest's CSP and its one web-accessible resource. The CSS pin holds every
declaration per document; the guard's negative suites cover blocked addresses and a refused
redirect. The content scripts run in a `vm` over a stub page, the page kit loads onto the test's global
as `executeWithKit` loads it, and the panel and options modules load in a rig document
(`helpers/popupRig.js`) whose storage changes drive them; the feed and poll run on a fake
clock. Concurrent storage writers race over the stub's deferred `set`, and gated promises drive
the cross-context store writes, the scan turns, the cold-worker relabel and a stopped chat turn.
