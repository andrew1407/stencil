// The view's eased zooms: fullscreen's hand-off, the canvas riding from the size it appeared at against the old
// viewport to its true size in the new one (browser fullscreen/layer.js captureView), and the user's fit to window
// (browser zoom/animation.js zoomToFit).
#include "MainWindow.hpp"
#include "EditorView.hpp"
#include "CanvasWidget.hpp"
#include "zoomPan.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/uiTimings.hpp"

#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVariantAnimation>

namespace stencil::gui {

  void EditorView::beginFullscreenZoom() {
    if (w.fs.zoomAnim) { w.fs.zoomAnim->stop(); w.fs.zoomAnim->deleteLater(); w.fs.zoomAnim = nullptr; }
    if (!w.canvas || !w.canvas->hasImage() || !w.scroll || !w.scroll->viewport()) {
      w.fs.zoomFromViewport = QSize();
      return;
    }
    w.fs.zoomFromViewport = w.scroll->viewport()->size();
    w.fs.zoomWaits = 0;
    QTimer::singleShot(0, &w, [this] { startFullscreenZoom(); });
  }

  void EditorView::startFullscreenZoom() {
    if (!w.fs.zoomFromViewport.isValid() || w.fs.zoomFromViewport.isEmpty()) return;
    if (!w.canvas || !w.canvas->hasImage() || !w.scroll || !w.scroll->viewport()) return;
    const QSize now = w.scroll->viewport()->size();
    if (now.isEmpty()) return;
    // showFullScreen()/showNormal() resize asynchronously on some platforms — wait for the new geometry, bounded.
    if (now == w.fs.zoomFromViewport) {
      if (++w.fs.zoomWaits > FullscreenController::ZOOM_WAIT_LIMIT) return;
      QTimer::singleShot(16, &w, [this] { startFullscreenZoom(); });
      return;
    }
    const auto ratio = FullscreenController::handoffRatio(w.fs.zoomFromViewport, now);
    w.fs.zoomFromViewport = QSize();   // consumed
    if (!ratio) return;
    const double target = w.canvas->getScale();
    const double start = core::clampScale(target * *ratio);
    if (std::abs(start - target) < 1e-4) return;
    // Motion None: the zoom stands at once, landed as a glide's last frame lands it (laid out, the combo in step).
    if (support::motionReduced()) { w.setZoom(target); return; }

    auto* anim = new QVariantAnimation(&w);
    w.fs.zoomAnim = anim;
    anim->setDuration(support::motionMs(support::flipMotion().ms));
    anim->setEasingCurve(support::flipMotion().easing);
    anim->setStartValue(start);
    anim->setEndValue(target);
    QObject::connect(anim, &QVariantAnimation::valueChanged, &w,
                     [this](const QVariant& v) { if (w.canvas) w.canvas->setScale(v.toDouble()); });
    QObject::connect(anim, &QVariantAnimation::finished, &w, [this, target] {
      w.fs.zoomAnim = nullptr;
      w.setZoom(target);   // land exactly on the user's zoom and resync the combo
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
  }

  void EditorView::zoomToFit() {
    if (fitAnim) fitAnim->stop();
    if (!w.canvas || !w.canvas->hasImage() || !w.scroll) return;
    const double from = w.canvas->getScale();
    const double target = core::clampScale(fitScale());
    if (support::motionReduced() || std::abs(from - target) < 1e-4) { w.fitToWindow(); return; }
    const int x0 = w.scroll->horizontalScrollBar()->value(), y0 = w.scroll->verticalScrollBar()->value();
    auto* anim = new QVariantAnimation(&w);
    fitAnim = anim;
    // ms, ease-out-quad: motion.json ui FIT_ZOOM_MS, as browser zoom/animation.js plays it.
    anim->setDuration(support::motionMs(support::motionUiMs("FIT_ZOOM_MS", 280)));
    anim->setEasingCurve(QEasingCurve::OutQuad);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    QObject::connect(anim, &QVariantAnimation::valueChanged, &w, [this, from, target, x0, y0](const QVariant& t) {
      const double e = t.toDouble();
      w.canvas->setScale(from + (target - from) * e);
      scrollTo(qRound(x0 * (1 - e)), qRound(y0 * (1 - e)));
    });
    QObject::connect(anim, &QVariantAnimation::finished, &w, [this] {
      w.fitToWindow();   // lands exactly, resyncs the combo and records the fit
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
  }

}  // namespace stencil::gui
