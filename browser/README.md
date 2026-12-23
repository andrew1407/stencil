# Stencil — Browser app

[![Browser version](https://img.shields.io/badge/browser-1.1.0-f1e05a?logo=javascript&logoColor=black)](CHANGELOG.md)

The browser front-end of Stencil. Built with **vanilla JavaScript and native ES
modules** — no build step, no bundler, no third-party runtime dependencies. (There is one
*optional* build, [`npm run build`](#single-file-build), which packs the app into a single
self-contained HTML file; the app itself never depends on it.)

For the project overview see the [repository README](../README.md); for how this app is put
together, [`ARCHITECTURE.md`](ARCHITECTURE.md). Screenshots and clips, scenario by
scenario: [`usecases/docs/browser/USECASES.md`](../usecases/docs/browser/USECASES.md).

## Running

Browsers refuse to load ES modules over `file://`, so the app must be served over HTTP (or
packed into one file first, see [Single-file build](#single-file-build)):

```bash
# from this directory (browser/) — serves http://localhost:8080 by default
npm run serve

PORT=9000 npm run serve                # custom port
ADDR=0.0.0.0 PORT=3000 npm run serve   # bind all interfaces (LAN access)
```

Any other static file server works too.

**WebAssembly core.** The app runs the shared C++ core via wasm, but that module
(`js/wasm/stencilCore.js` and the `stencilCore.wasm` beside it) is a generated artifact that isn't committed — on a fresh checkout
the app transparently uses its behavior-identical JS fallback. To run the real wasm path,
build it once (needs Emscripten on `PATH` — see [`../core/WASM.md`](../core/WASM.md)):

```bash
npm run build-wasm   # builds core/ → js/wasm/stencilCore.js + stencilCore.wasm
```

### Single-file build

`npm run build` folds the whole app — every module, every stylesheet, the icons — into
**one self-contained `stencil.html`** that opens straight off disk. Handy for handing the
editor to someone as a single attachment, or for an air-gapped machine.

```bash
npm install                    # the sole dev dependency: vite
npm run build                  # -> browser/stencil.html (gitignored)
npm run build -- notes.html    # any name; a bare name gets .html appended
npm run build -- ~/dist/app    # any path, relative to where you ran it
```

The single file leaves out the wasm module (the JS fallback runs), the cross-tab worker
(cross-tab sync uses `BroadcastChannel`), the operator's `openInConfig.json` and the PWA
files. Projects still persist, the console API is fully wired, and servers / LLM endpoints
you configure are reachable as long as they send CORS headers for a `null` origin.

### GitHub Pages

[`.github/workflows/pages.yml`](../.github/workflows/pages.yml) publishes this app on every
push to `main`. It builds the wasm core first, so the deployed site runs the real C++ core,
and puts the single-file build alongside at `stencil.html`. Turn Pages on once under
**Settings → Pages → Source: "GitHub Actions"**; the manifest's paths are relative, so the
app and its service worker work under the `/<repo>/` subpath.

### Docker

A prebuilt image is published on Docker Hub as [`andrew1407/stencil-browser`](https://hub.docker.com/r/andrew1407/stencil-browser),
tagged `latest` and with each release's version:

```bash
docker pull andrew1407/stencil-browser
docker run --rm -p 8080:80 andrew1407/stencil-browser   # -> http://localhost:8080
```

To build it yourself instead: the multi-stage [`Dockerfile`](Dockerfile) builds the wasm core and serves the static app
with nginx. Build **from the repo root** (the wasm step needs `core/`):

```bash
docker build -f browser/Dockerfile -t stencil-browser .
docker run --rm -p 8080:80 stencil-browser   # -> http://localhost:8080
```

The image gzips every text asset, and every file revalidates on each load (an unchanged one answers
`304`), so a deploy is live at once. The image's `sw.js` is stamped with its build, so an installed
app opens from its own cache and offers a newer build with a "click to reload" toast. The app is
hundreds of small modules, so put the container behind a TLS terminator that speaks HTTP/2 (or
mount a certificate and use the commented `listen 443 ssl; http2 on;` lines in `nginx.conf`): over
plain HTTP/1.1 every module waits its turn on six connections.

## Using the editor

- **Drawing** — click to add points to a polyline; **New Line** starts the next one.
  Rectangles/areas can be locked and filled. **Hold-to-draw**: press and hold the left
  button to enter drawing and drop the first point, dwell to add more, release to commit;
  hold over an existing point to extend its line, over a line body to insert a point (delay
  in the Visuals modal). **Alt+Delete** removes the selected line, **Alt+Shift+Delete** the
  focused point.
- **Per-line style** — colour, thickness, point size, solid / dashed / dotted.
- **Points table** — edit coordinates numerically, with pixel ↔ page (cm) conversion and
  optional `f(x,y)` formula transforms. Either formula may use both `x` and `y`, a bare
  number, and the constants `PAGE_WIDTH`, `PAGE_HEIGHT` (in the selected display unit),
  `PAGE_WIDTH_CM` / `_IN`, `PAGE_HEIGHT_CM` / `_IN` and `IMAGE_WIDTH` / `IMAGE_HEIGHT` (in
  pixels). Page formats cover the full ISO A/B/C series plus a custom size.
- **Image** — filters (B&W, sepia, invert, contour, custom tint), crop, horizontal flip, quarter-turn rotate,
  zoom/pan, fit-to-window, a blank-page creator, undo/redo, drag-and-drop and clipboard
  paste for images and layout JSON.
- **Windows** — Projects, Servers, Links, Assistant (`Alt+G`), Assistant settings
  (`Alt+Shift+G`), Shortcuts (`Alt+K`), Visuals (`Alt+V`), Help (`Alt+H`). A window's own
  shortcut closes it again. `Shift+F10` opens the canvas context menu from the keyboard.
  Every shortcut is rebindable in the Shortcuts window.
- **Appearance** — light/dark theme with preset accents in the Visuals modal (double-click
  the logo for a one-off custom accent). Drag the theme switch to preview the other theme through
  a lens (letting go changes nothing; a click switches); drag the logo onto the canvas to clear the
  view to the bare picture (no filter, lines, points or compare). **Visuals → Motion** turns the drawing animation
  on/off, picks the interface animation: Dust (default), Water, Fire, Sliding or None, and sets
  its **Animation speed** (0.1 slowest to 1 fastest, 0.37 the standard pace);
  the OS's `prefers-reduced-motion` always wins. **Visuals → Notifications** shows notices in
  the app (the corner toasts, the default) or as the browser's own notifications, which asks for
  the permission once and stays in the app if it is refused. A look changed in one tab stays in it, and a new
  tab opens in the last one chosen; **Visuals → Sync visuals across tabs** (default off) gives every tab one
  look: the theme, the accent, the motion and its speeds, the top menu and the drawing defaults.
- **Projects** — the session autosaves; projects are kept in the browser with a one-week
  expiry. In the Projects list a single click asks before opening here, a double click opens
  straight away, ⌘/Ctrl+click opens in a new tab; touch rows open on tap and reorder on
  press-and-hold. A dragged row brings a **⋯** beside the window's title: held there it opens that
  row's menu, and releasing the row on an item runs it. Dropping the open project on
  **Close**, or `Alt+Shift+W`, closes it here; it stays in Projects.
- **Console** — the Data section's console icon (`Alt+Shift+T`) opens a console window beside
  the editor: it blocks nothing, resizes, and takes the CLI's slash commands over the open
  project — `/crop x1=10% x2=90%`, `/rotate 1`, `/rotate-line 1 30`, `/filter bw`, `/theme dark|light|auto`,
  `/color red`, `/connect <url>`, `/open <project>`, `/desktop` and more; `/help` lists them
  (the leading `/` is optional). A bare `/upload` opens the file picker. **Visuals → Motion →
  Console text speed** sets how fast its answers type in. Typing `cliclicli` outside a field, or
  dropping the logo on the console icon, switches the whole page into **CLI mode**: the CLI's own
  terminal, banner and secrets on the app's theme: a click on the logo cycles the accent with the
  terminal's own wipe, a double-click lands on a random vivid colour, and the picture's name sits
  under it (click it to see the picture you are editing, double-click for the original, Alt+hover
  to peek, Shift too for a magnified peek). `/clioff`, `/exit` or a 3 s press on the logo leaves; everything you
  edited inside stays.
- **PWA** — installable from the browser's own install UI; runs in its own window and works
  offline.
- **Servers** — connect to a [collaboration server](../server/README.md) from the Servers
  window to share projects and co-edit live. A connected row offers **Invite**, which copies
  an `<server-url>#token=<token>` link; pasting one into the Connect URL field adopts its
  token.
- **Pairing** — co-edit with another Stencil directly, with no server between: the Pairing
  button (Ctrl+Alt+P) shares the open project (tick more under **Host**). Another tab of this
  browser is invited in one click; anywhere else, **Copy invite code**, send it, and paste the
  answer code that comes back into **Let in**. The guest pastes the invite under **Join** and
  sends its answer back. Both sides show the same eight-digit code when nothing sits between them.
  It works on one machine and one network; another network needs a STUN address under
  **Advanced**. When the pairing ends, each side keeps the shared projects as its own local projects.
- **Open in…** — the toolbar button next to Share hands the current session to the desktop
  app (a `stencil://` link) or the Telegram bot (server projects only). The bot option
  appears once you configure it: copy `js/config/openInConfig.example.json` to
  `js/config/openInConfig.json` (gitignored) and set `telegramBotUsername`.
  `launch.html` is a standalone bounce page that forwards a `#stencil-desktop=<url>` fragment
  to the `stencil://` scheme, for channels that don't linkify custom schemes.
- **Launch links** — the app's own URL can carry what to open and how, as `?key=value` pairs
  (or the same pairs after `#`, which never reach a server):
  `?source=https://…/clip.mp4&frame=3&layout=https://…/clip.json` opens a picture or a video
  frame with a layout, `?blank=%23336699&width=890&height=243&name=Sketch&desc=First%20draft&expire=2%20weeks`
  a named blank page, `?project=localhost:8080/projects/Sketch` or `?project=Sketch` a server or
  saved project, `?incognito` an unsaved editor. `?theme=auto&main-color=yellow` sets the look,
  and any console setting works as a key — `?line-color=red&thickness=3&page-size=a4`.
  `connect=<server>` connects first (a server no saved connection knows asks before connecting),
  `llm-provider=ollama&llm-model=llava` sets the assistant, `chat=open&chat-dock=left` the chat
  panel. A credential (`token`, `llm-api-key`) is honoured only after `#`; in the query it is
  dropped with a notice. Once a project is open the address bar names it, `?project=<name>`: a
  paste, an open or a rename rewrites it and a close drops it, so a reload reopens the project. The
  look and settings pairs stay, a credential is removed at once, and incognito leaves the URL as
  it is. The same
  link pastes into the console as `/open <link>`, and the desktop app and the CLI read it too
  (`contracts/launch/launch-uri.md`).

### Scripts (`.stc`)

The script button in the toolbar's **Data** section (`Alt+Shift+S`, needs an image open) opens
the script window: write a `.stc` — crop, filter, draw, layout, save and undo written as `@`
directives — coloured as you type, and press **Run** (`Ctrl+Enter`) to apply it to the open
project. **Copy** puts the text on the clipboard, **Download** writes it out as `stencil.stc`,
**Upload** loads one back in. The window opens empty every time; nothing is kept between opens.

Mistakes are only reported once you press Run: the line is named under the editor and
underlined in place, and a script with any error runs nothing. A run that succeeds closes the
window; a failed one stays put with the text and the underlines still in front of you.

The canvas right-click menu's **Stencil Script** row opens the same editor as a compact flyout
beside the menu, so you can type and run without leaving the canvas — running or failing
leaves the menu open. On phones and touch pointers the row opens the window instead.

Dropping a `.stc` onto the page loads it into the editor while the script window is open, and
runs it on the current project when the window is closed.

The browser has no filesystem, so here `@source` and `@layout` name a URL rather than a local
path, and `@save` saves the open project (a name after it renames it). With no `@source` at
all the directives apply to whatever is already open:

```stc
# No @source: the directives apply to the project that is already open.
@fit place-landscape bottom-left   # how pixels map onto the page; no pixel changes
@use line #cccccc dashed, fill aqua
@rect (10, 10) (-10%, -10%)
@crop 5%
@filter sepia
@save
```

The language is the same one the [CLI's](../cli/README.md) `--script` takes, written up in
[`contracts/stc/stc-contract.md`](../contracts/stc/stc-contract.md); the shared example corpus
is [`common/fixtures/script/`](../common/fixtures/script/cases.txt).

### Project files (`.stencil`)

A `.stencil` file is a single JSON document bundling a whole project — the original image,
the layout (lines, filter, crop, page, formulas), project metadata and, optionally, the
current colour theme — openable on any Stencil surface.

Save with the **Project** button in the Data section (`Ctrl+Shift+S`; **Shift+click** for a
theme-neutral file), open with the folder button next to it (`Ctrl+Shift+F`) or by dropping a
`.stencil` onto the canvas. The **live-sync** toggle (`Ctrl+Shift+Y`) keeps a file-linked
project auto-saved to its file on disk; the **trash** button (`Ctrl+Shift+Backspace`) deletes
the linked file after a confirm (Chromium only). `Ctrl+Alt+R` removes the current project
from the editor, `Ctrl+Alt+N` renames it, `Ctrl+Alt+S` shares the image where the browser
can reach the OS share sheet.

```jsonc
{
  "format": "stencil-project",
  "version": 1,
  "name": "road sign",
  "color": "#7c3aed",
  "image": { "dataUrl": "data:image/png;base64,iVBOR…", "ext": "png", "w": 1280, "h": 720 },
  "layout": { "imageWidth": 1280, "imageHeight": 720, "lines": [ /* … */ ],
              "cropRect": { "x": 0, "y": 0, "w": 1280, "h": 720 },
              "rotationQuarters": 0, "imageFilter": "none" },
  "theme": { "mode": "dark", "accent": "violet" }
}
```

### AI assistant

The sparkle toolbar button (`Alt+G`) opens a chat panel — dockable on any edge or floating;
on phones it is a centred modal. The same chat is the **Assistant ▸** flyout of the canvas
right-click menu. Describe an edit and the model answers with a validated op-plan executed
through the same operations as the toolbar (crop, rotate, filters, layouts including
vision-based line extraction, formulas, page formats, blanks), optionally as several variant
images. Paste or drop images and videos onto the panel to attach them (video frames are
extracted in-browser; the video itself is never sent).

Provider, endpoint, model and key live in the assistant settings modal (`Alt+Shift+G`), next
to the opt-in **"Save chats with projects"** toggle. Calling a local provider directly needs
its CORS allowance (Ollama `OLLAMA_ORIGINS`, LM Studio "enable CORS"); the full setup guide
is in the [root README](../README.md#ai-assistant--setting-up-a-model), the contract in
[`contracts/llm/`](../contracts/llm/llm-contract.md).

**Your own Claude key.** Pick **Anthropic API (Claude)** as the provider, paste your API key
from the Anthropic console and press **Save** — the assistant then talks to Anthropic straight
from this page, with no Stencil server and no sign-in. The key is kept for this tab only: a
reload keeps it, closing the tab forgets it, and so do 12 hours. It is never saved — not in
the browser's storage, a project, an export or a link. The settings show until when the key is
kept, and **Forget key** drops it at once; a turn sent without one asks for it again. The model
field suggests the models your key can use (empty = the server's default model).

## Console API (`window.stencil`)

The editor exposes a chainable scripting API on `window.stencil`. It is a thin facade —
every mutation routes through the same core methods the toolbar uses, so scripting from the
console and clicking the UI stay in sync. Most calls return the facade (or a
`Project`/`Line`/`Point`) for chaining.

**The full surface is written down once, as types: [`js/console/stencilApi.d.ts`](js/console/stencilApi.d.ts).**
Orientation:

- **Settings** are get/set properties — `stencil.lineColor = 'red'`, `stencil.pageSize = 'a3'`
  — and every key works both on the facade and under `stencil.settings`; `apply({...})`
  sets many at once and chains: `stencil.apply({ page: 'a4', pointSize: 6 }).rotateLeft().crop({ x2: '-2cm' })`.
- **Session**: `await stencil.load(url, { frame, address, incognito })`, `await stencil.blank(color, { size })`,
  `newEditor()`, `save()`; **image**: `rotateLeft/Right()`, `flipImage()` (mirror left↔right; `mirrored` reads it), `crop({ x1, y1, x2, y2 } | { scale })`,
  `zoom()`, `undo()/redo()`, `clearLines()`; **export**: `downloadImage()`, `copyImage()`,
  `layout` (get/set), `applyLayout()`, `setLines()`, `saveProjectFile()` / `openProjectFile()`.
- **Projects**: `stencil.current`, `openedProjects`, `getProjectByName()` → a `Project`
  with `name`, `color`, `keywords`, `expire()`, `open()`, `close()`, `moveToServer()`, and
  `copy({ what, open, incognito, local })` — "Make a copy" as `<name>-copy`, then `-copy(1)`, …
  (`what`: `'image'` | `'layout'` | `'project'`; `open`: `'none'` | `'here'` | `'newtab'`),
  resolving to the new local `Project`, or null for an incognito or server copy.
  `stencil.copyProject(opts)` copies what the editor shows now, and `stencil.closeProject()`
  closes the open one here without asking (it stays in Projects).
- **Lines & points**: `stencil.lines[i]` → a `Line` (`apply()`, `move()`, `rotate()`, `add()`,
  `join()`); `stencil.rotateLine(1, 30, { x: 120, y: 80 })` turns one line about a point, counting from 1
  or back from -1 (about its own centre without one, stopping at the picture's edge); `line.points[j]` → a `Point` (`x`/`y` settable, `move()`, `remove()`).
- **Servers**: `connect()`, `disconnect()`, `serverProjects()`, `publishIncognito()`;
  **pairing**: `await stencil.pair.host()`, `pair.invite()` → a code, `pair.accept(answer)`,
  `pair.join(code)` → the answer, `pair.verification`, `pair.setAccess(id, 'view')` and
  `pair.remove(id)` for one guest of `pair.peers`, `pair.leave()`;
  **windows**: `openWindow('Projects')` or the named `open*Window()` openers, `closeWindow()`.
- **Scripts**: `await stencil.execScript(text)` runs a `.stc` against the open project;
  `stencil.checkScript(text)` parses only and returns the diagnostics, one string each.
- **Assistant**: `stencil.llm` (the settings, get/set), `await stencil.prompt(text, { images })`,
  and `stencil.chat` for the panel (`open()`, `dock()`, `history`, `abort()`, `clear()`). For
  Anthropic, `stencil.llm.apiKey = '…'` holds your key for this tab and reads back only as
  `'[redacted]'`; `stencil.llm.keyExpiresAt` and `stencil.llm.forgetKey()` go with it.
- **Motion**: `stencil.drawingAnimations`, `stencil.motionMode`, `stencil.motionSpeed`, `stencil.consoleSpeed`, `stencil.holdDrawDelay`.
- **Look**: `stencil.syncVisuals` (get/set, off by default) wears one look in every tab.
- **Console and CLI mode**: `openConsoleWindow()`; `stencil.EasterEggs.cliMode` (get/set) is the
  secret terminal, `EasterEggs.what()` lists its word with the shows'. While it is on, the members
  that open a window, move the chat, go fullscreen or change a look or motion setting throw
  `CLI mode is on — … waits until /clioff`; edits, the theme, projects and servers still work.
- **Notifications**: `stencil.notifyChannel` — `'toast'` (in the app) or `'system'`.

The object is a frozen facade: reassigning a method or read-only field throws, and members
are non-enumerable so `console.log(stencil)` reads as `{}` while autocomplete still works.
`stencil.extension` is installed by the Chrome extension, not by this app — see
[`browser-extension/README.md`](../browser-extension/README.md) ("Editor mode") for its surface.

## Tests

```bash
# from this directory (browser/)
npm test          # node --test, half the cores (at most 6); STENCIL_TEST_CONCURRENCY=n overrides
```

Node's built-in runner, no dependencies. `node --test` never loads wasm — it always runs the
JS fallback; the wasm parity suite runs against a freshly built module in CI.
