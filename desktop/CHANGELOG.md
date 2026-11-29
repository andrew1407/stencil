# Changelog — Stencil desktop app

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0. Co-editing with another Stencil directly, with no server.

### Added

- Page fit in the toolbar's Edit section, after the filter, with an anchor picker in place of the
  crop button for the place modes, both drawn as animated glyphs. A picture opens cut to the page
  only under crop: every other fit keeps all of it, and switching re-frames a crop still at that
  default, the lines staying on the picture. Saved with the settings and the
  project, and set by `/fit`, `@fit` and the assistant's `pageFit` op.
- *Other Stencil windows* on the Pairing window's Host page: every other Stencil window of yours on this
  machine, with its Viewer / Editor and an Invite. The other window asks once whether to join, and the two
  pair with no code to copy either way; Cancel withdraws the invite and closes that question. A window
  already pairing is not listed.
- A viewer guest changes nothing on the host's project by any way in: beyond the greyed controls, a context
  menu, a layout or picture pasted or dropped onto it, a script and the console all refuse with the same
  view-only reason, instead of editing locally and failing to save.
- A long transfer no longer holds a pairing up: an edit, a list or a ping goes out in turn with it rather
  than after it.
- A guest's message to a shared assistant chat edits the shared picture and nothing else: crop, rotate,
  filter, layout, formula, page, undo, redo. An answer that would open a file, a URL or a project, save,
  connect or change a setting of the host's is refused whole and says so; it changes nothing while the host's
  editor shows a project it does not share, and a guest's words never count as the host's own. A few
  messages may wait at once; what still waits when sharing stops is dropped.
- *Share the assistant chat* in the Pairing window, after *Guests follow my editor* (off by default): one
  assistant chat for the host and every guest. A guest's own chat steps aside, the host's arrives with each
  message under its sender's name, and the host's assistant answers everyone in turn; a viewer may ask, and the
  reply says why nothing was changed. Unticking it, or the pairing ending, puts the guest's own chat back.
  Meanwhile the guest's assistant is the host's: its status dot turns green once the host's assistant answers,
  its tooltip says whose it is, and AI Assistant Settings (the menu item, its shortcut, the chat's gear and its
  "…" row) stays greyed until the host stops.
- Pictures in a shared assistant chat: a guest's attached pictures go with its message and the host's assistant
  sees them as that message's attachments, while the host's own staged pictures stay staged; every picture a
  message or an answer shows reaches every guest's card, and one the host no longer holds shows its place empty,
  saying so. Nothing of a shared chat is saved with a project, the host's included: when sharing stops, each
  side's own chat comes back.
- The Pairing window's Disconnect comes and goes on the motion mode in force, as in the browser: its cloud
  forms or crumbles, Sliding pours it through the window's right edge, Transition slides it from there.
- A fast sweep across the toolbar no longer lags its tooltip or shakes its keycaps at every control: crossing a
  control before the last tip landed moves the one tip there at once, following the pointer, and its keycaps nudge
  once the pointer rests. A slower sweep still brings each tip in with its own flight.
- Hover motion is smooth on a Retina screen: a tooltip's particles repaint only the room they fly in, not the
  whole window beneath them every frame; a toolbar icon's hover animation swaps its picture without re-laying the
  window out each frame; and the theme switch photographs the other theme only once the pointer rests on it,
  not as a sweep crosses it. A sweep's worst stall went from ~96 ms to ~16 ms, a tooltip's from ~175 ms to ~10 ms.
- A window's footer wraps its hint over its buttons the moment it narrows: the Projects mini popup's open
  flight no longer shows the hint squeezed into a one-word column. On its own line the hint starts at its
  lowercase letters' top, so the space above it matches the space under the buttons.
- The Pairing icon's hover plays 1.5x faster: its nodes swell in 400ms and its arrows draw in 600ms, the
  second 167ms after the first.
- A connected guest's row comes and goes on the motion mode in force, and the Connected guests section folds
  away only once the last leaving row is gone. A guest's toast for a host that ended the session says so.
- A pairing code's box no longer selects itself on focus or a click: it is selected only by the user's own
  drag; Copy takes the code whole.
- The Pairing window's sections (Connected guests, Projects to share) open folded every time, and closing
  it calls off a join still waiting on its host as it already withdrew open invites. Disconnect wears a
  cross, host or guest: it ends the link and deletes nothing.
- A waiting invite card's Viewer / Editor you have not picked yourself follows Visuals & Settings' "New
  guests join as" as it changes while the Pairing window is open; one you picked stays.
- Visuals & Settings has a Pairing section: "New guests join as" Viewer (the default) or Editor, the
  start every invite card takes. Section titles in every window are bolder and in the theme's strongest
  ink (white on dark, black on light), the rows' labels a step softer under them. A connected guest's code
  sits beside its Viewer / Editor.
- The Viewer / Editor choice's tooltip reads as the browser's: "What this guest may do" over a bullet
  for each, where it was one run-on line.
- A Paste button beside Join takes the host's invite code from the clipboard, and one beside Let in on
  each invite card takes the guest's answer. With guests in, the Pairing window's status reads just
  "Hosting": the list below names and counts them. The Join tab's answer code now slides open with
  the window easing taller beside it, where the footer line used to run over it mid-slide.
- Pairing says what happens in toasts, with the Pairing window shut too: a guest is told it joined and
  whether as a viewer or an editor, each time the host changes that, and why a join failed or a link
  dropped; a host is told each guest coming (with its access and code), being made a viewer or an
  editor, and leaving. The old "Paired — the host's projects are under …" toast is gone.
- A host is told when a guest removes a shared project's video, saved chat or variant — no event tells the
  other guests, as the server tells none. A project a guest created gives its place under
  `caps.maxGuestProjects` back once the host stops sharing it.
- A new guest is a viewer unless the host chooses Editor: invite cards start at Viewer (contracts/pair
  §6b), and the invite card's Viewer / Editor stands as tall as the buttons beside it.
- The Pairing window (`Ctrl+Alt+P`): host the open project or any ticked ones and invite
  several guests at once, each by an invite code of their own and the answer code they send
  back (up to eight guests and open invites), or join by pasting a code. The host shows each
  guest's own six-digit verification code beside that guest, matching the one that guest sees.
  A mistyped answer can be pasted again; an invite whose connection fails, or that goes
  unanswered for ten minutes, is withdrawn and its card offers a new invite for the same guest.
  An optional STUN address (`stun:host[:port]`, checked as it is entered) reaches past this
  network.
- The Pairing window's Advanced tab takes a TURN relay under the STUN address: its address
  (`turn:host[:port]`, UDP only, checked as it is entered), a username and a masked password, for
  when nothing direct gets through. The login is held for this session only — never saved, never
  sent to the other side, and forgotten when Stencil quits, after twelve hours, or by *Forget*;
  invites and answers made while it is held use the relay. Join and Advanced now each take their
  own height, the window easing between them.
- In the Pairing window *Guests follow my editor* leads the Host tab, *Projects to share* folds
  (folded at first above five projects) and counts the ticked ones, an invite card's buttons drop
  their words only when the window is too narrow for them, and every wait on the other side — a
  join, a guest connecting — offers *Cancel*. The answer code to send back reads as a display to
  copy, not a field to type in: a click selects all of it.
- The Pairing window's Host tab lists a host's connected guests under *Connected guests*, a folding
  section with their count, each a row like a Connections row: a green dot, the guest's name, its
  verification code as a chip, and a red trash that disconnects that guest alone; the others and the
  pairing stay, and the removed guest's window says the host removed it. Past four guests it scrolls. The status counts the guests
  (*Hosting — 2 guests*, *Hosting — waiting for a guest*), every verification code's tooltip says
  what the six digits are for, and *Projects to share* gains *Select all* / *Clear all*.
- A Pairing button on the toolbar, beside Servers and Chat.
- Guests follow the host: what the host's editor opens is shared and opens on every guest, and an
  emptied host editor clears a guest showing one of the host's projects. A guest with work of its
  own open is asked once per pairing. The host turns it off with *Guests follow my editor* in the
  Pairing window.
- While joined, a new image, video frame, blank, paste or drop asks whether it goes to the host or
  stays on this device, unless the *Save to* picker chose; the picker names the host as
  *Host · name*. A local project's menu offers *Save to host*, *Move to host* and *Copy to host*,
  and a host's project offers *Open from host* and *Make a local copy*.
- In the Projects window a paired host's project is drawn with two thin gold lines and a badge naming
  the host (*Host · name*), never its address; the host's own projects stay plain local rows.
- An about row at the end of the Keyboard Shortcuts and Controls & Shortcuts Info lists, scrolling
  with them: the desktop app's version, DichES in the accent colour, and a *source code* link with a
  button that copies it and says so in a toast, both reached by Tab and turning the accent colour under the
  pointer or the keyboard's focus.
- A *Menu bar* row in Visuals & Settings, after Notifications: the system menu bar or one in the
  window. It moves the bar at once in every open window on macOS, and offers a relaunch on Linux;
  **View ▸ Use System Menu Bar** follows it both ways.

### Changed
- Ctrl+W (Cmd+W on macOS) and the new File ▸ Close Window close the window in front, on every platform; closing
  the last one ends the app. With a dialog in front the key closes that dialog instead, as Escape does.
- Ctrl+Q (Cmd+Q on macOS) and File ▸ Quit end the app, every window with it, instead of closing only the window
  in front — also while a dialog has the focus, and on Windows, whose own quit shortcut is empty.
- Save Project As… (.stencil) is now Download Project… (.stencil) everywhere — the Data menu, the Projects
  toolbar, its tip, the shortcuts list and the file window's title, as in the browser; it keeps its disk icon
  and that icon's motion.
- The Pairing window's folds (Projects to share, the connected guests) open twice as fast: the list forms out of
  its cloud, or pours or slides in, at double pace, while folding it shut keeps its pace.
- The selected-line bar's dock now stands at the bar's own height: a window narrow enough to wrap it to two rows no
  longer cuts the second row (Deselect) off, widening it back leaves no gap, and its first opening eases straight
  to that height.
- Clearing the editor with the selected-line bar up plays in turn: the bar leaves and its space shuts first while
  the picture stays live and settles into the taller view, then its dust, pour or sink plays over the whole picture
  instead of a stale frame cut short where the space closed.
- The selected-line bar's first opening no longer slides its controls into place: in a window narrow enough to wrap
  it, Deselect and the controls after the fill group stood still instead of gliding from where they first sat.
- The selected-line bar's space now shuts without a final step (the Image Size row's own gap comes back only once
  the bar is gone), and a bar let go while its entrance is still landing stays out of sight while its space shuts.
- The selected-line bar's space now shuts without a final step (the Image Size row's own gap comes back only once
  the bar is gone), and a bar let go while its entrance is still landing stays out of sight while its space shuts.
- Visual settings rows are one height whether they hold a check box or a field, so their divider lines are
  evenly spaced; the speed and number fields keep a 10 px text inset (the stylesheet had been resetting it to the
  border) and the column's 30 px height.
- The selected-line bar's space eases open and shut with it in every motion mode, so the Image Size line and
  the canvas glide down and back up instead of jumping by the bar's height when a line is selected or let go.
- The selected-line bar comes and goes in every motion mode, from the point its particles use (the bottom
  centre of the Image Size line): Sliding pours it out of that point and back in, Transition grows it from its
  bottom edge over 460 ms, eased in and out so it is seen unfolding, and shrinks it away in 180 ms. Before, only Particles moved it and the other modes popped it.
- A host chooses what each guest may do: **Viewer** or **Editor**, on an invite card before its Cancel and
  on a connected guest's row before its code, at any time. The host refuses a viewer's every write; the
  guest's editing actions grey with "View only — the host lets you look, not edit", its canvas takes no
  edit, and the Pairing tip's gold line reads *Connected as a client · viewer* (or *· editor*).
- A host keeps its own project open as its own once a guest's edit reaches it: its bin removes it and stops
  sharing it, where the editor forgot which project it showed and the bin only cleared the editor.
- `stencil_pair_driver`, a test-only window driven over stdin, runs the desktop in the cross-app pairing
  e2e (`e2e/tests/pairing/`): two browsers, two desktops and two CLIs, each kind hosting in turn.
- A guest's *Remove selected* greys while a host's project is ticked, its tooltip saying only the host can
  remove it, where the removal went to the host and failed.
- A host's bin (*Remove current project*) is back while it hosts, hidden since its editor saves through its
  pairing; a guest sees it greyed over the host's project, its tooltip saying only the host can replace or
  remove the host's image, where it hid.
- An Alt-drag of a segment that Shift turns into a whole-line move carries the line as it stands: the
  segment already moved goes along, and letting Shift go carries the segment on from where the line went,
  where both snapped back to the shape the drag started from.
- Under a skin, a reset returns to the skin's look: a Visual settings row's double-click, *Reset All* and a
  logo click on a custom colour give webcore's still interface, no line drawing and Gray, and aqua's Sliding
  and Blue, where they gave the app's own Dust, line drawing and Violet.

- The Pairing window reads as the browser's: *New invite* stands at the right of the *Guests by code*
  header, an invite card is its answer field and buttons with no frame or caption (only a spent or
  expired one says why), its buttons as tall as the header's, and the hint and footer share the
  browser's words. A confirmation (an invite or answer copied, hosting begun, joined) is a toast, not a
  line left under the page; waits and failures still show there.
- A Pairing row forms and falls away as Open Image's preview does, on its 760ms clock, in 4px motes that
  scatter from just under the row; its slot stays open for the first half of a fall, and the empty line
  waits for the last card to go. Before, a leaving card's cloud was clipped away as its slot shut at once,
  and a Projects row's 1.4s crumble sat still in 7px motes.
- *Projects to share* folds and unfolds without the window first jumping to its open height, and the
  window follows the fold from its first frame to its last.
- The Pairing window's band is one row: the status on the left, a guest's code beside it, and
  *Disconnect* (now a trash) on the right, all centred on it. *Projects to share* and *Connected
  guests* fold with a quick height slide the window follows, no particles; with motion off they fold
  at once.
- The Pairing window offers only what this device can do: hosting greys *Join*, a joined guest greys
  *Host* and *Advanced*, and the window moves to the role's tab. Every greyed control and tab says why
  in its tooltip's warning line, in the toolbar's rich tooltip. The invites' section is *Guests by code*.

- A paired project saves through the same version guard and merge a server project does, and
  ends as a plain local project when the pairing does; a pairing is never saved as a server,
  invited or linked.
- When a pairing ends, a guest drops what only stood for the host's work: an editor showing a host's
  project clears, and the host's rows leave the Projects window. A project of the guest's own that it
  saved to the host stays open as a plain local project, unlinked, and so does any local copy it made
  of a host's project. The host keeps everything, as before.
- Only the host replaces a host project's picture or removes its video: *Replace image* is off over
  one on a guest, and anything else a guest loads over one (an assistant's blank, an open, a
  replace) starts a local project of its own. A guest's *Move to local* of a host project, one or a
  batch, makes a local copy. Server pickers list real servers only, never a pairing.
- Each project shows once in the Projects window on both sides of a pairing: the host no longer
  lists its shared projects a second time, and a project a guest saved to the host shows as the
  host's row. A project a guest creates on the host becomes one of the host's own projects, picture
  included.
- A project's name, colour, description and keywords set on either side of a pairing reach the
  other. A guest recolours a host's blank by its colour alone, and the host redraws the picture, so no
  picture a guest sent replaces the host's. The host's own shared project wears no server frame.
- A paste or a blank over an open server project, a host's shared one included, replaces that
  project's picture in place and uploads it instead of starting a new project.
- Packages carry the WebRTC library and its TLS library (mbedTLS) statically: nothing extra to install.

### Fixed

- *Projects to share* stays open while hosting, as in the browser: a tick shares that project with the
  guests at once and an untick takes it back, and a project the guests were led to shows ticked. It locked
  once hosting began before, while following still shared every project the host opened.
- The host's Pairing window no longer says a guest *is connecting* after that guest is in.
- A host's blank recolour reaches every guest: the new picture replaces the shared one in place and
  stays a recolourable blank on both sides, where only the host's canvas changed before.
- A reload of a server or paired project that lands after the editor moved to another project is
  dropped, where it put the old project back: a host that turned *Guests follow my editor* off,
  edited, moved on and turned it on again led its guests back to the old project.
- A project the host deletes is unshared, so it leaves every guest too: a guest showing it clears,
  or keeps it as its own project when it was the guest's own saved to the host.
- A desktop's name to its peers is its host name's first label alone (`box`, not
  `box.corp.example.com`), and *Stencil* for `localhost`.
- The canvas's gold frame shows only round a server's or a host's picture, not on an empty
  editor; a host's project wears two thin gold lines where a server's wears one.
- Under Sliding and Transition a toast comes and goes at the free left edge, where Dust's cloud flies:
  Sliding pours it out of that edge and back into it, through a mouth 80% of its height so it eases from
  80% to full size, and Transition slides along it, where both rose from below and dropped away.
- The Pairing window's rows and cards come and go as a Projects row does: leaving, the
  item crumbles top to bottom in the accent's motes, a little slower than a Projects row; arriving, it
  gathers once its height has opened, on Open Image's preview clock, where a new card only appeared.
  Under Sliding each pours out of the list's left edge and back into it, a Projects row's genie, where it
  slid sideways photographed before it had any height. A leave is the arrival played backwards: the item
  pours home with its slot held open, then the slot closes as the window eases with it, and the empty line
  forms only after that. The poured picture is the item on the window's own ground, not a dark slab, and
  the line a first card replaces folds beside its arrival. An arriving picture waits until every row
  leaving the window has gone (the first invite's *Start hosting* among them), so it lands where its row
  stands, never low over *New invite* and then jumping up.
- Return in the invite code joins, and in a card's answer lets that guest in, as the button beside
  each does; it presses no other button of the window (no button there is a default one). Only what a row draws turns to dust, where its whole width of blank
  background did.
- One invite at a time: *New invite* rests, saying why, until the open invite's guest is in or the
  invite is cancelled or spent.
- The Servers window lists servers only: a pairing's link, on the host or a guest, stays out of it.
  An expired connection keeps its amber wash under the pointer.
- A button greyed while its glyph is mid-motion (*Join*, which greys itself on a click) wears the
  greyed glyph, where it kept the live one.
- The toolbar's Pairing button is a plain outline until this device hosts or has joined by code, then
  wears the accent; its tooltip then says *Set up as a host* or *Connected as a client*, bold and in the
  projects' gold.
- A project on a server or a paired host shows a gold server or pairing badge before its name, as the
  browser's does, its tooltip naming where the project lives.
- The Pairing window's folding sections (*Projects to share*, *Connected guests*) open and shut on the
  motion mode in force, as a row does: dust, an edge slide or a pour, where they only slid their height;
  the window follows each frame and never grows as one shuts. *Projects to share* lists plain checkbox
  rows, as the browser's, where a clicked row filled with the accent and hid its tick box.
- *Guests by code* moves 1.5x quicker (its cards' cloud, held slot and edge flight), and the empty line
  forms as the last card's slot starts to fold, the two sliding together in one refit, where it waited for
  the slot to shut: a leave and the line's arrival take about 600ms, from about 1.5s.
- The Pairing window no longer jumps when a folding section has played: its window kept its centre through
  a fold and was then moved to another as the fold ended.
- A window's height ease that finds it already at its height stops any ease still heading elsewhere, which
  landed after and left the window a pixel off.
- A saved server that is down at launch reads as unreachable (*Couldn't reach …*) and leaves the list, as
  the browser's does; it no longer showed as *Session expired — reconnect to sign in again*, which only
  a server refusing the login means.
- A peer's new picture (a host's new blank, say) refits the view when its size changed or the view was
  at its fit, where it landed at 100%.
- An invite card is captioned *New guest*, without a number that grew with every invite made, even
  cancelled ones; its *New invite* and notes drop the number too. Every *Cancel* in the Pairing window is red.
- A control left hovered when a window eases its height under a still pointer (a Pairing tab's pill)
  lets go once the window lands, where it stayed lit until the pointer moved.
- The glyphs of the Pairing and Open Image tabs mime on hover as a button's do, where they stood still.
- A greyed *Select all* no longer draws its tick on hover: a disabled control's tick holds still.
- The Open Image popover eases its height the first time it switches to Blank, as it does on
  every later switch.
- A double-click or right-click on the Console icon opens the console as the icon's compact
  popover, as the other window icons do, instead of opening and closing it.
- The console's prompt no longer shimmers on hover.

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
