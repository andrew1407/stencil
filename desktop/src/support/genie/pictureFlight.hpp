// A ghost's picture flown between two boxes by painting: its box is set once over the whole path and each frame draws
// the picture scaled into that frame's rect at that frame's opacity. Browser twin: the transform + opacity keyframes of
// overlays.css menuPop / modalFromIcon, which the compositor plays without re-laying anything out.
#pragma once

#include <QAbstractAnimation>
#include <QEasingCurve>
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QVariantAnimation>

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace stencil::support {

  namespace detail {
    // A ghost flown by painting, not moving: its box set once over the whole path and the picture drawn into the frame's
    // rect at the frame's opacity. A window's geometry stepped per frame re-made its native backing, at ~10fps on a Mac.
    class PictureFlight : public QObject {
     public:
      PictureFlight(QLabel* ghost, const QRect& from, const QRect& to, const QEasingCurve& curve,
                    std::vector<std::pair<double, double>> alpha)
          : QObject(ghost), ghost(ghost), shot(ghost->pixmap()), from(from), to(to), curve(curve), alpha(std::move(alpha)) {
        const QRect box = from.united(to);
        origin = box.topLeft();
        ghost->setWindowOpacity(1.0);
        ghost->setGeometry(box);
        ghost->installEventFilter(this);
      }
      // The frame's picture box (the ghost's own coordinates) and opacity, also read back off the ghost as
      // flightRect / flightOpacity.
      void step(double t) {
        const double k = curve.valueForProgress(t);
        at = QRectF(QPointF(from.topLeft() - origin) + QPointF(to.topLeft() - from.topLeft()) * k,
                    QSizeF(from.size()) + QSizeF(to.size() - from.size()) * k);
        alphaNow = std::clamp(opacityAt(t), 0.0, 1.0);
        ghost->setProperty("flightRect", at.toAlignedRect());
        ghost->setProperty("flightOpacity", alphaNow);
        ghost->update();
      }

     private:
      double opacityAt(double t) const {
        for (size_t i = 1; i < alpha.size(); ++i)
          if (t <= alpha[i].first) {
            const auto& [a, va] = alpha[i - 1];
            const auto& [b, vb] = alpha[i];
            return b > a ? va + (vb - va) * (t - a) / (b - a) : vb;
          }
        return alpha.empty() ? 1.0 : alpha.back().second;
      }
      bool eventFilter(QObject* o, QEvent* e) override {
        if (o != ghost || e->type() != QEvent::Paint) return false;
        QPainter p(ghost);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setOpacity(alphaNow);
        p.drawPixmap(at, shot, QRectF(shot.rect()));
        return true;
      }
      QLabel* ghost;
      QPixmap shot;
      QRect from, to;
      QPoint origin;
      QEasingCurve curve;
      std::vector<std::pair<double, double>> alpha;
      QRectF at;
      double alphaNow = 0;
    };
  }  // namespace detail


  // `from` → `to` (the ghost's parent's coordinates, or global for a window) in `ms`, its opacity on the `alpha`
  // (progress, opacity) keys, then closed and deleted, after `done`.
  inline void flyPicture(QLabel* ghost, const QRect& from, const QRect& to, int ms, const QEasingCurve& curve,
                         std::vector<std::pair<double, double>> alpha, std::function<void()> done = {}) {
    auto* flight = new detail::PictureFlight(ghost, from, to, curve, std::move(alpha));
    flight->step(0);
    ghost->show();
    auto* clock = new QVariantAnimation(ghost);
    clock->setDuration(std::max(1, ms));
    clock->setStartValue(0.0);
    clock->setEndValue(1.0);
    QObject::connect(clock, &QVariantAnimation::valueChanged, ghost, [flight](const QVariant& v) { flight->step(v.toDouble()); });
    QObject::connect(clock, &QVariantAnimation::finished, ghost, [ghost, done = std::move(done)] {
      if (done) done();
      ghost->close();
      ghost->deleteLater();
    });
    clock->start(QAbstractAnimation::DeleteWhenStopped);
  }

}  // namespace stencil::support
