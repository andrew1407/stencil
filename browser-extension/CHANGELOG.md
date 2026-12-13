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
- The PlayStencil skin, as the browser editor wears it: type `playstencil` on the settings page, call
  `stencil.EasterEggs.playStencil()`, or hold the header mark on Blue (or a custom White) with Transition motion on the
  light face. Its look turns the motion Transition, the accent Blue and the face light, and an off gives back whatever
  it changed. The same pages sit on a wash in the accent's own colour, bright at the top right and deepening to the
  foot, with a ribbon of thin crossing strands flowing slowly across it and sparkles twinkling along it; the dark face
  is the wash near black with a silver ribbon, and White or any near-white grounds the light face silver-white in grey
  ink. Panels, lists and every window are faint white glass in a thin white rule with round corners, every word and
  glyph white with a soft shadow; buttons are glass pills that brighten and glow under the pointer and light up white
  when chosen, header icons bare glyphs that swell and glow, a dozen glyphs redrawn solid; the mark and favicon are the
  S of points over two wave strands on a tile in the ground.
- The FeelStencil skin, as the browser editor wears it: type `feelstencil` on the settings page, call
  `stencil.EasterEggs.feelStencil()`, or hold the header mark on Grass with Transition motion on the light
  face. Its look turns the motion Transition, the accent Grass and the face light, and an off gives back whatever it
  changed. The same pages sit in a grey studio, a dark ceiling over a bright horizon band, its floor light breathing and
  a soft sweep of light drifting across; the dark face is a charcoal room round a soft floor spotlight. Panels and lists
  are square frosted sheets, every button a flat square tile in the accent's green with white type and a white
  pictogram (dark on a pick white cannot be read on), the tile under the pointer or chosen the brighter one in a white
  rim over a drop shadow, a small one growing a little; titles are thin lower-case pivots, a menu's row under the
  pointer a green tile, a dozen glyphs redrawn as flat solid pictograms, and the mark and favicon are a silver orb with
  the S in the tile green. Both skins stand still under reduced motion.
- The settings page ends with the about footer every Stencil app shows: the extension's version,
  the DichES ecosystem Stencil belongs to, and a *source code* link with a button that copies it.

### Changed

- The quick-crop orientation reads Landscape / Portrait instead of Album / Portrait, and
  `crop(target, { album })` is `crop(target, { landscape })`.

### Fixed

- Under FeelStencil every page (popup, side panel, options, crop) opens with its buttons in their coloured tiles: they
  used to open clear for a moment, until the skin's script filled them.
- Under any skin, a page opens with the skin's header mark rather than flashing the plain Stencil mark for a frame
  before swapping to it.
- Under vice, a secret's notice keeps its gold pill, egg and shining, as in the browser editor.
- Feelstencil: on a menu row under the pointer the shortcut keys keep their green face, held off the row by a dark
  shadow rim, as in the browser editor.
- A dropdown list opens scrolled to its chosen row (the middle of the list, when it lay out of view), as the desktop's
  do; a long list such as Main theme opened at its top with the chosen colour hidden below.
- Feelstencil: a chosen tile (a toggle on, the primary key) stands in a 3px white frame with a dark glow round it, a
  small one grown a little, as the console's does; the tile under the pointer grows further on a black drop shadow with
  its corner shine. Both used to wear the same thin rim, shadow and grow.
- A skin kept on from page to page wears its own interface motion on each (Transition for feelstencil and playstencil,
  Neon for retrowave and vice, …), as the browser and the desktop do; a page could still fly Dust under it. A motion
  picked in Options under the skin is kept.
- Feelstencil colour lists: a row grown under the pointer no longer scrolls the list sideways.
- Options: resting on a Main theme row previews that colour and marks that row alone, as the logo's menu does; leaving
  or closing the list puts the chosen colour back. The list showed the chosen row and the pointed one both marked.
- Feelstencil: section titles are the console's pivots, large lower-case words: white to grey on a black shadow on the
  dark face, dark grey on a white lip on the light one. Playstencil's are bolder, larger capitals. Both were small and
  faint.
- Feelstencil: a tile under the pointer or chosen keeps its own colour and takes a white shine in its corner, as the
  console's focused tile does (top-right on a worded tile, clear of its words); it used to turn a paler colour, crimson
  pink and orange yellow. A colour row under the pointer also grows on a shadow.
- Feelstencil: the colour pickers show no colour chips; the row under the pointer, and the chosen one, is a tile of its
  own colour in a light or dark ink to match: it used to be the current accent's tile, the hovered colour only a chip on it.
- The playstencil, feelstencil and destiny marks glow in their own light on hover: the breath flashed yellow and orange
  midway. Playstencil's accent swatches sit on a soft drop shadow, the chosen one in a shining white rim.
- Destiny: a field's caption is the section titles' tan on either face, not grey or white, and section titles are larger.
- FeelStencil: the start card reads points, lines, draw, share, settings over Description, Keywords, Links and Crop.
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
