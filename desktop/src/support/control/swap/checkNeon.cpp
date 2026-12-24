#include "checkNeon.hpp"

#include "../../genie/neonControl.hpp"   // rimArms, spanTo, glowLine, flareAt
#include "../../motionPrefs.hpp"
#include "../../vsync/FramePulse.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::gui {

  namespace {
    // Glow room around the box (px) and the rim's corner radius.
    constexpr int PAD_PX = 12;
    constexpr double RADIUS_PX = 3.0;
    constexpr double RIM_CLOSED = 0.55;   // the share of the play at which the rim has met and the tick lands
    // The tick, in shares of the box: down into the elbow, then up to the right.
    constexpr double TICK[3][2] = {{0.22, 0.52}, {0.42, 0.72}, {0.8, 0.3}};
    using support::genie::light::ease;
    using support::genie::light::hash;

    // `pts` as the check's light, `width` wide (browser checkNeon.js GLOW).
    void glow(QPainter& p, const QVector<QPointF>& pts, const QColor& c, double alpha, double width) {
      support::genie::glowLine(p, pts, c, alpha, {{5.0, 0.14}, {2.2, 0.4}, {1.0, 0.95}}, 0.45, width);
    }
  }  // namespace

  void paintCheckNeon(QPainter& p, const QRectF& r, bool on, double t, const QColor& accent) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(Qt::NoBrush);   // laid over, never added: on a light dialog added light washed out white
    const double fade = on ? 1 - ease((t - 0.75) / 0.25) : 1 - ease((t - 0.55) / 0.45);
    const double traced = on ? ease(t / RIM_CLOSED) : 1 - ease(t / 0.7);
    // The rim's two halves, each from the middle of the left side round to the middle of the right (browser rimArms).
    for (const QVector<QPointF>& arm : support::genie::rimArms(r, RADIUS_PX)) glow(p, support::genie::spanTo(arm, traced), accent, fade, 1.6);
    QVector<QPointF> tick;
    for (const auto& [u, v] : TICK) tick.push_back({r.left() + r.width() * u, r.top() + r.height() * v});
    const double drawn = on ? ease((t - 0.3) / 0.45) : 1.0;
    const double flicker = on ? 1.0 : (hash(std::floor(t * 24)) < 0.3 ? 0.35 : 1.0) * (1 - ease((t - 0.1) / 0.5));
    if (drawn > 0) {
      const QVector<QPointF> pts = support::genie::spanTo(tick, drawn);
      glow(p, pts, accent, fade * flicker, 2.2);
      if (on && drawn < 1) support::genie::flareAt(p, pts.back(), accent, 6, 1);
    }
    p.restore();
  }

  CheckNeonOverlay::CheckNeonOverlay(QWidget* host, const QRect& at, bool on, const QPixmap& ticked)
      : QWidget(host), box(PAD_PX, PAD_PX, at.width(), at.height()), on(on), ticked(ticked), accent(support::particleAccent()),
        ms(std::max(1, support::motionMs(CHECK_NEON_MS))) {
    setObjectName(QString::fromLatin1(CHECK_NEON_OBJECT_NAME));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setGeometry(at.adjusted(-PAD_PX, -PAD_PX, PAD_PX, PAD_PX));
    raise();
    show();
    clock.start();
    auto* tick = new support::FrameTicker(this, [this] {
      t = clock.nsecsElapsed() / 1e6 / ms;
      if (t >= 1.0) { hide(); deleteLater(); return; }
      update();
    });
    tick->start();
  }

  CheckNeonOverlay* CheckNeonOverlay::play(QWidget* host, const QRect& at, bool on, const QPixmap& ticked) {
    if (!host || at.width() < 6 || at.height() < 6) return nullptr;
    for (QWidget* old : host->findChildren<QWidget*>(QString::fromLatin1(CHECK_NEON_OBJECT_NAME), Qt::FindDirectChildrenOnly))
      if (old->geometry().center() == at.center()) delete old;   // and its hold on the box with it
    return new CheckNeonOverlay(host, at, on, ticked);
  }

  void CheckNeonOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setOpacity(on ? ease((t - RIM_CLOSED) / (1 - RIM_CLOSED)) : 1 - ease(t / RIM_CLOSED));
    p.drawPixmap(box.topLeft(), ticked);
    p.setOpacity(1.0);
    paintCheckNeon(p, box, on, t, accent);
  }

}  // namespace stencil::gui
