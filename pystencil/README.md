# Stencil — Python package (`pystencil`)

[![pystencil version](https://img.shields.io/badge/pystencil-1.1.0-3572a5?logo=python&logoColor=white)](CHANGELOG.md)

A **stdlib-only** Python mirror of the browser editor's `window.stencil` facade and the
Zig [CLI](../cli/README.md)'s editing capabilities, driving the **same C++ `core/`** over
`ctypes`: load an image, crop / rotate it, apply a filter, draw a layout, save the result,
build layout JSON, and connect to a Stencil [collaboration server](../server/README.md) to
fetch, edit, and publish projects. For the project overview see the
[repository README](../README.md); for how the package is built,
[`ARCHITECTURE.md`](ARCHITECTURE.md); for what the console and the `Editor` look like,
[`usecases/docs/pystencil/USECASES.md`](../usecases/docs/pystencil/USECASES.md).

```python
from pystencil import Editor

(Editor()
    .load("photo.jpg")
    .crop("x1=10% x2=90% y1=10% y2=90%")
    .rotate_right()
    .apply_filter("sepia")
    .save("out.png"))
```

## Build

Needs **Python 3.9+** and a **C++17 compiler on `PATH`** (clang or gcc); no PyPI packages.
The native library is not committed — build it once from `core/`:

```bash
# from this directory (pystencil/)
python3 build.py            # compiles core/*.cpp + cliApi.cpp + the stb codec units → the shared lib,
                            # and copies the shared tables from common/config/ into pystencil/_data/
```

You don't have to run it by hand: the first time the package needs the core it builds it on
demand and caches the result, rebuilding whenever any source or header is newer than the
artifact.

PNG, BMP and **JPEG** are read and written. All three are read by the same stb decoder the
Zig CLI uses — any PNG bit depth, interlaced or not; top-down, palette and `BI_BITFIELDS`
BMPs such as macOS `sips` writes — and JPEG is written by its encoder (at the CLI's quality
90), compiled into the native library by the same C/C++ compiler. The build fetches stb's two headers once from
[github.com/nothings/stb](https://github.com/nothings/stb), at the commit the CLI pins, and
checks each against the SHA-256 in `stb/pin.json` — or reuses the CLI's own downloaded copy
when you have built the CLI. Offline, copy `stb_image.h` and `stb_image_write.h` from that
commit into `stb/cache/`; they are checked the same way. Without them the library still
builds, PNG and BMP read through slower pure-Python decoders that take only 8-bit,
non-interlaced PNGs and 24/32-bit uncompressed BMPs, and a JPEG raises a `CodecError` until
you run `python3 build.py` again with them available.

## Test

```bash
python3 -m unittest discover -s tests
STENCIL_SKIP_NATIVE=1 python3 -m unittest discover -s tests   # no C++ compiler needed
python3 -m unittest discover -s tests -p "bench_*.py"          # opt-in benchmarks
```

The suite is hermetic — no running server, no network. Native-backed cases build the library
on demand; `STENCIL_SKIP_NATIVE=1` skips them as a band.

## Quickstart

```python
from pystencil import Editor, Layout, Line, Point

ed = Editor()
ed.load("photo.jpg")                              # path | http(s) URL | bytes | Image
ed.crop("x1=10% x2=90% y1=10% y2=90%")            # crop spec (px/cm/mm/in/%/bare-px edges)
ed.rotate_right()                                 # quarter-turn clockwise (= rotate(+1))
ed.apply_filter("sepia")                          # "bw" | "sepia" | "invert" | "contour" | "none" | a colour → duotone

# Draw a red triangle over the result (coordinates are image pixels).
ed.draw(Layout(
    image_width=ed.image_size[0], image_height=ed.image_size[1],
    lines=[Line(points=[Point(50, 50), Point(750, 50), Point(400, 550)], color="#ff0000")],
))

ed.save("out.png")                     # encode the derived view → file (format from extension)
ed.save_layout("out.json")             # write the structured layout JSON
ed.save_project("proj.stencil")        # portable project file: image + layout + metadata
Editor().open_project("proj.stencil")  # …and read it back (or on any Stencil surface)
Editor.delete_project("old.stencil")   # delete a local .stencil file from disk
```

Every edit is chainable and snapshotted, so `undo()`, `redo()` and `reset()` walk the
history (64 states deep, the same cap every surface holds).

## Public API

### `Editor` (alias `Stencil`) — the facade

| Group | Methods |
|---|---|
| Source | `load(src, *, frame=, name=, source=, resource=)`, `blank(width=, height=, color="#ffffff", page="A4")` |
| Edits (chainable) | `rotate(q)`, `rotate_left()`, `rotate_right()`, `tilt(degrees, at=None)`, `rotate_line(n, degrees, at=None)`, `flip()`, `crop(spec=None, *, x1=, y1=, x2=, y2=, landscape=False)`, `set_filter(mode)`, `set_filter_color(color)`, `apply_filter(mode)`, `set_page_format(name, width=, height=)`, `set_page_fit(fit, anchor=None)`, `set_page_anchor(anchor)`, `draw(layout)`, `apply_layout(layout)` |
| Tilt | `tilt_by(degrees, at=None) -> float` (the degrees applied: drawn lines turn along and stop the angle at the picture's edge), `image_turn -> dict \| None` |
| One line's turn | `rotate_line(1, 30)` turns the first drawn line about its own centre, `rotate_line(-1, 90, at=(120, 80))` the last about a point, stopping at the picture's edge; `rotate_line_by(n, degrees, at=None) -> float` returns the degrees applied |
| History | `undo() -> bool`, `redo() -> bool`, `reset()` |
| Scripts | `script(text) -> ScriptResult`, `script_run(path) -> ScriptResult` |
| Render / save | `result() -> Image`, `save(path, fmt=None) -> Image`, `layout() -> Layout`, `save_layout(path=None) -> str`, `save_project(path)`, `open_project(src)` |
| Introspection | `image_size -> (w, h)`, `name -> str`, `page_format -> str`, `page_fit -> str`, `page_anchor -> str`, `page_mapping() -> (sx, sy, ox, oy)`, `pixel_to_page(x, y)`, `has_image() -> bool` |

`load` accepts a local path, an `http(s)://` URL, raw `bytes`, or an `Image`. `blank`'s
`page` is any ISO A/B/C format name (an unknown name falls back to A4). `set_page_format`
takes a format name or `"custom"` with `width`/`height` in cm (0.1–500). `set_page_fit` picks how
pixels map onto that page — `crop` (the default), `fitPortrait`/`fitLandscape` (stretch onto the
forced orientation) or `placePortrait`/`placeLandscape` (keep the aspect, sit at the anchor) —
and changes only the cm numbers, never the pixels. `crop` takes a
spec string or `x1/y1/x2/y2` edge kwargs. `draw` **appends** lines from a `Layout` / dict /
JSON string / list of `Line`; `apply_layout` **adopts** a layout's rotation + crop + filter +
lines wholesale.

### `Image` — RGBA8 buffer

```python
from pystencil import Image

img = Image.open("pic.jpg")                 # decode via codecs (PNG/BMP/JPEG)
img = Image.decode(raw_bytes)               # sniff + decode
img = Image.blank(800, 600, (255, 0, 0, 255))
img.width, img.height, img.pixel_count
png_bytes = img.encode("png")
img.save("out.bmp")                         # format from extension (.png/.bmp/.jpg), default png
clone = img.copy()
```

### `Layout` / `Line` / `Point` — structured JSON

Dataclasses whose JSON shape mirrors the browser's layout export (camelCase keys, optional
fields omitted when `None`):

```python
from pystencil import Layout, Line, Point

lay = Layout(
    image_width=800, image_height=600,
    lines=[Line(points=[Point(50, 50), Point(750, 550)],
                color="#FFFF00", thickness=2.0, point_size=4.0,
                style="solid", locked=False, fill_color="transparent")],
)
text = lay.to_json(indent=2)                # -> imageWidth/imageHeight/lines[...]
again = Layout.from_json(text)              # tolerant: missing fields → defaults
```

The optional layout fields (`imageFilter`, `filterColor`, `cropRect`, `rotationQuarters`,
`pageSize`, `customPageWidth`, `customPageHeight`, the formula trio) round-trip through
`from_dict` / `from_json` like every other client.

### `Core` / `get_core()` — the ctypes binding

The low-level surface, if you want the core transforms directly:

```python
from pystencil import get_core

core = get_core()
core.parse_color("rebeccapurple")           # -> (102, 51, 153, 255)
core.page_formats()                          # -> ["A0", "A1", ..., "C10"]
core.named_page_size("B5")                   # -> (17.6, 25.0) cm
core.default_blank_size_px(21.0, 29.7)       # -> (794, 1123) px @ 96 dpi
core.rotated_dims(800, 600, 1)               # -> (600, 800)
buf = bytearray(b"\xff\x00\x00\xff" * (w * h))   # in-place ops mutate the bytearray you pass
core.apply_filter("bw", buf, w * h)
core.apply_contour(buf, w, h)
core.rasterize_line(buf, w, h, [(10, 10), (90, 90)], color="#00ff00")
```

### `ServerConnection` / `ConnectionManager` — collaboration

A REST client (`urllib`, `Authorization: Bearer <token>`) for the collaboration server:

```python
from pystencil import ServerConnection, Editor

conn = ServerConnection("http://host:8090").connect()             # mints a token
conn = ServerConnection("http://host:8090", "<token>").connect()  # an admin-gated server
conn = ServerConnection("http://host:8090#token=<tok>").connect() # an invite link
proj = conn.create_remote_project("Shared", image=Editor().load("photo.png").result())
listing = conn.list_projects()
got = conn.get_project(proj["id"])
ed = Editor().load(conn.get_file(proj["id"], "original"))
ed.apply_filter("sepia")
conn.save_remote_project(proj["id"],
                         version=got["project"]["version"],
                         layout=ed.layout().to_dict(), image=ed.result())
```

A `ConnectionManager` holds several connections at once (`connect` / `disconnect` /
`reconnect` / `remote_projects`). Version conflicts surface as `ServerError(code="conflict")`.
Self-signed TLS is opt-in via an `ssl` context option. `conn.credential_kind` reports what the
supplied credential turned out to be (`"admin"`, `"session"`, `"none"`).

The client is REST-only, so it tracks a peer's changes by **polling**: `diff_projects(prev,
curr)` is a pure diff into `{id, kind, fields, project}` events, `poll_project_changes(previous)`
is one-shot, and `watch_projects(on_change=, interval=, stop=)` is a ready-made blocking loop —
on a single connection or aggregated across a `ConnectionManager`.

## Command line

`python -m pystencil` (installed as **`stencil-py`**) runs a one-shot pipeline or a
`/command` REPL, mirroring the [CLI](../cli/README.md):

```bash
python3 -m pystencil -i photo.jpg -c "x1=10% x2=90% y1=10% y2=90%" -r 1 --filter sepia out.png
python3 -m pystencil --blank b5 pink out.png
python3 -m pystencil -i photo.jpg --page-fit placePortrait --page-anchor bottomLeft \
  --save-layout out.json                                   # page cm under a fit
python3 -m pystencil --source-site https://example.com --source-filter img \
  --source-min-width 200 --source-count 10 shots/          # scrape a page's media into a directory
python3 -m pystencil --repl
```

REPL commands mirror the CLI console: `/upload`, `/source-upload` (alias `/scrape`),
`/blank`, `/format`, `/fit`, `/crop`, `/rotate`, `/tilt`, `/rotate-line`, `/flip`, `/filter`, `/apply`, `/undo`, `/redo`, `/reset`,
`/save`, `/layout`, `/script`, `/script-run`, `/connect`, `/connections`, `/fetch`,
`/prompt` (alias `/p`), `/picture [open|save n]`, `/llm` and `/chat on|off|clear`. A bare command that needs
arguments lists its options. `/layout [path]` has the same path semantics as
`Editor.save_layout` and the Zig CLI. `/upload` (and `--input`) also take a launch link — the
browser app's URL with `?source=…&frame=…`, `?blank=…&width=…&height=…` or
`?project=<origin>/projects/<ref>` pairs, or a `stencil://open?…` link — read as the commands it
stands for; the console connects its `connect=` servers first, sets its `llm-*` keys, and says what
it has no command for (`contracts/launch/launch-uri.md`).

## Scripts (`.stc`)

A `.stc` script batches the same edits over one image or a whole folder — the language is
the [`.stc` contract](../contracts/stc/stc-contract.md), parsed by the shared core, so a
script runs the same here, in the CLI, the desktop app and the browser.

```stc
@source shots/:              # every image in the folder
    @crop 10%                # inset every edge by 10%
    @fit fit-portrait         # page cm off a portrait page; pixels untouched
    @filter sepia
    @use line red, dashed, 3
    @rect (10%, 10%) (-10%, -10%)
    @save                    # -> shots/<name>-stencil.png
```

```bash
python3 -m pystencil --script edit.stc            # run it ('-' reads stdin)
python3 -m pystencil --script edit.stc -i a.png   # a script with no @source edits this input
python3 -m pystencil --script edit.stc --confine-output   # refuse a @save outside the cwd
python3 -m pystencil --script-check edit.stc      # file:line:col: error|warning: … [CODE]
python3 -m pystencil --script-plan edit.stc       # the script lowered to op-plan JSON (stdout)
```

`--script-check` and `--script-plan` print to **stdout** for an editor or an adapter to
parse; everything else goes to stderr. Both exit `1` when the script has an error, and a
script with any error runs nothing.

From Python, `Editor.script` runs a script against the image you already hold, and
`run_script` walks a whole file:

```python
from pystencil import Editor, parse_script, run_script

ed = Editor().load("photo.png")
result = ed.script("@crop 25%; @filter bw")        # ';' separates statements
result.applied, result.saved, result.diagnostics

run = run_script("edit.stc")                        # every @source block, every input
run.inputs, run.saved, run.has_errors

with parse_script(open("edit.stc").read()) as program:   # parse only
    for d in program.diagnostics:
        print(d.format("edit.stc"))
```

In the REPL, `/script <directives>` and `/script-run <file.stc>` apply to the loaded image;
a `@source` block is noted and skipped, since the console holds one picture, not a folder.
Two deviations from the CLI: `@frame` needs a video decoder pystencil does not have, and a
`@source` folder picks up only the formats `codecs` decodes (PNG, BMP, JPEG).

## LLM prompts

`pystencil.llm` implements the shared [LLM contract](../contracts/llm/llm-contract.md): the
model answers with an op-plan that is strictly validated and executed through the same
`Editor` methods above. Chat-only replies come back with zero actions; each plan variant
yields one extra output image.

```python
from pystencil import Editor, Chat, LlmClient, LlmConfig, execute_op_plan

# one-shot: ask the configured provider to edit this editor's image
ed = Editor().load("photo.jpg")
reply, outputs = ed.prompt("crop 10% off every edge and give me a sepia variant")
for i, img in enumerate(outputs):
    img.save("out-%d.png" % i)

# multi-turn: bounded history + the contract's image replay rule
chat = Chat(LlmClient(LlmConfig(provider="ollama", model="llama3.2-vision")))
reply, plan = chat.send("what should I crop?", images=[("image/png", ed.result().encode("png"))])
execute_op_plan(plan, ed)

# opt-in chat persistence: save the conversation with the project
ed.save_chats = True                  # OFF by default, like every surface
ed.attach_chat(chat)
ed.save_project("proj.stencil")
chat2 = Chat.from_doc(Editor().open_project("proj.stencil").chat_doc)

# several images in ONE turn: the plan's `image` ops switch the working image,
# `save` writes <name>.stencil beside the output
shots = [("image/png", open(p, "rb").read(), p) for p in ("cat.jpg", "dog.png")]
reply, _ = Editor().prompt("make each of them b&w and save them", images=shots)
```

Configuration is `LlmConfig(...)` args with env fallback (`LlmConfig.from_env()`):

| Env key | Meaning | Default |
|---|---|---|
| `STENCIL_LLM_PROVIDER` | `ollama` \| `openai-compat` \| `anthropic` \| `stencil-server` | `ollama` |
| `STENCIL_LLM_BASE_URL` | provider endpoint (`ollama`/`openai-compat`/`anthropic`) | `http://localhost:11434` / `http://localhost:1234/v1` / `https://api.anthropic.com` |
| `STENCIL_LLM_MODEL` | model name (empty = provider/server default) | empty |
| `STENCIL_LLM_API_KEY` | your key: optional Bearer on `openai-compat`, required on `anthropic` | empty |
| `STENCIL_LLM_SERVER_URL` | collaboration server proxying Anthropic (`stencil-server`) | empty |

For `stencil-server`, `LlmClient(LlmConfig(provider="stencil-server"), server=conn)` reuses a
`ServerConnection`'s URL and bearer token.

### Claude with your own API key

The `anthropic` provider talks to the Anthropic API directly — no Stencil server, no
session — with your own key:

```python
import os
from pystencil import Editor, LlmClient, LlmConfig

cfg = LlmConfig(provider="anthropic", api_key=os.environ["MY_ANTHROPIC_KEY"])
reply, outputs = Editor().load("photo.jpg").prompt("crop to the face", llm=LlmClient(cfg))
```

Or set `STENCIL_LLM_PROVIDER=anthropic` and `STENCIL_LLM_API_KEY`, and every client built
without a config picks them up. The model defaults to the one the Stencil server uses; set
`model=` to pick another.

The key stays in memory only: pystencil never writes it to a file, a project, a URL or a
log, `repr(cfg)` shows it as `<redacted>`, and the compiler pystencil may start to build
its native library does not inherit any `STENCIL_LLM_*` variable. A key lasts 12 hours
after it was set; after that the next request fails with `no API key for this session`
(an `LlmError` with `code == "llmDisabled"`) and nothing is sent until you set one again.

In the REPL:

```
/llm provider anthropic
/llm key                 # asks for the key without echoing it
/llm                     # shows the masked key and how long it has left
/prompt crop to the face
/llm key forget          # drops it now
```

With commands piped in rather than typed, `/llm key` takes the next input line as the key.
Failures say what to fix — out of credits, key rejected, unknown model, rate-limited,
unavailable — and never repeat the key. Two deviations from the richer clients: the `frame`
op raises `LlmExecutionError` (no video decoding here — extract frames with the CLI/desktop
and `load()` them), and attached images are not downscaled (no resampling) — pass
reasonably-sized images. Getting a provider running:
[root README → AI assistant](../README.md#ai-assistant--setting-up-a-model).
