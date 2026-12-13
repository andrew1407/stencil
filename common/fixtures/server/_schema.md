# Server wire corpus

Pins the shapes `server/internal/protocol` declares — the REST routes and the events feed — for the
server and every client that re-declares them. The server walks it against its real handlers
(`server/internal/httpapi/corpus_test.go`, `server/internal/hub/corpus_test.go`); each client walks it
against its own request builder and decoder: the browser (`browser/tests/net/serverCorpus.test.js`), the
extension (`browser-extension/tests/lib/connection/serverCorpus.test.js`), the desktop
(`desktop/tests/net/serverCorpus.headless.cpp`), the cli (`cli/tests/server/corpus_test.zig`), pystencil
(`pystencil/tests/server/test_server_corpus.py`) and the bot
(`bot/tests/Stencil.TelegramBot.Tests/Server/ServerCorpusTests.cs`).

## `exchanges.json`

- `token` — the session token every request holds, a live session `session` (`{ id, expiresAt }`);
  `admin` — the server's `ADMIN_TOKEN`.
- `seed` — `{ record, layout, files }`: the projects every case starts from, `record` exactly as the
  server answers it, `layout` its layout (`null` = none) and `files` its stored bytes by kind
  (`{ ext, bodyHex }`).
- `cases` — `{ name, server?, steps }`, each on a fresh server holding `seed`. `server.pageSize` is the
  server's `PROJECTS_PAGE_SIZE`; `server.llm: false` runs it with no model, otherwise its model answers
  `echo: <last message text>` as `claude-test`.
- A step is `{ request, response }`. `request` — `method`, `path` (no query), `query` (a string map,
  order free), `auth` (`"token"` when absent, `"admin"`, `"wrong"` = a token no session holds, `"none"`),
  `headers` (lower-case names), and a `json` or `bodyHex` body. `response` — `status`, `headers`
  (lower-case names, each compared exactly) and a `json` or `bodyHex` body; neither means no body.

Matching is exact: the same keys, array lengths and values. The server walker cannot fix what a run
stamps, so it compares by JSON type only `token` and `expiresAt` in a `/auth/token` answer, `id`,
`createdAt` and `updatedAt` in a `POST /projects` answer and its event, and `updatedAt` in any other
write's answer and event. A client builds each request it makes exactly as shown — method, path, query,
the bearer and the body — and decodes each answer into its own types with every field it models intact.
A client walks every case whose route it calls and names the cases it does not, so a new case fails
every walker until it is placed. The `llm-*` cases pin the server's answers; a client's own `/llm`
requests are `common/fixtures/llm/providerWire/server.json`, which every client already walks.

## `feed.json`

- `token` — the session token a hello carries.
- `hellos` — `{ name, frame }`: each opens the feed (the server answers no frame); a client's hello is
  one of them exactly, `clientId` aside when it mints its own.
- `notices` — `{ name, hello?, state?, frame }`: with a `hello`, the server refuses that hello with
  `frame` and hangs up; without one, `frame` is the goodbye a live feed gets. A `state` names what the
  server holds when it refuses a hello that would otherwise open the feed: `perIpFull` (the client's
  address already holds `MAX_CONNECTIONS_PER_IP` live connections), `serverFull` (the server holds
  `MAX_CONNECTIONS`), `helloThrottled` (the address has spent its failed-hello budget,
  `HELLO_RATE_PER_MINUTE`) or `storeDown` (the session store does not answer). A client never takes a
  notice for a project event.
- `events` — `{ name, from, frame }`: `frame` is the one frame the exchange case `from` publishes,
  compared as that case's answers are; a client decodes it into its own event.
