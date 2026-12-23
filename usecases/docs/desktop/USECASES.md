# Desktop app — use cases

The Qt app, scenario by scenario. Build and run it from
[`desktop/README.md`](../../../desktop/README.md). Keyboard shortcuts are written with Ctrl; on a
Mac they use ⌘ instead.

## Open the app

The window has a header with the logo and the project name, the toolbar sections, the canvas
with its **Blank image** card, and the points table. Where the system keeps a menu bar of its own,
as macOS does, the menus sit there; switch off **View ▸ Use System Menu Bar** to keep them in
the window, as in these pictures. Appearance follows the OS;
**View ▸ Dark Theme** (`Ctrl+D`) flips it, and reads **Light Theme** while the dark one is on.

| Light | Dark |
|---|---|
| ![the app, light](img/editor-empty-light.png) | ![the app, dark](img/editor-empty-dark.png) |

## Start from a blank page, a file or a link

**File ▸ Open Image…** (`Ctrl+O`, or the **Blank image** card) has three tabs: **Local file**,
**URL link** and **Blank**. **Blank** takes a fill — **White**, **Black** or any colour from its
swatch — and a **Width** and **Height**, then **Create blank**.

Under **URL link**, paste an `http(s)` address and press **Preview**. **Crop** trims the picture
to the page's shape before it opens, **Incognito** opens it without ever saving it, and **Open
here** or **Open in new window** finishes. Here, a picture of a cat from a link:

![the Open Image dialog previewing a picture from a link](img/open-image-dialog.png)

![the picture open in the editor, whole](img/open-from-url.png)

With a picture already open, the dialog also offers **Replace image**: the new picture takes the
old one's place, and **Keep existing annotations** keeps the lines drawn on it. Before a picture is
open, **View ▸ Incognito** (`Alt+I`) makes the editor incognito as well.

From a shell, `stencil --src <path|url>` opens a picture or a video (`--frame <n>` picks the
frame) and `--layout <path|url>` draws a layout over it once it loads.

## Drop a file on the window

Drag an image or a `.stencil` project over the window and it splits in two: drop on the left
to open it and keep it in your projects, on the right to open it **incognito**, without saving
it. The half under the pointer lights up. An image dropped while a picture is open asks whether
it opens in **This window** or a **New window**.

![an image or project dragged over the save / incognito halves](img/file-dropzones.png)

A `.json` layout gets one zone that draws it over the open picture, and a `.stc` script one that
runs it.

![a .json layout dragged over the window](img/layout-dropzone.png)

## Open a frame from a video

Choose a video instead — off disk or from a link — and the dialog turns into a small player.
Drag the bar under the picture, or type a **Frame** number, to choose the frame the canvas opens:

![a local video, scrubbed to a frame](img/open-video-local.png)

Tick **Crop** and the box is drawn over the player itself, so the frame that lands on the
canvas is the one framed here. The **Landscape** / **Portrait** button flips the orientation; the
sides the box cuts away go dark, and the read-out under the player gives its size:

![a video frame under a portrait crop box, its cut sides darkened and the read-out saying Portrait](img/crop-video.png)

## Draw lines and shapes

**Edit ▸ Start Drawing** (`Alt+A`, or press `~` twice, or **Start** in the **Draw** section)
places a point at each click; the same key stops, and **Edit ▸ New Line** (`Alt+N`) starts the
next line without stopping. Once you stop, a click on a line picks it, and resting the pointer on a
point or a line shows its coordinates.

![a cat's ear clicked in point by point in yellow and its jaw in light green, the ear picked with a click, then a point's and a line's tooltips](img/edit-draw.gif)

The **Line** button beside **Start** switches to **Rect**: drag across the picture to sweep a
rectangle. Back on **Line**, clicking a line's first point again closes it into an area. A
selected rectangle or area gets **Fill** in the selected-line bar — a colour and its opacity,
0 to 255 — and **Unchain**, which opens it back into a line. **Edit ▸ Draw Line** and **Draw
Rectangle** start either one directly.

![a rectangle swept around the cat's eyes and filled, then the right ear clicked round and closed into a filled area](img/draw-shapes.gif)

Selecting a line raises the bar above the canvas, where colour, thickness, point size and style
change for that line only. The **Points** tab lists the selected line's points in pixels and in
page units (cm or in), editable in place.

| Light | Dark |
|---|---|
| ![a selected line, its bar and its points](img/lines-selection-light.png) | ![the same, dark](img/lines-selection-dark.png) |

The **Lines** tab lists every line with its name and colour. A line is `Line 1`, `Line 2`… until
you name it: double-click the name to type one. The eye hides a line from the canvas, dimming
its row, and shows it again.

Click a line's colour swatch to pick a new colour for it, with the canvas following as you drag;
double-click the swatch to give the line the toolbar's line colour back. Double-clicking any other
colour swatch puts it back to its default — the toolbar's line colour to yellow, its point colour
to the line's, the tint to its default, and each colour in **Visuals & Settings** to its own.

Each row also carries the line's thickness, its points' colour and their size. Double-click a
number to type a new one — Enter keeps it, Escape leaves it as it was — and click the round swatch
to pick the points' colour; double-click it to reset them to the toolbar's point colour. None of
these changes which line is selected.

![picking a line's colour from the Lines tab](img/lines-swatch-picker.png)

## Turn a line

With a line selected, hold `Ctrl+Shift` and roll the wheel to turn it about its centre, 3° a notch;
rolling toward you turns it clockwise. Click a point's row in the **Points** tab first and the line
turns about that point instead. Hold `Ctrl+Alt` and it turns about the pointer, wherever on the
picture that is, stopping where a point would leave the picture. `Alt+R` with `←` / `→` does the
first two from the keyboard, `Alt+T` with `←` / `→` the last. One run of turns is one undo step.

![the cat's green jaw line turned about its centre, then about the point picked in the Points tab, then about the pointer resting on its forehead](img/line-turn.gif)

## Drag a value

A colour, a number or a choice can be carried from its control to wherever it should go. While you
drag, every place that can take it glows; hovering one shows the result, on the canvas too, and
moving away puts it back. Only the drop changes anything, an edit as one undo step, and Escape cancels.

Drag a colour swatch onto the picture and every line takes it; onto a row of the **Lines** tab and
only that line does; onto the **Line** or **Point** title and every line's colour, or every
point's, changes. A swatch also drops on another swatch, such as the tint's.

![the toolbar's line colour carried over the picture, previewing every line, and dropped on one row; then a row's colour dropped on the Point title](img/drag-color.gif)

A list lends its value the same way. Drag the closed **Line style** and its value comes along as a
chip; drop it on the picture to give every line that style. Or open the list and drag a row out of
it onto the picture, or onto another list of the same kind.

![the closed Line style carried onto the picture as a chip, then a row dragged out of its open list onto the picture](img/drag-select.gif)

Drag **Points** or **Lines** onto the picture to see it switched while you hover, and drop to
switch it.

![the Points box dragged over the picture, the points showing as it hovers and staying once dropped](img/drag-check.gif)

A thickness or a point size travels too: drag a number from a **Lines** row onto another row's
number, onto a title for every line, or onto the picture. A number from the toolbar's fields does
the same.

![one line's thickness dragged onto the other's row, then the toolbar's thickness dropped on the picture, thinning every line](img/drag-number.gif)

## Filter, crop, flip and rotate

The filter list in the **Edit** section holds **B&W**, **Sepia**, **Invert**, **Contour** and
**Tint**, the swatch beside it sets the tint's colour, and `Alt+B` steps through them
(`Alt+Shift+B` back).

![the filter list](img/filter-menu.png)

**File ▸ Crop Image…** (`Ctrl+Shift+X`) opens a crop box locked to the page's shape: **Landscape** /
**Portrait** flips it, the sides it cuts away go dark, the size fields under it give the box in
pixels, and **Apply Crop** keeps it. The dialog always fits on the screen, and resizing
it re-fits the picture. **File ▸ Flip Horizontally** (`Alt+Shift+H`) mirrors the picture left to
right, and **Rotate Left** (`Alt+R`) and **Rotate Right** (`Alt+Shift+R`) turn it by quarter
turns. The lines and the crop follow both, the zoom and the spot you were looking at stay put,
and **Edit ▸ Undo** (`Ctrl+Z`) and **Redo** (`Ctrl+Shift+Z`) cover all of it.

![the crop dialog flipped to Portrait: the box narrowed round the cat's face, the cut sides darkened, the size read-out saying Portrait](img/crop-dialog.png)

## Compare before and after

**Compare** in the **View** section shows the picture as it was: **Original**, or a split —
**Split ↔** or **Split ↕** — with a divider you drag; **View ▸ Compare** has the same choices.
`Alt+O` steps through them; hold `Alt+Shift+O` to see the original until you let go.

![a split compare: the original on the left, sepia on the right](img/compare-split.png)

## Zoom, pan and page size

The **Zoom** section fits the picture to the window (`Alt+0`), steps out and in (`Alt+↓`,
`Alt+↑`) and takes a percentage. Ctrl+wheel zooms toward the pointer (Shift for bigger steps),
Shift+drag zooms to a rectangle, and Alt+drag on an empty spot, a middle-button drag or the
arrow keys move around.

**Page** sets the page the picture is measured against — an ISO A, B or C size, or **Custom** —
and the units, cm or in, the **Points** tab shows. The crop box and a blank page take the page's
shape. **𝑓(x,y)** turns on formulas that transform those page coordinates.

![the page sizes](img/page-size.png)

**Page fit**, beside the filter in the **Edit** section, says how the picture meets the page.
**Crop** cuts the picture to the page's shape as it opens; **Fit portrait** and **Fit landscape**
keep all of it on a page turned that way; **Place portrait** and **Place landscape** keep it whole
too and set it on the page at an anchor, which the picker that takes the crop button's place
chooses — a corner, the middle of an edge or the centre. The fit is saved with the project, and
`/fit` in the console sets it as well.

![the page fit list open on Place portrait, the anchor picker beside it on Top center](img/page-fit.png)

## The canvas menu

Right-click the picture (or `Shift+F10`) for drawing, view, style and filter rows, **Image /
Layout** — copying, downloading and sharing the image, and its layout as JSON — **Make a Copy**,
and the **Assistant** and **Stencil Script**, which open right beside the menu.
**Transformation** holds the 𝑓(x,y) formulas.

![the canvas menu](img/context-menu.png)

**Make a Copy** copies the open project: the picture alone, the picture with its lines and
layout, or the whole project with its colour, keywords, description and chat.

![the Make a Copy submenu](img/context-menu-copy.png)

**Stencil Script** opens a script editor beside the menu, for a recipe run without leaving the
picture.

![the script editor beside the canvas menu](img/context-menu-script.png)

## Drag a toolbar icon

An icon dragged off the toolbar carries its action to wherever you let go. Let go back on the
icon, or press Escape, and nothing changes.

An icon that opens a dialog — Open Image, Crop, Projects, Servers, the description, keyword and
link dialogs, Open In…, Script, Visuals & Settings, Keyboard Shortcuts and Help — opens it with
its top-left corner where you let go. The chat icon raises the dock zones: drop in one to dock
the chat on that side, anywhere else to float it there.

![the Projects icon dragged out, opening its dialog where it lands](img/drag-icon-window.gif)

Rotate, flip and **Clear All Lines** (the eraser, which still asks first) act only when dropped
on the picture. Drag **+** or **−** and the zoom follows the pointer: the farther from the button,
the closer in or farther out. Drag **Fit to Window** and the two become targets: hold it over **+**
to step in, over **−** to step out, and drop it back on its button to return to where you started.

### Clean view from the logo

Drag the logo onto the picture to see it bare: no filter, lines, points or compare split while
the logo is over it. Drop it there to keep that clean view; the toolbar's filter and view
controls follow. Drop it on a line — on the canvas, its **Lines** row or the selected-line bar —
and that line takes the toolbar's style; drop it on a control that has a default and the control
goes back to it. Anywhere else, nothing changes.

![the logo dropped on a sepia picture with lines, leaving it bare](img/drag-logo-clean.gif)

## Change the look

**View ▸ Visuals & Settings…** (`Alt+V`) holds the accent colour, light/dark/system appearance,
the interface motion (Dust, Water, Fire, Sliding, None), how fast it plays (**Animation speed**,
0.1 to 1), how fast the console types (**Console text speed**), notifications, the drawing
defaults and the app's preferences. Double-click a row's title to put that setting back to its
default.

Clicking the logo cycles the accent; right-click it for the whole list.

| Visuals & Settings | The logo's accent list |
|---|---|
| ![the Visuals & Settings dialog](img/visuals-dialog.png) | ![the accent list beside the logo](img/accent-picker.png) |

At the end of the list, **Top menu look ▸ Edit…** lays the toolbar out as a board. Drag a section
or an icon to reorder it, or an icon into another section; click an icon to leave it out of the
menu and again to bring it back; the pencil beside a section's title renames it, and **+** starts a
new section. Double-click a section to bring back everything in it. **Save** applies the new
layout, and **Reset All** returns to the one the app ships with.

![the top menu editor: every toolbar section as a card of its icons](img/top-menu-editor.png)

Drag an icon onto **+** and it starts a section of its own; the pencil names it:

![the chat and console icons dragged into a new section, renamed Talk & tools and saved, and the toolbar taking the new section](img/top-menu-new.gif)

Drag a section by its free corner to move it, and an icon onto another to take its place, in its own
section or any other:

![the Draw section dragged beside Image, Redo dragged before Undo and Show lines over into Line, then saved: the toolbar in the new order](img/top-menu-reorder.gif)

The palette beside a section's title opens the colour picker, and the title takes each colour as
you pick it; the round arrow beside the palette gives it the theme's colour back:

![the Image title turned orange and the Edit title green through the colour picker, the Line title pink and back again, and the toolbar's captions in those colours](img/top-menu-color.gif)

![three Image icons and the Description and Formula sections left out, the Image section brought back whole by a double-click, one icon left out again, and the toolbar without them](img/top-menu-hide.gif)

A section whose last icon is dragged away goes from the board, and from the toolbar once saved.
**Reset All** asks first, then brings every section back:

![the Zoom and Formula icons dragged into View and Page, their sections gone from the toolbar; then Reset All, confirmed, and the toolbar back as it came](img/top-menu-remove.gif)

With **Multiple windows** on, dialogs like Settings or Projects open side by side and stay open:
nothing behind them dims, and a click outside closes none of them.

The theme switch sweeps the new palette in from the button you pressed:

![the theme swap](img/theme-swap.gif)

Drag the theme switch instead of clicking it and a round lens follows the pointer, showing the
window in the other theme; over the picture it shows the colours inverted. Let go and nothing
changes.

![the theme lens dragged across the window](img/theme-lens.gif)

## Work in fullscreen

**View ▸ Full Screen** (`Alt+F`, or a click on the fullscreen button) takes the whole screen and
hides the toolbar so the picture fills it; it slides back in when the pointer touches the top
edge, and leaves again when the pointer moves away. **View ▸ Fullscreen in Window**
(`Alt+Shift+F`, or a double-click on the button) does the same inside the window as it is.
Right-click the button, or hold it down, for a menu of both; the canvas menu's **Fullscreen ›**
offers the same pair.

![the toolbar sliding in at the top edge in fullscreen, and leaving again](img/fullscreen-strip.gif)

Every edge works the same way: the right one brings the **Points** / **Lines** panel in, and a
docked chat you unpin with the lock beside its placement arrows leaves the picture whole and comes in
from its own edge. Switch off **Reveal panels at the edges** in **Visuals & Settings** to keep
everything where it was.

![fullscreen in the window: the panel in from the right, an unpinned chat from the left, the toolbar from the top, each leaving again](img/fullscreen-edges.gif)

## Ask the assistant

**View ▸ AI Assistant** (`Alt+G`) opens the chat dock. Describe the edit, and the model answers
with a plan that runs through the same operations as the toolbar; other takes come back as cards
you can download or open. The dock sits on any edge or floats. Below, a turn asked to frame the
cat's face with a dashed orange rectangle and warm the picture with sepia:

| Docked | Floating |
|---|---|
| ![the chat docked on the left after a turn](img/assistant-docked.png) | ![the same chat floating over the picture](img/assistant-floating.png) |

A model that answers with pictures or clips shows them in its reply, under the text. A clip waits on
its first frame with play, a scrub bar and a **Frame** field. **Open & replace** makes the picture,
or the clip's current frame, the open image, and **Save a copy** saves it as a new project without
opening it. Pictures are only ever taken from the reply itself: a link to one is never fetched.

![a reply carrying a picture of the cat and a short clip, each with Open & replace and Save a copy](img/assistant-pictures.png)

**View ▸ AI Assistant Settings…** (`Alt+Shift+G`) points it at a model: **Ollama**, an **OpenAI
API** server such as LM Studio or vLLM, the **Anthropic API (Claude)** with your own key — held in
memory only, never saved — or a **Stencil server** that proxies its own key. **Save chats
with projects** keeps the conversation with the project.

![assistant settings pointed at a local Ollama](img/assistant-settings-dialog.png)

## Run a script

**Data ▸ Stencil Script…** (`Alt+Shift+S`) takes a `.stc` recipe and colours it as you type;
**Run** (`Ctrl+Enter`) runs it and names any error by its line. Drop a `.stc` file on the window
to run it at once.

![the script dialog](img/script-dialog.png)

A script can also arrive by a `stencil://` link, from the browser app or from VS Code. It opens
in the Script dialog, highlighted and ready to edit; nothing runs until you press **Run**.

## Save and export

**Download** (`Ctrl+Shift+D`) saves the picture — PNG, JPG, WebP or BMP, as the file name says —
and **Copy** (`Ctrl+C`) puts it on the clipboard. Right-click or double-click either for the
choices: **Current** (with the filter, lines and points), **Original** (with neither), **Filter
Only** (no lines or points) and, while a split compare is up, **With Compare**. **Data ▸ Copy
Image** and **Download Image** hold the same choices; **Share Image…** (`Ctrl+Alt+S`) hands the
picture to the system's share sheet where there is one, and a right-click on its button offers the
picture's variants and the project's links: a click shares, a double click copies.

![the Download button's choices, with a split compare up](img/export-menu.png)

**Data ▸ Download Project… (.stencil)** (`Ctrl+Shift+S`) writes the picture, its lines and its
settings to one `.stencil` file, and **Open Project… (.stencil)** (`Ctrl+Shift+F`) reads one
back. Once a project is tied to a file, **Live Sync with File** (`Ctrl+Shift+Y`) keeps the two in
step, saving each edit and picking up changes made to the file. **Export Layout JSON…** and
**Import Layout JSON…** save and load the layout alone, **Copy Layout JSON** and **Paste Layout
JSON** do it through the clipboard, and `Ctrl+V` pastes a picture or a layout.

## Projects

Every editor auto-saves into a local project. **Project ▸ Projects…** (`Ctrl+Shift+P`) lists
them, the one you opened most recently first (or by name, by last edit, local or server first, or
in your own order), and searches their names and keywords. A project you leave unopened expires
after 7 days unless you give it longer; one kept forever says **never expires**.

![the Projects dialog](img/projects-dialog.png)

A row's **⋯** menu opens, renames, colours, describes and expires it, and has **Copy project**
right after **Open in another app**; the toolbar's Image section has the same choice behind its
copy button. Pick **Image only**, **Image and layout** or **Whole project**, then answer the
question: **Just copy** adds the copy to the list and leaves everything else open, **Open**
switches to it, **Open in new window** opens it beside this one. **Open in incognito** opens the
copy without ever saving it. Copies are named after the project — `Siamese study-copy`, then
`Siamese study-copy(1)`, and so on. For a project that lives on a server, the copy is made on that
server unless **Make a local copy** is ticked, and only a local copy can open incognito.

Above it, **Copy entries** puts the project's name, a `stencil://` link that opens it, its layout or
the whole `.stencil` on the clipboard, and **Copy image** its picture — **Current**, **No lines** or
**Original** — without opening the project. The copy button beside the open project's name copies
that name; right-click it for the same links.

![a project row's Copy project submenu](img/projects-row-copy.png)

| A local project | A server project |
|---|---|
| ![the copy question](img/copy-dialog.png) | ![the copy question, with Make a local copy](img/copy-dialog-server.png) |

Drag a project row out of the list and the window behind it offers **Open here**, **Open in a new
window** and **Remove**; the zone under the pointer lights up and the drop decides which one runs.

![a project row dragged out over the drop zones, Open here lit](img/projects-dropzones.png)

## Work together on a server

**Project ▸ Servers…** (`Ctrl+Shift+K`) connects to a Stencil collaboration server with its URL
and a token. **Auto-connect on open** and **Sync changes to server** are on by default. Connected
with the server's admin token, a row also offers an invite link: it mints a fresh token and copies
a link that connects someone else.

![the Servers dialog with a connection](img/connect-dialog.png)

A project moves to the server from its row's **⋯** menu (**Move to server** or **Copy to
server**), or starts there through **Save to** in the Open Image dialog. Server projects wear a
gold outline in **Projects**, with the server's address under the name, and anyone connected can
open them.

![Projects searched for Floor survey: the server's copy, outlined in gold, above the local one](img/projects-server.png)

With **Sync changes to server** on, your edits to a server project are saved there as you make
them, and when someone else changes a server project you have open, it reloads with their changes.

## Work together without a server

**Project ▸ Pairing…** (`Ctrl+Alt+P`) connects two Stencils directly — two desktops, or a desktop
and the browser app or the CLI. On the **Host** tab, **New invite** copies a code for the other
person; they paste it under **Join** and send back the answer code their Stencil gives them, which
goes into the invite's card before **Let in**. Both sides show the same eight-digit code. A guest
joins as a **Viewer** unless you pick **Editor** for it, and **Guests follow my editor** opens what
you open on every guest.

![two windows pairing: the host starts hosting and makes an invite, the guest pastes it under Join, the host pastes the answer and lets it in, both show the same code and the host's picture opens on the guest](img/pair-connect.gif)

Another Stencil window on the same machine needs no code: unfold **Other Stencil windows** on the
**Host** tab, pick **Viewer** or **Editor** beside the window and press **Invite**. That window asks
once whether to join, and the two pair as soon as it says yes; **Cancel** takes the invite back. A
window that is already pairing is not listed, and **Refresh** looks again.

![the Host tab listing another window of this machine, with its access and Invite](img/pair-windows.png)

From then on each person's edits land on the other's window, as on a server, until **Disconnect**
ends the pairing.

![two paired windows: a line drawn on the left appears on the right, a rectangle on the right appears on the left](img/pair-coedit.gif)

The host can change a guest between **Editor** and **Viewer** in its row at any time. A viewer sees
everything the host does, but every action that would change the picture greys, its tip saying why,
and the Pairing button's tip names the role.

![a viewer guest: the editing actions greyed, the Pairing button's tip saying it is connected as a viewer](img/pair-viewer.png)

**Share the assistant chat** in the host's Pairing window hands its assistant to the guests: their own
chat steps aside for the host's, each message under its sender's name, and a request a guest sends is
answered by the host's assistant. Pictures a guest attaches go with its message, and the host's
assistant sees them as that turn's attachments. A viewer's request is answered without changing
anything.

![a viewer guest's message with a picture of the cat attached, asking the host's assistant to turn the picture, answered with nothing changed](img/pair-chat.png)

## Describe the project

**Project ▸ Project Description…** (`Alt+Shift+D`), **Project Keywords…** (`Alt+Shift+K`) and
**Image Links…** (`Ctrl+Shift+L`) keep a project's description, its keywords (what the Projects
search matches) and the image's source and resource links.

| Description | Keywords | Image links |
|---|---|---|
| ![description](img/description-dialog.png) | ![keywords](img/keywords-dialog.png) | ![image links](img/links-dialog.png) |

## Hand a project to another app

**Project ▸ Open In…** (`Ctrl+Shift+E`) sends the current project to the browser app — and, when
a Telegram bot is set up and the project lives on a server, to the bot. A local project travels
inline, picture and layout together, with no server involved.

![the Open In dialog](img/open-in-dialog.png)

## Type commands in the console

**Data ▸ Console…** (`Alt+Shift+T`, the first button of the Data section) opens a console beside
the editor. It blocks nothing: type `/help` for the commands, `/crop x1=10% x2=90%`, `/rotate 1`,
`/filter bw`, `/theme dark`, `/connect <url>` or `/browser`, and the answer types in at the
**Console text speed**.

![the console beside the editor, after /help](img/console-dialog.png)

## Shortcuts and help

**Help ▸ Keyboard Shortcuts…** (`Alt+K`) rebinds the actions: double-click a shortcut and press
the new combination. Most take effect at once; a new key for the assistant, the Script dialog, the
compare cycle or Open In… takes effect the next time the app starts, and a few keys are fixed,
such as pressing `~` twice and `Alt+N`. **Help ▸ Controls & Shortcuts Info** (`Alt+H`) lists the
mouse and keyboard gestures.

| Shortcuts | Help |
|---|---|
| ![keyboard shortcuts](img/shortcuts-dialog.png) | ![help](img/help-dialog.png) |
