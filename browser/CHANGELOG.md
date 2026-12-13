# Changelog — Stencil browser app

The version here is the app's own; the release of Stencil as a whole it shipped in, and
every other app's version at that release, are in the [repository changelog](../CHANGELOG.md).

## [1.1.0]

Shipped in Stencil 1.1.0. Co-editing with another Stencil directly, with no server.

### Added

- On a touchscreen a double tap on a point or a line shows its coordinate tooltip, the one a mouse gets by hovering,
  and selects nothing; it stands centred above the finger, below it near the top of the screen, stays after the
  finger lifts and goes at the next touch. A single tap on one selects it once the double-tap window has passed, and
  a double tap while drawing still ends the line with no tooltip.
- On a phone the selected-line bar opening or closing above the canvas plays where it stands: the page used to chase
  the canvas as the bar's space opened, scrolling the bar out of view from under its own cloud. The canvas now eases
  down under the bar and back; a bar that would stand wholly out of view just appears.
- On a phone or tablet the Controls & shortcuts, description, keywords and script windows, the chat and a dropdown's
  search open without the caret in their field, so no soft keyboard pops up over them, as every other window already
  did; with a mouse and keys they still open ready to type into.
- Clicking the picture no longer rings the canvas in a focus outline under the webcore, aqua, retrowave, vice, destiny,
  creed and playstencil skins: their focus ring outranked the canvas's own "no ring" rule.
- Under Transition motion the context menu grows out of the click every time: a submenu row the growing menu slid under
  a still pointer opened its flyout at once and cut the grow short, so the menu often just appeared. That row now
  opens its flyout once the menu has grown, if the pointer is still on it.
- Under Transition motion folding the points panel plays out: the table and its tabs used to vanish the moment the fold
  began, leaving an empty card to slide. The whole card, table and all, now slides right into the rail,
  and opening slides it back out the same way rather than growing an empty card that the table appeared in afterwards.
- FeelStencil with a white, black or other pale or dark accent of the user's own: the type and pictograms on the tiles
  turn dark on a pick white type cannot be read on (white, pale yellow, lime) and stay white on the rest, the f(x,y)
  switch follows them rather than the page's muted ink, the header mark's S turns dark where it would melt into the
  silver orb, and a menu row under the pointer keeps a hairline edge on a menu of its own colour.
- FeelStencil: on a menu row under the pointer the shortcut keys keep their green face and stand off the row in a dark
  shadow rim, and a ticked box wears a white rim: in the row's own green both had melted into it.
- A right-click on the header logo closes its open colour menu: it used to grow the menu again over itself.
- The assistant's suggestion chips in the context menu's Assistant flyout read in the same type as in the chat panel
  under the vice, destiny, creed and playstencil skins: the menu's own ink had reached into them.
- The zoom-to-rect and rectangle-draw marquee is drawn in the accent (PlayStencil in white, FeelStencil in its tile
  green): it was a fixed violet whatever the colour.
- *Delete project file* has a glyph of its own, the project's stack with a small bin at its corner, in every skin and
  in its confirm: it shared the plain bin with removing a project. Hovered, the bin's lid lifts and the stack's top
  sheet slides towards it.
- An eighth secret skin, FeelStencil, after a game console's tile dashboard: type `feelstencil`, or hold the header mark
  on Grass with Transition motion, Transition line drawing and the light face. It turns the face light, the
  accent Grass, and the motion and the line drawing to Transition. The page is a grey studio, a dark ceiling over a
  bright horizon band, its floor light breathing slowly and a soft sweep of light drifting across (still under reduced
  motion); the dark face is a charcoal room round a soft floor spotlight. The toolbar, canvas and points panel are
  square frosted sheets, light in dark type on the light face and charcoal in white on the dark one. Every button is a
  flat square tile in the accent's green, lit at its top left, with white type and a white pictogram; under the pointer
  it grows a little in a white rim over a drop shadow, and the chosen one is the brighter tile in that rim. Section
  titles and tabs are thin lower-case pivots, menus light up the row under the pointer as a green tile, sliders are a
  grey groove with a square white knob, and checks are green tiles. A dozen glyphs are redrawn as flat solid
  pictograms (shortcuts a cog, the picture a disc, the network a globe, a pin a pushpin, chat a speech bubble, play,
  pause, stop, folder, moon, sun, bin and lock). The header mark and favicon are a silver orb with the app's S of
  points in the tile green. On an empty canvas it paints the grey studio with a row of pivots and green tiles round a
  charcoal panel holding the orb, STENCIL over LIVE in white and a caption. Also `stencil.EasterEggs.feelStencil()` / `feelStencilMode`; the extension and the desktop wear it too.
- A seventh secret skin, PlayStencil, after a game console's cross-media-bar menu: type `playstencil`, or hold the header
  mark on Blue (or a custom White) with Transition motion, Transition line drawing and the light face. It turns the face light,
  the accent Blue, and the motion and the line drawing to Transition. The page
  is a wash in the accent's own colour, bright at the top right and deepening to the foot (Blue blue, Crimson red,
  Violet purple, Gray slate, a black pick night), with a ribbon of thin crossing strands flowing slowly across it and
  sparkles twinkling along it (still under no motion, never widening the page); the dark face is the same wash near
  black with a silver ribbon. White or any near-white grounds the light face silver-white, with every word, glyph,
  rule and the ribbon in grey, and the dark face a charcoal grey with a white ribbon. The toolbar, canvas, points panel and
  every window are faint white glass in a thin white rule with round corners, every word and glyph white with a soft
  shadow; buttons glass pills that brighten and glow under the pointer and light up white when chosen; the toolbar's
  icon buttons bare glyphs that swell and glow under the pointer and sit in a white halo when chosen; menus the options
  panel, the row under the pointer a white wash fading right; tooltips and notices a rounded glass box; sliders a thin
  white line with a glowing bead. Every glyph is bold white, lit top to foot, a dozen redrawn solid (shortcuts a solid
  cog, the picture a camera, the network a globe, chat a speech bubble, play, pause, stop, folder, moon, sun, bin
  and lock). The header mark and favicon are the app's S of points in white over two wave strands on a tile in the
  ground (grey on a pale one), swelling and glowing under the pointer. On an empty canvas it paints the blue wash with the ribbon and
  PLAY STENCIL in white. Also `stencil.EasterEggs.playStencil()` / `playStencilMode`; the extension and the desktop wear it too.
- A sixth secret skin, creed: type `stencilcreed`, or hold the header mark on Blue with Water motion, Particles
  line drawing and the light face. It turns the face light, the accent Blue, the motion to Water and the line drawing
  to Particles, and dresses the page as a misty sea of light: a teal ground (Blue's hue turned to teal, any other
  accent its own: an Orange pick makes an orange sea, motes included, and Gray stays grey) under fog drifting sideways, a simulated sea of thousands of glowing motes
  flowing towards you over slow swells and piling into a bright, rolling ridge on the horizon, and big soft motes rising over everything, near and far,
  swaying as they go (all still under no motion, and never widening the page); the toolbar, canvas,
  points panel and every window dark glass in a thin gold frame; section and window titles in light spaced
  capitals, every other word in its own case, centred on its glyph; every button a key prompt, a dark cap in a bevelled gold rim with its glyph crisp white, brightening in a
  gold glow under the pointer (the toolbar's icon buttons instead round HUD rings, a dark lens in a cream ring with a bold
  cream glyph, flaring white-gold under the pointer and filling with gold when chosen; a disabled control all grey, no gold or white), and a chosen one, like a selected row
  or tab, a gold bar flaring at its head; shortcut keys gold-rimmed key boxes; sliders a thin track with a short
  bright bar; the scrollbar a thin pale line; the header mark and favicon a glowing gold crest, a blade-tipped S cradled
  by two curved blades over the horizon on a teal tile, glowing gold under the pointer; a hovered icon turns gold. On an empty canvas it paints a teal sky over a sea of glowing motes on a
  plane running to a bright, gently wavy horizon, haze and out-of-focus motes above it, STENCIL over it in gold. The dark face is
  the same sea by night. Also `stencil.EasterEggs.stencilCreed()` / `stencilCreedMode`; the extension and the desktop wear it too.
- A fifth secret skin, destiny: type `lookofdestiny`, or hold the header mark on Crimson with Fire motion,
  Particles line drawing and the dark face. It turns the face dark, the accent Crimson, the motion to Fire and the
  line drawing to Particles, and dresses the page as a dark-fantasy skill tree with the accent as its main colour:
  smoke drifting slowly left to right behind everything (still under no motion) and a vignette; the toolbar, canvas, points panel and
  every window panels sunk in the accent in its rule with pale corner ticks; headings and section labels condensed
  capitals in its glow, a window's title in capitals over its bar fading right; every button a square slot with the accent pooled
  in its middle, hotter under the pointer and burning brightest in a pale frame with a glow when chosen, a disabled
  one an unlit dark slot; every glyph redrawn as a sharp silver emblem of blades, diamonds and crescents in a heavy
  dark outline (a cross for close, a quill in an inkwell for edit, a cat's-eye slit for view), pewter when disabled,
  keeping each glyph's hover motion; a hovered menu or list row the accent's fading bar, a chosen one the same bar in
  a pale frame; sliders a dark track with a short pale bar; check boxes small slots lit when ticked; the header mark
  and favicon a glowing orb with an angular S rune in a silver diamond, breathing its glow under the pointer. On an
  empty canvas it paints the alchemical fire triangle, a heavy glowing band in a dark rim with embers spiralling inside
  it, in a fire halo and a swirling burst of glowing embers running from gold at its eye through crimson to plum,
  STENCIL over it in red. On the light face it is the same tree by day: pale panels, dark words and
  grey smoke on a neutral ground, the slots still burning; any accent keeps its own chroma, so Gray stays grey. Also `stencil.EasterEggs.lookOfDestiny()` / `lookOfDestinyMode`; the extension and the desktop wear it too.
- A fourth secret skin, vice: type `bewisenovice`, or hold the header mark on Pink with Neon motion, Neon line
  drawing and the dark face. It turns the face dark and the motion and line drawing to Neon, and dresses the page as
  an 80s pause menu: the toolbar, canvas and points panel are speckled grey cards with oblique tops and feet on a dark
  ground, and every window has a black rim oblique on all four sides; headings and section labels are heavy pink
  lower case with a dark drop, a window's title over a dark ghost of itself; buttons and selectors are rounded blue
  map-legend tiles with heavy white glyphs on a black rim that turn pink under the pointer; every menu and drop-down
  is the map legend's slate panel in bold white type, its row under the pointer — like the chosen tab, row or
  button — a slanted green bar with pink words; the image size reads out as HUD money green and the zoom as the
  HUD clock's sky blue in a black field; Start is a blue tile like its row, and a dead toggle (incognito before a
  picture) a dark tile like any disabled one; the header mark and favicon are a handwritten pink S over a speckled card, tipping under
  the pointer; the toolbar is the pause menu's trapezoid (its top dropping to the right, its foot rising to the right,
  its sides leaning out toward the foot), the points panel and every window the same with its top dropping to the left,
  each padded so the slant lies outside what it holds; the canvas is a plain card in a black rim, so a picture's
  straight edge never meets a slant, and incognito turns that rim into pink dashes; the chat header's buttons are
  wider, so the slanted bar keeps their whole glyph; a hovered control or tab is the
  pause menu's slanted green bar with pink words, a chosen one the same bar edged in pink along the slant, a hovered row the legend slate; a menu's check box is the toolbar's filled pink one; a disabled control is a dimmed blue plate, never see-through, as tall as a live one with its glyph's black rim; windows, menus and
  pop-ups wear a heavier black rim; a hovered dropdown no longer widens the settings list into a sideways scroll; no hairline of the card shows along the toolbar's or the panel's edge; the picture wears a thin black rim, so one the card's own colour keeps its edge; a list's chosen row is the green bar in a pink rim, the hovered one the bar alone; a window's scrolled list ends on a black rule over its footer; fields are the legend's slate, not black holes, and section titles read larger; a menu row's slanted bar no longer
  trims the row under the pointer, so a submenu stays open on the way to it; a searchable list's search row is the
  list's slate, not a black band; shortcut keys are bare heavy glyphs on a hard drop, pink keys and white joiners, as a pause
  menu prints them, the size of their sentence and on its line; toasts and tooltips are the game's help box, a sheer black band of plain
  pale type with the glyph in pink; keywords are legend tiles in a slate well, each × a pink glyph; the toolbar's section rules are thicker; nothing shimmers under the pointer, a hovered tile only turns to the green bar; a menu's group titles are a shade darker than its rows; the console is the
  game's opening boot screen, pale type, in its own case, on a blue screen in a wide violet border; a table's eye and bin tiles fit their cells; its pink follows the accent. On an empty canvas it opens a city map (`common/samples/vice/map.jpg`, padded to
  the A3 page so the default fit keeps it whole) with STENCIL over its sea in pink. Also
  `stencil.EasterEggs.beWiseNovice()` / `beWiseNoviceMode`; the extension and the desktop wear it too.
- Under retrowave, incognito turns the canvas frame's own neon tube dashed, so it no longer melts into the frame
  and draws nothing over the picture.
- The webcore word also turns the face light, as retrowave's turns it dark; off gives your own face back.
- A third secret skin, retrowave: type `retrowave`, or hold the header mark on Violet with Neon motion,
  Neon line drawing and the dark face. It turns the face dark and the motion and line drawing to Neon, and
  wears its own art: a header mark and favicon with an orange laser S letter over a violet night and a pink grid floor, lit only
  under the pointer in the accent's neon, where the tile steps up a little and its frame burns as a glowing tube, every glyph redrawn as a neon tube in one style lit in its
  control's colour, buttons as outlined neon tiles, and the toolbar, canvas, points panel and status lines framed
  in glowing tubes, all lit from the one accent, preset or custom (white burns as a white tube, black as silver, each
  with ice-blue and lilac companions) (a dragged picker repaints a few times a second, never per
  pointer move), so any colour re-lights the whole page; its frames, controls, glyphs, selectors, windows
  and titles, fields, rows, menus, tips and the card flicker at random like a failing lamp, easing down and swelling past their glow, a new one about every second and only what is in sight (the canvas,
  toolbar and open windows often among them; while a window blurs the page, only it and its contents), like an old neon tube,
  on a night face and a day one; every window, menu and tip is framed in neon and whatever the pointer is over
  burns brighter. It puts its own picture on the canvas with STENCIL over it in neon letters — a violet-to-cyan slit sun,
  a low-poly wireframe ridge along the horizon, side hills with neon palms and a magenta grid floor — when the canvas
  is empty, as the other secrets do; a picture already open is left as it is. Also `stencil.EasterEggs.retrowave()` /
  `retrowaveMode`. Tabs stay tabs (each lit in neon, the chosen one in a rounded neon tube, only an unusable one faded), menu rows (glowing under the pointer) and
  fold headers wear no frame, the console is a scanlined screen with a bare prompt line and a block cursor. Under Neon
  motion a keyword chip shines in, its glow
  then fading to rest, and blinks out like a dying tube when removed. Off gives back the look it replaced.
- Neon motion has its own show and hide for the project name's buttons, the formula inputs and the empty canvas's
  "＋ Blank image" card (which arrives only when a picture is removed): their rim is traced in light while they
  wipe in, and flickers out as they go.
- Page fit in the toolbar's Edit section, after the filter, with an anchor picker in place of the
  crop button for the place modes; each mode and anchor has its own animated glyph. A picture
  opens cut to the page only under crop: every other fit keeps all of it, and switching re-frames
  a crop still at that default, the lines staying on the picture. Also
  `stencil.pageFit` / `stencil.pageAnchor` on the console facade, `/fit` in the console, `@fit` /
  `@page-fit` / `@page-anchor` in scripts and the assistant's `pageFit` op.
- A viewer guest changes nothing on the host's project by any way in: beyond the greyed controls, a context
  menu, a layout or picture pasted or dropped onto it, a script and the console all refuse with the same
  view-only reason, instead of editing locally and failing to save.
- A long transfer no longer holds a pairing up: an edit, a list or a ping goes out in turn with it rather
  than after it. A guest told to leave, or turned away, now hears why instead of a dropped connection.
- Pictures in a shared assistant chat: a guest's attached pictures go with its message and the host's
  assistant sees them as that message's attachments; every guest sees each message's pictures and each
  answer's results as the host does. A picture the host no longer holds shows as an empty place saying so.
  While the host shares, nothing of the shared chat is saved with its project, nor after it stops.
- A guest's message to a shared assistant chat edits the shared picture and nothing else: crop, rotate,
  filter, layout, formula, page, undo, redo. An answer that would open a file, a URL or a project, save,
  connect or change a setting of the host's is refused whole and says so; it changes nothing while the host's
  editor shows a project it does not share, and a guest's words never count as the host's own. A few
  messages may wait at once; what still waits when sharing stops is dropped.
- *Share the assistant chat* in the Pairing window, after *Guests follow my editor* (off by default): one
  chat for the host and every guest, the host's assistant answering everyone. Each guest's own chat leaves and
  the host's arrives as the motion mode moves any message, its messages name their sender, and stopping (or the
  pairing ending) brings the guest's own chat back, never saved over. A viewer may ask; the answer changes
  nothing and says so. `stencil.pair.shareChat` turns it on or off from the console (contracts/pair §6c).
  While the host shares, a guest's assistant is the host's: its status dot turns green once the host's
  assistant answers, its tooltip says whose assistant it is, and the guest's own assistant settings stay
  greyed — from the menu, the shortcut and `stencil.llm` / `stencil.openWindow` alike — until the host stops.
- On a touch screen, where no hover shows the status dot's tooltip, the chat's "…" menu opens with the same
  facts in one line: which assistant answers and whether it is connected, and while a paired host shares,
  that its settings are the host's.
- A viewer guest's own assistant changes nothing on the host's project and says why, rather than editing a
  picture the host would refuse.
- The Pairing window's Disconnect comes and goes on the motion mode in force: its cloud forms or crumbles,
  Sliding pours it through the window's right edge, Transition slides it from there. Hidden, it takes no room:
  in a phone-wide window it no longer leaves an empty line under the status.
- On a phone or tablet, a window that dims the page holds the page still behind it: scrolling no longer slides the
  window up or uncovers a strip of page without the dimming and blur.
- A swipe over the empty canvas scrolls the page on a touch screen (a phone, a tablet, a touch laptop): with no
  picture loaded the canvas has no gesture of its own to keep. With a picture, pan and pinch stay the canvas's.
- A window's footer hint starts at its lowercase letters' top: wrapped over its buttons (the Projects mini
  popup), the space above it now matches the space under the buttons.
- The Pairing icon's hover plays 1.5x faster: its nodes swell in 400ms and its arrows draw in 600ms, the
  second 167ms after the first.
- A window's opening cloud of particles is cut to the window as it now stands: a mini popup whose content
  settled shorter while it formed no longer gathers motes over the page under it.
- A connected guest's row comes and goes on the motion mode in force, and when the last guests go (a removal
  or the host's Disconnect) their rows leave before the Connected guests section folds away.
- Copy works on a page with no clipboard API (http on a network address, Linux and other devices on the LAN)
  through the browser's older copy command, from a hidden field, so nothing on show is selected.
- A host's drawing reaches its guests as lines on the picture they hold: a shared project names its original
  by hash, so a guest never reloads the picture and its appear animation never replays on an edit.
- A picture's Sliding arrival flies under an open window and its dimmed backdrop, not over them.
- A host whose page closes ends the pairing first, so its guests hear it at once; a guest's toast for a host
  that ended the session says so, and the host's shared projects close in the guest's editor.
- Pairing works from a page served over plain http on a network address (another device on the LAN):
  such a page has no `crypto.subtle`, and joining failed on the verification code's hash; the app now
  hashes without it there. Where the page may not use the clipboard, it says to copy the answer by hand.
- A pairing code's box never selects itself (on focus, a click or a refused copy): it is selected only by
  the user's own drag; Copy takes the code whole.
- The Pairing window keeps nothing once closed, as Open Image does: an invite still waiting is withdrawn,
  a join still waiting on its host is called off, and the next opening starts on the role's own tab with
  every section folded and New invite ready. Disconnect wears a cross, host or guest: it ends the link
  and deletes nothing. An invite card arriving at the bottom of a full window no longer flies over its footer.
- The Pairing window's Viewer / Editor choices you have not picked yourself (each tab of this browser,
  each waiting invite card) take Visuals & settings' "New guests join as" from the first frame it opens,
  and follow it as it changes while the window is open; one you picked stays.
- Visuals & settings has a Pairing section: "New guests join as" Viewer (the default) or Editor, the
  start every invite card, tab invite and the console's `pair.invite()` / `pair.inviteTab()` take. An
  invite card no longer starts at Editor. Section titles in every window are bolder and in the theme's
  strongest ink (white on dark, black on light), the rows' labels a step softer under them.
- In the Host tab a connected guest's connection, Viewer / Editor, code and trash line up at the right
  edge whatever its name, the code beside its access; a guest's row arriving no longer draws its
  particles over the section below while its slot opens.
- A field's hover shimmer sweeps across every field again: on the pairing answer code it sat frozen in
  the middle of the box, and the Controls & shortcuts search had none.
- A tooltip's bullets no longer jump closer to their words as the tooltip finishes appearing: the
  picture its motion flies now lays the bullet out exactly as the tooltip does.
- A Paste button beside Join takes the host's invite code from the clipboard, and one beside Let in on
  each invite card takes the guest's answer; an empty or unreadable clipboard says why. With guests in,
  the Pairing window's status reads just "Hosting": the list below names and counts them.
- The console's `stencil.pair.remove(id)` disconnects one guest of `pair.peers` as the Host tab's trash
  button does: that guest is told the host removed it, and the pairing and the other guests go on.
- Pairing says what happens in toasts, with the Pairing window shut too: a guest is told it joined and
  whether as a viewer or an editor, each time the host changes that, and why a join failed or a link
  dropped; a host is told each guest coming (with its access and code), being made a viewer or an
  editor, and leaving. A tab joined from another tab's invite now says so, and its failure too.
- A host is told when a guest removes a shared project's video, saved chat or variant — no event tells the
  other guests, as the server tells none. A project a guest created gives its place under
  `caps.maxGuestProjects` back once the host stops sharing it.
- A new guest is a viewer unless the host chooses Editor: invite cards, this browser's other tabs and the
  console's `pair.invite()` / `pair.inviteTab()` all start at Viewer (contracts/pair §6b). Each tab in "Tabs in
  this browser" has its own Viewer / Editor before its Invite, kept while the list refreshes.
- The Pairing window (`Ctrl+Alt+P`): host the open project or any ticked ones, invite another
  tab of this browser in one click, or several guests at once by an invite code each and the
  answer code they send back (up to eight guests and open invites); each guest's six-digit
  verification code shows beside its name, matching the one that guest sees. An invite whose
  guest never connects, or that goes ten minutes unanswered, offers a fresh invite for the same
  guest. An optional STUN address (`stun:host[:port]`, checked as it is entered) reaches past
  this network, and a TURN relay (`turn:host[:port]`, its username and password held for this tab's
  session only, never saved and never in a code) carries the pairing where nothing direct gets
  through.
- Both pairing icons and the Console icon open their windows as the other toolbar icons do: a
  click for the full window, a double-click or right-click for the compact one beside the icon.
  Invite cards, the status band and the rows that come and go form and leave on the chosen
  animation style.
- The Keyboard Shortcuts and Controls Info lists end with an about row that scrolls with them:
  the app's version, the DichES ecosystem Stencil belongs to, and a *source code* link with a
  button that copies it.
- Guests follow the host's editor, on by default ("Guests follow my editor" in the Pairing
  window): what the host opens or creates is shared and opens on every guest, and a host that
  clears its editor clears theirs. A guest that joins with work of its own open is asked first.
- The Pairing window's Host tab opens with "Guests follow my editor"; more than five projects to
  share fold under a header that counts the ticked ones. An invite card copies with *Copy invite
  code*, its buttons dropping to icons only when the window is too narrow, and an invite to
  another tab can be withdrawn while it waits, closing that tab's prompt; a join waiting on the
  host has a Cancel too. Tabs of this browser are named by the picture they show, not the device,
  and a code to send back is a read-only box that selects whole on a click. *Select all* / *Clear
  all* ticks or unticks every project to share.
- A host's connected guests fold under their own header in the Host tab, each a Connections-style
  row with its verification code and a trash button that disconnects that guest alone ("the host
  removed you"); the others stay. Hovering a code says what it is: the same six digits the other
  side shows, different ones meaning someone sits between. The folds slide open and shut without
  particles. One pairing at a time: a host's Join tab and a guest's Host and Advanced tabs grey
  out with the reason, and a tab already pairing declines another tab's invite unasked.
- What a host does to a shared project reaches its guests whether or not they follow it: a
  recoloured blank, and a deleted project, which clears a guest's editor and its copy. The editor of a host's project wears two thin gold lines round its canvas, where a
  server's wears one; neither shows on an empty editor or once the pairing has ended.
- A guest never replaces or removes the host's picture or video. Its new image, video frame or
  blank asks whether to keep it on the host or on this device, the server pickers name the host,
  and its Projects menus save, move or copy a local project to the host, or make a local copy of
  the host's.
- A guest's Projects window lists each of the host's projects once, outlined by two thin gold
  lines and badged with the host's name; following the host back to a project reopens it instead
  of copying it again. A rename, colour, description or keywords set on either side reaches the
  other.
- *Tabs in this browser* folds under a header that counts the other tabs, folded at first past three; open,
  the list scrolls past about three rows.
- The Pairing window's rows dust within the window, from just under themselves and in 4px motes, and
  *Start hosting* dusts its button alone, where its cloud spanned the window's width and fell below it.
  Under Transition they slide along the list's left edge, as a Projects row does.
- An invite card's *Let in* rests, saying why, until the guest's answer is pasted, as the desktop's does.
- `stencil.pair` in the console API: `host()`, `invite()`, `accept()`, `join()`, `tabs()`,
  `inviteTab()`, `verification`, `leave()`.

### Changed

- The crop orientation reads Landscape / Portrait instead of Album / Portrait, and the console's
  `/crop … album` and the facade's `crop({ album })` are `landscape`.
- A new project — saved, copied, imported or made by the assistant — never expires; it used to expire a week after it
  was saved. An expiry is set from the project's Expiration window, whose Reset now puts back "Keep forever".
- Under the Aqua skin the pairing icon's arrows and the microphone's stand are a light metal in a dark outline, so
  they read on the dark theme's grey tiles.
- The floating chat docks when the window itself overlaps an edge's zone, not only the pointer; over two zones it
  takes the one nearest the pointer, and the highlight is always the edge it lands on.
- Save Project (.stencil) is now Download Project (.stencil) everywhere — the toolbar, its tip and the
  shortcuts list — since it downloads a file; it keeps its disk icon and that icon's motion.
- In fullscreen, the points list that slides in from the right works like the docked one: a point's bin
  and Delete remove it, its numbers edit on a double-click, and the Lines tab's swatches recolour, its names
  rename and its eye and bin act. It keeps its scroll as it refreshes, and a name or number being typed is
  never replaced under the cursor. It starts below the selected-line bar, so its tabs stay in reach.
- The fullscreen selected-line bar forms and leaves on the chosen animation style, from the top edge,
  where it used to snap in and out.
- A new, empty tab opens the Projects window whenever a saved project is open in no other tab,
  not only when it is the sole tab; with every saved project already open somewhere, it stays shut.
- A paired project saves through the same version guard and merge a server project does; a
  pairing is never saved as a server, invited, linked or offered to the assistant. When it ends,
  the host keeps its projects as plain local ones, while a guest's editor clears off the host's
  picture and the projects that only showed the host's go; a project of its own it saved to the
  host, and a copy it made, stay local.
- A blank or a pasted picture laid over an open server project replaces its picture on the
  server too, instead of the editor and the server parting ways; its confirm says that everyone
  sharing the project will see the new image.
- The toolbar's Pairing button is a plain outline until this tab hosts or has joined, then wears the
  accent; its tooltip then says *Set up as a host* or *Connected as a client*, bold and in the projects' gold.
- Light or dark, the motion settings and an easter-egg skin (webcore, aqua) with the look it brings
  (webcore's still motion, aqua's Sliding, each given back when the skin lifts) set in one tab are
  followed by this browser's other tabs, as its accent already was; a pairing carries none of them, so
  a guest on another device keeps its own.
- A connected guest's *tab of this browser* label stays on one line in a narrow window; a long name
  gives way with an ellipsis instead.
- Switching tabs (Ctrl+Tab) in full screen leaves it as the tab goes behind, and the page settles when the
  tab shows again: the frame's glide back into the page lands, the frame and the points panel take the
  window's height, the page is back at its top and the view where it was. Before, the frame stayed pinned far
  down the page, over the drop hint, at a size measured from the full-screen window.
- A paired guest's address bar never names a host's project by its pair address: a host project with no
  name leaves the URL without one instead.
- A guest's *Remove selected* greys while a host's project is ticked, its tooltip saying only the host can
  remove it, where the removal went to the host and failed.
- `stencil.current.remove()` (and a project's `remove()`) on a guest's host project throws "Only the host can
  replace or remove the host's image", where it cleared the guest's stand-in.
- The Pairing window's folds (Projects to share, this browser's other tabs) open twice as fast: the list forms
  out of its cloud, or pours or slides in, at double pace, while folding it shut keeps its pace.
- Clearing the editor with the selected-line bar up plays in turn: the bar leaves and its space shuts first, the
  picture held still meanwhile, then the picture's dust, pour or wipe plays over the settled page, no longer cut
  off or shifted where the space closed under it.
- Removing or closing the open project with a line selected lets the selected-line bar leave in the motion mode
  with its space easing shut, instead of the bar and its space vanishing at once.
- Visual settings rows are one height whether they hold a check box or a field, so their divider lines are
  evenly spaced; the number fields (and the Assistant's text fields) keep the column's 10 px text inset, 13 px
  text and rounded corners instead of a tighter 7 px that put their text against the border.
- The selected-line bar's space eases open and shut with it in every motion mode, so the Image Size line and
  the canvas glide down and back up instead of jumping by the bar's height when a line is selected or let go.
- The selected-line bar comes and goes in every motion mode, from the point its particles use (the bottom
  centre of the Image Size line): Sliding pours it out of that point and back in, Transition grows it from its
  bottom edge over 460 ms, eased in and out so it is seen unfolding, and shrinks it away in 180 ms. Before, only Particles moved it and the other modes popped it.
- A host chooses what each guest may do: **Viewer** (looks at and opens the shared projects) or **Editor**
  (also edits lines, points, colours, the tint and the picture), on an invite card before its Cancel and
  on a connected guest's row before its code, at any time. The host refuses a viewer's every write, so
  nothing a viewer sends changes a project; the guest's editor greys each editing control with "View only
  — the host lets you look, not edit", and its toolbar tip's gold line reads *Connected as a client ·
  viewer* (or *· editor*). `stencil.pair.invite('view')`, `stencil.pair.setAccess(id, 'edit')` and
  `stencil.pair.access` script it.
- A second answer to an invite already answered is refused and no longer drops the guest that invite let
  in; a WebRTC connection that fails gives up at once instead of after the 120-second open wait; and a
  join whose connection never opens ends saying why (*the connection dropped*), where it stayed idle.
- A project a host removes stops being shared: its guests' Projects windows drop it, where it stayed listed
  for every guest (a desktop guest kept the row). The host's bin asks *Clear project* for its own hosted
  project, where it offered to remove a "local copy" kept on the pairing's address as if on a server.
- A host's bin (*Remove current project*) stays live while it hosts; a guest sees it greyed over the host's
  project, its tooltip saying only the host can replace or remove the host's image, where it hid.
- An Alt-drag of a segment that Shift turns into a whole-line move carries the line as it stands: the
  segment already moved goes along, and letting Shift go carries the segment on from where the line went,
  where both snapped back to the shape the drag started from.
- Under a skin, a reset returns to the skin's look: a Visual settings row's double-click, *Reset All* and a
  logo click on a custom colour give webcore's still interface, no line drawing and Gray, and aqua's Sliding
  and Blue, where they gave the app's own Dust, line drawing and Violet.
- Typing *webcore* again to lift the skin gives the accent back without a full-screen dust wipe, as the
  desktop does: the colour returns while the skin's still motion is in force, then your own motion.
- A checkbox's tick forms as the desktop's does: in 213ms and fine 2px motes, its fill coming in as they
  land, where it took 400ms in coarse motes over a box held bare until the fill popped in at the end.
- The Pairing window's folding sections (*Projects to share*, *Connected guests*, *Tabs in this browser*)
  open and shut on the motion mode in force, as a row does: dust, an edge slide or a pour, where they only
  slid their height. Their headers take no focus ring on a click, a list's bottom margin folds with it
  instead of snapping once it has shut, and *Projects to share* dusts its labels' width, not the window's.
- *Guests by code* moves 1.5x quicker, and its empty line forms as the last card's slot starts to fold,
  where under Sliding it waited for the slot to shut: a leave and the line's arrival take about 650ms,
  from about 1.6s.
- The Pairing window's rows and folds fall to dust on the desktop's 760ms clock, as they gather, where a
  fall took 2.1s.
- A guest can recolour a host's blank: only the colour goes, and the host redraws the picture, so no
  picture a guest sent replaces the host's. Before, the guest was refused.
- The Pairing window's codes are one-line fields, as the desktop's; invites and their notes carry no
  guest number; every *Cancel* is red; *Projects to share* and *Connected guests* headers take no
  fill, tint, lift or shimmer under the pointer; *Guests follow my editor* sits centred between the
  tabs and the hairline. Its rows come and go as a Projects row does, leaving a little slower, and
  gather on Open Image's preview clock; under Sliding they pour out of the list's left edge and back
  into it, a Projects row's genie; a leave is the arrival played backwards (poured home with its slot
  held open, then folded), and the empty line forms once it has gone. Enter in the invite code joins, and in a card's answer lets the
  guest in. One invite at a time: *New
  invite* rests, saying why, until the open invite's guest is in or the invite is cancelled.
- The Servers window lists servers only: a pairing's link, on the host or a guest, stays out of it.
- Under Sliding and Transition a toast comes and goes at the free left edge, where Dust's cloud flies:
  Sliding pours it out of that edge and back into it, through a mouth 80% of its height so it eases from
  80% to full size, and Transition slides along it, where both rose from below and dropped away.
- A greyed *Select all* no longer draws its tick on hover: a disabled control's tick holds still.
- A window's hotkey now opens it through the windows table, so a new window needs no extra
  binding.

### Fixed

- In a window too narrow for the points panel beside the canvas, the page no longer jumps a toolbar row about half a
  second after a picture arrives, closing a canvas menu opened in that moment: it followed a toolbar control that
  re-wrapped at the top of the view.
- A skin worn at the last close is on from the page's first frame: the page used to open in the default look and
  then ease into the skin, so the empty canvas's "＋ Blank image" card (and every button) showed white for a moment.
  Under FeelStencil the buttons also opened clear until the skin's script filled their coloured tiles.
- Clear history, in the chat panel and the canvas menu's assistant, asks before it clears the conversation.
- The canvas menu's option rows (Image Filter, Line Style, Tooltip) sweep the glass shimmer under the pointer, as its other rows do.
- The points panel's open and close no longer draw a second card: under Transition the sliding copy is the only card until it lands, and under the particle modes the card stays whole under its dust instead of popping back after, in every skin.
- The script panel in the canvas menu widens to fit a skin's larger keys: its right-hand buttons were cut off.
- The page no longer bounces past its end on a trackpad to bare white under the skin's backdrop.
- Under vice, "Secret activated" shows its gold notice and egg, not the black message band.
- In the top menu editor a section title is set as the top menu's own caption under every skin, not as a button tile.
- FeelStencil: the console's replies and the line you type are white on its charcoal screen; they were near-black on it.
- Destiny: the toolbar's captions beside a control (Color, Thickness, Compare, Points, %) are the section titles' tan on
  either face, section titles are 12px, and on the light face the 𝑓(x,y) key's words are ivory like every other key.
- FeelStencil: the start card reads points, lines, draw, share, settings over Description, Keywords, Links and Crop,
  and the console's rule above the prompt shows on its charcoal screen. Under Transition motion the projects window's
  drag ⋯ grows in place and shrinks back, rather than squeezing through a widening slot.
- The points and lines tables: the cell under the pointer takes its row's wash once more, in every skin.
- A dropdown list opens scrolled to its chosen row (the middle of the list, when it lay out of view), as the desktop's
  do; a long list such as Main theme opened at its top with the chosen colour hidden below.
- Feelstencil: a chosen tile (a toggle on, the primary key) stands in a 3px white frame with a dark glow round it, a
  small one grown a little, as the console's does; the tile under the pointer grows further on a black drop shadow with
  its corner shine. Both used to wear the same thin rim, shadow and grow.
- Feelstencil colour lists: a row grown under the pointer no longer scrolls the list sideways.
- Feelstencil: section titles are the console's pivots, large lower-case words: white to grey on a black shadow on the
  dark face, dark grey on a white lip on the light one. Playstencil's are bolder, larger capitals. Both were small and
  faint.
- Feelstencil: a tile under the pointer or chosen keeps its own colour and takes a white shine in its corner, as the
  console's focused tile does (top-right on a worded tile, clear of its words); it used to turn a paler colour, crimson
  pink and orange yellow. A colour row under the pointer also grows on a shadow.
- Feelstencil: the colour pickers show no colour chips; the row under the pointer, and the chosen one, is a tile of its
  own colour in a light or dark ink to match: it used to be the current accent's tile, the hovered colour only a chip on it.
- Fullscreen hides the pointer read-out under the canvas in every skin: where a skin's canvas lets its ground show
  through (playstencil, feelstencil), the Pixel · Page · To edge line stood behind the picture.
- Under a skin that dresses the page in the accent (playstencil, feelstencil, creed, destiny), clicking the logo floods
  the new colour out from the mark again: the skin's ground used to change at once, under the wipe.
- The playstencil, feelstencil and destiny marks glow in their own light on hover: the breath flashed yellow and orange
  midway. Playstencil's accent swatches sit on a soft drop shadow, the chosen one in a shining white rim, and the
  feelstencil picture's S orb sits midway between the panel's edge and the word.
- Under Sliding and Transition motion the project name's rename, colour and copy buttons slide or grow in and out on
  hover, as the formula inputs do, in every skin: they used to just appear and vanish. The rename's ✓/✗, in the title
  and in a projects row, arrive the same way, and under Neon a row's ✓/✗ are traced in light.
- Folding the controls panel open or shut with a picture on the canvas no longer flashes the canvas's vertical
  scrollbar while the panel moves: the picture refitting a frame behind the shrinking canvas read as a zoom.
- Creed: the chat header's dock and close glyphs are gold, brighter under the pointer.
- Creed and destiny: radio buttons are skinned like their check boxes (creed a gold pearl in a gold rim, destiny an ivory pearl in the lit slot), and the context menu's radio and check rows take the pointer cursor.
- The script window's and the menu's script editor are grey at rest and take the skin's focus only while typed in, as the chat input does: creed gold, aqua the blue halo; no second border on the code inside.
- Stencil Creed opens on the Aqua accent; its sea stays teal, and a Blue pick now seas blue instead of the same teal.
- Vice's console keeps its 640px width, as the desktop's, instead of the 602px of the other windows.
- The console's type is one monospace face at 13px on a 1.45 line height in every skin: an invalid `font` shorthand
  had dropped it, so creed and destiny wrote in their window faces and the prompt sat at 16px. The prompt is a bare
  terminal line under every skin, with no field rim. Creed's command words are gold, destiny's the tan of the image
  read-out, and vice rules a line over its prompt.
- Creed's *Close* is a keycap in the chosen Points tab's 2px pale gold rim, not a capsule, its words white with room
  above and below; hovered, its glyph and words go gold and the rim lights pale and glows.
- A one-key shortcut cap is a square, the same for every key: ⇧ and ⌥ drew wider than P or S.
- Under the None motion mode a hovered glyph holds its rest pose, as under reduce motion and on the desktop: it
  snapped straight into its hover pose.
- Under creed the zoom field, the selection panel's selects, the open-image file button, the About links and a
  projects row focus in the gold frame, not the accent's ring.
- The custom page size reads W width × H height, as on the desktop, and its entry reads *Custom…* (also in the
  open-image crop size).
- The open-image window's two Replace checks stack, as on the desktop: a wide skin set them side by side.
- Under aqua the chosen tab's glyph and a blue button's glyph are white with their words, not ink.
- Under creed a hovered toolbar lens and the points panel's row bin light their glyph gold, not white.
- Under creed the links window's open key wears a gold glyph and its remove key a pale red cross in the gold rim.
- Under creed the console's prompt, the rule above it and its caret are gold whatever the accent.
- The script editor shows its text once, in its syntax colours, under every skin: creed, destiny and vice drew it
  twice in two faces, aqua, webcore and retrowave hid the colours under a white field.
- A greyed *Delete project file* or *Live sync* button's tooltip says what it does, with the reason it is greyed
  below: its title repeated the reason word for word.
- Under creed a points or lines row's bin lights under the pointer as the toolbar's remove does, its glyph white in a
  gold glow, not pale pink.
- The crosshair shows over the image only; the ground round it in the canvas area keeps the arrow.
- Under creed and destiny a menu's Remove row reads pale red at rest and, hovered, takes the menu's own hovered row (creed's gold), not a red wash over white words.
- Under creed a hovered button's words turn gold with its glyph (Start, Line, Rect and every keycap), not white.
- The toolbar's selectors stand one height, a leading glyph (Crop) or none, as the settings rows' do.
- Under creed a context menu's check box shows its tick again: pale at rest, the frame and tick gold only on its
  hovered row; the script editor's frame is the gold field frame, not the accent's blue.
- Under creed and destiny an assistant error's outer rule is the danger red, not the skin's accent bar, and no chat
  bubble has a tail (its faint fill triangle went with the outline).
- Under creed the assistant's send and more keys are round, and a message's "…" is a round lens with a gold glyph.
- Under creed the send reads dead while nothing is typed: grey ring and glyph, no gold rim, even under the pointer.
- Under creed and destiny the chat's jump-to-top / bottom buttons keep their arrow under the pointer: creed's a round
  lens turning gold, destiny's a dark slot with the glow's rim, not a gold fill in the accent's blue ring.
- A docked chat's corner in the window's bottom corner rounds with the window, so the window no longer clips its
  frame square (every skin).
- A disabled control holds its glyph still under the pointer: it still shows its reason, but no longer mimes an act
  it cannot do, and destiny's undo/redo no longer stall half drawn on a greyed key; a greyed incognito or chat toggle
  takes no hover fill either.
- Under destiny Start lights under the pointer with the same lit pool as Line and the selectors, not its dark rest fill.
- Under creed a point's or a line's trash is a small round lens in a cream ring, its glyph pale red, as the toolbar's remove.
- Under destiny the zoom read-out's digits are the same tan as the section titles, not the accent's glow.
- Under destiny the section titles, the image read-out ("No image loaded…"), the drop hint and the shortcut keys are a
  muted tan, as the game's prompt words, a deeper brown on the light face, not a lightened accent (red read pink).
- Under creed a shortcut key's glyph is gold, and a menu's hovered row ripens from dark to gold with a white-gold flare
  at its far end, its words pale gold.
- Under creed and destiny the assistant's message box is focused in the skin's own frame (it was the accent's blue
  ring) and keeps the skin's corners.
- Under destiny a disabled Settings-row toggle (incognito with nothing open) is a squared dead slot in the dead edge, not a rounded box in a pale outline.
- The drop hint and the cursor read-out share one slot under the canvas: the hint with nothing open, the read-out once a picture is, saying when the pointer is off the picture, in the hint's own box in every skin — so the slot no longer grows a pixel and jolts the UI above under retrowave.
- Under retrowave a notice's text reads in the skin's ink (it was near-black on the dark panel), and the drop hint's lamp burns yellow.
- On a short canvas the + Blank image card drops its icon, then hides, never clipped; an empty canvas under retrowave or aqua no longer shows a dot in the middle (the picture's rim round nothing).
- With no picture the zoom box reads 100%, and a zoom wheel or pinch over the empty canvas does nothing (it zoomed the page).
- The console's block caret, in every skin but the original, is drawn whole at the field's left edge and shows in an
  empty field too, the letter under it reprinted in the screen's colour, instead of the browser's own half-moon.
- Under Neon, the Incognito badge's light frames the whole badge a few pixels out, instead of cutting through its
  word and icon as it slid open.
- Floating a docked chat gives its room back smoothly: the canvas and a fitted picture ease into the freed space
  instead of jumping when the motion ends (and the other way when it docks).
- The floating chat opens already showing its latest messages, instead of its first ones and a jump at the end.
- The Projects list no longer drops a few pixels while a project is dragged: the header's "⋯" keeps the header's height
  in every skin.
- A freshly fitted picture no longer shrinks a step the first time the pointer crosses it: the readout line below
  keeps one height in every skin's font (vice's grew it a pixel, which refitted the picture).
- A question's confirm button never shows Cancel's ✕: Close project now reads ✓ Close beside ✕ Cancel.
- A window's dropdowns open at their final width: the Projects filters and the Connect window's list no longer
  widen as the opening animation ends.
- Dragging a project, the header's "⋯" comes and goes with the motion on (Neon's light, Sliding's slide), not in a blink.
- Every secret skin marks the project open here in Projects again: webcore a black frame with the dotted focus
  rectangle, aqua the accent in a focus ring, retrowave a thicker full-lit tube, vice a thick pink rim.
- Hovering a dropdown's control while its list is open no longer nudges the list up a pixel.
- Switching from one secret skin straight to another is one flood out of the logo: the page no longer flashes back to
  your own look in between.
- A fast zoom no longer runs the canvas's scrollbar thumb out past the end of its bar.
- The "?" hint comes and goes in the selected motion, the name sliding aside rather than jumping.
- The "?" hint and the name beside it glide as the controls fold and unfold, its Neon rim fitting the badge; the
  rows land where the flight puts them instead of settling 8px lower after it.
- The points panel folds and opens as its card in every motion mode, never stretched to the column below it.
- Retrowave: the points panel reopens as its card, not a black slab the column's height that then shrank, and
  folded it is its arrow's tile alone.
- Crop flies from and back into its toolbar button; with no opener it fell from the top of the page.
- The "?" hint sits first in the project name's field behind a rule, as on the desktop, not off at its far end.
- Retrowave: the table header reads in the ink on the day face, and the "…" dots are lit tubes like every glyph.
- Retrowave: the controls box is lit from the top, the "?" hint is a lit pill and an active control burns with a ring
  and two lights.
- Retrowave: an empty console prompt shows a bar caret (Chrome drew its block as a half-moon over the hint), a window's
  Close burns as any hovered control does with the hand over it, the chat's × is a tile and its current placement is
  lit as an active one.
- Retrowave: chat bubbles glow in their edge's light, an idle send (nothing typed) reads as a dead tile, and the
  toolbar's section titles glow as a window's headings do.
- Holding or releasing Alt over a project's or a chat attachment's image preview now plays its entrance again at
  the new size under every interface animation: Neon and Sliding pour it out of the thumbnail, Transition grows it,
  the particle styles gather it; only the dust replayed before, and the chat preview replayed nothing. The pictures
  of an assistant's question options now open the same hover preview as every other chat picture.
- The Pairing window's "Projects to share" and "Tabs in this browser" headers wear no focus ring, bevel or fill in any
  skin, focused, hovered or pressed: they read as headers, not buttons.
- The points table and the Lines tab list newest first: the point or line just added heads its list and the first
  one ends it. A new line's points now list as they are drawn, as the desktop's do, instead of the table keeping the
  line it showed before until drawing stopped.
- Below 960px the points panel's fold under the canvas plays the motion mode both ways: the list's picture leaves
  into the chevron and comes back out of it as grains, a pour or neon light. Under particles it only left before,
  and Sliding and Neon played nothing.
- A picture opened at its fit refits when the room changes after it lands: a toolbar row that wrapped a moment after
  load left it hanging past the canvas frame's bottom. A reopened project whose saved zoom was the fit, or a fit saved
  under another toolbar (unscrolled and a little past today's fit), opens as the fit, as a secret skin's picture does.
- The Projects window no longer reflows its rows as it lands: the date line and the badges kept one layout in the
  window's flight and on screen.
- A window's opening flight copies only what shows: hidden panels and the scrollbar rules of boxes that do not scroll
  are left out, so the Settings window's picture is made in a few milliseconds instead of a quarter second.
- A colour taken in the header mark's colour picker paints in place, without the palette's pour.
- A new picture is fitted to the room the toolbar will leave once its controls have slid open, and the toolbar takes
  that height from the first frame, so a picture (opened, pasted, a blank, a reopened project) lands where it stays
  instead of arriving over the bars below the canvas and then shrinking or sliding down. Its flight and a leaving
  picture's ride with it from the box it was measured at, first frame included, and clip to the canvas frame as it is; the "＋ Blank image" card arrives only once
  the toolbar above it has stopped moving, its light following it. A landing picture takes its size at once (the
  canvases ease only a zoom you make), so its flight lands at the shape it keeps. Under an open window the card arrives
  in the page alone, and a control's neon light plays under any window that does not hold it.
- Putting a secret skin on or taking it off (typed, or by holding the header mark) floods over the page out of the mark
  as a theme change does, its accent and theme riding the same flood and the canvas refitted inside it, instead of the
  page jumping to the new look.
- The canvas tooltip's flight no longer wraps its "To edge" row: a window's flight picture keeps text on one line where the
  window does.
- The "＋ Blank image" card waits out of sight while a removed picture leaves, then arrives once in the motion mode
  (gathered, slid up, grown or traced in neon) as the exit ends. It used to show mid-exit, gather twice under particles,
  and arrive without motion under the Aqua and Webcore skins, whose still buttons pinned it.
- Neon motion's lights stay readable over the face: a black accent is lifted toward white on the dark face and a white
  one deepened on the light face, as the dust's tints are, and a hueless accent's beams alternate with ice blue and lilac.
- Under the retrowave and vice skins a drag (the header mark or a toolbar control) lights its targets again — the
  canvas, fields, selectors and tiles it can land on — as every other skin does: retrowave's burn brighter in the
  accent, the one under the pointer in a white core ring; vice's ring pink round the tile's drop. The skins' own
  glows and slanted clip had hidden the ring. In every skin a dropdown the header mark is dragged over glows round its
  rounded face, not its square wrapper, and a checkbox's label glows rounded.
- A selector keeps one width whatever it shows after a skin swaps its font (vice's heavy lowercase is wider): its
  widest-option floor is measured again, so crop and place landscape no longer size it differently. Under vice the
  incognito glasses' lenses shine in the sheen instead of near-black, and the ⋯ buttons' dots take the chosen colour.
- Keyboard Shortcuts' Reset All is off while every shortcut is already its default, as Visuals' is.
- A skin change floods in the motion it lands on: webcore → retrowave or vice now plays the neon sweep, and a
  change into webcore plays none.
- With interface motion set to None, fit to window, the ± zooms and a wheel zoom land at once instead of gliding.
- Under vice a checkbox is the desktop's: a light box filled with the chosen colour and a dark tick when on, its
  hover a ring that never hides the tick: a field's hover rule no longer wiped it, which left a ticked box a plain
  pink square under the pointer and blinked it as the pointer crossed its caption.
- Opened stacked under the canvas, the points list flies in as the list it lands as: it was photographed from the
  folded rail's padding (wider and lower than vice's card), cut at the window's edge, and left behind as the page
  scrolled, so the table jumped as it landed.
- The drop hint under the canvas is for an empty editor: it fades and folds away as a picture opens and back in as the
  last one closes, without moving the canvas, and shows whole or not at all — past two lines it folds away rather
  than wrap down the page, and returns once the page is wide enough again.
- In a window taller than it is wide (a phone held upright) the chat opens docked along the top rather than the left,
  until it is placed by hand that session.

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
