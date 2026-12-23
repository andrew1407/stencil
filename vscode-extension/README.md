# Stencil for VS Code

[![VS Code extension version](https://img.shields.io/badge/vscode_extension-1.1.0-007acc?logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCI%2BPHBhdGggZmlsbD0iI2ZmZiIgZD0iTTIzLjE1IDIuNTg3TDE4LjIxLjIxYTEuNDk0IDEuNDk0IDAgMCAwLTEuNzA1LjI5bC05LjQ2IDguNjMtNC4xMi0zLjEyOGEuOTk5Ljk5OSAwIDAgMC0xLjI3Ni4wNTdMLjMyNyA3LjI2MUExIDEgMCAwIDAgLjMyNiA4Ljc0TDMuODk5IDEyIC4zMjYgMTUuMjZhMSAxIDAgMCAwIC4wMDEgMS40NzlMMS42NSAxNy45NGEuOTk5Ljk5OSAwIDAgMCAxLjI3Ni4wNTdsNC4xMi0zLjEyOCA5LjQ2IDguNjNhMS40OTIgMS40OTIgMCAwIDAgMS43MDQuMjlsNC45NDItMi4zNzdBMS41IDEuNSAwIDAgMCAyNCAyMC4wNlYzLjkzOWExLjUgMS41IDAgMCAwLS44NS0xLjM1MnptLTUuMTQ2IDE0Ljg2MUwxMC44MjYgMTJsNy4xNzgtNS40NDh2MTAuODk2eiIvPjwvc3ZnPg%3D%3D)](https://github.com/andrew1407/stencil/blob/main/vscode-extension/CHANGELOG.md)

Writing a `.stc`: the suggestions offer what is legal where the caret is, each with what it
means, and the file is checked as you type by the browser app's own parser, and on save by the
engine that runs it.

![completing a .stc as you type](https://raw.githubusercontent.com/andrew1407/stencil/main/usecases/docs/vscode-extension/img/completion-hints.gif)

Where a `.stc` completes from the language's own vocabulary — directives, then whatever is
legal inside the statement you are in (above) — a `.stcjs` completes from the facade, every
member with what it does beside it:

![completing the window.stencil API in a .stcjs](https://raw.githubusercontent.com/andrew1407/stencil/main/usecases/docs/vscode-extension/img/api-hints.gif)

Each file type is marked in the explorer — a script, its JavaScript and Python flavours, and
a saved project:

![the four file types in the explorer](https://raw.githubusercontent.com/andrew1407/stencil/main/usecases/docs/vscode-extension/img/file-icons.png)

**Stencil: Emit script as…** writes the open `.stc` out as a script for another surface —
the suffix you pick is the choice — and a `.pystc` then runs on Python from its own ▶:

![an emitted .pystc, run on Python](https://raw.githubusercontent.com/andrew1407/stencil/main/usecases/docs/vscode-extension/img/python-run.png)

Editor support for the Stencil script language. A `.stc` file is a recipe — crop this, tint
that, draw a box here, save it there — that [Stencil](https://github.com/andrew1407/stencil)
replays over one image or ten thousand. The extension colours those scripts, completes and
explains their vocabulary, underlines their errors as you type, and runs them through the
Zig [CLI](https://github.com/andrew1407/stencil/tree/main/cli).

It carries no language rules of its own: the parser it reads a buffer with is a copy of the
browser app's, and — with the CLI found and `stencil.checkOnSave` on — a saved file is checked
by the same compiled engine that runs it, so the editor and a run cannot disagree.

- **Repository** — <https://github.com/andrew1407/stencil>
- **What it looks like** —
  [`usecases/docs/vscode-extension/USECASES.md`](https://github.com/andrew1407/stencil/blob/main/usecases/docs/vscode-extension/USECASES.md)
- **The editor in your browser** — <https://andrew1407.github.io/stencil/>
- **The language, normatively** —
  [`contracts/stc/`](https://github.com/andrew1407/stencil/tree/main/contracts/stc)

```stc
# Mark up every screenshot in a folder and file the results next door.
@stencil callout:
    @use line @1, 3px
    @rect (10%,10%) (90%,90%)

@source shots/*.png:
    @use stencil callout #ff3b30:
    @crop 5%
    @filter sepia
    @save reviewed/
```

## Editing support

- **Highlighting** comes from the parser, not a line-at-a-time grammar, so a word is coloured
  by the statement it sits in: `sepia` under `@filter` is a filter mode, `dashed` under
  `@use line` a stroke style, `x1` under `@crop` a crop edge.
- **Completion** offers what is legal at the caret — directives on `@`, filter modes, stroke
  styles, crop edges, CSS colour names, the templates the open file defines, and units as
  whole replacements of a length being typed (`10` → `10px`, `10cm`, `10%`).
- **Hover** gives a directive or keyword its meaning, argument grammar and an example.
- **Diagnostics** appear while typing and again on save, each carrying its code
  (`E_UNKNOWN_DIRECTIVE`, `W_EMPTY_BLOCK`, …) into the Problems panel. A script with any
  error runs nothing.
- **Markdown** — a fence opened with ```` ```stencil ```` (or ```` ```stc ````,
  ```` ```stencil-script ````) is coloured as `.stc` in the editor and in the built-in
  Markdown preview, in the light or dark palette of the theme. Your `stencil.colors` apply to
  `.stc` files only.
- **File icons** mark all four file types, and a `.stencil` project opens as the JSON it is.
- **`.stcjs`** is JavaScript that drives the web app's `window.stencil` facade: it gets the
  same treatment for the facade that `.stc` gets for the language — every member completed
  after `stencil.`, and hovered with its signature, what it hands back and a worked example.
  Hovering `stencil` itself explains the facade, which the editor's own JavaScript service can
  only call `any`. A plain `.js` joins in by saying `// @use stencil` on its first line, and
  that marker is coloured where it stands rather than reading as one more comment — and
  hovering it says what it does. It may stand **anywhere** in the file, on a comment line of
  its own; the words with code in front of them are not the marker, and say so when hovered.
- **`.pystc`** is the Python flavour: what `stencil --script-emit shots.pystc` writes, a file
  that drives pystencil's `Editor` and runs headlessly. It carries the Stencil icon and its
  own ▶, which runs it on Python rather than on the CLI: the interpreter `stencil.pythonPath`
  names, else `STENCIL_PYTHON`, else `python3` or `python` on the PATH.
  A plain `.py` joins in the same way a `.js` does, by saying `# @use stencil` on a comment
  line of its own.
- **Typings** — run **Stencil: Add facade typings to this workspace** and the editor's own
  JavaScript service types `stencil` for you: one tooltip reading `var stencil: Stencil`,
  with the prose, the example and links back to these docs, instead of `any`. The extension
  then stands aside in a `.js`, so nothing is said twice. It writes `stencil.d.ts` beside your
  code, and a `jsconfig.json` only if the project has none.

### Colours

Most families take a standard semantic token type, so an installed theme colours them with no
setup. Eight do not, because the type their words land on means something else to a theme — a
path is not a string, a filter mode is not an enum member, `@save` is not a function — so the
extension paints those itself, following the theme's light or dark ground:

| Family | Dark | Light |
|---|---|---|
| `source` `output` `unit` `template` | `#569cd6` | `#0451a5` |
| `filterMode` | `#dcdcaa` | `#795e26` |
| `path` `templateName` | `#d5a07a` | `#9c5a33` |
| `cropEdge` | `#4ec9b0` | `#267f99` |

To set an exact colour for any family, built-in or not, name it in `stencil.colors`:

```jsonc
"stencil.colors": {
  "filterMode": "#c1873b",   // bw sepia invert contour none
  "source": "#00b4ff"        // @source
}
```

A family left out keeps its built-in colour, or the theme's where it has none; set it to `""`
to hand it back to the theme. The value is a hex colour (`#rgb`, `#rgba`, `#rrggbb`,
`#rrggbbaa`); this paints over the theme for `.stc` only.

| Family | Words |
|---|---|
| `source` | `@source` |
| `template` / `templateName` | `@stencil`, and a template's name wherever it is used |
| `edit` | `@use` `@crop` `@tilt` `@rotate-line` `@filter` `@line` `@rect` `@layout` `@fit` `@frame` |
| `output` | `@save` `@undo` `@redo` |
| `parameter` | `@1` `@2` |
| `filterMode` | `bw` `sepia` `invert` `contour` `none` |
| `lineStyle` | `solid` `dashed` `dotted` `fill` `point` `combine` `replace` |
| `cropEdge` | `x1` `x2` `y1` `y2` `aspect` |
| `colorValue` | `#ff3b30`, `red`, `transparent` |
| `path` | what `@source`, `@save` and `@layout` name |
| `number` / `unit` / `comment` | numbers, `px` `cm` `mm` `in` `%`, and `#` comments |

To recolour by theme instead of per family — which also reaches every other language — run
**Stencil: Configure highlight colours**, which seeds and opens
`editor.semanticTokenColorCustomizations`. The types it uses are below.

```jsonc
"editor.semanticTokenColorCustomizations": {
  "[*]": {                      // or name one theme, e.g. "[Dark Modern]"
    "rules": {
      "macro":      "#569cd6",  // @source
      "class":      "#4ec9b0",  // @stencil
      "type":       "#4ec9b0",  // a template name, where defined and where used
      "keyword":    "#c586c0",  // @use @crop @tilt @rotate-line @filter @line @rect @layout @fit @frame
      "function":   "#dcdcaa",  // @save @undo @redo
      "parameter":  "#9cdcfe",  // @1 @2
      "enumMember": "#4fc1ff",  // bw sepia invert contour none
      "label":      "#c8c8c8",  // solid dashed dotted fill point combine replace
      "variable":   "#9cdcfe",  // x1 x2 y1 y2 aspect
      "property":   "#9cdcfe",  // #ff3b30, red, transparent
      "string":     "#ce9178",  // what @source, @save and @layout name
      "number":     "#b5cea8",
      "operator":   "#d4d4d4"   // px cm mm in %
    }
  }
}
```

These types are shared with every other language, so scope a rule to `.stc` alone by nesting
it under `"[stencil-script]"` in `editor.semanticTokenColorCustomizations` instead.

| | Token type |
|---|---|
| `@source` | `macro` |
| `@stencil` and its template name, wherever used | `class` / `type` |
| `@use` `@crop` `@tilt` `@rotate-line` `@filter` `@line` `@rect` `@layout` `@frame` | `keyword` |
| `@save` `@undo` `@redo` | `function` |
| `@1` `@2`, crop edges, colours | `parameter` / `variable` / `property` |
| `bw` `sepia` `invert` `contour` `none` | `enumMember` |
| `solid` `dashed` `dotted` `fill` `point` `combine` `replace` | `label` |
| what `@source`, `@save` and `@layout` name | `string` |
| numbers, then their `px` `cm` `mm` `in` `%` | `number` / `operator` |

## Install

The extension is not on the Marketplace — build the `.vsix` and install it locally.

```bash
cd vscode-extension
npm ci
npm run package          # → stencil-stc.vsix
code --install-extension stencil-stc.vsix
```

Reload the window, then open any `.stc` file. Recent VS Code versions gate extensions on
their publisher: if `.stc` files stay plain text, open the Extensions view, find **Stencil**
and click **Trust Publisher**. To work on the extension instead, open this folder and press
**F5** — the Extension Development Host loads it from source, with no packaging or trust
prompt.

## In the browser

The same script can go to the [browser app](https://andrew1407.github.io/stencil/), against a
real picture. Two ways, because they answer different questions: a hand-off opens it in the
app's Script window, ready to run there, and the console runs it in the page without leaving the
editor.

Every browser command sits in the palette under **Stencil:**, beside the ones that spawn the
CLI:

![the palette, filtered to Stencil](https://raw.githubusercontent.com/andrew1407/stencil/main/usecases/docs/vscode-extension/img/web-commands.png)

**Open in Stencil Web** hands the file to your own browser. The script — or a `.stencil`
project — rides in the URL *fragment*, which no server ever sees. A script lands in the app's
Script window, highlighted and ready to edit; nothing runs until you press **Run** there. A
`.stencil` project opens as its picture and layout. A script that names no `@source` acts on
whatever is open, so it asks for a picture to take along. A `@source` that names a local path
cannot work there: the app has no filesystem, and says so itself, on the line it happened.

**Open in Stencil Web (incognito)** is the same hand-off into the app's incognito session,
which keeps no project afterwards.

**Open in Stencil Desktop** and its **(incognito)** twin — the monitor buttons in a `.stc`
editor's title bar, beside the web ones — hand the script to the desktop app over a
`stencil://` link, with the picture it asks for when the script names no `@source`. It opens in
the desktop's Script window and runs only when you press **Run**; a script that came by link
may then open web images only, never a file on your disk.

**Run in Stencil Web Console** opens the app under VS Code's built-in JavaScript debugger and
evaluates in the page, so it can run the whole file, just the selection, or one expression you
type — and a `.stcjs` runs verbatim, which is the only way it runs at all. Results and errors
go to the **Stencil** output channel. The browser is launched in a throwaway profile, never
your everyday one.

Point `stencil.webUrl` at your own instance — `http://localhost:8080/` for a served checkout —
or leave it empty for the published one. It is read from your user settings only, never a
workspace's.

## Commands

Running a script through the CLI needs it on the machine: `cd cli && zig build` puts it at
`cli/zig-out/bin/stencil`. The browser commands need no CLI at all.

| Palette entry | Shortcut | Runs |
|---|---|---|
| Stencil: Run script | `Ctrl+Alt+R` / `⌘⌥R` | `stencil --script <file>` |
| Stencil: Run script on an image… | — | `stencil -i <image> --script <file>` |
| Stencil: Check script | — | `stencil --script-check <file>` |
| Stencil: Emit script as… | — | `stencil --script <file> --script-emit <file>.pystc\|.py\|.stcjs\|.js` |
| Stencil: Run Python script | — | `<python> <file.pystc>` |
| Stencil: Configure highlight colours | — | opens the colour setting — see [Colours](#colours) |
| Stencil: Open in Stencil Web | — | the browser, on `#stencil=<the script>` — it opens in the Script window |
| Stencil: Open in Stencil Web (incognito) | — | the same, into a session the app keeps nothing from |
| Stencil: Open in Stencil Desktop | — | the desktop app, on `stencil://open?script=…` — it opens in the Script window |
| Stencil: Open in Stencil Desktop (incognito) | — | the same, into a session the desktop keeps nothing from |
| Stencil: Run in Stencil Web Console | `Ctrl+Alt+W` / `⌘⌥W` | `stencil.execScript(…)` in the page, or the `.stcjs` itself |
| Stencil: Run selection in Stencil Web Console… | — | the selection, else an expression you type |
| Stencil: Open an image in Stencil Web… | — | `stencil.load(<url or the file's bytes>)` |
| Stencil: Add facade typings to this workspace | — | writes `stencil.d.ts` (+ a `jsconfig.json` if needed) |

A `.stc` carries a ▶, a 🌐 and its incognito twin, and the two 🖥 Open in Stencil Desktop buttons
(plain and incognito) in the editor title bar, a `.stcjs` the
console-run button — the only route it has — and a `.pystc` its own ▶. **Emit script as…**
asks which of the four suffixes to write and puts the file beside the script under its own
stem; the extension is what picks the language, so a `.pystc` is emitted and then run from the
same editor. Every terminal command saves the file first and runs in a terminal called
**Stencil**, from the script's own directory — so a relative `@source` path means what it
means on the command line.

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `stencil.cliPath` | *(empty)* | Path to the `stencil` binary. Empty falls back to `STENCIL_CLI`, then `stencil` on `PATH`. Must be absolute (so must `STENCIL_CLI`): a relative path is refused. |
| `stencil.checkOnType` | `true` | Re-check while typing. Off checks only on save — with the CLI where one is found, with the in-process parser where none is. |
| `stencil.checkOnSave` | `true` | Check the saved file with the CLI, so the editor answers with the engine that runs it. Off spawns nothing and the in-process parser answers on save too. |
| `stencil.highlighting` | `true` | Colour words by the statement they sit in. Off leaves the plain grammar. Needs `editor.semanticHighlighting.enabled`, which a theme may switch off. |
| `stencil.completion` | `true` | Suggest what is legal at the caret. |
| `stencil.hover` | `true` | Explain the word under the pointer. |
| `stencil.colors` | `{}` | An exact colour per family, over the eight the extension already paints — see [Colours](#colours). A named family wins over the theme and applies even with `stencil.highlighting` off. |
| `stencil.pythonPath` | *(empty)* | The Python that runs a `.pystc`. Empty falls back to `STENCIL_PYTHON`, then `python3` and `python` on `PATH`. Must be absolute (so must `STENCIL_PYTHON`): a relative path is refused. |
| `stencil.webUrl` | *(empty)* | The instance the browser commands open. Empty uses `https://andrew1407.github.io/stencil/`. Must be an `http(s)` URL, and it is never read out of the file being edited. User settings only. |
| `stencil.webBrowser` | `chrome` | Which browser the console command launches — `chrome` or `edge`. |
| `stencil.webInlineImages` | `true` | Let a picked local image travel into the browser as a `data:` URL. Off, only `http(s)` images can be opened. |

With a CLI configured, saving checks the file with `stencil --script-check`. While typing,
whenever no CLI is found, and with `stencil.checkOnSave` off, the same checks run inside the
editor instead — a script is never left unchecked, only checked by the parser copies rather
than by the engine. The toggles and the colours take effect on the next keystroke; none of
them needs a reload.

What this extension deliberately does not own, because VS Code already does:

| Want | Setting |
|---|---|
| The same recolouring across every language | `editor.semanticTokenColorCustomizations` — **Stencil: Configure highlight colours** opens it |
| Highlighting off for `.stc` only | `"[stencil-script]": { "editor.semanticHighlighting.enabled": false }` |
| Suggestions to stop appearing unprompted | `editor.quickSuggestions`, `editor.suggestOnTriggerCharacters` |
| File icons off | `workbench.iconTheme` — a language icon is drawn only by themes that allow one, so the choice belongs to the theme, not to this extension |

## Test

```bash
npm test
```

Offline, no VS Code download, no test framework — Node's built-in runner.
