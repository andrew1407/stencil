#pragma once
// True overlay scrollbars for the canvas viewport; browser parity: js/ui/canvas/scrollbars.js.
// theme.cpp's QScrollBar stylesheet turns off Qt's native transient mode app-wide, and
// QAbstractScrollArea then shrinks the viewport to make room on every re-layout. So the base
// class's own bars are switched off for good - they stay the scroll MODEL that wheel/keyboard/
// setValue drive - and two plain QScrollBars owned here mirror them over the full viewport.
#include "PillScrollBars.hpp"  // ScrollBarPill: the painted thumb

#include <QEvent>
#include <QScrollArea>
#include <QScrollBar>

#include <functional>

namespace stencil::gui {

  class OverlayScrollArea : public QScrollArea {
   public:
    explicit OverlayScrollArea(QWidget* parent = nullptr) : QScrollArea(parent) {
      setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      vBar = new QScrollBar(Qt::Vertical, this);
      hBar = new QScrollBar(Qt::Horizontal, this);
      // Painted as pills (thin grey thumb, accent + a swell under the pointer) like every
      // other bar in the app — support/control/PillScrollBars.hpp; the theme feeds the colours.
      ScrollBarPill::adopt(vBar);
      ScrollBarPill::adopt(hBar);
      mirror(verticalScrollBar(), vBar);
      mirror(horizontalScrollBar(), hBar);
    }

    // The visible, floating bar for an axis. horizontalScrollBar()/verticalScrollBar() stay
    // the model (value/range); these are what the user hovers and drags.
    QScrollBar* overlayBar(Qt::Orientation o) const { return o == Qt::Vertical ? vBar : hBar; }
    // While `over()` holds (fullscreen's rows, panel or unpinned chat in over the canvas), the picture keeps the place
    // it had in the view they took room from, as the browser's overlays leave it (it jumped by their size).
    void setHeldUnder(std::function<bool()> over) { heldUnder = std::move(over); }
    // Where the picture rests, read now while nothing is over it: a move with no resize (a chat docked on top) left
    // the last relayout's place stale, and the first reveal held the picture there, a little off (user report).
    void noteRest() { if (viewport() && (!heldUnder || !heldUnder())) rest = QRect(viewport()->mapToGlobal(QPoint(0, 0)), viewport()->size()); }

    // Recomputes bar visibility/geometry. Range changes and area resizes call it themselves;
    // MainWindow also calls it after a zoom (revealCanvasScrollbars) as a backstop.
    void relayout() {
      if (!viewport()) return;
      fitLooseWidget();
      const QRect vp = viewport()->geometry();
      const bool showV = verticalScrollBar()->maximum() > verticalScrollBar()->minimum();
      const bool showH = horizontalScrollBar()->maximum() > horizontalScrollBar()->minimum();
      const int vw = vBar->sizeHint().width();
      const int hh = hBar->sizeHint().height();
      // Each bar stops short of the other's corner, as the browser's do.
      vBar->setGeometry(vp.right() - vw + 1, vp.top(), vw, vp.height() - (showH ? hh : 0));
      hBar->setGeometry(vp.left(), vp.bottom() - hh + 1, vp.width() - (showV ? vw : 0), hh);
      vBar->setVisible(showV);
      hBar->setVisible(showH);
      vBar->raise();
      hBar->raise();
      holdPicture();
    }

   protected:
    bool event(QEvent* e) override {
      const bool handled = QScrollArea::event(e);
      if (e->type() == QEvent::Resize || e->type() == QEvent::LayoutRequest ||
          e->type() == QEvent::Show)
        relayout();
      return handled;
    }

   private:
    void holdPicture() {
      QWidget* w = widget();
      if (!w || !viewport()) return;
      const QRect vp(viewport()->mapToGlobal(QPoint(0, 0)), viewport()->size());
      if (!heldUnder || !heldUnder()) { rest = vp; return; }
      if (rest.isEmpty()) return;
      const QPoint origin = viewport()->mapFromGlobal(rest.topLeft()), was = w->pos();
      const int x = w->width() <= rest.width() ? origin.x() + (rest.width() - w->width()) / 2 : was.x() - (vp.left() - rest.left());
      const int y = w->height() <= rest.height() ? origin.y() + (rest.height() - w->height()) / 2 : was.y() - (vp.top() - rest.top());
      if (QPoint(x, y) != was) w->move(x, y);
    }

    // A widget not locked to a size (the empty canvas; an image fixes it) takes its baseSize but never
    // more than the view, so a short view shows it whole instead of scrolling to the rest of it.
    void fitLooseWidget() {
      QWidget* w = widget();
      if (!w || w->minimumSize() == w->maximumSize() || w->baseSize().isEmpty()) return;
      const QSize want = w->baseSize().boundedTo(viewport()->size()).expandedTo(w->minimumSize());
      if (w->size() != want) w->resize(want);
    }

    // Two-way value sync; range/steps flow model → view only. A mirrored setValue of an
    // unchanged value emits nothing, so the pair can't ping-pong.
    void mirror(QScrollBar* model, QScrollBar* view) {
      auto copyRange = [this, model, view] {
        view->setRange(model->minimum(), model->maximum());
        view->setPageStep(model->pageStep());
        view->setSingleStep(model->singleStep());
        view->setValue(model->value());
        relayout();
      };
      copyRange();
      connect(model, &QScrollBar::rangeChanged, view, copyRange);
      connect(model, &QScrollBar::valueChanged, view, &QScrollBar::setValue);
      connect(view, &QScrollBar::valueChanged, model, &QScrollBar::setValue);
    }

    QScrollBar* vBar = nullptr;
    QScrollBar* hBar = nullptr;
    std::function<bool()> heldUnder;
    QRect rest;   // the view (GLOBAL) as it stood with nothing over it
  };

}  // namespace stencil::gui
