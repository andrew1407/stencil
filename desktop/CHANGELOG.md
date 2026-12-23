# Changelog — Stencil desktop app

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0. Co-editing with another Stencil directly, with no server.

### Added

- **Direct pairing.** The Pairing window (`Ctrl+Alt+P`) and a Pairing button on the toolbar host the open project or
  any ticked ones. Invite up to eight guests by an invite code and the answer code they send back, or join by pasting
  a code. Each guest's six-digit verification code matches the one that guest sees. An optional STUN address reaches
  past this network. A TURN relay (UDP) is set in the Advanced tab; its login is held for the session only, never
  saved or sent, and forgotten on quit, after 12 hours or by *Forget*.
- *Other Stencil windows* on the Host page invites another Stencil window on this machine, with no code to copy.
- **Guest access.** Each guest is a **Viewer** (the default) or an **Editor**, set per invite or per guest at any
  time. New guests start from Visuals & Settings › Pairing › "New guests join as". The host refuses a viewer's every
  write. On a viewer, the controls, context menu, paste/drop, scripts and console refuse with a view-only reason.
- **Guests follow my editor:** what the host opens is shared and opens on every guest. While joined, new work asks
  whether it goes to the host or stays local. Project menus offer *Save / Move / Copy to host*, *Open from host* and
  *Make a local copy*. A host's projects wear two gold lines and a *Host · name* badge.
- **Share the assistant chat** (off by default): one chat for the host and every guest, pictures included, answered by
  the host's assistant. A guest's message may only edit the shared picture. Anything that would open, save, connect
  or change a host setting is refused. Nothing of a shared chat is saved.
- Pairing toasts for joins, access changes, removals and dropped links. *Connected guests* can remove a single guest.
- **Page fit** in the toolbar's Edit section: crop, fit and place modes, with an anchor picker. It is saved with the
  settings and the project, and set by `/fit`, `@fit` and the assistant's `pageFit` op.
- Six new secret skins, as in the browser: **retrowave**, **vice**, **destiny**, **creed**, **playstencil** and
  **feelstencil**. The skin on at quit comes back at launch.
- Canvas and window controls:
  - Pressing Ctrl (⌘) twice over the canvas keeps the coordinate tooltip up.
  - A double-click on the canvas fits the picture.
  - Fit to Window eases to the fit.
  - *Close Project* in the canvas menu and in the open project's row menu.
- A *Menu bar* setting chooses the system menu bar or one in the window. It is mirrored by **View ▸ Use System Menu
  Bar**.
- An about row at the end of Keyboard Shortcuts and Controls Info: version, the DichES ecosystem and a source link.
- *Delete project file* has its own glyph.
- **Tilt** the picture by any angle: `Ctrl+Alt`+wheel with no line selected, or `/tilt`.
- **Rotate one line** by its number: `/rotate-line`.
- **Sync visuals across windows** (off by default) gives every window one look.

### Changed

- The crop orientation Album is now **Landscape**, and the console's `/crop … album` is now `/crop … landscape`.
- New projects never expire; they used to expire after a week. The Expiration window's Reset puts back "Keep forever".
- Save Project As… (.stencil) is renamed Download Project… (.stencil).
- Ctrl+W (⌘W) and the new **File ▸ Close Window** close the front window. Ctrl+Q (⌘Q) quits the whole app, on Windows
  too.
- Paired projects save through the same version guard and merge as server projects, and become plain local projects
  when the pairing ends. A pairing is never saved as a server, listed in Servers, invited or linked.
- Only the host replaces a host project's picture or removes its video. Each project shows once in Projects on both
  sides. Name, colour, description and keywords sync both ways.
- A paste or blank over an open server or host project replaces that project's picture in place.
- The drop hint shows only while no picture is open, and shares its slot with the pointer read-out.
- In a window taller than it is wide, the assistant opens docked on top.
- Under a skin, resets go back to that skin's look.
- The selected-line bar and its space animate in every motion mode.
- Packages carry the WebRTC library and mbedTLS statically, so there is nothing extra to install.
- Each window keeps its own look, and the next window opens in the last one chosen.

### Fixed

- Performance:
  - Toolbar hover stalls are down from ~96 ms to ~16 ms, and tooltip stalls from ~175 ms to ~10 ms.
  - The playstencil and feelstencil backdrops no longer repaint the whole window or keep the app busy while idle.
  - Dialog flights and Neon glows keep pace with the display.
  - Transition menus animate at display rate instead of ~10 fps.
- Colours are colour-managed on wide-gamut Mac screens, where they had shown oversaturated.
- The app's text uses Arial, the browser's face, where a skin sets none.
- An Alt-drag of a segment that Shift turns into a whole-line move keeps the segment's move.
- Hovering a menu row no longer repaints or animates the matching toolbar button.
- Clear history asks before it clears.
- The points table and the Lines tab list newest first.
- New and reopened pictures fit the room the toolbar leaves once settled. A peer's new picture refits the view.
- A saved server that is down at launch reads as unreachable instead of "Session expired".
- Pairing fixes:
  - A host's blank recolour reaches every guest.
  - A project the host deletes is unshared everywhere.
  - A late reload no longer puts an old project back.
  - *Projects to share* stays editable while hosting.
  - A desktop's peer name is its host name's first label.
- Holding ⌘/Ctrl keeps the coordinate tip following the pointer, and the Mac Control key works too.
- With no picture, the zoom reads 100% and a wheel or pinch does nothing. With motion None, no zoom glides.
- The chat preview of a hovered picture opens again, sized from the screen.
- Below 960px, the points panel's chevron reopens a folded panel.
- Many visual fixes across skins and motion modes (menus, tooltips, the console, the chat, focus rings, glyph hovers)
  to match the browser.
- Controls inside a folded or hidden menu change without playing an animation.
- The coordinate tooltip's particle exit plays to its end while the pointer keeps moving.
- Entering and leaving fullscreen in quick succession no longer leaves the window in the wrong state.

## [1.0.0]

Shipped in Stencil 1.0.0, the first release. The same editor as a native C++17 + Qt 6 app that links the core.

### Added

- The browser app's drawing, styling, filters, crop, flip, rotate, zoom, compare, page
  formats and keyboard shortcuts, with a status bar of pixel and page coordinates.
- Dialogs for Visuals & Settings, Projects, Controls & Shortcuts Info and the Keyboard
  Shortcuts editor; a system or in-window menu bar; autosave restored on the next launch.
- Themes, per-project accent colours, the interface animations and their speed, and notices
  in the app or through the OS notification centre.
- A console window with the CLI's slash commands, Tab completion and history, and CLI mode.
- A `.stc` script editor with Run, Open, Save and Copy, and scripts run by dropping a file.
- `.stencil` project files, opened by double-click, drag or file argument once installed.
- A dockable or floating assistant chat with image and video attachments; frames come from
  Qt Multimedia.
- Server connections over REST with invite links, server projects in the Projects dialog and
  version-conflict notices.
- Launch flags (`--src`, `--frame`, `--layout`, `--project`, `--incognito`, `--theme`),
  launch links, the `stencil://` scheme, file associations, drag-and-drop and app-icon
  menus; "Open In…" the browser app or the Telegram bot.
- Packages for macOS (`.dmg`, arm64 and x86_64), Linux (`.tar.xz`, arm64 and x86_64) and
  Windows (`.zip`, x86_64), each smoke-started before it is kept.
