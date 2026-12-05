// MainWindow construction, the last phase: the narrow-window steps (app/narrow/NarrowLayout) over the
// panel, the chat and the tool row it built, and the modal fit every dialog over a narrow window takes.
// Order is pinned; see WindowAssembly.cpp.
#include "MainWindow.hpp"
#include "WindowAssembly.hpp"
#include "ChatDock.hpp"
#include "SelectionPanel.hpp"
#include "windowMotion.hpp"   // chatOpenExtent

#include <QScrollArea>
#include <QToolBar>
#include <algorithm>

namespace stencil::gui {

  void WindowAssembly::setupNarrowLayout() {
    // Installed after the reveal and centring filters, so it runs first: they see the capped size.
    support::installModalFit();
    NarrowLayout::Widgets ui;
    ui.window = &w;
    ui.editor = w.editor;
    ui.panel = w.selPanel;
    ui.chat = w.chatDock;
    ui.toolRow = w.findChild<QToolBar*>(QStringLiteral("mainToolbar"));
    ui.canvasView = w.scroll;
    NarrowLayout::Hooks hooks;
    hooks.fullscreen = [this] { return w.parts.fullscreen.state.active; };
    hooks.panelWidth = [this] { return w.panelSlide.restoreWidth > 120 ? w.panelSlide.restoreWidth : w.panelSlide.DEFAULT_WIDTH; };
    hooks.setPanelWidth = [this](int width) { w.panelSlide.restoreWidth = width; };
    hooks.panelPlaced = [this] { w.parts.dockChrome.updatePanelReopenButton(); };
    hooks.closeChat = [this] { if (w.chatDock && !w.tearingDown) emit w.chatDock->closeRequested(); };
    hooks.dropChatPopover = [this] { w.parts.chatDockHost.setChatCompactPopover(false); };
    hooks.redockChat = [this](Qt::DockWidgetArea area) {
      if (!w.chatDock || w.tearingDown) return;
      w.addDockWidget(area, w.chatDock);
      w.chatDock->setFloating(false);
      const bool horiz = area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea;
      if (w.chatDock->isVisible())
        w.resizeDocks({w.chatDock}, {chatOpenExtent(w.parts.chatDockHost.chatRestoreExtent[horiz], horiz)},
                      horiz ? Qt::Horizontal : Qt::Vertical);
      w.positionOverlayArrows();   // the chat's edge and the toast inset follow it
    };
    hooks.squeezeChat = [this, wide = 0](bool on) mutable {
      QSize& floor = w.parts.chatDockHost.chatNaturalMin;   // what every slide's end gives the dock back
      if (wide <= 0) wide = floor.width();
      floor.setWidth(on ? std::min(wide, NarrowLayout::CHAT_NARROW_MIN_W) : wide);
      if (w.chatDock && !w.parts.chatDockHost.chatAnim) w.chatDock->setMinimumWidth(floor.width());
    };
    w.narrow = std::make_unique<NarrowLayout>(ui, std::move(hooks));
    w.narrow->refresh();
  }

}  // namespace stencil::gui
