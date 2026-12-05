// Fullscreen's zoom hand-off: the canvas rides from the size it appeared at against the old viewport to its true
// size in the new one (browser fullscreen/layer.js captureView).
#include "FullscreenMode.hpp"
#include "CanvasWidget.hpp"
#include "zoomCore.hpp"
#include "../../../support/motionPrefs.hpp"
#include "../../../support/uiTimings.hpp"

#include <QMainWindow>
#include <QScrollArea>
#include <QTimer>
#include <QVariantAnimation>

namespace stencil::gui {

  void FullscreenMode::beginFullscreenZoom() {
    CanvasWidget* canvas = hooks.canvas();
    QScrollArea* scroll = hooks.scroll();
    if (state.zoomAnim) { state.zoomAnim->stop(); state.zoomAnim->deleteLater(); state.zoomAnim = nullptr; }
    if (!canvas || !canvas->hasImage() || !scroll || !scroll->viewport()) {
      state.zoomFromViewport = QSize();
      return;
    }
    state.zoomFromViewport = scroll->viewport()->size();
    state.zoomWaits = 0;
    QTimer::singleShot(0, hooks.window, [this] { startFullscreenZoom(); });
  }

  void FullscreenMode::startFullscreenZoom() {
    QMainWindow& w = *hooks.window;
    CanvasWidget* canvas = hooks.canvas();
    QScrollArea* scroll = hooks.scroll();
    if (!state.zoomFromViewport.isValid() || state.zoomFromViewport.isEmpty()) return;
    if (!canvas || !canvas->hasImage() || !scroll || !scroll->viewport()) return;
    const QSize now = scroll->viewport()->size();
    if (now.isEmpty()) return;
    // showFullScreen()/showNormal() resize asynchronously on some platforms — wait for the new geometry, bounded.
    if (now == state.zoomFromViewport) {
      if (++state.zoomWaits > FullscreenController::ZOOM_WAIT_LIMIT) return;
      QTimer::singleShot(16, &w, [this] { startFullscreenZoom(); });
      return;
    }
    const auto ratio = FullscreenController::handoffRatio(state.zoomFromViewport, now);
    state.zoomFromViewport = QSize();   // consumed
    if (!ratio) return;
    const double target = canvas->getScale();
    const double start = core::clampScale(target * *ratio);
    if (std::abs(start - target) < 1e-4) return;
    // Motion None: the zoom stands at once, landed as a glide's last frame lands it (laid out, the combo in step).
    if (support::motionReduced()) { hooks.setZoom(target); return; }

    auto* anim = new QVariantAnimation(&w);
    state.zoomAnim = anim;
    anim->setDuration(support::motionMs(support::flipMotion().ms));
    anim->setEasingCurve(support::flipMotion().easing);
    anim->setStartValue(start);
    anim->setEndValue(target);
    QObject::connect(anim, &QVariantAnimation::valueChanged, &w,
                     [this](const QVariant& v) { if (CanvasWidget* canvas = hooks.canvas()) canvas->setScale(v.toDouble()); });
    QObject::connect(anim, &QVariantAnimation::finished, &w, [this, target] {
      state.zoomAnim = nullptr;
      hooks.setZoom(target);   // land exactly on the user's zoom and resync the combo
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
  }

}  // namespace stencil::gui
