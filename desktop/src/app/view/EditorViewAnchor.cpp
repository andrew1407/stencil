#include "MainWindow.hpp"
#include "EditorView.hpp"
#include "CanvasWidget.hpp"
#include "zoomCore.hpp"
#include "../drag/toolbarDrags.hpp"   // ZoomView
#include "../../support/motionPrefs.hpp"
#include "../../support/uiTimings.hpp"

#include <QScrollArea>
#include <QScrollBar>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>

// The zoom a rotate or flip keeps: the scale and the picture point centred in the viewport, and the user's eased
// fit to window, and the zoom a press or drag holds. Browser twins: ZoomPan.viewAnchor / restoreAnchor (js/core/zoom/pan.js), zoom/animation.js zoomToFit.

namespace stencil::gui {

  // Unclamped: setZoom clamps it to the shared zoom range.
  double EditorView::fitScale() const {
    const QSize vp = hooks.scroll()->viewport()->size();
    const double sx = double(vp.width()) / hooks.canvas()->imageWidth();
    const double sy = double(vp.height()) / hooks.canvas()->imageHeight();
    return std::min(sx, sy) * 0.95;
  }

  double EditorView::savedZoom() const {
    const double scale = hooks.canvas()->getScale();
    return fitShown > 0 && scale == fitShown ? 0.0 : scale;
  }

  // A first picture reflows the toolbar after its load fits it: a picture still at that fit takes the new room;
  // a zoom the user chose is left alone (browser zoom/pan.js followFit).
  void EditorView::followFit() {
    if (!hooks.canvas()->hasImage() || fitShown < 0 || hooks.canvas()->getScale() != fitShown) return;
    const double fit = fitScale();
    if (std::abs(fit - fitShown) < 1e-6) return;
    hooks.setZoom(fit, true, /*reveal=*/false);
    fitShown = hooks.canvas()->getScale();
  }

  EditorView::ViewAnchor EditorView::viewAnchor() const {
    ViewAnchor a;
    if (!hooks.canvas()->hasImage()) return a;
    a.scale = hooks.canvas()->getScale();
    a.fit = std::abs(a.scale - fitScale()) < 1e-6;
    const QSize vp = hooks.scroll()->viewport()->size();
    a.x = (vp.width() / 2.0 - hooks.canvas()->x()) / a.scale;
    a.y = (vp.height() / 2.0 - hooks.canvas()->y()) / a.scale;
    return a;
  }

  void EditorView::restoreAnchor(const ViewAnchor& a) {
    if (!hooks.canvas()->hasImage()) return;
    if (a.fit || a.scale <= 0) {
      hooks.fitToWindow();
      return;
    }
    hooks.setZoom(a.scale, true, true);
    const QSize vp = hooks.scroll()->viewport()->size();
    const double s = hooks.canvas()->getScale();
    scrollTo(qRound(a.x * s - vp.width() / 2.0), qRound(a.y * s - vp.height() / 2.0));
  }

  void EditorView::glideToAnchor(const ViewAnchor& a) {
    if (fitAnim) fitAnim->stop();
    if (!hooks.canvas() || !hooks.canvas()->hasImage() || !hooks.scroll()) return;
    const double from = hooks.canvas()->getScale(), target = a.fit || a.scale <= 0 ? fitScale() : a.scale;
    if (support::motionReduced() || std::abs(from - target) < 1e-4) return restoreAnchor(a);
    const ViewAnchor start = viewAnchor();
    auto* anim = new QVariantAnimation(&w);
    fitAnim = anim;
    anim->setDuration(support::motionMs(support::motionUiMs("FIT_ZOOM_MS", 280)));
    anim->setEasingCurve(QEasingCurve::OutQuad);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    // The scale and the centred picture point travel together, so the view lands where it was.
    QObject::connect(anim, &QVariantAnimation::valueChanged, &w, [this, start, a, from, target](const QVariant& t) {
      const double e = t.toDouble();
      ViewAnchor at = a;
      at.fit = false;
      at.scale = from + (target - from) * e;
      at.x = start.x + (a.x - start.x) * e;
      at.y = start.y + (a.y - start.y) * e;
      restoreAnchor(at);
    });
    QObject::connect(anim, &QVariantAnimation::finished, &w, [this, a] { restoreAnchor(a); });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
  }

  void EditorView::zoomToFit() {
    if (fitAnim) fitAnim->stop();
    if (!hooks.canvas() || !hooks.canvas()->hasImage() || !hooks.scroll()) return;
    const double from = hooks.canvas()->getScale();
    const double target = core::clampScale(fitScale());
    if (support::motionReduced() || std::abs(from - target) < 1e-4) { hooks.fitToWindow(); return; }
    const int x0 = hooks.scroll()->horizontalScrollBar()->value(), y0 = hooks.scroll()->verticalScrollBar()->value();
    auto* anim = new QVariantAnimation(&w);
    fitAnim = anim;
    // ms, ease-out-quad: motion.json ui FIT_ZOOM_MS, as browser zoom/animation.js plays it.
    anim->setDuration(support::motionMs(support::motionUiMs("FIT_ZOOM_MS", 280)));
    anim->setEasingCurve(QEasingCurve::OutQuad);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    QObject::connect(anim, &QVariantAnimation::valueChanged, &w, [this, from, target, x0, y0](const QVariant& t) {
      const double e = t.toDouble();
      hooks.canvas()->setScale(from + (target - from) * e);
      scrollTo(qRound(x0 * (1 - e)), qRound(y0 * (1 - e)));
    });
    QObject::connect(anim, &QVariantAnimation::finished, &w, [this] {
      hooks.fitToWindow();   // lands exactly, resyncs the combo and records the fit
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
  }

  // Either stops a fit's easing first, the fit drag's preview over the canvas included.
  ZoomView EditorView::zoomView() {
    ZoomView view;
    view.zoom = [this] { return hooks.canvas()->getScale(); };
    view.hold = [this] {
      const ViewAnchor from = viewAnchor();
      ZoomHold held;
      held.at = [this, from](double z) {
        if (fitAnim) fitAnim->stop();
        ViewAnchor at = from;
        at.scale = z;
        at.fit = false;
        restoreAnchor(at);
      };
      held.restore = [this, from] {
        if (fitAnim) fitAnim->stop();
        restoreAnchor(from);
      };
      return held;
    };
    return view;
  }

}  // namespace stencil::gui
