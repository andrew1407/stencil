# The `.stc` script contract

The normative definition of Stencil's script language: what a `.stc` file means, what every
surface must do with it, and what it must say when the script is wrong. Machine-readable
proof lives in the fixture corpus at `common/fixtures/script/`.

---

## §0 Normative artifacts

| Artifact | Role | Pinned by |
|---|---|---|
| `core/script/` | the one parser, expander and lowerer | `core/tests/script/*.test.cpp` |
| `browser/js/core/script/` | the JS fallback, op-for-op identical | `browser/tests/wasm/wasm-parity.test.js` |
| `common/fixtures/script/` | the shared corpus every surface replays | each surface's walker |
| `core/cliApi.h` `stencil_cli_script*` | the C ABI the CLI and pystencil drive | `core/tests/abi/scriptApi.test.cpp` |
| `cli/CONTRACT.md` §5 | `--script`, `--script-plan`, `--script-check` | `cli/tests/script/script_test.zig`, `script_plan_test.zig` |

`core/` parses, validates and lowers. It never opens a file, fetches a URL, decodes an image
or writes one — the adapters do that, driving the op stream this document defines.

---

## §1 Lexical structure

- UTF-8. A statement ends at a newline **or** a `;`, which are interchangeable. Whitespace is
  ASCII only (space, tab, CR, LF, VT, FF); any other character belongs to a word.
- **`#` starts a comment** that runs to the end of the line — unless the token it opens is a
  valid hex colour (`#ccc`, `#ccce`, `#cccccc`, `#ccccccee`). So `@filter #ccc # tint` is a
  colour followed by a comment.
- **Directives** are `@` + letters, digits and `-`. Directive names and keywords are
  **case-insensitive** (`@CROP` ≡ `@crop`, `BW` ≡ `bw`). **Paths, URLs and template names are
  case-sensitive.**
- **Strings** are double-quoted, with `\"` and `\\` as the only escapes.
- **Numbers** are `-?D(/D)?` with `D` = `\d+(\.\d+)?` — a decimal, or a fraction `N/D` whose
  denominator is not zero (`3/4in` is 0.75 in) — with an optional directly attached unit `px`,
  `cm`, `mm`, `in` or `%`. A bare number takes the current `@use` unit. Any other run that starts
  with a digit (`10foo`, `+5`, `.5`, `5.`, `1.2.3`, `0x10`, `1e3`, `1/0`, `1//2`) is a plain
  word: where a number is expected it is `E_BAD_TOKEN`, and as a path (`@save 1.5x.png`) it is
  simply a word.
- **`://` never breaks a word and never opens a block**, so a URL survives lexing intact.
  Nor does a drive letter's `:` before `\` or `/`, so `@source C:\shots\a.png:` names one path.
- **Points** are `(x, y)`. A unit may attach to a component (`(14px, 50%)`) or to the pair
  after its `)` (`(56, 90)cm`); a pair unit fills in only for components without their own.
  Commas between points are optional.

## §2 Blocks

`@source <spec>:` and `@stencil <name>:` open a block. A block body is either:

- **indented** past its header — it then ends at the first statement back at or left of the
  header's column; or
- **not indented** — it then runs to the next block header.

There is no `end`. A block header always closes the block above it.

Statements before any `@source` form the **project block**: they apply to whatever is already
open (the editor's current project, or the CLI's `-i` input).

`@source` specs are classified for the adapter that opens them: `http(s)://…` is a **url**, a
spec containing `*`, `?` or `[` is a **glob**, one ending in `/` is a **dir**, anything else is
a **file**. Resolving them — fetching, listing, globbing — is the adapter's job.

## §3 Directives

| Directive | Meaning |
|---|---|
| `@crop x1=… x2=… y1=… y2=… [aspect=W:H]` | crop by named edges; `W` and `H` are whole numbers above 0 |
| `@crop <a>` / `<a> <b>` / `<x1> <y1> <x2> <y2>` | crop by insets (below) |
| `@filter bw\|sepia\|invert\|contour\|none\|<colour>` | a filter mode, or a colour for a duotone |
| `@use <unit>` | the default unit for bare numbers |
| `@use line <groups>` | the style for every shape after it |
| `@use stencil <name> [args…]` | expand a template here |
| `@line (x,y) (x,y) …` | a polyline through two or more points |
| `@rect (x,y) (x,y) …` | a closed shape; exactly two points are opposite corners |
| `@layout <path\|url> [combine\|replace]` | draw a layout JSON, combining by default |
| `@fit <mode> [anchor]` / `@page-fit <mode> [anchor]` | how the pixels map onto the page (below) |
| `@page-anchor <anchor>` | where a place fit sits the picture, the fit kept (below) |
| `@tilt <degrees> [at (x,y)]` | tilt the picture by any angle (below) |
| `@rotate-line <n> <degrees> [at (x,y)]` | rotate one drawn line by any angle (below) |
| `@frame <n>` | pick a video frame, and start a fresh set of edits |
| `@save [target]` | write the result (below) |
| `@undo [selectors…]` / `@redo [n]` | see §7 |

**Crop insets.** One value insets all four sides; two inset x then y; four are read
`x1 y1 x2 y2`. A leading `-` on a united value measures from the far edge, so an inset of
`10%` becomes `x1=10% x2=-10%`. Mixing the key form and the positional form is an error.

**`@tilt`.** A number of degrees, clockwise when positive, at most 360 either way (a fraction
such as `3/4` is a number). The picture turns about the centre, or about the point after `at`,
written like a `@line` point and resolved against the picture at that moment; it keeps its size,
what the turn uncovers is transparent, and drawn lines turn along, the angle stopping where one
would leave the picture. Quarter turns stay with the editors' rotate. An edit.

**`@rotate-line`.** `n` is a whole number, at most 1000000 either way: `1` is the first line drawn,
`-1` the last. The degrees and the point after `at` read as `@tilt`'s do, but the line alone turns,
about its own bounding-box centre without an `at`; the angle stops where one of its points would
leave the picture. It counts every line the picture shows at that moment: in an open editor or
console those drawn before the script too, in a one-shot run or a `--script-plan` (and so the bot's
`/script`) only those the block itself placed. A line that is not there stops the run, or refuses
the plan. An edit, even where the edge allows no turn.

**`@fit`.** `@page-fit` is the same directive under its long name. A mode from `PAGE_FIT` in
`common/config/constants.json`, written in kebab case — `crop` (the default: each
axis stretched onto the page, which turns landscape for a wide picture), `fit-portrait` /
`fit-landscape` (each axis stretched onto a page of that orientation) or `place-portrait` /
`place-landscape` (the aspect kept, the whole picture inside a page of that orientation) — and,
for a place mode, an anchor: `center`, `bottom-left`, `bottom-right`, `top-left`, `top-right`,
`bottom-center`, `top-center`, `left-center` or `right-center`. Both are case-insensitive, but the
hyphens are required: `placeLandscape` is an `E_UNKNOWN_FIT` whose message names the kebab form.
The op carries the `PAGE_FIT` (camel) spelling, which is what every surface stores. Without
an anchor the current one is kept. `@page-anchor <anchor>` sets the anchor alone and keeps the
current fit: it lowers to the same `FIT` op with a `""` mode. It changes the page readouts only — the page
coordinates, lengths and labels a surface reports — never an edit: a `cm`, `mm` or `in` length
or crop edge resolves the same under every fit. On the editors, which cut a
freshly opened picture to the page's aspect only under `crop`, a crop still at that load default
follows the fit (the whole picture under any other fit), its lines kept on the picture; a
hand-made crop never moves. It is not an edit (§7):
`@undo` never counts it. Page coordinates are measured from the page's top-left in every mode.

**`@save` targets.** Bare, the CLI writes `<source-dir>/<base>-stencil.<ext>`; a directory
gets `<dir>/<base>-stencil.<ext>`; a bare name gets `<name>.<ext>` with the extension inferred
from the source; a full path is taken verbatim. A video frame's base is `<base>-frame-<n>`.
On the editors a bare `@save` saves the open project and `@save <name>` renames it first —
names are unique there, so a taken one is numbered (`out 2`) rather than refused, and an
incognito session, which keeps nothing, is saved without a rename.

## §4 Units and lengths

`px`, `cm`, `mm`, `in` and `%` are accepted everywhere a length is. A bare number means the
current `@use` unit, which starts at `px` and lasts to the end of its block. Lowering makes
every length explicit, so `23` under `@use %` becomes `23%`; a fraction stays as written
(`1/2` under `@use in` becomes `1/2in`).

A leading `-` on a **united** length means *measured from the far end of that axis*, not a
negative length: on a 200px-wide image, `-10%` is x = 180.

Lengths are resolved **lazily, against the live image**, because a crop changes the size
mid-script. The host passes the dimensions it holds when it reaches the op.

Placed lines (`@line`, `@rect`, a `@layout`'s lines) are never burned into the picture, on any
surface: a `@crop` scales their points (not stroke widths or point sizes) by the new width over
the old, or clears them when it turns a landscape window portrait or back (`core::cropChange`),
and a `@save` writes them over the picture while they stay lines, so a later `@filter` never
recolours them.

## §5 Colours and line style

A colour is a hex literal (`#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`), a CSS colour name, or
`transparent` — the same vocabulary the rest of Stencil accepts.

`@use line` takes comma-separated groups **in any order**:

| Group | Sets |
|---|---|
| a bare colour | the stroke colour (a second one is an error) |
| `solid` / `dashed` / `dotted` | the stroke style |
| a bare number, or `<n>px` | the stroke thickness |
| `fill <colour>` | the fill of closed shapes |
| `point <colour> <size>` | the point marker (both parts optional) |
| a bare unit | the default unit, as `@use <unit>` |

A `@rect` is a `@line` with `locked` set, which is what closes it and enables the fill.

Every surface paints `dashed` and `dotted` from one `[on, off]` table in px,
`STROKE_DASH` in `common/config/constants.json`, stroked with round caps. The table holds up
to `unitThickness` (2 px); a thicker line scales both lengths by
`max(1, thickness / unitThickness)`, so its caps never close the gaps.

## §6 Templates

`@stencil <name>:` defines one. The name is every word before the `:`, so `lines and rect` is
a single name; quote it to be explicit. Parameters are positional: `@1`, `@2`, … and the
highest one referenced **is** the template's arity.

`@use stencil <words…>` resolves the **longest defined name that prefixes the words**; whatever
remains is the argument list. So with `style` and `style bold` both defined,
`@use stencil style bold` calls the second one with no arguments.

An argument is read again by the §1 word rules where it lands, so a number keeps its unit
(`@use stencil pad 10%` fills `@crop @1` with `10%`) and a hex colour stays a colour; a quoted
argument is always one plain word. A diagnostic raised inside an expanded body is reported at
the body's own statement, names the call — `… (from the @use stencil at 7:5)` — and is said
once however many calls reach it. It also carries that call as its **related span**: the line,
column and length of the outermost `@use stencil` directive that expanded it (§8), which an
editor shows as a second location. Every other diagnostic has none.

Passing the wrong number of arguments is an error, as is naming a template that does not
exist. A template no `@use stencil` reaches is a warning. Nesting is allowed and capped at
`MAX_TEMPLATE_DEPTH`; a template that reaches itself hits that cap and is reported.

## §7 Undo and redo

Edits (`@crop`, `@tilt`, `@rotate-line`, `@filter`, `@line`, `@rect`, `@layout`) are numbered `1..n` **as written**,
templates included, and are never renumbered. `@frame` starts a fresh set.

| Form | Undoes |
|---|---|
| `@undo` | the last edit still live |
| `@undo N` | edit N |
| `@undo -N` | the N-th edit from the end |
| `@undo 1 2 -1` | each named edit |
| `@undo @line (1,1) (2,2)` | the last edit whose text matches |
| `@redo [n]` | brings back the most recently undone edit, n times |

`@redo` takes at most one count, a whole number from 1 (§1 digits, no unit); any other word
there, or a second one, is `E_BAD_TOKEN`.

**Undo is resolved when the script is lowered, not when it runs.** At every `@save` — and at
the end of each block — the lowerer emits one `undo` of however many steps it takes to reach
the last point where the applied and surviving edits agree, then replays the survivors. An
adapter therefore only ever executes ordinary ops; it never computes an undo count. A replay
that would carry the stream to `MAX_OPS` is refused with `E_LIMIT_OPS` instead (§9), so a
long `@undo`/`@redo` cycle cannot multiply the op stream.

## §8 Diagnostics

Every diagnostic carries a stable code, which is what the fixtures and the editors key off.
**A script with any error executes nothing at all.** Warnings execute.

| Code | Severity | Raised when |
|---|---|---|
| `E_UNKNOWN_DIRECTIVE` | error | no such directive; names the nearest within two edits (none past 64 bytes) |
| `E_BAD_TOKEN` | error | a token is not what the directive expects there |
| `E_UNTERMINATED_STRING` | error | a quote runs to the end of the line |
| `E_MISSING_COLON` | error | `@source` or `@stencil` without its `:` |
| `E_ARG_COUNT` | error | a directive is missing a required argument |
| `E_DUPLICATE_TEMPLATE` | error | two templates share a name |
| `E_UNDEFINED_TEMPLATE` | error | `@use stencil` names nothing; suggests a near match |
| `E_TEMPLATE_ARITY` | error | argument count ≠ arity |
| `E_TEMPLATE_RECURSION` | error | templates nest past `MAX_TEMPLATE_DEPTH` |
| `E_TEMPLATE_PARAM_INDEX` | error | `@n` outside the template's arity |
| `E_CROP_MIXED_FORM` | error | key form and insets in one `@crop` |
| `E_CROP_ARITY` | error | an inset list that is not 1, 2 or 4 values |
| `E_CROP_UNKNOWN_KEY` | error | a crop key outside `x1 x2 y1 y2 aspect` |
| `E_UNKNOWN_FILTER` | error | `@filter` names neither a mode nor a colour |
| `E_UNKNOWN_FIT` | error | `@fit` / `@page-fit` names no page fit, or its (or `@page-anchor`'s) anchor no page anchor — a camel spelling included |
| `E_DUP_LINE_COLOR` | error | two stroke colours in one `@use line` |
| `E_LINE_NEEDS_POINTS` | error | a shape with fewer than two points |
| `E_FRAME_OUTSIDE_SOURCE` | error | `@frame` in the project block |
| `E_DUPLICATE_FRAME` | error | the same frame twice in one block |
| `E_UNDO_NO_EDITS` | error | `@undo` where the block has no edits |
| `E_UNDO_OUT_OF_RANGE` | error | a selector naming no edit |
| `E_LIMIT_*` | error | a cap in §9 exceeded |
| `W_UNUSED_TEMPLATE` | warning | a template nothing uses |
| `W_EMPTY_BLOCK` | warning | a `@source` block that does nothing |
| `W_NOTHING_TO_REDO` | warning | `@redo` with nothing undone |
| `W_AMBIGUOUS_UNDO` | warning | `@undo <text>` matched several edits |
| `W_TRAILING_TOKENS` | warning | tokens after a block's `:` |

A diagnostic carries a 1-based line, a 1-based column and a length, the last two in UTF-8
bytes, so an editor can underline exactly the offending span, and optionally a related span in
the same units (§6), read through `scriptDiagRelated`. Diagnostics are reported in source
order.

The check line format, which the editors parse, is:

```
<file>:<line>:<col>: error|warning: <message> [<CODE>]
```

## §9 Caps

Identical in C++ and in the JS port, so both reject the same input, with the same code:

| Cap | Value | Reports |
|---|---|---|
| `MAX_LINES` | 20000 | `E_LIMIT_LINES` |
| `MAX_TOKENS` | 200000 | `E_LIMIT_TOKENS` |
| `MAX_OPS` | 5000 | `E_LIMIT_OPS` |
| `MAX_BLOCKS` | 256 | `E_LIMIT_BLOCKS` |
| `MAX_TEMPLATES` | 256 | `E_LIMIT_TEMPLATES` |
| `MAX_TEMPLATE_DEPTH` | 16 | `E_TEMPLATE_RECURSION` |
| `MAX_TEMPLATE_EXPANSIONS` | `MAX_OPS` × `MAX_TEMPLATE_DEPTH` | `E_LIMIT_OPS` |
| `MAX_POINTS_PER_LINE` | 200 | `E_LIMIT_POINTS` |
| `MAX_SOURCE_CHARS` | 1024 bytes, cut back to a whole character | `E_LIMIT_SOURCE` |

A cap is never silent: reaching `MAX_TOKENS` stops the lexer and says so, rather than dropping
the rest of the file. `MAX_OPS` bounds four places, each reporting `E_LIMIT_OPS` once — the
ops a script writes (every edit, `@save` and `@frame`), the statements a nested `@use` fans out
before any op exists, the expansions themselves, and the replay §7 emits; a refused op or
replay also stops the lowering there, so its block yields nothing. Counting only the statements an expansion *produces*
leaves a body of nothing but nested uses unbounded, so `MAX_TEMPLATE_EXPANSIONS` counts the
whole script's expansion tree, blocks included. Every op sits under at most
`MAX_TEMPLATE_DEPTH` expansions, so no script within `MAX_OPS` can reach it.

## §10 Per-surface execution

| Surface | Entry | `@source` may name | `@save` writes | Undo |
|---|---|---|---|---|
| cli, one-shot | `--script <file>` | file, url, dir, glob, video | a file, `-stencil` suffixed | a rewind and replay — there is no session to step, so the runner restores the input it decoded once and re-applies the surviving edits |
| cli console | `/script`, `/script-run` | nothing: the console owns a session, not files, so a `@source` block is reported and skipped and the ops apply to the loaded image | nothing: a `@save` does not write here, only `/save` does | the console session's history |
| pystencil, batch | `run_script` | file, url, dir, glob — **no video**: the package is stdlib-only and carries no video decoder, so `@frame` is reported | as the cli one-shot | the editor history |
| pystencil, editor | `Editor.script` | nothing: the editor already holds the image the block header names, so `@open` no-ops | as the cli one-shot | the editor history |
| browser | the script window, the context menu's editor, a dropped `.stc`, `stencil.execScript(text)` | **url only** | the project | the project history |
| desktop | the script dialog, a dropped `.stc` | url or local path | the project | the script's own checkpoints, one per §7-numbered edit — the project's history steps the lines, a crop, a turn and the filter, as the browser's does |
| bot | `/script`, a `.stc` upload | url only | the active **server project**, through the op-plan `save` action; the rendered reply follows any mutation | the session history |
| mcp | `stencil_script` | file or url — a read is not fenced | inside the sandbox root: `--confine-output` refuses a `@save` that climbs out | not applicable |

A surface that cannot honour a directive reports it rather than skipping it silently.

**Security.** A `@source` URL is fetched through the surface's one fetch guard, as
user-named input. A script is first-party: it is what the user typed, uploaded or dropped, so
it may name local paths on the surfaces above that allow them — but an adapter forwarding a
model-chosen script still passes `--confine-output`.

## §11 Fixtures

`common/fixtures/script/` holds the corpus; `_schema.md` beside it describes the
file triple and the `err-*` naming rule. The four `tour-*` cases are the language's worked
examples and are what the READMEs point at. Adding a directive means adding a fixture.

## §12 Emitting a script for another surface

A script can be re-written as a runnable script for one of the surfaces in §10 — today the
CLI's `--script-emit <out>`, whose flag surface and output lines are normative in
[`cli/CONTRACT.md`](../../cli/CONTRACT.md) §4.4. The target is read off the output's
extension: `.js`/`.stcjs` the browser facade, `.py`/`.pystc` pystencil.

Two rules hold whoever emits:

1. **Emission is literal.** Length tokens, `@source` specs and `@save` targets are written
   out as the script wrote them and resolved by the generated file at run time, so it is as
   general as the `.stc` and needs no image to emit. Every value lands inside an escaped string
   literal, and the source's name in the header comment never carries a line break. Templates (§6) and `@undo`/`@redo` (§7)
   arrive resolved, because lowering resolves both.
2. **The target's §10 row governs.** A directive that row cannot honour is refused with the
   span that named it, and nothing is written — an emitted script that cannot run is never
   produced.

## §13 Lowered ops

Lowering flattens every block body into one `Op` stream. An op carries `strs` (plain
strings), `toks` (length tokens, resolved to pixels by `scriptOpResolve` against the size the
host holds at that moment) and `nums` (plain numbers). `RECT` is a `LINE` with `locked = 1`.

| Op kind | strs | toks | nums |
|---|---|---|---|
| `OPEN` (0) | source | — | sourceKind |
| `FRAME` (1) | — | — | index |
| `CROP` (2) | aspect | x1, x2, y1, y2 | landscape |
| `FILTER` (3) | mode, tint | — | — |
| `LINE` (4) / `RECT` (5) | color, style, fillColor, pointColor | x0, y0, x1, y1, … | thickness, pointSize, locked |
| `LAYOUT` (6) | source, mode | — | sourceKind |
| `SAVE` (7) | target | — | — |
| `UNDO` (8) | — | — | steps |
| `REDO` (9) | reserved: §7 resolves every `@redo`, so the lowerer never emits one | | |
| `FIT` (10) | mode, anchor (either `""` keeps the current one; `@page-anchor` leaves the mode `""`) | — | — |
| `TILT` (11) | — | x, y (none: the centre) | degrees |
| `ROTATE_LINE` (12) | — | x, y (none: the line's own centre) | n, degrees |

`scriptOpResolve` writes, per kind:

| Op kind | resolved doubles |
|---|---|
| `CROP` | `[x, y, w, h]` |
| `LINE` / `RECT` | `[x0, y0, …, thickness, pointSize]`; a two-point rect expands to four corners |
| `FRAME` / `UNDO` | `[n]` |
| `TILT` | `[degrees, x, y]`, the pivot the centre when the op carries none |
| `ROTATE_LINE` | `[n, degrees]`, or `[n, degrees, x, y]` when the op carries a pivot |
| anything else | none (0) |

An adapter executes this stream and never the grammar, which is what makes a script and a
click one code path (§10).
