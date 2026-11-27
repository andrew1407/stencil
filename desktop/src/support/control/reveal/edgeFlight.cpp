#include "edgeFlight.hpp"

#include "modeGhost.hpp"
#include "../../genie/GenieGhost.hpp"
#include "../../menu/popupSlide.hpp"   // POPUP_GENIE_MS
#include "../../motionPrefs.hpp"

#include <algorithm>

#include <QPointer>
#include <QTimer>
#include <memory>
#include <utility>
#include <vector>

namespace stencil::gui {

  namespace {
    // The 2x16 strip on the viewport's left (or right) edge, level with the row's middle (browser leftHome), global.
    QRect edgeHome(QWidget* view, const QRect& r, Qt::Edge edge) {
      const QPoint o = view->mapToGlobal(QPoint(0, 0));
      return QRect(o.x() + (edge == Qt::RightEdge ? view->width() - 3 : 1), o.y() + std::max(0, r.center().y() - 8), 2, 16);
    }

    bool fly(QWidget* view, const QPixmap& shot, const QRect& r, bool in, std::function<void()> done, double pace, Qt::Edge edge) {
      if (!view || shot.isNull() || !r.isValid()) return false;
      if (support::isSlideMotionOk())
        return support::genie::fly(view, shot, QRect(view->mapToGlobal(r.topLeft()), r.size()), edgeHome(view, r, edge),
                                   in, /*asWindow=*/false, std::move(done), edgeFlightMs(pace));
      return playModeGhost(view, shot, r, view->rect(), in, Qt::Horizontal, edgeFlightMs(pace), std::move(done),
                           /*pill=*/false, /*slideAlways=*/true, QEasingCurve::OutCubic, edge == Qt::RightEdge);
    }
  }  // namespace

  QPixmap edgeShot(QWidget* w) {
    QWidget* top = w->window();
    return top->grab(QRect(w->mapTo(top, QPoint()), w->size()));
  }

  namespace {
    constexpr const char* LEAVING = "stencilEdgeLeaving";   // on the window: its rows still moving others
    constexpr int SETTLE_CAP_MS = 2000;

    // How many of the window's rows still move others, and what waits for them to stop.
    struct Leaving : QObject {
      using QObject::QObject;
      int count = 0;
      std::vector<std::function<void()>> waiting;
    };

    Leaving* leavingOn(QWidget* top, bool make) {
      if (auto* found = top->findChild<QObject*>(QLatin1String(LEAVING), Qt::FindDirectChildrenOnly))
        return static_cast<Leaving*>(found);
      if (!make) return nullptr;
      auto* l = new Leaving(top);
      l->setObjectName(QLatin1String(LEAVING));
      return l;
    }
  }  // namespace

  void noteLeaving(QWidget* w, int ms) {
    QWidget* top = w ? w->window() : nullptr;
    if (!top || ms <= 0) return;
    Leaving* l = leavingOn(top, true);
    ++l->count;
    QTimer::singleShot(ms, l, [l] {
      if (--l->count > 0) return;
      l->count = 0;
      for (const auto& fn : std::exchange(l->waiting, {})) fn();
    });
  }

  // At once while none moves; else when the last stops, or SETTLE_CAP_MS on, whichever is first.
  void whenSettled(QWidget* w, std::function<void()> fn) {
    QWidget* top = w ? w->window() : nullptr;
    Leaving* l = top ? leavingOn(top, false) : nullptr;
    if (!top) return;
    if (!l || l->count <= 0) return fn();
    auto once = std::make_shared<std::function<void()>>(std::move(fn));
    const auto run = [once] { if (auto f = std::exchange(*once, nullptr)) f(); };
    l->waiting.push_back(run);
    QTimer::singleShot(SETTLE_CAP_MS, l, run);
  }

  int edgeFlightMs(double pace) {
    return qRound((support::isSlideMotionOk() ? support::POPUP_GENIE_MS : MODE_ROW_MS) / std::max(0.1, pace));
  }

  bool edgeAway(QWidget* view, const QPixmap& shot, const QRect& r, double pace, Qt::Edge edge) {
    return fly(view, shot, r, false, {}, pace, edge);
  }

  bool edgeIn(QWidget* view, const QPixmap& shot, const QRect& r, std::function<void()> landed, double pace, Qt::Edge edge) {
    return fly(view, shot, r, true, std::move(landed), pace, edge);
  }

}  // namespace stencil::gui
