# Stencil

<p align="center">
  <a href="https://andrew1407.github.io/stencil/"><img src="common/icons/favicon.svg" alt="Stencil logo" width="120" height="120"></a>
</p>

[![CI](https://github.com/andrew1407/stencil/actions/workflows/ci.yml/badge.svg)](https://github.com/andrew1407/stencil/actions/workflows/ci.yml)
[![Desktop packages](https://github.com/andrew1407/stencil/actions/workflows/desktop-packages.yml/badge.svg)](https://github.com/andrew1407/stencil/actions/workflows/desktop-packages.yml)
[![CLI packages](https://github.com/andrew1407/stencil/actions/workflows/cli-packages.yml/badge.svg)](https://github.com/andrew1407/stencil/actions/workflows/cli-packages.yml)
[![GitHub Pages](https://github.com/andrew1407/stencil/actions/workflows/pages.yml/badge.svg)](https://github.com/andrew1407/stencil/actions/workflows/pages.yml)

[![Stencil 1.1.0](https://img.shields.io/badge/stencil-1.1.0-7c3aed?logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCA2NCA2NCI%2BPHJlY3QgeD0iMiIgeT0iMiIgd2lkdGg9IjYwIiBoZWlnaHQ9IjYwIiByeD0iMTMiIGZpbGw9IiMyYjJmM2EiLz48cmVjdCB4PSIyLjc1IiB5PSIyLjc1IiB3aWR0aD0iNTguNSIgaGVpZ2h0PSI1OC41IiByeD0iMTIuMjUiIGZpbGw9Im5vbmUiIHN0cm9rZT0iIzdjM2FlZCIgc3Ryb2tlLXdpZHRoPSIxLjUiLz48cmVjdCB4PSIxMiIgeT0iMTIiIHdpZHRoPSI0MCIgaGVpZ2h0PSI0MCIgcng9IjQiIGZpbGw9IiMzYTNmNGIiLz48cG9seWxpbmUgcG9pbnRzPSI0NCwyMCAzMiwxNiAyMCwyNCAzMiwzMiA0NCw0MCAzMiw0OCAyMCw0NCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjRkZGRjAwIiBzdHJva2Utd2lkdGg9IjMuNSIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIiBzdHJva2UtbGluZWpvaW49InJvdW5kIi8%2BPGcgZmlsbD0iI0ZGRkYwMCIgc3Ryb2tlPSIjMDAwMDAwIiBzdHJva2Utd2lkdGg9IjEuMjUiPjxjaXJjbGUgY3g9IjQ0IiBjeT0iMjAiIHI9IjIuNiIvPjxjaXJjbGUgY3g9IjMyIiBjeT0iMTYiIHI9IjIuNiIvPjxjaXJjbGUgY3g9IjIwIiBjeT0iMjQiIHI9IjIuNiIvPjxjaXJjbGUgY3g9IjMyIiBjeT0iMzIiIHI9IjIuNiIvPjxjaXJjbGUgY3g9IjQ0IiBjeT0iNDAiIHI9IjIuNiIvPjxjaXJjbGUgY3g9IjMyIiBjeT0iNDgiIHI9IjIuNiIvPjxjaXJjbGUgY3g9IjIwIiBjeT0iNDQiIHI9IjIuNiIvPjwvZz48L3N2Zz4%3D)](CHANGELOG.md)
[![Core version](https://img.shields.io/badge/core-1.1.0-f34b7d?logo=cplusplus&logoColor=white)](core/CHANGELOG.md)
[![Browser version](https://img.shields.io/badge/browser-1.1.0-f1e05a?logo=javascript&logoColor=black)](browser/CHANGELOG.md)
[![Desktop version](https://img.shields.io/badge/desktop-1.1.0-41cd52?logo=qt&logoColor=white)](desktop/CHANGELOG.md)
[![CLI version](https://img.shields.io/badge/cli-1.1.0-ec915c?logo=zig&logoColor=white)](cli/CHANGELOG.md)
[![pystencil version](https://img.shields.io/badge/pystencil-1.1.0-3572a5?logo=python&logoColor=white)](pystencil/CHANGELOG.md)
[![Chrome extension version](https://img.shields.io/badge/chrome_extension-1.1.0-4285f4?logo=googlechrome&logoColor=white)](browser-extension/CHANGELOG.md)
[![VS Code extension version](https://img.shields.io/badge/vscode_extension-1.1.0-007acc?logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCI%2BPHBhdGggZmlsbD0iI2ZmZiIgZD0iTTIzLjE1IDIuNTg3TDE4LjIxLjIxYTEuNDk0IDEuNDk0IDAgMCAwLTEuNzA1LjI5bC05LjQ2IDguNjMtNC4xMi0zLjEyOGEuOTk5Ljk5OSAwIDAgMC0xLjI3Ni4wNTdMLjMyNyA3LjI2MUExIDEgMCAwIDAgLjMyNiA4Ljc0TDMuODk5IDEyIC4zMjYgMTUuMjZhMSAxIDAgMCAwIC4wMDEgMS40NzlMMS42NSAxNy45NGEuOTk5Ljk5OSAwIDAgMCAxLjI3Ni4wNTdsNC4xMi0zLjEyOCA5LjQ2IDguNjNhMS40OTIgMS40OTIgMCAwIDAgMS43MDQuMjlsNC45NDItMi4zNzdBMS41IDEuNSAwIDAgMCAyNCAyMC4wNlYzLjkzOWExLjUgMS41IDAgMCAwLS44NS0xLjM1MnptLTUuMTQ2IDE0Ljg2MUwxMC44MjYgMTJsNy4xNzgtNS40NDh2MTAuODk2eiIvPjwvc3ZnPg%3D%3D)](vscode-extension/CHANGELOG.md)
[![MCP server version](https://img.shields.io/badge/mcp-1.1.0-dea584?logo=rust&logoColor=black)](mcp/CHANGELOG.md)
[![Collaboration server version](https://img.shields.io/badge/server-1.1.0-00add8?logo=go&logoColor=white)](server/CHANGELOG.md)
[![Telegram bot version](https://img.shields.io/badge/bot-1.1.0-512bd4?logo=dotnet&logoColor=white)](bot/CHANGELOG.md)

An image annotation / drawing tool: load an image, draw polylines and rectangles over
it, edit points numerically, convert pixel coordinates to page (cm) coordinates with
optional `f(x,y)` formula transforms, and save your work.

**Browser** — draw over any picture, no install

[![a Siamese cat's ear and jaw clicked in point by point, the ear picked, and a point's and a line's tooltips in the browser editor](usecases/docs/browser/img/edit-draw.gif)](usecases/docs/browser/USECASES.md)

**Chrome extension** — hover a listed picture and the page scrolls to it, outlined

[![rows hovered in the side panel, each outlining its picture on the page and scrolling it into view](usecases/docs/browser-extension/img/site-hover.gif)](usecases/docs/browser-extension/USECASES.md#see-which-element-is-which)

**Chrome extension** — drag a picture onto the page and drop it on Crop

[![a row dragged out of the side panel over the page's drop targets, dropped on Crop, the crop window opening](usecases/docs/browser-extension/img/site-drop-crop.gif)](usecases/docs/browser-extension/USECASES.md#keep-it-docked)

**Desktop** — the same editor as a native Qt app

[![a Siamese cat's ear and jaw clicked in point by point, the ear picked, and a point's and a line's tooltips in the desktop app](usecases/docs/desktop/img/edit-draw.gif)](usecases/docs/desktop/USECASES.md)

**Browser** — pair two Stencils directly and co-edit, no server between them

[![two browsers paired: a line drawn on the left appears on the right, a rectangle on the right appears on the left](usecases/docs/browser/img/pair-coedit.gif)](usecases/docs/browser/USECASES.md#work-together-without-a-server)

**Desktop** — the same pairing between two windows, or with the browser app or the CLI

[![two paired windows: a line drawn on the left appears on the right, a rectangle on the right appears on the left](usecases/docs/desktop/img/pair-coedit.gif)](usecases/docs/desktop/USECASES.md#work-together-without-a-server)

**CLI** — join a pairing from the console by trading codes

[![the console joining a browser host by codes, its line reaching the host and the host's line pulled back](usecases/docs/cli/img/term-pair.gif)](usecases/docs/cli/USECASES.md#work-together-without-a-server)

**VS Code** — `.stc` scripts with highlighting and completions

[![typing a .stc script in VS Code with the suggestions open](usecases/docs/vscode-extension/img/completion-hints.gif)](usecases/docs/vscode-extension/USECASES.md)

**VS Code** — the same edit in JavaScript, marked `// @use stencil`

[![a .js marked with // @use stencil, a facade call typed with its hints](usecases/docs/vscode-extension/img/js-hints.gif)](usecases/docs/vscode-extension/USECASES.md#write-a-stcjs)

**CLI** — crop, filter, rotate and save from the terminal

[![crop, filter, rotate and undo typed in the CLI console, the result saved](usecases/docs/cli/img/term-session.gif)](usecases/docs/cli/USECASES.md#load-a-picture-and-edit-it-step-by-step)

**CLI** — an accent of your own: a name, any CSS colour or a `#hex`

[![/theme turquoise, then /theme #e3b341](usecases/docs/cli/img/term-theme.gif)](usecases/docs/cli/USECASES.md#change-the-accent)

Stencil ships as **one shared logic core with a family of front-ends and services**:

| App | Path | Stack | Docs | Use cases | Docker |
|---|---|---|---|---|---|
| **Core** | [`core/`](core/) | C++17, STL-only, GUI-free shared library | [core/README.md](core/README.md) | — | — |
| **Browser** | [`browser/`](browser/) | Vanilla ES-module JS, no build step (optional single-file bundle) | [browser/README.md](browser/README.md) | [browser](usecases/docs/browser/USECASES.md) | [stencil-browser](https://hub.docker.com/r/andrew1407/stencil-browser) |
| **Chrome extension** | [`browser-extension/`](browser-extension/) | Chrome MV3, plain ES modules, no dependencies; lists a page's pictures and hands them to the browser editor | [browser-extension/README.md](browser-extension/README.md) | [browser-extension](usecases/docs/browser-extension/USECASES.md) | — |
| **Desktop** | [`desktop/`](desktop/) | C++17 + Qt 6, CMake build | [desktop/README.md](desktop/README.md) | [desktop](usecases/docs/desktop/USECASES.md) | — |
| **CLI** | [`cli/`](cli/) | Zig, wraps the C++ core | [cli/README.md](cli/README.md) | [cli](usecases/docs/cli/USECASES.md) | [stencil-cli](https://hub.docker.com/r/andrew1407/stencil-cli) |
| **Python** | [`pystencil/`](pystencil/) | Stdlib-only Python, drives the C++ core via ctypes | [pystencil/README.md](pystencil/README.md) | [pystencil](usecases/docs/pystencil/USECASES.md) | — |
| **VS Code extension** | [`vscode-extension/`](vscode-extension/) | Plain ES modules on the VS Code API; edits `.stc`, `.stcjs` and `.pystc`, runs them through the CLI and Python | [vscode-extension/README.md](vscode-extension/README.md) | [vscode-extension](usecases/docs/vscode-extension/USECASES.md) | — |
| **MCP server** | [`mcp/`](mcp/) | Rust, exposes the CLI's pipeline as MCP tools | [mcp/README.md](mcp/README.md) | — | [stencil-mcp](https://hub.docker.com/r/andrew1407/stencil-mcp) |
| **Collaboration server** | [`server/`](server/) | Go, stores/shares projects and announces their changes on a live feed | [server/README.md](server/README.md) | — | [stencil-server](https://hub.docker.com/r/andrew1407/stencil-server) |
| **Telegram bot** | [`bot/`](bot/) | .NET (C#), chat-driven editing over the CLI + server REST | [bot/README.md](bot/README.md) | [bot](usecases/docs/bot/USECASES.md) | [stencil-bot](https://hub.docker.com/r/andrew1407/stencil-bot) |

A companion **Chrome extension** ([`browser-extension/`](browser-extension/)) feeds the browser editor: it
lists, searches and filters every image on any web page and opens a chosen image in the
Stencil editor, with a quick in-page crop. A **VS Code extension**
([`vscode-extension/`](vscode-extension/)) gives `.stc` scripts (below) highlighting,
squiggles, completions, hovers and a Run button, and gives a saved `.stencil` project its own
icon. The cross-surface smoke harness lives in [`e2e/`](e2e/).

What each app looks like, scenario by scenario with screenshots and clips, is in
[`usecases/`](usecases/README.md) — one `USECASES.md` per app, including the
[extension](usecases/docs/browser-extension/USECASES.md) and the
[VS Code extension](usecases/docs/vscode-extension/USECASES.md); the images are regenerated by
`usecases/capture-runner/`, never edited by hand.

Every surface also carries an **AI assistant** — describe an edit in words and a model you
point Stencil at plans it. Setup guide: [AI assistant — setting up a model](#ai-assistant--setting-up-a-model).
Edits you want to repeat go in a **`.stc` script** instead:
[Scripts (`.stc`)](#scripts-stc).

How the pieces fit together — the shared core, the parity contract, the layer model per
app — is in [`ARCHITECTURE.md`](ARCHITECTURE.md).

## Development

No dependencies to install anywhere: each subproject runs on its platform's built-in
tooling (the desktop needs Qt 6; the C++ tests use a single Doctest header fetched at
configure time; the CLI shells out to a system `ffmpeg` for video input only).

| Subproject | Guide | Covers |
|---|---|---|
| Core | [core/README.md](core/README.md) | build & test the shared library |
| Browser | [browser/README.md](browser/README.md) | serve & test the app, the optional single-file build |
| Desktop | [desktop/README.md](desktop/README.md) | build, test & run the Qt app |
| CLI | [cli/README.md](cli/README.md) | build, test & run the Zig tool |
| Python | [pystencil/README.md](pystencil/README.md) | build & test the package |
| MCP server | [mcp/README.md](mcp/README.md) | build, test & register the server |
| Collaboration server | [server/README.md](server/README.md) | build, test & run the Go server |
| Telegram bot | [bot/README.md](bot/README.md) | build, test & run the bot |
| Chrome extension | [browser-extension/README.md](browser-extension/README.md) | load unpacked & test |
| VS Code extension | [vscode-extension/README.md](vscode-extension/README.md) | package the `.vsix`, install & test |
| E2E harness | [e2e/README.md](e2e/README.md) | run the cross-surface smoke suite |

**Docker.** Five subprojects ship a multi-stage `Dockerfile`, each its own image. **Build
them from the repo root** with `-f`: the first four compile `core/`, and all five embed
`common/`:

```bash
docker build -f browser/Dockerfile -t stencil-browser . && docker run --rm -p 8080:80 stencil-browser
docker build -f cli/Dockerfile -t stencil-cli . && docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/work" stencil-cli --help
docker build -f mcp/Dockerfile -t stencil-mcp . && docker run --rm -i --user "$(id -u):$(id -g)" -v "$PWD:/work" stencil-mcp
docker build -f bot/Dockerfile -t stencil-bot . && docker run --rm -e TELEGRAM_BOT_TOKEN=123:abc stencil-bot
docker build -f server/Dockerfile -t stencil-server .
```

For the full local stack — Postgres + Redis + the collaboration server (plus the browser
app and an on-demand `mcp` profile) — the repo-root [`docker-compose.yml`](docker-compose.yml)
wires it together; it also backs the full-stack [`e2e/`](e2e/) suite:

```bash
docker compose up --build server   # collab server on :8090 (REST/WS) + :8091 (TCP), with its db/redis
docker compose up -d --pull always # the released images instead of a build (STENCIL_TAG=<version> pins one)
```

## Scripts (`.stc`)

A **stencil script** is a plain-text file of `@` directives that batches the same edits over
one image, a folder or a glob — the repeatable counterpart to clicking and to asking the
assistant:

```stc
@source shots/*.png:          # every PNG in the folder
    @fit place-portrait center # measure on a portrait page, the aspect kept (cm only)
    @crop 10% 10% -10% -10%   # insets; a leading '-' measures from the far edge
    @filter sepia
    @line (0, 0) (100%, 100%)
    @save out/                # → out/<name>-stencil.png
```

Units are `px % cm mm in` (a number may be a fraction, `3/4in`), `#` starts a comment (except in a hex colour), `;` separates
statements on one line, `@stencil` defines a reusable template and `@undo` / `@redo` take
edits back. The parser lives in the shared core, so a script does the same thing on every
surface, and a script with **any error runs nothing**.

| Where | How you run one |
|---|---|
| [cli](cli/README.md) | `stencil --script edit.stc` (`--script-check` for diagnostics, `--script-plan` for the lowered JSON); `/script` and `/script-run` in `--console` |
| [browser](browser/README.md) | the script window in the Data toolbar (`Alt+Shift+S`), drag a `.stc` onto the page, or `stencil.execScript('@crop 10%')` |
| [desktop](desktop/README.md) | **Data ▸ Stencil Script…** (`Alt+Shift+S`), or drop a `.stc` on the window |
| [pystencil](pystencil/README.md) | `Editor.script(text)` / `run_script(path)`, the same three one-shot flags, `/script` in the REPL |
| [bot](bot/README.md) | `/script @crop 10% ; @filter bw`, or upload a `.stc` document |
| [mcp](mcp/README.md) | the `stencil_script` tool (`script_text` or `script_path`) |
| [VS Code](vscode-extension/README.md) | open a `.stc`: highlighting, squiggles, completions, hovers, and ▶ Run through the CLI |

The language is specified in [`contracts/stc/stc-contract.md`](contracts/stc/stc-contract.md),
with worked examples as the `tour-*` cases in
[`common/fixtures/script/`](common/fixtures/script/).

## AI assistant — setting up a model

Every surface ships an **LLM assistant**: you describe an edit in words ("make it sepia and
crop 10% off each side", "give me 3 variants: rotated, tinted, contoured") and the model
answers with a validated *op-plan* that runs through the very same operations the toolbar and
CLI flags use. Stencil ships **no model and no API key** — you point it at one. Four provider
choices, identical everywhere:

| Provider | What it is | Default endpoint |
|---|---|---|
| `ollama` | a local Ollama daemon (native `/api/chat`) | `http://localhost:11434` |
| `openai-compat` | any OpenAI-style server — LM Studio, `llama.cpp`, vLLM | `http://localhost:1234/v1` |
| `anthropic` | Claude, called straight from the app with **your own** Anthropic API key — no server needed. The key is kept only for the session (until the tab, app or console closes) and for at most 12 hours, and is never saved | `https://api.anthropic.com` |
| `stencil-server` | a [collaboration server](server/) proxying its own upstream key, which never leaves it | your configured server URL |

The GUI surfaces (browser, desktop, extension) additionally offer **`none` — assistant off**:
nothing is probed or sent and the assistant UI is hidden.

**Pick a vision-capable model.** Every turn ships the image you are working on, so a text-only
model still handles "crop 10% off each side" but cannot "outline the rabbit's head".

Where you set it, per surface:

| Surface | Where you set it | Stored as |
|---|---|---|
| [browser](browser/README.md) | the chat's **…** menu ▸ **Settings** (or `Alt+Shift+G`); scriptable as `stencil.llm` | `localStorage` key `drawingApp_llmSettings` |
| [desktop](desktop/README.md) | the chat dock's **…** menu ▸ **Settings** (or `Alt+Shift+G`, **View ▸ AI Assistant Settings…**), or **Settings ▸ AI assistant** | settings JSON: `llmProvider`, `llmBaseUrl`, `llmModel`, `llmApiKey`, `llmServerUrl` |
| [browser-extension](browser-extension/README.md) | **Options → AI assistant** | `chrome.storage.local` key `llmSettings` (+ `serverToken`) |
| [cli](cli/README.md) | `STENCIL_LLM_*` env; `/llm provider\|url\|model\|key\|server <value>` in-session (bare `/llm` prints the config). Ask with `/prompt` | env + session state |
| [pystencil](pystencil/README.md) | same env and console commands; in code, `LlmConfig(provider=…, model=…)` | env / `LlmConfig` args |
| [bot](bot/README.md) (no `anthropic`) | `STENCIL_LLM_*` (+ `STENCIL_LLM_SERVER_TOKEN`) in `bot/.env`. Ask with `/prompt` or `/chat` mode | env/`.env` |
| [mcp](mcp/README.md) (no `anthropic`: plain-http transport) | `STENCIL_LLM_*` + `STENCIL_LLM_SERVER_TOKEN` in `mcp/.env`; per-call `model` override on `stencil_prompt` | env/`.env` |

The env family is the same everywhere it applies: `STENCIL_LLM_PROVIDER`,
`STENCIL_LLM_BASE_URL`, `STENCIL_LLM_MODEL`, `STENCIL_LLM_API_KEY`, `STENCIL_LLM_SERVER_URL`
(plus `STENCIL_LLM_SERVER_TOKEN` for cli/mcp/bot). For example:

```bash
export STENCIL_LLM_PROVIDER=ollama
export STENCIL_LLM_BASE_URL=http://localhost:11434
export STENCIL_LLM_MODEL=llama3.2-vision
cd cli && ./zig-out/bin/stencil --console        # then: /prompt make it sepia
```

Conversations are session-only unless you opt in to **chat persistence** (off by default on
every surface: a "Save chats with projects" toggle in the browser and desktop, `/chat on|off`
in the cli/pystencil consoles, `/chat save on|off` in the bot).

Each surface's own README carries its settings UI and its endpoint keys; the collaboration
server's proxy keys are in [server/README.md](server/README.md#llm-proxy). The normative spec
is [`llm-contract.md`](contracts/llm/llm-contract.md), with provider wire mappings in
[`llm-providers.md`](contracts/llm/llm-providers.md), per-surface op profiles in
[`llm-profiles.md`](contracts/llm/llm-profiles.md) and chat persistence in
[`llm-chat.md`](contracts/llm/llm-chat.md).

## Claude Code integration

This repo ships a Claude Code **skill** and **agent** for driving Stencil from the editor:

- **`/stencil` skill** ([`.claude/skills/stencil/SKILL.md`](.claude/skills/stencil/SKILL.md)) —
  headless image/video editing via the Zig CLI: crop, rotate, tint/filter, draw a layout,
  grab a video frame, or make a blank page — for local files or `http(s)` URLs.
- **`stencil-operator` agent** ([`.claude/agents/stencil-operator.md`](.claude/agents/stencil-operator.md)) —
  drives any Stencil front-end end-to-end (CLI, desktop, browser, extension), preferring the
  `window.stencil` scripting facade over clicking through the UI.

For a tool-protocol integration that works with **any** MCP client, the **MCP server**
([`mcp/`](mcp/)) exposes the same editing pipeline as `stencil_edit` / `stencil_probe` tools
over stdio — register it with `claude mcp add stencil -- /path/to/stencil-mcp`. See
[mcp/README.md](mcp/README.md).
