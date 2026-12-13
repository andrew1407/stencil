// The Landscape/Portrait toggle's own materialize and fall: inline beside the always-shown
// checkbox, so unlike the rows beside it it has no height of its own to slide.
#include "../../../support/motionPrefs.hpp"
#include "../../../support/theme/filterFade.hpp"
#include "OpenImageDialog.hpp"
#include "chipDust.hpp"
#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

namespace stencil::gui {

  // Sliding / Transition's clock for an inline control (browser enterLeave.js MODE_ROW_MS).
  constexpr int LANDSCAPE_FLIGHT_MS = 340;

  // The button falls INLINE beside the always-shown checkbox, so it has no height to slide - just
  // the chip cloud. Both directions FOLLOW size.anim, or the cloud is stranded over the stage.
  void OpenImageDialog::cropLandscapeDust(bool arriving) {
    if (arriving == motion.landscapeShown) return;
    motion.landscapeShown = arriving;
    QWidget* host = cropLandscape->parentWidget();
    if (!host || support::motionReduced() || motion.quietCrop) {
      cropLandscape->setVisible(arriving);
      return;
    }
    QPointer<QPushButton> btn(cropLandscape);
    const int gen = motion.gen;
    if (!arriving) {
      // SYNCHRONOUS, like cropDims's own pin(0): syncCropStage() measures the wanted height in THIS
      // SAME call, and a button still occupying the row's width read as "still here".
      const QPixmap shot = cropLandscape->grab();   // before it goes
      cropLandscape->setVisible(false);
      if (!shot.isNull()) {
        DisintegrateOverlay* fx = chipCloud(host, cropLandscape, shot, DisintegrateOverlay::Sweep::FALL);
        if (!fx) modeFlight(host, cropLandscape, shot, false, LANDSCAPE_FLIGHT_MS);
        if (fx && size.anim) {
          const auto follow = [fx, btn, host] { if (btn && host) fx->move(btn->mapTo(host, QPoint())); };
          connect(size.anim, &QVariantAnimation::valueChanged, fx, follow);
        }
      }
      return;
    }
    cropLandscape->setVisible(true);
    if (QLayout* l = host->layout()) l->activate();
    const QPixmap shot = cropLandscape->grab();
    QGraphicsOpacityEffect* veil = veilBehindDust(cropLandscape);
    QTimer::singleShot(0, btn, [this, btn, veil, shot, gen, host] {
      const auto lift = [btn, veil] {
        if (btn && btn->graphicsEffect() == veil) btn->setGraphicsEffect(nullptr);
      };
      if (!btn) return;
      if (gen != motion.gen || shot.isNull()) { lift(); return; }
      DisintegrateOverlay* fx = chipCloud(host, btn, shot, DisintegrateOverlay::Sweep::GATHER);
      if (!fx) {
        lift();
        modeFlight(host, btn, shot, true, LANDSCAPE_FLIGHT_MS);
        return;
      }
      const auto follow = [fx, btn, host] { if (btn && host) fx->move(btn->mapTo(host, QPoint())); };
      if (size.anim) connect(size.anim, &QVariantAnimation::valueChanged, fx, follow);
      QTimer::singleShot(support::motionMs(int(keywordChipClocks().dustMs * FILTER_DUST_VEIL_STOP)), btn, lift);
    });
  }

}  // namespace stencil::gui
