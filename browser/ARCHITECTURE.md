# Browser app architecture

The system-wide design — the parity contract, canonical data, the layer model, the pattern vocabulary — is in the root [`ARCHITECTURE.md`](../ARCHITECTURE.md).

The browser app is the reference front-end: a vanilla ES-module editor with no build step,
running `core/` as wasm behind a JS fallback that matches it op-for-op. It is served beside
the repo's `common/` (the shared tables, corpora and brand art it imports), and owns the
canonical `.stencil` document format and layout payload. It does not own the collaboration protocol (`server/internal/protocol`) and
carries no codec beyond what the DOM provides.

```mermaid
graph TD
    CORE["core/"]
    WASM["js/wasm/stencilCore.js"]
    subgraph APP["browser/"]
      IDX["js/index.js"]
      COREJS["js/core/"]
      UI["js/ui/"]
      API["js/console/"]
    end
    FB["JS fallback"]
    EXT["browser-extension/"]
    SRV["server/"]

    CORE -->|"wasm"| WASM
    WASM --> COREJS
    IDX --> COREJS
    IDX --> UI
    IDX --> API
    COREJS -.->|"no wasm"| FB
    EXT -->|"images"| IDX
    COREJS -.->|"REST + WS"| SRV
```

## Layers

`config/` + `utils.js` → `core/` (**no DOM**) → `eventBus/` (`core/emitter.js`) → `net/` → `llm/` →
console facade (`console/stencilApi.js`) → `ui/` → render. A layer imports only from its
left. `tests/layerBoundary.test.js` lints it as ratchets: each frozen allowance names the files
that still cross and how often, a new site or a grown count fails, and a count that shrank must
be lowered — `CORE_DOM_ALLOWANCE` (core files that still touch `document`/`window`),
`UI_IMPORT_ALLOWANCE` (core files that still import a `ui/` paint helper; `llm/` and `net/` import
none), `FACADE_ALLOWANCE` (`window.stencil` read outside `console/`), `UI_ID_ALLOWANCE` (`ui/`
modules that still look a node up by global id), and
`FETCH_ALLOWANCE` / `BODY_ALLOWANCE` (a bare `fetch`/`WebSocket`, or a reply body read past
`cappedBody.js`). `console/` and `utils/` import no `ui/` at all: the facade drives the view
through the capabilities `index.js` hands `createStencil(app, consolePorts)`
(`ui/app/consolePorts.js`); `core/` imports no `net/` at all, and its launch, copy, pull and upload
flows reach the network through the `net` capability `index.js` hands `new DrawingApp(viewPorts, netPorts)`
(`net/ports.js`). Below `ui/`, a layer imports `utils/*.js`, never the `utils.js`
aggregator. The core reaches the view through the change
feed a ui area subscribes to (`core/app/changes.js`) and the app's view seam (`VIEW_SEAM` in
`core/drawingApp.js`), and beyond `UI_IMPORT_ALLOWANCE` in no other way.

## Where things go

| Path | Holds | Rule |
|---|---|---|
| `index.html` | the single `<script type="module">` entry and the CSS link order | the link order **is** the cascade; the CSP meta is identical to the `nginx.conf` header |
| `css/` | `theme.css`, then `layout/`, `components/`, `animations/`, then `skin/` (what every session skin shares, and `tiles.css`, the rules the tiled skins dress alike over their own `--sk-*` tokens) and last, linked on a skin's first wear, `webcore/`, `aqua/`, `retrowave/`, `vice/`, `destiny/`, `creed/`, `playstencil/` and `feelstencil/`, the skins | one file per section; tokens come from `common/config/themeTokens.json`, `common/config/webcore.json` and `common/config/aqua.json`; retrowave's neon, vice's pink and destiny's glow are lit from `--accent`, creed's sea, playstencil's ground and feelstencil's tiles from its hue |
| `js/config/` | the operator's `openInConfig` and its example; the tables only the browser reads | `openInConfig.json` is operator config, fetched beside its module and never committed; a table moves to `common/config/` once a second surface reads it |
| `../common/` | the shared tables (`config/`), corpora (`fixtures/`), the logo (`icons/`) | served next to `browser/`; imported by relative path, never a root URL, so a subpath deploy works |
| `js/utils.js` + `js/utils/` | DOM, geometry, color, hotkey helpers, the shared resize listener and per-frame coalescer (`frameSync.js`) | one import point; imports no `ui/` |
| `js/core/` | `DrawingApp` and its collaborators, one folder per feature (`abi/` the wasm singleton, `app/` the editing base, change feed and seam, `connection/` the pure URL and status rules the connection layer and the launch links share) | **no DOM access** beyond the frozen `CORE_DOM_ALLOWANCE` in `tests/layerBoundary.test.js` — it runs under `node --test` |
| `js/core/script/` (+ `script.js`, `scriptHandles.js`) | the `.stc` engine: lex → parse → templates → lower, plus `dump` | one file per `core/script/*.cpp`; pure — it resolves ops but calls no facade |
| `js/eventBus/` | `appBus.js`, the app-wide event channel | channel names come from `config/events.json` |
| `js/net/` | the fetch guard, abortable fetch, the capped body read, the connection store + manager, the upload reply and the saved-credential delete (`remoteSync.js`), a named or dragged media URL into a File (`mediaFetch.js`) | a URL the user or a page names goes through `guardedFetch` (`fetchGuard.js`: http(s)/data:/blob: only, the 30 s `NETWORK.fetchTimeoutMs` deadline); the launch `src` image and a dragged image URL are CORS fetches under the same deadline. `ServerConnection` wraps `globalThis.fetch` itself (`redirect: 'manual'`, the same deadline), and so does the LLM client (`llm/http.js`: `redirect: 'error'`, a turn ended by its Stop signal, a probe by the `providers.json` probe timeout). Every server, provider or fetched-image body is read through `cappedBody.js` (64 MiB; a provider reply 8 MiB) |
| `js/net/pair/` | direct pairing (`contracts/pair/pair-contract.md`): the frames and links, the guest's tunnel, the host's store and responder (`host/`), the WebRTC body, codes and tab relay (`rtc/`), the session, the §6c chat entries (`chat.js`) and the app's `PairController` | a peer's bytes are capped and validated by `frames.js` before anything acts; the guest is an unchanged `ServerConnection` over the tunnel's `fetchImpl` / `WebSocketImpl`; a pairing's address (`isPairAddress`) is never saved, linked, invited or offered to the assistant |
| `js/llm/` | provider client, op-plan parser/executor, chat controller, the session key, the pairing's shared chat over the app's transcript (`chat/pairChat.js`, contract §6c), and a reply's pictures (`replyImages.js` on the wire, `generatedPictures.js` for the decode, names and destinations, llm-chat §14) | every plan is validated against `config/llm/opRegistry.json` before anything runs; a reply picture is never persisted, replayed or relayed |
| `js/console/` | the `window.stencil` facade, one module per concern | frozen; it calls what the toolbar calls, and reaches the view only through the `ui` capabilities `createStencil` is handed |
| `js/console/shell/` | the console interpreter over the facade: the line grammar, the command table (`config/console/commands.json`), the handlers, the help and status lines, and the CLI-mode gate | a handler calls the facade first and reaches an app collaborator only for what the facade has no verb for (the project store, the transfers, the sync flag); the one reader of the table is `table.js`; the gate is the one module the desktop's `app/console/ConsoleHost` mirrors |
| `js/core/format/` | the console logo banner rows (`logoBanner.js`, ports `core/format/logoBanner.cpp`) | wasm-backed with the JS fallback, like every core twin |
| `js/ui/console/` | the console window: markup, the typewriter reveal, the view, the prompt input and the `aside` modal | opens beside whatever is up and is closed by nothing but its own close; every line is `textContent`, never `innerHTML` |
| `js/ui/cli/` | CLI mode: the stage over the page, the banner, the accent recolour (`recolour.js`), the status line and its peeks, the CLI-only commands and the skins (`skin/`, over `config/console/skins.json` and `fx.json`; `skin/restyle.js` re-dresses every run in the accent as the Zig console's restyle does) | a view over the live editor through the same interpreter; its stylesheet carries no `transition` or `animation`; a skin dresses the stage and writes no store |
| `js/ui/toolbarLook/` | Visuals ▸ Top menu look ▸ Edit…: the window (`modal.js`), the board's markup and clicks (`board.js`), a section's head — the rename field with its ✓/✗ and the title colour with its reset (`boardHead.js`) — its pointer drags (`boardDrag.js`) and the live gap a drag opens (`boardSlot.js`), over the layout model in `js/core/settings/toolbarLayout.js` and the canon `common/config/toolbarLayout.json`; `ui/toolbar/arrange.js` moves the live toolbar's nodes to the saved layout | edits a copy, saved only on Save; the live toolbar moves its real nodes (ids stay wired) and an untouched one is left as written; a drag is by pointer, so a finger drags too |
| `js/ui/popup/` | what every open list or menu shares: the one Escape owner (`escape.js`), a toolbar icon's dropdown list (`triggerMenu.js`), the same list opened where a dragged icon drops (`pointMenu.js`) and a listbox's keyboard (`listKeys.js`) | the popup opened last takes Escape alone, so the window or fullscreen under it stays; a list is walked with Arrow/Home/End and picked with Enter while focus stays on its trigger (`aria-activedescendant`) |
| `js/ui/` | string-returning components composed by `layout()`, one folder per region; `bindings/` wires controls, the pointer and touch input (`bindings/pointer/`) and the viewport to the app, `control/` holds the control areas | a region answers its parent by event and the app by the bus; it may import `net/` and `llm/` (left of it in the layer order) for the connection and assistant controls it renders |
| `js/worker/` | the cross-tab projects sync worker and the image worker | a worker filter is bit-identical to the main-thread one |
| `js/wasm/` | the generated `stencilCore.js` glue and its `stencilCore.wasm` | gitignored; built by `npm run build-wasm` / CI |
| `sw.js`, `manifest.webmanifest`, `launch.html`, `vite.config.js` | the PWA shell, the `stencil://` bounce page, the optional single-file build | nothing in the app may depend on the build; the tracked `sw.js` is network-first, its runtime cache one entry per page path under `MAX_ENTRIES`, the shell never pruned; a deploy stamps it (`tools/swStamp.js`: every file a page can load, a VERSION of their bytes), and that build is served cache-first from one cache while a newer one waits for the page's update toast (`js/pwa.js`); with the wasm core built, the same stamp fills `index.html`'s `wasm-preload` block, so the core downloads beside the module graph |
| `tools/` | the static server, the single-file build and its self-check | dev only |
| `tests/` | `node --test` suites mirroring `js/`, and the structural lints | never loads wasm — always the JS fallback |

## Entities

```mermaid
classDiagram
    class DrawingApp { +CodecLine[] lines
      +CropRect cropRect
      +string activeProjectId
      +RemoteLink remoteLink }
    class CodecLine { +XY[] points
      +string color
      +number thickness }
    class HistoryStack { +EditorMemento[] history
      +EditorMemento floor
      +number historyStep }
    class LayoutPayload { +CodecLine[] lines
      +number imageWidth
      +WireCropRect cropRect }
    class ProjectFileDoc { +string format
      +number version
      +ProjectFileImage image }
    class ProjectMeta { +string id
      +number expiresAt
      +string address }
    class RemoteLink { +string address
      +string remoteId
      +number version }
    class ServerConnection { +string url
      +string token
      +ConnectionStatus status }
    class ConnectionManager { +ServerConnection[] connections
      +string[] expiredUrls }
    class PairSession { +string role
      +string status
      +string address }
    class PairLink { +number maxChunk
      +send(bytes)
      +close(code) }
    class Stencil { +apply(opts)
      +Project project
      +ChatFacade chat }
    class OpPlan { +PlanAction[] actions
      +PlanVariant[] variants
      +PlanAsk ask }
    class ChatController { +ChatMessage[] history
      +Attachment[] attachments
      +send(text) TurnResult }
    class ScriptBuffer { +string text
      +ScriptView[] views }
    class HeldSessionKey { +string key
      +number expiresAt }
    DrawingApp "1" *-- "0..*" CodecLine : lines
    DrawingApp "1" *-- "1" HistoryStack : history
    HistoryStack "1" o-- "0..*" CodecLine : snapshots
    DrawingApp --> LayoutPayload : currentLayoutPayload()
    LayoutPayload "1" o-- "0..*" CodecLine : lines
    ProjectFileDoc "1" *-- "1" LayoutPayload : layout
    ProjectMeta --> RemoteLink : address, remoteId, remoteVersion
    DrawingApp "1" --> "0..1" RemoteLink : remoteLink
    DrawingApp "1" o-- "0..1" ConnectionManager : connections
    ConnectionManager "1" *-- "0..*" ServerConnection : connections
    PairSession "1" *-- "1..*" PairLink : links
    PairSession --> ConnectionManager : adopt(tunnel connection)
    Stencil --> DrawingApp : wraps
    ChatController --> Stencil : executeOpPlan
    ChatController --> OpPlan : one per turn
    ChatController ..> HeldSessionKey : withSessionKey, per request
```

| Entity | What it is | Owned by / lifetime | Relates to |
|---|---|---|---|
| `DrawingApp` | The editor: its state as plain fields (`core/editorState.js`), its collaborators and its change feed (`app.changes`) | One per window, created by `js/index.js` | Mediates every collaborator |
| `CodecLine` | One drawn line, every field explicit (`core/line/linesCodec.js`; ports `core/models.hpp`) | `DrawingApp.lines`; copied into snapshots and layouts | `HistoryStack`, `LayoutPayload` |
| `HistoryStack` | Undo/redo over editor mementos with a cursor, `MAX_STEPS`, a `MAX_POINTS` budget and a floor (ports `core/state/HistoryStack.hpp`) | One per app, reset on each project switch | `CodecLine` snapshots |
| `LayoutPayload` | The export subset of `LAYOUT_FIELDS` (`common/config/layoutFields.json`) plus `lines`; `cropRect` crosses as `{x,y,w,h}` | Built by `buildLayoutPayload` (`core/layout.js`); the browser definition is canonical | `ProjectFileDoc.layout`, the server's project `layout` |
| `ProjectFileDoc` | The `.stencil` document (`core/project/file.js`); `format` is the sentinel, `version` the schema | Built by `buildProjectFile`, hardened by `parseProjectFile`; the browser definition is canonical | `LayoutPayload` |
| `ProjectMeta` | One registry row: name, expiry, optional server link (`core/project/store/projectsStore.js`) | The `localStorage` registry behind `ProjectsStore`; expiry ports `core/state/ProjectsStore.cpp` | `RemoteLink` |
| `RemoteLink` | The editor's link to a server project; `version` is the save-back guard (`core/remote/syncController.js`; created, saved back and reloaded by `core/remote/link.js`) | `DrawingApp.remoteLink` for a server-linked session | `ProjectMeta`, `ServerConnection` |
| `ServerConnection` | One connected server: session token, REST surface, `/ws` feed (`net/serverConnection.js`); its `RemoteProjectRecord` is the server's `protocol.Project` | Created by `ConnectionManager.connect`, closed on disconnect | `ConnectionManager`, `RemoteLink` |
| `ConnectionManager` | The servers one session is connected to plus the expired-credential set; `snapshot()`, merged over the saved set by `mergeSaved` (a saved server not reached stays, one the user disconnected goes), is what `net/connectionStore.js` persists | Created lazily by the facade, one per app | `ServerConnection` |
| `PairSession` | One pairing (`net/pair/session.js`): as host the `PairHostStore` of shared records, its responder and the host's own loopback guest; as guest the tunnel; its connection lives in the `ConnectionManager` under `https://<linkId>.pair.invalid` | Made by `PairController` per pairing, ended by `leave()` or the link's close | `PairLink`, `ServerConnection`, `RemoteLink` |
| `PairLink` | A reliable, ordered, message-preserving pipe carrying one frame per message (`net/pair/link.js`): loopback or WebRTC data channel (`rtc/link.js`) | Owned by the endpoint over it; closed with a close code | `PairSession` |
| `Stencil` | The frozen `window.stencil` facade (`console/stencilApi.js`): settings, `Line` / `Point` / `Project` handles, `chat`, `llm` | `createStencil(app, consolePorts)` once at boot | Wraps `DrawingApp`; the executor's only target |
| `ConsoleInterpreter` | One typed console line to its handler (`console/shell/interpreter.js`): echo, parse, the secret words in CLI mode, the table lookup, the run, the history (a typed key or connection token echoed masked and recalled without it) and the Tab completions | One per console window and one per CLI stage, for as long as it is up | `Stencil`, the `commands.json` table, the host that prints |
| `OpPlan` | A validated model reply (`llm/plan/parser.js`) | Returned by `parseOpPlan` for one turn | `PlanAction`, `PlanVariant`, `PlanAsk` |
| `ScriptBuffer` | The one `.stc` the page is editing (`ui/script/buffer.js`): the text plus every view of it | Module state for the session; never persisted | `wireScriptEditor` (`ui/script/editor.js`) |
| `ChatController` | The client-side conversation: replayed history, queued `Attachment`s, the send loop (`llm/chat/controller.js`); its transcript is the `ChatRow` log in `llm/chat/session.js` | One memoized per app via `sharedChatController` | `OpPlan`, `Stencil`, `LlmClient` |
| `HeldSessionKey` | The user's own Anthropic key and when it lapses (`llm/sessionKey.js`, llm-providers §5) | This tab's `sessionStorage`, until the tab closes, `sessionKey.ttlMinutes` lapses or Forget | Joined to one request by `withSessionKey`; never persisted elsewhere |
| `LaunchQuery` | What the page URL's `?key=value` pairs, or the same pairs after `#`, ask for: the picture, the connections, the look, the assistant, the project fields and the warnings (`core/launch/query.js`, `contracts/launch/launch-uri.md`) | Parsed by the `DrawingApp` constructor as `app.launchQuery`, applied once per load by `console/launchQuery.js`, the link left in the URL; a `/open <link>` makes a transient one | Applied through `Stencil`; the corpus is `common/fixtures/deepLink/launchQuery.json` |

## Patterns

| Pattern | Where | Notes |
|---|---|---|
| Facade over core | `createStencil(app, consolePorts)` in `console/stencilApi.js`, installed as `window.stencil` | Frozen; every entry point reaches the core through it |
| Mediator | `DrawingApp` (`core/drawingApp.js`) | Each collaborator (`Renderer`, `Storage`, `HistoryStack`, …) reaches others only through the app; it extends its DOM-free editing base (`core/app/editing.js`), and `core/app/delegates.js` installs `VIEW_SEAM` |
| Memento | `HistoryStack.push` / `undo` / `redo` behind `saveHistory()` and `restoreHistoryStep()` | Every undoable edit is one memento, applied and reverted by one code path; a crop or turn step is re-derived from the original by `ImageModel.restoreView` |
| Strategy | The provider `wire` in `llm/client.js` (`config/llm/providers.json`); `FilterMode` in `core.applyFilterRGBA`; the filter painters in `core/image/filterCanvas.js` over a cached base (`core/draw/baseLayer.js`); the `NotificationSink`s in `ui/shell/notifySinks.js` | Selected by table lookup |
| Observer | `app.changes` (an `Emitter`, `core/emitter.js`) over the channels of `core/app/changes.js`; `TabsCoordinator`, `ServerConnection.onEvent`; `eventBus/appBus.js` over `config/events.json`; `ui/domWatch.js`, the one page-wide subtree observer | The `stencil:*` window events are the contract the extension's content scripts read |
| Composite | `StencilElement` (`ui/base.js`): light-DOM custom elements whose `inner()` markup `layout()` concatenates | `$(id)` is scoped to the element's subtree, `emit()` replies upward; light DOM so the global theme sheets and every `querySelector` reach each region |
| Repository | `ProjectsStore` over a `StorageBackend` (`projectsBackend.js`, IndexedDB); `net/connectionStore.js`; `llm/chat/store.js` | Callers see a synchronous `localStorage`-shaped contract; another tab's write reaches this tab through `refresh(id)` |
| Chain of Responsibility | Any URL: scheme → `timeoutSignal()` (`net/fetchGuard.js`). Every `ServerConnection` request: `normalizeUrl` → `isInsecureRemote` → `timeoutSignal()` → `isAuthStatus` / `isExpiredSession` → `readJsonCapped` | The one browser fetch guard: a `file:` URL never reaches `fetch`, nothing leaves without a deadline, a refused credential lands in `expired` |
| Adapter | `net/pair/tunnel.js`: a pairing link presented to `ServerConnection` as its `fetchImpl` and `WebSocketImpl`; the host's responder answers the server's routes over `PairHostStore`; `llm/adapters/` (the `ChatCapabilities` bag), `core/launch/extensionBridge.js`, `core/launch/deepLink.js`, `core/launch/query.js` with `console/launchQuery.js` | Each translates an outside request into the core functions the toolbar calls |
| State machine | `HoldDrawController` (`core/draw/holdDraw.js`): idle → armed → drawing → idle, or armed → aborted | The host injects time and coordinates; wasm-backed via `coreHandles.js` |
| State | `DrawingApp.gesture` (`core/pointer/gesture.js`), one drag kind or none | The `is*` drag flags are accessors over it, so two can never both be set |
| Interpreter | `FormulaEngine` (`core/parse/formulaEngine.js`), recursive descent over `core/parse/formulaContext.js` | Ports `core/parse/formulaParser.cpp`; never `eval` |
| Interpreter + runner | `core/script/` lowers a `.stc` to an op stream; `console/scriptRunner.js` executes it | The parser never touches the editor and the runner never re-parses; op-plan caps guard model output, not the user's script |
| Command table | `commandOf` / `completions` (`console/shell/table.js`) over `config/console/commands.json`, dispatching into `createHandlers` | A row and its handler are proved to match both ways; a `cliMode` row answers only inside CLI mode |
| Gesture machines | `createIconDrag` (`ui/drag/iconDrag.js`), `createDragPick` (`ui/control/dropdownMenu.js`), `createDragMenu` (`ui/projects/list/dragMenu.js`), `wireColorDrag` (`ui/drag/colorDrag.js`), `wireAltPeek` (`ui/tip/altPeek.js`) | A pure machine under thin DOM wiring; a drag acts only on release, and a release back on its source or Escape changes nothing; the ghost wears its source's computed face (`ui/drag/look/wear.js`: a skin dresses a control by its place on the page) and its rim shines in the skin's `--drag-accent`, else the accent, while it follows the pointer (`css/animations/icon/drag.css`; the shards fly `--drag-accent` / `--drag-shard`), and the ghost and every lit target wear the motion mode's look (`ui/drag/look/`, all on one shared overlay canvas drawn from each target's box, so table cells and clipped fields wear it too: a plain outline, a neon rim under Neon, and under a particle mode the logo stage's shards thrown out of every outline, bursting off a still ghost and trailing a moving one), all of it gone at the drag's end; the fullscreen strip, which holds the live toolbar, stays up until the drop (`afterIconDrag`) |

## Design

- **Boot.** `js/index.js` starts `core.init()` (`js/core/abi/stencilCore.js`, the wasm module and
  its typed wrappers; a deploy preloads its glue and binary from `index.html`) and
  `initProjectsBackend()` as its module evaluates, and mounts the layout
  then, veiled (transparent, untouchable, the `.container` reveal held) so it lays out while both
  settle; at `load` it awaits both, constructs `DrawingApp`, installs `window.stencil`, wires chat
  persistence, `publishReady(app)` hands every `<stencil-*>` element the app, and the veil lifts in
  that same task, so the first frame shown is the wired app. The marks `boot:graph`,
  `boot:mounted` and `boot:ready` time the three steps. In the extension's editor modal the
  classic `prePaintTheme.js` posts the `ready` liveness ping from `<head>`.
- **An edit.** A pointer or touch event reaches `InputController` / `PointerController`, which
  call the core functions the facade calls, and hits only what is drawn
  (`core/pointer/markHits.js`). `saveHistory()` pushes a memento, `Renderer` repaints the overlay
  (a drag once per frame through `requestRedraw()`), `Storage.saveSoon()` debounces a
  `ProjectsStore.upsert`, and a server-linked session schedules `scheduleRemoteSync()`.
- **The controls follow.** An edit signals `changed(app, …channels)` and `FLUSH` runs, in sweep
  order, each area of `ui/control/state.js` that follows one of them; `updateButtons()` runs
  every area. An area writes a control's `disabled` into the gate view-model (`setGate`), which
  paints it; a hotkey or a list asks `gateOff`, never the control's DOM. A pointer move, hover or
  zoom signals nothing.
- **The line panels.** The Lines tab (`ui/panel/lines/`) is the `list` area, rendered only while
  visible; a row edits its line through `applyLineChange` (`core/line/selection.js`), one history
  step each — its name (`renameLine`) and its eye (`setLineHidden`) too. A hidden line keeps its
  index and its row but is neither drawn, exported nor hit: the hit-tests skip it in place
  (`core/draw/hitTest.js`, as core's), the paints skip it. A line set replaced whole resets the selection (`settleReplacedLines`); a turn, flip,
  undo or redo keeps it on the lines that still exist (`keepLineSelection`). Either table past
  `VIRTUAL_ROWS` is a `RowWindow` (`ui/panel/rowWindow.js`): the rows its scroller shows between
  spacer rows of the rest's height, each row on its own stripe, the points table's columns held at
  the whole list's widths by an unseen sizing row; a short table lists every row.
- **Save and sync.** An edit's trailing save runs `ProjectsStore.upsert` through the quota
  ladder (`core/storage/quotaWriter.js`: shed a data-URL source's text, sweep expired projects,
  evict the oldest other project, compress the image, then lines only), and the upsert writes the
  image, payload and thumbnail keys before the registry row, so a synchronous quota failure leaves
  the registry untouched. On IndexedDB those keys commit after the call returns: `confirmCommit`
  (`core/storage/quotaConfirm.js`) awaits the commit, resumes the ladder where it stopped on an
  asynchronous quota failure, and removes the registry row of a project whose payload never
  committed; the cross-tab `UPDATED` goes out only once the save has committed. A data-URL
  `source` enters the registry as a hash reference and never leaves the browser (`keptSource`).
  The co-edit debounce pushes the layout under `RemoteLink.version`; a 409 merges the peer's
  lines (`mergeLines`, each pass against the peer set the previous pass saw, one undo step per
  save) and retries. The rendered result follows once edits go quiet
  (`core/remote/resultUpload.js`), and the link adopts only the one version bump its own file
  write produced, so a peer's save in between still 409s the next push. A peer's
  `project-event` on the picture on screen is adopted as one undo step
  (`core/remote/peerLayout.js`); another original reloads.
- **Persistent schema.** IndexedDB `stencil_projects`, store `payloads`: `stencil_project_<id>`
  (the payload JSON without its image), `stencil_image_<id>` and `stencil_thumb_<id>` (Blob
  records). IndexedDB `stencil_chats`, store `chats`: one §12 chat document per project id.
  localStorage: the registry `stencil_projects_v1`, `stencil_schema_migrated`, the projects
  window's `stencil_projects_order` / `_sortmode` / `_searchmode`, and the `drawingApp_*`
  settings — `constants.STORAGE_KEYS` (`theme`, `hotkeys`, and the legacy `image` / `layout` the
  migration reads once), `accent`, `motion`, `notify`, `servers`, `autoConnectServers`,
  `syncToServer`, `stencilLiveSync`, `llmSettings`, `voiceSettings` (`motion` carries
  `consoleSpeed` beside `speed`), `syncLook` and, while it is on, `sharedLook`. sessionStorage:
  `stencil_llm_session_key` and `drawingApp_tabLook`, the tab's own look.
- **A tab's look.** `core/settings/tabLook.js` lists what is a look: the stored keys (`LOOK_KEYS`) and the
  drawing defaults (`DRAWING_LOOK`). Each tab reads its own from `sessionStorage` over the browser-wide
  `localStorage` values, which hold the last choice and start a new tab. With `syncLook` on the
  browser-wide values win, and `ui/bindings/lookFollow.js` wears another tab's change as its `storage`
  event lands (a preset accent comes through the tab coordinator). An adopted drawing default is never saved to
  this tab's project, and a setting outside the two lists is shared as before, whatever the switch says.
- **An LLM turn.** `ChatController.send(text)` replays history, calls `LlmClient.chat`,
  `parseOpPlan` validates the reply against the browser profile of `opRegistry.json`, and
  `executeOpPlan` maps each op 1:1 onto a facade call; variants and ask previews branch through
  `planSandbox`. On the `anthropic` wire (llm-providers §6.5) `withSessionKey` joins the
  `HeldSessionKey` to one request; without one, or over plain http off loopback, nothing is sent
  (`keyedInit` in `llm/http.js`), no LLM request follows a redirect, and upstream text echoing
  the key is dropped.
- **A pairing.** The Pairing window, its hotkey or `stencil.pair` reach the one `PairController`
  (`net/pair/controller.js`). Hosting shares the ticked projects into a `PairHostStore` (one
  version counter each for the pairing's life) and links the host's own editor to its responder over
  a loopback link, so the host's strokes and every guest's meet in the same push → 409 → merge
  path. A guest's link — a WebRTC data channel from pasted codes or the tab relay — says hello with the
  invite's secret, then
  carries `ServerConnection`'s requests and live feed as frames (`contracts/pair`). Until its
  welcome a guest's request or cancel closes the link on its first frame (`beforeHello`), and a
  request holds its stream until its response has left the send chain, so `caps.maxStreams` bounds
  what a guest can make the host queue. What guests' writes hold is charged against
  `caps.maxGuestProjects` and `caps.maxGuestBytes` (the host's own editor is not charged), and a
  write past either is the server's 507. A request times out after `timing.requestTimeoutMs` of
  silence, not of total time, so a slow answer completes; a cancelled request's late
  frames are dropped, and the host stops sending one and ends its stream with an empty FIN frame.
  Leaving closes
  every link and connection; a project's saved row never takes the pair address, so both sides keep
  plain local projects.
- **A guest's access** (pair-contract §6b). Each `PairHost` guest holds `edit` or `view`: an invite's
  (`rtc/inviteHandle.js`, read as its guest is welcomed), or the host's pick on a guest row
  (`setAccess`, which sends that guest alone an `access` event). The responder refuses a viewer's
  non-`GET` request before its route and its charge. A guest's tunnel takes the word from the welcome
  and those events; while it views the host's project `compareReadOnly()` holds and the last control
  area, `viewerGate.js`, greys every editing control with the view-only reason. Under the controls one
  predicate, `core/app/viewerLock.js`, is asked at each mutator — lines and points, undo and redo, the
  picture's turns, crop and replacement, a layout pasted, dropped or uploaded, the project's name, colour
  and notes, the settings a layout carries — and by every editing member of the console facade, which
  throws the reason: a context menu, a drop, a script and the assistant all change nothing there.
- **The shared chat's pictures** (pair-contract §6c). No picture rides an event: the host's app
  (`llm/chat/pairPictures.js`) puts each row's pictures — a user row's attachments, an assistant row's
  results — into `PairHost`'s `ChatImageStore` (`net/pair/host/chatImages.js`) once, as the row is sent,
  and the entry names them by random id. The store holds `caps.maxChatImageStore` bytes, oldest out first;
  a picture leaves with its entry and all leave when sharing stops. A guest reads each over its tunnel
  (`GET /pair/chat/images/{id}`) into a data: URL — no object URL to revoke — in entry order, a 404 an
  empty place saying the host no longer holds it; its staged pictures go as base64 with its message, judged
  by `net/pair/chat.js` on both ends, and reach the host's assistant as that turn's attachments. While a
  chat is shared `chatPersistence.hold` saves nothing, and the rows it added are never saved after.
- **A copy.** Every copy entry point (the UI, `stencil.copyProject`, the `copyProject` op) reaches
  `projectTransfer.copyProject` (`core/project/copy/`): it reads the source, names it with
  `copySuffixName`, saves it locally or on the source's server, then opens it. An incognito copy
  writes nothing and a server copy is never incognito.
- **A reply's pictures** (llm-chat §14). `llm/client.js` `chatReply` keeps the §6.6 pictures beside the
  text; the controller decodes them (`generatedPictures.js`, the `maxSide` drop and its one warning line)
  onto the turn's entry and the `ChatRow`, never into history. `ui/chat/row/replyPictures.js` draws them
  in the bubble with Open & replace and Save a copy, `chatRowMenuModel.js` adds Save as project / and open
  (a submenu of the live destinations once one is connected), and `ui/chat/row/pictureActions.js` runs
  them: the replace-image path, or `projectTransfer.savePicture` (`core/project/copy/picture.js`), a new
  project locally, on a server or on the paired host; Download picture goes out through `app.export.downloadBlob`.
  A **clip** (a GIF, MP4 or WebM, §14.6) is measured by playing it (`llm/replyClips.js`, a GIF through
  `core/export/gifFrames.js`' ImageDecoder, a video through a `<video>`; one that does not play is dropped and
  counted) and drawn by `ui/chat/row/replyClip.js`: a `<video>` or a GIF player (`ui/clip/gifPlayer.js`, a
  canvas answering the `<video>` calls), paused on its first frame, with the play/pause button, scrub bar and
  Frame field the Open-Image dialog uses too (`ui/clip/frameScrub.js`; play runs it muted and looping).
  Its buttons, saves and Download current frame take the current frame as a PNG; Download video the bytes. A
  clip lets its player and object URL go when its box is replaced or its row leaves. The Open-Image dialog —
  that dialog alone — takes a GIF as a video source on the same player (`ui/openImage/mediaPairs.js`), capturing
  the picked frame with `gifFrameFile`.
- **Copy and share.** A project row's "Copy ›" (name, links, layout, project) and "Copy image ›"
  (Current / No lines / Original) come from `ui/share/projectMenu.js`; the share button's menu and the
  name chip's from the same items. A link is the running page's URL plus one launch pair
  (`core/launch/shareLinks.js`). Nothing loads until an entry is picked: `core/project/share/read.js`
  reads that one row, `ui/share/renderProject.js` draws a closed project off-screen, and
  `ui/share/deliver.js` starts the clipboard write inside the click with a Promise-valued
  `ClipboardItem`; a click shares and a double click copies where an item has both.
- **Closing a project.** `app.closeProject(id)` leaves the tab an empty editor; the hotkey asks
  first (`confirmCloseProject`, `ui/projects/closeProject.js`), `stencil.closeProject()` does not.
- **A script.** `stencil.execScript(text)`, the script window and a dropped `.stc` call
  `runScript` (`js/console/scriptRunner.js`): one parse through `js/core/script.js`, nothing run
  on an error diagnostic, then each lowered op is one facade call. A failing op names its line;
  the edits before it stay.
- **Project files.** `js/core/project/file.js` is the pure `.stencil` (de)serializer; IO is
  `ExportService`. Each surface serializes it independently and `e2e/` proves they agree:

  ```jsonc
  { "format": "stencil-project", "version": 1, "name": "…",
    "color": "#rrggbb", "keywords": [], "source": "…", "resource": "…",   // each optional
    "blank": true, "blankColor": "#rrggbb",                                 // blank canvases only
    "image":  { "dataUrl": "data:image/png;base64,…", "ext": "png", "w": 1280, "h": 720 },
    "layout": { /* exactly buildLayoutPayload(): imageWidth, imageHeight, lines[], cropRect,
                  rotationQuarters, imageFilter, filterColor, pageSize, customPage*, formulas, mirrored,
                  imageTurn (only when tilted) */ },
    "theme":  { "mode": "dark|light", "accent": "…" } }                     // optional, opt-in
  ```

  An optional `chat` key (llm-contract §12.1) is written by the console surfaces; the browser
  keeps chats in IndexedDB and on the server's `chat` file instead.
- **Deep links.** `js/core/launch/deepLink.js` normalizes the inbound `#stencil=` fragment and
  builds the outbound `stencil://` and Telegram `?start=` links; `applyExternalLaunch`
  (`core/launch/controller.js`) loads the fragment and strips it. In the extension's modal frame
  the fragment arrives by `postMessage` from the parent (`prePaintTheme.js`, on `#stencil-await`),
  so the host page never sees it; `index.js` waits for it, bounded, before the app constructs. A `.stc` in a launch opens in
  the Script window and never runs (`core/launch/desktopLink.js` carries it on `stencil://`).
- **The launch query.** `core/launch/query.js` reads the `?key=value` pairs of the page URL and
  the same pairs in a `#` fragment into one `LaunchQuery` (`contracts/launch/launch-uri.md`; the
  vocabulary is `common/config/launchQuery.json`, the corpus
  `common/fixtures/deepLink/launchQuery.json`) in the `DrawingApp` constructor, before any
  component wires, so a picture or incognito launch keeps the projects chooser closed and a
  picture wins over `?open=`. `console/launchQuery.js` applies it after the fragment hand-off, as a
  typed console line would — every setting, connection, picture, layout and project field through
  `window.stencil`, the theme mode and an unknown server's confirm through the app's own
  collaborator — leaves the link in the URL minus its credentials (`withoutLaunchSecrets`), and
  turns each problem into one notice. A credential
  (`token`, `llm-api-key`) is honoured from the fragment only. The console's `/open <link>` applies
  the same query without touching the URL.
- **The address bar names the open project.** Every title refresh (`updateProjectTitle`) runs
  `syncProjectUrl` (`ui/projects/window/projectUrl.js`), which writes `withOpenProject`'s parts
  (`core/launch/query.js`) with `history.replaceState`: the launch pairs a project used up leave
  the query and a pairs fragment, and `project=` names the open one — a saved project by name, a
  server-only one by `<server>/projects/<id>` — or is gone once none is open. It writes nothing in
  incognito, in a frame, before the constructor reads the URL (`launchQuery` undefined), while a
  read query waits to be applied, or while a `#stencil…` hand-off waits to be read.
- **A logo show.** Every trigger reaches `activateShow` (`ui/logo/stageTrigger.js`), which runs
  the stage (`ui/logo/stage.js`) resolved from `config/logoStage.json`; a skin show toggles its
  session skin, one at a time, turning the other off first. A skin is a `SkinSpec` of painters
  (`ui/webcore/toggle.js`, `ui/aqua/toggle.js`, `ui/retrowave/toggle.js`, `ui/vice/toggle.js`, `ui/destiny/toggle.js`, `ui/creed/toggle.js`, `ui/playstencil/toggle.js`, `ui/feelstencil/toggle.js`) that `ui/skin/session.js` runs: the stamp, the
  look its word stores as the user's (`ui/skin/adopt.js`, given back by an off in the same session),
  the accent and theme watches, the favicon art and the scene (`ui/skin/scene.js`) are the session's,
  the art alone the skin's; the skin on at the last close (`ui/skin/stored.js`) is re-worn at boot. A skin's module and
  its sheets (`config/skinSheets.json`) are fetched on its first wear (`ui/skin/load.js`) and the stamp waits for them; its sheets
  stay linked but are switched on with its stamp and off with its shed, so a skin no longer worn adds nothing to a style pass;
  `prePaintTheme.js`, standing after `index.html`'s own sheets, links the stored skin's render-blocking. A row may name a `theme` and a `drawing` as well as a motion mode:
  the aqua hold needs the light face, the retrowave hold Violet, Neon, Neon drawing and the dark face, the vice hold the same on Pink
  (the browser's alone for now: the desktop skips its row, the extension has no switch for it), the destiny hold Crimson,
  Fire motion, Particles drawing and the dark face, the creed hold Blue, Water motion, Particles drawing and the light face,
  the playstencil hold White (a `customHex` row held to its motion, drawing and face too) or Blue under Transition motion,
  Transition drawing and the light face, the feelstencil hold Grass under Transition motion, Transition drawing
  and the light face, and
  a look with a `theme` switches the face too. Retrowave and vice keep their motion under `css/skin/still.css`; like every skin's, its scene fills only an empty
  editor.
- **A console command.** The Data section's console icon opens the console window
  (`ui/console/modal.js`) beside whatever is up, a double-click its compact popover: the toolbar
  offers the icon to the window's shell (`ui/modal/registry.js` `offerOpener`), as it does the
  pairing icons. A typed line goes to the `ConsoleInterpreter`, whose handler calls the facade, and the lines it answers type in through
  the reveal (`ui/console/reveal.js`, paced by the Visuals **Console text speed**). A bare
  `/upload` opens the page's own file input; `/desktop` builds the same `stencil://` link the
  Open-in window does.
- **CLI mode.** Typing the secret word, or dropping the logo on the console icon, reaches
  `enterCliMode` (`ui/cli/mode.js`): the way is cleared (every window, the chat, the logo show,
  fullscreen), the gate goes on and the stage (`ui/cli/stage.js`) covers the page with the Zig
  console's banner, status line and prompt on the app's theme. Its commands are the console's,
  plus `ls`, `ll`, `browser-tab`, `/eastereggs` and the skin words; a banner click wipes the
  next accent over it like the TUI's logo press, a 3 s hold or `/clioff` leaves. The edits made
  inside are the editor's own and stay.
- **A notice.** `notify()` (`utils/dom.js`) hands the message to the sink `notifyChannel()` names;
  a sink that cannot deliver returns false and the toasts show it.
- **Drag gestures.** A toolbar icon dragged off its spot carries its action to the release
  point (`ui/bindings/controls/toolbarDrags.js`): an opener opens its window there, a canvas
  action (rotate, flip, undo, redo, clear all, the Points / Lines checks, fit, and a row dragged out
  of an open filter or compare list, `ui/drag/listItemDrag.js`, whose ghost wears the list's opaque
  look, and the toolbar's line or point colour swatch, lit while a line can take it, a drop of a colour
  every line already wears changing nothing,
  `core/line/restyle.js`) previews while the pointer is over
  the canvas frame and applies only when released there, and a zoom drag scales with distance. The
  preview is `core/app/dragPreview.js`: a snapshot taken on entering and put back silently on
  leaving, saves and pushes held meanwhile, so a drop records one undo step and a cancel none; a
  change from outside (a peer, another tab, the watched file) takes the preview back before it lands. The
  "Preview on hover in selectors" switch (`motionPrefs` `hoverPreview`) gates only the resting
  hover preview of a list; the drag-out works either way. The header logo
  dragged onto the bare canvas previews and then applies the clean view through the controls' own
  setters; dropped on a line (on the canvas, its Lines-tab row or the selected-line bar) it gives
  that line the toolbar's style as one history step, and on a control it resets it through the
  double-click reset's default table (`ui/drag/logoTargets.js`). A colour or a thickness / point-size number dragged
  from its control (`ui/drag/value/`: the toolbar's fields and swatches, a Lines-table row's cells
  and swatches, the selected-line bar's) lands on the canvas (every line), a Lines-table title
  (every line, as that column's kind), another field, cell or swatch; the hovered target shows the
  value, the canvas previews it, a swatch whose colour changes the picture (the tint, the Blank
  fill, a selected line's) previews too, and a number is clamped to its target's range. A selector's
  value travels the same way (`ui/drag/value/selectDrag.js`): a list row, or the closed selector
  lifting its current value as a chip, lands on the canvas or on another selector of its kind (a line
  style on the toolbar's Line style or the selected-line bar's Style), a target holding it unlit. No text
  selection starts from any drag. The theme switch dragged opens a preview-only lens over a page copy in the other
  theme; the theme itself changes only on a click.
- **Single-file build.** `vite.config.js` carries its rules inline (no plugins) and links every
  skin's sheets where the pre-paint script stands;
  `tools/assertSelfContained.js` re-reads the output, and `tests/singleFileBuild.test.js`
  fails `npm test` if a loader outruns `tools/singleFilePatterns.js`.
- **Module preload.** `index.html` carries a generated `<link rel="modulepreload">` block, the
  static import graph of `js/index.js` breadth first (`tools/preloadList.js` over
  `tools/graphManifest.js`), so an HTTP/2 load requests the graph at once instead of a depth at
  a time; `tests/modulePreload.test.js` fails on a stale block, and the single-file build drops it.
- **Layered canvas.** `core/draw/stageLayers.js` behind `Renderer`: `#canvas` the picture,
  `#canvas-overlay` the lines and handles — the picture repaints only when its source or size
  changes, the overlay every frame, its marks blitted from `core/draw/marksCache.js` while every
  value they are painted from holds; an export or result repaints through
  `core/draw/restingPaint.js`.
- **Narrow windows.** Under `STACKED_MEDIA` (`utils/dom.js`; `animations/responsive.css`) the
  points panel sits beneath the canvas and the page scrolls: the frame and the panel each hold at
  least half the window (`utils/viewportMetrics.js`), the panel folds as the toolbar's rows do, its
  tabs kept and its list's height run on the slide's clock under the chevron that turns up and down
  (`foldHeight`, `ui/panel/coordFold.js`), and a picture's arrival or leave first scrolls the frame on screen (`showView`,
  `ui/motion/control/canvasSlide.js`) and then rides with the frame (`follow`, `ui/motion/genie/flight.js`),
  so the flight is seen and a toolbar re-wrapping above it moves the picture with the frame. On a screen
  with no fine pointer (`opensSoftKeyboard`) a window opens with its field unfocused, so no soft
  keyboard rises over it, and the drop hint is not shown.
- **Session override.** `setMotionOverride` (`ui/motion/motionPrefs.js`), `setIconSkin`
  (`ui/icons.js`), `setFaviconArt` (`core/settings/accents.js`), set by a skin's session
  (`ui/skin/session.js`) — read by everything, written to no store. The aqua skin paints its gel
  tokens from the chosen accent (`gelTokens` over `config/aqua.json` `tint`) and repaints them on
  every accent or theme change.
- **Gate.** `cliModeGate` (`console/shell/gate.js`), asked by every facade member that would open a
  window, move the chat, go fullscreen or change a look or motion setting (`GATED_SETTINGS`) — one
  refusal, one message, while CLI mode is on; an edit, the theme, a project switch and a connection
  pass.
- **Double-click reset.** `installDblReset` (`ui/control/reset/dblReset.js`), one capture listener on
  `document` — a control returns to its default and fires `change`; a logo drop resets through the
  same table, number and formula fields included.
- **View preview.** `previewFill` and `previewClean` on `Renderer` (`core/draw/renderer.js`) — the
  view alone paints a trial while no app field moves; a commit goes through each control's own
  setter.
- **Page copy.** `buildPageCopy` (`ui/accent/themeCopy.js`) in a shadow tree, shown by the theme
  lens (`ui/drag/themeLens.js`) — an inert still copy of the page under its own sheets; `COPY_ATTR`
  (`ui/base.js`) keeps its regions from wiring.

## Concurrency

The app runs on the page's one JS thread: handlers, timers and promise continuations interleave at
each `await`, never in parallel. Two workers run off it — the image worker
(`worker/imageWorker.js`, a module Worker with its own wasm instance, each request correlated by
id, retired for the session on its first error, after which the same raster sequence runs inline)
and the cross-tab router (`worker/projectsWorker.js`, a SharedWorker that relays pings between
tabs and touches no storage; `core/launch/tabsCoordinator.js` falls back to a BroadcastChannel
roll-call, then to one tab). What overlaps on the main thread is the async writers below: the
debounced saves and the IndexedDB and server writes they start.

| Owner | Runs on | Shares | Guard | On overflow or teardown |
|---|---|---|---|---|
| Image worker (`worker/imageTasks.js`) | a module Worker, own wasm instance | transferred bitmaps; the id → promise map | one id per request | an error rejects every pending request and retires the worker; renders run inline from then on; a message that never left drops its id and closes its transferred bitmaps |
| Cross-tab router (`projectsWorker.js` / `tabsCoordinator.js`) | SharedWorker, else BroadcastChannel | each port's active project id; `projectsChanged` pings | messages only, no storage; BYE on `pagehide`, never on a cancellable `beforeunload`, and a bfcache restore says HELLO again | a closed port leaves the tab count; a port that misses three 10 s pings (a crashed tab) is dropped and the ping timer stops with the last port; a port that said BYE is re-added by its HELLO, a dropped one by its PONG; on the BroadcastChannel every shown tab pings the same way and forgets a peer silent for three rounds, which its next PING or PONG brings back; no coordinator means one tab |
| Edit commit (`core/app/pendingCommit.js`) | main-thread timer, `DEBOUNCE.editCommitMs` trailing | the history step a wheel or key-repeat run of tilts, line turns or nudges collapses into | one timer per kind; a burst commits once | landed at once by an undo, a redo or a project switch; dropped when the picture or the project changed under it |
| Trailing project save (`Storage.saveSoon`) | main-thread timer, 400 ms trailing | the active project's keys and registry row | one timer; a burst saves once | flushed at once on a project switch, `beforeunload`, `pagehide` and a hidden `visibilitychange` |
| IndexedDB write-through mirror (`projectsBackend.js`) | IndexedDB transactions | the in-memory mirror and the stored keys | reads served from the mirror; each key's latest write outcome kept; a write settles when its transaction commits | a failed write keeps the mirror; `confirmCommit` resumes the quota ladder (a newer save supersedes it) or removes the orphaned registry row |
| Cross-tab save ping (`Storage.scheduleSyncBroadcast`) | main-thread timer, 400 ms | the `UPDATED` message | sent once the last save's commit resolves | a failed or superseded commit sends nothing |
| A peer tab's save (`core/remote/projectsWatch.js`) | main thread | the open project's stored payload; across tabs the last writer wins | deferred while a gesture runs, re-checked every 120 ms, adopted once idle | an edit the gesture committed is saved after it and wins; a project switched away is left alone |
| Co-edit layout push (`RemoteSyncController`) | main thread; the serial `#writes` promise queue | `RemoteLink.version` and the server project | 350 ms trailing debounce capped at 1.5 s; one server write at a time; a 409 merges and retries up to `MAX_TRIES` (6); a reply is dropped once the editor left the project it started on (`detach()` on a switch, and `sameLink` after every await) | never converged: reload from the server; a push landing mid-reload is deferred and runs first when the reload settles |
| Result upload (`ResultUploader`) | the same `#writes` queue | the `result` file and the link version | `COEDIT.resultIdleMs` idle, `resultMinGapMs` gap; the link adopts only the bump its own write produced | flushed on a switch or unload; cancelled when the project is deleted |
| Peer project-event pull (`reloadRemoteActive`) | main thread, outside `#writes` | the editor's lines and the link version | adopted only for a newer version than the link, not mid-stroke, and outside the 150 ms echo window of our own save (an event inside it is asked once more after it); one reload at a time; an event behind a pending push waits for it, so the push's 409 merge keeps the unpushed local line | an event mid-reload or behind a push collapses into one follow-up pass, skipped when the push merged past it and the picture is unchanged |
| Live events feed (`ServerConnection`, `net/redial.js`) | main-thread timers | the connection's status and session token | a handshake proves a token with `GET /auth/session` (one project on a server without it); a session refused mid-use moves to the expired set, and `ConnectionManager.live()` (what `requireConnection` hands out) never returns it or a reconnect's stand-in; overlapping `connect()` calls for one URL join one handshake (`ConnectionManager`); an unexpected close re-runs the handshake after 1 s, doubling to 30 s, one retry scheduled at a time | a refused credential stops the retries (`expired`), a disconnect cancels them, and a handshake still running when it lands opens no socket; the reopened feed says `feed-resumed`, and the editor re-reads its linked project as if a peer's event had arrived |
| Server writers outside the queue | `project/meta/projectMetaOps.js` (field sets), `image/settle.js` (original replace), `llm/chat/persistence.js` (the `chat` file) | the server project | a field set re-reads the version on 409, 4 attempts; the original replace then saves through the queue; the chat file is versionless and best-effort | a failure is a notice; the link moves only while it still names that project |
| Chat turn (the one `ChatController` per app) | main thread | history, attachments, the transcript log | the controller refuses a second `send` while one runs; the panel, the context menu, `stencil.prompt` and voice check `chatTurnInFlight()` first | a refused turn logs nothing and says the assistant is answering; Stop aborts the running one |
| `HeldSessionKey` (`llm/sessionKey.js`) | this tab's sessionStorage | the Anthropic key and its `expiresAt` | read at each request, its TTL checked at use | an expired record is dropped on read; it goes with the tab |
| A pairing's endpoints (`net/pair/endpoint.js`) | main-thread timers; one pump per link, a frame of each waiting lane in turn (a `request`/`response` stream each its own, everything else one) | the link and its open streams | every frame capped on arrival, a body the host does not want dropped unbuffered, all guests' unfinished requests one pool and a guest's unfinished responses capped (`caps.maxGuestBytes`), a host's backlog to one guest capped the same; a ping each `pingIntervalMs`, the link closed after `idleTimeoutMs` silent or with frames waiting and none leaving that long; a send waits while the link's buffer is over `rtc.bufferedHighBytes` | `leave()` or the link's close rejects every pending request, closes the tunnel's sockets, clears the timers and drops the connection from the manager |
| Live `.stencil` file sync (`core/remote/stencilSync.js`) | main-thread timers | the linked file | 800 ms debounced save, polled watch | a conflict prompts mine / theirs / merge |

## Rules

1. **Every mutation goes through the facade's own path.** Toolbar, hotkey, console script,
   LLM plan — all reach the same core functions and collaborators; the facade is typed in
   `stencilApi.d.ts`. A core function is imported by its caller, never forwarded through the
   app (`tests/core/app/delegates.test.js` holds the retired forwarders as an enumerated
   denylist); only the view seam and the gesture flags are installed on `DrawingApp`, over its editing base.
2. **wasm with a fallback.** Each module that calls the core keeps its JS body as the
   fallback and the two match op-for-op (`tests/wasm/wasm-parity.test.js`). A value the core
   owns is read from it, never mirrored: the fallback twin is its one JS home, and `ui/` reads
   it through the core module that names it (the page table through `core/settings/units.js`).
   No `eval` / `new Function` anywhere. A `_malloc` that answers 0 throws a `CoreHeapError`
   (`core/abi/coreMarshal.js`): the call is answered by its JS twin and the core retires to JS for
   the session, and every buffer the call already took is freed on the way out; a state handle
   takes its heap slot before its core handle, so a failed constructor leaves neither. Every load refuses a picture past `LIMITS.imageMaxSide` / `imageMaxPixels` before
   it is drawn (`core/image/decodeLimit.js`).
3. **`common/` is canonical.** A value another surface needs is a table in `common/config/`, never a
   literal in code.
4. **Ported modules stay byte-identical.** The modules `tools/twins.json` copies into
   `browser-extension/src/lib/` and `vscode-extension/src/parser/script/` are pinned in both
   directions (`browser-extension/tests/portParity.test.js`,
   `vscode-extension/tests/parserParity.test.js`). Edit here, then re-copy.
5. **Typed boundary.** Every public module has a sibling `.d.ts`, beyond the frozen
   `NO_SHAPE_YET` list in `tests/dts.test.js`. A shape file with no module
   behind it declares types only, and what a module installs on `DrawingApp` merges into the class (`AppCollaborators`).
   A declared function takes its module's parameters (`tests/dtsArity.test.js`): optional extras
   may follow them, none may be missing.
6. **An edit names what changed.** The core signals channels on `app.changes`, never a
   control; a control area follows the channels its inputs move on, and a narrow flush leaves
   every control where the full sweep would.
7. **Motion is decoration.** Every particle cloud is one canvas (`cloud.js`), never a DOM node
   per grain, and dies with its owner (`sweepDust`, `followDust`); a control in a
   folded, parked or faded-out host (`isSeen`, `utils/onScreen.js`) changes with no effect; the OS
   `prefers-reduced-motion` wins over every setting. A skin stamps `<html>`, writes no store.
   The Animation speed stretches the stylesheets' finite animations (`playbackRate`,
   `ui/motion/surface/cssSpeed.js`) and the JS timers and particle clocks (`motionMs`, `motionNow`)
   by one factor, so a flight and its teardown never part; at the default the factor is exactly 1
   and the hook is not installed.
8. **Storage split.** A project's payload, image and thumbnail live in IndexedDB, each under
   its own key, the image and thumbnail as Blobs written only when they change; the small registry
   (names, expiry) in `localStorage`, never a data URL. Chat persistence is opt-in, text only, never
   in incognito. The anthropic key is the one secret in `sessionStorage`, and
   `saveLlmSettings` cannot write it.
9. **Nothing local goes outward.** The `#stencil=` fragment never reaches a server
   (`e2e/tests/browser/fragment-privacy.spec.js`); deep links carry `{url, id, version}`, never a
   token.
10. **A child answers its parent by event.** Child → parent is a bubbling `CustomEvent`
   declared in the child's `.d.ts`; app-wide is the bus (`config/events.json`); a region
   never reaches another region's nodes by id, beyond the frozen `UI_ID_ALLOWANCE` in
   `tests/layerBoundary.test.js`.
11. **Every control is named, once.** An icon-only control's accessible name is its tooltip
   heading and a field's is the label beside it (`ui/ariaLabels.js`); only a control whose
   name is nowhere on the page writes its own `aria-label`.
12. **CLI mode is a view.** The stage never holds editor state of its own: every command runs
   through the facade, every edit is one of the editor's own steps, and leaving restores
   nothing but the page it covered. While it is on, the facade refuses what the terminal
   covers — windows, the chat, fullscreen, the look and motion settings — from the one gate.
13. **What opens, closes what it took.** A popup's `window` listeners and frame tracker go with
   its close, and a re-open while open re-wires rather than stacks them (`showMenu`); the live
   tool rows and points list the fullscreen strips borrow go home when the mode ends (`hostIn`); a
   capture's `<video>` is emptied when it settles; a worker `ImageBitmap` is closed once neither
   the frame nor the filter cache holds it, except one `now()` handed to a resting job, which the
   GC reclaims.
14. **A peer is data.** A pairing's bytes pass `frames.js`'s caps before anything parses them;
    the host answers only the routes of `contracts/pair` §6 over the projects it ticked; a code or a
    tab's message still goes through `decodeCode`; a pairing starts only from a user gesture, and its
    address never leaves the session (`isPairAddress`).
15. **On a touch screen nothing opens with the caret in a field.** A window, the chat or a dropdown
    that would focus its field on open asks `opensSoftKeyboard` first (`utils/dom.js`: no hover, a
    coarse pointer), so no soft keyboard rises over what just opened; with a mouse and keys it still
    opens ready to type into. A window passes its field as the shell's `focusOnOpen`, never focusing
    it from `onOpen` (`tests/ui/modal/openFocus.test.js`). A field the user tapped, or a rename they
    asked for, takes the caret as always.

## Tests

Every suite in `tests/` runs offline under `node --test` on the JS fallback: Node never loads
wasm. The DOM, `fetch`, the storages and speech are stubbed once in `tests/helpers/`; a test
drives the real core functions over a partial app rather than stubbing a method the app does
not own. The `wasm-parity*` suites run the JS reference and the generated `js/wasm/stencilCore.js` (and its `.wasm`)
through one script; they self-skip without it, and CI builds it.
The teardown cases count what a close must give back — the `window` listeners, the live
controls' mirrors, the sockets, the heap blocks and core handles, the closed bitmaps — over stubs
that record each one. The op-plan validator stays out of wasm: no `abi/opplanShared.inc` name is in `EXPORTED_FUNCTIONS`
or the export lists, and the built module carries no `_stencil_opplan*` export.

The console suites run the interpreter over the same partial app, so a `/command` and a
facade call are proved to land on one path, and the CLI-mode suites prove the gate refuses
exactly the listed members and that an edit made inside the stage survives leaving it.
The structural lints assert the design as ratchets: the import direction and the `window.stencil`
name, the retired pass-through calls on the app, every `.d.ts` against its module, the one script painter both
editors import (`tests/scriptPainter.test.js`), and each config table against its consumer. An edit runs only its control areas, each flush matching a full sweep. The CSS pin holds every declaration `index.html`
loads (`tests/ui/cssContracts/` the ones a re-pin may never drop, as one table over the same inventory), the markup pin the body ids of `layout()`; the fixture walkers run the shared corpora
through the real modules; `tests/net/serverCorpus.test.js` holds `ServerConnection` and its feed to the server wire corpus `common/fixtures/server/`. The pairing suites (`tests/net/pair/`) walk `common/fixtures/pair/`, run
two editors' real `RemoteSyncController`s through a loopback pairing, and drive the WebRTC body over
in-process fakes (`tests/helpers/fakeRtc.js`), counting timers, listeners and
peer connections back to baseline after `leave()`. Raw peers prove the host's guards (a request
before the welcome, a stalled outbox flooded past `maxStreams`, the guests' caps' charges), and
delayed links prove the silence timeout, a cancelled request's dropped late answer and the
host's empty FIN.
