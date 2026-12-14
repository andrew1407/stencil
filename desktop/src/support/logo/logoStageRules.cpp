#include "logoStageRules.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
  }  // namespace

  const StageShow* showByName(const QString& name) {
    for (const StageShow& s : logoStageConfig().shows)
      if (s.name == name) return &s;
    return nullptr;
  }

  QStringList typedWords() {
    QStringList out;
    for (const StageShow& s : logoStageConfig().shows) out << s.name.toLower();
    return out;
  }

  // Two rows may share a colour, told apart by `motion`, `theme` and `drawing`; a custom hex row is held to them too.
  QString resolveShow(const QString& accentKey, MotionMode mode, bool dark, const QString& drawing) {
    const LogoStageConfig& cfg = logoStageConfig();
    const auto isOpen = [&](const StageShow& s) {
      return (s.motion.isEmpty() || motionModeFromKey(s.motion) == mode)
          && (s.theme.isEmpty() || (s.theme == QLatin1String("dark")) == dark)
          && (s.drawing.isEmpty() || s.drawing == drawing);
    };
    const auto needsOf = [](const StageShow& s) {
      return static_cast<int>(!s.motion.isEmpty()) + static_cast<int>(!s.theme.isEmpty())
           + static_cast<int>(!s.drawing.isEmpty());
    };
    // The narrowest row that opens wins: the JSON object reads back in key order, not the file's, so the browser's
    // row order (retrowave before neonOn) is kept by what each row asks for.
    const auto narrowest = [&](const auto& matches) -> const StageShow* {
      const StageShow* best = nullptr;
      for (const StageShow& s : cfg.shows)
        if (matches(s) && isOpen(s) && (!best || needsOf(s) > needsOf(*best))) best = &s;
      return best;
    };
    if (!accentKey.startsWith('#')) {
      const StageShow* best = narrowest([&](const StageShow& s) { return s.accents.contains(accentKey); });
      return best ? best->name : QString();
    }
    const QString hex = accentKey.trimmed().toLower();
    if (const StageShow* hit = narrowest([&](const StageShow& s) { return s.customHex == hex; })) return hit->name;
    const auto any = std::find_if(cfg.shows.begin(), cfg.shows.end(),
                                  [](const StageShow& s) { return s.customHex == QLatin1String("*"); });
    return any != cfg.shows.end() ? any->name : QString();
  }

  bool showHasCloud(const QString& name, ParticleStyle* out) {
    const StageShow* s = showByName(name);
    if (!s || isSkinEffect(s->effect)) return false;   // a skin toggle opens no stage
    if (!s->motion.isEmpty()) {
      if (out) *out = s->effect == StageEffect::FIRE ? ParticleStyle::FIRE
                    : s->effect == StageEffect::WATER ? ParticleStyle::WATER : ParticleStyle::DUST;
      return true;
    }
    // No motion of its own: it wears the user's particle style, dust when they run none. NEON is
    // the light itself and SUN its own ring of beams, so neither ever wears a cloud.
    if (s->effect == StageEffect::NEON || s->effect == StageEffect::SUN) return false;
    if (out) *out = showParticleStyle();
    return true;
  }

  QPointF markEdge(double size, double angle) {
    const double half = size * logoStageConfig().markEdgeShare;
    return boxEdge(half, half, std::min(size * logoStageConfig().markCornerShare, half), angle);
  }

  QPointF boxEdge(double halfW, double halfH, double corner, double angle) {
    const double c = std::cos(angle), s = std::sin(angle);
    const double r = std::min({corner, halfW, halfH});
    const double flatW = halfW - r, flatH = halfH - r;   // half-extents of the box the corners round off
    const double ac = std::abs(c), as = std::abs(s);
    double t;
    if (ac > 0 && (halfW / ac) * as <= flatH) t = halfW / ac;        // out through a vertical side
    else if (as > 0 && (halfH / as) * ac <= flatW) t = halfH / as;   // out through a horizontal one
    else {
      // Out through a corner: the ray meets the arc of radius r centred on (flatW, flatH).
      const double k = ac * flatW + as * flatH;
      t = k + std::sqrt(std::max(0.0, k * k - (flatW * flatW + flatH * flatH - r * r)));
    }
    return QPointF(c * t, s * t);
  }

  int bigLogoSize(int w, int h) { return qRound(std::min(w, h) * logoStageConfig().logoShare); }
  int bounceBigSize(int w, int h) { return qRound(std::min(w, h) * logoStageConfig().bounceBigShare); }
  int minLogoSize(int w, int h) { return qRound(std::min(w, h) * logoStageConfig().minShare); }

  bool roams(const QString& name) {
    const StageShow* s = showByName(name);
    return s && (s->effect == StageEffect::FOLLOW || s->effect == StageEffect::ESCAPE ||
                 s->effect == StageEffect::FLY);
  }

  int roamLogoSize(int w, int h) { return qRound(std::min(w, h) * logoStageConfig().roamShare); }

  QVector<QPointF> heartPoints(int w, int h, int n) {
    const LogoStageConfig& cfg = logoStageConfig();
    const int count = n > 0 ? n : cfg.heartPoints;
    QVector<QPointF> raw;
    raw.reserve(count);
    double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
    for (int i = 0; i < count; ++i) {
      const double t = (2 * PI * i) / count;
      const double x = 16 * std::pow(std::sin(t), 3);
      const double y = -(13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t));
      raw.push_back(QPointF(x, y));
      minX = std::min(minX, x); maxX = std::max(maxX, x);
      minY = std::min(minY, y); maxY = std::max(maxY, y);
    }
    const double k = (std::min(w, h) * (1 - 2 * cfg.heartInsetShare)) / std::max(maxX - minX, maxY - minY);
    const double bx = (minX + maxX) / 2, by = (minY + maxY) / 2;
    QVector<QPointF> out;
    out.reserve(count);
    for (const QPointF& p : raw)
      out.push_back(QPointF(std::round((w / 2.0 + (p.x() - bx) * k) * 100) / 100,
                            std::round((h / 2.0 + (p.y() - by) * k) * 100) / 100));
    return out;
  }

}  // namespace stencil::support
