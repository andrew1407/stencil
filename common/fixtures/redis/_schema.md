# Redis client corpus

Pins the two hand-written Redis clients to one reading of the wire and of `REDIS_URL`: the
server's bus (`server/internal/redisbus/`) and the bot's session store
(`bot/src/Stencil.TelegramBot.Infrastructure/Redis/`). Both speak RESP2 and never send `HELLO`.

- `commands.json` — `{ name, args, wire }`: the request `args` encode to exactly `wire`, an array
  of bulk strings whose lengths count UTF-8 bytes.
- `replies.json` — `{ name, wire, expect }` or `{ name, wire, invalid: true }`: `wire` decodes to
  `expect`, one of `{"simple": s}`, `{"error": s}`, `{"int": n}`, `{"bulk": s}` (`null` for the
  null bulk), `{"array": [...]}` (`null` for the null array), nested; an `invalid` reply is refused
  as a protocol error. A truncated reply is `invalid` too: the reader meets the end of the stream.
- `urls.json` — `{ name, url, expect }` or `{ name, url, invalid: true }`: `expect` is
  `{ host, port, tls, user, password, db }`; `user` and `password` are `""` when absent, `port`
  defaults to 6379 and `db` to 0. `redis://` is plain, `rediss://` TLS; the path is the database
  index; a query, another scheme, a missing host or a non-numeric database is `invalid`, and the
  refusal never quotes the URL, which may carry a password.
