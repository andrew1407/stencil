// Sliding's picture for the side panel and the toolbar rows: it pours out of the toggle that opened them and
// back into it (support/genie) while their place slides open or shut on the same clock. Browser twin:
// ui/motion/control/tips.js pourFold; the docked chat's pour is ChatDockHostPour.cpp.
#include "MainWindow.hpp"
#include "DockChrome.hpp"
#include "SelectionPanel.hpp"
#include "pourEdges.hpp"
#include "cardSlide.hpp"
#include "../../support/genie/GenieGhost.hpp"
#include "../../support/genie/SurfaceCover.hpp"
#include "../../support/skin/widgetKind.hpp"
#include "../../support/motionPrefs.hpp"

#include <QCoreApplication>
#include <QCursor>
#include <QGraphicsOpacityEffect>
#include <QHash>
#include <QImage>
#include <QLayout>
#include <QScrollArea>
#include <QToolBar>
#include <QToolButton>

#include <algorithm>

namespace stencil::gui {

  namespace {
    // The background the picture shows in its bottom-left corner, where no control sits.
    QWidget* coverOf(QWidget* surface, const QPixmap& shot) {
      const QImage px = shot.copy(std::min(3, shot.width() - 1), std::max(0, shot.height() - 4), 1, 1).toImage();
      return support::genie::fillCover(surface, px.pixelColor(0, 0));
    }
    // The fullscreen canvas ground: the commonest colour down the viewport's right edge, inside its hairline;
    // one pixel read the chevron or a hint that sits over the ground there.
    QColor groundOf(QWidget& win, const QWidget* view) {
      const QPoint at = view->mapTo(&win, QPoint(std::max(0, view->width() - 9), 0));
      const QImage col = win.grab(QRect(at, QSize(1, view->height()))).toImage();
      QHash<QRgb, int> seen;
      QRgb best = 0;
      for (int y = 0; y < col.height(); ++y)
        if (++seen[col.pixel(0, y)] > seen.value(best)) best = col.pixel(0, y);
      return QColor::fromRgb(best);
    }
    // A 24×2 strip just past the edge at `v` along it, so the picture flows straight out through it, never up a corner.
    using EdgeStrip = QRect (*)(const QRect&, int);
    constexpr EdgeStrip EDGE_STRIPS[] = {[](const QRect& r, int v) { return QRect(v - 12, r.top() - 2, 24, 2); },
                                         [](const QRect& r, int v) { return QRect(v - 12, r.bottom() + 1, 24, 2); },
                                         [](const QRect& r, int v) { return QRect(r.left() - 2, v - 12, 2, 24); },
                                         [](const QRect& r, int v) { return QRect(r.right() + 1, v - 12, 2, 24); }};
    // edgePoint where the pointer crosses that edge: fullscreen's reveals pour from the pointer, the
    // top strip at its x and a side list at its y (browser fullscreen/panels.js edgeHome).
    QRect pointerOnEdge(const QRect& at, Qt::DockWidgetArea edge) {
      const QPoint c = QCursor::pos();
      const int k = edgeIndex(edge);
      const bool isAcross = k < 2;
      const int lo = isAcross ? at.left() + 12 : at.top() + 12, hi = isAcross ? at.right() - 12 : at.bottom() - 12;
      return EDGE_STRIPS[k](at, std::clamp(isAcross ? c.x() : c.y(), lo, std::max(lo, hi)));
    }
  }  // namespace

  void DockChrome::settleFoldLayout() {
    for (int pass = 0; pass < 3; ++pass) {
      QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
      if (hooks.editor() && hooks.editor()->layout()) hooks.editor()->layout()->activate();
      if (w.layout()) w.layout()->activate();
    }
  }

  void DockChrome::releaseBarsVeils() {
    for (const QPointer<QWidget>& cover : barsCovers) delete cover.data();
    barsCovers.clear();
  }

  // The veil must never outlive the flight, or an interrupted slide leaves an invisible panel.
  void DockChrome::releasePanelVeil() {
    delete panelCover.data();
    delete cardSlide.data();
    if (hooks.selPanel())   // the parts a pour froze under its cover paint again
      for (QWidget* part : {hooks.selPanel()->titleBarWidget(), hooks.selPanel()->widget()}) if (part) part->setUpdatesEnabled(true);
    if (panelVeil && hooks.selPanel() && hooks.selPanel()->graphicsEffect() == panelVeil) hooks.selPanel()->setGraphicsEffect(nullptr);
    panelVeil = nullptr;
    positionPanelGrip();   // its handle comes with it, never before
  }

  // The points panel as it stands, its title strip and card, never the column below it (browser coordFold.js);
  // fullscreen's panel hangs over the canvas whole.
  QRect DockChrome::panelCard() const { return hooks.fullscreen->state.active ? hooks.selPanel()->rect() : support::frameBoxOf(hooks.selPanel()); }

  bool DockChrome::pourPanel(bool shouldShow, int full, int ms) {
    if (!support::isSlideMotionOk() || !hooks.selPanel()) return false;
    QWidget* panel = hooks.selPanel();
    if (shouldShow) { panel->setFixedWidth(full); settleFoldLayout(); }   // photographed as it will stand
    const QRect card = panelCard();   // the card flies, never the column below it (user report)
    const QPixmap whole = windowShot(w, panel);
    const qreal k = whole.devicePixelRatio();
    const QPixmap shot = whole.copy(QRectF(QPointF(card.topLeft()) * k, QSizeF(card.size()) * k).toRect());
    const QRect at(panel->mapToGlobal(card.topLeft()), card.size());
    if (shot.isNull() || !at.isValid()) return false;
    const bool isRight = hooks.editor()->dockWidgetArea(hooks.selPanel()) != Qt::LeftDockWidgetArea;
    if (!shouldShow) positionPanelReopenButton();   // the chevron's landing, before it shows
    const Qt::DockWidgetArea edge = isRight ? Qt::RightDockWidgetArea : Qt::LeftDockWidgetArea;
    const QRect crossed = hooks.fullscreen->state.active ? pointerOnEdge(at, edge) : QRect();   // read once: the landing never chases the pointer
    // A strip just past the panel's outer edge, level with the chevron (browser panel/coordFold.js edgeHome):
    // the column folds sideways into it, never at the chevron itself, which sits over the panel.
    const auto home = [this, at, isRight, crossed] {
      if (crossed.isValid()) return crossed;
      const QRect r = globalRectOf(hooks.tools->panelReopenBtn);
      const int y = r.isValid() ? r.top() : at.top(), h = r.isValid() ? std::max(2, r.height()) : 24;
      return QRect(isRight ? at.right() + 1 : at.left() - 2, y, 2, h);
    };
    // In fullscreen the panel hangs over the canvas ground: its opening space wears that ground, so only the picture flies.
    panelCover = !fsBefore.isNull() ? support::genie::besideCover(hooks.editor(), hooks.scroll(), isRight ? Qt::RightDockWidgetArea : Qt::LeftDockWidgetArea, fsBefore)
               : hooks.fullscreen->state.active && hooks.scroll() ? support::genie::fillCover(panel, groundOf(w, hooks.scroll()->viewport())) : coverOf(panel, whole);
    if (panelCover && !hooks.fullscreen->state.active && fsBefore.isNull()) panelCover->setGeometry(card);   // over the card alone
    // Under its cover the panel is unseen: it stops repainting under each frame of the picture (30 a flight), back on landing.
    for (QWidget* part : {hooks.selPanel()->titleBarWidget(), hooks.selPanel()->widget()}) if (part) part->setUpdatesEnabled(false);
    const auto land = [this, shouldShow] { if (shouldShow) releasePanelVeil(); };
    return support::genie::fly(&w, shot, at, home(), shouldShow, /*asWindow=*/false, land, ms + support::genie::SPACE_TAIL_MS);
  }

  bool DockChrome::pourBars(const QList<QToolBar*>& bars, bool shouldShow, int ms) {
    if (!support::isSlideMotionOk() || bars.isEmpty()) return false;
    QRect local;
    for (QToolBar* b : bars)
      if (b->isVisible() && b->height() > 0) local |= QRect(b->mapTo(&w, QPoint(0, 0)), b->size());
    if (local.width() < 8 || local.height() < 8) return false;
    const QPixmap shot = w.grab(local);
    if (shot.isNull()) return false;
    const QRect at(w.mapToGlobal(local.topLeft()), local.size());
    releaseBarsVeils();
    const QColor ground = hooks.fullscreen->state.active && hooks.scroll() ? groundOf(w, hooks.scroll()->viewport()) : QColor();
    for (QToolBar* b : bars)   // fullscreen: the ground the rows hang over, as the panel's cover
      barsCovers.append(ground.isValid() ? support::genie::fillCover(b, ground) : coverOf(b, shot));
    const QRect crossed = hooks.fullscreen->state.active ? pointerOnEdge(at, Qt::TopDockWidgetArea) : QRect();
    const auto home = [this, at, crossed] {
      if (crossed.isValid()) return crossed;
      const QRect r = hooks.tools->controlsPill && hooks.tools->controlsPill->isVisible() ? globalRectOf(hooks.tools->controlsPill) : QRect();
      return r.isValid() ? r : edgePoint(at, Qt::TopDockWidgetArea);
    };
    const auto land = [this, shouldShow] { if (shouldShow) releaseBarsVeils(); };
    return support::genie::fly(&w, shot, at, home(), shouldShow, /*asWindow=*/false, land, ms + support::genie::SPACE_TAIL_MS);
  }

}  // namespace stencil::gui
