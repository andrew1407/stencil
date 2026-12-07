#pragma once
// Scroll reveal: the desktop port of browser/js/ui/motion.js .reveal-item. Opacity is a
// pure function of where an item sits in the viewport — no timer, no MOC.
#include <QEvent>
#include <QGraphicsOpacityEffect>

#include "DissolveEffect.hpp"
#include <QObject>
#include <QPoint>
#include <QRect>
#include <QScrollArea>
#include <QScrollBar>
#include <QWidget>
#include <QtGlobal>

#include <algorithm>

namespace stencil::gui {

  // Fade band per viewport edge, px. A real band at the top, a token one at the bottom:
  // the transcript's NEWEST card is pinned flush there and must not read as dimmed.
  inline constexpr int REVEAL_TOP_BAND_PX = 64;
  inline constexpr int REVEAL_BOTTOM_BAND_PX = 16;
  // Browser .reveal-item: 0.18.
  inline constexpr double REVEAL_MIN_OPACITY = 0.18;
  // Browser REVEAL_MAX_VISIBLE_DISSOLVE: a row you can still see WHOLE never dissolves
  // away completely (a 29px card inside a 64px band would vanish while on screen).
  inline constexpr double REVEAL_MAX_VISIBLE_DISSOLVE = 0.75;

  // 0 while wholly on screen, rising with the CLIPPED share, 1 once gone. Only the part
  // the viewport already cuts off dissolves — legibility first. Mirrors surface/motion.js. Pure.
  inline double revealDissolve(int top, int bottom, int viewH) {
    const int h = bottom - top;
    if (viewH <= 0 || h <= 0) return 0.0;
    const int visible = std::max(0, std::min(bottom, viewH) - std::max(top, 0));
    return 1.0 - static_cast<double>(visible) / h;
  }

  // NOT revealDissolve: a card TALLER than the viewport is clipped by definition and
  // would sit permanently speckled. Browser reveal.js revealGrain. Pure.
  inline double revealGrain(int top, int bottom, int viewH) {
    const int h = bottom - top;
    if (viewH <= 0 || h <= 0) return 0.0;
    const int visible = std::max(0, std::min(bottom, viewH) - std::max(top, 0));
    return 1.0 - static_cast<double>(visible) / std::min(h, viewH);
  }

  // Overlap with the clear box, ramped from REVEAL_MIN_OPACITY to 1.0. Measuring the
  // OVERLAP keeps a short row flush to the bottom edge readable. Pure.
  inline double revealOpacity(int top, int bottom, int viewH,
                              int topBand = REVEAL_TOP_BAND_PX,
                              int bottomBand = REVEAL_BOTTOM_BAND_PX) {
    if (viewH <= 0 || bottom <= top) return 1.0;
    if (bottom <= 0 || top >= viewH) return REVEAL_MIN_OPACITY;   // fully out of view
    const int clearTop = topBand, clearBottom = viewH - bottomBand;
    if (clearBottom <= clearTop) return 1.0;   // viewport too short to have bands at all
    const int overlap = std::max(0, std::min(bottom, clearBottom) - std::max(top, clearTop));
    // Capped by the box's own height: a TALLER item counts as fully revealed once it fills it.
    const int den = std::min(bottom - top, clearBottom - clearTop);
    const double frac = std::min(1.0, static_cast<double>(overlap) / den);
    return REVEAL_MIN_OPACITY + frac * (1.0 - REVEAL_MIN_OPACITY);
  }

  // `itemRect` is the delegate's option.rect (viewport coords). Null viewport = no fade.
  inline double revealOpacityForItem(const QWidget* viewport, const QRect& itemRect) {
    return revealOpacity(itemRect.top(), itemRect.bottom() + 1, viewport ? viewport->height() : 0);
  }

  // Null viewport = no dissolve.
  inline double revealDissolveForItem(const QWidget* viewport, const QRect& itemRect) {
    return revealDissolve(itemRect.top(), itemRect.bottom() + 1, viewport ? viewport->height() : 0);
  }

  // Attach once; re-applies on every scroll, resize and layout change. A child opts OUT
  // for its entrance via "stencilEntering" — two writers on one effect would flicker.
  class ScrollReveal : public QObject {
   public:
    static constexpr const char* ENTERING_PROPERTY = "stencilEntering";
    // …and permanently via "stencilRevealExempt": floating chrome pinned at the edge.
    static constexpr const char* EXEMPT_PROPERTY = "stencilRevealExempt";

    // smoothPx > 0: text rows take a plain wipe over that band, no grain (browser observeReveal `smooth`).
    explicit ScrollReveal(QScrollArea* area, int smoothPx = 0) : QObject(area), area(area), smoothPx(smoothPx) {
      if (!this->area) return;
      connect(this->area->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { apply(); });
      connect(this->area->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this] { apply(); });
      if (this->area->viewport()) this->area->viewport()->installEventFilter(this);
      if (this->area->widget()) this->area->widget()->installEventFilter(this);
      apply();
    }

    void apply() {
      if (!area || !area->widget() || !area->viewport()) return;
      QWidget* content = area->widget();
      const int viewH = area->viewport()->height();
      // A transcript that fits its viewport has no edges to dissolve at.
      const bool scrollable = area->verticalScrollBar() &&
                              area->verticalScrollBar()->maximum() > 0;
      for (QObject* o : content->children()) {
        auto* child = qobject_cast<QWidget*>(o);
        if (!child || child->isHidden()) continue;
        if (child->property(ENTERING_PROPERTY).toBool()) continue;
        if (child->property(EXEMPT_PROPERTY).toBool()) continue;
        if (!scrollable) { setDissolveOn(child, 0.0, 0.0, 1.0, smoothPx); continue; }
        const int top = child->mapTo(area->viewport(), QPoint(0, 0)).y();
        const int h = child->height();
        // GRAIN uses the viewport-relative measure so a tall card is not speckled forever;
        // the visible SPAN still comes from the clipped share.
        const double d = revealGrain(top, top + h, viewH);
        const double visStart = h > 0 ? std::clamp(double(0 - top) / h, 0.0, 1.0) : 0.0;
        const double visEnd = h > 0 ? std::clamp(double(viewH - top) / h, 0.0, 1.0) : 1.0;
        setDissolveOn(child, smoothPx > 0 && (visStart > 0.0 || visEnd < 1.0) ? 1.0 : d, visStart, visEnd, smoothPx);
      }
    }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      if (e->type() == QEvent::Resize || e->type() == QEvent::LayoutRequest ||
          e->type() == QEvent::ChildAdded || e->type() == QEvent::Show)
        apply();
      return QObject::eventFilter(o, e);
    }

   private:
    // dynamic_cast, not qobject_cast: DissolveEffect is Q_OBJECT-free. A card mid-entrance
    // still carries ChatDock's QGraphicsOpacityEffect (ENTERING_PROPERTY guards the gap).
    static void setDissolveOn(QWidget* w, double dissolve, double visStart, double visEnd, int smoothPx) {
      auto* fx = dynamic_cast<DissolveEffect*>(w->graphicsEffect());
      if (!fx) {
        if (dissolve <= 0.0) return;   // whole — don't allocate an effect to say so
        fx = new DissolveEffect(w);
        w->setGraphicsEffect(fx);      // the widget takes ownership (and frees any prior)
      }
      fx->setSmoothPx(smoothPx);
      fx->setVisibleSpan(visStart, visEnd);
      fx->setDissolve(dissolve);
    }

   public:
    // The ramp bottoms out at REVEAL_MIN_OPACITY; rescaled so an out-of-view row reaches a FULL dissolve.
    static double dissolveFor(double revealOpacity) {
      const double span = 1.0 - REVEAL_MIN_OPACITY;
      if (span <= 0.0) return 0.0;
      return std::clamp((1.0 - revealOpacity) / span, 0.0, 1.0);
    }

   private:

    QScrollArea* area = nullptr;
    int smoothPx = 0;
  };

}  // namespace stencil::gui
