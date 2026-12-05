// MainWindow's rebind map and action tooltips. Part of the buildActions() phase chain.
#include "MainWindow.hpp"
#include "ProjectTitleController.hpp"
#include "modalReveal.hpp"
#include "ActionsBuilder.hpp"
#include "CanvasTooltip.hpp"
#include "IncognitoOverlay.hpp"
#include "Notifications.hpp"
#include "SiblingWindows.hpp"
#include "tipContent.hpp"

namespace stencil::gui {

  void ActionsBuilder::mapHotkeyActions() {
    // Only ids present in hotkeysConfig.json are rebindable.
    hooks.keys->actions["rotateImageLeft"] = hooks.acts->rotateLeft;
    hooks.keys->actions["rotateImageRight"] = hooks.acts->rotateRight;
    hooks.keys->actions["flipImageHorizontal"] = hooks.acts->flipImage;
    hooks.keys->actions["cycleFilter"] = hooks.acts->cycleFilter;
    hooks.keys->actions["cycleFilterPrev"] = hooks.acts->cycleFilterPrev;
    hooks.keys->actions["startDraw"] = hooks.acts->startDraw;
    hooks.keys->actions["clearAllLines"] = hooks.acts->clearAll;
    hooks.keys->actions["deleteLine"] = hooks.acts->deleteLine;
    hooks.keys->actions["deletePoint"] = hooks.acts->deletePoint;
    hooks.keys->actions["togglePoints"] = hooks.acts->showPoints;
    hooks.keys->actions["toggleLines"] = hooks.acts->showLines;
    hooks.keys->actions["togglePointsList"] = hooks.acts->panel;
    hooks.keys->actions["toggleControls"] = hooks.acts->toolbars;
    hooks.keys->actions["fullscreen"] = hooks.acts->fullscreen;
    hooks.keys->actions["fullscreenWindow"] = hooks.acts->fullscreenWindow;
    hooks.keys->actions["openVisuals"] = hooks.acts->settings;
    hooks.keys->actions["openHotkeys"] = hooks.acts->shortcuts;
    hooks.keys->actions["openAssistantSettings"] = hooks.acts->assistantSettings;
    hooks.keys->actions["contextMenu"] = hooks.acts->contextMenu;
    hooks.keys->actions["resetZoom"] = hooks.acts->fit;
    hooks.keys->actions["zoomIn"] = hooks.acts->zoomIn;
    hooks.keys->actions["zoomOut"] = hooks.acts->zoomOut;
    hooks.keys->actions["undo"] = hooks.acts->undo;
    hooks.keys->actions["redo"] = hooks.acts->redo;
    hooks.keys->actions["copyImage"] = hooks.acts->copyImage;
    hooks.keys->actions["copyImageOriginal"] = hooks.acts->copyImageOriginal;
    hooks.keys->actions["copyImageTint"] = hooks.acts->copyImageTint;
    hooks.keys->actions["copyLayout"] = hooks.acts->copyLayout;
    hooks.keys->actions["paste"] = hooks.acts->pasteImage;
    // Defaults from the shared hotkeysConfig.json, so a rebind re-applies live and the Shortcuts dialog lists them.
    hooks.keys->actions["cropImage"] = hooks.acts->crop;
    hooks.keys->actions["saveImage"] = hooks.acts->saveImage;
    hooks.keys->actions["saveImageOriginal"] = hooks.acts->saveImageOriginal;
    hooks.keys->actions["saveImageTint"] = hooks.acts->saveImageTint;
    hooks.keys->actions["shareImage"] = hooks.acts->shareImage;
    hooks.keys->actions["downloadJson"] = hooks.acts->downloadJson;
    hooks.keys->actions["uploadJson"] = hooks.acts->uploadJson;
    hooks.keys->actions["saveProject"] = hooks.acts->saveProjectFile;
    hooks.keys->actions["openProject"] = hooks.acts->openProjectFile;
    hooks.keys->actions["openServers"] = hooks.acts->connect;
    hooks.keys->actions["openLinks"] = hooks.acts->links;
    hooks.keys->actions["openDescription"] = hooks.acts->description;
    hooks.keys->actions["openKeywords"] = hooks.acts->keywords;
    hooks.keys->actions["toggleIncognito"] = hooks.acts->incognito;
    hooks.keys->actions["loadImage"] = hooks.acts->open;
    hooks.keys->actions["openAnotherImage"] = hooks.acts->openAnother;
    hooks.keys->actions["openProjects"] = hooks.acts->projects;
    hooks.keys->actions["openConsole"] = hooks.acts->console;
    hooks.keys->actions["clearProject"] = hooks.acts->clearProject;
    hooks.keys->actions["closeProject"] = hooks.acts->closeProject;
    hooks.keys->actions["renameProject"] = hooks.acts->renameProject;
    hooks.keys->actions["toggleTheme"] = hooks.acts->theme;
    hooks.keys->actions["openHelp"] = hooks.acts->info;
    hooks.keys->actions["toggleLiveSync"] = hooks.acts->stencilLiveSync;
    hooks.keys->actions["deleteProject"] = hooks.acts->deleteProjectFile;
  }

  void ActionsBuilder::setActionTooltips() {
    // The browser's words, verbatim (toolbar.js data-title); menu LABELS stay untouched.
    hooks.setActionTip(hooks.acts->open, "Open an image — local file, URL, or new blank");
    hooks.setActionTip(hooks.acts->openAnother, "Open another image — local file, URL, or new blank");
    hooks.setActionTip(hooks.acts->saveImage, "Download image · Right-click for download options");
    hooks.setActionTip(hooks.acts->copyImage, "Copy image to clipboard · Right-click for copy options");
    hooks.setActionTip(hooks.acts->saveImageSplit, "Download the split compare view");
    hooks.setActionTip(hooks.acts->copyImageSplit, "Copy the split compare view");
    hooks.setActionTip(hooks.acts->saveImageCurrentRow, "Download image · Right-click for download options");
    hooks.setActionTip(hooks.acts->copyImageCurrentRow, "Copy image to clipboard · Right-click for copy options");
    hooks.setActionTip(hooks.acts->saveImageOriginal, "Download the original image — no tint, no lines/points");
    hooks.setActionTip(hooks.acts->saveImageTint, "Download the filtered image — no lines/points");
    hooks.setActionTip(hooks.acts->copyImageOriginal, "Copy the original image — no tint, no lines/points");
    hooks.setActionTip(hooks.acts->copyImageTint, "Copy the filtered image — no lines/points");
    hooks.setActionTip(hooks.acts->shareImage, "Share image");
    hooks.setActionTip(hooks.acts->openIn, "Open in another app");
    hooks.setActionTip(hooks.acts->copyProject, "Make a copy — image only, image and layout, or the whole project");
    hooks.setActionTip(hooks.acts->projects, "Projects");
    // The browser's twin adds "(Shift+click: without theme)"; Save has no such modifier here.
    hooks.setActionTip(hooks.acts->saveProjectFile, "Download Project (.stencil) — image + layout + settings in one file");
    hooks.setActionTip(hooks.acts->openProjectFile, "Open Project (.stencil)");
    hooks.setActionTip(hooks.acts->connect, "Servers — connect to share & co-edit projects");
    hooks.setActionTip(hooks.acts->links, "Source & resource links for the current image");
    hooks.setActionTip(hooks.acts->description, "Project description");
    hooks.setActionTip(hooks.acts->keywords, "Project keywords");
    hooks.setActionTip(hooks.acts->chat, "AI assistant — chat to edit the image");
    hooks.setActionTip(hooks.acts->crop, "Crop image");
    hooks.setActionTip(hooks.acts->rotateLeft, "Rotate image left");
    hooks.setActionTip(hooks.acts->rotateRight, "Rotate image right");
    hooks.setActionTip(hooks.acts->flipImage, "Flip image horizontally");
    hooks.setActionTip(hooks.acts->fit, "Fit to window");
    hooks.setActionTip(hooks.acts->zoomIn, "Zoom in");
    hooks.setActionTip(hooks.acts->zoomOut, "Zoom out");
    hooks.setActionTip(hooks.acts->downloadJson, "Download Layout JSON");
    hooks.setActionTip(hooks.acts->uploadJson, "Upload Layout JSON");
    hooks.setActionTip(hooks.acts->console, "Console — type /commands over this project (/help lists them)");
    hooks.setActionTip(hooks.acts->script, "Stencil script (.stc) — write and run a script over this project");
    hooks.setActionTip(hooks.acts->copyLayout, "Copy full Layout JSON (lines + all applied edits)");
    hooks.setActionTip(hooks.acts->theme, "Toggle dark / light theme");
    hooks.setActionTip(hooks.acts->info, "Controls & shortcuts help");
    // The "— reason" line (toolbar.js data-disabled-reason) joins the tooltip while disabled.
    const auto why = [](QAction* a, const char* reason) { setTipReason(a, reason); };
    why(hooks.acts->saveImage, "Load an image to download it");
    why(hooks.acts->saveImageCurrentRow, "Load an image to download it");
    why(hooks.acts->copyImage, "Load an image to copy it");
    why(hooks.acts->copyImageCurrentRow, "Load an image to copy it");
    why(hooks.acts->saveProjectFile, "Open an image first");
    why(hooks.acts->deleteProjectFile, "Open or save a .stencil file first");
    why(hooks.acts->stencilLiveSync, "Open or save a .stencil file first");
    why(hooks.acts->description, "Save the project first to add a description");
    why(hooks.acts->keywords, "Save the project first to add keywords");
    why(hooks.acts->links, "Save the project first to add links");
    why(hooks.acts->crop, "Load an image to crop");
    why(hooks.acts->rotateLeft, "Load an image to rotate");
    why(hooks.acts->rotateRight, "Load an image to rotate");
    why(hooks.acts->flipImage, "Load an image to flip");
    why(hooks.acts->undo, "Nothing to undo");
    why(hooks.acts->redo, "Nothing to redo");
    why(hooks.acts->startDraw, "Load an image to start drawing");
    why(hooks.acts->clearAll, "No lines to clear");
    why(hooks.acts->zoomIn, "Load an image to zoom");
    why(hooks.acts->zoomOut, "Load an image to zoom");
    why(hooks.acts->fit, "Load an image to zoom");
    why(hooks.acts->downloadJson, "Draw at least one line to export");
    why(hooks.acts->copyLayout, "Draw at least one line to copy");
    why(hooks.acts->uploadJson, "Load an image first");
    why(hooks.acts->clearProject, "Open an image first — nothing to remove");

    QObject::connect(hooks.acts->info, &QAction::triggered, &w, [this] { hooks.parts->dialogs.openInfo(); });
    QObject::connect(hooks.acts->incognito, &QAction::toggled, &w, [this](bool on) {
      hooks.projectHost->incognito = on;
      hooks.overlays->incognito->setActive(on);
      hooks.notify()->info(on ? "Incognito mode — this editor won't be saved"
                       : "Incognito off");
      hooks.projectTitle()->updateProjectTitle();
    });
    QObject::connect(hooks.acts->tooltip, &QAction::toggled, &w, [this](bool on) {
      hooks.settings->tooltipEnabled = on;
      if (!on) hooks.overlays->tooltip->dismiss();
      hooks.persistSettings();
    });
    QObject::connect(hooks.acts->quit, &QAction::triggered, &w, [] { SiblingWindows::closeAll(); });   // every window, not this one
  }

  // Every action records its own origin when it fires; clearing it for a button-less action stops a dialog flying out of the last icon used.
  void ActionsBuilder::bindRevealAnchors() {
    for (QAction* a : w.findChildren<QAction*>()) bindRevealAnchor(a);
  }

  // Bound at creation so it is the first triggered() slot; bound after the handlers it ran only once exec() had returned.
  void ActionsBuilder::bindRevealAnchor(QAction* a) {
    if (!a || a->property("revealBound").toBool()) return;
    a->setProperty("revealBound", true);
    QObject::connect(a, &QAction::triggered, &w, [this, a] {
      hooks.parts->popover.noteActionOrigin(a, hooks.buttonForAction(a));
      support::noteActionAnchor(hooks.parts->popover.getDialogAnchor());   // a confirm raised by its shortcut grows from it
    });
  }
}  // namespace stencil::gui
