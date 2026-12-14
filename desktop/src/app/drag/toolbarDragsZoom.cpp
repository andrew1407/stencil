#include "toolbarDrags.hpp"
#include "zoomFollow.hpp"
#include "zoomPress.hpp"
#include "iconDrag.hpp"
#include "../../support/motionPrefs.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QPointer>
#include <QTimer>
#include <QVariantAnimation>
#include <cmath>
#include <memory>

// The zoom icons' drags: − and + follow the pointer's distance, fit steps over whichever it rests
// on. Browser twin: browser/js/ui/drag/zoomDrag.js.

namespace stencil::gui {

  using support::IconDragHooks;
  using support::IconDragPoint;

  namespace {
    // ms each fit-drag step eases in, ease-out-quad from the zoom on screen (browser zoom/animation.js tweenZoom).
    constexpr int STEP_GLIDE_MS = 200;

    // One eased step from `from` to `to`; motion off, it lands at once and nothing flies.
    QVariantAnimation* glideZoom(QObject* owner, const std::function<void(double)>& at, double from, double to) {
      if (support::motionReduced()) {
        at(to);
        return nullptr;
      }
      auto* glide = new QVariantAnimation(owner);
      glide->setDuration(STEP_GLIDE_MS);
      glide->setEasingCurve(QEasingCurve::OutQuad);
      glide->setStartValue(0.0);
      glide->setEndValue(1.0);
      QObject::connect(glide, &QVariantAnimation::valueChanged, owner,
                       [at, from, to](const QVariant& e) { at(from + (to - from) * e.toDouble()); });
      glide->start(QAbstractAnimation::DeleteWhenStopped);
      return glide;
    }

    bool over(const QAbstractButton* icon, const QPoint& global) {
      return icon && icon->isVisible() && QRect(icon->mapToGlobal(QPoint(0, 0)), icon->size()).contains(global);
    }
  }  // namespace

  void installZoomDrag(QAbstractButton* icon, DragBegin begin, int sign, ZoomView view, ZoomPress* press) {
    if (!icon || !view.zoom || !view.hold) return;
    struct State {
      double z0 = 1.0;
      QPointF centre;
      ZoomHold held;
    };
    auto s = std::make_shared<State>();
    const auto follow = [s, sign](const IconDragPoint& p) {
      const QPointF d = QPointF(p.global) - s->centre;
      s->held.at(zoomFromDistance(s->z0, std::hypot(d.x(), d.y()), sign));
    };
    IconDragHooks hooks;
    hooks.start = [icon = QPointer<QAbstractButton>(icon), begin, view, s,
                   press = QPointer<ZoomPress>(press)](const QPoint&, const QPoint&) {
      if (!icon || (begin && !begin())) return false;
      s->centre = icon->mapToGlobal(QRectF(icon->rect()).center());
      if (press && press->pressed()) {   // a long hold is kept: going back to its start bounced the zoom (user report)
        const bool undo = press->clicking();
        press->stop();
        s->z0 = undo ? press->startZoom() : view.zoom();
        s->held = press->hold();
        return true;
      }
      s->z0 = view.zoom();
      s->held = view.hold();
      return true;
    };
    hooks.move = follow;
    hooks.drop = follow;
    hooks.cancel = [s] { s->held.restore(); };
    support::installIconDrag(icon, std::move(hooks));
  }

  void installFitDrag(QAbstractButton* fit, QAbstractButton* out, QAbstractButton* in, DragBegin begin,
                      ZoomView view, std::function<QWidget*()> canvas, CanvasPreview fitPreview) {
    if (!fit || !out || !in || !view.zoom || !view.hold) return;
    struct State {
      QPointer<QAbstractButton> out, in;
      QPointer<QWidget> lit;   // the canvas, where the fit previews
      QPointer<QTimer> tick;
      QPointer<QVariantAnimation> glide;   // the step in the air; a new one starts from where it stands
      int sign = 0;   // the way the zoom steps: -1 on −, +1 on +, 0 elsewhere
      bool fitting = false;
      CanvasPreview preview;
      ZoomHold held;
    };
    auto s = std::make_shared<State>();
    s->preview = std::move(fitPreview);
    s->out = out;
    s->in = in;
    s->tick = new QTimer(fit);
    s->tick->setInterval(HOLD_ZOOM_TICK_MS);
    const auto step = [s, zoom = view.zoom, fit] {
      if (!s->sign) return;
      if (s->glide) s->glide->stop();
      const double from = zoom();
      s->glide = glideZoom(fit, s->held.at, from, core::clampScale(holdZoomStep(from, s->sign)));
    };
    QObject::connect(s->tick, &QTimer::timeout, fit, step);
    // Both shine as targets; the one under the pointer brighter.
    const auto shine = [s](bool on) {
      if (s->out) support::markDropTarget(s->out, on, s->sign < 0);
      if (s->in) support::markDropTarget(s->in, on, s->sign > 0);
      if (s->lit) support::markDropTarget(s->lit, on, s->fitting);
    };
    const auto end = [s, shine] {
      if (s->tick) s->tick->stop();
      s->sign = 0;
      shine(false);
      s->lit.clear();
    };
    IconDragHooks hooks;
    hooks.start = [begin, view, canvas, s, shine](const QPoint&, const QPoint&) {
      if (begin && !begin()) return false;
      s->held = view.hold();
      s->sign = 0;
      s->fitting = false;
      s->lit = canvas ? canvas() : nullptr;
      shine(true);
      return true;
    };
    // Arriving on − or + steps at once, then every tick while the pointer rests there.
    hooks.move = [s, shine, step](const IconDragPoint& p) {
      const bool fitting = s->lit && p.target && (p.target == s->lit || s->lit->isAncestorOf(p.target));
      if (fitting != s->fitting) {
        s->fitting = fitting;
        shine(true);
        if (const auto& fn = fitting ? s->preview.show : s->preview.hide) fn();
      }
      const int sign = over(s->in, p.global) ? 1 : over(s->out, p.global) ? -1 : 0;
      if (sign == s->sign) return;
      s->sign = sign;
      shine(true);
      if (s->tick) s->tick->stop();
      if (sign) step();
      if (sign && s->tick) s->tick->start();
    };
    // Dropped on the canvas the fit stays; anywhere else a fit still showing eases back.
    hooks.drop = [s, end](const IconDragPoint& p) {
      const QWidget* under = QApplication::widgetAt(p.global);
      const bool kept = s->lit && under && (under == s->lit || s->lit->isAncestorOf(under));
      if (s->fitting && !kept && s->preview.hide) s->preview.hide();
      s->fitting = false;
      end();
    };
    hooks.cancel = [s, end] {
      if (s->glide) s->glide->stop();
      end();
      s->fitting = false;
      s->held.restore();
    };
    support::installIconDrag(fit, std::move(hooks));
  }

}  // namespace stencil::gui
