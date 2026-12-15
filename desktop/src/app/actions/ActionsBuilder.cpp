#include "MainWindow.hpp"
#include "ProjectTitleController.hpp"
#include "ActionsBuilder.hpp"
#include "keySeq.hpp"
#include "PairController.hpp"
#include "tipContent.hpp"

// MainWindow's action set: newAction() and buildActions()'s phase chain; the other phases are the MainWindowActions*.cpp siblings.

namespace stencil::gui {

  // WindowShortcut scope, so Backspace/Esc stay usable inside a dialog.
  QAction* ActionsBuilder::newAction(const QString& text, const QString& seq) {
    auto* a = new QAction(text, &w);
    if (!seq.isEmpty()) a->setShortcut(QKeySequence(qtKeySeq(seq)));
    hooks.setActionTip(a, text);
    w.addAction(a);
    bindRevealAnchor(a);
    return a;
  }

  // The menus and toolbar iterate the actions in creation order — re-cut freely, reorder nothing.
  void ActionsBuilder::buildActions() {
    createCoreActions();
    createDataActions();
    createFullscreenWindowAction();
    createCloseWindowAction();
    createPairActions();
    wireActionHandlers();
    mapHotkeyActions();
    setActionTooltips();
  }

  // Direct pairing (app/pair/): by code over WebRTC.
  void ActionsBuilder::createPairActions() {
    hooks.acts->pair = newAction("Pairing…", hooks.keys->value("openPair", "Ctrl+Alt+P"));
    hooks.keys->actions["openPair"] = hooks.acts->pair;
    // Checked = hosting or joined (browser ui/pair/buttons.js): a ghost until then, and the tip's second line
    // says which side this device is.
    hooks.acts->pair->setCheckable(true);
    const auto lit = [this] {
      const PairController::State s = hooks.pairing() ? hooks.pairing()->state() : PairController::State{};
      const bool host = s.status == QLatin1String("hosting");
      const bool live = host || s.status == QLatin1String("joined");
      // A guest's line says what the host lets it do (contracts/pair §6b).
      const QString guest = QStringLiteral("Connected as a client · ") + (s.access == QLatin1String("view") ? "viewer" : "editor");
      const QString role = !live ? QString() : QStringLiteral("\n") + STATUS_MARK + (host ? QStringLiteral("Set up as a host") : guest);
      hooks.acts->pair->setChecked(live);
      hooks.setActionTip(hooks.acts->pair, QStringLiteral("Pairing — co-edit with another Stencil directly, no server") + role);
    };
    // A click toggles a checkable action; the pairing, not the click, decides.
    QObject::connect(hooks.acts->pair, &QAction::triggered, &w, [this, lit] { lit(); hooks.openPairDialog(); });
    // A guest's access moving (contracts/pair §6b) locks or frees the editor at once.
    if (hooks.pairing()) QObject::connect(hooks.pairing(), &PairController::changed, &w, [this, lit] { lit(); hooks.refreshActions(); });
    lit();
  }

  // The second fullscreen kind: the window keeps its frame (FullscreenMode::toggleFullscreenKind).
  void ActionsBuilder::createFullscreenWindowAction() {
    hooks.acts->fullscreenWindow = newAction("Fullscreen in Window", hooks.keys->value("fullscreenWindow", "Alt+Shift+F"));
    QObject::connect(hooks.acts->fullscreenWindow, &QAction::triggered, &w, [this] { hooks.parts->fullscreen.toggleFullscreenKind(true); });
  }

  // No hotkeysConfig.json entry (the browser's tab is the browser's to close), so the chord is literal.
  void ActionsBuilder::createCloseWindowAction() {
    hooks.acts->closeWindow = newAction("Close Window", "Ctrl+W");
    QObject::connect(hooks.acts->closeWindow, &QAction::triggered, &w, &QWidget::close);
  }

  void ActionsBuilder::createCoreActions() {
    createImageActions();
    createEditViewActions();
    createProjectActions();
  }

  // Opening, cropping, turning, filtering and comparing the picture.
  void ActionsBuilder::createImageActions() {
    // One Open dialog for local file, URL and blank canvas (browser: #load-image-btn and #open-image-btn share it).
    hooks.acts->open = newAction("Open Image…", hooks.keys->value("loadImage", "Ctrl+O"));
    hooks.setActionTip(hooks.acts->open,
        "Open an image — a local file, a web URL, or a new blank canvas");
    // Same dialog as acts.open, its own action for a distinct icon/shortcut (browser parity: #open-image-btn).
    hooks.acts->openAnother = newAction("Open Another Image…", hooks.keys->value("openAnotherImage", "Ctrl+Shift+O"));
    hooks.setActionTip(hooks.acts->openAnother,
        "Open another image — local file, URL, or new blank");
    // New Line has no hotkeysConfig.json entry, so its default is literal.
    hooks.acts->crop = newAction("Crop Image…", hooks.keys->value("cropImage", "Ctrl+Shift+X"));
    hooks.setActionTip(hooks.acts->crop,
        "Crop the image — pick the page-shaped region to show on the canvas");
    // Non-destructive 90° rotation and left-right flip; the crop window and lines follow the picture.
    hooks.acts->rotateLeft = newAction("Rotate Left", hooks.keys->value("rotateImageLeft", "Alt+R"));
    hooks.setActionTip(hooks.acts->rotateLeft, "Rotate the image left (counter-clockwise)");
    hooks.acts->rotateRight = newAction("Rotate Right", hooks.keys->value("rotateImageRight", "Alt+Shift+R"));
    hooks.setActionTip(hooks.acts->rotateRight, "Rotate the image right (clockwise)");
    hooks.acts->flipImage = newAction("Flip Horizontally", hooks.keys->value("flipImageHorizontal", "Alt+Shift+H"));
    hooks.setActionTip(hooks.acts->flipImage, "Flip the image horizontally (mirror left-right)");
    hooks.acts->cycleFilter = newAction("Cycle Image Filter", hooks.keys->value("cycleFilter", "Alt+B"));
    hooks.setActionTip(hooks.acts->cycleFilter,
        "Cycle the image filter (none → B&W → sepia → invert → contour → tint)");
    hooks.acts->cycleFilterPrev = newAction("Previous Image Filter", hooks.keys->value("cycleFilterPrev", "Alt+Shift+B"));
    hooks.setActionTip(hooks.acts->cycleFilterPrev,
        "Step the image filter back (tint → contour → invert → sepia → B&W → none)");
    // Compare view: cycle none → original → vertical split → horizontal split; hold Alt+Shift+O to peek.
    hooks.acts->cycleCompare = newAction("Cycle Compare View", hooks.keys->value("cycleCompare", "Alt+O"));
    hooks.setActionTip(hooks.acts->cycleCompare,
        "Cycle the compare view (none → original → vertical split → horizontal split); "
        "hold Alt+Shift+O to peek at the original");
  }

  // Drawing, editing the lines, zoom and the view toggles.
  void ActionsBuilder::createEditViewActions() {
    // hotkeysConfig startDraw=Alt+A toggles: refreshActions hands that one key to whichever is live.
    hooks.acts->startDraw = newAction("Start Drawing", hooks.keys->value("startDraw", "Alt+A"));
    hooks.acts->stopDraw = newAction("Stop Drawing", QString());
    // Short labels for the toolbar button (iconText()); the menu keeps the full text.
    hooks.acts->startDraw->setIconText("Start");
    hooks.acts->stopDraw->setIconText("Stop");
    hooks.acts->newLine = newAction("New Line", "Alt+N");
    hooks.acts->undo = newAction("Undo", hooks.keys->value("undo", "Ctrl+Z"));
    hooks.acts->redo = newAction("Redo", hooks.keys->value("redo", "Ctrl+Shift+Z"));
    hooks.acts->deleteLast = newAction("Delete Last Point", "Backspace");
    // hotkeysConfig deleteLine / deletePoint; on macOS Delete→Backspace so ⌥⌫ works.
    hooks.acts->deleteLine = newAction("Delete Selected Line (Point if focused)",
                        platformizeSeq(hooks.keys->value("deleteLine", "Alt+Delete")));
    hooks.acts->deletePoint = newAction("Delete Selected Point",
                         platformizeSeq(hooks.keys->value("deletePoint", "Alt+Shift+Delete")));
    hooks.acts->clearAll = newAction("Clear All Lines", hooks.keys->value("clearAllLines", "Alt+W"));
    hooks.acts->deselect = newAction("Deselect", "Esc");
    hooks.acts->zoomIn = newAction("Zoom In", hooks.keys->value("zoomIn", "Alt+Up"));
    hooks.acts->zoomOut = newAction("Zoom Out", hooks.keys->value("zoomOut", "Alt+Down"));
    hooks.acts->fit = newAction("Fit to Window", hooks.keys->value("resetZoom", "Alt+0"));
    hooks.acts->showPoints = newAction("Show Points", hooks.keys->value("togglePoints", "Alt+P"));
    hooks.acts->showLines = newAction("Show Lines", hooks.keys->value("toggleLines", "Alt+L"));
    hooks.acts->theme = newAction("Dark Theme", hooks.keys->value("toggleTheme", "Ctrl+D"));
    hooks.acts->panel = newAction("Selection Panel", hooks.keys->value("togglePointsList", "Alt+X"));
    hooks.acts->toolbars = newAction("Toolbars", hooks.keys->value("toggleControls", "Alt+C"));  // show/hide the top toolbars
    hooks.acts->fullscreen = newAction("Full Screen", hooks.keys->value("fullscreen", "Alt+F"));
    hooks.acts->settings = newAction("Visuals && Settings…", hooks.keys->value("openVisuals", "Alt+V"));
    hooks.setActionTip(hooks.acts->settings, "Default visuals & highlight styles");   // the browser #visuals-btn title
    hooks.acts->toolbarLook = newAction("Top Menu Look…", hooks.keys->value("openToolbarLook", "Alt+Shift+C"));
  }

  // Projects, servers, the assistant, the session and quitting.
  void ActionsBuilder::createProjectActions() {
    hooks.acts->projects = newAction("Projects…", hooks.keys->value("openProjects", "Ctrl+Shift+P"));
    hooks.acts->connect = newAction("Servers…", hooks.keys->value("openServers", "Ctrl+Shift+K"));
    hooks.setActionTip(hooks.acts->connect,
        "Connect to collaboration servers — shared projects appear with a golden outline");
    hooks.acts->links = newAction("Image Links…", hooks.keys->value("openLinks", "Ctrl+Shift+L"));
    hooks.acts->description = newAction("Project Description…", hooks.keys->value("openDescription", "Alt+Shift+D"));
    hooks.acts->keywords = newAction("Project Keywords…", hooks.keys->value("openKeywords", "Alt+Shift+K"));
    hooks.acts->openIn = newAction("Open In…", hooks.keys->value("openIn", "Ctrl+Shift+E"));
    hooks.setActionTip(hooks.acts->openIn,
        "Open the current project in the browser app or the Telegram bot");
    hooks.acts->copyProject = newAction("Make a Copy…", QString());
    hooks.acts->chat = newAction("AI Assistant", hooks.keys->value("toggleChat", "Alt+G"));
    // Named to disambiguate from the dock's own toggleViewAction (same text) for the GUI e2e lookup.
    hooks.acts->chat->setObjectName("actChat");
    hooks.acts->chat->setCheckable(true);
    hooks.setActionTip(hooks.acts->chat, "Chat with the AI assistant — plan edits, variants, and layouts");
    // A popover gesture (an armed anchor) always means "show it compact here", so an unchecking trigger is re-checked.
    QObject::connect(hooks.acts->chat, &QAction::toggled, &w, [this](bool on) {
      QWidget* anchor = hooks.parts->popover.takeAnchor();
      if (anchor && hooks.chatDock()) {
        if (!on) {
          QSignalBlocker b(hooks.acts->chat);
          hooks.acts->chat->setChecked(true);
        }
        hooks.openChatCompact(anchor);
        return;
      }
      hooks.parts->chatDockHost.setChatShown(on, /*animate=*/true);
    });
    hooks.acts->newProject = newAction("New Project", "Ctrl+Shift+N");
    // No chord: Ctrl+Shift+S is the shared table's Download Project… (.stencil), and two enabled
    // owners of one chord fire neither.
    hooks.acts->saveProject = newAction("Save to Project", "");
    // Browser's #clear-storage danger button; hidden for server projects (refreshActions).
    hooks.acts->clearProject = newAction("Clear Project", hooks.keys->value("clearProject", "Ctrl+Alt+R"));
    hooks.setActionTip(hooks.acts->clearProject, "Remove current project");
    // The browser's closeProject hotkey: always live, so with nothing open it says so.
    hooks.acts->closeProject = newAction("Close Project", hooks.keys->value("closeProject", "Alt+Shift+W"));
    hooks.setActionTip(hooks.acts->closeProject, "Close the open project here — it stays saved in Projects");
    // The same inline edit the ✎ beside the toolbar name opens.
    hooks.acts->renameProject = newAction("Rename Project", hooks.keys->value("renameProject", "Ctrl+Alt+N"));
    QObject::connect(hooks.acts->renameProject, &QAction::triggered, &w, [this] { hooks.projectTitle()->enterNameEdit(); });
    hooks.acts->saveSession = newAction("Save Session", "Ctrl+S");
    hooks.acts->info = newAction("Controls && Shortcuts Info", hooks.keys->value("openHelp", "F1"));
    hooks.acts->incognito = newAction("Incognito", hooks.keys->value("toggleIncognito", "Alt+I"));
    hooks.acts->tooltip = newAction("Show Tooltips", QString());   // browser label parity (was "Hover Tooltip")
    hooks.acts->tooltip->setCheckable(true);
    // Two-way synced with the toolbar allowFormulas checkbox.
    hooks.acts->allowFormulas = newAction("Allow Formulas", QString());
    hooks.acts->allowFormulas->setCheckable(true);
    hooks.acts->quit = newAction("Quit", "Ctrl+Q");   // Cmd+Q on macOS, filed under the app menu there
    hooks.acts->quit->setMenuRole(QAction::QuitRole);
  }

}  // namespace stencil::gui

