// The unpinned chat and the surface it comes with (the tool rows on top, the panel on the right) as ONE picture:
// both switch at once, and a single flight — Sliding's pour, or one dust cloud — carries the pair from the window
// edge and back, on one clock. Browser twin: js/ui/fullscreen/zones.js flightOf over panels.js unionBox.
#include "ChatFullscreen.hpp"
#include "ChatDock.hpp"
#include "PanelSlide.hpp"
#include "windowMotion.hpp"   // foldOutMs
#include "../../support/genie/GenieGhost.hpp"
#include "../../support/genie/SurfaceCover.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/motionPrefs.hpp"

#include <QCoreApplication>
#include <QCursor>
#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QMainWindow>

#include <algorithm>

namespace stencil::gui {

  namespace {
    Qt::DockWidgetArea areaOf(FsChat::Side side) {
      switch (side) {
        case FsChat::Side::TOP: return Qt::TopDockWidgetArea;
        case FsChat::Side::LEFT: return Qt::LeftDockWidgetArea;
        case FsChat::Side::BOTTOM: return Qt::BottomDockWidgetArea;
        default: return Qt::RightDockWidgetArea;
      }
    }
    // Sliding's home: a 24×2 strip just past the group's outer edge where the pointer crossed it (GLOBAL), the
    // same strip each part pours from alone (DockChromePour pointerOnEdge).
    QRect edgeHome(const QRect& at, Qt::DockWidgetArea edge, const QPoint& c) {
      const bool across = edge == Qt::TopDockWidgetArea || edge == Qt::BottomDockWidgetArea;
      const int lo = (across ? at.left() : at.top()) + 12, hi = std::max(lo, (across ? at.right() : at.bottom()) - 12);
      const int v = std::clamp(across ? c.x() : c.y(), lo, hi);
      if (edge == Qt::TopDockWidgetArea) return QRect(v - 12, at.top() - 2, 24, 2);
      if (edge == Qt::BottomDockWidgetArea) return QRect(v - 12, at.bottom() + 1, 24, 2);
      if (edge == Qt::LeftDockWidgetArea) return QRect(at.left() - 2, v - 12, 2, 24);
      return QRect(at.right() + 1, v - 12, 2, 24);
    }
    void settleLayout(QMainWindow* window) {
      for (int pass = 0; pass < 3; ++pass) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        if (window->layout()) window->layout()->activate();
      }
    }
  }  // namespace

  bool ChatFullscreen::flyGroup(FsChat::Side side, bool show) {
    const bool pour = support::isSlideMotionOk(), dust = !pour && support::isDustMotionOk();
    if (!dock || !hooks.partners || !hooks.snapPartners) return false;
    QList<QWidget*> parts = hooks.partners(side);
    parts.prepend(dock);
    const auto unionRect = [this, &parts] {
      QRect r;
      for (QWidget* s : parts) if (s && s->isVisible() && !s->size().isEmpty()) r |= QRect(s->mapTo(window, QPoint(0, 0)), s->size());
      return r;
    };
    // The picture the pair comes in over (it keeps its place, OverlayScrollArea): worn by the pair while it lands.
    const QPixmap before = show && (pour || dust) ? window->grab() : QPixmap();
    QWidget* view = window->findChild<QWidget*>(QStringLiteral("canvasViewport"));
    if (show) {
      away = false;
      hooks.setShown(true, false);
      hooks.snapPartners(side, true);
      settleLayout(window);
    }
    // An opening is photographed as it will stand; a leave as it stands, before it goes.
    const QRect local = unionRect();
    const bool flies = (pour || dust) && local.width() >= 8 && local.height() >= 8;
    const QPixmap shot = flies ? window->grab(local) : QPixmap();
    if (!show) {
      away = true;
      leaving.setRemainingTime(foldOutMs(side == FsChat::Side::TOP));
      hooks.setShown(false, false);
      hooks.snapPartners(side, false);
    }
    if (shot.isNull()) return true;   // switched together; the motion is off, or nothing measured to fly
    // The panel's handle is its own overlay: it waits for the pair to land rather than standing there first.
    QPointer<QWidget> grip = show ? window->findChild<QWidget*>(QStringLiteral("panelGrip")) : nullptr;
    const bool gripUp = grip && grip->isVisible();
    if (gripUp) grip->hide();
    const auto gripBack = [grip, gripUp] { if (grip && gripUp) grip->show(); };
    const PanelFoldClocks& clocks = panelFoldClocks();
    const int ms = show ? clocks.panelInMs : clocks.panelOutMs;
    const Qt::DockWidgetArea edge = areaOf(side);
    if (pour) {
      // Under the picture it covers the opened pair is unseen until its own picture lands on it.
      QList<QPointer<QWidget>> covers;
      if (show) covers << support::genie::besideCover(window, view, edge, before);
      const auto land = [covers, gripBack] { for (const QPointer<QWidget>& c : covers) delete c.data(); gripBack(); };
      const QRect at(window->mapToGlobal(local.topLeft()), local.size());
      if (!support::genie::fly(window, shot, at, edgeHome(at, edge, fs.pointer.value_or(QCursor::pos())), show, /*asWindow=*/false, land, ms)) land();
      return true;
    }
    QPointer<DisintegrateOverlay> fx = DisintegrateOverlay::overSurface(
        shot, local, window, dockAwayPoint(local, edge), show, show ? clocks.dustInMs : clocks.dustOutMs,
        dock->palette().color(QPalette::WindowText));
    if (fx) connect(fx, &QObject::destroyed, window, gripBack);
    else gripBack();
    // The motes ARE the pair while they gather: its room wears the picture under it until the cloud's own end.
    if (fx && show) {
      QPointer<QWidget> cover(support::genie::besideCover(window, view, edge, before));
      fx->raise();
      connect(fx, &QObject::destroyed, window, [cover] { delete cover.data(); });
    }
    return true;
  }

}  // namespace stencil::gui
