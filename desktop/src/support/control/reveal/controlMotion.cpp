#include "controlMotion.hpp"
#include "controlReveal.hpp"
#include "edgeFlight.hpp"

#include "../../dust/dustTunings.hpp"
#include "../../motion/DisintegrateOverlay.hpp"
#include "../../motionPrefs.hpp"

#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QSizePolicy>
#include <QWidget>

namespace stencil::gui {

  namespace {
    // As the browser's PAIR_ROW throws: a list row's fell below the window, a shorter one kept its grid; its
    // motes 4px, where a list row's 7px read as coarse over a short row (user reports).
    constexpr double ROW_THROW = 0.55;
    constexpr int ROW_MOTE_PX = 4;
  }  // namespace

  DisintegrateOverlay* rowDustCloud(QWidget* host, const QPixmap& shot, const QRect& at, bool gather, double pace) {
    int cols = 0, rows = 0;
    DisintegrateOverlay::dustGrid(at.size(), ROW_MOTE_PX, DisintegrateOverlay::DUST_MAX_CELLS, &cols, &rows);
    return DisintegrateOverlay::overPixmaps(shot, QPixmap(), at, host,
                                            gather ? DisintegrateOverlay::Sweep::GATHER : DisintegrateOverlay::Sweep::FALL,
                                            cols, rows, qRound(CANVAS_DUST_MS / pace), ROW_THROW);
  }

  bool showControl(QWidget* c, bool show, bool animate, QWidget* view) {
    if (!c) return false;
    QSizePolicy keep = c->sizePolicy();
    if (!keep.retainSizeWhenHidden()) { keep.setRetainSizeWhenHidden(true); c->setSizePolicy(keep); }
    if (c->isHidden() != show) return false;
    if (!view) view = c->window();
    if (!animate || !view->isVisible() || support::motionReduced()) { c->setVisible(show); return true; }
    const QRect r(c->mapTo(view, QPoint()), c->size());
    if (!show) {
      const QPixmap whole = edgeShot(c), own = ctl::groupShot(c);
      c->hide();
      if (!edgeAway(view, whole, r, 1.0, Qt::RightEdge)) rowDustCloud(view, own, r, false);
      return true;
    }
    c->show();
    const QPixmap whole = edgeShot(c), own = ctl::groupShot(c);
    QGraphicsOpacityEffect* veil = veilBehindDust(c);   // the flight or the cloud is the control until it lands
    const auto lift = liftVeil(c, veil);
    if (edgeIn(view, whole, r, lift, 1.0, Qt::RightEdge)) return true;
    DisintegrateOverlay* fx = rowDustCloud(view, own, r, true);
    if (!fx) { lift(); return true; }
    QObject::connect(fx, &QObject::destroyed, c, lift);
    return true;
  }

}  // namespace stencil::gui
