#include "modeGhost.hpp"

#include "../../motionPrefs.hpp"

#include <QEasingCurve>
#include <algorithm>
#include <QPainter>
#include <QVariantAnimation>

namespace stencil::gui {

  namespace {
    class ModeGhost : public QWidget {
     public:
      ModeGhost(QWidget* host, const QPixmap& shot, const QRect& at, const QRect& clip, bool in,
                Qt::Orientation axis, bool slide, bool pill, bool toEnd, double floor = -1.0)
          : QWidget(host), shot(shot), at(at.translated(-clip.topLeft())), in(in), axis(axis), slide(slide), pill(pill),
            toEnd(toEnd), floor(floor) {
        setObjectName(QStringLiteral("modeGhost"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(clip);
        raise();
        show();
      }
      void setT(double v) { t = v; update(); }

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const double away = in ? 1.0 - t : t;   // 0 = at rest, 1 = fully gone
        const double shown = 1.0 - away;
        if (slide) {
          const int dx = axis != Qt::Horizontal ? 0 : toEnd ? static_cast<int>(away * (width() - at.left()))
                                                            : -static_cast<int>(away * (at.width() + (pill ? 12 : at.left())));
          const int dy = axis != Qt::Vertical ? 0 : toEnd ? static_cast<int>(away * (height() - at.top()))
                                                          : -static_cast<int>(away * (at.height() + (pill ? 12 : at.top())));
          if (pill) p.setOpacity(in ? std::min(1.0, shown / 0.4) : std::max(0.0, 1.0 - away / 0.5));
          p.drawPixmap(at.translated(dx, dy), shot);
          return;
        }
        // Up from 60% (browser revealGrow / rowGrowIn 78%), a chip 20%; a bar from `floor`, about its bottom centre.
        const double s = floor >= 0 ? 1.0 - (1.0 - floor) * away : 1.0 - (pill ? 0.8 : 0.4) * away;
        p.setOpacity(pill ? (in ? std::min(1.0, shown / 0.3) : std::max(0.0, 1.0 - away / 0.5)) : shown);
        QRectF r(0, 0, at.width() * s, at.height() * s);
        r.moveCenter(QRectF(at).center());
        if (floor >= 0) r.moveBottom(QRectF(at).bottom());
        p.drawPixmap(r, shot, QRectF(shot.rect()));
      }

     private:
      QPixmap shot;
      QRect at;
      bool in;
      Qt::Orientation axis;
      bool slide;
      bool pill;
      bool toEnd;
      double floor;   // a bar's scale away from rest, about its bottom centre; < 0 for a row's or chip's
      double t = 0.0;
    };
  }  // namespace

  bool modeGhostMotion() { return support::isSlideMotionOk() || support::isTransitionMotionOk(); }

  namespace {
    void runGhost(ModeGhost* ghost, int ms, const QEasingCurve& curve, std::function<void()> done) {
      auto* anim = new QVariantAnimation(ghost);
      anim->setDuration(support::motionMs(ms));
      anim->setStartValue(0.0);
      anim->setEndValue(1.0);
      anim->setEasingCurve(curve);
      QObject::connect(anim, &QVariantAnimation::valueChanged, ghost, [ghost](const QVariant& v) { ghost->setT(v.toDouble()); });
      QObject::connect(anim, &QVariantAnimation::finished, ghost, [ghost, done = std::move(done)] {
        if (done) done();
        ghost->hide();   // gone as what it stood for shows, never one frame over it
        ghost->deleteLater();
      });
      anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
  }  // namespace

  bool playModeGhost(QWidget* host, const QPixmap& shot, const QRect& at, const QRect& clip, bool in,
                     Qt::Orientation axis, int ms, std::function<void()> done, bool pill, bool slideAlways,
                     QEasingCurve::Type inCurve, bool toEnd) {
    if (!modeGhostMotion() || !host || shot.isNull() || !at.isValid() || !clip.isValid()) return false;
    auto* ghost = new ModeGhost(host, shot, at, clip, in, axis, support::isSlideMotionOk() || slideAlways, pill, toEnd);
    runGhost(ghost, ms, in ? inCurve : QEasingCurve::InCubic, std::move(done));
    return true;
  }

  bool playGrowGhost(QWidget* host, const QPixmap& shot, const QRect& at, bool in, int ms, double scale,
                     const QEasingCurve& curve, std::function<void()> done) {
    if (!support::isTransitionMotionOk() || !host || shot.isNull() || !at.isValid()) return false;
    runGhost(new ModeGhost(host, shot, at, at, in, Qt::Horizontal, false, false, false, scale), ms, curve, std::move(done));
    return true;
  }

}  // namespace stencil::gui
