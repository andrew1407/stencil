# Desktop app architecture

The system-wide design — the parity contract, canonical data, the layer model, the pattern vocabulary — is in the root [`ARCHITECTURE.md`](../ARCHITECTURE.md).

```mermaid
graph TD
    CORE["core/"]
    subgraph APP["desktop/ (Qt 6)"]
      MAIN["src/app/"]
      CANVAS["src/canvas/"]
      DLG["src/dialogs/"]
      LLM["src/llm/"]
      IO["src/io/"]
      NET["src/net/"]
      SUP["src/support/"]
    end
    SRV["server/"]

    MAIN --> CANVAS & DLG & LLM & IO
    CANVAS & DLG --> SUP
    LLM --> NET
    CANVAS & DLG & LLM --> CORE
    NET -.->|"REST, events feed"| SRV
    LLM -.->|"chat proxy"| SRV
```

## Layers

The core seam (`src/model/` plus the files the lint lists) → controllers → `net/`, `io/` →
`support/` → `canvas/`, `dialogs/`, `llm/` → `app/`. `tests/layerBoundary.headless.cpp` enforces
it: nothing below `app/` includes an `app/` header, `dialogs/` never includes `canvas/`, a `core/` header enters the GUI only through
`model/` beyond the frozen allowance in `layerBoundary.headless.cpp`, and no header passes `MainWindow.hpp` (or,
outside `canvas/`, `CanvasWidget.hpp`) on — a header forward-declares them, and only the units that
reach into them include them. `tests/layerRank.headless.cpp` holds the ranks themselves (no include
reaches a higher layer beyond its frozen allowance), `MainWindow.hpp`'s friend list to a ratchet that only
shrinks, and `primaryScreen()` to a fallback after the screen of the pointer or widget. The document state lives in `CanvasScene` (`core::Lines` +
`core::EditorHistory`), which `CanvasWidget` is; the controllers are the `*Controller` classes,
`StencilFileSync`, `ArrowPanner`, `RemoteSession` and the process-wide `SharedState` in `src/app/`.

## Where things go

| Path | Holds | Rule |
|---|---|---|
| `src/app/` | `main.cpp`, the controllers, and `MainWindow` (hub and state groups in `MainWindow.hpp`, its parts in `WindowParts.hpp`), a folder per feature | composition only; a new job is a part or a TU in its feature folder, and a part never reaches into another |
| `src/app/console/` | the console part: the handlers keyed by the grammar's rows (`consoleCommands*`), and `ConsoleHost`, the window's owned part that opens the console window and the CLI stage and holds the flows they call, reaching the window through its `Hooks` (`MainWindowConsole.cpp`) | a handler parses its argument and asks the host; a flow runs through the same appliers a click or a script op takes (`ChatPlanTarget`, the `.stc` runner, the actions); the table's rows and the handlers are proved to match both ways |
| `src/app/events/popover/` | `PopoverController`, the owned part behind the toolbar's compact popovers and dialog windows: the icon gestures and their event-filter stages, the Alt peek and its glide, the anchored exec, the side-by-side windows; `PopoverState` is its private state | reached only through its public API (`MainWindow::execMaybePopover` forwards to it); it holds the window as `Hooks` |
| `src/app/view/fullscreen/` | `FullscreenMode`, the owned part behind fullscreen in its two kinds: the toggle, the edge-hover reveal, the zoom hand-off, the button's gestures and menu; its state is `FullscreenController` (`app/view/`) | the window reads the mode through `parts.fullscreen.state`; it holds the window as `Hooks` (`MainWindowFullscreen.cpp`) |
| `src/app/chat/dock/` | `ChatDockHost`, the owned part behind the chat dock's placement and motion: its show and hide slide, Sliding's pour and Transition's edge picture, the float and the compact popover, moves between edges and the page gap they carry (`[chatGapless]`) | callers reach it as `parts.chatDockHost`; it holds the window as `Hooks` (`MainWindowChatDockHost.cpp`); its resize edge, the drop bands and the toast inset stay `DockChrome`'s window chrome |
| `src/app/cli/` | CLI mode: `CliStage`, the stage over the whole window painted as a cell grid, its banner and clock-hand wipe (`CliBanner`), the skins over `skins.json` and `fx.json` (`CliSkins`, `CliSkinFx`; every run in the accent paints through `CliStage::paintRun`, the Zig restyle) and the picture peek (`CliPeek`) | includes `canvas/`, `model/` and `support/`, never `app/` beyond its own folder; the stage holds the window only as `Hooks`; `QPainter` only, no transition or flight |
| `src/dialogs/console/` | `ConsoleWindow`, the non-modal console window on the modal shell with a typewriter scrollback and a prompt | the flows arrive as `Hooks`; it is never `exec()`'d, never one of `PopoverController`'s side-by-side windows, and no backdrop sits under it |
| `src/support/console/` | the console text: the reply types (`consoleReply`), the speed and reveal pace (`consolePace`, over `motion.json` `consoleSpeed` and `console/fx.json`), the `TypewriterReveal` and the `PromptLine` both consoles type into, and the line grammar and command table over `common/config/console/commands.json` (`consoleGrammar`) | QtCore-only; the pace is a session value like `motionPrefs.hpp`; the table is read once from the qrc |
| `src/canvas/` | `scene/` `CanvasScene`, the document and its paint path with no widget; `CanvasWidget`, the scene plus the pointer; `tooltip/`, the hover tip's browser table (`tipTable`) in the worn skin's look (`tipLook`) | pixel, geometry and page math come from `core/` through `model/canvasCore.hpp`; pointer tunings come from `constants.json` through `input/pointerTuning` and `scene/markMetrics`, ranges through `support/control/lineLimits`; an offscreen render uses a `CanvasScene`, never a hidden widget; the canvas never reads a file |
| `src/model/` | Qt-shaped wrappers over core types the GUI needs whole (`ScriptDoc`, `imageTurn`, `lineUnion`, `markHits`, `lineName`, `OpPlanSchema`, `canvasCore.hpp`, `pageFitCore.hpp`), `project/projectExpiry.hpp` (a record's `expiresAt` as every session and server read stores it) and `ScriptBuffer` | the core seam: `core/` headers enter through `model/`, beyond the frozen `CORE_INCLUDE_ALLOWANCE` in `tests/layerBoundary.headless.cpp`; nothing here is persisted |
| `src/dialogs/` | a folder per window, one dialog per file, plus `ScriptEditorWidget` and `ScriptMenuPanel` | every prompt and choice goes through `promptModal` / `chooseModal`, never `QInputDialog` / `QMessageBox`; the native file picker (`QFileDialog`) and the non-native `QColorDialog` inside the reveal helper are the exempt pickers; a menu-hosted panel reuses the window's widgets |
| `src/llm/` | `dock/` and `panel/` (chat surfaces), `client/` (`LlmClient`, `QtLlmTransport`, `SessionKey`), `plan/` (registry, typed plan mapping, executor) | plans validate in `core/opplan` before execution; `plan/` only maps core's result to typed actions; the executor calls the toolbar's appliers |
| reply pictures (llm-chat.md §14) | the wire's checks in `src/llm/client/replyImages.cpp` (§6.6), the decode, names and places in `src/llm/client/generatedPictures.cpp`, the bubble's pictures and buttons in `src/llm/dock/card/replyPictures.cpp` (each drawn by `replyPictureView.cpp`), a clip's playback and frame controls (§14.6: paused on its first frame until played, the play/pause `PlayButton` of `src/support/control/scrubBar.hpp` left of the bar, as in the Open Image dialog) in `replyClip.cpp`, the menu's Download and Save rows in `replyPictureRows.cpp`, the turn's collection in `src/app/chat/session/ChatSessionPictures.cpp`, what the buttons do in `src/app/setup/WindowAssemblyPictures.cpp` (the editor's replace path) and `src/app/project/copy/ProjectCopyPicture.cpp` (a new project here, on a server or on the host) | a picture is never fetched, never in the chat history, the saved chat or a shared row; a clip's buttons and save rows act on the frame on show, a PNG still, and one its player cannot read is dropped there and counted in the line; the bubble draws through the existing chat, button and menu styles, no sheet of its own; the menu panel mirrors the reply's text only |
| `src/io/` | `fileStore` (settings, projects, autosave, `.stencil`), `mediaLoader`, `mediaTypes` (suffix and header sniffers), `clip/gifFrames` (a clip's 30-a-second frame count, a GIF's timeline off its delays, a GIF read as a clip when `setGifAsVideo` asks), `clip/gifPlayback` (a GIF played on its own delays for the reply clip and the Open Image scrub) | QtCore-only serialization; `MediaLoader` decodes on the pool and answers only from the event loop |
| `src/net/` | `serverClient` (REST + `ConnectionManager`), `RequestTransport` (how its requests leave: `QnamTransport`, or a pairing's tunnel), `LiveFeed` (the read-only events subscription), `connectionStore`, `fetchGuard`, `blockedRanges`, `httpStatus` | `fetchGuard` is the one SSRF guard, a port of `cli/src/net.zig`, judging every address by `net/blockedRanges.json`; tokens never go in `QSettings` |
| `src/net/pair/` | direct pairing, a port of `browser/js/net/pair/` over `common/config/pair.json`: the wire (`PairFrames`, `PairReassembler`), links (`PairLink`, the loopback pair), `PairEndpoint`, the guest's `PairTunnel`, `PairSession`, `PairSignaling` (the radio seams), and `WindowRelay` (this machine's other windows over local sockets, the codes' same-machine courier); `host/` the host's `PairHostStore`, `PairResponder` and `PairHost`; `rtc/` the codes (`PairCodes`, unpacked by `CappedInflate`) and the WebRTC body (`RtcLink`, `RtcHandshake`, `RtcInvite`, and `RtcThreading`, mbedTLS's locks); `PairController`, `PairFollow` (following the host's editor), `PairTarget` (the host as a place for new work) and `TurnLogin` (the session's TURN login) and `PairWindows` (invites to and from the other windows) in `src/app/pair/`, `PairWindow` (the window's part that makes the controller, backs the host's store with the local projects and opens the Pairing window) in `src/app/pair/window/`, `PairChat` (the §6c entries) here and `ChatShare` (the shared chat over the window's one chat) in `src/app/chat/`, the windows in `src/dialogs/pair/` | no widget; every number and word comes from `pair.json` through `PairConfig.hpp`; libdatachannel is reached only by `rtc/`, which `cmake/StencilPairRadios.cmake` compiles into the app and its own suites alone, everything else through `PairSignaling` |
| `src/dialogs/toolbarLook/` | Visuals ▸ Top menu look ▸ Edit…: `ToolbarLookDialog` and its `ToolbarLookBoard` (clicks, rename, drags), over the layout model `src/support/toolbarLook/toolbarLayout` (the canon `common/config/toolbarLayout.json` from the qrc); `ToolbarBuilder::arrangeToolbar` (`src/app/toolbar/ToolbarBuilderArrange.cpp`) moves the tool row's widgets to the saved layout | edits a copy handed back on Save; the row moves its real widgets and parks an excluded one in a hidden holder; an untouched row is left as built |
| `src/support/` | a folder per shared concern (`theme/`, `skin/` for what every session skin shares, `webcore/`, `aqua/`, `retrowave/`, `vice/`, `destiny/`, `creed/`, `playstencil/`, `feelstencil/`, `cssShadow/` for the box- and text-shadows they paint, `focusRing/` for their `:focus-visible` outline, `sheets/` for the per-widget style sheets, `process/` for a child's environment), the session switches `motionPrefs.hpp` / `skinPrefs.hpp`, `rowWork.hpp` (the pool helpers), the platform helpers | QSS text lives here only, a caller passing `setStyleSheet` what a `support::…Sheet` returns; a platform helper is one declaration with a body per OS |
| `resources/` | `app.qrc`: per-feature `.qss` under `qss/app/`, the `qss/webcore/`, `qss/aqua/`, `qss/retrowave/`, `qss/vice/`, `qss/destiny/`, `qss/creed/`, `qss/playstencil/` and `qss/feelstencil/` overlays, the shared config JSON and the vice map (`common/samples/vice/map.jpg`) as aliases | shared tables are aliased from `common/config/`, never copied; sheet pieces load in the one order `stylesheetPieces` (`support/theme/themeStylesheet.cpp`) lists; a selector list two overlays share word for word is a `%TOKEN%` of `support/sheets/skinSelectors.hpp` |
| `packaging/` | plist template, `.desktop`, mime xml, `mkicon.cpp` | nothing binary committed; every icon is rasterised from `common/icons/favicon.svg` |
| `cmake/` | `StencilSources` and `StencilTests` (indexes over per-area parts), `StencilPackaging`, `StencilDeploy` | source lists live here, not in `CMakeLists.txt` (the entry point too, `STENCIL_APP_MAIN`); a source or suite joins its area's part |
| `tests/` | headless suites per concern, `MainWindow.<area>.gui.cpp` and the layer lint | every suite reports its own failures |

## Entities

```mermaid
classDiagram
    ChatSessionController : +bool planRunning
    CanvasScene : +Lines lines
    CanvasScene : +EditorHistory history
    CanvasWidget : +CanvasGesture gesture
    Project : +ProjectMeta meta
    RemoteLink : +qint64 version
    SessionKey : +QDateTime expiry
    ScriptDoc <.. ScriptBuffer : parsed from
    MainWindow *-- CanvasWidget : canvas
    CanvasScene <|-- CanvasWidget : the scene plus the pointer
    SharedState o-- Project : projects
    SharedState *-- Settings : settings
    MainWindow --> SharedState : projectList, settings
    MainWindow *-- Settings : its applied copy
    MainWindow --> Session : autosaves
    MainWindow --> LaunchOptions : applyLaunchOptions
    MainWindow *-- WindowParts : parts
    MainWindow *-- ProjectHost : projectHost
    ProjectHost --> ProjectWindow : reaches the window through
    WindowParts *-- ConsoleHost : console
    ConsoleHost o-- CliStage : stage, on the first entry
    ConsoleHost o-- ConsoleWindow : window, on the first open
    CliStage ..> CommandSpec : resolves its words through
    WindowParts --> MainWindow : each part holds its Hooks, the dispatcher and assembler the window
    MainWindow *-- RemoteSession : remote.session
    RemoteSession *-- ConnectionManager : connections
    RemoteSession *-- RemoteLink : link
    MainWindow *-- ChatSessionController : chatSession
    MainWindow *-- ProjectTitleController : projectTitle
    ChatSessionController o-- ChatMessage : chatHistory
    ChatSessionController ..> SessionKey : read per request
    ConnectionManager *-- ServerClient : clients
    ServerClient *-- RequestTransport : transport
    RequestTransport <|.. QnamTransport : http(s)
    PairTunnel ..> RequestTransport : builds the body a paired client sends by
    MainWindow *-- PairController : pairing
    PairController o-- PairSession : current
    PairLink <|-- RtcLink : WebRTC
    PairController ..> PairSignaling : invites, answers
    PairController *-- PairFollow : leads or follows
    PairSession *-- PairHost : as host
    PairSession *-- PairTunnel : its own or a guest's
    PairHost --> PairHostStore : answers from
    ServerClient --> ServerProject : lists, gets
    Project --> ProjectFileData : bundles as .stencil
    ChatMessage --> OpPlan : reply parses to
    OpPlan *-- Action : actions, variants
    Action ..> PlanAwait : an op that waits on I/O
```

| Entity | What it is | Owned by / lifetime | Relates to |
|---|---|---|---|
| `MainWindow` | The editor window and mediator: settings, the canvas, the docks and the parts | `main.cpp`, one per window | Everything, through signals, `Hooks` and its parts |
| `ProjectHost` | The project a window holds — the store, the shared project list, the active id, the document source, incognito — and the flows that change it (`ProjectFlows`, `ProjectCopy`) | `MainWindow::projectHost`, window lifetime | The window only through `ProjectWindow`, the seam `MainWindow::projectSeam` binds; another window through `MainWindow::projects()` |
| `WindowParts` | The parts the window is composed of, one job each: builders, dispatchers and feature parts | `MainWindow::parts`, window lifetime | Every part but the two dispatchers through the `Hooks` its `MainWindow::*Seam()` builds (`PartSeams`): the owned parts (`HoverTip`, `ExportMenus`, `StyleControls`, `ChatAppliers`, `SettingsDialogs`, `ScriptHost`, `DocumentPersistence`, `PopoverController`, `ConsoleHost`, `FullscreenMode`, `ChatDockHost`, `CanvasContextMenu`, `DockChrome`, `SourceOpener`, `ThemePainter`, `EditorView`, `PairWindow`, `ActionGate`) and the builders (`ActionsBuilder`, `MenuBuilder`, `ToolbarBuilder`, seams in `app/actions/MainWindowBuilders.cpp`); `WindowAssembly` and `WindowEvents` hold the window by reference as its named friends |
| `ChatSessionController` | One assistant conversation across dock and menu panel: the turn, history and attachments, the `planRunning` gate | `MainWindow::chatSession`, window lifetime | `ChatDock`, `ChatMenuPanel`, `LlmClient`; the window through `Hooks` |
| `ProjectTitleController` | The project's name as the window wears it: title, name field, chips, rename in place | `MainWindow::projectTitle`, window lifetime | `ProjectNameBar`, `WindowActions`, `RemoteSession`; the window through `Hooks` |
| `CanvasScene` | The document and its paint path, no widget: pixels, `core::Lines`, the `core::EditorHistory` of `EditorMemento`s, crop, rotation, image turn, look, filter, and a picture generation every replacement bumps | Base of `CanvasWidget`; alone, owned by a plan sandbox, a thumbnail batch or a co-edit result render | `LiveMarks`, `sceneChanged` |
| `CanvasWidget` | The scene plus the pointer: selection, hover, the one `CanvasGesture`, zoom | `MainWindow`, window lifetime | Every edit applier, `SelectionPanel`, `ChatPlanTarget` |
| `SharedState` | The project registry and the `Settings` every window of the process reads | Process-wide; loaded by the first window, written only through it | `fileStore`; every `MainWindow` saves through it and hears `changed` |
| `Settings` | Persisted preferences and default visuals (`support/theme/defaultVisuals`) plus desktop-only keys | `SharedState::settings`; each window applies its own copy and saves through it | `LlmSettings` derives from its `llm*` fields |
| `Session` | The autosaved in-progress drawing | Written by `SessionController`'s debounce, read once at boot | `CanvasWidget`, `activeProjectId` |
| `Project` | One saved local project: `core::ProjectMeta` plus layout, crop, chat and view | `SharedState::projects`, the one registry every window's `projectList` is, persisted by `SharedState::saveProjects` | `core::ProjectsStore`; `ProjectFileData` for export |
| `ProjectFileData` | The portable `.stencil` document (image bytes, layout, metadata, theme, optional chat) | Transient: built by `buildStencilBytes`, parsed by `openProjectFile` | `Project`, the linked file watcher |
| `ScriptDoc` | One parsed `.stc`: tokens, diagnostics, the lowered op stream, and op resolvers to a `core::CropRect` or `core::Line` | The `ScriptEditorWidget` that parsed it, rebuilt per keystroke | `ScriptHighlighter`; `scriptRun` drives `PlanTarget` from its ops |
| `ScriptBuffer` | The one `.stc` both script hosts edit, and whether a link delivered it (until the user changes it) | Process-wide; never persisted | `ScriptEditorWidget`, `ScriptHost`'s run rules |
| `LaunchOptions` | Parsed argv or a `stencil://` link | `main.cpp`, consumed once by `applyLaunchOptions` | `MediaLoader`, `openServerLaunch` |
| `ConnectionManager` | The live `ServerClient`s and the bases the user disconnected; `changed()` persists the live ones plus every saved one not forgotten | `RemoteSession`, created on first use (`ensureConnections`) | `connectionStore`, `RemoteSession` |
| `ServerClient` | One REST connection: base, bearer token, credential kind, status, and the `RequestTransport` its requests leave by | `ConnectionManager::clients`; a pairing's is built over its tunnel and adopted (`ConnectionManager::adopt`) | `ServerProject`, `LiveFeed`, `TransportFeed` |
| `PairSession` | One pairing: as host the store, the host and the own guest's tunnel; as guest the tunnel; either way one connection under the pair address `https://<linkId>.pair.invalid` | `PairController::current`, one at a time; `leave()` deletes everything it took | `ConnectionManager`, `PairHost`, `PairTunnel` |
| `PairHost` | The host's end: each joining link's hello judged by its invite's secret, requests answered by `PairResponder`, store events fanned out to every guest, and one guest's link ended alone by its id (`remove`, `bye removed`; never the own guest) | `PairSession`, hosting lifetime; it owns each link it took until that link ends | `PairHostStore`, `PairEndpoint` |
| `PairHostStore` | The shared projects as server records, one version counter each for the pairing's life; every accepted write handed to the `PairBacking` hooks | `PairSession`, hosting lifetime | `PairResponder`; the window's local store through the backing |
| `PairTunnel` | A guest's end: the hello, `ServerClient`'s requests as request/response streams, the host's events as `TransportFeed::projectUpdated` | `PairSession`; a `ServerClient`'s transport holds it weakly | `PairEndpoint`, `RemoteSyncController` (follows its feed) |
| `PairFollow` | Following (contract §6a): as host the focus sent for what the editor shows, sharing it first; as guest the host's focus opened, the first one asked when the editor holds work, a focus heard while joining held until joined | `PairController`, the controller's lifetime; reset when a pairing ends | `PairSession` (`focus`, `focused`); the window through the controller's `Hooks` |
| `PairController` | The window's pairing: one session at a time, the ticked projects shared (the open one relinked through the host's own responder, and back to its local record on leaving), invites by code (several open at once by id, invites and guests together under `caps.maxGuests`, each spent once its answer decodes and withdrawn after `timing.inviteTtlMs`; each guest keeps its own verification code), joining, leaving back to local projects; as host each project the editor moves to relinked when shared and the guests led there through its `PairFollow` | `MainWindow::pairing`, built by `PairWindow::setup` (`app/pair/window/`, the part whose `Hooks` it reads) from `WindowAssembly::setupSyncControllers`; not one of `WindowParts` | `PairSession`, `PairSignaling`; the window only through `Hooks`; `PairDialog` |
| `RtcLink` | One ordered, reliable libdatachannel data channel labelled `rtc.channelLabel` as a `PairLink`, opened by an `RtcHandshake` (the whole SDP after ICE gathering, no trickle) | The session that took it; closing drops its callbacks, then the channel and the connection | `RtcInvite` (the codes and the verification code) |
| `ServerProject` | A server project record, mirroring `server/internal/protocol` `ProjectRecord` | Transient reply value stamped with `serverUrl` | `RemoteLink`, `ProjectsDialog` rows |
| `RemoteLink` | The server project (address, id, version) bound to the open editor | `RemoteSession::link`, bound on open, unbound on close | `RemoteSyncController` pushes and polls it |
| `ChatMessage` | One chat turn with its images, replayed in full each call | `ChatSessionController::chatHistory`, cleared with the conversation | `LlmClient::chat`, `fileStore::buildChatDoc` |
| `SessionKey` | The user's Anthropic API key (`llm-providers.md` §5), expiring `sessionKey.ttlMinutes` after entry, over a `SessionLease` (`support/session/`: the TTL, one timer, the clock re-read before each use) | Process-wide; `forget()`, the TTL or quitting wipes it; never persisted | `LlmSettingsForm` sets and forgets it; the chat reads it per request |
| `TurnLogin` | The TURN relay's address, username and password as one record (`contracts/pair/pair-contract.md` §8), expiring `turn.sessionTtlMinutes` after entry, over a `SessionLease` | Process-wide (`src/app/pair/`); `forget()`, the TTL or quitting wipes it; never persisted, never in a code | `PairAdvancedTab` holds and forgets it; `PairController::ice()` reads it per invite and answer |
| `WindowRelay` | This window's place on the machine's relay (`contracts/pair/pair-contract.md` §8): a `QLocalServer` named in `stateDir()/pairWindows`, the roll call it answers and the offers made to it, and the invites it sends, each settled once. On Windows (`WindowRelayWin.cpp`, built there alone) a pipe name is no file in that folder: the listening end takes the name's first instance under a user-only DACL before Qt joins it (Qt's own instances carry `UserAccessOption`'s user-only DACL), and the dialling end checks the listener's process token user (`GetNamedPipeServerProcessId`) against its own, so another user's listener is left out of the roll call and an invite to it ends as gone, logged once; elsewhere both are plain (`listenFirst` is the listen, `listenerIsOwn` true) | `PairWindows`, from `signaling().windows` (installed by `main.cpp` alone, so no suite lists the windows of another); closing takes its name back | `PairWindows`; `PairWindowsSection` (the Host page's Other Stencil windows) through its hooks |
| `OpPlan` | A registry-validated assistant reply typed from `core/opplan`'s result; `contracts/llm/llm-contract.md` is canonical | Transient, `parseOpPlan` to the end of its run | `Action`, `Variant`, `AskCard`, `ExecResult` |
| `Action` | One op of a plan, a tagged union on `OpKind` | Inside `OpPlan` | `PlanTarget` appliers |
| `PlanAwait` | One plan or `.stc` op waiting on I/O; it settles once (answer, timeout or close) and resumes the run | A child of `MainWindow`, tracked by `PopoverController` while unsettled | `PlanTarget`'s `…Then` ops, the close guard |
| `CommandSpec` | One row of `commands.json` the desktop carries: name, aliases, argument hint, help, section, whether it answers only in CLI mode (`support/console/consoleGrammar.hpp`) | Read once from the qrc; the handler table is keyed by its name | `ConsoleHost`'s flows through `consoleHandlers()` |
| `CliStage` | CLI mode's stage: the Zig console over the whole window as a cell grid — banner, status line, scrollback, prompt — with the skin it wears and the wipe in flight (`app/cli/CliStage.hpp`) | `ConsoleHost::stage`, built on the first entry, a child of the window | The window through `Hooks`; `TypewriterReveal`, `PromptLine`, `CliSkinFx`, `CliPeek` |

## Patterns

| Pattern | Where | Notes |
|---|---|---|
| Facade over core | `CanvasScene` over `core::EditorHistory`, crop and filter; `CanvasWidget` and `HoverTip` over `lineChain`, `holdDraw`, `hitTest`, `pageMetrics`; `PlanTarget` over the same appliers | Toolbar, hotkeys, plans and scripts mutate through one set of appliers |
| Pure fabrication + hook | `CanvasScene`, whose `sceneChanged()` the widget overrides to repaint | Thumbnails, plan sandboxes and co-edit results render the same paint path without a widget; a `renderCopy` renders off the GUI thread |
| State | `CanvasGesture` (`input/gesture.hpp`), `GestureRoutes` (`input/gestureRoutes`) | One gesture at a time; a move or release is looked up by gesture in one table, never a chain |
| Mediator | `MainWindow` | Wires canvas, chat, selection panel, remote session and controllers; a controller and a part reach it only through their `Hooks`, the assembler and the event dispatcher through friendship |
| Parts and dispatchers | `WindowParts`; the builders (`ToolbarBuilder`, `MenuBuilder`, `ActionsBuilder`) and dispatchers (`WindowAssembly`, `WindowEvents`), and `ChatPlanTarget` | A part reaches the window's privates only through its `Hooks`; one that still opens a window, makes a `ChatPlanTarget` or reads `MainWindow::tr` holds the window's public face as `MainWindow&` and includes `MainWindow.hpp`, the rest a `QMainWindow`; a part that drives another names it in its `Hooks` (a typed pointer, as `CanvasContextMenu` its `EditorView`), a flow spanning two goes through a window method; only the dispatchers are `friend`s, and a `ChatPlanTarget` made from a window takes its public `planTargetSeam()` |
| Memento | `core::EditorHistory` in `CanvasScene`; `PlanTarget::stepHistory` | A stroke, crop, turn or committed filter pushes an `EditorMemento`; a preview or no-op pushes none; a restore rebuilds from the original only when crop or turn differ |
| Strategy | `LlmClient`'s per-wire `chat*` keyed by `providers.json` `wire`; `CanvasScene::setImageFilter` modes; `MotionMode` → `ParticleStyle` and its menu glyph (`support/icon/motionIcons.cpp` rows, a `GlyphSet` the page-fit glyphs in `support/icon/pageFit/` reuse); `NotificationSink` by `Settings.notifyChannel` | Table lookup, no growing `if` chain; a sink that cannot deliver falls back to the toasts |
| Observer | Qt signals (`CanvasWidget::changed`, `LiveFeed::projectUpdated`, `MediaLoader::loaded`, …) | Async completions run on the GUI thread, bound to an owning context — a pool job's `QFutureWatcher` is a child of its `ctx`, a reply dies with its `QNetworkAccessManager` — so a completion never outlives its owner; a `QPointer` guards only a callback that crosses to another object |
| Repository | `fileStore`, `connectionStore`, `core::ProjectsStore` | Callers see typed structs, never JSON or paths |
| Chain of Responsibility | `fetchGuard::checkAsync` → `request` → `get` | The one guard on every untrusted `http(s)` fetch: blocked hosts, resolution (a name that resolves to nothing is refused), no redirects, byte cap |
| Adapter | `LlmTransport` → `QtLlmTransport` or a test mock; `fetchGuard::Resolver` → `QHostInfo` or a suite's stub; `PlanTarget` → `ChatPlanTarget` (live editor) / `CanvasPlanTarget` (offscreen sandbox); `RequestTransport` → `QnamTransport` / a `PairTunnel`'s body; `PairLink` → the loopback pair, `RtcLink`; `PairSignaling` → the WebRTC factories `main.cpp` installs, or a suite's fake | One seam per boundary, so the tests run offline; a paired `ServerClient` cannot tell its tunnel from http |
| Debounced write | `SessionController`, `RemoteSyncController`, `io/deferredWrite`, `StencilFileSync` | Gates (`incognito`, `remoteUnsynced`) are checked at fire time |
| Guarded write loop | `ServerClient::runGuardedWriteAsync`, `RemoteSession::putVersionGuardedAsync` | Version echoed on PUT; a layout push takes 6 tries, each 409 re-reading and merging (`model::unionLines` over `core::mergeLines`); a meta PUT takes 4, re-reading the version without a merge |
| Continuation | `executePlanThen`, `runScriptThen` (`app/scriptRun.cpp`) over `PlanTarget`'s `…Then` ops; `PlanAwait` | An op waiting on I/O suspends the run and its answer resumes it at the next op; a window torn down mid-await takes the plan with it |
| Command table | `consoleHandlers()` keyed by `CommandSpec::name` (`app/console/consoleCommands`), resolved by `resolveConsoleCommand` over aliases | A row and its handler are proved to match both ways; a `cliMode` row answers only inside CLI mode; an unknown word is one error line |

## Design

- **Boot.** `main.cpp` builds `StencilApplication` (holding macOS open events until a window
  registers) and parses `LaunchOptions` before any window, so bad arguments exit cleanly.
  The first `MainWindow(restoreLast)` loads `SharedState` (the registry and `Settings`); a sibling
  window shares it, re-applies a setting another window saves (keeping its own picture filter,
  layout and, unless `syncVisuals` is on, look) and repaints an open Projects window on another's registry write. The window restores
  the `Session` unless incognito and queues `autoConnectServers`; session writes stay off until
  the restored picture lands. After `show()`, `applyLaunchOptions` applies the theme, then one
  source by priority: `--project`, a `stencil://` reference, `--src`, a positional file. The app
  quits when the last window completes its close (`SiblingWindows`), never under a held one; exit
  flushes `deferredWrite`.
- **A canvas press.** `CanvasWidget::mousePressEvent` resolves one gesture by precedence and edits
  in image space through core geometry. It hits only what the scene draws (`model/markHits`), so
  never a line the Lines tab's eye hid, which keeps its index and its row but is never painted;
  `commitHistory` pushes the memento, and `MainWindow::onCanvasChanged` refreshes the actions and
  `SelectionPanel` and schedules the session, remote and `.stencil` autosaves.
- **The image tilt.** The shown picture is `tilt(crop(quarters(mirror(original))))`: the
  `core::Turn` on `CanvasScene` is applied last by `model::tilt` (`core::turnImageRGBA`, the crop's
  size kept, what it uncovers transparent, the rows in bands across threads) in
  `rebuildCroppedFromOriginal`, so every paint, export and render copy carries it; the crop before
  the turn is kept as `untilted`. `CanvasScene::tiltImage` (`scene/sceneTurns.cpp`) runs
  `core::turnEdit` over the lines and the turn, stopped at the edge, and re-turns `untilted` alone, as one step; a quarter turn and a flip carry it
  through `turnQuarter` / `turnMirror`, a crop keeps it, and the memento, layout (`imageTurn`, absent
  when untilted, read through `io/fileStoreIo.hpp`), session, project and co-edit layouts hold it.
  The `tilt` op, the `.stc` `@tilt`, `/tilt` and Ctrl+Alt+wheel / Alt+T+←/→ with no line selected
  (3° a step, a run one step through the edit-commit debounce) all reach it. `@rotate-line` and
  `/rotate-line` turn one line alone about any point (`model::rotateLineOf`), committed as one step.
- **Running a script.** `ScriptDialog` and `ScriptMenuPanel` host a `ScriptEditorWidget` over the
  one `ScriptBuffer`; each keystroke re-parses through `ScriptDoc`, and diagnostics are reported
  only on Run. `ScriptHost::openScript` drives `runScriptThen` over a `ChatPlanTarget`, so a
  scripted and a clicked edit take one path, and holds `planRunning` for the run: a Run, a chat
  Send or a reload waits while a plan or another script holds the canvas. Each script edit leaves a checkpoint
  (`PlanTarget::captureEdit`), so the lowerer's `undo N` never unwinds the user's own history. A
  script with any error runs nothing; a failure part-way keeps the applied edits and names the
  line. A `.stc` dropped on the open editor fills it; elsewhere, or opened from the OS, it runs.
- **A linked script.** A `stencil://` link may carry `script=` (at most `LAUNCH.scriptMaxChars`);
  `ScriptHost::adoptLinkedScript` fills the Script window once the linked picture lands, marking
  the buffer as the link's; a Run of it opens web images only, until the user changes the text. A
  link never runs a script.
- **A launch link.** `app/open/launchUri.cpp` reads a `stencil://open?…` link or the browser app's
  URL (`?key=value` pairs, and the same pairs after `#`) into one `LaunchUri`, with the words of
  `common/config/launchQuery.json` through the qrc and the corpus
  `common/fixtures/deepLink/launchQuery.json` (`contracts/launch/launch-uri.md`);
  `adoptLaunchUri` (`launchOptions.cpp`) takes the desktop's subset onto `LaunchOptions` — the server
  reference or project locator, the source and frame, the layout, incognito, the script, the theme
  mode and the `connect=` servers — and `parseStencilUrl` is that read. A credential is honoured
  from the fragment only. `applyLaunchOptions` dials each connection first
  (`ProjectFlows::connectLaunch`, asking before an origin no saved row names), then opens; the
  console's `/open <link>` adopts the same subset and applies it the same way.
- **A modal.** Every open-image dialog flies from and back to anchors in
  `support/modal/imageAnchor.hpp`, landing by outcome (`FlightAnchors::closeRectFor`). Every modal
  but the compact popover sits over `support/modal/ModalBackdrop`; `motionReduced()` drops the
  flight, and a closing one's native window is held on screen a few frames until its flight shows
  (`support/display/macWindowsMac.mm`, which also tags every window sRGB on macOS). A modal is parented to the window it covers, centred on it or placed by a
  `support::DialogLanding`, and eased in height (`support/easeWindowHeight.hpp`). It blocks the
  whole app, except one that plays video (`support::PLAYS_VIDEO_PROPERTY`), which blocks only its
  window because macOS's application-modal session starves Qt's video output; it is shown before
  its transient parent is set, or macOS would make it a sheet pinned to the window's top edge. An outside press
  dismisses it (on macOS, an application-modal one through a transparent `Qt::Tool` child).
  The Keyboard Shortcuts and Controls & Shortcuts Info lists end with `addModalAbout`'s row
  (`support/modal/about/footer.cpp`), the scrolling column's last item under a stretch: the
  CMake project version, the ecosystem from `common/config/about.json`, and its repository as a
  `source code` link with a copy button, each part eliding to its column.
- **A notice.** Every notice reaches, through `Notifications`, the sink `notifyChannel` names:
  `ToastStack` or `SystemNotifier` (a macOS banner for a signed app, elsewhere a tray message). A
  sink that cannot deliver returns false and the toasts show it.
- **The menu bar.** `Settings.nativeMenuBar` places it, set from the Visual settings' Menu bar
  row or **View ▸ Use System Menu Bar** through `applySettings`, which every sibling window
  re-runs; `MenuBuilder::placeMenuBar` keeps the View check in step and moves the bar live with
  `QMenuBar::setNativeMenuBar`, re-arming each menu's reveal, before the theme pass retints the
  icons for it. A Linux bar exported over DBus moves only on a relaunch, which the window that
  made the change offers; `SiblingWindows::relaunch` closes every window and `main` starts the
  same binary once the app has quit and flushed. Windows has no system bar, so neither door shows there.
- **A picture load.** Every picture decodes on the pool, and what follows runs in its completion;
  an overtaken load hears false and the old picture stays up. Bytes `MediaLoader` cannot decode
  reach the video decoder only when their header names no still image. A remote source, a clip
  included, is downloaded through `fetchGuard::get` and the player reads its bytes from memory,
  so the media backend never resolves or dials a URL; an inline `data:` picture takes the decode cap too.
- **The selection panel.** Points table and lines list edit their line through the toolbar's
  appliers, one undo step each, and own their delete keys through `ShortcutOverride`. A removal,
  clear, new picture or new layout leaves no stale index in the selection; a turn, flip, undo or
  redo keeps it on the lines that still exist. The lines list rebuilds only a row whose look or
  point count changed; past `LAZY_ROWS` either table holds a row's widgets (chips, bin, eye) only
  while it is on screen or within `LAZY_MARGIN` of it, made as it scrolls in and dropped as it
  scrolls well out, and a shorter one every row's.
- **Open and save `.stencil`.** `openProjectFile` reads, parses and decodes on the pool, fills the
  canvas, creates a local `Project` and links the file. The save writes
  `fileStore::buildProjectFile` over the untouched source bytes (or a PNG re-encode) and links the
  file. `StencilFileSync` owns the link, baseline, watcher and debounced auto-save; an external
  change returns through `applyStencilExternal`, merged or taken whole after a three-way choice.
- **Make a copy.** Every entry point (`dialogs/projects/copy/`), the `copyProject` op included,
  runs `ProjectCopy::run` (`app/project/copy/`): it reads the source (live editor, stored row or
  server row), names it with core `ProjectsStore::copySuffixName`, writes a local row or a new
  project on the source's server, and opens it here, in a new window, or unsaved in incognito.
- **Copy to the clipboard.** A projects row's "Copy entries ›" (name, `stencil://` links, layout, project)
  and "Copy image ›" (Current / No lines / Original) are built by `support/share/shareRows.hpp`;
  the dialog makes the name and links (`deepLink::projectShareLinks`) and signals
  `clipboardRequested`, and `ProjectCopy::copyToClipboard` reads that one row only then — the open
  editor renders from its canvas, any other row into a fresh `CanvasScene`. The name chip's
  right-click lists the open project's name and links the same way.
- **Closing a project.** The Close Project action and a drop on the Projects window's Close run
  `ProjectFlows::closeActiveProject`: the held project is saved, leaves an empty editor and stays
  in Projects.
- **Server connect and project fetch.** Each `ServerClient` speaks REST with a bearer token under
  `constants.json` `NETWORK.fetchTimeoutMs`, follows no redirect and reads no reply past
  `fetchGuard::maxFetchBytes()` (constants.json `NETWORK`); a base never keeps `user:pass@`. A saved server this window cannot reach keeps
  its row and token; only one the user disconnects is dropped. `listProjectsAsync` walks the `nextCursor` pages,
  failing on a repeated cursor or past `maxListPages()`. `openServerProject` chains the record,
  the original, a pool decode and `RemoteLink::bind`. A peer's edit with an equal `originalHash`
  lands in place as one undo step (`CanvasScene::commitLayout`); only a changed original is a full
  reload. Writes go through `RemoteSession::putVersionGuardedAsync`; `RemoteSyncController`
  debounces pushes, polls while linked and subscribes `LiveFeed` (raw TCP NDJSON). A reload holds
  `RemoteState::reloading` from its first request to its landing: no push, poll or second silent
  reload starts meanwhile, and lines drawn during it are union-merged into what lands, then
  pushed. One push runs at a time, owning `RemoteState::pushing` by `pushSeq`; the next waits on
  the timer. A push marks the baked `result` stale; a `renderCopy` is rendered on the pool and uploaded once edits idle,
  throttled by `COEDIT.resultMinGapMs`. A push carries the id and name of the link it started on.
  A re-read after our own write — a push, a rename, a colour or a meta edit — adopts only our own
  version bump, and only on the link it started on, so a peer's edit in between still reloads and
  a project opened meanwhile is left alone.
- **Direct pairing.** A host's `PairSession` shares entries into a `PairHostStore`, starts a
  `PairHost`, and links its own editor to it through a loopback pair: the own guest's
  `PairTunnel` carries an ordinary `ServerClient` (empty credential, so it mints a link-scoped
  token), adopted into the window's `ConnectionManager` under the pair address. A joining link is
  added with the invite's secret, compared in constant time, or judged by the user's answer by
  name; a guest's `PairSession::join` sends the hello, then handshakes and adopts its client the
  same way. Both editors then save through the same guarded PUT, so a host stroke and a guest
  stroke meet in the responder's version guard (a 409, then the merge). `RemoteSyncController`
  follows a connection's `TransportFeed` instead of dialling `LiveFeed`, with the poll slowed as
  for a live feed. Frames are the contract's (`contracts/pair/pair-contract.md`): a 10-byte
  header, every cap checked as bytes arrive, any violation a `bye` with its close code. The codes
  are `qCompress`'s layout in base64url behind a prefix, read back by `CappedInflate`, which
  stops at `code.maxJsonBytes` while it unpacks (`qUncompress` grows to what the stream says);
  the verification code is SHA-256 over the two sorted DTLS fingerprints. A guest's request or
  cancel before its welcome closes the link on its first frame (`beforeHello`), and a request
  holds its stream until the response's last frame leaves the outbox, so `caps.maxStreams` bounds
  what a guest can queue. `PairHostStore` charges what guests' writes hold against
  `caps.maxGuestProjects` and `caps.maxGuestBytes` (never the host's own editor), a write past either
  answered with the server's 507. A request times out after `timing.requestTimeoutMs` of silence,
  so a slow answer completes; a cancelled request's late frames are dropped, and the host
  stops sending one and ends its stream with an empty FIN frame. Every accepted write lands in the shared project's local record, the
  open one's included; when the pairing ends or the window closes, the editor's shared project
  becomes that local project again at the last accepted state. Over WebRTC the host's `RtcInvite` gathers its offer (plain host
  candidates; a STUN address and a TURN relay only when the user gave them, the relay as
  `rtc::IceServer`'s structured UDP entry so its login never sits in a URL, and a code carries the
  relay's `typ relay` candidate, never the login), the guest's `RtcAnswer` answers it, and
  the host's Let in applies the answer; a peer's `.local` candidate is resolved by the system
  resolver.
- **Following and ownership.** Every `refreshActions` tells the host's `PairController` what the
  editor shows (the pair link's id, else the open local project); a move relinks a shared project
  and, with *Guests follow my editor* on (`stateDir()/pairFollow.json`, read once and written through), `PairFollow` shares an
  unshared one and `PairHost::focus` sends `{type: "focus", projectId, name}` to each guest but the
  own, and to each later one after its welcome. A guest's `PairTunnel` checks the event with
  `focusOf` and raises it apart from the live feed; `PairFollow` follows it from the event loop. The
  responder refuses a guest's `original` over a picture and a guest's video delete (403). While
  joined, `PairTarget` names the host in the Save to picker, keeps pair addresses out of server
  pickers, turns Replace image off over the host's project, and has a new image, blank, paste or
  drop ask between the host and this device unless the picker chose. On a guest every load over the
  open project (`loadOverCurrent`, `freshEditorIn`, a Replace) first leaves a host's project for a
  fresh local editor, and `moveServerProjectToLocal` copies a host's project instead of moving it.
  The Projects window takes `pairTarget::projectsPair`: a host skips its own pair address's listing,
  a guest's host rows are drawn paired (`PAIRED_ROLE`: two gold lines, `Host · name`), and a local
  project a Save to host linked (`PairLinks`, in memory for the pairing only) gives way to its host
  row. When a guest's pairing ends, `PairLinks::guestEnd` decides before the links clear: an editor
  on the host's work loses its pair link and clears as a null focus does, and the guest's own Save to
  host takes the canvas back, unlinked. A follow or an open of the host's project reads it from the
  host and makes no local project, so a desktop guest has no stand-in to delete. A copy of a host's project was never linked and stays; the host keeps
  everything. The host's backing files a guest's new project and its picture as local ones and adopts a
  peer's name, colour, description and keywords; a host's own meta edit reaches the guests through
  `PairController::localMetaChanged`. A guest's blank recolour is refused. A
  paste, a blank or a blank recolour over an open server-linked project (the host's own included)
  replaces its picture in place: `SourceOpener::replaceServerOriginal` holds the reloads as a push
  does, uploads the picture, notes its hash as the one the canvas holds, then puts the blank's fill, so
  no echo reloads the old picture. A local project leaving the host (`ProjectFlows::unshareLocal`, on
  every erase path) is unshared, its `deleted` sent to every guest; a guest's `PairSession::dropped`
  reaches the window through `PairController`'s `hostDropped`, and `PairLinks::drop` decides as
  `guestEnd` does, for that one project, while the pairing goes on.
- **A guest's access** (pair-contract §6b). `PairHost::LinkOptions::access` is read as the guest is
  welcomed (an invite card's pick, kept in `PairController`'s `Invite`), `PairHost::setAccess` sends
  that guest alone an `access` event, and `respond` refuses a viewer's non-`GET` request before its
  route and its charge. A guest's `PairTunnel` takes the word from the welcome and those events;
  while it views the host's project `refreshActions` sets the canvas's `setViewOnly` and
  `pairTarget::lockForViewer` greys the editing actions with the view-only reason, giving each its
  own state back first once the lock lifts. Under the controls one predicate,
  `pairTarget::viewerRefusal`, answers every other door with that reason: a script run from any
  place (`PlanTarget::editRefusal`), a console edit command, a layout applied from a file, a paste or
  a drop, a filter or tint pick, a blank's recolour, the project's name, colour and notes, and a
  picture dropped or pasted over it. As host, `respond` keeps no body of a viewer's refused request:
  `PairReassembler` drops it once the head is whole.
- **The shared chat** (pair-contract §6c). `ChatShare` sits over the window's one chat. As host it
  maps `ChatSessionController::sharedRows` to `chatEntry`s by row serial; a row's pictures (a
  message's attachments, an answer's variants, carried on the mirror row) are PNG-encoded and
  registered with `PairHost::addChatImage` the first time the row goes, their ids riding the entry.
  `PairHost` holds them within `caps.maxChatImageStore`, oldest out, drops each with the last entry
  naming it and all of them when sharing stops, and `chatRoute`/`chatImageRoute`
  (`host/PairChatRoute.cpp`) answer `POST /pair/chat` with its pictures and
  `GET /pair/chat/images/{id}`. A guest's message is queued and run as `onChatSendAs`, its pictures
  that turn's attachments while the host's staged ones stay staged. As guest, `onEntry` shows each
  entry and fetches its pictures into places on the card (`llm/dock/card/chatPictures`), a 404
  leaving the place saying the host no longer holds it; a send goes out with the composer's
  pictures. Either side holds its own chat while shared (`holdOwnChat`/`heldDoc`): nothing of the
  shared transcript is saved, and each side's own chat comes back when sharing stops.
- **The Pairing window.** `PairDialog` is a band (status, a guest's code, Disconnect on one row) over
  three tabs, each its own height; Advanced is `PairAdvancedTab` (the STUN address, and the TURN
  login held in `TurnLogin`); the Host tab's *Connected guests* and *Projects to share* are each a `FoldSection`
  (`dialogs/pair/FoldSection.hpp`), whose body slides its height on Qt's animation clock (so
  `FramePulse`) while each frame refits the window, never a dust row. The dialog owns its pages' parts,
  each a `QObject` child with a `Hooks` struct: the Join page is `PairJoinPage`, and the Host page's
  connected guests, projects to share and invite cards are `PairPeerList`, `PairShareList` and
  `PairInviteCards` (`dialogs/pair/host/`). The role greys the tabs it rules out
  (`PairDialogRoles.cpp`), each part gating its own controls, and every control that rests carries its
  reason through `setTipReason`.
- **An LLM turn.** `ChatSessionController::onChatSend` appends the `ChatMessage` and calls
  `LlmClient::chat` with the system prompt built from the shared registry. `onChatReply` runs
  `parseOpPlan` (walked by `core/opplan`) and `executePlanThen` over `ChatPlanTarget`; notes,
  variants (rendered in `CanvasPlanTarget` sandboxes) and the ask card go to the dock. The
  `anthropic` provider posts the upstream body to Anthropic (contract §6.5) with `x-api-key`;
  plain http carries a key only to a loopback host (`plainHttpRefusal`), and `QtLlmTransport`
  follows no redirect. With no `SessionKey` a turn sends nothing. A plan spans event-loop turns
  under `planRunning`: `RemoteSyncController` holds poll and reload off and a Send is refused. A
  close mid-plan lapses every await `PopoverController` tracks; the popover's modal exec registers
  its nested loop there too, and a close inside it ends it first, so the window is never deleted under a
  suspended frame.
- **The chat's placement.** The central widget is an inner `QMainWindow`, the editor shell
  (`MainWindow::editor`), whose `saveState` is `Settings::windowState`. `ChatDock` is the outer
  window's only dock, so it runs the full window edge; `ChatDockHost::dockChatTo` places it. Until the
  user places it in the session, each open docks it on top in a window narrower than tall and on the left
  otherwise (`ChatDockHost::fitChatOpening`, browser `geometry.js` `openingDock`).
- **The drop hint.** It shows only on an empty editor and only whole: past two lines at its width it folds
  away (`app/setup/DropHintFold`, browser `dropHintFit.js`): its slot, the gap above it included, closes to
  nothing over the fold and the canvas grows into it, down to the readout (`canvasFoot` holds both, unspaced).
- **Narrow windows.** `NarrowLayout` (`app/narrow/`) reads the window's width on every resize into the
  browser's `responsive.css` steps (`support/narrow/widthSteps.hpp`: ≤960, ≤680, ≤460), worn as the window's
  `narrow960`/`narrow680`/`narrow460` flags that `qss/app/narrow.qss` selects on. Under 960 the points panel
  docks at the editor's bottom and folds to its header, under 680 an open chat floats as a centred modal over
  a backdrop, and widening gives back the side, width and dock each had; fullscreen and the saved dock layout
  count as wide. While the window is drag-resized a step moves only `RESIZE_BAND` px past its width, so a
  wobble at an edge does not restyle on every move; once no resize comes for `RESIZE_SETTLE_MS` it snaps to
  the exact step. A dialog takes its host's flags as it polishes, and `installModalFit` caps it as it shows.
- **Fullscreen and the platform.** `FullscreenMode` asks the platform for the screen (`showFullScreen` /
  `showNormal`) and keeps each ask whose echo has not landed, oldest first and capped at `ASK_CAP`
  (`FullscreenController::asked`). The platform's late, spontaneous word on the window's `QWindow` is an
  echo when it matches an ask, which drops every older ask it overtook; any other word is the system's own
  switch (the green button, ctrl-cmd-F, the Window menu) and is followed, the in-window kind adopting the
  screen rather than leaving. An echo that leaves the platform where the mode is not has its ask repeated.
- **A logo show.** Holding the header mark, or typing a show's name, reaches `LogoStage`
  (`app/logo/`), a full-window child; `logoStage.json` is the table a show resolves from. Shows
  are exclusive, and while up the stage filters `qApp` with Escape the way out. The pink show runs
  through `ChatPlanTarget`, one step on the user's history. A skin show toggles its session
  skin through `ThemePainter::toggleSkin` (`app/theme/ThemePainterSkins.cpp`), one flow over a
  `SkinShow` of what the skin differs in: the motion it holds (webcore still, aqua sliding, retrowave
  and vice Neon, destiny Fire, creed Water, playstencil and feelstencil Transition), its look, its face, its project and its word. A look is a `support::SkinLookStrategy` strategy
  (`support/skin/SkinLookStrategy.hpp`; `support/webcore/look.cpp`, `support/aqua/look.cpp`,
  `support/retrowave/look.cpp`, `support/vice/look.cpp`, `support/destiny/look.cpp`, `support/creed/look.cpp`,
  `support/playstencil/look.cpp`, `support/feelstencil/look.cpp` install one at
  a time, the default answering for the theme's own): the palette, the base tokens it repaints, its
  icons, its sheet, the chat surfaces' sheets (`chatSheet`), the console's screen (`consoleLook`), the tab row's
  painter (`tabLook`), the canvas tooltip's box and light (`restyleTip`, `paintTipLight`), the chat's
  splitter and bubbles, the hints pill, the inks it gives named surfaces (`ink`), a point row's wash, the scrollbar
  thumb, the section caption, the chat body's and a modal header's insets, the hint's lamp, its keycaps, its hovered
  mark and its check box, and its `SkinTraits` — the yes-or-no table a hover
  slide, a keycap shake, a squared corner or a shouted caption reads instead of asking which skin is on (`tests/layerRank.headless.cpp`
  allows no such call outside the skin folders). The
  framed skins classify a widget alike (`support/skin/widgetKind.hpp`), the points panel by the role property
  the app sets on it; a picture a sheet takes by path is drawn into the one versioned cache, `support/sheets/artCache`,
  once a run, through a `QSaveFile`, each family pruned to its newest. The aqua gel, its
  header mark and its drop glow are the chosen accent through `support::gelTokens`
  (`common/config/aqua.json` `tint`). A skin's word stores its look as the user's own settings
  (webcore still and Gray, aqua Sliding and Blue, retrowave Neon, Neon-drawn, Violet and the dark face, vice Neon, Neon-drawn, Pink and the dark face, destiny Fire, Particles-drawn, Crimson and the dark face, creed
  Water, Particles-drawn, Blue and the light face, playstencil Transition, Transition-drawn, Blue and the light face,
  feelstencil the same on Grass), an off
  in the same process gives back each part the user left alone, and the skin on at the quit (`fileStore::loadSkin`)
  is worn again by the next process's first window over the stored settings; `support/aqua/still.hpp` takes the
  hover selectors out of its sheets. The picture an empty editor gets is `ThemePainterSkinScene.cpp`'s; a versioned
  scene (retrowave's, vice's, destiny's, creed's, playstencil's, feelstencil's) reopens only the project it made for the current picture (`skin.json` `scenes`). Retrowave's
  neon is every colour from the accent in OKLCH (`support/retrowave/tokens.cpp`) and its light is painted, never a
  `QGraphicsEffect`: one application paint filter (`support/retrowave/frames.cpp`) draws a tile under its own paint,
  a frame's tube over its own paint and each tube's outer light in its parent, from cached 9-slices
  (`support/retrowave/glow.cpp`), keeping per host the children it lights until a widget is added, removed or
  restyled; the editor's ground (`support/retrowave/ground.cpp`) paints the sky and the browser's controls box round
  the header bar and the toolbar together; a menu's and a selector list's rows glow by state over their own paint, the
  row's ink read off its style and cached with its light (`support/retrowave/rows/`); the tab strip's retrowave face is `support/retrowave/tabs/`; its lamps
  flicker one tube at a time on the frame clock and sleep while every window is hidden or the motion is still. The
  editor's insets a skin re-spaces (the page's 20px, the controls' panel, the image line) come and go with the skin
  and fullscreen (`support/skin/skinMetrics.hpp`). A dialog's light past its own edge is painted by its backdrop
  (`ModalBackdrop::setRing`), which the paint filter fills while the skin is on. Vice's pink is the accent in OKLCH
  (`support/vice/inks.cpp`), its glyphs `common/config/iconsVice.json`'s weapon cards composed part for part as the
  browser's (`support/vice/icons.cpp`), and what QSS cannot draw is painted by its own application filter
  (`support/vice/frames.cpp` over `paint.cpp`): a legend tile or its slanted green bar under the control's paint, the
  speckled trapezoid cards of the controls box and the points panel on their ground, and a window's oblique black
  rim (the assistant's dock among them, on the window card), its content and the points card's inset past the rim or
  slant while the skin is on, and a table's scrollbar starting below its head (the points and lines tables'
  stands outside them in the card's padding, `support/vice/outerBar.cpp`); a menu row's or tab's bar is a
  stretched cached PNG. A resizer rests unseen and lights pink (`look.cpp` `gripInk`); a chat bubble leaves its
  "⋯" room inside the rim's cover of the transcript's padding (`ChatDockBubbleWidth.cpp`).
  Lower case is the overlay's own `text-transform`, a display-time font capitalisation. QSS has no text-shadow, so the
  same filter repaints a widget whose words wear one (`support/vice/text.cpp` decides which, each widget's parent walk kept until a
  reparent, a child widget's coming or going or an ancestor's rename) through a forwarding paint
  engine that lays the hard shadow copies under each glyph run, handing the run to the raster engine whole, and
  composites through the widget's own painter where a graphics effect already holds the device (the shared
  `support/cssShadow/textRun.cpp`, which blurs a copy where a skin's css blurs it); the camo is the Filter Effects
  turbulence ported as Chrome renders it (`support/haze/noise.cpp`, which destiny's smoke and creed's fog are cut from too); a glyph's chosen and disabled sheens are its icon's On and
  Disabled pixmaps (`icons.cpp`, through `SkinLookStrategy::addIconStates`); menus and the help box are sheer windows.
  A drop target's ring and glow trace the body it is drawn with, read off its own paint (`support/drag/targetCorner.cpp`),
  as a box-shadow follows its border-radius (a combo its own face, a checkbox its whole label at 6px); under a neon skin `DropGlow` wears the browser `tiles.css` ring: pink round
  a vice tile drawn whole, unslanted, and under retrowave the accent with a white core round a tube that burns lit.
  Destiny's and creed's tokens are the accent in OKLCH (`support/destiny/inks.cpp`, `support/creed/inks.cpp`, creed
  turning the Blue preset alone towards teal), and their seeded pictures, sea and emblems are the browser's rules
  value for value (`rules.cpp`, `creed/field.cpp`, `destiny/runes/`), compiled without fused multiply-adds so the
  noise hash rounds as JS does. Each paints its ground through its own application filter (`frames.cpp`): destiny's
  two sheets of feTurbulence smoke (`destiny/ground.cpp`, its tiles cached once) drift by whole pixels and repaint
  only the gaps between the panels; creed's sky (`creed/sky.cpp`) is the fog, the rising sheets and the sea of light,
  whose motes are cached sprites (`creed/sea.cpp`) repainted at most every other beat, standing aside for other
  motion up to 250 ms as feelstencil's light does (`FramePulse::ambientMayBeat`). Both step on the one frame
  clock and sleep while hidden or while motion is still; a title's capitals are a font capitalisation the filter sets
  and takes back. Destiny's glyphs are the silver emblems of `destiny/runes/`; creed's are the line art at 1.7px in a
  dark halo, gold hovered and pale gold chosen (`addIconStates`).
  Playstencil's tokens are the accent in OKLCH too (`support/playstencil/inks.cpp`), a pale pick grounding in grey;
  its sky (`playstencil/sky.cpp`) is the wash, the sheen and the wave's ribbons and sparkles (`wave.cpp` over the
  seeded `rules.cpp`), one wave layer drawn a frame and laid under the ground and the shell's gaps, the panels faint
  glass; its glyphs are lit documents (`glyphs.cpp`) with their states and the toolbar's swell (`icons.cpp`).
  Feelstencil's studio (`feelstencil/studio.cpp`) is gradients alone, its floor light and sweep moved by the clock; its
  pictograms are flat `currentColor` art the caller inks (`iconSvg`), and the focused tile's rim, shadow and grow,
  which QSS cannot draw, are one mouse-transparent `FeelStencilLift` layer over each window (`feelstencil/lift.cpp`)
  painting every hovered and chosen tile (checked, primary, the drawing toggle on; wide or small, in the toolbar or a
  dialog) grabbed and scaled on an ease-out, and the `:focus-visible` outline (`support/focusRing/rings.cpp` decides:
  a text field on any focus, any other control on a Tab, Backtab or shortcut focus alone), which playstencil strokes
  on a `FocusRings` layer of its own, a circle round its 50%-round keys (named as its sheets name them). A glyph on a tile off the toolbar wears the tile's ink through a re-inking icon engine
  (`feelstencil/onTile.cpp`), its own icon given back with the skin; a tile's words, and playstencil's keys, titles
  and captions (`playstencil/words.cpp`), and both skins' hovered menu row alone, wear their css text-shadow through
  `support/cssShadow/textRun.cpp`; the open-image tabs lay a lit tab's through `cssShadow/label.cpp`. The sheets',
  the glass's and the lift's box-shadows are exact (`support/cssShadow/box.cpp`: the Gaussian of a square box is the
  product of two erf profiles; a rounded one's coverage, its flat middle cut short, is integrated by rows
  (`cssShadow/rounded.cpp`: each row's span an erf difference, the corner rows summed by Simpson's rule), its alpha
  kept by shape; either is a 9-slice of its flat middle, cached). Both grounds repaint on every beat of
  the display, the floor's breath on the solved `cubic-bezier(.42, 0, .58, 1)`; the filter takes the layers off with
  the skin. A moving sky's grounds (creed's sea, playstencil's wave, feelstencil's light) are one `GroundBeat`
  (`support/vsync/GroundBeat.hpp`): a ground joins as it paints its sky and is stepped on the frame clock while
  shown, the skin saying when a beat is due and what of the ground it repaints. Each skin's `SkyLayer`
  (`support/vsync/SkyLayer.hpp`) paints the next beat's whole sky on its own thread, and a ground lays that frame
  where it fits (size, ratio, look and moment), painting the sky itself where none does.
- **The console.** The Data section's first button, **Data ▸ Console…** and its chord open
  `ConsoleWindow` through `ConsoleHost::openConsole`: a `Qt::Tool` window on the modal shell,
  non-modal, revealed from its icon (`veilForReveal` before it maps, `revealWindow`,
  `dismissWindow` on close) and never under a `ModalBackdrop`, so it sits beside any other window
  and the editor keeps working behind it. Its icon is one of the popover's dialog icons: a
  double-click, right-click or Alt peek runs the same window through `execMaybePopover` as the
  icon's popover, a full window up giving way first, and hands it back its window shape, chords
  and grip once the popover is down. A typed line goes to `runConsoleLine`: the table
  resolves the word, the handler parses the argument and asks the host for the flow — `/crop`,
  `/filter`, `/apply <url>` and `/script` run a one-line `.stc` through `runScriptThen` over a
  `ChatPlanTarget`, so their grammar and messages are the contract's; `/rotate`, `/flip`,
  `/undo` trigger the actions; the colours, theme, page and assistant words go through the plan
  target's §10 appliers; `/upload`, `/open` and `/save` take a local path or an http(s) URL, a
  bare `/upload` the Open Image window; `/browser` builds the Open-in link. The answer types in
  through the reveal at the Settings **Console text speed**.
- **CLI mode.** Typing the secret word (`commands.json` `cliMode.typedWord`, joined to the logo
  stage's typed words) or dropping the header mark on the console icon reaches
  `ConsoleHost::enterCli`: `closeEverything` clears the way (the modal or popover, every side
  window, the chat, the console window, the logo show, fullscreen), a poll waits for the window
  to be bare, then `CliStage::enter` covers it. The stage paints the core's banner rows
  (`model/consoleBanner.hpp`) in the accent with the mark in yellow, the status line with the
  image's name in the project colour, the scrollback and a prompt; it filters the application's
  input so the host window's shortcuts and presses are its own while another window keeps its
  events. A banner click shows the compact press frame and cycles the accent; every new accent —
  a `/theme`, the click, a fairy-light bulb — wipes over the banner, with no window flood under
  CLI mode, as a clock hand
  inside the icon and a seam past it, the wordmark lighting letter by letter and the rule ahead;
  a 3 s hold, `/clioff` or `/exit` leaves, a lone Escape nothing. The skin words dress the stage from
  `skins.json` — cells, hues, pictures, the cat, the rain, the fairy lights' bulbs on the
  accent — and `/eastereggs` lists them in gold; leaving takes the skin off and the accent back.
  The commands are the console's with `cli` on, so `ls`, `ll` and `clioff` answer; every edit
  is the editor's own and stays after leaving.
- **The linked file in the registry.** `Project::linkedFile` carries the `.stencil` a project
  syncs to: `StencilFileSync`'s `linkChanged` hook stamps the active row and saves through
  `SharedState`, an unlink clears it, and the row omits the key when empty. The CLI's
  `/desktopsync` reads it out of `projects.json` to offer the desktop's open files.
- **Drags on the chrome.** The header mark (`app/logo/LogoDrag`), the theme switch (`ThemeLens`,
  `app/theme/`) and the toolbar icons (`DragWiring`, `app/drag/`, an object `ToolbarBuilder` owns with its own `Hooks`) are
  control drags. A drop applies through the same appliers and actions a click uses, so an edit is one undo
  step; a drop elsewhere, or Escape, applies nothing. Over the canvas an image-changing icon previews its
  edit (`app/drag/DragWiringPreviews.cpp`): rotate, flip, clear, undo, redo and the Points / Lines boxes
  hand `CanvasWidget::previewEdit` an edited `CanvasScene::previewCopy`, painted in the scene's place, so no
  step, `changed()`, save or push sees it; fit eases the view to fit and `EditorView::glideToAnchor` back; a
  selector's row dragged out of its open list (`support/drag/listItemDrag`) previews through the list's own
  `setPreview` and picks on the drop, its ghost the row's own opaque face; a closed value selector lifts its
  value as a chip (`SearchComboBox::setLiftable`, its list opening on the click), and a row or a lifted value
  lands on the canvas or a selector of its kind (`app/drag/DragWiringSelects.cpp` over `selectSpots`). `Settings.hoverPreview` (`support::hoverPreview`) gates only the rested hover. The logo drag previews the clean view, gives
  a line it lands on the toolbar's style (`LogoLineAims`) and resets a control to its default; the
  theme lens shows a photograph from `ThemePainter::otherThemeShot` and switches nothing; a dialog
  icon dropped away opens its dialog in a `support::DialogLanding`, and Copy image, Download, Share and Make a copy open the
  list their own gesture opens with its top-left on the drop (`support::revealMenu` from there); zoom follows
  `zoomFollow.hpp`.
- **Packaging.** `cmake/StencilDeploy.cmake` drives CPack over Qt's deploy: the installed rpath
  points at the bundled Qt, the macOS bundle is thinned and re-sealed (`packaging/thin.cmake`), the
  Linux bundle's ICU data is trimmed (`packaging/trimicu.cpp`, `trimicu.cmake`), and
  `packaging/smoke.sh` / `smoke.ps1` start each package in CI. The `.stencil` type and
  `stencil://` scheme are registered on macOS (`packaging/MacOSXBundleInfo.plist.in`) and Linux
  (`stencil-mime.xml`, `stencil.desktop`). `packaging/mkicon.cpp`, a Qt host tool, rasterises
  `common/icons/favicon.svg` into `.icns` / `.ico`.
- **State group.** `WindowActions`, `ToolbarControls`, `RemoteState`, …, held by
  value in `MainWindow` — plain structs with no back-reference, read by name.
- **Off-thread decode.** `MainWindow::decodeForCanvas` over `support::runOnPool`, checked against
  `CanvasScene::pictureGeneration`; `MediaLoader::decodeThen` — no user picture decodes on the GUI
  thread; the pool job touches no GUI object; an overtaken load is dropped.
- **Hosted menu panel.** `ChatMenuPanel`, `ScriptMenuPanel`: a `QWidgetAction` in a `StayOpenMenu` —
  the action owns the panel, so its state outlives the per-right-click menu rebuild.
- **Shared editor widget.** `ScriptEditorWidget` in `ScriptDialog` and `ScriptMenuPanel` — hosts
  differ only in the `Style` they pass and the buttons around it.
- **Session override.** `support/motionPrefs.hpp`, `support/skinPrefs.hpp`, the `SkinLookStrategy`
  `support/webcore/look.cpp`, `support/aqua/look.cpp`, `support/retrowave/look.cpp`, `support/vice/look.cpp`, `support/destiny/look.cpp`, `support/creed/look.cpp`, `support/playstencil/look.cpp` and
  `support/feelstencil/look.cpp` install — asked by every
  restyle and animation, written to no file.
- **Look per window.** `support/look/Look.hpp` holds every value the theme, a skin and the motion settings push,
  one slot a type (`lookSlot<T>()`), never a `static` of its own. Windows share one `Look` until one moves
  its own: `LookRooms::own` gives it a copy, `LookApplication::notify` runs each window's events in its look, and
  `lookDress.hpp` puts the sheet, palette, font and base style on the application while they agree and on each window
  while they differ. `app/meta/lookFields.hpp` lists the `Settings` that are a look; `Settings::syncVisuals` makes them every
  window's (`LookRooms::uniteAll`). A walk over `allWidgets()` that dresses for a look asks `isWornHere`.
- **Golden pin / fixture walker.** `uiPins`, `opPlanOracle`; the `*Fixtures` walkers — pins guard
  pixels, QSS and typed plan results; walkers prove the shared corpora here.
- **Double-click reset.** `DblResetFilter` (`support/control/dblReset.hpp`), opted into by
  `setResetDefault` or a chip's `setResetHook` — a double-click sets the declared default through
  the control's own signal path; a logo drop (`resetToDefault`) does too, spins and formula fields
  included.
- **Deferred click.** `support::wireColorChip` (`support/control/dblReset.hpp`) — a colour chip's
  click waits out the double-click window before its picker opens, so a double-click can reset it.
- **Popup entrance by motion mode.** `revealPopup` / `dismissPopup` (`support/menu/menuReveal`),
  `slidePopupIn` (`support/menu/popupSlide`) — one origin per popup; the motion mode picks
  particles, a slide or none, and every mode lands on the exact geometry.
- **Alt-peek gesture + glide registry.** `AltPeekGesture`, `addGlideHandle` / `glideFrom`
  (`support/tip/altPeek`); `installComboAltPeek` (`support/menu/comboAltPeek`) — alt+hover peeks a
  list open and Alt release closes it; one app-wide filter drives a gesture per `QComboBox`; a
  registered handle stays open under a peek inside it.
- **Browser-like list scrolling.** `SmoothWheel` (`support/scroll/smoothWheel.hpp`), installed by
  `ReorderableListWidget` — a trackpad moves the list by its own pixels and momentum; a wheel notch
  eases Chrome's 100px, instant under reduced motion.
- **View-only paint flag.** `CanvasScene::setCleanPreview` — honoured only by the live paint: no
  render, setting or history step sees it.
- **Silent restyle.** `ThemePainter::otherThemeShot` over `PaintedTheme::silent` — the other theme
  applied, grabbed and restored inside one event-loop turn; nothing reaches the screen or is stored.
- **Control drag.** `installIconDrag` (`support/drag/iconDrag`), a pure `IconDragMachine` under a
  source event filter — past the press slop the source reads as released and a ghost follows; drop
  and cancel run on the next turn, so a hook may open a modal; no tooltip shows while a drag is
  live; the ghost and each lit target (`support/drag/dragOverlays`, `support/drag/dropGlow`) wear the
  motion mode's look as they are made — a clear ring, the logo stage's cloud thrown as shards out of the outline,
  a burst round a still ghost and a plume behind a moving one (`support/dust/dragDust` over
  `support/logo/logoStageCloud`), or neon light — on the one frame clock, still without motion, in the skin's drag
  colours (`skinDragInk`, its `--drag-accent` / `--drag-shard`) over a skin's own ring, a lit target's shards on a
  window-wide `ShardLayer` as the ghost's, so no margin clips their reach; the ghost is the control
  as the skin paints it in place, and a value or colour chip wears the ghost's look (`wearGhostLook`); a cell or header section lights what its viewport shows of it; a source hidden mid-drag
  still drops, one destroyed mid-drag ends the drag without a drop or a cancel, and `afterIconDrag`
  holds fullscreen's reveal until the drop.
- **Colour drag.** `installColorDrag`, `installColorDragCells` (`support/drag/colorDrag`) — a
  control drag carrying an RGBA; the target applies it through its own pick path; the colour chip
  and the targets' glows leave with a source destroyed mid-drag. A source's `ColorArea` is one more target:
  the line and point chips light the canvas while there are lines to edit, preview every line wearing it on a
  `previewCopy`, and a drop there is one `commitLines(…, restyled)` step. A target already holding the value
  is kept: it lights like any other, shows no preview, and its drop emits no change, selects no line, takes no
  step and saves nothing — a swatch, a field or cell at the number, a selector holding it, a row on the canvas. A swatch that changes
  the picture (a Lines row's chip, Blank, the tint, the selected-line bar's wells) previews the colour in place
  and on the canvas while hovered (`ColorSwatch::preview`); a `ColorZone` (the Lines table's titles) takes any colour.
- **Value drag.** `installSizeDrag`, `installSizeDragCells` (`support/drag/sizeDrag`) — a thickness or point
  size from the toolbar's or the bar's fields or a Lines row's number cell, onto the spots its owners answer at the
  start (`addSizeSpots`, `app/drag/DragWiringValueDrags.cpp`): the other fields, the row cells and titles
  (each its own kind, clamped to `lineLimits`), the canvas (the source's kind). Colour and value drags share
  `support/drag/dropSpots`: spots lit at the start, the one hovered previews, leaving undoes it exactly.
- **Press-drag pick.** `SearchComboBox::dragPick` (`support/menu/SearchComboPopup.cpp`) — the list
  opens on the press and a release on a row picks it; a plain click keeps it open.
- **Drag release menu.** `ProjectDragMenu` (`dialogs/projects/list/`) — a held project row shows its
  menu; only the release takes an item, run once the drag loop has unwound.
- **Typewriter reveal.** `support::TypewriterReveal` paced by `revealPace(consoleSpeed())`
  (`support/console/consolePace.hpp`) — every line arrives whole and shows a growing cut on one
  timer; a burst sweeps in fewer jumps and pouring output lands at once; the fastest speed is
  instant.
- **Gate.** `ConsoleHost::cliGate`, asked by `ChatPlanTarget::openDialog` and `setChatPlacement` —
  while CLI mode is on, an op that would open a window or move the chat is noted and skipped, never
  run under the stage.

## Concurrency

Everything that touches a `QObject` runs on the GUI thread; the other executors are Qt's global
`QThreadPool` and a moving sky's own one-thread pool (`SkyLayer`). Pool work goes through `support::runOnPool` (or `MediaLoader`'s own promise, or
`io/deferredWrite`): the job captures its inputs by value, touches no `QObject`, `QWidget` or
`QPixmap`, and returns a value that a `QFutureWatcher` parented to `ctx` hands back on the GUI
thread — never once `ctx` is gone. What runs there is picture decode, PNG encode, a
`CanvasScene::renderCopy` render (the co-edit result, a plan save), the JSON writes and the
filtered picture of a canvas of 4 MP or more (`CanvasWidget::refreshFilter`).
`support::forEachSlice` fans row slices out only from the GUI thread; called on a pool thread it
runs inline, since a job waiting on slices queued behind it would starve the pool. `SessionKey`,
`Settings`, the palette, icon and thumbnail caches and every `QPixmap` are GUI-thread only. Network
completions run on the GUI thread through their `QNetworkAccessManager`. At close the window
flushes its pending session, view and linked-`.stencil` saves, holds (hidden) for a pending or
in-flight layout push and then for the co-edit result, each up to `RESULT_CLOSE_CAP_MS`, then
`deferredWrite::flush`.

| Owner | Runs on | Shares | Guard | On overflow or teardown |
|---|---|---|---|---|
| `support::runOnPool` jobs (decode, encode, render copies) | global pool | inputs captured by value; a `renderCopy` scene owned by the job | the watcher is a child of `ctx`; a decode checks `CanvasScene::pictureGeneration` on landing | `ctx` gone: the result is dropped; an overtaken decode answers false |
| `CanvasWidget::refreshFilter` job | global pool | the picture (an implicitly shared copy), the mode and tint by value | one job at a time (`filterJobRunning`); the answer lands only while the picture's `cacheKey`, mode and tint still match and the filter is dirty | until it lands, the last filtered picture of the same size stands in, else the unfiltered one; a stale answer repaints, which starts the next job |
| `SkyLayer` (a moving sky's next beat) | its own one-thread pool | the skin's tokens and the window size by value; the painter's own static caches | one render in flight; the landed frame behind a `QMutex`; a ground paints the sky itself only after `settle()` waits the render out | a frame whose look, size or ratio no longer fits is not laid, and one older than two beats is dropped; the skin's end waits for the render |
| `support::forEachSlice` | GUI thread plus pool slices | the caller's buffers, disjoint row ranges | a `QSemaphore` the caller waits on | off the GUI thread or under `minPer` rows a slice: inline |
| `io/deferredWrite` | GUI-thread timers, pool writes | the pending-job table (GUI only), the files | `writeGate` serialises writes, a per-path generation skips one a newer write overtook; `countGate` + a wait condition track in-flight jobs | a burst coalesces to one write; `flush()` blocks until the pool is quiet; each write is a `QSaveFile` rename, an owner-only one narrowed before its first byte |
| `dragPasteboardMac` promise reader | an `NSOperationQueue` thread and the GUI thread | the offered promise, the landed path, `generation` | one `std::mutex` | a bounded wait, then the drop goes on; a file landing after `abandon()` bumped the generation is deleted |
| `canvasPaintCache`, `scenePaint` buffers | whichever thread paints | nothing | `thread_local` | per thread, freed at thread exit |
| `net/LiveFeed` | GUI thread (socket slots) | nothing; emits `projectUpdated` and `liveChanged` | — | a line over constants.json `NETWORK.feedFrameMaxBytes`, newline or not, drops the socket, whose read buffer is bounded the same; one reconnect after 3 s per drop, the poll as backstop |
| `PairEndpoint` | GUI thread (link signals, its timers) | nothing; its lanes are its own (a `request` or `response` stream each one, everything else one) | a frame of each waiting lane leaves in turn; one waits while the link's `bufferedAmount` is over `rtc.bufferedHighBytes`, retried every 10 ms, and frames waiting with none leaving for `idleTimeoutMs` close the link `idle` | pings every `timing.pingIntervalMs`; `idle` after `timing.idleTimeoutMs` of silence; a cap violation sends `bye` and closes; its end stops both timers and drops the outbox |
| `RtcLink`, `RtcHandshake` | libdatachannel's threads, then the GUI thread | nothing; each callback copies its bytes and posts a queued call to its own object | `resetCallbacks()` waits out a callback in flight before a close or a hand-over, so nothing posts after it; a post that lands after the object's end finds it closed (`done`) | gathering ends at `timing.gatherTimeoutMs`, an unopened channel fails at `timing.helloTimeoutMs`; the channel's own callbacks are replaced one by one, never reset, so a message that arrived first is still handed over |
| `PairTunnel` requests | GUI thread | the pending table, one timer per stream | a response settles only a stream it awaits | `timing.requestTimeoutMs` cancels the stream and answers status 0; the link's end answers every pending request status 0 |
| `PairFollow` | GUI thread, a zero-length lead timer; a focus followed from the next turn | the session it reads through its hooks | a newer lead or follow bumps `seq`, so a follow whose question was answered late opens nothing | leads coalesce into one; the guest asks at most once per pairing; `reset()` on the pairing's end stops the timer and drops a held focus |
| `RemoteSyncController` timers | GUI thread | `RemoteState::reloading` / `pushing`, `planRunning` | push, poll, reload and result each refuse while another holds the canvas; a push waits for the one in flight | feed events coalesce 40 ms into one reload; a push is debounced 350 ms, capped at 1.5 s; a close fires a pending push and waits for it; the result upload is owned by `resultSeq` and cleared when the editor leaves the project |
| Layout push / meta PUT | GUI thread, async REST chain | the link's version | `runGuardedWriteAsync` | layout: 6 tries, union merge per 409; meta: 4 tries, version re-read, no merge; then a toast |
| Server reload (`openServerProject`) | GUI thread, async REST chain + pool decode | the canvas | `reloading` held to the landing, owned by `reloadSeq`; a second silent reload is refused | lines drawn meanwhile are union-merged into what lands, then pushed |
| `SessionController` debounces | GUI thread | the session file, the project row | gates read at fire time | 600 ms / 400 ms; flushed at close |
| `StencilFileSync` | GUI thread | the linked `.stencil` file | the conflict question is not re-entered: a change or flush meanwhile re-runs after it | 800 ms debounce; atomic write; our own write is the baseline, never a conflict |

## Rules

1. **The core is the logic.** Filters, crop, rotation, page coordinates, history, project expiry and
   op-plan verdicts come from the linked `stencil_core`, matching the browser by construction.
2. **Shared data is aliased, not copied.** Hotkeys, info text, theme tokens, motion, pointer and
   highlight tunings, the LLM assets, the SSRF address table and the pairing's `pair.json` are
   `common/config/` files aliased in the qrc.
3. **Requests are REST.** Every read and write of server state is a REST request through the
   client's `RequestTransport`: `QNetworkAccessManager`, or a pairing's tunnel carrying the same
   requests. The one other channel is `net/LiveFeed`: a read-only NDJSON event subscription over plain
   TCP on the REST port + 1, no WebSocket, carrying a project id and version that only trigger a
   REST re-read; the 2 s poll is its backstop, ten times slower while the feed is live (an event the bus
   dropped is still caught), and the Projects dialog polls while open — a listing that brought nothing
   new, or one landing under its menu or a window over it, rebuilds nothing; a rebuild keeps the current
   row and an inline rename by row identity, and a row menu's actions act on the row it opened on.
4. **Secrets.** Connection tokens and the openai-compat LLM key live in the 0600 `secrets.json`
   (`connectionStore`, `fileStore::saveSettings`), never in the settings JSON; the anthropic key
   in process memory only (`SessionKey`). A key or connection token typed on a console line is echoed
   masked and recalled without it (`support/console/consoleGrammar`, the CLI's `llm/key.zig` rule). Every
   `QProcess` the app starts runs with `support::scrubbedChildEnv` (no `STENCIL_LLM_*`, no server
   token — `cli/src/safety/child.zig`'s list); a link opened through `QDesktopServices::openUrl` is
   handed to the OS opener (LaunchServices, ShellExecute, `xdg-open`), which the app does not scrub.
5. **Motion** is gated by `support/motionPrefs.hpp` (`STENCIL_NO_ANIM=1` overrides) and mirrors
   `browser/js/ui/dust/cloud.js` value for value: sprite blits, stepped once per display refresh on
   the one app clock, `support/vsync/FramePulse.hpp` (cocoa's display link, else a refresh-rate
   timer), which `support/vsync/AnimationDriver.hpp` also puts Qt's own animations on. `FramePulse::now()` is
   the motions' clock: wall time, or one frame a beat while a suite steps it. A widget hidden under its dust wears `veilBehindDust`, never a bare opacity
   effect. A skin (`support/skinPrefs.hpp`, whose `SKIN_NAMES` is the one list of skin words: the stored key, the show's
   name, the overlay's folder) overrides the theme for the session only.
   The *Animation speed* (`motion.json` `speed`) scales every interface animation where it is
   played — a duration through `motionMs`, a self-driven clock through `motionScale` — and is
   exactly 1 at its default, so the tuned clocks themselves never change.
6. **State directory** is baked at build time (`STENCIL_STATE_DIR`): the gitignored
   `desktop/.stencil/` in dev, the per-user config dir when packaged (`-DSTENCIL_DEV_STATE_DIR=OFF`).
7. **Every user-facing path is one path.** OS open events, drops, file arguments and deep links
   route through `openPathFromOS`, which forks on suffix: `.json` a layout, `.stencil` a project,
   `.stc` a script to run, else an image or video; the model's `openFile`/`save` ops too, gated to
   paths the user wrote in the conversation. A dragged picture is ranked candidates, and
   `MediaLoader::loadFirstOf` keeps the first that resolves, reporting the first failure;
   `support/dragPasteboard` reads the macOS drag pasteboard on the drop alone. A drag of links
   only opens nothing and says so. The drop zones overlay is the window's.
8. **A tooltip is read as text.** Every rich tip carries its plain reading as the accessible
   description (`syncTipDescription`), never its markup.
9. **A script that arrives by link never runs unasked and never reads a local file.** A web page
   can craft a `stencil://` link, and a desktop script could otherwise open a local picture and
   `@save` it to a linked server; `ScriptBuffer` carries the link's origin to the run rules.
10. **Persisted state has one owner.** The registry and `Settings` are `SharedState`'s; a window
    writes them through it and never serialises a copy of its own, so a sibling's save cannot
    revert another window's change. The look stored is the last one chosen: a window that changed
    none leaves it as it is.
11. **The console tables are aliased.** `commands.json`, `skins.json` and `console/fx.json`
    reach the app from `common/config/console/` over the qrc; a command word, a skin or a tempo
    is never a literal here, and the handler table is proved against the rows.
12. **CLI mode is a view.** The stage holds no editor state: every command runs the flows a
    click or a script op takes, every edit is one of the editor's own steps, and leaving restores
    nothing but the window it covered. While it is on, `ConsoleHost::cliGate` refuses the plan
    ops that would open a window or move the chat under it.
13. **A memo cache forgets.** A process-wide cache keyed by something the UI varies at will (an
    accent, a skin, a project's version) is an `LruCache` (`support/LruCache.hpp`) or clears itself
    past a cap, never a bare `QHash` that grows for the session.
14. **What a drag puts up, its source takes down.** A drag's overlays, its glows and the app-wide
    count `anyIconDragActive` reads end with the drop, the cancel, or the source's destruction.
15. **A pair address stays inside its pairing.** `ServerClient::isPairAddress` keeps
    `https://<linkId>.pair.invalid` out of `snapshot()`, `connectToAsync` (never dialled), invite
    minting and `fetchGuard`; such a connection exists only adopted from a live `PairSession`.
16. **A radio is reached through its seam.** No unit outside `net/pair/rtc/` and `main.cpp` includes
    libdatachannel; the GUI and its suites see `PairSignaling`, so no suite links the library unless
    it is the radio's own.
17. **A peer's bytes are data.** Every frame is capped and every head validated before anything
    acts; a guest never deletes a host's project and never reaches an assistant through it.

## Tests

`cmake/StencilTests.cmake` defines `stencil_headless_test()`, which registers every suite offscreen
with an isolated `STENCIL_STATE_DIR` and a short numbered `TMPDIR` under the build dir per test, and labels
each `headless`, or `gui` and its area. `tests/testIsolation.cpp`, linked into every test binary, makes that
`TMPDIR` and sends a default `QSettings` into the state dir as INI, so nothing touches the developer's
app state, preferences or shared temp dir, and every GUI suite empties its state dir before its first case.
Headless suites are one per concern, each reporting its own failures. The GUI suites are
`MainWindow.<area>.gui.cpp`, one QtTest binary per folder over `stencil_gui_objs`, each file's class
registered with `STENCIL_GUI_SUITE` and run in its own process by ctest, driving the real
`MainWindow` with `STENCIL_NO_ANIM=1`. A case that opens a picture waits for it to land, never
sleeps; a case that measures a motion's steps runs it on stepped frames (`tests/steppedFrames.gui.hpp`:
`FramePulse::setStepped`, one frame a beat, Qt's animations on `AnimationDriver`) and samples once a
beat, so a loaded machine slows the motion rather than coarsening it; the suites pin the off-thread decode, the overtaken load and a close mid-decode. The drag
suites drive press, moves and release as the pointer grab delivers them. The fixture walkers prove
the shared `common/fixtures` corpora here (core's plan result byte-equal to
`generated/normalized.json`); `opPlanOracle` pins `parseOpPlan`'s typed result over the corpus and
adversarial inputs. The LLM suites use a mock `LlmTransport`, so all runs offline; the anthropic key
is proved on a fake clock, over the wire fixtures, and through the real `QtLlmTransport` to a
loopback `/v1/messages`, then found in no file under the state dir and no `QSettings`.
`stencil_servercorpus_headless` holds `ServerClient` and `LiveFeed` to the server wire corpus `common/fixtures/server/` over a corpus `RequestTransport`. `tests/support/mockRest.hpp` stands in for the server's REST routes, holding a request on demand
so a close or a project switch can race it. `layerBoundary.headless.cpp`
is the import lint; `testFloor.headless.cpp` holds the floor of registered targets.
The console suites prove the grammar and table, the handlers' parity with the rows, the reveal
pace over a fake clock and the banner maths; the console and CLI-mode GUI areas drive the real
window — the window beside another one, the typed word, the logo drop, the hold, the peeks, the
skins and an edit that outlives leaving.
The pairing suites walk `common/fixtures/pair/` (frames, codes, routes, addresses) through the
real wire, codes, responder and both pair-address predicates, hold `CappedInflate` to `qCompress`
at every level and stop it at its cap (a bomb, a stream cut short, trailing bytes, garbled bytes),
prove the pair address against every guard, and hold the host to its guards over raw links: a
request before the welcome, a link dropped while its prompt is up, a welcome whose send fails, a
stalled outbox past `maxStreams`, a retired token, a cancel heard mid-answer ending the stream with
one empty FIN, the guests' caps' charges given back on a rewrite, a delete and an unshare; delayed
links prove the silence timeout and a cancelled request's dropped late answer. A window suite keeps the pair address out of
Open In, share links, the assistant and a copy, and saves the shared project locally when a
pairing ends or the window closes while hosting; a guest whose host leaves or removes it ends with
an empty, unlinked editor, its own saved project open and its copies kept. Following runs between real controllers over loopback links (the focus on each welcome
and move, one question kept on a no, a clear only over a host project, an unshare, the setting off,
`focusOf`'s drops), and two paired windows prove the follow, Replace off, the host's Projects rows,
a guest's paste landing on the host and the host's paste replacing in place; and one Projects row
per project on each side, drawn paired and never by address, nothing of a pairing on disk, meta
edits crossing both ways, a follow back and forth making no copies, and a guest's blank recolour
refused. They also run a host and a guest over
loopback links through the real `RemoteSyncController`: an edit crossing each way by the event
feed, a concurrent edit merged through a 409, a wrong secret refused, one guest of two removed (it alone
ending, with `removed`), and leaving deleting every
link, endpoint, timer and connection, a refused guest's link included while the host stays. A
WebRTC suite pairs two real libdatachannel peers on 127.0.0.1 (the codes, equal verification codes,
the projects listed and an edit crossing, every `RtcLink` gone) and, where the machine has a
`.local` name, connects to a candidate named by it; a TURN suite runs libjuice's own TURN server
in-process (the relay's candidate in both codes, never the login; a wrong login falls back direct),
and `TurnLogin` is held to its TTL on a fake clock with nothing in `QSettings`; the Pairing window
is driven over two controllers whose codes ride a loopback seam (each guest's row and code, its
Remove ending that guest alone, the tabs each role greys, a second pairing refused, the "is connecting"
note cleared on the welcome), a peer's marked-up name shown as text, and both windows over fake hooks:
the band one centred row with its trash, the Host tab's guest rows rebuilt only when the guests change,
folding with their count and scrolling past four, a long name elided, every verification code's
tooltip, the tabs falling back to the role's own, every resting control's and tab's reason in its tip,
a fold sliding its height with no dust to the window's natural height, a greyed tab its dimmed words
alone in every skin, *Guests follow my editor* first and unwashed in every skin,
the answer code a copy-only display in every skin (no ring, no glow, a click taking all of it),
*Projects to share* folding, its Select all / Clear all, its four-row cap holding the window's height, an invite card's words dropped only when it is too narrow, and every
wait on the other side (a join, a connecting guest) cancelled with its
late answer dropped. Real radios are not in the suite. `tests/driver/pairDriver.cpp` builds
`stencil_pair_driver`, registered as no suite: one offscreen window with its own state dir, driven by
JSON lines on stdin, which `e2e/tests/pairing/` pairs over real WebRTC with browser tabs and CLI consoles.
`uiPins.headless.cpp` pins the stylesheet hash per theme and accent (`tests/pins/stylesheets.txt`)
and the renders at device pixel ratio 1 and 2 against `tests/pins/<platform>/`, a gitignored
per-platform baseline (a platform without one skips that half). Core's doctest suite runs under
core's target, not here.
