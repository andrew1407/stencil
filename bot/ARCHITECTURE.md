# Telegram bot architecture

The system-wide design — the parity contract, canonical data, the layer model, the pattern vocabulary — is in the root [`ARCHITECTURE.md`](../ARCHITECTURE.md).

A **thin adapter, not a core consumer**: every pixel transform and every op-plan verdict is a
shell-out to the Zig CLI (core judges each model and script plan through `--plan-check` /
`--plan-surface bot`); projects go over the server's REST. It never links or recompiles `core/`;
its contracts are the CLI's flags + stderr grammar ([`cli/CONTRACT.md`](../cli/CONTRACT.md)) and
`server/internal/protocol`.

```mermaid
graph TD
    subgraph BOT["bot/ (.NET)"]
      PRES["Bot"]
      APP["Application"]
      INFRA["Infrastructure"]
      DOMAIN["Domain"]
      PRES --> APP
      PRES --> INFRA
      APP --> DOMAIN
      INFRA --> DOMAIN
    end
    CLI["cli/"]
    SRV["server/"]
    RD[("Redis")]

    INFRA -->|"spawn"| CLI
    INFRA -->|"REST"| SRV
    INFRA -.->|"sessions"| RD
```

## Layers

`Domain` → `Application`, `Infrastructure` → `Bot`: one project per ring under
`src/Stencil.TelegramBot.<Ring>/`; a ring may use everything to its left, and `Application` and
`Infrastructure` share a tier, so neither uses the other. `Domain` is the contract in pure C#,
with no project references; `Application` is policy over Domain abstractions; `Infrastructure`
depends on Domain only; `Bot` is the only ring that sees Telegram types, and takes every string
and command from its assets. The `.csproj` `ProjectReference`s enforce the order, and
`tests/…/LayerBoundaryTests.cs` pins each ring's project references and `using` lines to it and
forbids `Telegram.Bot`, `System.Net.Http`, `System.Net.Sockets` and `System.Diagnostics.Process`
inside `Domain`.

## Where things go

| Path | Holds | Rule |
|---|---|---|
| `Domain/Editing/`, `Domain/Layout/` | `EditState`, `HistoryStack<T>`, crop resolution, the image turn (`Editing/Turn/`), `PageFits` (the embedded `PAGE_FIT` table), the render request and result; `StencilLayout`, the CLI `--layout` shape | value objects, no I/O |
| `Domain/Project/`, `Domain/Projects/` | `StencilProject` (the `.stencil` bundle) and the server's project records | shaped by the `.stencil` format and `server/internal/protocol` |
| `Domain/Llm/` (+ `Wire/`) | the op-plan and chat types; under `Wire/`, `ILlmClient`, the provider request and reply (its §6.6 `Images` and `DroppedImages`) and `ReplyImageCaps` (the embedded `providers.json` → `replyImages`, clips' `maxClipBytes`, `clipTypes` and `mp4Brands` included); `ProvidersAsset.ReplyReadCap` is §6.6's reply read cap, `reply.maxBytes` plus one clip as base64 | the contract's types; no wire format |
| `Domain/Sessions/` | `UserSession`, its server connections and pending inputs | one JSON value per user; paths, never bytes |
| `Domain/Abstractions/`, `Domain/Configuration/` | the ports (`IStencilCli`, `ISessionStore`, `IBotPolicy`, …) | `Infrastructure` implements them |
| `Domain/Serialization/`, `Domain/Exceptions/` | `StencilJson`, `JsonRead`; the CLI and server exceptions | every typed (de)serialization runs under `StencilJson.Options` (or `Indented`); a DOM read (`JsonDocument`, `JsonNode`) parses on its own |
| `Application/Editing/` | `EditingService`, project files, video frames, and `RemoteImageUrl`, the fetch guard over `AddressRanges` (the embedded `net/blockedRanges.json`) | every render replays the state through `IStencilCli` |
| `Application/Servers/` | `ServerService`, the project layout mapper and writer, invite links | version-guarded writes |
| `Application/Llm/Pictures/` | `ReplyPicture` (the decode-time `maxSide` drop), `ClipSize` (a GIF, MP4 or WebM frame size from its container header, port of mcp's `clip_size.rs`), `PictureNames` (§14.3 names, the dropped line), `ReplyPictureStore`, `PictureService` (Open & replace, Save a copy, Save as project, each on a still: the picture or a clip's first frame) | `llm-chat.md` §14.5–§14.6; pictures are never persisted or replayed, and a button holds a store id, never bytes |
| `Application/Llm/` (+ `Plan/`, `Prompt/`) | the prompt and script turns; `Plan/` maps core's verdict onto typed actions; `Prompt/` holds the parts `PromptService` owns — the history, the turn builder, the plan executor and the action groups its handlers run on | no validator: the mapper only types core's verdict; the embedded `opRegistry.json` feeds the prompt and the skew fingerprint |
| `Infrastructure/Cli/`, `Infrastructure/Processes/` | `ProcessStencilCli`, its argv builder and outcome parser, the CLI locator, `ChildEnvironment` | a child inherits only `ChildEnvironment`'s allowlist; output read up to a cap |
| `Infrastructure/Server/` | `HttpStencilServerClient`, its factory (one `HttpClient` per TLS choice), `UrlNormalizer` | REST only; every non-2xx is a `ServerException`, redirects never followed |
| `Infrastructure/Net/` | `GuardedConnect`, `CappedBody` | the dial-time half of the fetch guard, shared by `LayoutFetcher` and the server clients |
| `Infrastructure/Llm/` | `HttpLlmClient` + one `IProviderMapping` per wire shape; `ReplyImages`, each wire's §6.6 picture and clip checks (port of `browser/js/llm/replyImages.js`: the MP4 brand check, `maxClipBytes`, openai `video_url`) | the platform's `HttpClient`; endpoint from configuration only; a picture is inline bytes, never a fetched URL |
| `Infrastructure/Sessions/`, `Infrastructure/Workspace/` | the in-memory and Redis session stores, the Redis store's `SessionCache`; `UserWorkspace` | bytes live in the workspace, never in a session |
| `Infrastructure/Redis/` | `RedisClient` (GET, SET, DEL over one connection), `RedisConnection`, `RespWire` (RESP2, capped), `RedisEndpoint` (`REDIS_URL`) | no client package; the wire and the URL forms are the Go server's, pinned by `common/fixtures/redis/`; an endpoint never prints its password |
| `Infrastructure/Configuration/`, `Links/`, `Media/` | `BotOptions`; deep and desktop links, `LayoutFetcher`; the ffmpeg downscaler (local files and still-image demuxers only) | operator environment in, never chat text |
| `src/Stencil.TelegramBot.Bot/` | `Program` + `BotComposition` (the DI root), `UpdatePump`, `UpdateIntake` | `Program` registers nothing else; it builds the `UpdatePump` and the `UpdateIntake` in front of it itself, outside DI, and loads the dotenv files beside the app (`AppContext.BaseDirectory`), in the CWD, then in `bot/` of the CWD and its parents, real environment variables winning; a start-up that fails is logged and ends in exit code 1 (`BotComposition.RanAsync`), a stop asked during it in a plain shutdown |
| `Bot/Telegram/` (+ `Commands/`, `Intake/`, `Messaging/`, `Access/`, `Sync/`) | the routers, then a folder per step of an update's path | the only code that sees Telegram types |
| `Bot/Telegram/Commands/` | `CommandHandlers`, the verb table, and one folder per command family (`Assistant/`, `Pictures/`, `Projects/`, `Draw/`, `Edits/`, `Script/`, `Sources/`, …), each an owned object built with only the dependencies it uses; `Results/ResultSender` sends every rendered result | a feature object never calls another's commands; what two share is an owned object handed to both |
| `Bot/Telegram/Api/` | `TelegramBotClient`, the Bot API over the platform's `HttpClient`; one request class per method, the `BotApi` call-site helpers, the update and file types, `UpdatePoller` | every call is a request object through `ITelegramBotClient.SendRequest`; a text past `sendMessage`'s 4096 units goes out in parts, the keyboard on the last; a short flood wait (429) is waited out and the call replayed, except a chat action or a tap answer, which is sent once and never fails the reply it announces; a `getUpdates` page is read update by update, one that does not bind keeping only its id so the offset passes it; the token lives only in the request URI; a reply is read up to `MAX_REPLY_BYTES`, under the one `Timeout` that covers the call and its whole body |
| `Bot/Assets/` | `botCommands.json`, `botStrings.json` | `<EmbeddedResource>`s; the dispatch table, the `/` menu and every reply |
| `tests/` | xUnit, offline: `Doubles/` (mocks and `planChecks.json`, core's recorded verdicts), `Goldens/`, the shared `TempDirs` scratch fixture and `HandlerRig` (the one handler graph every handler suite builds on: handlers, taps and router over the mocks) | no token, server, CLI or Redis unless `BOT_TEST_CLI` names a built CLI |

## Entities

```mermaid
classDiagram
    UserSession *-- EditState : Edits
    UserSession *-- ServerConnectionInfo : Connections
    UserSession o-- HistoryStack : EditHistory + EditRedo
    UserSession --> ProjectRecord : ActiveProject*
    EditState *-- StencilLayout : Layout
    StencilLayout *-- LayoutLine : Lines
    StencilProject --> EditState : ProjectLayoutMapper
    OpPlan *-- PlanAction : Actions
    PlanAction --> LayoutLine : LayoutAction.Lines
    LlmChatRequest --> PlanCheck : reply judged into
    PlanCheck --> OpPlan : mapped into
    ScriptPlan *-- ScriptBlock : Blocks
    ScriptBlock --> OpPlan : checks mapped into
```

| Entity | What it is | Owned by / lifetime | Relates to |
|---|---|---|---|
| `UserSession` | Everything the bot remembers about one user: base image, edits, history, connections, the active project | `ISessionStore`; until `/drop` or a reset | `EditState`, `ServerConnectionInfo`, `ProjectRecord` |
| `EditState` | Editing intent, not pixels: crop, quarter-turns, the tilt (`ImageTurn`), filter, page format and page fit, formulas, the drawn layout and the pen | `UserSession.Edits`; replaced immutably on every edit | `StencilLayout`; replayed into an `EditRequest` |
| `HistoryStack<T>` | Two bounded lists; every step returns a new stack plus the snapshot to apply | projected from `EditHistory`/`EditRedo` per call | `EditState` |
| `StencilLayout` | The JSON the CLI's `--layout` consumes, in image pixels | `EditState.Layout`; written to a workspace file per render | `LayoutLine` |
| `LayoutLine` | One polyline with color, thickness, point size, style and fill | inside a `StencilLayout` or a `LayoutAction` | `LayoutPoint` |
| `ServerConnectionInfo` | One remembered server: URL, session token, the connect credential, TLS flag | `UserSession.Connections`; until `/disconnect` | a server client is rebuilt from it per call |
| `ProjectRecord` | The protocol's project record; `Version` is the LWW counter | returned by `IStencilServerClient`; the active one flattened into `UserSession` | `ProjectFull`, the create and update requests |
| `StencilProject` | The portable `.stencil` bundle: name, metadata, original image bytes, the raw layout | built and parsed by `StencilProjectFile` | `EditState` via `ProjectLayoutMapper` |
| `PlanCheck` | Core's verdict on one reply, kept raw, plus the CLI's registry fingerprint | returned by `IStencilCli.PlanCheckAsync` | mapped into an `OpPlan`; fingerprint checked by `OpRegistryAsset.Matches` |
| `OpPlan` | A validated model reply: text, actions, `OpVariant`s, an optional `AskCard` | mapped by `OpPlanParser` from core's verdict; one turn | `PlanAction`; canonical is `common/config/llm/opRegistry.json` |
| `PlanAction` | The op-plan action union, one record per `Op` | inside an `OpPlan` | dispatched through `OpRegistry.HandlerFor` |
| `ScriptPlan` | One `.stc` as the CLI lowered it: diagnostics, the CLI's registry fingerprint and, without an error, one `ScriptBlock` per `@source` | parsed from the `--script-plan` envelope; one `/script` run | the envelope is `cli/CONTRACT.md` §4.3; fingerprint checked by `OpRegistryAsset.Matches` |
| `ScriptBlock` | One block's source, its kind and core's verdict on each chunk | inside a `ScriptPlan` | each check mapped by `OpPlanParser.MapScriptChunk` |
| `ReplyPictureStore.Entry` | One reply's kept pictures and clips (a clip's bytes as it came), the §14.3 source name and the open project's server, under an 8-hex id the picture buttons carry | `ReplyPictureStore`, in memory; evicted after an hour, past 4 per user, 256 in all or 128 MiB, oldest first | `ReplyPicture`; acted on by `PictureService` |
| `LlmChatRequest` | The system prompt, the replayed history, the server URL/token and the picked `LlmOptions` | built by `PromptService.BuildTurn`; one per model round | mapped by an `IProviderMapping`; persisted as a `ChatDocument` |

## Patterns

| Pattern | Where | Notes |
|---|---|---|
| Ports & Adapters | `Domain/Abstractions/*` ← `Infrastructure/*` | the rings themselves; the tests swap every port for a `Doubles/Mock*` |
| Adapter | `CliArgvBuilder`, `CliOutcomeParser`, `ProcessStencilCli`; `OpPlanParser.Map` | a typed `EditRequest` to the CLI's documented flags and back |
| Command | `HistoryStack<EditState>` via `EditSessions.WithHistory`; the `OpHandler` on each `OpDescriptor`, run on `PlanActions` | undo restores a whole `EditState`; each op-plan action is one executable entry |
| Strategy | `HttpLlmClient` → `IProviderMapping` | one wire shape per provider, selected by table lookup |
| Chain of Responsibility | `MessageRouter.chain`; the fetch guard `RemoteImageUrl.ValidateAsync` → `LayoutFetcher` → the CLI's scheme guard | each link claims or declines; link order is the precedence |
| Actor | `UpdatePump` lanes keyed by `UpdateRouter.LaneOf` | a user's updates run one at a time in arrival order; a waiting lane holds no worker; an overfull lane drops the update |
| Repository | `ISessionStore` → in-memory or Redis | chosen in `AddStencilInfrastructure` |
| Mediator | `CommandHandlers` over its owned feature objects (`PromptCommands`, `ProjectCommands`, `DrawCommands`, `ScriptCommands`, `SourceCommands`, …); `PromptService` over its history, turn builder and plan executor; `UpdateRouter` over the gates and routers | the services never talk to each other or to the chat |
| Table-driven dispatch | `CommandHandlers._routes` keyed by `BotCommands.Canonical`; `OpRegistry.Ops` → `HandlerFor` | the prompt is assembled from the same entries the executor dispatches on |
| Hosted loop | `SyncWatcher`, `WorkspaceJanitor` | `BackgroundService`s; a stop cancels and awaits both, for up to the host's 30 s |
| Fixture walker, Golden pin | `*FixtureWalkerTests`, `SharedOutcomeFixturesTests`, `SharedArgvFixturesTests`; `TextGoldenTests`; `MockStencilCli` replaying `planChecks.json` | the shared corpora; byte-exact user-facing text; core's verdicts recorded once |

## Design

- **An update.** `UpdatePoller` asks Telegram for new messages and button taps only, so an edited
  message — no new request — never arrives; `UpdateIntake` reads nothing else from an update and asks
  `UpdateRouter.Admit` on the polling loop — the allowlist, unless the command `IsUngated`, and
  the only place it is asked — so an unlisted sender's update never takes a pump slot. `UpdatePump` puts each admitted update in the sender's lane (a `STOP_TOKEN` tap takes
  none, since the turn it cancels heads its own). `UpdateRouter` runs under `ErrorGuard`,
  buffers album members into `AlbumRouter` (a settled album is queued on the sender's lane like
  any update), takes `UserGate`, on a user's first update since start re-registers a chat whose
  session is `SyncEnabled` with `SyncRegistry`, then walks `MessageRouter`; a verb is
  looked up in `CommandHandlers._routes`, a tap goes to `CallbackAction`.
- **A photo turn.** An upload is downloaded through a capping stream into `UserWorkspace`, which
  resets the session. A render replays `EditState` as an `EditRequest`; `ProcessStencilCli`
  parses the `wrote` line into a `RenderResult`; the layout file a render wrote, a result once
  sent or uploaded (variant takes, frame picks and album photos included), a render once encoded
  for the model (the edge map, the continuation snapshot) and a scrape once sent or adopted are
  deleted, the janitor only sweeping what a failure left. `/crop` answers a
  spec `CropSpecResolver` (the port of core's `cropSpec.cpp`) refuses — malformed, an edge outside
  the image, an overflowing ratio — with the crop help and stores nothing. Every mutating command
  pushes the previous state onto the history.
- **A tilt.** `/tilt` and the plan's `tilt` compose an `ImageTurn` (the port of core's
  `turnGeometry.cpp`) about a pixel of the shown view, turning the drawn lines along and stopping
  where one would leave the picture (`TurnLines`); a quarter turn or a flip turns the stored turn
  with the picture, a crop keeps it, and a render hands it to the CLI as `--tilt`/`--tilt-at`,
  the pivot solved from the turn's shift. A project layout carries it as `imageTurn`. `/rotateline`
  turns one drawn line alone under the same stop (`TurnLines.EditOne`), the picture untouched.
- **An LLM turn.** `/prompt` or chat mode calls `PromptService` under `LlmGate`; `BuildTurn`
  replays the history plus the contour edge map, and `ILlmClient` posts through an
  `IProviderMapping`. `OpPlanParser` hands the reply to `IStencilCli.PlanCheckAsync` — core
  extracts, validates and normalizes it under the bot's surface — and maps the verdict onto
  `PlanAction`s in core's words. `PlanExecutor` pre-flights the whole plan (forbidden ops, the
  `openUrl` user-echo guard — `UserEcho`'s whole-word read of the turns the user typed in this
  session, never one seeded from a chat document, the assistant's, the continuation note or the
  labels of a tapped ask card (`AskCardTaps` → `CommandHandlers.AskAnswerAsync`, a retry of it included); a
  script's own text is read the same way), then applies each action through `OpRegistry.HandlerFor` onto
  `PlanActions`' groups, which fold onto the `EditingService` methods the slash commands use, `PlanFrameMapper` re-mapping coordinates. An
  `AskCard` becomes an inline keyboard.
- **Reply pictures.** Each mapping reads its wire's pictures by `llm-providers.md` §6.6 —
  inline base64 or a `data:` URL only, checked against `replyImages`, the rest dropped and
  counted; `PromptService` drops one whose header does not read or passes `maxSide`, adds the
  dropped line to the warnings, and skips the plan check for a reply of pictures alone.
  `PictureCommands` sends them under the text — one photo with its keyboard, or one media group
  (which carries no keyboard) followed by a `Picture n of m` keyboard message each — after
  remembering them in `ReplyPictureStore`. A reply holding a clip (§14.6) sends each item alone with
  its keyboard, the clip as it came: a GIF by `sendAnimation`, an MP4 by `sendVideo`, a WebM by
  `sendDocument`, since Telegram's clients play no WebM as a video. A clip's size is read from its
  container header; an MP4 or WebM whose header does not say skips `maxSide`. The menu's Download
  entries (§14.2) have no bot button: Telegram already offers every sent file for download. A `pic:` tap names the entry and the picture: **Open
  & replace** adopts it as the working image as an upload does; **Save a copy** saves at the open
  project's server while still connected, else locally; **Save as project ›** swaps in the
  destinations keyboard (Locally, each connected server by host, Back). Locally is the bot's
  store, the chat: a `.stencil` bundle sent as a document; a server save creates a new project
  named free among that server's, leaving the session untouched. On a clip each acts on its first
  frame, taken through the CLI's video path (`EditingService.ClipFrameAsync`, `-i clip -f 0`, the
  clip and the frame scratch files discarded on every path; the CLI reads a GIF as a video too);
  where the CLI yields none — no `ffmpeg` on the bot's host — the tap answers with `ClipNoFrame`
  saying why and changes nothing.
- **A script turn.** `/script <text>` or an uploaded `.stc` is written to a temp file in the
  workspace and lowered by `--script-plan` with `--plan-surface bot`, so every chunk arrives
  judged; the planner treats it as a chat user's script (no local `@layout`, no loopback
  fetches). An envelope whose `registry` pair is not the bot's own, or that names none, is refused
  whole, as a skewed `--plan-check` is. An error diagnostic ends it — nothing runs. Otherwise each chunk takes the model
  plan's mapper, pre-flight and executor. A local path, directory or glob block is refused. A
  session with no image is asked for one first unless a statement — split at a newline or a `;`
  outside strings and comments, as the `.stc` contract does — opens a `@source` block.
- **Save and sync.** `/save` renders, merges `EditState` into the active project's layout JSON
  and updates it guarded by `ActiveProjectVersion`. A 409 re-reads the project and hands its
  lines, the session's and the previous pass's peer lines (`seen`) to `IStencilCli.MergeLinesAsync`
  — core's `mergeLines` through `--merge-lines` — then retries at the server's version over the
  server's layout; the bot keeps its own filter, rotation and page fields. Six tries, the
  browser's bound; a 409 after them is the conflict reply. The merged lines become the session's
  together with the version that names them, and a merged save re-renders the result before the
  upload. A version is adopted only with the layout it names: a metadata write, or the re-read
  after the result upload, adopts the server's version only when no peer wrote in between, else
  the stored one stays and the next save meets the peer's 409. `/fetch` opens an id with one
  `GET /projects/{id}` and walks the listing only for a name (a tapped project row, like a picture's
  destination button, names its server by `CallbackTokens.ServerKey`, a key of its URL that no
  reordering of the connections moves, and asks that server alone), rebuilding the state with
  `ProjectLayoutMapper.ToEditState`; the original is downloaded again only when its
  `originalHash` changed. `SyncWatcher` polls each `/sync`ed chat under the user's gate, skipping
  a user whose gate is busy until the next tick and logging a user's failed pull without
  stopping the rest; a mutating edit on a synced project auto-saves the render it just sent.
  Clients are rebuilt per call from `ServerConnectionInfo`, re-minting from `Credential` when the
  token goes stale; a re-minted token is written back to the connection, so the next call does
  not mint again, and a client still holding the token it was built with costs no session read. The assistant's context line lists one page of 21 per server.
- **A connect.** `/connect` → `RemoteImageUrl.ValidateServerUrlAsync` refuses what the
  `serverTarget` policy refuses, and loopback / private hosts too unless `AllowPrivateServers`.
  The handshake probes the token, re-minting once from the credential on 401/403. Every server
  client dials through `GuardedConnect` with `RemoteImageUrl.ServerAddressGuard` — the same
  verdict for the address actually connected — with no proxy and no redirect followed; a host
  with no allowed address is refused, one whose allowed address does not answer is unreachable,
  and a reply past `HttpClient.Timeout` is a timeout, each a sentence in the chat. A looping or
  unbounded cursor, or pages past the reply cap together, fail a listing, never truncate it. The
  `stencil-server` LLM provider dials a server the user connected through the same guard; only
  the operator's own `STENCIL_LLM_SERVER_URL` uses the unguarded client.
- **A fetch.** `/url` → `RemoteImageUrl.ValidateAsync` (http(s) only, no percent-escaped host; every resolved address
  passes `IsBlockedAddress`, the table's `fetch` policy), then the CLI fetches. `/layout <url>`
  goes through `LayoutFetcher` with the same predicate; `/sourcesite` scrapes through the CLI into
  a per-user scratch directory.
- **Sessions.** `UserSession` carries paths; bytes live under `UserWorkspace`, and the open project's
  layout once: its lines in `Edits`, the rest as fetched in `ActiveProjectLayoutJson`
  (`ProjectLayoutWriter.SessionBase` empties its lines, which every save writes again), and
  `WorkspaceJanitor` prunes files no session references. The bounded LLM history stays in `PromptService`; with `SaveChats` it is
  mirrored as a `ChatDocument` into the active project's chat file.
- **Composition.** `BotComposition.AddStencilBot` registers every ring and the hosted loops;
  once started, `OpPlanParser.RegistrySkewAsync` logs a CLI built from another registry, and
  `OpPlanParser.ParseAsync` refuses every verdict such a CLI gives and `OpPlanParser.CheckScriptRegistry`
  every script it lowers, as mcp does.

## Concurrency

`UpdatePoller`'s `getUpdates` long poll hands each update to `UpdatePump`, which detaches it onto a fixed
pool of workers: one serial lane per user, so a user's updates run one at a time in arrival
order and a waiting lane holds no worker. Handlers are async all the way down; the CLI, ffmpeg
and the LLM are I/O awaited on the pool. The hosted loops (`SyncWatcher`, `WorkspaceJanitor`)
run beside the pump, and Ctrl+C, SIGTERM or SIGQUIT cancels the host's `ApplicationStopping` token every
handler carries; a loop that faults stops the host, and the bot exits with code 1. State is per process: the bot is single-instance by design, so `UserGate`, the lanes
and every semaphore below hold for one process only, whichever session store is configured.

| Owner | Runs on | Shares | Guard | On overflow or teardown |
|---|---|---|---|---|
| `UpdatePoller` (`Telegram/Api/UpdatePoller.cs`) | one task `Program` starts and awaits after the host stops | the update offset | awaits each update through `UpdateIntake` in order, so a full pump holds the poll back; a failed poll backs off from 1 s, doubling to 30 s, or for Telegram's `retry_after`; a poll silent past `PollDeadline` (45 s) is abandoned and re-sent, and the client's sockets carry TCP keepalive, so a dead connection never holds updates for the client's 100 s `Timeout` | shutdown cancels the poll and confirms the offset of every update handed over, so none runs again on the next start |
| `UpdatePump` (`Bot/UpdatePump.cs`) | `STENCIL_BOT_UPDATE_WORKERS` (32) worker tasks; the Stop tap on a task of its own, off every lane | the lanes and the ready channel | `_lanes` lock; `UpdateQueueCapacity` (256) process-wide slots, a full pump holding the poller back, the Stop tap included; `MaxPendingPerUser` (64) per lane; only an update `UpdateIntake` admitted takes a slot | a full lane drops the update and logs it; dispose stops intake and waits up to `ShutdownDrainTimeout` (10 s) |
| `UserGate` (`Telegram/Access/UserGate.cs`) | the message and callback routers, the album flush, the sync poller | one user's session read-modify-write, a save across all its merge passes | a `SemaphoreSlim(1)` per user, never nested: the album buffer and the Stop tap run outside it; the sync poller only tries it | a gate is forgotten once its last holder leaves |
| `AlbumCollector` (`Telegram/Intake/`) | a settle task per album group, whose flush is queued on the user's lane | the group's photos | the group lock; a flushed group is marked under it, so a late photo starts a new group | cancellation drops the buffered group unflushed |
| CLI spawns (`Infrastructure/Cli/ProcessStencilCli.cs`) | the calling handler | the process budget | `STENCIL_BOT_MAX_CONCURRENT_CLI` (one per CPU) awaited slots; a per-run deadline | a run past its deadline is killed |
| ffmpeg (`Infrastructure/Media/FfmpegImageDownscaler.cs`) | the calling handler, outside the CLI semaphore | — | the CLI's per-run deadline | a failure keeps the original image |
| `AccessGate` (`Telegram/Access/AccessGate.cs`) | the polling loop; the refusal send runs unawaited | the last refusal per unlisted id, the window's reply count | a lock over both | a refused id is answered once per `STENCIL_BOT_REFUSAL_WINDOW_SECONDS` (300), and at most 100 ids per window in all; past 1024 ids the expired ones, else the oldest, are evicted; a failed send is logged, never thrown |
| `ReplyPictureStore` (`Application/Llm/Pictures/`) | prompt turns and picture taps | the kept reply pictures | one lock over the list and the id map | an hour's TTL, 4 entries per user, 256 entries or 128 MiB in all, oldest evicted first; nothing survives a restart |
| `LlmGate` (`Domain/Llm/LlmGate.cs`) | prompt and chat turns | in-flight model calls | `STENCIL_BOT_MAX_CONCURRENT_LLM` (8) slots, taken without waiting | over the cap the turn is refused at once |
| `SyncWatcher` | a hosted loop | synced users' sessions | `UserGate.TryAcquire` per pull; a busy user waits for the next tick | a user's failure is logged and the tick goes on; SIGTERM cancels and awaits it |
| `SessionCache` (`Infrastructure/Sessions/`) | session loads and saves on every lane, the janitor | the sessions last read or written | one lock over the map, the recency list and an epoch every write moves, so a read begun before a write never keeps what it read | 1024 sessions or 64 MiB of their JSON, least recently used first out; a failed or cancelled save forgets its user |
| `RedisClient` (`Infrastructure/Redis/`) | session loads and saves on every lane | one connection | a `SemaphoreSlim(1)`: one command at a time, each under a 5 s timeout and the caller's token | a cancel or timeout drops the connection; a wire failure on a reused one is retried once on a fresh one; dispose closes it |
| `WorkspaceJanitor` | a hosted loop | the workspace files | prunes only files older than `WorkspaceTtl` that no session references, so a render in flight survives | SIGTERM cancels and awaits it |

## Rules

1. **The CLI is the pixel engine.** Located `STENCIL_CLI` → `cli/zig-out/bin/stencil` → `PATH`,
   run with `NO_COLOR=1` and `STENCIL_FETCH_STRICT=1` (the CLI keeps `RemoteImageUrl`'s loopback
   refusal), every argv led by `--no-launch-links` (a launch link a chat hands over is refused,
   never opened as a server), its stderr parsed. `--confine-output` refuses an absolute path, so the
   child is spawned *in* the output's folder with only the leaf name, and the relative paths it
   prints are re-rooted on the way back and kept only when they resolve inside the run's own
  output directory through no link, since a scraped page can make it print a forged `wrote` line. `--script-plan`, `--plan-check` and
   `--merge-lines` carry no `--confine-output`: they write nothing and print their envelope on stdout.
2. **Core judges every plan.** The bot validates none itself: a model reply goes through
   `--plan-check`, a script chunk arrives judged, and the mapper only types core's normalized
   result and shows its `message`.
3. **One base image + a replayable edit state** per user; every render replays `EditState`
   through the CLI, so results are reproducible and the layout exportable. A `.stencil` maps to
   and from the same `EditState`.
4. **One command vocabulary, one copy deck.** `botCommands.json` drives the dispatch table, the
   Telegram `/` menu, `/help` and the README's generated tables; `botStrings.json` holds every
   reply, button label and callback token. Both are `<EmbeddedResource>`s pinned by goldens.
5. **Fail closed.** `STENCIL_BOT_ALLOWED_USERS` gates everything but `/start` and `/help`, before
   the update takes a pump slot; an unlisted caller gets one sentence per refusal window, the id
   goes to the log.
6. **Bounded and single-instance.** One user never holds more than one worker; every outbound
   call carries a timeout and every read a size cap, and every reply is disposed on every path; a
   CLI run past its deadline is killed. A per-user map drops its entry when the work that added it
   ends, keys only allowlisted ids (`SyncRegistry`), or carries a cap (`AccessGate`, the prompt
   history, `SessionCache`). The locks are per process, so the bot runs as one instance.
7. **Sessions** live in Redis when `REDIS_URL` is set, else in memory — tests need neither (the
   Redis store's suite runs over an in-process fake). A stored session has no expiry and keeps its
   server tokens as plain JSON: that Redis sits inside the trust boundary, as it does for the Go
   server. A value the store cannot read — corrupt, of another schema, or longer than one reply may
   be — starts the user afresh, and the next save overwrites it; a save past that reply cap sheds
   the oldest undo and redo snapshots until it fits, and is refused when none are left. The Redis
   store parses a user's value once and serves the later reads from `SessionCache`, and
   sends no save equal to what it last read or wrote — sound because the bot is the one writer of
   its keys; a value it could not read is never cached.
8. **Provider, URL, model and token come from the operator's environment**, never from a chat
   message; `/chatapi` is a picker over `STENCIL_LLM_PROFILES`.
9. **One model round per turn**; one image per turn (an album is one run per photo); `save` goes
   through the server because the bot keeps no local project store.
10. **Packages are project-local** (`nuget.config` → `bot/packages/`), lockfiles committed, CI
    restores `--locked-mode`; no globally installed tooling.
11. **Background loops are hosted services** so SIGTERM cancels *and awaits* them.
12. **A namespace is its folder**, except a partial class split into feature subfolders
    (`Editing/CropSpec/`): every part keeps the class's namespace.

## Tests

Offline by construction: the REST client and the Bot API client run against a stub `HttpMessageHandler` and loopback
sockets (a 3xx never followed), services against `Doubles/`, the background loops on injected
clocks, the update pump's lanes on gated handlers. The Bot API suites pin each method's URL and
snake_case body, an upload's multipart parts and raw-UTF-8 file name, the reply envelope's errors, a
timeout — a stalled reply body included — told apart from a cancellation, the flood-wait retry, and
the poller's offset, back-off and shutdown confirmation. `RedisClient` runs against an in-process RESP2
server on a loopback port: AUTH and SELECT once per connection, a restart redialled, a timeout and a
cancel each dropping the connection, and the connection closed on dispose. `RespWire` reads seeded random
bytes — the shared reply corpus's wires, mutated — and either refuses them with an `IOException` or reads a
reply inside its caps that reads the same from its canonical form and from a stream handing out a few bytes a
read. `BenchTests` are opt-in and assert only ratios.

Plans are judged offline by `MockStencilCli`, which replays core's verdict per reply from
`Doubles/planChecks.json`; a reply without a recording fails its test. The op-plan walker feeds
`generated/normalized.json`'s bot results through the typed mapper. With `BOT_TEST_CLI` set,
`PlanCheckCliParityTests` prove the live CLI judges every case as recorded and embeds the bot's
registry. A save's merge runs offline on `MockStencilCli`'s `mergeLines` in miniature;
`CliMergeLinesTests` prove the live `--merge-lines` merges every case as it does.

The fixture walkers replay the shared corpora under `common/fixtures/` through the real parsers,
measured divergences pinned in `FixtureOverrides.json`; `SharedOutcomeFixturesTests` replays
`common/fixtures/cli/outcome.json`, `SharedArgvFixturesTests` builds every request of `common/fixtures/cli/argv.json` (shared with mcp) through `CliArgvBuilder`, and `ServerCorpusTests` holds the REST client to the server wire corpus `common/fixtures/server/`. The script suites run a canned `--script-plan` envelope
through the real `ScriptService`, proving a lowered plan takes the op-plan route.
`TextGoldenTests` pins every reply, keyboard label, callback token and menu entry byte-exact;
`LayerBoundaryTests` pins the ring order and `CompositionRootTests` resolves the whole DI graph.
