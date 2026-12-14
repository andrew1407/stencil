#include "logoStageCloud.hpp"

#include "logoStageRules.hpp"

#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    double roll(const StageRnd& rnd) { return rnd ? rnd() : QRandomGenerator::global()->generateDouble(); }
    double lerp(const double range[2], double t) { return range[0] + (range[1] - range[0]) * t; }
  }  // namespace

  OutlinePoint outlinePoint(double w, double h, double u) {
    double d = fract(u) * 2 * (w + h);
    if (d < w) return {d - w / 2, -h / 2, 0, -1};
    if ((d -= w) < h) return {w / 2, d - h / 2, 1, 0};
    if ((d -= h) < w) return {w / 2 - d, h / 2, 0, 1};
    return {-w / 2, h / 2 - (d - w), -1, 0};
  }

  namespace {
    // Born anywhere along the box's edge, thrown out along its normal leaning off the centre, so the corners spray.
    StageMote rimMote(double size, double reach, const StageRnd& rnd, const StageRim& rim) {
      const LogoStageConfig& cfg = logoStageConfig();
      const OutlinePoint p = outlinePoint(rim.w, rim.h, roll(rnd));
      const double d = std::hypot(p.x, p.y) > 0 ? std::hypot(p.x, p.y) : 1;
      const double angle = std::atan2(p.ny + 0.35 * p.y / d, p.nx + 0.35 * p.x / d) + (roll(rnd) - 0.5) * 2 * rim.spread * 2 * PI;
      const double speed = lerp(cfg.cloudSpeedShare, roll(rnd)) * size * reach;
      StageMote m;
      m.x = p.x;
      m.y = p.y;
      m.vx = std::cos(angle) * speed;
      m.vy = std::sin(angle) * speed;
      m.life = lerp(cfg.cloudLifeMs, roll(rnd));
      m.r = lerp(cfg.cloudSizeShare, roll(rnd)) * size * 0.5;
      m.w = roll(rnd);
      m.len = size * cfg.cloudStyleThrowShare;
      return m;
    }
  }  // namespace

  StageMote newStageMote(double size, double reach, const QPointF& dir, const StageRnd& rnd, const StageRim* rim) {
    const LogoStageConfig& cfg = logoStageConfig();
    // With a heading the grains form a PLUME clear of the mark: born a gap behind it, thrown
    // further back, so the trail reads beside the icon instead of under it. `dir`'s LENGTH is how
    // strongly it forms, so the ring becomes a tail as the mark picks up speed instead of at a step.
    const double pull = std::min(1.0, std::hypot(dir.x(), dir.y()));
    if (rim && (pull == 0 || roll(rnd) >= pull)) return rimMote(size, reach, rnd, *rim);
    const double spread = PI - (PI - cfg.cloudTailSpreadTurns * 2 * PI) * pull;
    const double angle = pull > 0 ? std::atan2(-dir.y(), -dir.x()) + (roll(rnd) - 0.5) * 2 * spread
                                  : roll(rnd) * 2 * PI;
    const double speed = lerp(cfg.cloudSpeedShare, roll(rnd)) * size * reach
                         * (1.0 + (cfg.cloudTailSpeedScale - 1.0) * pull);
    // At rest a grain is born along the mark's own rounded-square outline — a ring of radius size/2
    // buries its four corners under the art — and slides out to the plume's gap as the tail forms.
    const QPointF ring = markEdge(size, angle);
    const double gap = size * cfg.cloudTailGapShare;
    const QPointF at(ring.x() + (std::cos(angle) * gap - ring.x()) * pull,
                     ring.y() + (std::sin(angle) * gap - ring.y()) * pull);
    StageMote m;
    m.x = at.x();
    m.y = at.y();
    m.vx = std::cos(angle) * speed;
    m.vy = std::sin(angle) * speed;
    m.life = lerp(cfg.cloudLifeMs, roll(rnd));
    m.r = lerp(cfg.cloudSizeShare, roll(rnd)) * size * 0.5;
    m.w = roll(rnd);
    m.len = size * cfg.cloudStyleThrowShare;
    return m;
  }

  // Under lineMinPx a streak or a wave reads as a dash, so it wears its style's body shape.
  StageMote styleStageMote(StageMote m, ParticleStyle style, GrainShape discShape) {
    m.a = fract(m.w * 5.19 + 0.63) * 2 * PI;
    m.shape = grainShape(style, m.w);
    if (m.shape == GrainShape::DISC) m.shape = discShape;
    const bool isLine = m.shape == GrainShape::STREAK || m.shape == GrainShape::WAVE;   // water and fire only
    if (isLine && m.r < logoStageConfig().cloudLineMinPx)
      m.shape = style == ParticleStyle::FIRE ? GrainShape::TRIANGLE : GrainShape::OVAL;
    return m;
  }

  bool stepStageMote(StageMote& m, double dt) {
    const double k = dt / 1000.0, drag = std::exp(-dt / 700.0);
    m.x += m.vx * k;
    m.y += m.vy * k;
    m.a += m.spin * k;
    m.vx *= drag;
    m.vy *= drag;
    m.age += dt;
    return m.age < m.life;
  }

  double stageMoteAlpha(const StageMote& m) {
    const double p = m.life > 0 ? m.age / m.life : 1.0;
    return p < 0.1 ? p / 0.1 : 1 - (p - 0.1) / 0.9;
  }

  int spawnStageCount(double boost, double dt, const StageRnd& rnd) {
    const double n = logoStageConfig().cloudRate * boost * (dt / 16.7);
    return int(std::floor(n)) + (roll(rnd) < std::fmod(n, 1.0) ? 1 : 0);
  }

  double drawnStageAlpha(double alpha) {
    return alpha < 0.01 ? 0.0 : std::round(std::min(alpha, 1.0) * 9) / 9;
  }

  void LogoStageCloud::setStyle(ParticleStyle style, bool on) {
    this->style = style;
    this->on = on;
    motes.clear();
  }

  void LogoStageCloud::clear() { motes.clear(); }

  void LogoStageCloud::step(double dt, double size, double boost, const QPointF& dir,
                            const StageRnd& rnd, const StageBirths& births) {
    if (!on) return;
    const int cap = births.cap > 0 ? births.cap : logoStageConfig().cloudMaxLive;
    const int want = std::min(spawnStageCount(boost * tuning.rateShare * births.births, dt, rnd), cap - int(motes.size()));
    const double turn = tuning.swirlTurns * 2 * PI * (1 - std::min(1.0, std::hypot(dir.x(), dir.y())));
    const double c = std::cos(turn), s = std::sin(turn);
    for (int i = 0; i < want; ++i) {
      StageMote m = newStageMote(size, boost, dir, rnd, births.rim);
      m.r *= tuning.grainScale;
      if (tuning.spinTurns) m.spin = (roll(rnd) * 2 - 1) * tuning.spinTurns * 2 * PI;
      const double vx = m.vx * c - m.vy * s, vy = m.vx * s + m.vy * c;
      m.vx = vx;
      m.vy = vy;
      motes.push_back(styleStageMote(m, style, tuning.discShape));
    }
    motes.erase(std::remove_if(motes.begin(), motes.end(), [dt](StageMote& m) { return !stepStageMote(m, dt); }),
                motes.end());
  }

  namespace {
    // The style's drift points out of the mark, not down the screen, so the ring stays even.
    QPointF drifted(const StageMote& m, const StyleFrame& f) {
      const double d = std::hypot(m.x, m.y);
      if (d <= 0) return QPointF(m.x + f.sx, m.y + f.sy);
      const double ux = m.x / d, uy = m.y / d, out = std::abs(f.sy);
      return QPointF(m.x + ux * out + uy * f.sx, m.y + uy * out - ux * f.sx);
    }
  }  // namespace

  QPointF LogoStageCloud::placed(const StageMote& m, double ms) const {
    const double prog = m.life > 0 ? std::min(1.0, m.age / m.life) : 1.0;
    return drifted(m, styleFrame(style, prog, prog, m.w, m.len, ms));
  }

  void LogoStageCloud::draw(QPainter& p, const QPointF& at, double ms, const QColor& accent,
                            const QColor& shade, bool dark, double scale) {
    if (!on || motes.isEmpty()) return;
    for (const StageMote& m : motes) {
      const double prog = m.life > 0 ? std::min(1.0, m.age / m.life) : 1.0;
      const StyleFrame f = styleFrame(style, prog, prog, m.w, m.len, ms);
      const double alpha = drawnStageAlpha(stageMoteAlpha(m) * f.glow);
      if (alpha <= 0) continue;
      const int tint = tintOf(m.w);
      const double mix = tint < 0 && style == ParticleStyle::DUST ? dustMix(m.w, false) : f.mix;
      // The sprite paints at its colour's alpha, so the fade travels in the colour.
      QColor colour = tintedStop(accent, shade, mix, tint, dark);
      colour.setAlphaF(alpha);
      sprites.draw(p, at + drifted(m, f) * scale, m.r * f.scale * scale, colour, m.shape, m.a);
    }
    p.setOpacity(1.0);
  }

}  // namespace stencil::support
