# Changelog — Stencil CLI

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- `--page-fit <mode>` and `--page-anchor <anchor>`, `/fit` in the console, `@fit` / `@page-fit` /
  `@page-anchor` in scripts (and as a `pageFit` action from `--script-plan`, which refuses a
  `@page-anchor` with no fit before it: `E_PLAN_ANCHOR_NO_FIT`) and the assistant's `pageFit` op; a written layout
  always carries `pageFit` and `pageAnchor`.
- `/pair chat on|off` shares the console's assistant chat with its guests (off by default): each prompt and
  answer reaches every guest, and a guest's message is answered here in turn, printed with its sender's name.
  A guest's message may only edit the shared picture — crop, rotate, filter, layout, formula, page, undo,
  redo: a plan naming anything else, or rendering variants, changes nothing and says so, and a guest's
  words never let the assistant open a file or a URL. A guest's message sends none of your `/upload`s,
  which stay staged for your own next prompt, and neither answers your ask card nor raises one: its
  question is dropped, said so. Eight messages wait at most; one more is refused until one is answered,
  and those still waiting are forgotten when you stop sharing.
  As a guest of a host that shares, the host's messages print as they come and a `/prompt` goes to the host's
  assistant instead of your own, until the host stops or the pairing ends. A viewer may ask; the answer
  changes nothing and says so (contracts/pair §6c). Meanwhile `/llm` names the host's assistant and
  whether it is connected, and changes nothing of your own.
- A viewer's console is read-only on its host's project: `/rotate`, `/crop`, `/filter`, `/apply`, `/script`,
  `/undo`, `/redo`, `/reset`, `/formula`, `/format`, `/upload`, `/blank`, `/paste`, `/rename`, the project's
  colour and notes, a bare `/save` and the sync push each change nothing and say you joined as a viewer,
  instead of editing here and failing at the host. They work again the moment the host makes you an editor
  (contracts/pair §6b).
- A pairing's long transfer no longer holds back the rest: a sender puts one frame of each waiting
  request or response on the link in turn, so a guest's join, an event or a short answer passes a large
  picture on its way. A host drops a viewer's refused upload as it arrives rather than holding it, holds
  one guest's unfinished uploads to `caps.maxGuestBytes`, and ends a link whose other side stopped reading
  after `timing.idleTimeoutMs` (contracts/pair §3–§4).
- `/pair remove <n>` disconnects guest n of `/pair status` alone: that guest is told the host removed it,
  the host's console names who left, and the pairing and the other guests go on.
- A guest's `joined` line says whether it joined as a viewer or an editor, and the console prints a line
  each time the host changes that; a host's line for a new guest names its access. A failed join says
  which host and why, and a pairing's end says why in words (`you left`, `the host removed you`, …)
  rather than its close code.
- A new guest is a viewer unless the host says otherwise: a bare `/pair invite` makes a viewer's code, and
  `/pair invite edit` an editor's (contracts/pair §6b).
- One invite waits unanswered at a time: `/pair invite` again says so until the first is accepted or expires.
  `/connect` refuses a pairing's address — it is reached only through `/pair`.
- A host's pairing ends the link of the guest holding the most unread bytes when its inbox fills, never
  your own editor's and no longer whichever guest happened to send next. A guest's `expiresAt` must be a
  whole number (at most 2^53−1); any other is refused `badRequest` (contracts/pair §6).
- `/pair invite view` makes an invite whose guest joins as a viewer, and `/pair access <n> view|edit` sets
  what guest n of `/pair status` may do; the host refuses a viewer's every write and tells that guest
  alone. `/pair status` names each guest's access, and a guest's own.
- The shared chat carries pictures (contracts/pair §6c). A host's message shows its staged `/upload`s and
  an answer the variants and pictures it saved; a guest's pictures go to the host's assistant with its
  message, whose line says how many came. As a guest, a `/prompt` sends your staged `/upload`s with it
  (PNG, JPEG or WebP, 16 MiB each, nine at most — anything else stops the send, saying why), and each
  entry's pictures are saved as `stencil-pair-chat/<entry>-<n>.<ext>` in the working directory, the path
  printed under it; a picture the host no longer holds says so. While a host shares, its chat is saved
  with no project, by `/save` or a server push alike, until it stops.
- `/open` of a launch link hands its project id or name to the fetch as one argument, and refuses one
  holding a control character.
- `-v` / `--version`: prints `stencil <version>`, then the DichES ecosystem and the source
  repository (from `common/config/about.json`), on stdout.
- Direct pairing in the console (`/pair`): host the open picture or join a host by trading an
  invite and an answer code, over WebRTC with no server, with the browser app, the desktop app or
  another console; `/pair stun stun:host[:port]` reaches past this network, and
  `/pair turn turn:host[:port] <username>` relays over a TURN server (UDP) when no direct path
  works — its password asked for hidden, held in memory only until `/pair turn off`, the console
  exits or 12 hours pass, and never put in a code. Both sides show the
  verification code; a guest follows the host's open
  project and edits sync both ways. Built in by default (`-Dpair=false` leaves it out) on every
  platform the console runs on. A peer sees this machine by its host name's first label (on
  Windows, its computer name). When the pairing ends, a guest's picture of the host's project
  clears, while a picture of its own stays, unlinked. A guest's new colour for a hosted blank is
  redrawn by the host in that colour, at the blank's size.

### Changed

- `--album` is `--landscape`, and the console's `/crop <spec> album` is `/crop <spec> landscape`
  (also the op plan's crop key `"landscape": true`); the old spelling is refused.

### Fixed

- A `--script-plan` one-axis crop whose derived side came out longer than the image is cut to the
  image, as `--script` cuts it, instead of naming an edge the plan executor refused.
- As host, a project a guest created gives its place under `caps.maxGuestProjects` back once it is unshared.
- A project the browser app saved, on a server or a pairing host, opens at its picture's size: the
  console read only the legacy `{width,height}` spelling of a layout's `cropRect`, so the canonical
  `{w,h}` every app writes cropped it to 1x1 px. Both spellings read now, canonical winning.
- A project opened by its id — `/fetch <id>`, a launch link, or a pairing guest following its host — is
  named as its server or host names it, in the status header and the `fetched` line, not by its id.
- The console ends when its terminal is closed under it, instead of hanging forever in the hang-up
  handler of a debug build while it hands the terminal back.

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
