#include "IdleCard.hpp"
#include "idleCardMotion.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/motion/ShimmerOverlay.hpp"
#include "../../support/control/reveal/revealNeon.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QEasingCurve>
#include <QPainter>
#include <QPolygonF>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <QTimer>
#include <QVariantAnimation>

// The idle card's motion: the arrival when a picture leaves (by the interface's motion mode), and the hover's blend, glyph settle and
// glass sweep. Each runs on the host, which repaints on every tick.

namespace stencil::gui {

  void IdleCard::rest() {
    if (enterAnim) enterAnim->stop();
    enterT = 1.0;
  }

  void IdleCard::arrive() {
    if (support::motionReduced()) return rest();
    if (support::isDustAllowed() && gather()) return;
    arrival = support::isNeonMotion() ? Arrival::NEON
              : support::motionFlow() == support::MotionMode::SLIDE ? Arrival::SLIDE : Arrival::GROW;
    playEnter(arrival == Arrival::NEON ? IDLE_CARD_NEON_MS : IDLE_CARD_ARRIVE_MS);
  }

  void IdleCard::arriveSoon(const std::function<bool()>& stillEmpty) {
    if (enterAnim) enterAnim->stop();
    enterT = 0.0;   // out of sight until the turn below
    QTimer::singleShot(0, host, [this, stillEmpty] {
      if (hidden) return;   // the clear's dust holds it: setIdleHintHidden(false) brings it
      if (stillEmpty()) arrive();
      else enterT = 1.0;
    });
  }

  // Painted at rest and photographed, then gathered from that picture's motes while the card is held back.
  bool IdleCard::gather() {
    if (enterAnim) enterAnim->stop();
    enterT = 1.0;
    host->grab();   // paints the card at rest, and cardBox with it
    QWidget* port = host->parentWidget();
    const QRect at = cardBox.toAlignedRect();
    if (!port || at.isEmpty()
        || !DisintegrateOverlay::overRect(host, at, port, DisintegrateOverlay::Sweep::GATHER, false,
                                          IDLE_CARD_GATHER_CELLS, support::motionMs(IDLE_CARD_GATHER_MS)))
      return false;
    arrival = Arrival::GATHER;
    playEnter(IDLE_CARD_GATHER_MS);
    return true;
  }

  void IdleCard::playEnter(int ms) {
    if (!enterAnim) {
      enterAnim = new QVariantAnimation(host);
      QObject::connect(enterAnim, &QVariantAnimation::valueChanged, host,
              [this](const QVariant& v) { enterT = v.toDouble(); host->update(); });
    }
    enterAnim->stop();
    enterAnim->setStartValue(0.0);
    enterAnim->setEndValue(1.0);
    // The motes carry a gather's motion: its clock runs straight, the card showing only as they land.
    enterAnim->setEasingCurve(arrival == Arrival::GATHER ? QEasingCurve::Linear : QEasingCurve::OutCubic);
    enterT = 0.0;
    enterAnim->setDuration(support::motionMs(ms));
    enterAnim->start();
  }

  void IdleCard::wearArrival(QPainter& p, const QRectF& box) const {
    const double e = std::clamp(enterT, 0.0, 1.0);
    if (e >= 1.0) return;
    const QPointF c = box.center();
    switch (arrival) {
      case Arrival::GATHER:
        p.setOpacity(std::clamp((e - IDLE_CARD_FORM_FROM) / (1.0 - IDLE_CARD_FORM_FROM), 0.0, 1.0));
        return;
      case Arrival::GROW: {
        const double k = IDLE_CARD_ARRIVE_FROM + (1.0 - IDLE_CARD_ARRIVE_FROM) * e;
        p.translate(c);
        p.scale(k, k);
        p.translate(-c);
        p.setOpacity(e);
        return;
      }
      case Arrival::SLIDE:
        p.translate(0, (1.0 - e) * IDLE_CARD_SLIDE_PX);
        p.setOpacity(std::min(1.0, e * 1.6));
        return;
      case Arrival::NEON: {   // wiped in from the left behind the beams (browser revealNeon.js wipe)
        const double lit = std::clamp(e / IDLE_CARD_NEON_WIPE, 0.0, 1.0);
        p.setClipRect(QRectF(box.left() - 2, box.top() - 2, (box.width() + 4) * lit, box.height() + 4));
        p.setOpacity(0.4 + 0.6 * lit);
        return;
      }
    }
  }

  // Over the card once it is painted: Neon's rim traced in light (browser idleArrival.js → revealNeon.js).
  void IdleCard::paintArrivalLight(QPainter& p, const QRectF& box, const QColor& accent) const {
    if (arrival != Arrival::NEON || enterT >= 1.0) return;
    paintRevealNeon(p, box, true, std::clamp(enterT, 0.0, 1.0), accent, 10.0);
  }

  void IdleCard::dropHover() {
    if (hoverAnim) hoverAnim->stop();
    if (hover) host->unsetCursor();
    hover = false;
    hoverT = 0.0;
    host->setProperty("idleHoverT", hoverT);
  }

  // Hover the idle card the way the browser does (.idle-create-btn transitions colour,
  // lift and shadow over 0.2s) rather than snapping between two states.
  void IdleCard::setHover(bool on) {
    if (hover == on) return;
    hover = on;
    // The hand belongs to the button, so it appears exactly where the click works.
    if (on) host->setCursor(Qt::PointingHandCursor);
    else host->unsetCursor();
    if (!support::skinTraits().hasIdleCardMotion) return;   // a card that answers only the press: no blend, lift, settle or sweep
    if (!hoverAnim) {
      hoverAnim = new QVariantAnimation(host);
      hoverAnim->setDuration(200);
      hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
      QObject::connect(hoverAnim, &QVariantAnimation::valueChanged, host,
              [this](const QVariant& v) {
                hoverT = v.toDouble();
                host->setProperty("idleHoverT", hoverT);
                host->update();
              });
    }
    hoverAnim->stop();
    // Start from wherever the previous run got to, so a quick in-out doesn't jump.
    hoverAnim->setStartValue(hoverT);
    hoverAnim->setEndValue(on ? 1.0 : 0.0);
    hoverAnim->setDuration(support::motionMs(200));
    hoverAnim->start();

    // The glyph's own settle (iconMotion.json "image"). Restarted from 0 on every enter and LEFT TO
    // FINISH on leave - a settle ends at the rest pose (iconMotion.hpp IconMotionRunner).
    if (on && !support::motionReduced()) {
      if (!glyphAnim) {
        glyphAnim = new QVariantAnimation(host);
        glyphAnim->setDuration(int(IDLE_GLYPH_PLAY_MS));
        glyphAnim->setStartValue(0.0);
        glyphAnim->setEndValue(IDLE_GLYPH_PLAY_MS);
        QObject::connect(glyphAnim, &QVariantAnimation::valueChanged, host,
                [this](const QVariant& v) { glyphMs = v.toDouble(); host->update(); });
        // Back to the canon's own rest markup, so nothing marks a settled glyph as posed.
        QObject::connect(glyphAnim, &QVariantAnimation::finished, host,
                [this] { glyphMs = -1.0; host->update(); });
      }
      glyphAnim->stop();
      glyphAnim->setDuration(support::motionMs(int(IDLE_GLYPH_PLAY_MS)));
      glyphAnim->start();
    }

    // …and the glass sweep the browser gives every button on hover-enter
    // (layout.css ui-shimmer, 0.75s: a light band crossing from -135% to 135%).
    if (!on) return;
    if (!shimmerAnim) {
      shimmerAnim = new QVariantAnimation(host);
      shimmerAnim->setDuration(750);
      shimmerAnim->setStartValue(0.0);
      shimmerAnim->setEndValue(1.0);
      shimmerAnim->setEasingCurve(shimmerEase());   // the browser's `ease`, not a slow start
      // Mirrored to a property (ShimmerOverlay's idiom), so a test samples the band, not the clock.
      QObject::connect(shimmerAnim, &QVariantAnimation::valueChanged, host, [this](const QVariant& v) {
        shimmerT = v.toDouble();
        host->setProperty("idleSweepProgress", shimmerT);
        host->update();
      });
      QObject::connect(shimmerAnim, &QVariantAnimation::finished, host, [this] {
        shimmerT = -1.0;
        host->setProperty("idleSweepProgress", shimmerT);
        host->update();
      });
    }
    shimmerAnim->stop();
    shimmerT = 0.0;
    shimmerAnim->setDuration(support::motionMs(750));
    shimmerAnim->start();
  }

  // The sun: keyframes 0 → −1.6, 70% → +0.3, 100% → 0 on the settle default (OutBack).
  double idleGlyphOrbDy(double ms) {
    const double local = ms - IDLE_GLYPH_ORB_DELAY_MS;
    if (local <= 0) return IDLE_GLYPH_ORB_DROP;
    const double pct = 100.0 * local / IDLE_GLYPH_ORB_MS;
    if (pct >= 100.0) return 0.0;
    const QEasingCurve ease(QEasingCurve::OutBack);   // iconMotion.json defaults.settle
    if (pct <= 70.0) {
      const double u = ease.valueForProgress(pct / 70.0);
      return IDLE_GLYPH_ORB_DROP + (IDLE_GLYPH_ORB_OVERSHOOT - IDLE_GLYPH_ORB_DROP) * u;
    }
    return IDLE_GLYPH_ORB_OVERSHOOT
           * (1.0 - ease.valueForProgress((pct - 70.0) / 30.0));
  }

  // The ridge: stroke-dashoffset 23 → 0 is the polyline revealed from its start.
  QPolygonF idleGlyphRidgeUpTo(double frac) {
    const QVector<QPointF> pts{{21, 15}, {16, 10}, {5, 21}};
    QPolygonF drawn;
    drawn << pts.first();
    double left = std::max(0.0, frac) * IDLE_GLYPH_RIDGE_LEN;
    for (int i = 1; i < pts.size() && left > 0.0; ++i) {
      const QPointF d = pts[i] - pts[i - 1];
      const double len = std::hypot(d.x(), d.y());
      if (left >= len) { drawn << pts[i]; left -= len; continue; }
      drawn << pts[i - 1] + d * (left / len);
      left = 0.0;
    }
    return drawn;
  }

}  // namespace stencil::gui
