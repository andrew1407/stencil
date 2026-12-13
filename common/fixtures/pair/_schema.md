# Pairing corpora

Pins `contracts/pair/pair-contract.md` for every surface that pairs: the browser
(`browser/tests/net/pair/`), the desktop (`desktop/tests/net/pair/`) and the cli (`cli/tests/pair/`). Hex strings are lowercase
bytes. A `caps` object overrides those `common/config/pair.json` caps for that case only.

## `frames.json` (§3–§4)

- `encode` — `{ frame: { type, stream, fin, payloadHex }, hex }`: encoding gives `hex`, decoding
  `hex` gives `frame`.
- `decodeErrors` — `{ hex, caps?, error }`: decoding one message fails with that close code.
- `chunk` — `{ type, stream, bytesHex, maxChunk, framesHex }`: a message cut into frames of at most
  `maxChunk` bytes, every frame full but the last, which carries FIN.
- `bodies` — `{ headText, bodyHex, hex }`: a stream body from a head's exact JSON text and a body.
- `receive` — `{ role, awaiting?, pictures?, cancelled?, admitted?, access?, caps?, frames, expect? | error }`: the
  frames fed in order to a receiver of that role (`awaiting` = the request streams a guest has
  open, `pictures` = those of them that asked `GET /pair/chat/images/{id}`, whose response body is held to
  `caps.maxChatImageBytes`, `cancelled` = the streams it cancelled before these frames, `admitted: false` = a host's
  guest not yet welcomed, `access: "view"` = a host's guest that views: the body of each request a
  viewer may not make — anything but a `GET`, `POST /auth/token` and `POST /pair/chat` — is dropped as
  it arrives, unbuffered and uncounted). `expect` lists the
  messages it yields — `json` for a JSON message, `head` + `bodyHex` for a stream body (`dropped: true`
  and an empty `bodyHex` for a body dropped so, answered 403 at FIN), neither for an empty one — in order
  unless `expectUnordered`; `error` is the code it closes with instead. The receiver holds what its
  unfinished requests (a host) or responses (a guest) buffer to `caps.maxGuestBytes` (§4): the case is
  one link, so its own total is the pool's.

## `hello.json` (§5)

- `cases` — `{ name, secret, guests, hello, expect }`: a host whose link holds the invite `secret` (`""` =
  none open) and `guests` other guests already welcomed answers one `hello` JSON from a raw peer with a
  welcome — `expect.name` the guest's name as the host keeps it — or closes the link with `expect.close`.
- `welcomes` — `{ name, welcome, twice?, expect }`: a guest that sent its hello takes one `welcome` JSON
  from a raw host (sent twice when `twice`) — `expect` `{ name, linkId, access }` as it keeps them — or
  closes the link with `expect.close`.

## `codes.json` (§8)

- `decode` — `{ kind, code, payload }`: the code decodes to exactly `payload` (unknown fields dropped, and
  every `a=candidate` line whose address is no IP literal or mDNS name dropped from `sdp`).
- `roundTrip` — `{ kind, payload }`: encode then decode gives `payload` back.
- `malformed` — `{ kind, code | fill, error }`: decoding fails with that reason; `fill` stands for the
  prefix followed by that many `A`s.
- `fingerprints` — `{ sdp, fingerprint }`: the normalized `a=fingerprint` line, or `null` (none, two that
  differ, or one malformed).
- `verify` — `{ a, b, code }`: the verification code of two fingerprints, either order.

## `routes.json` (§6)

The Go server walks the cases that are not about pairing against its own handlers
(`server/internal/httpapi/pairroutes_test.go`): each of those a paired host answers as the server does.

Each case runs on a fresh responder holding `seed` (records, layouts and file bytes; a file's
`ext` names its type as the server derives it) — or the case's own `seed`, which replaces it — its `caps`, when present, overriding the guests'
caps; the walker's guest is not the host's own, so its writes are charged. A seed entry with `shared: false` is a
project the host holds but never shared: a walker whose host has a local side puts it there, never in the shared set. Before the first step the walker mints a token;
a step's `auth` is `"token"` (default), `"none"` or `"wrong"`. A case's `access` (§6b) is its guest's,
`"edit"` when absent. A step is a `request` (`method`, `path`, `query`, `headers`, and a `json` or
`bodyHex` body) with its `expect`, an `unshare` of one id, an `access` that sets the guest's from
then on, or a `chat` (`true` / `false`) from which the host shares its chat or stops — the walker's chat
takes every message and answers none, so each one waits (stopping forgets them), all of them its one guest's,
and `caps.maxChatChars`, `caps.maxChatPending`, `caps.maxChatPendingPerGuest`, `caps.maxChatImages`,
`caps.maxChatImageBytes`, `caps.maxChatImageSide`, `caps.maxChatImagePixels`, `caps.maxJsonDepth`, `caps.maxJsonValues` and
`caps.maxRecordSide`, when the case names them, are the ones in force. The walker's chat holds no pictures, so every `GET /pair/chat/images/{id}` it asks is 404. Matching:

- `json` is partial: every key named must match, recursively; an array matches element for
  element and in length. `"$absent"` requires the key to be absent, `"$string"` any string,
  `"$number"` any number, `"$token"` a string starting with `token.prefix`.
- `headers` are compared by lower-case name; `bodyHex` is the exact body.
- `events`, when present, are exactly the events that step sent to the guest, matched as `json` is.

## `addresses.json` (§7)

- `linkIds` — `{ linkId, address }`: the pair address a link id names, or `null` for an id outside
  `address.linkIdPattern`, which names none.
- `addresses` — `{ url, pair }`: whether a URL is a pair address — `https`, and a host that is one
  valid link id followed by `address.suffix`, compared case-insensitively. Every surface keeps
  a URL it calls a pair address out of saved servers, invites, links and the assistant.
- `stun` — `{ stun, valid }`: whether the text is a STUN address a surface takes (§8):
  `stun:` (lower-case, no `//`), a host (letters, digits, `.` and `-`, or a bracketed IPv6
  address) and an optional port 1–65535, nothing else. The text is matched as it stands, untrimmed.
- `turn` — `{ turn, valid }`: the same for a TURN address: `turn:` and the same host and port. No
  `turns:`, no `?transport=` and no login in the address: the relay is UDP, and its username and
  password are their own fields (§8).
