# CLI architecture

The system-wide design — the parity contract, canonical data, the layer model, the pattern vocabulary — is in the root [`ARCHITECTURE.md`](../ARCHITECTURE.md); the argv + stderr contract the mcp and bot adapters parse is [`CONTRACT.md`](CONTRACT.md).

```mermaid
graph TD
    subgraph CLIP["cli/ (Zig)"]
      ARGS["src/args.zig"]
      PIPE["src/pipeline.zig"]
      COREZ["src/core.zig"]
      IO["image · video · net · layout"]
      REPL["src/console/"]
    end
    CORE["core/"] -->|"cliApi.h"| COREZ
    ARGS --> PIPE
    PIPE --> COREZ
    PIPE --> IO
    REPL --> PIPE
    REPL -.->|"REST + TCP"| SRV["server/"]
    MCP["mcp/"] -->|"spawn"| PIPE
    BOT["bot/"] -->|"spawn"| PIPE
```

The C++ core does every pixel/geometry transform, recompiled from the list in `build.zig`; Zig
owns I/O, codecs (stb_image), video (ffmpeg), HTTP (`std.http`) and JSON.

## Layers

`core.zig` (+ `core/`), `json/`, `report/` and `imageHeader/` → `args.zig` (+ `params/`) → `net.zig` (+ `net/`,
`pair/`, `server/`, `safety/`) → ops (`pipeline/`, `script/`, `media/`, `inspect/`, `scrape/`,
`clipboard/`) → `llm/` → `console/` (+ `project/`, the session's file bridge) →
`app/` → `main.zig` and `bench/`. `app/layerLint.zig` holds every import to its own layer or one to
its left, the presentation layer also reaching `app/`, beyond the frozen allowance it lists, which
only shrinks. **Only the presentation layer may write to a terminal.** `app/lint.zig` names it: the
files `main.zig`, `args.zig`, `console.zig`, `project/cli.zig` and the sink `report/report.zig`,
and everything under `app/`, `bench/`, `console/` and `params/`. Every other file
reports through `report/report.zig`; the lint fails on one that calls a `logo` print or writes an
ANSI escape, on an `error: `/`note: ` prefix spelled outside `app/logo/severity.zig`, and on a
private alias or import nothing reads.

## Where things go

| Path | Holds | Rule |
|---|---|---|
| `build.zig`, `build.zig.zon` | the build and the pinned stb dependency | the core file list matches `STENCIL_CORE_SOURCES` |
| `build/pair.zig` | the `-Dpair` build: libdatachannel, its pinned libjuice, usrsctp and plog, and mbedTLS as static libraries | every source is a lazy, hash-pinned `build.zig.zon` dependency; data channels only; on wherever the console runs |
| `src/main.zig`, `help.txt`, `app/` | the entry point, `--help`, the presentation ring and the source lints | the console's strings and skins are named in `app/messages.zig` and `app/skin/`, pinned in `tests/pins/` |
| `src/report/` | the report sink every layer below the console prints through | a one-shot line is spelled at its call and pinned by `CONTRACT.md` and `common/fixtures/cli/` |
| `src/imageHeader/` | `sniff.zig`, the one image-header size sniff (PNG/GIF/BMP/JPEG/WebP) the scraper's filter, `--probe` and the pairing host's chat pictures read, and `clipSize.zig`, a reply clip's frame size from its container (GIF screen, MP4 `tkhd`, WebM `PixelWidth`/`PixelHeight`) | pure bytes in, no I/O; walks `common/fixtures/imageHeader/` |
| `src/json/` | the one guarded reader for JSON another program wrote, the integral-number writer, and `constants.zig`, the shared caps of `common/config/constants.json` read at compile time | a number is clamped to its type before any cast; nothing else keeps a member getter of its own |
| `src/args.zig` + `params/` | `Options` + `Mode` and the argv loop; `params/uri.zig` reads a launch URI (`contracts/launch/launch-uri.md`) over the words of `params/uriKeys.zig`, its values read in `params/uri/` as `query.js` reads them (JS `Number()`, the WHATWG UTF-8 decode), and `params/uriExpand.zig` turns one into the flags it stands for | the flag surface is `CONTRACT.md`; `tests/help_flags_test.zig` scans every parser file; the words are pinned to `common/config/launchQuery.json` and the parser to `common/fixtures/deepLink/launchQuery.json` |
| `src/pipeline.zig` + `pipeline/` | the one-shot orchestration | headless; reports through `report.zig` |
| `src/script.zig` + `script/` | the `.stc` modes, including emit for another surface (`emit/`) | the core owns the language; this owns files, pixels and output |
| `src/core.zig` + `core/`, `media/` | the core bridge over the hand-written ABI sheet `core/cApi.zig`, codecs, page policy, layout JSON, the ffmpeg frame grab and ffprobe read | `cApi.zig` is pinned to `core/cliApi.h` by name and arity (`tests/config/capi_drift_test.zig`); the decoder TU stays narrowed (`STBI_NO_*`, `STBI_MAX_DIMENSIONS`) with UBSan on; `media/decodeGuard.zig` bounds what stb may read; ffmpeg and ffprobe read only a local file (`media/remoteVideo.zig`) |
| `src/net.zig` + `net/` | the **one fetch guard** over the embedded `common/config/net/blockedRanges.json`, the pinned server dial, the bounded fan-out, the watched call | every outbound URL passes `net.zig`; nothing keeps its own address list or waits on a host without a deadline |
| `src/safety/` | output-path confinement, the one capped reader for a report mode's document, the one sanitizer for untrusted text, child spawning without `STENCIL_LLM_*` or server tokens — a helper under a deadline and output caps, an app launched and left to run | `..` always refused; absolute or symlinked escapes refused under `--confine-output`; every helper is killed at its deadline; a URL or name a page, server or peer chose reaches a stderr line only through `sanitize.shownUrl` or `shownLine`, on one line |
| `src/console.zig` + `console/` | the REPL: session, `commands` (+ `commands/verbs.zig`), `handlers/` (`handlers/apps/` opens the other apps), `remoteEvents/` (the server feed and the linked `.stencil` file), `render/`, `screen/` (the TUI) | grammar is parsed in `commands.zig` and executed in `handlers/`; a model's or server's text prints through `render/inert.zig`; an app is started through `safety/child.zig`'s detached launch |
| `src/console/llm/` | the console's assistant: a `/prompt` turn (`run.zig`), its plan (`plan.zig`), the reply's pictures and clips written free-named in the working directory (`pictures.zig`) and `/picture` (`picture.zig`) | a picture is never fetched, written through a link or over a file; the files' names are `llm-chat.md` §14.3's; a clip is written as it came and opened or saved by its first frame through the ffmpeg frame grab; a server save that fails deletes the project it created, the one project the cli ever deletes |
| `src/console/line_edit/` | the raw-mode line editor and the hidden secret read, over `screen/` | TTY only; piped stdin takes the plain reader; nothing below the console imports it; the wrap and the cursor count display columns, by the one width table `render/ansi/scan.zig` keeps |
| `src/clipboard.zig` + `clipboard/` | `/paste` + `/copy` over the per-OS shell helpers | |
| `src/llm.zig` + `llm/` | the provider `Config`, the embedded `providers.json`, `wire/` (one mapping per provider, and `replyImages.zig` over `replySniff.zig`, a reply's §6.6 pictures and clips checked against `replyImages`), the transport (a reply buffered up to `providers.reply_read_cap`: `reply.maxBytes` plus one `maxClipBytes` clip as base64), `plan/` and `--plan-check` | the validator is core's; nothing here re-checks a key; a key is never printed and is zeroed when dropped |
| `src/scrape.zig` + `scrape/` | `--source-site` and `regex_shim.c` for `--source-name` | adapter-only, no `core/` involvement |
| `src/project.zig` + `project/` | the `.stencil` codec and session bridge; the one-shot front, `--prompt` included | |
| `src/server/` | the collaboration-server client and `tokens.zig`, which credential a URL is dialled with | follows `server/internal/protocol`; a token is never printed; a pair address goes to its tunnel (`http.zig`, `edit.zig`) |
| `src/pair/` | direct pairing (`contracts/pair/`): `wire/` frames and caps, `codes/` the signalling codes and verification, `host/` the store, responder and shared chat, `guest/` the tunnel, focus and chat events, `link/` endpoints, loopback and libdatachannel's C API (`rtc.zig`, hand-written), `run/` the pairing and its pump | `config.zig` reads `common/config/pair.json` at compile time (`table.zig`); walks `common/fixtures/pair/`; never writes a terminal |
| `src/console/handlers/pair/` | `/pair` and what the prompt boundary does with a pairing: join, follow, guests coming and going, the shared chat (`chat.zig`) and a guest's turn in it (`guestTurn.zig`), a viewer's lock (`lock.zig`), the end | a pair address joins `servers` but never `known_servers`, a launch link or the assistant's context, and `/connect` refuses one |
| `src/inspect.zig` + `inspect/` | `--probe`, the project report modes and `--merge-lines` | one JSON document on stdout, only on success |
| `src/bench/` | the opt-in `zig build bench` | ratio assertions only |
| `tests/` | suites and rigs, `config/*_drift_test.zig` cross-checks, `pins/` text goldens, `fixtures/` | a suite sits in the folder of the `src/` area it covers; `test_root.zig` names every `*_test.zig`, and `tests/test_registration_test.zig` fails on one it does not |
| `scripts/tui_smoke.py` | the manual pseudo-terminal smoke check for the TUI | not in CI |

## Entities

```mermaid
classDiagram
    Canvas *-- Rgba8 : one input, one block
    Canvas --> Edit : applyOp
    Options --> Rgba8 : pipeline.run acquires
    Layout --> Rgba8 : drawLayoutDoc
    Session *-- EditState : history
    Session --> Rgba8 : original, working
    Session o-- Client : servers
    Session o-- EditConn : events
    Session *-- Pairing : pair
    Pairing *-- Tunnel : guest end
    Pairing *-- Host : host end
    Client --> Tunnel : pair address
    Command --> Session : handlers apply
    Plan *-- Action : actions
    Plan --> Session : runPlan
    Project --> Session : loadInto, saveInto
    Session *-- Config : llm_cfg
    Config --> Request : buildRequest
    Request --> Plan : postJson, parsePlan
    <<union>> Action
    <<union>> Edit
```

| Entity | What it is | Owned by / lifetime | Relates to |
|---|---|---|---|
| `Options` (`params/options.zig`) | One invocation's flags and server tokens; `modeOf` derives its `Mode` | `main.zig`, the process | Read by each mode's runner |
| `Rgba8` (`media/image.zig`) | A decoded RGBA8 buffer, the only pixel type the core transforms | The caller's allocator | Read by every step |
| `Layout` (`media/layout.zig`) | A parsed layout document: dims, filter, page, lines held to core's layout caps | Its own arena, per run | The browser's layout payload is canonical |
| `Session` (`console/session.zig`) | The console's working document: original, undo stack, view, servers, LLM `Config`, attachments, chat | The console or the one-shot front, for the process | Holds `EditState`, `Client`, `EditConn`, `Config` |
| `EditState` (`console/session/state.zig`) | One undoable snapshot: mirror, rotation, crop, tilt, filter, lines JSON | `Session.history`, capped | The browser layout model is canonical |
| `Command` (`console/commands.zig`) | A parsed console line, yielding a `Verb` or a transform | One dispatch | Routed into `handlers/` |
| `Plan` (`llm/plan/model.zig`) | A validated op plan: reply, actions, variants, ask, warnings | Its own arena, one turn | `common/config/llm/opRegistry.json` is canonical |
| `Action` (`llm/plan/model.zig`) | One normalized op, one union variant per registered op | Its `Plan`'s arena | Pinned 1:1 onto the registry at comptime |
| `Project` (`project/shape.zig`) | A parsed `.stencil` document: metadata, encoded original, layout, chat | Its own arena | The browser's `.stencil` writer is canonical |
| `Client` (`server/rest.zig`) | One server connection: origin, session token, what the credential proved to be | `Session.servers` or one one-shot run | Re-mints once on a stale session |
| `Pairing` (`pair/run/pairing.zig`) | One direct pairing: role, state, the host or guest end, open invites and the WebRTC hand-over, its pump thread | `Session.pair`, created at the first `/pair host`, `invite` or `join`, destroyed with the session | Holds `Host` and `Tunnel`; found by `pair/run/exchange.zig` |
| `Host` (`pair/host/host.zig`) | The host's end: each guest's endpoint, its hello and tokens, the shared `Store` and the focus it leads to | Its `Pairing`, while hosting | Answers through `pair/host/responder.zig` |
| `Tunnel` (`pair/guest/tunnel.zig`) | A guest's end: hello, requests as streams, the silence timeout, the host's events and focus | Its `Pairing`, while hosting (the own guest) or joined | What a `Client` at the pair address runs over |
| `EditConn` (`server/edit.zig`) | The read-only NDJSON events subscription on the raw-TCP edit port | `Session.events`, while a project is synced | `pullAction` decides what a peer's edit means |
| `FileLink` (`console/remoteEvents/fileLink.zig`) | The `.stencil` file `/desktopsync` shares with the desktop app, and how it looked when last seen | `Session.file_link`, until `/desktopsync off` or the file goes | `project.loadInto` / `saveInto`; `linkAction` decides save or reload |
| `Edit` (`script/decode.zig`) | One lowered `.stc` op as a union, every length already in pixels | The caller's buffer, until the next decode | How runner, console and planner read core's op stream |
| `Config` (`llm/config.zig`) | The provider configuration: provider, URL, model, key (an anthropic key with its expiry) | `Session.llm_cfg`, from `STENCIL_LLM_*`; the key zeroed when dropped | `providers.json` is canonical |
| `Request` (`llm/wire/request.zig`) | One ready call: URL, credential header, body | One round; credentials zeroed on `deinit` | Built from a `Config` |
| `Canvas` (`script/run.zig`) | One input through one block: pixels, placed `Marks`, the applied edits and a cursor | One input | `@undo` moves the cursor; a rewind replays the survivors |

## Patterns

| Pattern | Where | Notes |
|---|---|---|
| Facade over core | `core.zig` over `cliApi.h`; the package roots | Typed, allocation-free wrappers |
| Command | `EditState` on `Session.history`; `Verb` → `dispatch.handle` → `handlers/` | Every edit is a snapshot; the view is rebuilt from it, never patched |
| Strategy | `Provider` wire mappings; the injected transport, scrape and report seams | Selected by enum or fn pointer; tests swap the seam |
| Observer | `EditConn` and the linked file polled at the prompt boundary | `PullAction` is a pure decision over version, dirty and id; `linkAction` over dirty and changed-on-disk |
| Repository | `project.loadInto` / `saveInto`; the `Client` project calls | Persistence behind one bridge, shared by console and one-shot |
| Chain of Responsibility | `net.request`; `safety/confine.zig` | One guard per concern, in a fixed order |
| Adapter | `media/layout.zig`, `server/payload.zig`, `media/image.zig` over stb | The CLI never edits the layout schema, it translates to and from it |
| Pipeline | `pipeline/steps.zig`, `pipeline/tilt.zig` | acquire → crop → flip → rotate → tilt → filter → layout → thumbnail → encode; the console drives the same steps one at a time |
| Validator in core | `core/opplan.zig` over `cliApi.h`; `registry/table.zig` | core judges the reply against the embedded `opRegistry.json` and its messages print as they are; a comptime check pins one descriptor per `Action` variant |
| Traits table | `app/skin.zig` `Traits`, one row per `Skin` | Every consumer reads a field, none switches on the skin |
| Frame buffer | `console/screen/frame.zig` | A frame is one synchronized `write` |
| Proxy | `pair/run/exchange.zig` behind `server/http.zig` | A pair address's request rides the tunnel; the `Client` cannot tell it from HTTP |

## Design

- **A script run.** `--script` hands the file (or stdin) to the core and runs nothing if a
  diagnostic is an error. A block replays over each input its spec expands to, lengths
  resolving against the image as it stands. `@line`/`@rect`/`@layout` place `Marks` that stay
  vectors: a `@crop` rescales them (`core.cropChange`), a `@tilt` composes into the one turn they
  carry and turns them along, a `@rotate-line` turns the one it numbers, and a `@filter` is held there too. A `@save` draws onto a copy in
  the editors' order — the crop, the turn, the filters, then the lines — so the picture is resampled
  once and a later `@filter` never recolours a line.
- **A script plan.** `--script-plan` lowers the same stream into the `CONTRACT.md` §4.3
  envelope on stdout: `opRegistry.json` actions with lengths resolved as `--script` resolves
  them, so replaying them leaves what `--script` saves. The planner tracks the executor's
  lines, history and crop origins; what a plan cannot carry is a diagnostic.
- **A plan check.** `--plan-check` judges a reply under the `--plan-surface` schema into the
  `CONTRACT.md` §7 envelope; the exit code separates an invalid plan from nothing to judge.
- **A console script.** `/script` and `/script-run` fold the lowered ops into one state, so
  `/undo` takes the whole script back; a failing op stops the run with nothing applied.
- **A report.** `Mode.inspect` writes the `CONTRACT.md` §6 document (`--probe`, the project
  modes), each record cut to whitelisted fields.
- **A tilt** (the layout's `imageTurn`). `EditState.turn` is `{degrees, dx, dy}` over the cropped
  view, applied last at the view's own size (`core/turn.zig`, rows banded in `media/imageRows.zig`).
  `/tilt`, the plan's `tilt`, `@tilt` and `--tilt` turn the lines with it through core's `turnEdit`,
  which stops the angle at the edge; a quarter turn or a flip carries the turn (`turnQuarter`,
  `turnMirror`), a crop keeps it, and the layout writes it only when the view is tilted.
- **A line's turn.** `/rotate-line` and `@rotate-line` turn one drawn line about its own centre or a
  view pixel through core's `rotateLineEdit` (`core/turn.zig` `line`), stopped at the edge.
- **A one-shot run.** `pipeline.run` acquires an `Rgba8` (a file, `net.fetch`, a video frame, a
  blank page or a server download) and runs the Pipeline; the `wrote …` line goes through
  `report.print`, the one exit below the presentation layer.
- **A video frame.** A path whose extension `looksLikeVideo` accepts goes to ffmpeg (`--probe`:
  ffprobe first). That set is `mediaTypes.json` `surfaces.cli.video` plus `surfaces.cli.animated`:
  a `.gif` is read as a video, its frames through ffmpeg's gif demuxer, because stb's GIF reader is
  compiled out; `--probe` still reads a GIF's header. A URL is first fetched by `net.fetch` under the image policy (the guard, no
  redirects, the 64 MiB cap) into an owner-only temp file deleted after the call, and the tool
  runs with `-protocol_whitelist file` on that path, so it never dials a host, and `-format_whitelist` naming
  the container demuxers alone, so a playlist or concat script posing as a clip reads no other file.
- **A console turn.** The console is POSIX-only; a Windows build ships every one-shot mode.
  A transform pushes a copy of the current `EditState` and rebuilds the view
  (`derivedView.Base` caches mirror → rotate → crop → tilt → filter). Lines live in view coordinates and follow
  a rotate or crop through core. A recorded edit marks the session dirty and `flushSync`
  uploads at the prompt boundary.
- **A secret skin.** A skin word is caught before `verbOf`, so it has no `Verb`; it is global
  presentation state over every painted row.
- **A full-screen paint.** Each tick is one write that leaves the cursor where it found it; the
  sink strips controls from scrollback. `screen/terminal.zig` records what the console borrowed
  from the terminal and hands it back from the panic hook and the termination signals.
- **An LLM turn.** `/prompt` sends a `Request` with the working image and attachments on a
  watched worker. `parsePlan` walks the reply through core; the `Plan`'s actions run through
  `applyPlanAction` onto the same handlers.
- **A one-shot prompt.** `--prompt <text>` loads the input into a `Session` seeded from
  `STENCIL_LLM_*`, runs one turn and writes the result, or exits 1 writing nothing without a
  usable plan.
- **The anthropic session key** (llm-contract §5, §6.5). It comes from `STENCIL_LLM_API_KEY` or
  `/llm key`, is masked wherever it is typed, expires after the configured TTL and is zeroed on
  expiry, `/llm key forget` or a provider switch. It travels as `x-api-key`, never over plain
  http other than loopback; upstream error text echoing the key is dropped. No key reaches a file.
  What is zeroed: the `Config` key on expiry, forget or switch, a `Request`'s `auth` and
  `api_key` on `deinit`, and the console's line buffers after a typed key. What cannot be: the
  process environment the key arrived in, the request head `std.http.Client` serialises into its
  connection buffer, and a server `Client`'s token and credential, which are freed unzeroed.
- **A server connection.** `/connect url [token]` resolves a token into a `Client`;
  `server.tokenFor` picks each URL's token in `CONTRACT.md`'s order. A typed token is masked in
  the echo and the history (`hooks.maskOf`); a launch link's token unlike the saved one is
  confirmed first (`apps/inbound.zig`). Every exchange resolves
  the host once and dials only an address `serverTarget` admitted (`net/pin.zig`). A push is a
  version-guarded update; a 409 re-reads the project, joins the peer's lines with ours
  (`core.mergeKeep`, `session/peerMerge.zig`) and retries. Each drained `Event` goes through
  `pullAction`.
- **A linked file.** `/desktopsync` (or `/desktop sync`) links the session to a `.stencil` file
  the desktop app also has open. At each prompt boundary `fileLink.poll` writes the file when an
  edit was recorded, else re-reads it when its stat changed: the same picture's layout lands as
  one history step, another picture reloads the project. The desktop's open files are read out
  of its registry (`handlers/apps/registry.zig`), never written.
- **An app hand-off.** `/browser` builds the browser's `#stencil=` launch fragment — a server
  project by reference, else the picture and layout inline, refused when it would not fit the
  opener's argument — and `/desktop` the `stencil://` link, or writes the project file and opens
  it; both go through the OS opener (`handlers/apps/launch.zig`) or the `STENCIL_DESKTOP` binary.
- **A watched call.** The input loop runs every `net.request` on `jobCall.zig`'s worker while
  Ctrl-C is polled; a Ctrl-C stops the worker at its next Io call and waits for it, so nothing
  borrowed outlives the wait. While one thread owns the human channel, another thread's print
  is held whole (`app/logo/deferred.zig`) and landed by the owner.
- **A pairing** (`contracts/pair/`). `/pair host` starts the responder and the own guest over a
  loopback link, connects a `Client` at the pair address and shares the open picture as a host
  project the session syncs with; `/pair invite` gathers an offer and prints its code, `/pair
  accept` applies the guest's answer. An answer names no invite, so one invite waits unanswered at
  a time. `/pair join` answers an offer and prints the code to send back; once the host's welcome
  arrives the prompt boundary connects a `Client`, trying again at each boundary until one holds
  the address, and each focus the host sends is followed by fetching that project from that
  `Client` (the first one asks when the session holds a picture of its own). A focus id is one
  argument to that fetch, never part of a command line. A host leads its guests to the project its editor shows while `lead` is on. When a
  pairing ends its connection is dropped; a guest showing the host's project clears as a focus to
  null clears it, and any other picture stays, unlinked. The console keeps no local copy of a host
  project, so nothing on disk is deleted.
- **A guest's turn in the shared chat** (pair-contract §6c). `/pair chat on` shares the console's
  transcript; a guest's `POST /pair/chat` waits in the host's `Chat` — `caps.maxChatPending` at
  most and `caps.maxChatPendingPerGuest` of one guest's, the one being answered among them, one more answered 429 by the responder's route asking
  `Chat.waiting`; stopping forgets the queue — and the prompt boundary answers
  each as this console's own turn (`guestTurn.zig`) with the access its sender has by then; a
  message whose sender has gone is dropped. A guest's plan runs only `chat.guestOps`, carries no
  variants and runs only while the editor shows the shared project: any other is refused whole, the
  answer saying why, as a viewer's is. A guest's turn leaves the host's `/upload`s staged and unsent,
  and its ask card is dropped rather than shown. Its words join the transcript as a `Turn` marked
  `peer`, which the §10 echo guards never read as the user's own. While the console shares, its
  conversation rides no project (`Session.chatStored`): neither `/save` nor a server push carries
  it, and both do again once sharing stops.
- **The shared chat's pictures** (pair-contract §6c). The host's `Chat` holds each entry's pictures
  in a `pictures.Store` under random ids of `chat.imageIdPattern`, `caps.maxChatImageStore` bytes
  in all, the oldest going first while the entry keeps its id; they go with their entry and all
  go when sharing stops or the pairing ends. `GET /pair/chat/images/{id}` answers one with its type
  and `nosniff`, else 404. `POST /pair/chat` takes `{text, images}`: each `{type, data}` is sized
  (`calcSizeForSlice`) before any byte is decoded, then held to its type's signature and to the size its
  header declares (`imageHeader/sniff.zig`, within `caps.maxChatImageSide` and `caps.maxChatImagePixels`),
  as a guest holds each picture it reads and each upload it sends; the post
  owns the decoded bytes. A guest's message shows them on its entry and they are that turn's
  attachments (re-encoded PNG; one the console cannot decode is left out, said so); the host's own
  message shows its staged `/upload`s, and an answer the files it wrote — a variant, a saved
  picture — read back within `caps.maxChatImageBytes` and sent with its settled entry at the
  turn's end (`handlers/pair/pictures.zig`). A guest console reads each entry's pictures over its
  connection and saves them as `stencil-pair-chat/<linkId>/<entry>-<n>.<ext>` inside the working
  directory, one folder per pairing so a later one never writes over an earlier one's, never through
  a link that leads out (`safety/confine.zig`); a `/prompt` sends its staged uploads
  as base64, a type or size the chat refuses stopping the send here.
- **A guest's access** (pair-contract §6b). Each host-side `Guest` and the responder's `Guest` carry
  `config.Access`; the responder answers a viewer's non-`GET` request 403 before its route and its
  charge. `/pair invite view` marks the newest invite, whose guest takes it at its link; `/pair
  access <verification code> view|edit` sets the guest `/pair status` lists with that code
  (`host/access.zig`; `/pair remove` names a guest the same way), which alone is sent an `access`
  event. A guest's `Tunnel` takes the word from its welcome and those events, and `/pair
  status` names it. On the guest, `handlers/pair/lock.zig` is the one predicate — a `view` guest
  whose session is linked to its host's project — and the one reason; every way in asks it:
  `dispatch.zig` before any verb or action that edits (the key chords for paste go through it), a
  picture pasted into the line (`attachments/pending.zig`), a change the linked `.stencil` brings
  (`remoteEvents/fileLink.zig`) and the sync push (`remoteEvents/push.zig`, which also marks nothing
  dirty). What the host sends still loads: a pull and a follow never pass those doors.
- **A link's outbox and what a host buffers** (pair-contract §3–§4). `link/endpoint.zig` queues
  messages by lane — a request, its cancel and a response by stream, every other type together —
  and `flush` puts one frame of each waiting lane on the link in turn while its buffer is under
  `rtc.bufferedHighBytes`; one pong and one ping wait at most, and frames waiting that the link
  takes none of for `timing.idleTimeoutMs` end it `idle` at a tick. `wire/reassembler.zig` asks its
  owner, once a request's head is whole, whether the body is wanted (`host/access.zig` `wanted`,
  over `responder.viewerMay`): an unwanted one is dropped unbuffered and its message, marked
  `bodiless`, is answered as a viewer's. Every guest link's unfinished requests share one `Pool` of
  `caps.maxGuestBytes` (`host/guests.zig`), past which the link holding most is closed `bodyTooLarge`
  (the crossing link on a tie); a guest's unfinished responses hold as much; a host's link to a guest
  whose waiting frames pass it ends `idle`; the host's own loopback link has none of these. JSON a
  peer sends — a message, a head, a request body, a code, a reply — nested past `caps.maxJsonDepth`
  is refused before anything parses it (`wire/depth.zig`).
- **The TURN login** (pair-contract §8). `/pair turn turn:host[:port] <username>` reads the
  password through the session's hidden read (the editor's on a TTY, one stdin line when piped); a
  password typed on the line is refused, and masked in the echo and the history as a typed key is.
  The login is the session's `PairState.turn`, in allocator memory only, until `/pair turn off`,
  `turn.sessionTtlMinutes` (checked at each prompt boundary and each `/pair`) or the session's end;
  each zeroes it once the pairing has let go of it. A pairing borrows it for the next invite or
  answer (`Pairing.setOptions`). libdatachannel's C API takes an ICE server only as a URL, so
  `pair/link/ice.zig` builds `turn:<user>:<password>@<host>[:<port>]`, the login percent-encoded, on
  the stack and zeroes it once the peer connection is made. What cannot be zeroed: the copies
  libdatachannel and libjuice keep while that connection lives. A code carries the relay candidate,
  never the login.
- **A `.stencil` project.** `project.loadInto` parses a `Project` into a `Session`, keeping the
  encoded source; `saveInto` bundles that source, the current layout and its metadata. The
  shape is `{format: "stencil-project", version: 1, name, image: {dataUrl, ext, w, h}, layout, chat?}`.
- **A scrape.** The page is fetched, its media filtered by category, format and name — a source
  holding a control byte dropped — and cut to the window; `fetchPool.fetchAll` fetches them on a
  bounded pool in submission order. A dimension filter measures a pool's width at a time until the
  window is full (`scrape/collect.zig`), keeping only the window's bodies for the write.

## Concurrency

One thread owns the process: the one-shot run, or the console's input loop with every paint,
`EditConn` poll and handler. Concurrency comes from `std.Io.Threaded` tasks the Io owns (the
watched call, each request's deadline, the pinned-dial race, the fetch pool), from plain
`std.Thread`s that `media/imageRows.zig` joins before returning, from a pairing's pump thread and
the WebRTC library's own threads, and from child processes. Io
cancellation interrupts only an Io call (a syscall the Io issued), so a worker stops at its
next one, and a child process is stopped by its deadline alone. `init.gpa` is thread-safe and
shared by every task; a fetch-pool job allocates from its own arena. Thread-locals hold
per-thread state that must never be read across a worker: the thread's watch (`net/job.zig`),
the parsed range table (`net/ranges.zig`), the body scratch (`net/fetchPool.zig`), the last
server rejection (`server/http.zig`, set and read on the caller), stb's allocator
(`media/imageAlloc.zig`) and the format scratch buffers of `core.zig`, `app/logo/severity.zig`,
`console/render/ansi/restyle.zig` and `console/session/scriptLog.zig`.

| Owner | Runs on | Shares | Guard | On overflow or teardown |
|---|---|---|---|---|
| `net/jobCall.zig` watched call | an Io concurrent task; the caller polls the terminal every beat | the borrowed arguments | `finished` atomic, then `fut.await` or `fut.cancel` before returning | Ctrl-C or the waiter's timeout cancels it and waits; what the stopped call returned is the caller's to free; no worker to spare runs it inline |
| `net/send.zig` deadlined exchange | an Io concurrent task | the `Task` on the caller's stack | `done` event, `muted` atomic | past `timeout_ms` (30 s, the LLM's 600 s) it is cancelled, its body freed, its error muted, and `no answer from … within Ns` printed |
| `net/pin.zig` dial race | one Io task per judged address, at most `max_pins` (8) | the dial context | the first connection wins | the losers are cancelled and their connections closed |
| `net/fetchPool.zig` pool | Io tasks in waves of `max_workers` (8) | a per-job arena and result row | submission-order `await` | a task the Io will not spawn runs on the caller; each job releases its thread's body scratch when it ends |
| `media/imageRows.zig` bands | `std.Thread`s, at most 8, the caller taking the last band | disjoint output rows | `join` before returning | a band that will not spawn runs on the caller |
| child processes (`safety/child.zig`) | another process, read on the calling thread | its stdout and stderr pipes | `media_timeout_ms` (60 s) for ffmpeg and ffprobe, `helper_timeout_ms` (10 s) for clipboard helpers | killed (SIGTERM, then reaped) at the deadline, with `error: <tool> did not finish within Ns — stopped`; stdout past the cap each call names, or stderr past `stderr_cap`, ends the run |
| launched apps (`safety/child.zig` `launch`) | another process, never waited on | nothing: its stdio is `/dev/null` | — | a spawn that fails is reported; a running app is the OS's |
| `app/logo/deferred.zig` held prints | any thread that does not own the human channel | the held queue | a spinlock; no callback runs inside it | past 1 MiB a print is dropped; the owner lands the rest at its next flush |
| `console/screen/terminal.zig` signal handlers | the interrupted thread, in signal context | the borrowed terminal state | only `write` and `raise`, which are async-signal-safe | TERM, HUP, INT and QUIT restore the terminal and re-raise under `SA_RESETHAND`; WINCH writes one byte to a non-blocking pipe |
| `server/edit.zig` `EditConn` | the console thread, at each prompt boundary | its frame buffer | single owner; `poll` never blocks | a line past `max_frame_bytes` (16 MiB, the server's frame cap) closes the feed with a note; one boundary handles at most `max_events_per_poll` (64) events, the rest wait for the next |
| `pair/run/pairing.zig` pump | a `std.Thread` per pairing | every endpoint, link, invite and timer | the pairing's `mutex`; the console waits on its condition, a beat at a time under the watch | `destroy` tears every link down, stops the pump and joins it |
| libdatachannel's threads (`pair/link/handshake.zig` callbacks) | the library's own threads | the inbox (`pair/link/inbox.zig`) | the inbox's own lock, never the pairing's; a callback only pushes, under a lease on its pairing's slot | past `caps.maxGuestBytes` queued the link holding the most of it (never a loopback's) is closed; deleting a channel ends its callbacks, and freeing the slot waits out every lease before the inbox is destroyed |
| once-parsed tables (`app/theme.zig`, `llm/plan/guards.zig`) | the first thread to read | a static table | atomic state, the losers spin until it is ready | parsed once, never freed |

## Rules

1. **A module that outgrows one file becomes a package**: `x.zig` stays the surface its callers
   bind to (re-exporting the names they used) and `x/` holds the pieces — or, in a full parent
   folder, the entry moves inside its own folder (`bench/bench.zig`). `app/`, `json/`, `media/`,
   `params/`, `report/`, `safety/` and `server/` are folders with no surface file: each is a set of
   independent modules its callers import one by one (`server/client.zig` is the server
   client's own surface), and `main.zig` registers them.
2. **Every file is test-registered.** A package root names its files in a `test {}` block;
   `tests/test_registration_test.zig` fails on any module none names, and `test_root.zig` names
   every suite under `tests/`.
3. **Embedded tables come from `common/config/`** via `@embedFile` straight from the canonical
   file, so there is no copy to drift. A value read at comptime (`app/brand.zig`'s colours and
   `tokenLight`, `app/skin/table.zig`'s skins, `llm/providers.zig`'s `cli_chat_seconds`,
   `handlers/apps/launch.zig`'s app URL and fragment cap) is cross-checked against a real
   parse of the same bytes; a constant kept beside the code that paces on it (the console's
   animation numbers, `console/fx.json`; the skins' pictures, faces and bulbs) is pinned to the
   table by a `tests/config/*_drift_test.zig`, as the one port of a constant no build can embed
   (`net/fetchPool.zig` `max_workers` = pystencil's `MAX_FETCH_WORKERS`) is. The C ABI sheet
   `core/cApi.zig` is pinned to `core/cliApi.h` the same way, and the logo raster to core's
   `logoBanner`.
4. **The stderr grammar is a contract.** `wrote {path} ({w}x{h})`, `error: …`, `note: …` and the
   scrape lines are parsed by mcp and bot and pinned by `CONTRACT.md`, `common/fixtures/cli/` and both
   adapters' fixtures.
5. **Security guards are singular**: one fetch guard (`net.zig`), one output confinement
   (`safety/confine.zig`), one prose sanitizer (`safety/sanitize.zig`), one child spawner
   (`safety/child.zig`, a waited `run` whose output cap every caller names, or a detached `launch`; `tests/spawn_lint_test.zig` fails on a spawn written anywhere else). A video URL passes the fetch guard like any other before a child
   sees its bytes. A collaboration server is dialled at the address judged; any other fetch
   judges a name's resolved addresses and lets `std.http.Client` resolve it again
   (`net/host.zig` `hostResolvesToBlocked`), so a host that rebinds between the two lookups
   is not caught; a name that resolves to nothing, and a percent-escaped host, are refused. A pair address is refused by both before any lookup: it is reached only through
   its pairing's tunnel.
6. **Every allocation has one owner on every path.** A value a callee takes only on success
   (`pushState`, a list append) is freed by the caller when that call fails, and an `errdefer`
   is the only free on an error path. A `server.Client` is passed by pointer, never copied,
   because a re-mint swaps its token in place. A slice borrowed from a connection is duped
   before anything that can free it runs, such as a plan's disconnect or a re-mint. A core
   handle is destroyed by `defer` in the scope that made it, except `llm/opSchema.zig`'s
   schema, which lives for the process. The code under test runs on `std.testing.allocator`,
   and only fixtures live in an arena.

## Tests

Unit tests sit inline in `src/` or under `tests/<area>/`; integration suites are banded by
seam: every op, a full `pipeline.run`, a console session. The `*_fixtures_test.zig` suites walk the shared corpora
under `common/fixtures/` (`tests/server/corpus_test.zig` the server wire corpus, through the client's transport seam), the anthropic wire through a capturing `SendFn`, so the headers sent
and the reason printed are real. The op-plan rules are proved in core (`core/tests/opplan/`);
the cli covers its typed mapping and messages, pinned over the whole corpus by
`tests/pins/opplan_oracle.json`. `tests/pins/` holds every console screen's rendering and each
effect's frames on a fake terminal and clock; every writer of a pin passes `tests/pin_writer.zig`,
which refuses to record when `CI` is set. Every network or disk seam takes an in-memory
fake, so the suite runs offline; `--prompt` runs end to end against a loopback mock. The
video path takes a spawn seam, so a refused host is proved never to reach ffmpeg and a GIF is
proved to reach it with the gif demuxer allowed (`tests/media/gif_video_test.zig` also decodes a real
GIF's frame where ffmpeg is on PATH, else expects the missing-ffmpeg error); a child's
deadline is proved on a real `sleep`. The clipboard is the one live seam: `tests/console/clipboard_live_test.zig`
copies an image and a text through the real tools and back, compiled in only under the
`clipboard-live` build option, which CI sets under X11 and a headless Wayland. `test`
depends on `fmt`, so every Zig file is `zig fmt` clean. Benchmarks assert only ratios, never a
wall-clock. Pairing is proved against its corpora (`tests/pair/*_fixtures_test.zig` over every
file in `common/fixtures/pair/`), by a host and a guest pairing joined over a loopback link with
the ordinary server client on the tunnel, and, with `-Dpair`, by a real libdatachannel data
channel on 127.0.0.1 opened from the two codes, and by libjuice's own TURN server on 127.0.0.1
relaying a relay-only link (a wrong password gathers no relay and pairs directly); the browser
interop is the `e2e/` cli pairing spec.
