# Changelog — Stencil Chrome extension

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0.

### Added

- The vice and destiny art carries the new *Delete project file* glyph (the project stack with a small bin).
- The toolbar icon follows the session skin: under any skin it is that skin's own mark, as the page's
  favicon is, re-tinted when the accent moves, and the accent badge comes back when the skin goes off.
- The retrowave skin, as the browser editor wears it: type `retrowave` on the settings page, call
  `stencil.EasterEggs.retrowave()`, or hold the header mark on Violet with Neon motion on the dark face. Its
  look turns the motion Neon, the accent Violet and the face dark, and an off gives back whatever it changed;
  turning any skin on or off floods the page out of the header mark in your motion, its theme and accent riding the
  one flood. The
  popup, side panel, quick crop, DevTools panel and settings page sit on a violet night under a faint neon grid;
  every button, selector and field is a dark tile in a glowing tube of the accent, every glyph a neon tube in its
  control's colour, the header, lists, dialogs, menus, tips and notices framed in neon, and the mark and favicon are
  the night panel with its laser S; whatever the pointer is over burns brighter, and now and then a tube in sight
  flickers like a failing lamp. A day face too, all lit from the one accent, preset or custom.
- The vice skin, as the browser editor wears it: type `bewisenovice` on the settings page, call
  `stencil.EasterEggs.beWiseNovice()`, or hold the header mark on Pink with Neon motion on the dark face. Its look
  turns the motion Neon, the accent Pink and the face dark, and an off gives back whatever it changed. The popup, side
  panel, quick crop, DevTools panel and settings page sit on a dark ground (the map's sea by day) under speckled grey
  cards: the header a card, a settings card cut to the pause menu's trapezoid, a list in a black rim, every dialog in
  a black oblique rim with its title in big heavy pink lower case; every button and selector is a rounded deep-blue
  map-legend tile in a black rim, every glyph a weapon card in a cyan-to-pink sheen, and the mark and favicon are the
  handwritten pink S. Under the pointer, and chosen, a tile becomes the slanted green bar with pink words, chosen in a
  pink ring; menus are the legend's slate with pause-menu rows, tips and notices the game's sheer black help box,
  chat messages legend tiles, and its pink follows the accent.
- The destiny skin, as the browser editor wears it: type `lookofdestiny` on the settings page, call
  `stencil.EasterEggs.lookOfDestiny()`, or hold the header mark on Crimson with Fire motion on the dark face. Its look turns the motion Fire, the accent Crimson and the face
  dark, and an off gives back whatever it changed. The popup, side panel, quick crop, DevTools panel and settings
  page sit on a charcoal night of smoke drifting slowly left to right under a vignette; every button and selector is
  a square skill slot with the accent pooled in it, burning hotter under the pointer and brightest, in a pale frame,
  when chosen; every glyph is a silver emblem, and the mark and favicon are the orb in the accent. Panels, lists,
  dialogs and menus are dark panels with pale corner ticks, a hovered or chosen row the accent's bar fading right.
- The creed skin, as the browser editor wears it: type `stencilcreed` on the settings page, call
  `stencil.EasterEggs.stencilCreed()`, or hold the header mark on Aqua with Water motion on the light face. Its look turns the motion Water, the accent Aqua and the face light,
  and an off gives back whatever it changed. The same pages sit over a misty sea of drifting points of light under
  fog and rising motes, its colours following the accent; every button is a dark keycap in a bevelled gold rim whose
  glyph turns gold under the pointer, chosen the gold bar; header icons are round HUD rings, panels and menus dark
  glass in a thin gold frame, and the mark and favicon are the gold crest. Both skins stand still under reduced motion.
- The settings page ends with the about footer every Stencil app shows: the extension's version,
  the DichES ecosystem Stencil belongs to, and a *source code* link with a button that copies it.

### Fixed

- Creed and destiny: radio buttons are skinned like their check boxes.
- Stencil Creed opens on the Aqua accent; its sea stays teal, and a Blue pick now seas blue instead of the same teal.
- A one-key shortcut cap is a square, the same for every key: ⇧ and ⌥ drew wider than P or S.
- A disabled button holds its glyph still under the pointer, as the browser's does.
- Under creed and destiny a menu's Remove row reads pale red at rest and, hovered, takes the menu's own hovered row (creed's gold), not a red wash over white words.
- Under creed a hovered button's words turn gold with its glyph (Start, Line, Rect and every keycap), not white.
- Under destiny the section titles, the image read-out ("No image loaded…"), the drop hint and the shortcut keys are a
  muted tan, as the game's prompt words, a deeper brown on the light face, not a lightened accent (red read pink).
- Under creed a shortcut key's glyph is gold, and a menu's hovered row ripens from dark to gold with a white-gold flare
  at its far end, its words pale gold.
- Under vice the incognito glasses' lenses shine in the sheen instead of near-black, and the ⋯ buttons' dots take the chosen colour.
- Under vice a ticked box keeps its tick under the pointer: a field's hover rule wiped it, leaving a plain pink square.
- A chat picture's hover preview now comes and goes as a tooltip does, out of and back into its thumbnail under
  every interface animation, and holding or releasing Alt plays that entrance again at the new size; it only faded
  before. The pictures of an assistant's question options open the preview too.
- A row's image preview comes and goes as a tip does in every motion mode — the dust, Sliding's and Neon's pour,
  Transition's grow and shrink — not in the dust alone, and holding Alt doubles it, pressed before or while it shows,
  as the editor's previews do.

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
