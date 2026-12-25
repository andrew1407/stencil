# Changelog — Stencil browser app

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0. Co-editing with another Stencil directly, with no server.

### Added

- **Direct pairing.** The Pairing window (`Ctrl+Alt+P`) hosts the open project or any ticked ones. Invite another tab
  of this browser in one click, or up to eight guests by an invite code and the answer code they send back. Each
  guest's six-digit verification code matches the one that guest sees. An optional STUN address reaches past this
  network, and a TURN relay carries the link where nothing direct gets through; TURN credentials are held for the
  tab's session only and never saved or put in a code. Paste buttons fill the codes in, and pairing works from a
  plain-http page on the LAN.
- **Guest access.** Each guest is a **Viewer** (the default) or an **Editor**, set per invite or per guest at any
  time. New guests start from Visuals & settings › Pairing › "New guests join as". The host refuses a viewer's every
  write. On a viewer, the controls, context menu, paste/drop, scripts, console and assistant all refuse with a
  view-only reason.
- **Guests follow my editor** (on by default): what the host opens or creates opens on every guest. The host's
  projects show in a guest's Projects window with two gold lines and a host badge. A guest can save, move or copy
  projects to the host, or make a local copy of one. Name, colour, description and keywords sync both ways. A guest
  never replaces or removes the host's picture.
- **Share the assistant chat** (off by default): one chat for the host and every guest, pictures included, answered by
  the host's assistant. A guest's message may only edit the shared picture. Anything that would open, save, connect
  or change a host setting is refused. Nothing of a shared chat is saved.
- Pairing toasts for joins, access changes, removals and dropped links. The Host tab can remove a single guest.
- `stencil.pair` on the console facade: `host()`, `invite()`, `accept()`, `join()`, `tabs()`, `inviteTab()`,
  `remove()`, `setAccess()`, `shareChat`, `leave()`.
- **Page fit** in the toolbar's Edit section: crop, fit and place modes, with an anchor picker for the place modes.
  A picture opens cut to the page only under crop. Also available as `stencil.pageFit` / `stencil.pageAnchor`,
  `/fit`, `@fit` / `@page-fit` / `@page-anchor` and the assistant's `pageFit` op.
- Six new secret skins: **retrowave**, **vice**, **destiny**, **creed**, **PlayStencil** and **FeelStencil**. Each one
  turns on from its typed word, by holding the header mark, or with `stencil.EasterEggs.*()`. The Chrome extension
  and the desktop app wear them too.
- Touch screens:
  - A double tap shows a point's or a line's coordinate tooltip.
  - Windows, the chat and dropdown searches open without popping up the soft keyboard.
  - A swipe over the empty canvas scrolls the page.
  - A dimmed window holds the page still behind it.
  - The chat's "…" menu shows the assistant's status.
- An about row at the end of Keyboard Shortcuts and Controls Info: version, the DichES ecosystem and a source link.
- Copy works on pages with no clipboard API (plain http on a LAN address).
- *Delete project file* has its own glyph.
- **Tilt** the picture by any angle: `Ctrl+Alt`+wheel with no line selected, `/tilt` or `stencil.tilt()`.
- **Rotate one line** by its number: `/rotate-line` or `stencil.rotateLine()`.
- **Sync visuals across tabs** (off by default) gives every tab one look.
- **Link previews.** A shared link unfurls in chats and social apps into the Stencil card: name, tagline and a
  card picture. Every link shows the same card.

### Changed

- The crop orientation Album is now **Landscape**. The console and facade change with it: `/crop … landscape` and
  `crop({ landscape })`.
- New projects never expire; they used to expire after a week. The Expiration window's Reset puts back "Keep forever".
- Save Project (.stencil) is renamed Download Project (.stencil).
- The fullscreen points list edits, recolours and deletes like the docked one.
- A new, empty tab opens the Projects window whenever a saved project is open in no other tab.
- Paired projects save through the same version guard and merge as server projects. A pairing is never saved as a
  server, listed in Servers, invited, linked or offered to the assistant. When a pairing ends, the host keeps its
  projects as local ones, and a guest's stand-ins for the host's projects go.
- A blank or pasted picture over an open server project replaces that project's picture on the server too, after a
  confirm.
- Each tab keeps its own look, and a new tab opens in the last one chosen. A pairing never carries a look.
- Under a skin, resets go back to that skin's look.
- The selected-line bar and its space animate in every motion mode.
- The floating chat docks when the window itself overlaps an edge's zone.

### Fixed

- An Alt-drag of a segment that Shift turns into a whole-line move keeps the segment's move; it used to snap back.
- Clear history asks before it clears the conversation.
- The points table and the Lines tab list newest first, and a new line's points list as they are drawn.
- A new picture fits the room the toolbar leaves once settled, and refits if a toolbar row wraps after it lands.
  Projects saved at the fit reopen at the fit.
- In a narrow window the page no longer jumps a toolbar row just after a picture arrives, which closed a canvas menu
  opened in that moment.
- Leaving fullscreen with Ctrl+Tab no longer leaves the frame pinned down the page at the wrong size.
- Pairing fixes:
  - A second answer to an invite no longer drops the guest it let in.
  - A failed WebRTC connection gives up at once rather than after 120 s.
  - Long transfers no longer hold up edits.
  - A host closing its page ends the pairing at once.
  - Guests get the host's drawing as lines, without reloading the picture.
- With no picture, the zoom reads 100% and a wheel or pinch over the canvas does nothing.
- A dropdown opens scrolled to its chosen row.
- A skin saved at the last close is on from the first frame, with no flash of the default look.
- Trackpad overscroll no longer bares white under a skin's backdrop.
- With interface motion set to None, the zooms land at once.
- Many visual fixes across skins and motion modes (menus, tooltips, focus rings, glyph hovers, the chat, the
  console's font and caret) to match the desktop.
- Controls inside a folded or hidden menu change without playing an animation.
- The coordinate tooltip's particle exit plays to its end while the pointer keeps moving.

## [1.0.0]

Shipped in Stencil 1.0.0, the first release. The editor as a vanilla ES-module web app with no build step.

### Added

- Runs the core as WebAssembly, with a behaviour-identical JavaScript fallback.
- Drawing by click or hold-to-draw; per-line colour, thickness, point size, style, name and
  visibility; rectangles and areas that lock and fill; a points table with numeric editing.
- Filters, crop, flip, rotate, zoom, pan and fit; a before/after compare; a blank-page
  creator; drag-and-drop and clipboard paste for images, videos and layout JSON; video
  frames extracted in the browser.
- Projects that autosave in the browser with an expiry, copy ("Make a copy"), and save to
  or load from a `.stencil` file, with live-sync to the linked file where the browser allows
  it.
- Windows for Projects, Servers, Links, the Assistant and its settings, Shortcuts, Visuals
  and Help; a canvas context menu; draggable toolbar icons; fullscreen; every shortcut
  rebindable.
- Light and dark themes with accent colours, a theme lens, interface animations (Dust,
  Water, Fire, Sliding, None) with a speed setting, and notices in the app or through the
  browser's own notifications.
- A script window for `.stc` with highlighting and in-place diagnostics, also as a flyout of
  the canvas menu and by dropping a `.stc` on the page.
- A console window taking the CLI's slash commands over the open project, and a CLI mode
  that turns the whole page into the terminal.
- A dockable or floating assistant chat with image and video attachments and variant cards,
  and opt-in saving of chats with projects.
- The address bar names the open project (`?project=<name>`): a paste, an open or a rename
  rewrites it and a close drops it, so a reload reopens the project; incognito leaves it alone.
- Copy and share menus, project and launch links, and "Open in…" the desktop app or the
  Telegram bot.
- The chainable `window.stencil` console API, typed in `js/console/stencilApi.d.ts`.
- A phone layout, an installable offline PWA, an optional single-file `stencil.html` build,
  a Docker image and the GitHub Pages deployment.
