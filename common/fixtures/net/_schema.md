# SSRF host corpus

Pins how every fetch guard reads a host and what `net/blockedRanges.json` says about it:
bot (`Application/Editing/AddressRanges.cs`), the extension (`src/lib/connection/urlGuard.js`),
pystencil (`_net.py`), cli (`src/net/host.zig`) and desktop (`src/net/fetchGuard.cpp`).

`hosts.json` — `{ name, host, address, expect?, loopbackName?, escaped? }`:

- `host` — the host as it stands in a URL authority: brackets and a zone ID may be present, and
  an IPv4 address may be in any `inet_aton` spelling. A walker that goes through a URL wraps an
  unbracketed IPv6 host in brackets and writes `%` as `%25`.
- `address` — the address the host names, compared as a parsed address rather than as text;
  `null` means the host is a name and no guard may read it as a literal.
- `expect` — one verdict, `"block"` or `"allow"`, per policy variant: `fetch`,
  `fetch+allowLoopback`, `serverTarget` and `serverTarget+allowPrivate` (the option after `+`
  is passed). Absent for a name, except an `escaped` one.
- `loopbackName` — `true` on a name a guard that cannot resolve (the extension) must still
  refuse as loopback, as it refuses `127.0.0.1`; a resolving guard judges the address it gets.
- `escaped` — `true` on a host spelled with a percent-escape that is no IPv6 zone ID. A walker
  writes it into a URL as is; an HTTP client decodes it before dialling, so every guard refuses
  it under every policy (`expect` all `block`) without reading or resolving it.

A surface that deliberately differs pins its measured verdict in its own override file, with a
one-line note; the corpus itself never changes to fit a surface.
