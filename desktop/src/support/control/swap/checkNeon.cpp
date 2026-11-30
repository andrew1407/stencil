#include "checkNeon.hpp"

#include "../../genie/neonPaint.hpp"   // neonRim, rimSpan, NEON_THIN
#include "../../motionPrefs.hpp"
#include "../../vsync/FramePulse.hpp"

#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace stencil::gui {

  namespace {
    // Glow room around the box (px) and the rim's corner radius.
    constexpr int PAD_PX = 12;
    constexpr double RADIUS_PX = 3.0;
    // The tick, in shares of the box: down into the elbow, then up to the right.
    constexpr double TICK[3][2] = {{0.22, 0.52}, {0.42, 0.72}, {0.8, 0.3}};
    using support::genie::light::clamp01;
    using support::genie::light::ease;
    using support::genie::light::hash;
    using support::genie::light::withAlpha;

    // `pts` from its start to `k` (0–1) of its length (browser checkNeon.js partial).
    QVector<QPointF> partial(const QVector<QPointF>& pts, double k) {
      const QVector<double> lens = support::genie::rimLengths(pts);
      return support::genie::rimSpan(pts, lens, 0, lens.back() * clamp01(k));
    }
    void glow(QPainter& p, const QVector<QPointF>& pts, const QColor& c, double alpha, double width) {
      if (pts.size() < 2 || alpha <= 0) return;
      const std::pair<double, double> layers[] = {{5.0, 0.14}, {2.2, 0.4}, {1.0, 0.95}};
      for (const auto& [k, a] : layers) {
        p.setPen(QPen(withAlpha(c, a * alpha), width * k * support::genie::NEON_THIN, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(pts.constData(), int(pts.size()));
      }
      p.setPen(QPen(withAlpha(Qt::white, alpha), width * 0.45 * support::genie::NEON_THIN, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawPolyline(pts.constData(), int(pts.size()));
    }
  }  // namespace

  void paintCheckNeon(QPainter& p, const QRectF& r, bool on, double t, const QColor& accent) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(Qt::NoBrush);   // laid over, never added: on a light dialog added light washed out white
    // The rim's two halves, each from the middle of the left side round to the middle of the right (browser neonRim).
    const QVector<QPointF> rim = support::genie::neonRim(r, support::genie::Side::LEFT, RADIUS_PX);
    const qsizetype half = (rim.size() + 1) / 2;
    QVector<QPointF> down = rim.mid(half);
    std::reverse(down.begin(), down.end());
    const double fade = on ? 1 - ease((t - 0.75) / 0.25) : 1 - ease((t - 0.55) / 0.45);
    const double traced = on ? ease(t / 0.55) : 1 - ease(t / 0.7);
    glow(p, partial(rim.mid(0, half + 1), traced), accent, fade, 1.6);
    glow(p, partial(down, traced), accent, fade, 1.6);
    QVector<QPointF> tick;
    for (const auto& [u, v] : TICK) tick.push_back({r.left() + r.width() * u, r.top() + r.height() * v});
    const double drawn = on ? ease((t - 0.3) / 0.45) : 1.0;
    const double flicker = on ? 1.0 : (hash(std::floor(t * 24)) < 0.3 ? 0.35 : 1.0) * (1 - ease((t - 0.1) / 0.5));
    if (drawn > 0) {
      const QVector<QPointF> pts = partial(tick, drawn);
      glow(p, pts, accent, fade * flicker, 2.2);
      if (on && drawn < 1) {
        QRadialGradient g(pts.back(), 6);
        g.setColorAt(0, Qt::white);
        g.setColorAt(0.25, withAlpha(accent, 0.8));
        g.setColorAt(1, withAlpha(accent, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(pts.back(), 6, 6);
      }
    }
    p.restore();
  }

  CheckNeonOverlay::CheckNeonOverlay(QWidget* host, const QRect& at, bool on)
      : QWidget(host), box(PAD_PX, PAD_PX, at.width(), at.height()), on(on), accent(support::particleAccent()),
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

  CheckNeonOverlay* CheckNeonOverlay::play(QWidget* host, const QRect& at, bool on) {
    if (!host || at.width() < 6 || at.height() < 6) return nullptr;
    for (QWidget* old : host->findChildren<QWidget*>(QString::fromLatin1(CHECK_NEON_OBJECT_NAME), Qt::FindDirectChildrenOnly))
      if (old->geometry().center() == at.center()) { old->hide(); old->deleteLater(); }
    return new CheckNeonOverlay(host, at, on);
  }

  void CheckNeonOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    paintCheckNeon(p, box, on, t, accent);
  }

}  // namespace stencil::gui
