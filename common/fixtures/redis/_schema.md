# Redis client corpus

Pins the two hand-written Redis clients to one reading of the wire and of `REDIS_URL`: the
server's bus (`server/internal/redisbus/`) and the bot's session store
(`bot/src/Stencil.TelegramBot.Infrastructure/Redis/`). Both speak RESP2 and never send `HELLO`.

- `commands.json` — `{ name, args, wire }`: the request `args` encode to exactly `wire`, an array
  of bulk strings whose lengths count UTF-8 bytes.
- `replies.json` — `{ name, wire, expect }`, `{ name, wire, invalid: true }` or
  `{ name, wire, pastCap: true }`: `wire` decodes to `expect`, one of `{"simple": s}`,
  `{"error": s}`, `{"int": n}`, `{"bulk": s}` (`null` for the null bulk), `{"array": [...]}` (`null`
  for the null array), nested; an `invalid` reply is refused as a protocol error. A truncated reply
  is `invalid` too: the reader meets the end of the stream. A `pastCap` reply is well-formed up to
  the cap it passes and is refused there, as a cap breach the reader tells apart from an `invalid`
  one, before it reads the bytes the header declares — so a bare header is enough to pin a cap. The
  caps: a bulk holds at most 67108864 bytes, an array 65536 elements; arrays nest four deep (a
  fifth array header, a null or an empty array's included, is past it); a line, its CRLF included,
  is at most 65536 bytes; and one reply is at most 67174400 wire bytes in all (a bulk at its cap
  plus one line's worth of framing), a bulk header that would pass it refused before its body.
  `wire` is a string, or an array of parts concatenated in order, each a string or
  `{ "repeat": s, "times": n }` (`s` written `n` times), for a wire too long to write out.
- `urls.json` — `{ name, url, expect }` or `{ name, url, invalid: true }`: `expect` is
  `{ host, port, tls, user, password, db }`; `user` and `password` are `""` when absent, `port`
  defaults to 6379 and `db` to 0. `redis://` is plain, `rediss://` TLS; the path is the database
  index; a query, another scheme, a missing host or a non-numeric database is `invalid`, and the
  refusal never quotes the URL, which may carry a password.
