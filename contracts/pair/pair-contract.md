# Direct pairing

Two Stencil sessions co-edit with no collaboration server between them. One session **hosts**: it
answers the server's REST surface for the projects it chose to share. The others **join** as
guests: each is the ordinary server client (`ServerConnection` in the browser, `ServerClient` on
the desktop, `server.Client` in the cli) over a tunnel instead of HTTP. Every rule a server connection keeps — the
handshake, the version guard and its 409 merge, the live feed, the file routes — holds unchanged
over a pairing, because the guest cannot tell the two apart.

The numbers and words are **`common/config/pair.json`**; the conformance corpora are
**`common/fixtures/pair/`** (`frames.json`, `hello.json`, `codes.json`, `routes.json`, `addresses.json`), walked by
`browser/js/net/pair/` (the reference), `desktop/src/net/pair/` and `cli/src/pair/`.

## 1. Roles

| Role | Is | Holds |
|---|---|---|
| host | the session that pairs out its projects | the responder (§6), the shared set, one version counter per shared project |
| guest | a session that joined a host | one connection whose address is the pair address (§7) |
| own guest | the host's own editor, linked to its responder through a loopback link | the same push → 409 → merge path every guest takes |

The host never writes a shared project except through its responder: its editor is a guest like
any other, so a stroke from the host and a stroke from a guest meet in the same version guard. A
pairing that ends leaves the host's projects plain local projects at the last accepted state.

## 2. Links

A link is a reliable, ordered, message-preserving pipe between two sessions:
`send(bytes)`, `onMessage(bytes)`, `onClose(code)`, `close(code)`, `maxChunk` (the largest
message it carries) and `bufferedAmount` (bytes queued, not yet on the wire).

| Body | `maxChunk` (`chunk.*`) | Carries |
|---|---|---|
| loopback | `loopback` | an in-memory pair; tests and the host's own guest |
| WebRTC | `rtc` | one ordered, reliable data channel labelled `rtc.channelLabel`; a writer waits while `bufferedAmount` is over `rtc.bufferedHighBytes` and resumes at `rtc.bufferedLowBytes` |

**One link message is exactly one frame.** A link never splits or joins frames; a message that
is not one whole frame closes the link.

## 3. Frames

Every frame is a 10-byte header and a payload, big-endian:

| Offset | Size | Field |
|---|---|---|
| 0 | u8 | type (`frame.types`) |
| 1 | u8 | flags: bit 0 = FIN; every other bit is zero |
| 2 | u32 | stream id |
| 6 | u32 | payload length — equals the message length minus 10 |
| 10 | … | payload |

A **message** is the run of frames with one type and one stream id, the last flagged FIN. Frames
of different streams interleave; frames of one stream arrive in order. An empty frame adds nothing to
its message, so a run of them holds nothing (`frames.json` `receive`).

**A sender takes turns.** Each `request` or `response` stream is a lane of its own (its `cancel`
rides it, after the request's frames); every other message — `hello`, `welcome`, `event`, `ping`,
`pong` — shares one lane, in the order sent. A sender puts one frame of each waiting lane on the
link in turn, so a long body never holds back an event, a pong or a short answer.

| Type | Stream | Sender | Message |
|---|---|---|---|
| `hello` | 0 | guest | JSON `{v, name, clientId, secret?}` — the first message a guest sends |
| `welcome` | 0 | host | JSON `{v, name, linkId, access}` — the hello was accepted; `access` is §6b's |
| `bye` | 0 | either | JSON `{code, message?}` — the sender closes the link after it |
| `request` | odd | guest | a stream body (below) |
| `response` | the request's | host | a stream body |
| `event` | even, ≥ 2 | host | JSON — the server's live-feed message (`{type: "project-event", event, project}`) |
| `cancel` | the request's | guest | empty, FIN — the guest no longer wants the answer |
| `ping`, `pong` | 0 | either | empty, FIN — a ping is answered by a pong |

A **stream body** is a u32 head length, the head as UTF-8 JSON, then the raw body bytes:

- request head `{method, path, query, headers}` — `query` is the URL query without `?` (`""` for
  none), `headers` lower-case names to strings (`authorization`, `content-type`,
  `if-none-match`).
- response head `{status, headers}` — `content-type`, `etag`.

`v` is `protocolVersion`; a hello whose `v` differs is answered `bye versionMismatch`. Each
opener's stream ids increase, so none is reused within a link. A request opens its stream; its
response or a cancel closes it. A guest that sends `cancel` drops every later `response` frame of
that stream, unbuffered, up to the one with FIN (it remembers the last `maxStreams` it cancelled);
a host that hears it sends no more of that response and ends the stream with one empty FIN frame,
unless the response's last frame has already left. A file's `content-type` is derived from its `ext` as the server
derives it (`common/config/mediaTypes.json` `surfaces.server.image` and `mimeOverrides`, `json`).

## 4. Caps

Each cap is a `caps.*` value, checked as bytes arrive, before anything is buffered past it. Any
violation closes the link with the code beside it (after a best-effort `bye`).

| Cap | Code |
|---|---|
| a frame over `maxFrameBytes`, or a header shorter than 10 bytes | `frameTooLarge` · `badFrame` |
| a payload length that is not the message length minus 10 | `lengthMismatch` |
| a flag bit other than FIN | `badFlags` |
| a `cancel`, `ping` or `pong` with a payload, or without FIN | `badFrame` |
| a type outside `frame.types` · a type this role never receives | `unknownType` · `unexpectedType` |
| a JSON message over `maxJsonBytes` · not a JSON object, or nested deeper than `maxJsonDepth` | `jsonTooLarge` · `badJson` |
| a head length over `maxHeadBytes` · a head that is not an object with its fields, or nested deeper than `maxJsonDepth` | `headTooLarge` · `badHead` |
| a body over `maxBodyBytes` · a response to a guest's `GET /pair/chat/images/{id}` whose body is over `maxChatImageBytes` | `bodyTooLarge` |
| a stream id of the wrong parity or role, a frame on a closed stream, a response to no open request, a second frame on a FIN'd stream | `badStream` |
| more than `maxStreams` request or response streams open in one direction — a host's request stays open until its response's last frame has left — or a second `hello`, `welcome`, `bye` or `event` whose first frame is not its last begun before the unfinished one ends (they share one lane, §3; one whole in a single frame may pass it, as a parting `bye` does) | `tooManyStreams` |
| a guest past `maxGuests` | `tooManyGuests` |
| nothing received for `timing.idleTimeoutMs` (each side pings every `timing.pingIntervalMs`) | `idle` |
| any message but `hello` (or `ping`/`pong`/`bye`) before a hello is accepted, refused on its first frame | `beforeHello` |

**JSON depth.** Every JSON a peer supplies — a JSON message, a stream head, a request body the host
parses, a signaling code's payload (§8), and a response body or event a guest parses from the host — is
refused before it is parsed when it nests deeper than `caps.maxJsonDepth`: each `[` or `{` outside a
string is one level (a top-level object is depth 1), counted by a scan over the bytes that skips
strings and their escapes; a `]` or `}` that closes no open level is refused the same way, and so is one
in which the same scan counts more than `caps.maxJsonValues` `[`, `{` and `,` — so a body of many small
values never costs a parser far more than its bytes (the cap holds a layout of `LIMITS.layoutPointsMax`
points). A JSON message closes `badJson`, a head `badHead`, a request body is answered
`400 badRequest` `invalid JSON body` (§6), a code is malformed (`json`), and a response body fails its
request as a malformed answer does. A guest parses every response body but the bytes of a 2xx to a
file's or a chat picture's `GET`.

**What a peer buffers.** Once a request's head is whole the host knows what it asks. A body that could
change nothing — any request a `view` guest (§6b) may not make — is dropped as it arrives, unbuffered
and counting nothing, and the request is answered its 403 at FIN. What an unfinished request holds is
the bytes of it kept so far (the u32, the head and the body). A guest reads a chat picture's answer to
`caps.maxChatImageBytes` (§6c), refusing it as it arrives rather than buffering it to `maxBodyBytes`, so a
host never holds a picture past that cap. The unfinished requests of all guests'
links together — never the host's own guest's — hold at most `caps.maxGuestBytes`: the frame that takes
them past it closes, `bodyTooLarge`, the guest link holding the most of them — the link it arrived on
when no other holds more — and a link closed gives back all it held. A guest's unfinished responses
hold at most `caps.maxGuestBytes` together (the host's own guest's, from its own responder, aside); the
frame that takes them past it closes the guest's link `bodyTooLarge`. A response or request finished,
or a stream cancelled, gives back its bytes.

**A writer that stalls.** A ping arriving while a pong still waits adds none, and a tick adds no
second ping. A link that has frames waiting and has taken none for `timing.idleTimeoutMs` is closed
`idle`: a peer that stops reading cannot make its sender queue for ever. Nor can one that reads too
slowly: a host's link to a guest (never its own) whose waiting outgoing messages — events, answers and
their bodies, queued and not yet on the link — hold more than `caps.maxGuestBytes` is closed `idle`.
A frame the link refuses to take ends the link `linkLost`: its peer would hold that stream half open.

**Characters** — in `maxNameChars`, `maxIdChars`, `maxProjectNameChars` and `maxChatChars` — are
Unicode code points, never UTF-16 units or bytes, so every surface cuts and refuses at the same place.
**Control characters removed** — from a name, a `by` or a project name a peer sent — are C0
(U+0000–U+001F), DEL, C1 (U+0080–U+009F) and the bidi and format controls U+061C, U+200E, U+200F,
U+202A–U+202E and U+2066–U+2069; a lone surrogate becomes U+FFFD, so none survives. They are removed
first, then the cut counts code points (`hello.json`).

A guest holds its own requests to `maxStreams`: one more waits until a response's last frame, or the
FIN that ends a cancelled one, has come, so a host never counts a stream too many against it.

`maxBodyBytes` is the 64 MiB fetch cap every surface reads a server's reply under
(`browser/js/net/cappedBody.js`). A request's timeout is silence: from when its last frame has
left, a request that goes `timing.requestTimeoutMs` without a frame of its response is answered as
the platform's own fetch timeout answers, and its stream is cancelled — so a slow link's long
answer completes while its frames keep coming.

## 5. The hello

The guest's first message is `hello`. The host answers within `timing.helloTimeoutMs`:

- **WebRTC:** `secret` must equal the invite's (§8), compared in constant time; a wrong or absent
  one is `bye badSecret`. The secret is never shown and never stored.

Only an invite's secret lets a guest in: a hello on a link that carries none — any but the host's own
guest's — is `bye refused`, and one not answered in time closes the link `idle`.

A hello is judged in this order, the first failure closing the link: its `v` (absent or any other value,
`versionMismatch`), an invite's secret at all (`refused`), that secret (`badSecret`), then room — `maxGuests`
guests already welcomed besides the host's own is `tooManyGuests`. A second `hello` on a welcomed link
closes it `badStream`.

A guest judges the `welcome` the same way: its `v` first (`versionMismatch`), then its `linkId`, which
must be a string matching `address.linkIdPattern` (anything else, `badJson`); a second `welcome` closes
the link `badStream`. Its `name` is cleaned as a hello's is, and its `access` taken as §6b says
(`hello.json` `welcomes`).

A host may end one guest's link while the pairing goes on — its user's choice, never a peer's —
with `bye removed`; that guest's pairing ends, every other guest's stays.

After `welcome` the guest's tunnel may send requests. A guest whose first handshake over a welcomed link
fails may end its join or try again; one that tries again waits `retry.firstMs` after the first failure,
doubling after each, to at most `retry.maxMs`. `name` — in the hello, the welcome and both codes
— names the device to its peer, never a project or a file: the
desktop's and the CLI's host name, its first label only (no `.local` or other domain; Windows' computer
name), `Stencil` or `Stencil CLI` for none or `localhost`, and a browser's browser and system
("Chrome on macOS"). It is
at most `caps.maxNameChars` characters, control characters removed; it is shown, never interpreted.

## 6. Routes

The responder answers the server routes below over the host's shared set, with the shapes of
`server/internal/protocol/project.go`. Error bodies are `{code, message}`.

| Route | Answer |
|---|---|
| `POST /auth/token` | 200 `{token, expiresAt: 0}` — a link-scoped token (`token.prefix` + random); a link keeps its newest `token.maxPerLink`, an older one answering 401 |
| any other route without `authorization: Bearer <that token>` | 401 `unauthorized` |
| `GET /projects` | 200 `{projects}` — every shared record, `updatedAt` descending, no `nextCursor` |
| `POST /projects` | 201 the record, version 0 — a new host project, shared, a guest's empty editor's included (a server refuses a project with no picture; a peer keeps one); 400 `badRequest` for a field of the wrong type or a record too large (below), and `invalid JSON body` for a body that is not a JSON object or nests past `caps.maxJsonDepth` (§4) |
| `GET /projects/{id}` | 200 `{project, layout}` with `etag: "v<version>"`; a matching `if-none-match` is a bodiless 304 |
| `PUT /projects/{id}` | 200 the record at version + 1; a `version` that is not the current one is 409 `conflict`; 400 `badRequest` as a create |
| `DELETE /projects/{id}` | 403 `forbidden` — a guest never deletes a host's project |
| `GET /projects/{id}/files/{kind}` | 200 the bytes with their `content-type`; none stored is 404 |
| `POST /projects/{id}/files/{kind}` | 201 `{path, w, h, originalHash?}`, `path` `projects/<id>/<kind>.<ext>` as the server's filestore names it; the version moves by one. An `ext` (default `png`; a leading `.` and capitals folded) outside `^[0-9a-z]{1,8}$` is 400 `badRequest`, as the server's filestore refuses it. A guest's `original` for a project whose picture is already stored is 403 `forbidden` (§6a), however close together two uploads arrive |
| `DELETE /projects/{id}/files/{kind}` | 204 for `video`, `chat`, `variant1`–`variant8`, with no version bump and no event, as the server's — a guest's removal of a file the host held is told to the host's user alone; 400 for `original`/`result`; a guest's `video` is 403 `forbidden` (§6a) |
| `GET /llm/info` | 200 `{enabled: false}` |
| `POST /llm/chat` | 503 `llmDisabled` — a peer never proxies a server's assistant |
| `POST /pair/chat` | 202 `{}` — a message to the host's shared chat (§6c); 409 `chatOff` while it is not shared; 400 `badRequest` `invalid JSON body` for a body that is not a JSON object or nests past `caps.maxJsonDepth`, and `badRequest` for a `text` that is not a string, or that, less its leading and trailing ASCII white space (space, tab, CR, LF), is over `caps.maxChatChars`, or empty with no picture, or for `images` that break §6c's picture rules; 429 `rateLimited` while `caps.maxChatPending` messages already wait, or `caps.maxChatPendingPerGuest` of this guest's |
| `GET /pair/chat/images/{id}` | 200 the picture's bytes with its `type` as `content-type` and `x-content-type-options: nosniff`; 404 `notFound` for an id the host does not hold, or while it does not share |
| anything else, or an id not in the shared set — one never shared, or unshared — on every project and file route (a `DELETE` of `original`/`result` aside, 400 as above) | 404 `notFound` |
| a path with a `%` not followed by two hex digits (`%+F`, `%-1`, `%G0`, a trailing `%`) | 400 `badRequest`, before the token is asked for, as the server's HTTP stack refuses such a request line |
| a path whose segment does not percent-decode to UTF-8, or decodes to `/`, `.` or `..` | 404 `notFound`, before the token is asked for |

A guest's write is charged to the guests' caps; the host's own editor's is not. Projects guests
create and the host still shares number at most `caps.maxGuestProjects` — an unshare gives its
place back — and what guests' writes hold
— each project's record and layout as compact UTF-8 JSON, and each file's bytes, a rewrite or a
delete swapping or dropping its own charge, an unshare dropping the project's — stays within
`caps.maxGuestBytes`. A write past either is 507 `internal`, as a server whose storage quota is spent
answers, and changes nothing.

A file kind outside the server's allow-list is 400 `badRequest`. `original` sets `hasImage`,
`imageW`, `imageH` (from the `w`, `h` query: each absent or empty for 0, else an integer
0–`caps.maxRecordSide`, any other 400 `badRequest`) and `originalHash` (SHA-256, lowercase hex);
`result` sets `hasResult`. A PUT patches only the fields it names (`name`, `color`,
`description`, `keywords`, `blankColor`, `expiresAt`, `layout`), as the server's does.

A create or a PUT is checked before it changes anything, the host's own included. Each field has the
type the server decodes — `name`, `source`, `resource`, `color`, `description`, `blankColor` strings,
`keywords` an array of strings, `hasImage` a boolean, `imageW` and `imageH` integers 0–`caps.maxRecordSide`,
`expiresAt` a whole number of milliseconds JavaScript holds exactly (0 to 2^53−1, as the server takes it); a `null` field is an absent one — and the record, as the compact JSON an
`event` carries, is at most `caps.maxRecordBytes`, so it always rides one event. Anything else is 400
`badRequest`: no charge, no event, the version unmoved. The host's user sharing a project of its own
whose record is past `caps.maxRecordBytes` is refused the same way: nothing is shared, and the user is
told why.

Every accepted write sends an `event` to **every** guest, the writer included (the client's echo
guard drops its own): `created` for `POST /projects`, `updated` for a PUT or a file write. A
project the host stops sharing is sent as `deleted`. An event's `project` never carries `layout`.

## 6a. Following and ownership

**Following.** A host may lead its guests' editors; it does by default, and its user can turn it
off (the host's own setting, never a guest's). While it leads, every project its own editor opens
or creates is shared, and the host sends each guest but its own an `event`
`{type: "focus", projectId, name}`: the shared project its editor shows, or `projectId: null`
while it shows none (`name` is then `""`). It sends one to each guest right after that guest's
`welcome`, and again whenever its editor moves. When the host stops leading it sends nothing more,
and a guest joining later is sent nothing. A host that unshares the open project leads to `null`
rather than sharing it again.

A guest validates a focus event before acting: `projectId` is `null` or a string of 1 to
`caps.maxIdChars` characters, `name` a string cut to `caps.maxProjectNameChars` with control
characters removed; any other event is dropped. A guest then:

- opens the project from the host, as from any server (a local project already linked to it is
  switched to instead);
- on `projectId: null`, clears its editor only while it shows one of the host's projects;
- on the first focus of a pairing, asks its user first when its editor holds a picture or a
  project that is not the host's, and keeps it on a no; every later focus is followed without
  asking. A focus that arrives while the guest is still joining is followed once it has joined.

**Ownership.** What the host's projects show is the host's: a guest never replaces a picture or a
video (a `POST` of its `original` or `video` file on a project that already stores one) or removes a
video (a `DELETE` of its `video` file) — each 403 `forbidden`, and a guest's editor offers none of
them. A guest may still give a project its first stored picture, so a project it creates on the host
gets one — even when its create already claimed `hasImage` — and its first video. A guest's
`blankColor` on a project that holds a picture and is no blank is dropped from its `PUT`, the rest of
which applies: a photo never becomes a blank at a guest's word. A guest recolours a host's blank by
its `blankColor` alone (a `PUT`): the host then redraws that blank in the new colour itself — in its open editor,
else at its stored picture's own size, never a size only a guest named, and none past the decode
cap — and stores the picture as its own write, so no picture
bytes a guest sent ever replace the host's.

**New work.** A guest joins one host at a time. While joined, a new image, video frame or blank asks
its user whether it goes to the host (a new project there, `POST /projects`) or stays local, unless
a picker on screen already named the place; it never lands on the host's open project. A server
picker lists the host by its `name` (`Host · <name>`), never its pair address. A guest's local
project can be saved to the host (it stays, linked), moved there (the local copy goes) or copied; a
host's project can be copied to a new local one, never moved off the host or deleted.

On the host, a picture laid over an open shared project (a blank, a paste) replaces that project's
picture in place, through its own guest, so every guest sees it.

## 6b. Access

Each guest's link has an access, `edit` or `view`, which only the host's user sets: for an invite
before it is answered (`view` unless chosen), for a tab joiner as it is let in (`view` unless chosen),
and for a joined guest at any time. A guest never sets its own, and the host's own guest is always
`edit`.

A `view` guest reads (every `GET` — a shared chat's pictures too — `POST /auth/token`, and `POST /pair/chat` §6c); every other request it sends is 403
`forbidden`, checked by the host before the route and before any charge, so it changes nothing and
sends no event. The `welcome` names the guest's access; a change is sent to that guest alone as an
`event` `{type: "access", access}`. A guest takes `access` only when it is exactly `edit` or `view`
(a welcome without one is `edit`); any other access event is dropped. While a `view` guest's editor
shows one of the host's projects, it offers no edit: lines, points, colours, the tint, crop, turns,
flips, the picture and the project's name, colour and notes are read-only there, each control
saying so. That holds for every way in, not only the controls: a context menu, a layout or a
picture pasted or dropped onto it, a script, the console and its scripting facade, and the
guest's own assistant all change nothing there and say why. A guest says its access wherever it says it is connected (the toolbar tip's status line).
Each front-end also tells its user when a guest joins with its access and when the host changes it,
the guest and the host both (a toast, or a console line).

## 6c. Shared chat

A host may share its assistant chat (*Share the assistant chat*, off by default, the host's own
setting and never a guest's, as following is). While it shares, one transcript — the host's — shows
on the host and every guest, and the host's assistant answers every message, whoever sent it: no
key, provider or quota of the host's crosses a link, only the transcript's words and pictures. While
it shares, the shared chat is stored nowhere: the host saves none of it with its project, as no
guest does; once it stops, each side's chat is its own again.

The host sends each guest but its own an `event` `{type: "chat", on}`: `on: true` right after that
guest's `welcome` while it shares and whenever it starts, `on: false` when it stops. Each `on: true`
starts the shared transcript empty; the host then sends every entry, oldest first, and each entry
added or changed after, as `{type: "chatEntry", id, role, text, by, pending, images}`: `id` a
positive integer naming the entry (a later one with the same id replaces it in its place, so the
transcript keeps the order its entries began in), `role` `user` or
`assistant`, `text` the entry's words, `by` the sender's `name` on a `user` entry (`""` otherwise),
`pending` true while an answer is still coming, and `images` the pictures the entry shows, oldest
first — on a `user` entry what its sender attached, on an `assistant` entry what the answer made —
each `{id, type}` (absent or empty for none). A transcript is the last `caps.maxChatEntries`
entries; an entry's `text` is cut to `caps.maxChatChars` and its `images` to `caps.maxChatImages`.
Cards (an answer's question, its previews) stay on the host.

**Pictures.** An image's bytes never ride an event: a guest reads them as
`GET /pair/chat/images/{id}` (§6), its `id` matching `chat.imageIdPattern` and named by the host,
its `type` one of `chat.imageTypes`. The host holds the pictures of the entries it holds, at most
`caps.maxChatImageStore` bytes in all, the oldest going first, and none past `caps.maxChatImageBytes`; a
picture it does not hold is 404,
and the guest shows its place empty, saying so. A guest attaches pictures to its message as
`POST /pair/chat` `{text, images}` — `text` always a string, `images` absent or an array — each
`{type, data}` with `data` the picture's bytes in padded standard base64 —
at most `caps.maxChatImages`, each `type` one of `chat.imageTypes`, at most `caps.maxChatImageBytes`
decoded, its bytes starting with that type's signature (PNG, JPEG, WebP), and its header declaring a
size within the caps: a PNG's `IHDR`, a JPEG's first frame header (SOF0–SOF15 but DHT `C4`, JPG `C8` and
DAC `CC`, walked as `common/fixtures/imageHeader/cases.json` pins it), a WebP's `VP8 `, `VP8L` or `VP8X`
chunk. A side over `caps.maxChatImageSide`, more than `caps.maxChatImagePixels` pixels, or a size its
header does not give is refused 400, as a wrong signature is. `text` may be empty when a picture goes,
and the whole body is within `caps.maxBodyBytes` (nine pictures at the cap, in base64, fit). A guest
applies the same check to each picture it reads from the host — one refused is shown as gone — and its
send path downscales what the host would refuse, or refuses it saying why.

After each transcript, and whenever its assistant's reachability changes, the host also sends
`{type: "chatStatus", ready}`: `ready` true while its assistant answered its last check (a host that
runs no check sends whether it has an assistant set up at all). Nothing else of its assistant goes.

A guest validates these events before acting — `on` and `ready` booleans; `id` an integer from 1 to
`chat.maxEntryId`, `role` one of the two, `text` a string, `by` a string cut to `caps.maxNameChars` with control
characters removed, `pending` a boolean, `images` absent or an array of at most `caps.maxChatImages`
objects whose `id` matches `chat.imageIdPattern` and whose `type` is one of `chat.imageTypes` — and
drops any other. A guest then:

- on `on: true`, sets its own transcript aside (kept, never saved over) and shows the host's in its
  place, its own entries leaving and the host's arriving as the motion mode moves any entry;
- while shared, sends what its user types, and the pictures it attaches, as `POST /pair/chat`
  `{text, images}` instead of asking its own assistant, the entry arriving back from the host like
  any other;
- shows each entry's pictures as its own chat shows a message's, read from the host;
- while shared, shows the host's assistant as its own: its assistant status is the host's `ready`
  (connected or not) and names whose assistant answers, and its own assistant settings can be
  neither opened nor changed — from their control, a shortcut or scripting — each saying why;
- on `on: false`, or when the pairing ends, puts its own transcript back the same way, and its own
  assistant and settings with it.

The host adds a guest's message as a `user` entry `by` that guest's name, its pictures with it,
answers it in turn after any it is already answering — its assistant seeing the guest's pictures as
that message's attachments — and sends both. A `view` guest may send a message (the one write §6b
lets it make): its question is answered, but nothing the answer would change is applied, and the
answer says so: the guest views, and the host's user can make it an editor.

A guest's message edits the shared picture and nothing else. An answer to it may run only the ops of
`chat.guestOps`; one that names any other — opening a file, a URL or a project, saving, connecting,
removing, a setting of the host's — is refused whole and says so, as a viewer's is. It changes
nothing while the host's editor shows a project it does not share, its words never count as the
host user's own where a rule asks what the user typed, and an answer to it raises no question card on
the host: the question is left out and the answer says so. Its turn attaches no picture of the host's
but a snapshot of a shared project open in the host's editor — none while the editor shows a project it
does not share or shows none — and never the pictures the host staged for its own message or any of an
earlier turn's; the guest's own posted pictures still go. The context its turn gives the assistant names
no saved server, server URL, project, file or path of the host's but the shared project open in the
editor. Retry, and Stop then Retry, never run a guest's message again as the host's own turn. Whether
the host shows a project it does not share, and the guest's access, are judged when the answer lands,
not when the turn starts; one gone by then is not answered. A guest's turn still running when sharing
stops, the pairing ends, or that guest leaves or is removed is aborted, and the host's Stop stops a
guest's turn as it stops its own. At most `caps.maxChatPending` guests' messages wait or are being
answered at once, and at most `caps.maxChatPendingPerGuest` of one guest's — one more is 429 — and
what still waits when the host stops sharing or the pairing ends is dropped. An answer that failed
crosses as plain words: the host's provider and endpoint stay with the host. The host's
own messages, its clears and its answers are sent to every guest as they happen; a guest's
transcript is never saved as its own project's chat.

## 7. The pair address

A paired host is addressed as `https://<linkId>.pair.invalid` — `address.*`. It survives every
normalizer unchanged, and `.invalid` never resolves, so a stray real request reaches nothing.
One predicate per surface (`isPairAddress`) keeps it out of everything that outlives the pairing
or leaves the machine: the saved-servers list, invite links and share links, the assistant's
server list and its `disconnect`, a hand-off to another app (Open in…), the launch URI's `connect=`,
and the fetch guards' address judgement. A pairing's connection is closed by its pairing alone:
Reconnect all and a disconnect that names no server leave it. What is and is
not a pair address is `addresses.json`.

A guest's local project that stands for one of its host's is therefore linked **in memory** for
the pairing's life, never in a stored project: while it lasts the guest lists the two as one row, a
reopen or a follow switches to that local project instead of copying it again, and the project's
edits reach the host. A host lists its own shared projects as its local ones, never again under
its own pairing. A guest shows its host's projects apart from a server's — two thin gold lines
where a server's row has one — and names the host as `Host · <name>`.

**When a pairing ends**, a guest drops what only stood for its host's work. A local project that
came from the host — one a follow or an open fetched, or new work the guest kept on the host — is
deleted, and an editor showing one clears as a focus to `null` clears it; the host's rows leave
the list with its connection. What the guest made its own stays a plain local project, unlinked:
a local project of its own it saved to the host, and a copy it made of a host's project. The
host's side keeps everything (§1).

## 8. Signaling codes (WebRTC)

With no server, the two sessions trade their WebRTC descriptions by hand. Each is the complete
SDP after ICE gathering ends (`timing.gatherTimeoutMs` at most; no trickle).

```
STENCIL-OFFER-1:<base64url>     host → guest   {sdp, secret, name}
STENCIL-ANSWER-1:<base64url>    guest → host   {sdp, name}
```

`<base64url>` (unpadded) encodes a u32 big-endian length of the JSON, then the JSON
zlib-compressed (RFC 1950) — the layout of Qt's `qCompress`, and of the browser's
`CompressionStream('deflate')` behind the same four bytes. A decoder strips ASCII white space (space, tab, CR, LF), refuses a
code over `code.maxCodeChars` (counted as it strips, so a long paste is never scanned whole), checks the prefix, and refuses a declared or inflated length over
`code.maxJsonBytes` (the inflate stops at the cap, never unpacking past it), a stream zlib refuses (an incomplete Huffman code among them, but for a lone 1-bit one), an inflated length that differs from the declared one, a payload that is
not an object or nests past `caps.maxJsonDepth` (§4), an `sdp` that is not a string starting `v=0`, or that names `a=fingerprint` lines which
differ (DTLS may check any of them, the verification code only one) or one that is not
`a=fingerprint:<alg> <hex digits and colons>`, and an offer `secret` that is not
`code.secretBytes` random bytes in base64url. Telling which kind a paste is reads its white space the same way.

**Candidates.** Decoding drops every `a=candidate:` line whose connection address — its fifth
space-separated field — is neither an IP literal nor an mDNS name; the payload's `sdp` is the text that
remains, line ends kept. An IP literal is an IPv4 address (four decimal numbers 0–255, no leading zero,
dot-separated) or an IPv6 address as RFC 4291 writes one (hex groups and colons, one `::` at most, an
optional dotted IPv4 tail; no zone, no brackets). An mDNS name is labels of letters, digits and `-`,
dot-separated, the last one `local` in any case. Nothing resolves a host name a pasted code names
(`codes.json` `decode`). `iceServers` is empty unless the user configured a
STUN address; tabs of one browser trade the same two payloads over the tab relay instead of codes, and
desktop windows of one user and machine over the window relay: a local socket per window, each named in
one owner-only folder, one JSON object per line, a line capped at `maxCodeChars` plus room for a name. An
invite's connection lasts the whole invite: a `withdraw` on it ends the other window's question or join.
A STUN address is `stun:<host>[:<port>]` (`addresses.json` `stun`). A TURN address is
`turn:<host>[:<port>]` (`addresses.json` `turn`): a relay over UDP, the one transport every
surface's ICE speaks, with the user's own username and password. Both are refused when entered,
not when an invite is made. The TURN password is a session secret, as the assistant's session key
is: memory or this tab's session storage, never a file, local storage, a URL, a log or a code, and
dropped when the app closes or after `turn.sessionTtlMinutes`; its address and username go with
it. A code carries the relay's candidate (`typ relay`), never the login, and each side uses its
own TURN, if any: ICE tries the direct paths first, and the relay carries the link only when none
works.

**Verification code.** Both sides show `verify.digits` digits: each SDP's
`a=fingerprint:<alg> <hex>` line as `<alg lower-case> <HEX UPPER-CASE WITH COLONS>`, the two sorted
and joined with `\n`, SHA-256'd; the first four bytes as a big-endian u32, modulo 10^digits,
zero-padded. Equal codes mean no one sits between the two DTLS endpoints. A code belongs to one
host–guest pair, so a host shows each guest's own code beside that guest, and a guest shows its one.

**Invites.** A host may hold several invites open at once; open invites, answered links still
awaiting their hello, and welcomed guests together stay within `caps.maxGuests`. An invite holds its
place from when its offer begins to gather, so invites made at once never pass the cap, and gives it
back if its offer cannot be made. An answer that does not decode leaves its invite open for a corrected paste;
once an answer decodes, the invite is spent, and if that connection fails the host makes a new invite
rather than retrying it. An invite not answered within `timing.inviteTtlMs` is withdrawn (its offer
cancelled) and frees its place. An offer waits for its answer as long as its invite lives: the
`timing.helloTimeoutMs` it has to open counts from the answer, not from the invite. The cli holds
one unanswered invite at a time, since an answer names no invite.

## 9. Trust

- A pairing starts only from a user gesture; no address or code is taken from fetched or scanned
  content.
- An offer code is a bearer credential until it is spent or `timing.inviteTtlMs` passes: whoever
  answers it first joins, with `access.default` (`view`) unless the host chose otherwise. It goes only
  to the one the host means to let in.
- A guest's turn on the host's assistant (§6c) is given no saved server, server URL, project, file or
  path of the host's but the shared project open in the editor.
- A peer's bytes are data: every frame is capped and every head validated before anything acts.
- Never across a link: saved servers, tokens of real servers, an assistant key, settings.
- The host shares only the projects it ticks — the open one by default.

## 10. Support

| Surface | Hosts | Joins | WebRTC | Shared chat (§6c) |
|---|---|---|---|---|
| browser | yes | yes | yes | shares and shows |
| desktop | yes | yes | yes (libdatachannel) | shares and shows |
| cli | yes¹ | yes¹ | yes (libdatachannel over mbedTLS, `-Dpair`) | shares (`/pair chat on`) and prints |
| pystencil, mcp, bot, server | — | — | — | — |

¹ Not the Windows build, which is made without `-Dpair`.
