# Layout `Line` / export-payload conformance vectors

Pin the layout schema shared by browser (`js/core/layout.js`, the reference), core,
cli (`layout.zig`), mcp (`layout.rs`), pystencil (`layout.py`) and bot (`Domain/Layout`).
Each `*.json` file is an array of vectors; comparison is **structural** (JSON values),
except that the export payload's **top-level key order is pinned** via `expectKeyOrder`
(the browser emits it deterministically from `LAYOUT_FIELDS`' `export` indices, so the
serialized bytes are stable). Per-LINE key order is NOT part of the contract.

Vector kinds (by fields present):
- `{ name, layout, expectPayload, expectKeyOrder?, forcedKeys?, expectLinesSameRef? }` —
  `buildLayoutPayload(layout)`, compared after a JSON round-trip (undefined-valued forced
  keys drop out; `forcedKeys` asserts they are still present on the live object).
- `{ name, sparse, expectSanitized, expectFilled }` — `sanitizeLines(sparse)` must equal
  `expectSanitized` (browser keeps omitted fields ABSENT; only `points`/`locked` are
  materialized); `expectFilled` is the same lines with the cross-surface per-line defaults
  filled in (color `#FFFF00`, thickness `2`, pointSize `4`, style `solid`, locked `false`,
  fillColor `transparent`, pointColor `''` = inherit stroke) — what the tolerant parsers
  (cli/mcp/pystencil/bot) should produce for the same sparse input.

Either kind may carry an optional informational `divergences` map
(`{ "<surface>": "one-line summary" }`) inventorying measured surface differences on the
vector. It is pure documentation — walkers ignore it; the surface-specific pinned values
(own lines/payloads/reject verdicts) live in each surface's local override file.

The caps are not vectors here (a million points is no fixture): every reader holds a layout to
`common/config/constants.json` `LIMITS`. A document (file, clipboard, message) over
`layoutBytesMax` bytes is refused unread; under it, a line keeps its first `layoutLinePointsMax`
points, the line that spends the last of `layoutPointsMax` is cut there and every later one
dropped, and at most `layoutLinesMax` lines are read — browser `layout.js` (`layoutTooLarge`,
`sanitizeLines`), core `abi/linesCodec.hpp` (handed to cli and pystencil through
`stencil_cli_layoutCaps`), desktop `fileStore::linesFromJson` and its upload / paste, and bot
`Domain/Configuration/LayoutCaps.cs`; mcp hands its layouts to the CLI.

`cropRect` is `{x,y,w,h}` in rotated-original pixels, written in that spelling alone on every
surface. Projects stored or uploaded before it spell it `{x,y,width,height}`: every reader still takes
that, the canonical keys winning when both are named, and a rect missing a member is no crop.
