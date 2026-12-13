#include "strokeLooks.hpp"

#include "../../support/genie/neonLight.hpp"   // NEON_THIN, hash, withAlpha
#include "dustKit.hpp"                          // support::MoteSprites

#include <QRadialGradient>
#include <functional>

namespace stencil::gui::stroke {

  namespace {
    constexpr double TAU = 6.28318530717958648;
    // The particle tail: a mote per this many px of the segment, within a floor and a ceiling; the sparks behind Neon's head.
    constexpr double MOTE_EVERY_PX = 3.0;
    constexpr int MIN_MOTES = 24;
    constexpr int MAX_MOTES = 120;
    constexpr int NEON_SPARKS = 5;
    using support::DrawingStyle;
    using support::genie::NEON_THIN;

    using support::genie::light::hash;
    // The colour at alpha `a` (light::withAlpha).
    QColor alpha(const QColor& c, double a) { return support::genie::light::withAlpha(c, a); }
    double seedOf(const Flight& f) { return std::round(f.to.x() * 7 + f.to.y() * 13); }

    void dot(QPainter& p, const QPointF& at, double r, const QColor& c) {
      p.setPen(Qt::NoPen);
      p.setBrush(c);
      p.drawEllipse(at, r, r);
    }
    void flare(QPainter& p, const QPointF& at, const QColor& c, double size, double a) {
      QRadialGradient g(at, size);
      g.setColorAt(0, alpha(Qt::white, a));
      g.setColorAt(0.3, alpha(c, a));
      g.setColorAt(1, alpha(c, 0));
      p.setPen(Qt::NoPen);
      p.setBrush(g);
      p.drawEllipse(at, size, size);
    }
    // The segments the vertex at `i` hangs between, in the drawn points.
    void eachNeighbour(const LookFrame& k, const std::function<void(const QPointF&)>& fn) {
      for (int j : {k.i - 1, k.i + 1})
        if (j >= 0 && j < k.poly.size()) fn(k.poly[j]);
    }

    // The line draws itself from its start to the vertex under a tail of motes along all of it: thick and bright at the
    // tip, looser and fainter back toward the start; once it lands the tail drifts off the line and fades.
    void particlesTail(QPainter& p, const Flight& f, const Phase& ph, const LookFrame& k) {
      const QPointF d = f.to - f.from, at = k.poly[k.i];
      const double len = std::hypot(d.x(), d.y());
      if (len < 1.0) return;
      const QPointF u = d / len, n(-u.y(), u.x());
      const double drawn = std::hypot(at.x() - f.from.x(), at.y() - f.from.y());
      const int count = std::min(MAX_MOTES, std::max(MIN_MOTES, int(std::lround(len / MOTE_EVERY_PX))));
      const double size = std::max(1.0, k.thickness * 0.55), gone = ph.fly < 1 ? 0.0 : ph.ripple, seed = seedOf(f);
      if (gone >= 1.0) return;   // faded out: every mote is clear
      const double fade = std::pow(1 - gone, 1.4);
      // Each mote a cached sprite blitted in device space (desktop-qt.md: ~30x cheaper than an ellipse per mote); a
      // view that is more than moved and evenly scaled, or a mote past the sprites' largest, draws as an ellipse.
      static support::MoteSprites sprites;
      constexpr double SPRITE_MAX_R = support::MoteSprites::RADIUS_STEP * support::MoteSprites::MAX_RADIUS_STEPS;
      const QTransform view = p.transform();
      const bool blit = view.type() <= QTransform::TxScale && view.m11() == view.m22() && view.m11() > 0 &&
                        size * 1.4 * view.m11() <= SPRITE_MAX_R;
      // MoteSprites snaps a centre down to its half device px; a quarter of one more makes that the nearest half.
      const double snap = 0.25 / std::max<qreal>(1, p.device()->devicePixelRatio());
      p.save();
      if (blit) {
        p.resetTransform();
        p.setRenderHint(QPainter::Antialiasing, false);   // the sprite carries its own: the raster engine's 1:1 blit
      }
      for (int m = 0; m < count; ++m) {
        const double h = hash(seed + m, 2), age = (m + hash(m, seed)) / count;   // 0 at the tip, 1 at the start
        const QColor ink = alpha(k.color, (1 - 0.75 * age) * fade);
        if (ink.alpha() == 0) continue;
        const double drift = (h - 0.5) * 2 * (2 + 14 * age + 18 * gone) + std::sin(ph.fly * 9 + m) * 2 * age;
        const QPointF spot = at - u * (age * drawn) + n * drift - QPointF(0, (4 * age + 10 * gone) * h);
        const double r = size * (1.4 - 0.7 * age);
        if (blit) sprites.draw(p, view.map(spot) + QPointF(snap, snap), r * view.m11(), ink);
        else dot(p, spot, r, ink);
      }
      p.restore();
      if (ph.fly < 1) dot(p, at, size * 1.7, k.color);
    }

    // Neon's tube: wide, faint and coloured, then narrower and brighter, over every dragged segment.
    void neonTube(QPainter& p, const LookFrame& k, double a) {
      if (a <= 0) return;
      for (const auto& [w, op] : {std::pair{18.0, 0.08}, {10.0, 0.16}, {4.0, 0.35}}) {
        p.setPen(QPen(alpha(k.color, op * a), (k.thickness + w) * NEON_THIN, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        eachNeighbour(k, [&](const QPointF& from) { p.drawLine(from, k.poly[k.i]); });
      }
    }

    void neonFlying(QPainter& p, const Flight& f, const Phase& ph, const LookFrame& k) {
      const QPointF at = k.poly[k.i];
      p.setPen(QPen(alpha(Qt::white, 0.9), std::max(1.0, k.thickness * 0.4 * NEON_THIN), Qt::SolidLine, Qt::RoundCap));
      eachNeighbour(k, [&](const QPointF& from) { p.drawLine(from, at); });
      flare(p, at, k.color, k.r * 4.5, 1.0);
      const QPointF d = f.to - f.from;
      const double len = std::max(1.0, std::hypot(d.x(), d.y())), seed = seedOf(f);
      const QPointF u = d / len, n(-u.y(), u.x());
      for (int s = 0; s < NEON_SPARKS; ++s) {
        const double h = hash(seed + s, std::floor(ph.fly * 30)), back = k.r * (1.5 + 5 * h), off = (hash(s, seed) - 0.5) * k.r * 3;
        flare(p, at - u * back + n * off, k.color, 1.6 + 1.4 * h, 1 - h);
      }
    }

    void neonLanding(QPainter& p, const Phase& ph, const LookFrame& k) {
      const QPointF at = k.poly[k.i];
      const double a = std::pow(1 - ph.ripple, 1.4);
      flare(p, at, k.color, k.r * (3 + 5 * ph.ripple), a);
      p.setPen(QPen(alpha(k.color, a), std::max(1.0, k.r * 0.4 * NEON_THIN), Qt::SolidLine, Qt::RoundCap));
      for (int q = 0; q < 4; ++q) {
        const double ang = q * TAU / 4 + TAU / 8, d0 = k.r * (1 + 2 * ph.ripple), d1 = k.r * (2.2 + 5 * ph.ripple);
        const QPointF dir(std::cos(ang), std::sin(ang));
        p.drawLine(at + dir * d0, at + dir * d1);
      }
    }
  }  // namespace

  double lookPace(DrawingStyle look) {
    return look == DrawingStyle::PARTICLES ? 1.2 : look == DrawingStyle::NEON ? 0.4 : 1.0;
  }

  QPointF lookPoint(const Flight& f, double fly) {
    if (f.look == DrawingStyle::PARTICLES) return f.from + (f.to - f.from) * (1 - (1 - fly) * (1 - fly));   // a pen stroke
    if (f.look == DrawingStyle::NEON) return f.from + (f.to - f.from) * fly;   // a laser shot: straight, one speed
    return flyPoint(f.from, f.to, fly, f.bow);
  }

  bool hidesVertex(const Flight& f, const Phase& ph) { return f.look == DrawingStyle::PARTICLES && ph.fly < 1.0; }

  void paintLookUnder(QPainter& p, const Flight&, const Phase& ph, const LookFrame& k) {
    if (k.i < 0 || k.i >= k.poly.size()) return;
    p.save();   // laid over the picture, never added: on a white blank added light washed out (browser strokeFx.js)
    neonTube(p, k, ph.fly < 1 ? 1.0 : std::pow(1 - ph.ripple, 1.2));
    p.restore();
  }

  void paintLookOver(QPainter& p, const Flight& f, const Phase& ph, const LookFrame& k) {
    if (k.i < 0 || k.i >= k.poly.size()) return;
    p.save();
    if (f.look == DrawingStyle::PARTICLES) {
      particlesTail(p, f, ph, k);
    } else {
      if (ph.fly < 1.0) neonFlying(p, f, ph, k);
      else neonLanding(p, ph, k);
    }
    p.restore();
  }

}  // namespace stencil::gui::stroke
