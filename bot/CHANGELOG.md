# Changelog — Stencil Telegram bot

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- `/pagefit [mode] [anchor]` with a menu of option buttons, an undo step like `/page`; `@fit` in
  `/script` and the assistant's `pageFit` op set it without one, as the script contract asks.

### Changed

- `/crop <spec> album` is `/crop <spec> landscape`.
- The Docker image bundles the CLI 1.1.0, built without direct pairing (`-Dpair=false`): the bot drives the
  CLI headless, so the WebRTC libraries are neither fetched nor linked.
- Runs on .NET 11, with the Microsoft.Extensions 11 packages; the image builds on the .NET 11 SDK and runs on
  its Alpine runtime.
- Talks to the Telegram Bot API through its own client over the platform's `HttpClient`, in place of the
  Telegram.Bot package: the same methods and replies, flood waits up to a minute retried, and the last page of
  updates confirmed on shutdown so a restart never runs a command twice; a long poll left on a dead connection
  is dropped after 45 s instead of holding replies for 100 s.
- Keeps sessions in Redis through its own RESP2 client in place of StackExchange.Redis: one connection, redialled
  after Redis restarts, each command under a 5 s timeout. `REDIS_URL` takes the `redis://` or `rediss://` URL
  only; StackExchange's `host:port,option=value` configuration string is no longer read.
- Exits with code 1 when a background loop crashes, and stops the loops and the update poll when a start-up
  call to Telegram fails.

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
