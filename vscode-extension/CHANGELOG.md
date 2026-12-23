# Changelog — Stencil for VS Code

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](https://github.com/andrew1407/stencil/blob/main/CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- `@fit`, `@page-fit` and `@page-anchor` highlighted, completed and explained in `.stc`, with
  their kebab modes and anchors (`place-landscape`, `bottom-center`), and
  `stencil.pageFit` / `stencil.pageAnchor` in the facade typings.
- `stencil.pair` in the facade typings, completions and hovers: host, invite, join and leave a
  serverless pairing from a `.stcjs` file.
- ```` ```stencil ````, ```` ```stc ```` and ```` ```stencil-script ```` fences in Markdown
  highlighted as `.stc`, in the editor and in the built-in Markdown preview.
- **Stencil: About** in the command palette: the extension's version, the DichES ecosystem
  Stencil belongs to and the source repository, with a button that opens it.
- `@tilt` and `@rotate-line` in `.stc`, and their calls in the facade typings.

### Changed

- The bundled parser takes `@crop … landscape` in place of `@crop … album`.

## [1.0.0]

Shipped in Stencil 1.0.0, the first release. Editor support for `.stc`, `.stcjs` and `.pystc`.

### Added

- Highlighting from the real parser, so a word is coloured by the statement it sits in, with
  per-family colours in `stencil.colors`.
- Completion of what is legal at the caret, hovers with grammar and an example, and
  diagnostics with their codes while typing and again on save from the CLI.
- Run script, Run script on an image, Check script and Emit script as…, through the CLI.
- `.stcjs` and `// @use stencil` files completed and hovered from the `window.stencil`
  facade; `.pystc` and `# @use stencil` files run on Python.
- Open in Stencil Web and in Stencil Desktop, each also incognito; Run in Stencil Web
  Console through the built-in JavaScript debugger, for a file, a selection or an
  expression.
- Add facade typings to a workspace (`stencil.d.ts`).
- File icons for scripts, their JavaScript and Python flavours, and `.stencil` projects.
- Packaged as a local `.vsix`.
