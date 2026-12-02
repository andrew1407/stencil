#pragma once
// Neon's frame of a Sliding flight (GenieGhost): laser beams shot out of the opener at the window's rim, a
// neon frame traced round it from the side facing the opener with lasers chasing its two tips, the picture
// lit behind a lightning seam. `p` is the genie's progress (0 = at rest, 1 = in the opener).
// Browser port: js/ui/motion/genie/neon.js.
#include "genieWarp.hpp"
#include "neonLight.hpp"   // NEON_THIN

#include <QColor>
#include <QPainter>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QVector>
#include <array>
#include <cmath>

namespace stencil::support::genie {

  // Phases over the reveal (1 - p), as neon.js NEON_BEAMS / NEON_FRAME / NEON_LIGHT.
  struct NeonBeams { double from, span, stagger, fade; };
  struct NeonFrame { double from, span, fade; };
  struct NeonLight { double from, span; };
  inline constexpr NeonBeams NEON_BEAMS{0.0, 0.34, 0.007, 0.62};
  inline constexpr NeonFrame NEON_FRAME{0.22, 0.4, 0.86};
  inline constexpr NeonLight NEON_LIGHT{0.42, 0.5};
  // Glow reach past the window (px): the ghost is padded by this much.
  inline constexpr int NEON_PAD_PX = 36;
  // A window's opening under Neon takes this much longer, so its beams and tracing frame read (browser play.js).
  inline constexpr double NEON_MODAL_OPEN_PACE = 1.3;

  // The accent, its hue neighbours (±36°) the thin beams alternate with, and the frame's corner radius.
  struct NeonLook {
    std::array<QColor, 4> colors;
    double radius = 10.0;
  };
  NeonLook neonLook(const QColor& accent, double radius = 10.0, bool dark = true);

  // The window's rounded rim, closed, clockwise from the middle of the edge facing the opener.
  QVector<QPointF> neonRim(const QRectF& win, Side side, double radius = 10.0);
  // The arc length at each point of `pts`, and `pts` from arc length `a` to `b` as a polyline (browser neonRim.js).
  QVector<double> rimLengths(const QVector<QPointF>& pts);
  QVector<QPointF> rimSpan(const QVector<QPointF>& pts, const QVector<double>& lens, double a, double b);
  // The point at arc length `s`; `after`, when given, takes the index of the point past it.
  QPointF rimPoint(const QVector<QPointF>& pts, const QVector<double>& lens, double s, qsizetype* after = nullptr);

  // How much of the window is lit at `reveal` (1 - p), 0..1: the seam's place and a theme swap's hole.
  double neonLit(double reveal);

  namespace light { struct Buffers; }
  // One frame onto `p` (in the coordinates `win` and `icon` are in); a null `shot` paints only the light
  // (a theme swap, where the new palette itself shows behind the seam). `buffers` are the caller's own, kept between
  // its frames (neonFrame.hpp).
  void paintNeon(QPainter& painter, const QPixmap& shot, const QRectF& win, const QRectF& icon, Side side,
                 double p, const NeonLook& look, light::Buffers& buffers);

}  // namespace stencil::support::genie
