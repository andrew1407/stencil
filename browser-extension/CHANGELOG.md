# Changelog — Stencil Chrome extension

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- Six secret skins, as the browser editor wears them: **retrowave**, **vice**, **destiny**, **creed**,
  **PlayStencil** and **FeelStencil**. Each one turns on from its word on the settings page, from
  `stencil.EasterEggs.*()`, or by holding the header mark. They dress the popup, side panel, quick crop, DevTools
  panel and settings page. Turning a skin off gives back whatever it changed.
- The toolbar icon follows the session skin and is re-tinted with the accent.
- The settings page ends with the about footer: version, the DichES ecosystem and a source link.
- The *Delete project file* glyph in the skins' art.

### Changed

- The quick-crop orientation Album is now **Landscape**, and `crop(target, { album })` is now
  `crop(target, { landscape })`.

### Fixed

- A page under a skin opens in the skin's look and mark, with no flash of the plain one.
- A skin kept from page to page wears its own interface motion on each. A motion picked in Options is kept.
- Options: resting on a Main theme row previews that colour, and leaving the list restores the chosen one.
- A dropdown opens scrolled to its chosen row.
- Image previews (chat pictures, project rows) animate in every motion mode, and Alt doubles them.
- Many visual fixes across the skins to match the browser editor.
- A page that can't be scanned no longer also reads "No images found".

## [1.0.0]

Shipped in Stencil 1.0.0, the first release. A Manifest V3 extension that finds a page's pictures and hands them
to the browser editor.

### Added

- Scans every way a page shows an image: `<img>` and its alternates, inline SVG, videos and
  posters, icons, preload hints, social meta images and every CSS image reference.
- A popup, a dockable side panel and a DevTools panel over the same list, with search and
  filters by format, size and kind, lazy rows, hover previews and on-page highlighting.
- Open in the editor (an in-page modal or a tab, normal or incognito), download, open in a
  new tab, and "Open in…" the desktop app or the Telegram bot.
- Quick crop: a page-aspect rectangle on any ISO format or a custom size, kept re-editable
  or cut into a new image.
- Drag a row onto the page, or page media onto the Stencil mark, for drop targets.
- A Stencil submenu in the image right-click menu, and "Copy Stencil link".
- Pins per site, browsed across sites in Options, and server projects as shared pins.
- An assistant that can focus, open or attach the pictures of the scanned page.
- Editor mode on an editor tab: the open editors with live previews, and importing a
  picture from another tab into the editor in front of you.
- Two opt-in scripting APIs: `stencil.extension` on the editor page and `window.stencil` on
  any page.
- Options for the editor URL, open mode, page size, appearance, share-link URL, servers and
  the assistant.
