# Repo tools

Checks that keep Stencil's surfaces, docs and copied files consistent. Each is one Node script
run from the repo root, using Node builtins only: nothing to install, nothing added to any
`package.json`.

## Which tool do I need?

| You are about to… | Run | It fails when |
|---|---|---|
| finish a split, move or rename of JS code | `node tools/moveCheck.mjs <gitRef> <path...>` | a function body that existed at `<gitRef>` exists nowhere now |
| finish a comment-only sweep | `node tools/commentOnlyDiff.mjs <gitRef> <path...>` | anything other than comments or whitespace changed |
| move, rename or delete any file | `node tools/docPaths.mjs --check` and `node tools/commentPaths.mjs --check` | a doc or a code comment names a path that no longer exists |
| add or rename a heading in a surface's `ARCHITECTURE.md` | `node tools/repo/docSections.mjs --check` | its `##` sections are not the eight of `.claude/rules/docs.md`, in order |
| edit a file another surface ships a copy of | `node tools/syncTwins.mjs` (then `--check`) | a copy differs from its original |
| add, split or grow a source file, function or folder | `node tools/caps.mjs --check` | a file passes 230 lines, a function 80 (or its `tools/functionCaps.json` entry), a folder 12 source units, a file name ends in a kind word beyond `tools/kindNames.json`, or a directory's body comments a fifth of its lines |
| move to a Node with another Unicode version, or touch the core's name fold | `node tools/unicode/genNameFold.mjs` (then `--check`) | `core/state/generated/nameFoldTables.hpp` or `common/fixtures/text/nameFold.json` is not what this Node's `toLowerCase` / `trim` give |
| add, remove or rename a `core/*.cpp` or a core folder | `node tools/repo/coreLists.mjs --write` (then `--check`) | `cli/build.zig` or `pystencil/build.py` names other core sources or include dirs than `core/CMakeLists.txt` |
| release Stencil or move an app's version | bump the app's manifest, add the changelog sections, then `node tools/repo/versions.mjs --write` (then `--check`) | a lockfile or a README badge spells another number than the app's manifest, or the app's `CHANGELOG.md` and the root one have no entry for it |
| add, bump or drop a server, mcp or bot dependency | add its row to `THIRD_PARTY_NOTICES.md`, then `node tools/notices/check.mjs --check` | a package `server/go.mod`, `mcp/Cargo.lock` or a bot `packages.lock.json` pulls in is not named under that artifact's `##` section |

Every tool prints a one-line summary last (`docPaths: 0 dead paths`), so the last line says
whether it passed.

| Exit code | Meaning |
|---|---|
| `0` | passed (or, without `--check`, reported or re-synced) |
| `1` | failed: something LOST, CHANGED, dead, drifted or over a cap |
| `2` | bad arguments; from the `syncTwins` hook, a drift note for the editor |

## Common rules

- Run from anywhere inside the checkout; paths are resolved against the repo root.
- `<gitRef>` is any commit-ish (`HEAD`, `main`, a SHA). The move tools compare it against the
  **working tree**, so an uncommitted refactor can be checked before it is committed.
- A `<path>` may be a file or a directory. A directory expands to the files git tracks, or
  would track, under it; anything gitignored (build output) never counts.

## `moveCheck.mjs` — did the code move, or change?

```sh
node tools/moveCheck.mjs <gitRef> <path...>
node tools/moveCheck.mjs --self-test
```

**Checks:** every top-level function, arrow-const and class method in the JS on both sides.
Each body has its comments stripped and its whitespace collapsed (never inside a string), and is
hashed. The two sets of hashes are compared.

**Output:**

```
$ node tools/moveCheck.mjs HEAD browser/js/core/draw/renderer.js
moveCheck HEAD -> working tree  (1 files then, 1 now)
  unchanged 14   LOST 0   NEW 0
```

| Word | Meaning |
|---|---|
| `unchanged` | bodies found on both sides; a body that only changed file, name or neighbours still matches |
| `LOST` | a body at `<gitRef>` found nowhere now: **the failure** — behaviour changed |
| `NEW` | a body that is new; expected only for the wrapper a split adds |

A pure move, even one that splits a file in two, prints `LOST 0`.

**On failure:** each `LOST` line reads `<hash>  <file>:<line> <name>` as of `<gitRef>`. Restore it
exactly, or, if the change was intended, it is not a pure move: land it separately.

## `commentOnlyDiff.mjs` — did a comment sweep touch only comments?

```sh
node tools/commentOnlyDiff.mjs <gitRef> <path...>
node tools/commentOnlyDiff.mjs --self-test
```

**Checks:** strips comments and normalizes whitespace on both sides, then compares what is left
exactly. Each file prints `OK` or `CHANGED`; a changed file also prints its first differing
normalized line, then and now.

| Extensions | Comments stripped |
|---|---|
| `.js` `.mjs` `.cs` `.go` `.rs` `.zig` `.cpp` `.hpp` `.h` `.c` | `//` and `/* */` |
| `.py` | `#` only; a docstring is a statement and stays |

Other files are skipped, including `.stc` scripts and their fixture corpus: a `.stc` `#` can be
content (`#ccc` is a colour), so diff those normally.

**On failure:** the printed line is the code that changed; revert it, or land it as its own change.

## `docPaths.mjs` — does every path a doc names still exist?

```sh
node tools/docPaths.mjs [--check] [doc.md or folder...]
```

**Checks:** every tracked `.md` (or only the ones named): each backticked word shaped like a path,
each relative link, and each `src="…"` / `href="…"` of inline HTML. A `#fragment` into a `.md`
(or within the doc) must name one of its anchors: a heading's GitHub slug (a repeat gets `-1`,
`-2`, …) or an explicit `id=` / `name=`. Fenced code blocks are skipped. Without `--check` it
only reports.

**Output:** one line per dead path, `<doc>:<line>  path|link  <token>`, then the summary.

**How a path resolves.** A backticked path passes if it exists relative to any of:

- the repo root, the doc's own folder, the doc's surface root, or that root's `js/` or `src/`;
- the tail of any path in the tree, so `ui/modal/shell.js` matches `browser/js/ui/modal/shell.js`
  (and `Application/Llm/…` matches the bot's `Stencil.TelegramBot.Application` project).

A module stem (`core/parse/formulaParser`), `module.member`, brace alternatives (`{hpp,cpp}`,
each must exist), globs, `<placeholder>` segments, `…/` and Go's `./...` all resolve. A link
resolves relative to its doc only. Build output (`zig-out/`, `build/`, `target/`,
`node_modules/`, `js/wasm/`, and whatever git ignores) always passes.

**On failure:** fix the doc to name the path as it is now. If the word only looks like a path (an
example, a package's contents, a URL route), add it to the `ALLOW` table at the top of
`docPaths.mjs`, keyed by the doc that says it.

## `repo/docSections.mjs` — does every surface `ARCHITECTURE.md` keep its eight sections?

```sh
node tools/repo/docSections.mjs [--check]
```

**Checks:** every tracked `ARCHITECTURE.md` below the repo root (the root one is the system design):
its `##` headings, fenced blocks skipped, must be exactly Layers, Where things go, Entities,
Patterns, Design, Concurrency, Rules, Tests, in that order (`.claude/rules/docs.md`).

**Output:** one line per fault, `<doc>  missing|extra|repeated "<section>"` or `out of order: …`,
then the summary.

**On failure:** move the content into its section; a new entity, pattern or flow never gets a heading of its own.

## `commentPaths.mjs` — does every path a code comment names still exist?

```sh
node tools/commentPaths.mjs [--check] [file or folder...]
```

**Checks:** the comments of every tracked `.js` `.mjs` `.ts` `.cs` `.go` `.rs` `.zig` `.cpp` `.hpp`
`.h` `.c` `.py` and `.css` file (block comments only in CSS, where `//` is part of a URL). A comment
word counts as a path when it carries a file extension, and resolves by `docPaths`' rules, so a
twin in another surface (`browser/js/…` named from `desktop/`) or a tail (`js/ui/…`) passes. A
`:line` or `#anchor` suffix is dropped. Vendored code is skipped.

**Output:** one line per dead path, `<file>:<line>  <token>`, then the summary.

**On failure:** fix the comment. An example or a fixture's own name goes in the tool's `ALLOW`
table, keyed by the file that says it.

## `caps.mjs` — is every file, folder and directory within its cap?

```sh
node tools/caps.mjs [--check] [path...]
```

**Checks:** the size rules of `.claude/rules/architecture.md` over every tracked (or would-be-tracked)
source, test and stylesheet file, build output, vendored and generated files aside:

| Rule | Counts |
|---|---|
| a file is at most 230 lines | lines as `wc -l` counts them |
| a function is at most 80 lines, beyond the frozen `tools/functionCaps.json`, which only shrinks | each outermost function body, header line to closing brace, found by `repo/functions.mjs`'s brace walk over the masked source (JS, C++, C#, Go, Rust, Zig), and for Python each outermost `def` (a method included) to the last line before the next logical line indented no deeper; keyed `file#name`, a repeated name `name~2`; test folders and `.d.ts` files are exempt |
| a folder holds at most 12 direct source units | a module and its `.d.ts`, a header with its `.cpp` and per-OS bodies (`xMac.mm`), count once; test folders and Go `_test.go` files are exempt |
| no file is named for a kind, beyond the frozen `tools/kindNames.json`, which only shrinks | a file name whose stem (test and `.d` suffixes aside) ends in `Helpers`, `Shared`, `Common`, `Misc` or `Utils`; a `.d.ts` follows its module |
| a directory's body comments stay under a fifth of its lines | comment-only lines after each file's leading doc banner, over every line of the directory's files; `.d.ts` shape files are exempt |

Comments are found by the same string-aware scanners `commentPaths.mjs` uses. A `path` narrows the
run to files under it.

**Output:** one line per breach, `<file or folder>  <rule> <value> (limit <limit>)`, then the summary.

**On failure:** split the file, function or folder by feature (the `split-move` skill), or delete the
comments that do not say what the code cannot. A function split under the cap drops its
`functionCaps.json` entry in the same change; a file renamed for its concern drops its
`kindNames.json` entry.

## `syncTwins.mjs` — keep every copy equal to its original

```sh
node tools/syncTwins.mjs [path...]           # re-copy every drifted pair (writes files)
node tools/syncTwins.mjs --check [path...]   # report only; exits 1 on drift
```

Some packages cannot read outside their folder (the Chrome extension, the `.vsix`), so they
ship copies of canonical files. **Never edit a copy:** edit the original, then run this tool.
A `path` narrows the run to pairs whose original or copy lies under it.

**Output:** `--check` prints `DRIFT <pair>  (from <original>; pinned by <test>)` and the
differences; a sync prints what it rewrote. Both end with the summary.

**The manifest, `twins.json`,** lists every pair by kind. `from` is always the original; paths
are repo-relative; `generated` rows are written by a build step and checked only when present.

| Kind | What must be equal | What a sync writes |
|---|---|---|
| `copies` | the bytes | the original's bytes |
| `picks` | the named keys of a JSON original | those keys, as `JSON.stringify(…, null, 2)` |
| `trees` | every file of a folder, both ways | each file; a copy with no original is deleted |
| `ports` | the body; only the leading `//` header and import specifiers may differ | the copy's header over the original's body, imports respelled the copy's way |
| `functions` | each named top-level declaration | the original's declaration in place of the copy's |

A pair the tool cannot rewrite safely is reported `SKIPPED … — edit by hand`: a port whose
original gained an import the copy never had (respell it in the copy once), or a `functions`
row whose declaration is missing on one side.

**Adding a copy:** add its row to `twins.json` and to the parity test that pins it, together.
The surfaces' parity tests stay the enforcement; `syncTwins.test.mjs` proves the manifest lists
exactly the pairs those tests read.

**Editor hook:** `.claude/settings.json` runs `node tools/syncTwins.mjs --hook` after every
Edit/Write. It reads the call on stdin and, when the edited file belongs to a drifted pair,
exits `2` with one line: re-copy from the original, or edit the original instead of the copy.

## `repo/coreLists.mjs` — do the recompiling builds name CMake's core files?

```sh
node tools/repo/coreLists.mjs --check   # report only; exits 1 on drift
node tools/repo/coreLists.mjs --write   # rewrite the zig and py lists from CMake
```

`core/CMakeLists.txt` (`STENCIL_CORE_SOURCES`, `STENCIL_CORE_INCLUDE_DIRS`) is the one list.
The CLI's `core_sources` / `core_include_dirs` and pystencil's `STENCIL_CORE_SOURCES` /
`INCLUDE_DIRS` must name the same entries, order free; each recompiling build appends
`cliApi.cpp` itself, and no `wasm*Api.cpp` is shared. **Output:** one line per drifted list
(`lacks …`, `adds …`, `repeats …`), then `coreLists: N drifted`.

## `repo/versions.mjs` — do the badges and changelogs repeat each manifest's version?

```sh
node tools/repo/versions.mjs --check   # report only; exits 1 on drift
node tools/repo/versions.mjs --write   # rewrite the lockfiles and badges that drifted
node tools/repo/versions.mjs --get cli # print one app's version ('stencil' for the release's)
```

An app's version is the one its own manifest declares (`package.json`, `Cargo.toml`,
`build.zig.zon`, `CMakeLists.txt`, `pyproject.toml`, the extension's `manifest.json`, the bot's
`<Version>`, the server's `const version`); Stencil's is the newest `## [N.N.N]` heading of the
root `CHANGELOG.md`. The tool holds to them the lockfiles, the badge row in the root `README.md`
and the badge under each app README's title, and `--write` rewrites those. A changelog is written
by hand: the newest heading of an app's own `CHANGELOG.md` and its row in the root one are
reported when they lag, never rewritten. It prints a line per site out of step (`… is 1.0.0,
cli/build.zig.zon says 1.1.0`, or `no … badge` for a site that is gone), then
`versions: N out of step`. `--get` is what the Docker Hub release job tags each image with.

## `notices/check.mjs` — does `THIRD_PARTY_NOTICES.md` name every shipped package?

```sh
node tools/notices/check.mjs --check   # report only; exits 1 on an unlisted package
```

Every module in `server/go.mod`, every registry crate in `mcp/Cargo.lock` and every package in a
bot `packages.lock.json` must be named under its artifact's section (`## server`, `## mcp`,
`## bot`): by its full name, a Go module by its last path segment (`[puddle]`), or a dotted .NET
name as a prefix row holding the remainder (`Microsoft.Extensions Logging.Console`). The row is
written by hand, licence included. A name the lockfiles no longer hold is not reported:
over-attribution is harmless. It prints a line per unlisted package, then `notices: N unlisted`.

## `repo/cssInventory.mjs` — the stylesheet pins' scanner

Not run directly: `browser/tests/cssInventory.test.js` and
`browser-extension/tests/cssInventory.test.js` import it to key every rule of a document's
sheets by at-rule prelude and selector, and its own cases are `repo/cssInventory.test.mjs`.

## Tests

```sh
node --test tools/*.test.mjs tools/repo/*.test.mjs tools/notices/*.test.mjs
```

CI runs these on every push, docs-only included: a move anywhere can strand a path in any doc,
and an edit to any original can drift a copy. The scanners are string-aware (a `//` inside a
string, template literal, regex, Rust raw string, C# verbatim string or Zig `\\` line is content,
not a comment), which the `--self-test` runs assert.
