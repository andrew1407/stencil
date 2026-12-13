# Changelog — Stencil desktop app

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0. Co-editing with another Stencil directly, with no server.

### Added

- *Delete project file* has a glyph of its own, the project's stack with a small bin at its corner, in every skin and
  in its confirm: it shared the plain bin with removing a project. Hovered, the bin's lid lifts and the stack's top
  sheet slides towards it.
- Ctrl (⌘) pressed twice over the canvas keeps the live cursor-coordinate tooltip up with no key held, as in the
  browser; pressing it again, Escape, the canvas menu or leaving the canvas puts it away.
- Under Neon, incognito's frame is drawn round the canvas by a laser beam, start to end, and erased the same way;
  the line it leaves is the settled frame's own pen, dash for dash.
- A plain double-click on the canvas or the margin round it fits the picture to the window, as in the browser; a
  double-click on a line still erases it, and drawing keeps its own double-click.
- Close Project in the canvas menu, right after Fullscreen (shown while a project is open), and as the first entry
  of the open project's row menu in Projects, asked first.
- The retrowave skin, as in the browser: type `retrowave`, or hold the mark on Violet with Neon motion, Neon line
  drawing and the dark face, and the window becomes a synthwave night — a night sky under a faint neon grid, the
  toolbar, canvas, panel, status lines, dialogs, menus and tips framed in glowing tubes lit from your accent, every
  button a dark tile edged in neon that burns brighter under the pointer, each glyph a neon tube, the mark and
  window art in the accent, and now and then one tube flickering like a tired lamp. An empty editor gets its night
  picture with STENCIL in neon, and the same picture's project again next time. The word makes Neon, Neon drawing,
  Violet and the dark face your own; typing it again gives back each one you left alone, and the skin on at quit
  comes back at launch. Turning it on or off floods the window out of the header mark, as the browser does, and the
  window is laid out as the browser's: the page 20px in from the edges, the header and toolbar in one framed box with
  the controls in a night panel, the points panel one card with its tabs as neon tiles, tabs, titles and section
  headings glowing, every glyph lit in its control's neon (red on danger), plain buttons as plain neon tiles and the
  canvas readout framed in neon.
- The vice skin, as in the browser: type `bewisenovice`, or hold the mark on Pink with Neon motion, Neon line drawing
  and the dark face, and the window becomes a pink night on a speckled grey ground — the toolbar and the points panel
  slanted speckled cards, every window a speckled card in an oblique black rim with its title in heavy pink, every
  button and selector a rounded deep-blue legend tile in a black rim that turns to a slanted green bar with pink
  words under the pointer (in a pink ring when chosen), every menu the map legend's slate with the green bar under
  the pointer, each glyph a weapon card in a cyan-to-pink sheen, section captions heavy pink lower case, the image
  size in money green, tooltips and notices a sheer black band, the console a blue boot screen in a violet border,
  pink scrollbars, and the mark a pink handwritten S on a speckled card in your accent. Its words are lower case and
  wear the browser's hard black drops and outlines, a chosen glyph's sheen runs cyan to pink and a disabled one's
  greys, the drop hint's bulb burns yellow, the camo is the browser's own noise, the hovered mark tips in a pink glow,
  the console opens under its `****  STENCIL CONSOLE  ****` banner with errors in reverse, and menus, tooltips and
  notices let the window behind them through. While a logo or control is dragged, a drop target rings pink under vice and burns lit
  with a white core under the pointer under retrowave, as in the browser. An empty editor gets the
  city map with STENCIL in pink over its sea, and the same map's project again next time. The word makes Neon, Neon
  drawing, Pink and the dark face your own, gives each back when typed again, and the skin on at quit comes back at
  launch.
  Under it the assistant is a window card with its suggestions, bubbles and header tiles as the browser draws them,
  keyword chips and popup rows keep their words, a hovered danger tile takes the green bar, the points table stays
  inside its slanted card with its scrollbar below the head, the canvas sits on the camo, and the drop hint and image
  size read dark on the day face.
- The destiny skin, as in the browser: type `lookofdestiny`, or hold the mark on Crimson with Fire motion, Particles
  line drawing and the dark face, and the window becomes a battle-worn night — a ground of slowly drifting smoke,
  dark framed panels with corner ticks, square tiles that glow as a lit skill slot from your accent when chosen, every
  glyph a silver emblem of blades, diamonds and crescents, titles in capitals, and the mark a silver diamond holding a
  glowing orb. An empty editor gets the fire triangle in a burst of embers with STENCIL in red, and the same
  picture's project again next time. The word makes Fire, Particles drawing, Crimson and the dark face your own;
  typing it again gives back each one you left alone, and the skin on at quit comes back at launch.
- The creed skin, as in the browser: type `stencilcreed`, or hold the mark on Blue with Water motion, Particles line
  drawing and the light face, and the window becomes a sea of light under a drifting fog — glowing motes flowing in
  over the waves, pale sheets rising, the toolbar and the points panel dark glass in a thin gold frame, every button a
  dark keycap in a gold rim, glyphs crisp white in a dark halo that turn gold under the pointer and pale gold when
  chosen, light spaced capitals, and the mark the gold crest glowing in your accent. Blue itself turns towards teal.
  An empty editor gets its horizon of light with STENCIL over it, and the same picture's project again next time;
  the word stores and gives back its look as destiny's does. Under reduced motion both skins' grounds stand still.
- The playstencil skin, as in the browser: type `playstencil`, or hold the mark on Blue (or a custom White) with
  Transition motion, Transition line drawing and the light face, and the window becomes a console menu — a ground
  washed in your accent from bright to deep, a ribbon of thin glowing strands flowing and twisting across it with
  sparkles riding the wave, the toolbar, canvas and points panel faint white glass in a thin white rule, every button
  a glass pill that brightens under the pointer and lights white when chosen, bold glyphs lit at the top with a dozen
  redrawn solid, the toolbar's bare glyphs swelling into a soft white halo, and the mark a tile with two strands and
  the app's S, its halo breathing under the pointer. A white or near-white pick lays the page in silver-white with grey ink and a grey ribbon; the dark
  face is the same ground near black. An empty editor gets its blue sky with the ribbon and PLAY STENCIL, and the
  same picture's project again next time; the word stores and gives back its look as creed's does. Words on the
  glass keys, the section titles, the window titles, the hovered menu row and the chosen or hovered open-image tab
  carry the browser's soft drop and shine, the glass casts the browser's rounded shadow, a thin white outline rings a
  field you click or type into and any control the keyboard reaches, and the ribbon flows at the display's full frame
  rate.
- The feelstencil skin, as in the browser: type `feelstencil`, or hold the mark on Grass with Transition
  motion, Transition line drawing and the light face, and the window becomes a console dashboard — a grey studio
  whose floor light breathes and across which a band of light slowly sweeps, square frosted sheets for the toolbar,
  canvas and points panel, every button a flat square tile in your accent lit at its top left with white type and
  flat white pictograms (dark ones on a pale tile) over a soft shadow, every hovered or chosen tile — wide keys and
  dialog keys too — brighter in a white rim over a dark shadow, a small square one grown over its neighbours, a
  green outline round a text field you click or type into and any other control the keyboard reaches, thin
  lower-case window, section, chat and tab titles (the tabs thin too), the hovered menu row's words over a soft shadow, square menus whose hovered row is the tile, and the mark a silver orb holding the app's S, its glow breathing in the tile's colour under the pointer. The floor light
  breathes on the browser's exact easing at the display's full frame rate. An empty editor gets the dashboard's tiles round its panel
  with STENCIL LIVE, and the same picture's project again next time. Under reduced motion both grounds stand still.
- Fit to Window (the button, its hotkey and the View menu) grows or shrinks the picture to its fit in a short
  eased zoom, its view sliding home, as the browser does; instant with motion off.
- Under Neon motion the empty canvas's "＋ Blank image" card arrives traced in light when a picture is removed: its
  rim is drawn in as two laser arms while the card wipes in behind them, as in the browser.
- Under Neon motion the formula fields open out of the f(x,y) button as the project name's buttons appear: each
  field traces its own border in light while it wipes in, together; closing flickers and cuts them away. The name's
  buttons play it too, and other groups' Neon reveals trace their own rim while they wipe in, as in the browser.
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

- The crop dialogs' orientation button reads Landscape / Portrait instead of Album / Portrait,
  and the console's `/crop … album` is `/crop … landscape`.
- A new project — saved, copied, imported or made by the assistant — never expires; it used to expire a week after it
  was saved. An expiry is set from the project's Expiration window, whose Reset now puts back "Keep forever".
- The drop hint and the pointer read-out share one slot under the canvas: the hint while nothing is open, the read-out
  once a picture is, saying "Pointer outside the image" while the pointer is off it, one height on and off the picture.
  The read-out wears the hint's own box in every skin: the plain skin's violet box and dashed rim, retrowave's tinted night.
- The empty canvas's "＋ Blank image" card shrinks to its words alone in a short view (past 140×52) and leaves
  nothing below that, as the browser's, never a clipped corner.
- The drop hint's bulb stands inline before its first word, and the paste keys are one unbreakable run that wraps whole.
- Retrowave's notices are its night panel in the accent's neon tube, lit round with its glow, the words in its ink.
- The drop hint under the canvas shows only while no picture is open, and only whole: where it would need a third
  line it folds away, fading as its box closes, and comes back when the window is wide enough; folded, it
  leaves no band, and the canvas grows down to the pointer readout as it closes. The paste keys follow its last words and wrap with them, in every skin.
- In a window narrower than it is tall the assistant opens docked on top, otherwise on the left, until you place it
  yourself in the session.
- Under the Aqua skin the pairing icon's arrows and the microphone's stand are a light metal in a dark outline, so
  they read on the dark theme's grey tiles.
- The floating chat docks when the window itself overlaps an edge's zone, not only the pointer; over two zones it
  takes the one nearest the pointer, as in the browser.
- The webcore word also turns the face light, as retrowave's turns it dark; off gives your own face back.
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

- A dragged toolbar control's ghost stays under the pointer at the spot the press took, as in the browser, instead of
  at the spot where the drag passed its slop, which left it riding a few pixels off the pointer.
- Under the destiny, creed, playstencil and feelstencil skins the empty canvas's "＋ Blank image" card eases into
  its hover as the browser's does, with its picture growing and its glow fading in, instead of snapping lit half way.
  Under feelstencil it now lifts on a dark shadow rather than a white glow.
- Hovering a menu row no longer turns the matching toolbar button's icon black or plays its animation there (Share
  Image… in the canvas menu moved the toolbar's share glyph): a row's hover animation repainted the action the
  toolbar button shares, and any other change to that action mid-motion handed the button the row's frame to keep.
- Under Transition motion, a menu or window grows and fades at the display's rate instead of about ten frames a
  second: it flies as one picture rather than resizing a native window every frame.
- A hovered row in the page-fit and settings dropdowns keeps its glyph in the row's own ink instead of turning white.
- Feelstencil and playstencil no longer keep the app busy while idle: a chosen toolbar tile's lift repainted itself
  in a loop (about half the main thread at rest, now under a tenth), and the studio light and the wave step at a
  pace their soft movement needs, giving way to other motion; the wave keeps 24 frames a second, so it still reads
  as moving behind the chat's glass.
- Under feelstencil the Controls pill's word and chevron are white on the tile, as the browser's, not the window's
  black; and a washed-out Settings key (incognito once a picture is open) keeps its outline and rounded corners.
- The chat's "…" menu sits its glyphs and words where the browser does in every skin: the glyph 13px in and the
  words at 35, where some skins' menu rows had pushed the glyph to the edge and the words further out.
- Opening the canvas menu no longer nudges the canvas down: a keyed row's taller face reached the toolbar's Start key
  on the same action, and its row grew under the open menu.
- The canvas menu is the browser's in every skin: its rows 30px and 36–37 round a shortcut, the icon the browser's 16px
  at its inset, the words and keys where the browser draws them, and the menu as wide. The project, chat-message and
  picture menus sit their icons and words on the browser's rows too, and under feelstencil a hovered row's icons
  turn white with its words.
- The pointer turns to a pointing hand over a menu's rows, as the browser's does.
- Under playstencil a toolbar icon key under the pointer no longer shows a glowing tile round it: like the browser's,
  only the glyph lights.
- A row menu's Remove wears the browser's colours in every skin: white under the pointer in feelstencil and
  playstencil, the gold in creed, webcore's navy bar, retrowave's pink wash and vice's red bar, each at rest in its
  skin's own red or ink.
- Clear history asks before it clears, as the assistant's own clear does, with the browser's question.
- The canvas menu's Image Filter and Tooltip option rows hover as its other rows do: the hovered row's colours, the shimmer, and playstencil's glowing words. Webcore's menu rows no longer shimmer, as in the browser.
- Playstencil: a hovered toolbar glyph sits in the browser's soft round glow, and its shimmer sweeps round with the key rather than in a square; every playstencil glyph's shadow blurs as wide as the browser's.
- The points panel's hide and show keys no longer stay hovered as the panel slides from under the pointer, nor fly away hovered in its picture. Nothing in the leaving panel lights again under a pointer that moves while it slides.
- The menus match the browser in every skin: a row's icon and words stand as far in from the left edge, and under
  feelstencil the icon of the row under the pointer turns white with its words. A hovered row's shortcut keys show
  their ring at once, the key shake included.
- Under Transition the colour menu and the small pop-ups open and close at the browser's speed.
- A window opened from another (the top menu editor from Visuals & Settings) opens in front of it, and the top menu
  editor is as tall as its board, with no empty floor under it.
- Under a skin, a window's title icon takes the skin's ink (white under playstencil, not black); the Keyboard Shortcuts
  table's header row is the skin's own band, not a white strip; and the top menu editor's section titles and icons are
  the top menu's own: its caption type and, under creed, its gold icons.
- Playstencil and feelstencil no longer lag: every frame of their animated backdrop used to repaint the whole window,
  each transparent button, label and shimmer over it, and playstencil drew its wave in wide software strokes (~46 ms a
  frame). Now only the strip the wave or the light crosses is repainted, the wave is drawn in hairlines over a cached
  sky, and its soft glow on a quarter-size layer.
- Playstencil's assistant panel reads as in the browser: its title bar, body and input took the wrong colours, so the
  title and the arrows were white on white and the text barely readable.
- Feelstencil: an emptied canvas shows the backdrop through, not a grey rectangle; a red key stays red under the
  pointer; a dialog's OK key wears no focus outline on opening; the logo grows with its glow under the pointer with no
  square behind it; a menu row under the pointer no longer shifts its words or the rows round it; the suggestion
  chips in the context menu are square tiles; and on a hovered menu row the shortcut keys keep their face, held off
  the row by a dark rim.
- The shortcut keys in a menu or tip follow an accent change; they kept the accent they were first drawn in.
- Every window checked side by side with the browser under playstencil and feelstencil: playstencil's window section
  headings are capitals; a one-character shortcut key is square; the assistant settings note box is no longer black
  and its status dot is the browser's size; the script editor shows one focus outline, not two; the open-image file
  box is the field's dark well. Under feelstencil a drop-down's arrow is white on the tile, with no second faint arrow
  over its words; a slider's handle is the browser's rounded one on a bare track; the open-image and pairing tabs are
  lower-case, the idle ones faint; and section headings are spaced as in the browser.
- A focused text field under playstencil lies in the browser's soft white glow with no outline, as the script
  editor's well does on hover and focus; under feelstencil it wears one flush 2px green rule, not a ring 2px off it.
  The links window's clear keys are red under both skins, and its Source field takes focus on opening; feelstencil's
  crop handles are the browser's round ones.
- A window's worded keys (Cancel, Save, Run, Copy…) are the browser's 14px and 32px tall, the search fields and the
  keyword and prompt lines 14px and 34px tall; the console greets in the browser's words and ink.
- Destiny: the toolbar's control captions are the section titles' tan on either face, section titles are 12px, and on
  the light face the Controls pill's chevron and word are ivory on its slot.
- Vice: the top menu editor's keys are the legend's navy tiles in white glyphs and bold lower-case words, as in the
  browser, not accent-pink fills. Feelstencil's start card reads points, lines, draw, share, settings over Description,
  Keywords, Links and Crop; a hovered menu row's + between keys is white; the console's rule above the prompt shows.
- Menu glyphs are the browser's 16px on a Mac too, clear of their words; under Transition motion a context menu grows
  out of the click as one picture and shrinks back into it on closing.
- Context menus match the browser's on a Mac in every skin: the label 8px past its glyph (Qt kept a 4px column there),
  30px rows, and a row with keys standing taller round them (36px, 34 feelstencil, 37 default and retrowave).
- Playstencil: a hovered toolbar glyph swells whole in its soft round glow, no longer cut at its box.
- FeelStencil: the Start ▶ and the page-fit glyph on their green keys are white, as the browser's tiles.
- The points and lines tables: a hovered row wears its skin's ring in every skin, and the cell under the pointer takes
  the row's wash once more, as in the browser.
- Playstencil: a key under the pointer glows white round its edge, as the browser's glass does.
- The assistant's image chip and its preview match the browser in every skin: a 22px rounded thumbnail, the name and
  a × in the skin's own key, and the hovered thumbnail's enlarged picture in a card 10px above it, captioned.
- The floating assistant window matches the browser's in every skin. It opens at the browser's 360×440 (5px wider
  for each row's "…"), runs its card edge to edge with the browser's rounded corners (10px, 14 under playstencil, 2
  under creed, square under feelstencil, destiny, vice and webcore), and has the browser's resize grips: a bar centred
  on each edge and a dot in each corner that light in the accent under the pointer and drag their side. Every grip,
  docked or floating, rests in the skin's border colour and lights in its accent, as the browser's do (webcore's in
  its own grey and focus). Under playstencil the panel shows the sky faintly through.
- The assistant's header is the browser's height in every skin (34px; webcore's 22, aqua's 32, vice's keys 34×23),
  its idle keys in the browser's muted grey under the plain theme, and the suggestion chips sit 16px under it at the
  browser's 13px (vice's 12.5px bold lower case) and 29px tall.
- The app's words are set in Arial, the browser's face, wherever a skin does not lend its own (the plain theme and
  retrowave among them); they were in the system font, a little wider or narrower than the browser's everywhere.
- Feelstencil: the assistant's current placement key stands in the white frame with its dark glow, docked or
  floating, and a window's ✕ Close is white on its tile, not black. Over a floating assistant that does not hold the
  keyboard, its keys show the pointing hand.
- A right-click on the logo closes its open colour list, and never opens a second one over it.
- Feelstencil: a chosen tile (a toggle on, the primary key) stands in a 3px white frame with a dark glow round it, a
  small one grown a little, as the console's does; the tile under the pointer grows further on a black drop shadow with
  its corner shine. Both used to wear the same thin rim, shadow and grow.
- Settings: resting on a Main theme row previews that colour app-wide and marks that row alone, as the logo's popover
  does; closing the list without a pick puts the chosen colour back.
- Feelstencil: section titles are the console's pivots, large lower-case words: white to grey on a black shadow on the
  dark face, dark grey on a white lip on the light one. Playstencil's are bolder, larger capitals. Both were small and
  faint.
- Feelstencil: a tile rests in the accent's own colour and, under the pointer or chosen, keeps it with a white shine in
  its top-right corner, as the browser's does; it used to be a paler ramp, crimson pink and orange yellow.
- Feelstencil: the colour pickers show no colour chips; the row under the pointer, and the chosen one, is a tile of its
  own colour in a light or dark ink to match: it used to be the current accent's tile, the hovered colour only a chip on it.
- Under creed, destiny, playstencil and feelstencil the hovered mark glows in the skin's own light (gold, the glow, white,
  the hot tile) as the browser's does, not in the accent. Playstencil's accent swatches sit on a soft drop shadow, the
  chosen one in a shining white rim, and the feelstencil picture's S orb sits midway between the panel's edge and the word.
- Under Sliding and Transition motion the project name's rename, colour and copy buttons slide or grow in and out on
  hover, as the formula inputs do, in every skin: they used to just appear and vanish.
- Under Transition motion the points panel folds as one card, its tabs and table whole, sliding into the window's
  edge and back out of it, as the browser's does: the dock narrowed with the card squeezed inside it.
- Creed: the chat header's dock and close glyphs are gold, brighter under the pointer.
- Creed and destiny: radio buttons are skinned like their check boxes (creed a gold pearl in a gold rim, destiny an ivory pearl in the lit slot), and the context menu's radio and check rows take the pointer cursor.
- Creed and vice: closing the top menu no longer flashes its section captions below the frame.
- The context menu's line style shows a radio, as the browser does, instead of a bare tick.
- The script window's and the menu's script editor are grey at rest and take the skin's focus only while typed in, as the chat input does: creed gold, aqua the blue halo; no second border on the code inside.
- Stencil Creed opens on the Aqua accent; its sea stays teal, and a Blue pick now seas blue instead of the same teal.
- Vice's window titles are the browser's 16px, not 18px.
- The console reads as the browser's in every skin: one monospace face at 13px (vice's boot screen 16px, aqua and
  webcore 12px) on the browser's 1.45 line height, blank rows the browser's 4px gap, the output padded as its
  terminal. A reply types in row by row with the view on the typing row, never jumping to the foot and printing at
  once. Creed's command words are gold, destiny's the tan of the image read-out, and vice rules a line over its
  prompt.
- Creed's *Close* is a keycap in the chosen Points tab's 2px pale gold rim, not a capsule, its words white with room
  above and below; hovered, its glyph and words go gold and the rim lights pale with a glow inside it. A lit glyph
  inks its strokes only, not the dark halo round them that blurred it.
- The console opens the browser's shape, 640 wide and up to 560 tall (70% of the window), and its title wears the
  skin's face and case: creed's and destiny's spaced capitals, vice's lower case, never the terminal's monospace. A
  creed or destiny window title no longer loses its capitals when the skin's sheet re-sets its font.
- In a narrow window the page-fit combo keeps *Crop* beside its glyph: it fell to the glyph alone as soon as it lost the room only a longer mode needs.
- A one-key shortcut cap is a square, the same for every key: ⇧ and ⌥ drew wider than P or S.
- A shortcut's caps shake whole: a cap at the edge of the About list, a tooltip or a menu row was cut mid-flick.
- A pop-up list's hovered or chosen row draws its glyph in its words' colour (creed's gold, destiny's bar ink, aqua's
  and webcore's selection ink): the glyph kept the resting ink.
- Under destiny a pop-up list's chosen row keeps its corners and a glowing edge at its head, the hovered one a square
  bar, as in the browser; both read the same. Under creed the hovered row is square too.
- Under creed the project name edits in the gold frame every other field focuses in, not the accent's blue.
- The custom page width and height fields are the browser's 96px, their values off the left rule (squeezed to 56px
  they sat on it), captioned W and H with × between, and the page size's first entry reads *Custom…*.
- Under creed a hovered button's glyph turns gold with its words, and the chosen tab's glyph takes its pale gold (they
  stayed white).
- Under creed the Blank image card lights as the browser's under the pointer: its glyph and words gold, its rim glowing.
- Under creed a hovered toolbar lens (theme, settings, Projects' sync and delete and the rest) and the points panel's
  row bin light their glyph gold, as in the browser.
- Under creed the links window's open key wears a gold glyph and its remove key a pale red cross in the gold rim.
- Under creed the console's prompt mark and the rule above it are gold, and its line wears no field box.
- Under creed a points or lines row's bin lights under the pointer as the toolbar's does, its glyph white in a gold
  glow; only its ring changed.
- Under creed the toolbar lenses keep their cream glyph (and the remove lenses their pale red) when the app's face
  differs from the system's: the macOS menu-bar re-tint pushed the generic white glyph back onto every lens.
- Under creed and destiny a menu's Remove row reads pale red at rest and, hovered, takes the menu's own hovered row (creed's gold), not a red wash over white words.
- The crosshair shows over the image only, as the browser's over its <canvas>; the ground beside it keeps the arrow.
- Under creed a hovered button's words turn gold with its glyph (Start, Line, Rect and every keycap), not white. A glyph set beside its words kept only its rest image, so no hover glyph showed.
- The toolbar's selectors stand one height, a leading glyph (Crop) or none.
- Under creed the points panel's chevron is a round lens (a radius past half its box drew a square fill), a row's
  trash a round lens with a pale red glyph, and a toolbar lens hovered before the skin came on gets its cream glyph
  back after its motion, not a white one.
- Under destiny the zoom read-out's digits are the tan of the section titles, not the accent's glow; under creed a
  hovered menu row's icon is pale gold with its words, still or moving, not white.
- Under destiny the section titles, the image read-out ("No image loaded…"), the drop hint and the shortcut keys are a
  muted tan, as the game's prompt words, a deeper brown on the light face, not a lightened accent (red read pink).
- Under creed the description, keywords, script and prompt fields focus in the gold frame and its faint gold ring,
  not the accent's blue, and a menu's check box is pale at rest and gold only on its hovered row.
- Under creed a checked box is the dark well in its gold frame round a cream tick, not a gold fill; Open Image's glyph
  is white at rest and gold only hovered; a colour swatch is its thin field, no lens ring round it.
- Under creed and destiny an assistant error carries the danger red as its 2px outer rule, and no chat bubble has a
  tail; the composer's send and more keys are round caps in a 1px gold ring, the send dead in a grey ring while nothing is typed.
- Under creed and destiny the chat's jump-to-top / bottom buttons are the skin's own (creed's round lens, destiny's
  slot), and their arrow lights under the pointer as the browser's does, creed's in gold.
- The chat's frame runs round the composer too: the composer's strip covered the frame's sides and foot. Its corner
  in the window's bottom corner rounds with the window, which clipped a square one (every skin).
- A disabled button, menu row, tab or selector holds its glyph still under the pointer: it still shows its reason,
  but no longer mimes an act it cannot do (every skin).
- Under creed the toolbar's ring glyphs play their hover motion (undo and redo draw their arrows) in the ring's own
  art; under destiny undo, redo and the eraser draw on as the browser's forge does instead of standing whole.
- The custom page's height field sits whole beside the width: a growing × pushed it out of its group, clipping its
  right edge (every skin).
- A chat message cut by the transcript's edge keeps its border whole: the chat reveals with the browser's plain
  fade, not the dotted dissolve that broke a card's rim into dashes (every skin).
- Start / Stop and Line / Rect no longer jolt their word left while the face turns over: each swap frame keeps the
  glyph's gap, so the glyph no longer stretches either (every skin).
- Under destiny Start and Line light under the pointer as a selector does, pale rim and lit pool; before, Qt's
  property rules never reached the draw keys' hover.
- Under creed a selector's glyph (Crop, Filter, the page fit) turns gold under the pointer, as its list's rows do.
- Under creed the assistant's send and more keys are round, and a message's "…" is a round lens with a gold glyph,
  not a teal disc.
- Under creed a shortcut key's glyph is gold, and a menu's hovered row ripens from dark to gold with a white-gold flare
  at its far end, its words pale gold.
- Under the framed skins the read-out under the canvas sits as the browser's does, the canvas taller by the 14 px of
  empty panel that stood under it.
- Under destiny an error message is ringed in red all round, with no accent rule at its side; a disabled icon moving
  under the pointer is the pewter emblem, not a doubled white-and-grey relief.
- Under creed a toolbar lens's ring is one even stroke (a faint dead ring showed darker joins), and a lens a window
  opened from no longer stays lit after the pointer has left it.
- A hovered icon no longer goes blank mid-motion under destiny, aqua, retrowave, vice or webcore (Download Project,
  Open Project and most other glyphs vanished as they moved), and a webcore glyph turns about its own centre.
- A button's hover sweep is the browser's: a narrow 55% white band crossing it over 0.75 s.
- Under destiny every slot wears the browser's dark inner ring, and under creed every key its bevel, a warm light
  along the cap's top and a dark line along its foot; the toolbar's round lenses take none.
- Under creed a disabled toolbar lens's glyph is the dim grey the browser draws, not near-white.
- Under vice a menu's check box sits the browser's 7px from its label; the label had stood 4px farther out.
- Under vice an empty canvas shows the card's camo through, not a flat grey slab, after a removed picture too.
- With no picture the zoom percent reads 100 and a wheel or a pinch over the canvas zooms nothing.
- Under retrowave the drop hint's words sit on the lamp's and the keycaps' middle, not 2px above, and the lamp burns yellow.
- The canvas hover tip wears one frame: macOS no longer traces its window shadow as a second rim inside the tip's own.
- Holding ⌘/Ctrl over the picture keeps the coordinates tip up and following the pointer, its numbers rewritten in
  place: the tip's own arrival no longer reads as the pointer leaving the canvas, and the Mac's Control key works too.
- Under Neon the canvas tip's arrival traces the tip's own box, not the wider window its light needs.
- A new picture (a blank's too) lands where it arrived: the drop hint gives way to the read-out in one beat, so the
  canvas no longer grows under a picture still landing.
- A double-click on the picture or its margin fits as the Fit button does: eased, and at once only under motion None.
- Under vice: the toolbar captions no longer lose their ends after a partial repaint; the fit selector's and the
  menus' glyphs are the pink; the pointer readout wears the Image Size's heavy money green; the points and lines
  tables' scrollbar stands outside the table below its header; an error card's "configure provider" is a plain blue
  tile with white words and the retry a compact one; resizer grips stay unseen until hovered or dragged, then pink;
  a message's "⋯" sits wholly inside the transcript, clear of the rim, its dots in your accent's colour; a hovered
  checkbox keeps its fill and dark tick and gains a soft ring; the running draw toggle and every hovered or chosen
  tile say their word in the pink (your accent's), and the draw toggle's word never flashes black as it swaps.
- Under interface motion None no zoom glides: entering fullscreen keeps your zoom at once, as Fit already did.
- The canvas hover tip is the browser's table in every skin: Coordinate, X and Y for a point (Pixel, Page and To edge
  rows), the point number, Pixel and Page for a line, Start and End with "Hold Shift for all N points" past two, in
  each skin's tooltip colours, rim and corners (vice's black header with pink words and grid, retrowave's neon tube).
- A skin change floods in the motion it lands on, not the one it leaves: into retrowave or vice the Neon light, into
  webcore nothing, into aqua its slide, and off your own motion.
- The points panel's show/hide chevron is the browser's 28px square with a 16px chevron in every skin, centred in
  both directions; under vice it sits centred on the tile, no longer low and oversized.
- The canvas context menu is as wide as its widest row and no wider, its keys 8px after their label in every skin;
  under vice it is the browser's: 33px rows, 13.5px lower-case type and keys on the label's baseline, separators
  that are only a gap, and Show Points and Show Lines in the vice check box, filled pink with a dark tick.
- After a skin change the chat's header buttons, its composer buttons and the selected line's swatches keep their own
  size: leaving webcore or aqua no longer shrinks the dock buttons into small round tiles, the docked chat narrows
  to its own 260px again after vice, and the swatches keep their 26px height.
- The Keyboard Shortcuts dialog's Reset All is off while every shortcut is its default, and wakes on the first
  rebind; under vice it wears the dead tile.
- A toolbar button that opened a dialog is at rest once Escape closes it with the pointer inside the dialog, instead
  of keeping its hover look.
- The console's block caret now shows under every skin but the original, whole at the field's left edge and in an
  empty field too, a solid cell with the letter under it in the ground's colour.
- Under Neon, the Incognito badge's light frames the whole badge a few pixels out, instead of outlining its
  narrower sliding slot across the text.
- Moving the docked chat to another edge under Sliding or Neon slides the room: the edge it leaves closes as the
  new one opens, while its picture pours across, instead of the canvas snapping to its new size.
- Floating a docked chat under a particle motion slides its room back instead of snapping, even when the dust
  cannot form.
- A question's confirm button never shows Cancel's ✕: Close project now reads ✓ Close beside ✕ Cancel.
- Under webcore, aqua and retrowave the Projects window marks the project open here, as the browser does: a black
  frame with dotted focus, the accent in a focus ring, a thicker full-lit tube.
- Opening and closing a dialog no longer repaints the whole window under its dimmed backdrop on every frame of the
  flight (a stylesheet quietly undid the backdrop's opaque flag), Neon's glow is laid over the window more cheaply,
  and the retrowave skin no longer blends the clear middles of its lights, so window flights and theme and accent
  swaps under Neon and the retrowave skin keep pace with the display.
- Crop flies from and back to its own button when nothing else named one (it fell from the window's top edge), its
  size fields' numbers are centred and its box and handles wear the browser's --accent-2.
- The "?" hint comes and goes in the selected motion, the name sliding aside rather than jumping.
- The points panel folds and opens as its card in every motion mode, never the column below it; its reopen
  arrow sits beside the canvas inside retrowave's page inset, lit in the neon.
- Folding or unfolding the controls no longer jumps the retrowave box at the end of the slide.
- A chat card's retry sits clear of the Configure button above it, its gear is drawn whole (a box narrower than
  the glyph and its slack had squeezed it) 8px from 14px words as in the browser, a hidden "…" leaves no dark
  square behind, and under retrowave the "…" shows its three dots rather than a dash.
- Retrowave: the project name and the size readout are in the ink, not the muted grey.
- Moving off the project name before its buttons finished tracing in under Neon no longer leaves them showing.
- Retrowave: the table header reads in the ink on the day face (it was white on pale), the chat header's glyphs are
  neon, and the "…" dots of a menu button are lit tubes like every glyph.
- The console's title is in its own monospace face and its prompt shows the `/help` hint, as the browser's do; under
  retrowave its caret is a block once something is typed.
- A window's Close shows the hand under the pointer; under retrowave it burns as any hovered control does.
- Retrowave: the name's buttons, the chat cards' Configure, retry and "…" wear neon glyphs, the retry's centred; the
  "?" hint is a lit pill; an active control (the open chat, a toggle) burns with a ring and two lights; the controls
  box is lit from the top; and folded to its header the box sits evenly round it.
- Retrowave: every glyph mimes its action on hover as the browser's do (it stood still), each part moving in all
  three of its neon layers; the chat's header buttons light as tiles on hover rather than going black, and its
  title glows and flickers with its lamp, its current placement is lit as an active tile, and
  the project name's buttons are tiles whenever shown, tracing their rim in and out under Neon.
- The Servers window's empty list reads in the muted text as the browser's does, and a focused Close stays a pill.
- The Pairing window shows no status row while nothing is paired, its Host tab wears the server glyph and its
  Select all / Clear all keeps its tick, as the browser's do.
- Colours are colour-managed as in the browser: on a wide-gamut Mac screen every window showed its colours raw,
  more saturated than meant, and the retrowave violet read pink beside the browser's.
- A dialog closing with motion on no longer blinks away and back before its closing flight plays.
- The page-fit selector shows its glyph and the mode's name as the browser's does (the glyph alone when a narrow
  window squeezes it), in the toolbar's icon colour, its list rows with the browser's 20px glyphs; it showed an
  empty box.
- Retrowave, as in the browser: the hovered mark eases up over 0.2s into a white-cored neon glow, growing, its frame
  brightening, and eases back down when the pointer leaves, its grid kept inside the tile; the Controls pill is round with neon words; tabs are full-size neon tubes 8px apart over their
  rule, their light no longer cut square at the strip's edge and no glass sweep over them; a hovered keyword chip
  and a hovered list row burn as neon tubes; scrollbars are neon tubes over a deep track; every menu, a compact one included, is a
  neon window whose lit row is a tube; the chat sits on the neon panel with its suggestions as neon tiles, its
  bubbles glowing in their edge's light, its glyphs neon and an idle send a dead tile;
  the toolbar's section titles glow as a window's headings do; the accent picker's rows are menu rows; the console
  is a CRT well of phosphor words; every base colour the browser's skin re-points (row labels included) is the same; a dialog glows past its edge over the dimmed window.
- The formula fields no longer open over the right half of the f(x,y) button, nor squeeze it while they slide, in
  any motion mode.
- Holding or releasing Alt over a chat attachment's image preview now plays its entrance again at the new size
  under every interface animation (dust, Neon, Sliding, Transition), as the project list's preview already did.
- Hovering a picture in the assistant chat opens its larger preview again: it is sized from the screen, a quarter
  of its width and a fifth of its height (doubled with Alt), never past the picture's own size, as the browser's is,
  instead of a 220px card that declined to open over the transcript's own thumbnails. The pictures of a question's
  options open it too.
- The points table and the Lines tab list newest first: the point or line just added heads its list and the first
  one ends it, a long list staying as quick to fill and scroll as before.
- Below 960px the points panel's header chevron opens it again once folded under the canvas (a panel hidden on a
  wide window came back folded, and the chevron could only fold it), the folded header spans the window instead of
  shrinking to its tabs, and it opens at its rows' height rather than a single row. Its fold plays the motion mode:
  the list's picture leaves into the chevron and comes back out of it as grains, a pour or neon light.
- A reopened project whose saved zoom was the fit, or a fit saved under another toolbar (unscrolled and a little past
  today's fit), opens as the fit, so it takes the room the toolbar leaves once it settles, as in the browser.
- A new picture is fitted to the room the toolbar leaves once its controls have slid open, and the toolbar row is held
  at that height from the start, so the picture lands where it stays instead of being pushed down a row and hanging
  past the frame as the image actions wrap the toolbar (browser twin).
- Under the Aqua and Webcore skins the "＋ Blank image" card arrives in the motion mode as everywhere else, where it
  only faded in (Aqua) or simply appeared (Webcore).
- Neon motion's lights stay readable over the face: a black accent is lifted on the dark face and a white one deepened
  on the light face, and a hueless accent's beams alternate with ice blue and lilac, as in the browser.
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
