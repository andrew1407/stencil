#pragma once
#include "ActionGate.hpp"
#include "ActionsBuilder.hpp"
#include "CanvasContextMenu.hpp"
#include "ChatAppliers.hpp"
#include "ChatDockHost.hpp"
#include "ConsoleHost.hpp"
#include "DockChrome.hpp"
#include "DocumentPersistence.hpp"
#include "EditorView.hpp"
#include "FullscreenMode.hpp"
#include "ExportMenus.hpp"
#include "HoverTip.hpp"
#include "MenuBuilder.hpp"
#include "PairWindow.hpp"
#include "PopoverController.hpp"
#include "ScriptHost.hpp"
#include "SettingsDialogs.hpp"
#include "SourceOpener.hpp"
#include "StyleControls.hpp"
#include "ThemePainter.hpp"
#include "ToolbarBuilder.hpp"
#include "WindowAssembly.hpp"
#include "WindowEvents.hpp"

#include <utility>

namespace stencil::gui {

  class MainWindow;

  // The parts' hooks: they reach the window's privates through these alone.
  struct PartSeams {
    HoverTip::Hooks hoverTip;
    ExportMenus::Hooks exportMenus;
    StyleControls::Hooks styleControls;
    ChatAppliers::Hooks chatAppliers;
    SettingsDialogs::Hooks dialogs;
    ScriptHost::Hooks scriptHost;
    DocumentPersistence::Hooks persistence;
    PopoverController::Hooks popover;
    ConsoleHost::Hooks console;
    FullscreenMode::Hooks fullscreen;
    ChatDockHost::Hooks chatDockHost;
    ToolbarBuilder::Hooks toolbarBuilder;
    ActionsBuilder::Hooks actionsBuilder;
    MenuBuilder::Hooks menuBuilder;
    CanvasContextMenu::Hooks canvasMenu;
    SourceOpener::Hooks sourceOpener;
    DockChrome::Hooks dockChrome;
    ThemePainter::Hooks theme;
    EditorView::Hooks view;
    PairWindow::Hooks pair;
    ActionGate::Hooks actionGate;
  };

  // The parts the window composes, one job each (see each header). A part holds its Hooks seam; the assembler
  // and the event dispatcher hold the window by reference. A part that drives another names it in its Hooks.
  struct WindowParts {
    WindowParts(MainWindow& w, PartSeams seams)
        : toolbarBuilder(w, std::move(seams.toolbarBuilder)), actionsBuilder(w, std::move(seams.actionsBuilder)),
          menuBuilder(w, std::move(seams.menuBuilder)), canvasMenu(std::move(seams.canvasMenu)), sourceOpener(w, std::move(seams.sourceOpener)),
          dockChrome(std::move(seams.dockChrome)), view(w, std::move(seams.view)), theme(w, std::move(seams.theme)), chatAppliers(std::move(seams.chatAppliers)),
          persistence(std::move(seams.persistence)), popover(std::move(seams.popover)), hoverTip(std::move(seams.hoverTip)),
          dialogs(std::move(seams.dialogs)), scriptHost(std::move(seams.scriptHost)),
          exportMenus(std::move(seams.exportMenus)), assembly(w), events(w),
          styleControls(std::move(seams.styleControls)), console(std::move(seams.console)),
          fullscreen(std::move(seams.fullscreen)), chatDockHost(std::move(seams.chatDockHost)),
          pair(w, std::move(seams.pair)), actionGate(std::move(seams.actionGate)) {}

    ToolbarBuilder toolbarBuilder;
    ActionsBuilder actionsBuilder;
    MenuBuilder menuBuilder;
    CanvasContextMenu canvasMenu;
    SourceOpener sourceOpener;
    DockChrome dockChrome;
    EditorView view;
    ThemePainter theme;
    ChatAppliers chatAppliers;
    DocumentPersistence persistence;
    PopoverController popover;
    HoverTip hoverTip;
    SettingsDialogs dialogs;
    ScriptHost scriptHost;
    ExportMenus exportMenus;
    WindowAssembly assembly;
    WindowEvents events;
    StyleControls styleControls;
    ConsoleHost console;
    FullscreenMode fullscreen;
    ChatDockHost chatDockHost;
    PairWindow pair;
    ActionGate actionGate;
  };

}  // namespace stencil::gui
