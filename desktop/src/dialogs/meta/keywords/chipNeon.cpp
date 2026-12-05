#include "chipNeon.hpp"

#include "../../../support/skinPrefs.hpp"
#include "../../../support/uiTimings.hpp"
#include "../../../support/retrowave/tokens.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace stencil::gui {

  namespace {
    constexpr double ROOT2 = 1.4142135623730951;

    // The keyframes' stops, straight between them (the browser's `linear` timing).
    double along(std::initializer_list<std::pair<double, double>> keys, double t) {
      std::pair<double, double> prev = *keys.begin();
      for (const auto& k : keys) {
        if (t <= k.first)
          return k.first <= prev.first ? k.second : prev.second + (k.second - prev.second) * (t - prev.first) / (k.first - prev.first);
        prev = k;
      }
      return prev.second;
    }
  }  // namespace

  ChipNeonFrame chipNeonAt(bool in, double t) {
    t = std::clamp(t, 0.0, 1.0);
    if (in)
      return {along({{0, 0}, {0.3, 1}, {1, 1}}, t), along({{0, 0}, {0.3, 1}, {0.65, 1}, {1, 0}}, t),
              along({{0, 1}, {0.3, 1}, {1, 0}}, t)};
    return {along({{0, 1}, {0.08, 0.2}, {0.16, 0.95}, {0.24, 0.15}, {0.32, 0.7}, {0.4, 0.1}, {CHIP_NEON_LEAVE_HOLD, 0}, {1, 0}}, t),
            along({{0, 1}, {CHIP_NEON_LEAVE_HOLD, 0}, {1, 0}}, t), 1.0 - t};
  }

  double chipNeonFold(double t) {
    if (t <= CHIP_NEON_LEAVE_HOLD) return 1.0;
    static const QEasingCurve fold = support::cubicBezier(0.2, 0.8, 0.2, 1);
    return 1.0 - fold.valueForProgress(std::min(1.0, (t - CHIP_NEON_LEAVE_HOLD) / (1.0 - CHIP_NEON_LEAVE_HOLD)));
  }

  QColor chipNeonColor(const QColor& accent) {
    return support::skinLook().chipNeon(accent, support::skinDark());
  }

  // --kw-neon-glow: a 1.5px ring, a 12px blur and a 28px one at 70%, each scaled by the glow from none; a blur of b
  // covers 0.5·erfc(d / (σ√2)) at d past the edge, σ = b / 2, and the layers stack source-over.
  void paintChipNeonHalo(QPainter& p, const QRectF& box, const QColor& neon, const ChipNeonFrame& f) {
    if (f.opacity <= 0 || box.isEmpty()) return;
    const double radius = std::min(box.height(), box.width()) / 2;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(Qt::NoBrush);
    if (const double g = f.glow; g > 0) {
      QPainterPath outside;
      outside.addRect(box.adjusted(-CHIP_NEON_REACH, -CHIP_NEON_REACH, CHIP_NEON_REACH, CHIP_NEON_REACH));
      QPainterPath pill;
      pill.addRoundedRect(box, radius, radius);
      p.setClipPath(outside.subtracted(pill));   // box-shadow lies outside the border box only
      const double spread = 1.5 * g, sigma12 = 6.0 * g, sigma28 = 14.0 * g;
      const int reach = std::min(CHIP_NEON_REACH, int(std::ceil(spread + 3 * sigma28)));
      for (int d = 0; d < reach; ++d) {
        const double mid = d + 0.5;
        const double ring = std::clamp(spread - d, 0.0, 1.0) * g;
        const double a12 = g * 0.5 * std::erfc(mid / (sigma12 * ROOT2));
        const double a28 = 0.7 * g * 0.5 * std::erfc(mid / (sigma28 * ROOT2));
        QColor c = neon;
        c.setAlphaF(float((1 - (1 - ring) * (1 - a12) * (1 - a28)) * f.opacity));
        p.setPen(QPen(c, 1.0));
        p.drawRoundedRect(box.adjusted(-mid, -mid, mid, mid), radius + mid, radius + mid);
      }
      p.setClipping(false);
    }
    if (f.rim > 0) {
      QColor c = neon;
      c.setAlphaF(float(f.rim * f.opacity));
      p.setPen(QPen(c, 1.0));
      p.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5, radius - 0.5);
    }
    p.restore();
  }

}  // namespace stencil::gui
