# Changelog — Stencil CLI

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- **Direct pairing** in the console (`/pair`). Host the open picture, or join a host by trading an invite and an
  answer code, over WebRTC with no server, with the browser app, the desktop app or another console.
  - `/pair stun` reaches past this network.
  - `/pair turn turn:host[:port] <username>` relays over TURN (UDP). Its password is asked for hidden, kept in memory
    only and never put in a code.
  - Both sides show the verification code, and edits sync both ways.
  - Built in by default; `-Dpair=false` leaves it out.
- Guest access: `/pair invite` makes a viewer's code and `/pair invite edit` an editor's. `/pair access <n> view|edit`
  changes a guest's access, and `/pair remove <n>` disconnects one guest. A viewer's editing commands refuse with a
  view-only reason.
- `/pair chat on|off` shares the assistant chat with guests, pictures included. A guest's message may only edit the
  shared picture and can never open a file or a URL. A guest's `/prompt` goes to the host's assistant.
- Pairing messages name the access, the host and the reason a join failed or a link ended.
- Page fit: `--page-fit <mode>`, `--page-anchor <anchor>`, `/fit`, `@fit` / `@page-fit` / `@page-anchor` in scripts
  (a `pageFit` action from `--script-plan`, with the new diagnostic `E_PLAN_ANCHOR_NO_FIT`) and the assistant's
  `pageFit` op. A written layout always carries `pageFit` and `pageAnchor`.
- `-v` / `--version` prints the version, the DichES ecosystem and the source repository.
- Tilt by any angle: `--tilt`, `--tilt-at` and `/tilt`. `/rotate-line` turns one drawn line.

### Changed

- `--album` is now `--landscape`, and `/crop <spec> album` is now `/crop <spec> landscape`, as is the op plan's crop
  key `"landscape": true`. The old spelling is refused.
- `/connect` refuses a pairing's address.

### Fixed

- A project the browser saved opens at its picture's size. Before, the canonical `cropRect` `{w,h}` was read as
  1×1 px.
- A `--script-plan` one-axis crop longer than the image is cut to the image, as `--script` cuts it.
- A project opened by id is named as its server or host names it.
- `/open` of a launch link refuses a project id holding a control character.
- The console ends when its terminal closes instead of hanging.

## [1.0.0]

Shipped in Stencil 1.0.0, the first release. A Zig command-line tool that recompiles the core and drives it headlessly.

### Added

- One-shot pipeline: an image, a video frame (through `ffmpeg`), a blank page or a
  `.stencil` project in; crop, `--album`, flip, rotate, layout, filter and `--thumbnail`;
  PNG, JPEG, BMP, TGA or a `.stencil` out.
- Local files and `http(s)` URLs as input, and launch links read as the flags they carry.
- `--script`, `--script-check`, `--script-plan` and `--script-emit`, which rewrites a `.stc`
  as JavaScript for the browser facade or Python for pystencil.
- `--source-site` scrape mode: a page's images, videos, posters and CSS backgrounds,
  filtered by category, format, name and size, paged and downloaded.
- `--prompt` for a model-planned edit, with `--plan-check` validating a plan for the
  adapters.
- A collaboration-server client: fetch a project by name, write a result back, publish a new
  project, list, inspect and update projects and download their stored files; tokens from
  flags, invite links or the environment.
- `--probe`, `--merge-lines`, `--no-clobber`, `--confine-output` and `--strict-fetch`.
- Console mode (`--console`): slash commands over one working image with full history, line
  editing, completion, clipboard paste and copy, multiple server connections, live `/sync`
  over the TCP feed, `/prompt` and `/llm`, and hand-offs to the browser and desktop apps
  with a live-linked `.stencil` file.
- A full-screen TUI (`--console-full-screen`) with a pinned logo, scrollback, mouse
  selection and accent themes.
- Release binaries for Linux (static musl), macOS and Windows, and a small Alpine Docker image
  with a minimal static FFmpeg for video frames.
