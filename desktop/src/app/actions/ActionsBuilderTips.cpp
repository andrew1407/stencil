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
    hooks.keys->actions["openToolbarLook"] = hooks.acts->toolbarLook;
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

  namespace {
    using ActionWords = std::pair<QAction* WindowActions::*, const char*>;
    // The browser's words, verbatim (toolbar.js data-title); menu LABELS stay untouched.
    const ActionWords TIPS[] = {
      {&WindowActions::open, "Open an image — local file, URL, or new blank"},
      {&WindowActions::openAnother, "Open another image — local file, URL, or new blank"},
      {&WindowActions::saveImage, "Download image · Right-click for download options"},
      {&WindowActions::copyImage, "Copy image to clipboard · Right-click for copy options"},
      {&WindowActions::saveImageSplit, "Download the split compare view"},
      {&WindowActions::copyImageSplit, "Copy the split compare view"},
      {&WindowActions::saveImageCurrentRow, "Download image · Right-click for download options"},
      {&WindowActions::copyImageCurrentRow, "Copy image to clipboard · Right-click for copy options"},
      {&WindowActions::saveImageOriginal, "Download the original image — no tint, no lines/points"},
      {&WindowActions::saveImageTint, "Download the filtered image — no lines/points"},
      {&WindowActions::copyImageOriginal, "Copy the original image — no tint, no lines/points"},
      {&WindowActions::copyImageTint, "Copy the filtered image — no lines/points"},
      {&WindowActions::shareImage, "Share image"},
      {&WindowActions::openIn, "Open in another app"},
      {&WindowActions::copyProject, "Make a copy — image only, image and layout, or the whole project"},
      {&WindowActions::projects, "Projects"},
      // The browser's twin adds "(Shift+click: without theme)"; Save has no such modifier here.
      {&WindowActions::saveProjectFile, "Download Project (.stencil) — image + layout + settings in one file"},
      {&WindowActions::openProjectFile, "Open Project (.stencil)"},
      {&WindowActions::connect, "Servers — connect to share & co-edit projects"},
      {&WindowActions::links, "Source & resource links for the current image"},
      {&WindowActions::description, "Project description"},
      {&WindowActions::keywords, "Project keywords"},
      {&WindowActions::chat, "AI assistant — chat to edit the image"},
      {&WindowActions::crop, "Crop image"},
      {&WindowActions::rotateLeft, "Rotate image left"},
      {&WindowActions::rotateRight, "Rotate image right"},
      {&WindowActions::flipImage, "Flip image horizontally"},
      {&WindowActions::fit, "Fit to window"},
      {&WindowActions::zoomIn, "Zoom in"},
      {&WindowActions::zoomOut, "Zoom out"},
      {&WindowActions::downloadJson, "Download Layout JSON"},
      {&WindowActions::uploadJson, "Upload Layout JSON"},
      {&WindowActions::console, "Console — type /commands over this project (/help lists them)"},
      {&WindowActions::script, "Stencil script (.stc) — write and run a script over this project"},
      {&WindowActions::copyLayout, "Copy full Layout JSON (lines + all applied edits)"},
      {&WindowActions::theme, "Toggle dark / light theme"},
      {&WindowActions::info, "Controls & shortcuts help"},
    };
    // The "— reason" line (toolbar.js data-disabled-reason) joins the tooltip while disabled.
    const ActionWords REASONS[] = {
      {&WindowActions::saveImage, "Load an image to download it"},
      {&WindowActions::saveImageCurrentRow, "Load an image to download it"},
      {&WindowActions::copyImage, "Load an image to copy it"},
      {&WindowActions::copyImageCurrentRow, "Load an image to copy it"},
      {&WindowActions::saveProjectFile, "Open an image first"},
      {&WindowActions::deleteProjectFile, "Open or save a .stencil file first"},
      {&WindowActions::stencilLiveSync, "Open or save a .stencil file first"},
      {&WindowActions::description, "Save the project first to add a description"},
      {&WindowActions::keywords, "Save the project first to add keywords"},
      {&WindowActions::links, "Save the project first to add links"},
      {&WindowActions::crop, "Load an image to crop"},
      {&WindowActions::rotateLeft, "Load an image to rotate"},
      {&WindowActions::rotateRight, "Load an image to rotate"},
      {&WindowActions::flipImage, "Load an image to flip"},
      {&WindowActions::undo, "Nothing to undo"},
      {&WindowActions::redo, "Nothing to redo"},
      {&WindowActions::startDraw, "Load an image to start drawing"},
      {&WindowActions::clearAll, "No lines to clear"},
      {&WindowActions::zoomIn, "Load an image to zoom"},
      {&WindowActions::zoomOut, "Load an image to zoom"},
      {&WindowActions::fit, "Load an image to zoom"},
      {&WindowActions::downloadJson, "Draw at least one line to export"},
      {&WindowActions::copyLayout, "Draw at least one line to copy"},
      {&WindowActions::uploadJson, "Load an image first"},
      {&WindowActions::clearProject, "Open an image first — nothing to remove"},
    };
  }  // namespace

  void ActionsBuilder::setActionTooltips() {
    for (const auto& [act, words] : TIPS) hooks.setActionTip(hooks.acts->*act, words);
    for (const auto& [act, reason] : REASONS) setTipReason(hooks.acts->*act, reason);

    QObject::connect(hooks.acts->info, &QAction::triggered, &w, [this] { hooks.parts->dialogs.openInfo(); });
    QObject::connect(hooks.acts->toolbarLook, &QAction::triggered, &w, [this] { hooks.parts->dialogs.openToolbarLook(); });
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
