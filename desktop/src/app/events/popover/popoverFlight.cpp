#include "popoverFlight.hpp"
#include "../../../support/genie/GenieGhost.hpp"
#include "../../../support/motionPrefs.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"
#include "../../../support/modal/modalReveal.hpp"
#include "mainWindowShellParts.hpp"

#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPalette>
#include <QPainter>
#include <QVariantAnimation>
#include <QPointer>
#include <QPropertyAnimation>
#include <QWidget>

#include <algorithm>

namespace stencil::gui {

  namespace {
    QRect globalOf(QWidget* host, const QRect& r) { return QRect(host->mapToGlobal(r.topLeft()), r.size()); }
    // overlays.css modalFromIcon / modalToIcon: an InCubic close barely moved for its first half, then snapped.
    QEasingCurve cssBezier(double x1, double y1, double x2, double y2) {
      QEasingCurve c(QEasingCurve::BezierSpline);
      c.addCubicBezierSegment(QPointF(x1, y1), QPointF(x2, y2), QPointF(1, 1));
      return c;
    }

    // The overlay's box from `from` to `to` while `fx` holds it opaque for all but the shrink's tail (or the
    // grow's first frames), so it is seen growing out of the icon and shrinking all the way back into it.
    void morph(QWidget* overlay, QGraphicsOpacityEffect* fx, const QRect& from, const QRect& to, bool growing,
               int ms, std::function<void()> done = {}) {
      auto* box = new QPropertyAnimation(overlay, "geometry", overlay);
      box->setDuration(support::motionMs(ms));
      box->setStartValue(from);
      box->setEndValue(to);
      box->setEasingCurve(growing ? cssBezier(0.22, 0.61, 0.36, 1) : cssBezier(0.45, 0.05, 0.6, 0.9));
      auto* fade = new QPropertyAnimation(fx, "opacity", overlay);
      fade->setDuration(support::motionMs(ms));
      fade->setKeyValueAt(0.0, growing ? 0.0 : 1.0);
      fade->setKeyValueAt(growing ? 0.08 : 0.8, 1.0);
      fade->setKeyValueAt(1.0, growing ? 1.0 : 0.0);
      if (done) QObject::connect(box, &QAbstractAnimation::finished, overlay, std::move(done));
      box->start(QAbstractAnimation::DeleteWhenStopped);
      fade->start(QAbstractAnimation::DeleteWhenStopped);
    }

    // The popover's PICTURE drawn into its box at its opacity: a scaled QLabel under an opacity effect re-scaled the
    // 2x shot and rendered the effect apart every frame.
    class PictureGhost : public QWidget {
     public:
      PictureGhost(QWidget* host, const QPixmap& shot) : QWidget(host), shot(shot) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
      }
      qreal alpha = 1;

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setOpacity(alpha);
        p.drawPixmap(rect(), shot);
      }

     private:
      QPixmap shot;
    };

    // The popover's PICTURE scaled between the two boxes (browser modalFromIcon / modalToIcon), never the live
    // overlay's own box, whose content would crop instead of shrink (user report).
    void scaledFlight(QWidget* host, const QPixmap& shot, const QRect& from, const QRect& to, bool growing,
                      int ms, std::function<void()> done) {
      auto* ghost = new PictureGhost(host, shot);
      ghost->setGeometry(from);
      ghost->alpha = growing ? 0 : 1;
      ghost->show();
      ghost->raise();
      const QEasingCurve ease = growing ? cssBezier(0.22, 0.61, 0.36, 1) : cssBezier(0.45, 0.05, 0.6, 0.9);
      auto* anim = new QVariantAnimation(ghost);
      anim->setDuration(support::motionMs(ms));
      anim->setStartValue(0.0);
      anim->setEndValue(1.0);
      QObject::connect(anim, &QVariantAnimation::valueChanged, ghost, [=](const QVariant& v) {
        const double t = v.toDouble(), k = ease.valueForProgress(t);
        const QRect at(QPoint(qRound(from.left() + (to.left() - from.left()) * k), qRound(from.top() + (to.top() - from.top()) * k)),
                       QSize(qRound(from.width() + (to.width() - from.width()) * k), qRound(from.height() + (to.height() - from.height()) * k)));
        // Opaque for all but the grow's first 8% and the shrink's last 20%, as morph() holds the live overlay.
        ghost->alpha = growing ? std::min(1.0, t / 0.08) : std::min(1.0, (1 - t) / 0.2);
        if (ghost->geometry() != at) ghost->setGeometry(at);
        else ghost->update();
      });
      QObject::connect(anim, &QVariantAnimation::finished, ghost, [ghost, done = std::move(done)] {
        if (done) done();
        ghost->hide();
        ghost->deleteLater();
      });
      anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
  }  // namespace

  void popoverEntrance(QWidget* host, QWidget* overlay, QGraphicsOpacityEffect* fx, const QPixmap& shot,
                       const QRect& fromBox, const QRect& box, int ms) {
    QPointer<QGraphicsOpacityEffect> veil(fx);
    if (support::isSlideMotionOk() && !shot.isNull()
        && support::genie::fly(host, shot, globalOf(host, box), globalOf(host, fromBox), /*isOpening=*/true,
                               /*asWindow=*/false, [veil] { if (veil) veil->setOpacity(1.0); }))
      return;
    if (!shot.isNull()) {
      fx->setOpacity(0.0);
      scaledFlight(host, shot, fromBox, box, /*growing=*/true, ms, [veil] { if (veil) veil->setOpacity(1.0); });
      return;
    }
    overlay->setGeometry(fromBox);
    morph(overlay, fx, fromBox, box, /*growing=*/true, ms);
  }

  void popoverExit(QWidget* host, QWidget* overlay, const QPixmap& shot, const QRect& fromBox, int ms,
                   std::function<void()> end) {
    if (support::isSlideMotionOk() && !shot.isNull()
        && support::genie::fly(host, shot, globalOf(host, overlay->geometry()), globalOf(host, fromBox),
                               /*isOpening=*/false, /*asWindow=*/false, end)) {
      overlay->hide();   // its picture flies; the ghost was painted before this
      return;
    }
    if (!shot.isNull()) {
      const QRect at = overlay->geometry();
      overlay->hide();
      scaledFlight(host, shot, at, fromBox, /*growing=*/false, ms, std::move(end));
      return;
    }
    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(overlay->graphicsEffect());
    if (!fx) {
      fx = new QGraphicsOpacityEffect(overlay);
      overlay->setGraphicsEffect(fx);
    }
    fx->setOpacity(1.0);
    morph(overlay, fx, overlay->geometry(), fromBox, /*growing=*/false, ms, std::move(end));
  }


  void popoverOpen(QWidget* host, QWidget* overlay, const QRect& fromBox, const QRect& box, int flightMs) {
    const QPixmap shot = overlay->grab();
    gui::DisintegrateOverlay* dust =
        shot.isNull() ? nullptr
                      : gui::DisintegrateOverlay::overSurface(
                            shot, box, host, fromBox.center(), /*gather=*/true,
                            POPOVER_OPEN_MS, overlay->palette().color(QPalette::WindowText),
                            support::DIALOG_DUST_MAX_CELLS);
    QGraphicsOpacityEffect* fx = gui::veilBehindDust(overlay);
    if (dust) {
      auto* fade = new QPropertyAnimation(fx, "opacity", overlay);
      fade->setDuration(support::motionMs(POPOVER_OPEN_MS));
      fade->setKeyValueAt(0.0, 0.0);
      fade->setKeyValueAt(0.55, 0.0);
      fade->setKeyValueAt(1.0, 1.0);
      fade->start(QAbstractAnimation::DeleteWhenStopped);
    } else {
      popoverEntrance(host, overlay, fx, shot, fromBox, box, flightMs);
    }
  }

  bool popoverCloseDust(QWidget* host, QWidget* overlay, QWidget* dlg, const QPoint& home, QPixmap& shot) {
    shot = dlg ? dlg->grab() : QPixmap();
    if (dlg) {
      auto* frozen = new QLabel(overlay);
      frozen->setPixmap(shot);
      frozen->setGeometry(dlg->geometry());
      frozen->show();
    }
    if (shot.isNull() || !gui::DisintegrateOverlay::overSurface(
                             shot, overlay->geometry(), host, home, /*gather=*/false, POPOVER_CLOSE_MS,
                             overlay->palette().color(QPalette::WindowText), support::DIALOG_DUST_MAX_CELLS))
      return false;
    overlay->hide();
    return true;
  }

}  // namespace stencil::gui
