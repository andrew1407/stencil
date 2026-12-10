#pragma once
// One eased part of a feelstencil tile's lift (browser css/feelstencil/tiles.css transition: .16s ease-out): its progress
// toward on or off, and how far it shows; a reversal picks up where the last one stood, as a CSS transition does.
#include "../uiTimings.hpp"

#include <algorithm>

namespace stencil::support {

  struct FlEase {
    double progress = 0;
    bool rising = true;

    static double easeOut(double x) {
      static const QEasingCurve EASE = cubicBezier(0, 0, 0.58, 1);
      return EASE.valueForProgress(std::clamp(x, 0.0, 1.0));
    }
    // The progress at which the ease-out reaches `v`.
    static double easeOutAt(double v) {
      double lo = 0, hi = 1;
      for (int i = 0; i < 40; ++i) (easeOut((lo + hi) / 2) < v ? lo : hi) = (lo + hi) / 2;
      return (lo + hi) / 2;
    }
    double shown() const { return rising ? easeOut(progress) : 1 - easeOut(1 - progress); }
    // Toward `want`, dt ms on, `ms` end to end; true while it still moves.
    bool advance(bool want, double dt, double ms) {
      if (want != rising) {
        const double was = shown();
        rising = want;
        progress = want ? easeOutAt(was) : 1 - easeOutAt(1 - was);
      }
      const double next = want ? std::min(1.0, progress + dt / ms) : std::max(0.0, progress - dt / ms);
      const bool moved = next != progress;
      progress = next;
      return moved;
    }
  };

}  // namespace stencil::support
