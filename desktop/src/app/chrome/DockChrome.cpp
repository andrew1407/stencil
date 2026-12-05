#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include <QDockWidget>
#include <QLayout>
#include "SelectedLineBar.hpp"
#include "ToastStack.hpp"
#include "mainWindowShared.hpp"
#include "theme.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "Notifications.hpp"
#include "SelectionPanel.hpp"
#include "windowMotion.hpp"   // chatOpenExtent
#include "../../support/dockGrip.hpp"
#include "iconMotionTypes.hpp"
#include "ChatDock.hpp"

#include <QStatusBar>
#include <QToolButton>

// Window chrome geometry: the overlay arrows, the dock grip, the chat edge and the toast inset.

namespace stencil::gui {

  namespace {
    // Raised over the window's own children, yet never over what floats above them: a dialog's blurred backdrop
    // (support/modal/ModalBackdrop.hpp), a toolbar popover (PopoverControllerExec.cpp) or a genie in flight.
    void raiseUnderBackdrop(QWidget* overlay) {
      overlay->raise();
      const QWidget* host = overlay->parentWidget();
      if (!host) return;
      static const QStringList above = {QStringLiteral("modalBackdrop"), QStringLiteral("popoverOverlay"),
                                        QStringLiteral("stencilModalGenie")};
      for (QObject* o : host->children())   // bottom first: under the lowest of them is under them all
        if (auto* top = qobject_cast<QWidget*>(o); top && top != overlay && top->isVisible()
                                                   && above.contains(top->objectName())) {
          overlay->stackUnder(top);
          return;
        }
    }
  }  // namespace

  // The panel re-opens from a floating chevron flush to the canvas' right edge — shown ONLY while the panel is hidden.
  void DockChrome::buildOverlayArrows() {
    hooks.tools->panelReopenBtn = new QToolButton(&w);
    hooks.tools->panelReopenBtn->setCursor(Qt::PointingHandCursor);
    hooks.tools->panelReopenBtn->setFocusPolicy(Qt::NoFocus);   // ditto: no focus halo over the canvas
    hooks.tools->panelReopenBtn->setFixedSize(PANEL_TOGGLE_BOX, PANEL_TOGGLE_BOX);   // same rounded square as the panel-header chevron
    hooks.tools->panelReopenBtn->setIconSize(QSize(PANEL_TOGGLE_GLYPH, PANEL_TOGGLE_GLYPH));
    hooks.tools->panelReopenBtn->setToolTip(QString("Show Last Line Points (%1)").arg(hooks.keys->value("togglePointsList", "Alt+X")));   // browser mainContent.js
    hooks.tools->panelReopenBtn->setObjectName(QStringLiteral("panelReopenBtn"));
    // Its angle is STATE — no icon-motion on hover.
    hooks.tools->panelReopenBtn->setProperty(NO_ICON_MOTION_PROPERTY, true);
    QObject::connect(hooks.tools->panelReopenBtn, &QToolButton::clicked, &w,
                     [this] { if (hooks.acts->panel) hooks.acts->panel->setChecked(true); });
    hooks.tools->panelReopenBtn->hide();
    // Over the separator strip, taking its drag as the chat's edge does (browser .panel-resizer).
    panelGrip = new DockEdgeOverlay(&w);
    panelGrip->setObjectName(QStringLiteral("panelGrip"));
    {
      const Palette pal = themePalette(resolveDark(hooks.settings->themeMode), hooks.settings->accentColor);
      panelGrip->setColors(pal.borderMain, pal.accent);
    }
    panelGrip->setAxis(Qt::Horizontal);
    panelGrip->setDragHandlers(
        [this] { if (hooks.selPanel()) panelGripStart = hooks.selPanel()->width(); },
        [this](const QPoint& d) {
          if (!hooks.selPanel()) return;
          const bool left = hooks.editor()->dockWidgetArea(hooks.selPanel()) == Qt::LeftDockWidgetArea;
          const int width = qMax(hooks.panelSlide->MIN_WIDTH, panelGripStart + (left ? d.x() : -d.x()));
          hooks.editor()->resizeDocks({hooks.selPanel()}, {width}, Qt::Horizontal);
        },
        {});
    panelGrip->setResetHandler([this] {
      if (!hooks.selPanel()) return;
      hooks.panelSlide->restoreWidth = hooks.panelSlide->DEFAULT_WIDTH;
      hooks.editor()->resizeDocks({hooks.selPanel()}, {hooks.panelSlide->DEFAULT_WIDTH}, Qt::Horizontal);
    });
    panelGrip->hide();
    // The chat dock's resize edge (browser .chat-resizer), same trick.
    chatEdge = new DockEdgeOverlay(&w);
    chatEdge->setObjectName(QStringLiteral("chatResizeEdge"));
    {
      const Palette pal = themePalette(resolveDark(hooks.settings->themeMode), hooks.settings->accentColor);
      chatEdge->setColors(pal.borderMain, pal.accent);
    }
    chatEdge->hide();
    // The drag (browser chat/dock.js beginResize): the grabbed extent plus the pointer's travel,
    // toward the window's centre, through the layout's own resize. A resize adopts the layout.
    chatEdge->setDragHandlers(
        [this] {
          if (!hooks.chatDock()) return;
          hooks.chatDockHost->setChatCompactPopover(false);
          hooks.chatDockHost->chatPlaced = true;   // a resize is a placement too
          const Qt::DockWidgetArea a = w.dockWidgetArea(hooks.chatDock());
          const bool horiz = a == Qt::LeftDockWidgetArea || a == Qt::RightDockWidgetArea;
          chatEdgeStart = horiz ? hooks.chatDock()->width() : hooks.chatDock()->height();
        },
        [this](const QPoint& d) {
          if (!hooks.chatDock()) return;
          const Qt::DockWidgetArea a = w.dockWidgetArea(hooks.chatDock());
          const bool horiz = a == Qt::LeftDockWidgetArea || a == Qt::RightDockWidgetArea;
          const int travel = a == Qt::LeftDockWidgetArea ? d.x() : a == Qt::RightDockWidgetArea ? -d.x()
                           : a == Qt::TopDockWidgetArea  ? d.y() : -d.y();
          const int extent = qMax(1, chatEdgeStart + travel);
          w.resizeDocks({hooks.chatDock()}, {extent}, horiz ? Qt::Horizontal : Qt::Vertical);
          hooks.chatDockHost->chatRestoreExtent[horiz] = extent;   // the layout applies it a beat later
        },
        {});
    chatEdge->setResetHandler([this] {
      if (!hooks.chatDock()) return;
      const Qt::DockWidgetArea a = w.dockWidgetArea(hooks.chatDock());
      const bool horiz = a == Qt::LeftDockWidgetArea || a == Qt::RightDockWidgetArea;
      hooks.chatDockHost->chatRestoreExtent[horiz] = 0;   // forgotten: it reopens at the default too
      w.resizeDocks({hooks.chatDock()}, {chatOpenExtent(0, horiz)}, horiz ? Qt::Horizontal : Qt::Vertical);
    });
    hooks.spinControlsPill(false);   // seed the pill's angle from the current toolbar state
    updatePanelReopenButton();
  }

  // Over the 9px separator strip (theme.cpp QMainWindow::separator); hidden with the panel, while it floats, and
  // through a slide, so it lands with the panel rather than ahead of it (browser: #fs-panel-resizer forms with the list).
  void DockChrome::positionPanelGrip() {
    if (!panelGrip || !hooks.selPanel()) return;
    const Qt::DockWidgetArea area = hooks.editor()->dockWidgetArea(hooks.selPanel());
    // Never ahead of the panel: not while its motes or its pour still stand for it (it showed first, alone).
    const bool on = !hooks.selPanel()->isHidden() && !hooks.selPanel()->isFloating() && !hooks.panelSlide->anim && !hooks.showCovered()
                    && !panelVeil && !panelCover && (area == Qt::RightDockWidgetArea || area == Qt::LeftDockWidgetArea);
    panelGrip->setVisible(on);
    if (!on) {
      panelGrip->setHot(false);
      return;
    }
    const QRect pr(hooks.selPanel()->mapTo(&w, QPoint(0, 0)), hooks.selPanel()->size());   // the overlay is the window's
    constexpr int SEP_W = DOCK_SEPARATOR_PX;   // the QSS QMainWindow::separator width
    panelGrip->setGeometry(area == Qt::LeftDockWidgetArea
                                ? QRect(pr.right() + 1, pr.top(), SEP_W, pr.height())
                                : QRect(pr.left() - SEP_W, pr.top(), SEP_W, pr.height()));
    raiseUnderBackdrop(panelGrip);
  }

  // The strip lies INSIDE the dock along the edge it is docked by (browser .chat-resizer): the
  // dock's inner paddings are wider, so it covers no content; the page gap is the separator's.
  void DockChrome::positionChatEdge() {
    if (!chatEdge || !hooks.chatDock()) return;
    const bool on = hooks.chatDock()->isVisible() && !hooks.chatDock()->isFloating() && !hooks.fullscreen->state.active && !hooks.showCovered();
    if (!on) {
      chatEdge->hide();
      chatEdge->setHot(false);
      return;
    }
    const QRect r = hooks.chatDock()->geometry();
    constexpr int T = DockEdgeOverlay::THICKNESS;
    QRect band;
    switch (w.dockWidgetArea(hooks.chatDock())) {
      case Qt::LeftDockWidgetArea:   band = QRect(r.right() + 1 - T, r.top(), T, r.height()); break;
      case Qt::RightDockWidgetArea:  band = QRect(r.left(), r.top(), T, r.height()); break;
      case Qt::TopDockWidgetArea:    band = QRect(r.left(), r.bottom() + 1 - T, r.width(), T); break;
      case Qt::BottomDockWidgetArea: band = QRect(r.left(), r.top(), r.width(), T); break;
      default: chatEdge->hide(); return;
    }
    chatEdge->setAxis(band.height() > band.width() ? Qt::Horizontal : Qt::Vertical);
    // Placed BEFORE it shows: a widget shown at its old box under the pointer takes an Enter.
    chatEdge->setGeometry(band);
    chatEdge->show();
    raiseUnderBackdrop(chatEdge);
  }

  // The stack hangs off the WINDOW's bottom-left, so it is told to clear the status bar's coord readout.
  void DockChrome::syncToastInset() {
    // Late dock signals during ~MainWindow land after the layout died.
    if (hooks.tearingDown() || !hooks.notify()) return;
    // findChild, not statusBar() — the accessor lazily CREATES the empty strip this window deliberately doesn't keep.
    const QWidget* bar = w.findChild<QStatusBar*>();
    int bottom = bar && bar->isVisible() ? bar->height() : 0;
    int left = 0;
    // A docked chat panel owns its corner: the stack moves beside or above it.
    if (hooks.chatDock() && hooks.chatDock()->isVisible() && !hooks.chatDock()->isFloating()) {
      const Qt::DockWidgetArea area = w.dockWidgetArea(hooks.chatDock());
      if (area == Qt::LeftDockWidgetArea) left = hooks.chatDock()->width();   // the gap is the stack's own
      else if (area == Qt::BottomDockWidgetArea) bottom += hooks.chatDock()->height() + 8;
    }
    hooks.notify()->toasts()->setLeftInset(left);
    hooks.notify()->toasts()->setBottomInset(bottom);
  }


  void DockChrome::whenSelectedLineSettled(QObject* ctx, std::function<void()> done, std::function<void()> reopened) {
    if (!barSlot) return done();
    // DeleteWhenStopped: ended (the dock hidden), or cut short by a run of its own.
    QObject::connect(barSlot, &QObject::destroyed, ctx, [this, ctx, done, reopened] {
      if (selectedLineClosing()) return whenSelectedLineSettled(ctx, done, reopened);
      if (!hooks.selectedLineDock() || !hooks.selectedLineDock()->isVisible()) return done();
      if (reopened) reopened();
    });
  }

  int DockChrome::selectedLineSpace() const {
    QDockWidget* dock = hooks.selectedLineDock();
    return dock && dock->isVisible() && !selectedLineClosing() ? dock->height() : 0;
  }

  void DockChrome::setInfoGap(bool on) {
    if (QLayout* lay = hooks.tools->imageInfoHost ? hooks.tools->imageInfoHost->layout() : nullptr) {
      const QMargins m = lay->contentsMargins();
      // A skin that frames the toolbar leaves its own 12px under the box (browser .controls-wrapper margin-bottom).
      lay->setContentsMargins(m.left(), on && support::skinTraits().pagePadPx == 0 ? 8 : 0, m.right(), m.bottom());
      lay->activate();   // the row stands at its new place on the frame the dock starts moving
    }
  }

  // Qt's dock layout sizes a dock from its bar's hint, not the fixed height the bar asserts: a bar wrapped to two rows
  // was cut to one, and back to a row left a gap (user report). So an open dock is held at the bar's own height.
  int DockChrome::selectedLineFit() const { return hooks.selectedLineBar() ? hooks.selectedLineBar()->height() : 0; }

  void DockChrome::fitSelectedLineDock() {
    QDockWidget* dock = hooks.selectedLineDock();
    const int want = selectedLineFit();
    if (!dock || !dock->isVisible() || barSlot || want <= 0) return;
    dock->setFixedHeight(want);
  }
}  // namespace stencil::gui
