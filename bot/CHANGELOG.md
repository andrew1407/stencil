# Changelog — Stencil Telegram bot

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- `/pagefit [mode] [anchor]`, with a menu of option buttons. `@fit` in `/script` and the assistant's `pageFit` op set
  it too.
- `/tilt` tilts the picture by any angle, and `/rotateline` rotates one drawn line.

### Changed

- `/crop <spec> album` is now `/crop <spec> landscape`.
- Runs on .NET 11. The Docker image bundles the CLI 1.1.0, built without pairing.
- Its own Telegram Bot API client replaces the Telegram.Bot package. Flood waits are retried, updates are confirmed
  on shutdown so a restart never runs a command twice, and a dead long poll is dropped after 45 s.
- Its own Redis client replaces StackExchange.Redis, and redials after Redis restarts. `REDIS_URL` now takes only a
  `redis://` or `rediss://` URL.
- Exits with code 1 when a background loop crashes or a start-up call to Telegram fails.

### Fixed

- Tapping Stop always shows "Stopping…" before "Stopped".

## [1.0.0]

Shipped in Stencil 1.0.0, the first release. A .NET bot that drives the CLI and the collaboration server from a chat.

### Added

- Sources: a photo, an image file, an image link, a video frame, a blank page, a layout
  JSON, a `.stencil` project or a `.stc` script, with caption commands and albums.
- Edit commands, each with an inline button: crop, rotate, flip, filter, reset, undo, and
  downloads of the result, the layout JSON and the project.
- Drawing: lines, rectangles and polygons, with a pen of colour, thickness, point size,
  style and fill.
- `/script` for a one-line or uploaded `.stc`.
- The assistant: `/prompt`, a hands-free `/chat` mode, per-user chat-API profiles, Stop and
  Retry, variants as an album, and opt-in chat persistence in the server project.
- Page scraping into the chat (`/sourcesite`) or as the working image (`/sourceupload`).
- Server projects: connect (also by invite link), list, fetch, create, save, expiry, and
  live `/sync` with a peer's saves.
- Deep links in both directions: `/start` payloads from "Open in… → Telegram", and `/link`
  to the desktop app.
- A per-user allowlist that fails closed, bounded update queues, and session state in
  memory or Redis.
- A Docker image on .NET's Alpine runtime, with the static CLI and a minimal static FFmpeg.
