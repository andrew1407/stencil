#pragma once
// Neon's show for a control or a card: its rim traced in as two laser arms from its left side with hot tips, landing in a
// flash; a hide flickers and retracts. A group led out of its opener plays it on each field at once.
// In the accent. Browser twin: js/ui/motion/control/revealNeon.js (paintRevealNeon, neonReveal).
#include "../../genie/neonControl.hpp"   // rimArms, spanTo, glowLine, flareAt

#include <QEasingCurve>
#include <QMargins>
#include <QPainter>
#include <QPixmap>
#include <QRect>
#include <QVector>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <functional>

namespace stencil::gui {

  // One frame at `t` (0–1) of a show (`on`) or a hide over the box `r`, in `p`'s coordinates.
  inline void paintRevealNeon(QPainter& p, const QRectF& r, bool on, double t, const QColor& accent, double radius = 5.0) {
    using support::genie::light::ease;
    using support::genie::light::hash;
    const double traced = on ? ease(t / 0.6) : 1 - ease((t - 0.2) / 0.7);
    const double flicker = on ? 1.0 : (hash(std::floor(t * 30)) < 0.35 ? 0.3 : 1.0);
    const double fade = (on ? 1 - ease((t - 0.72) / 0.28) : 1 - ease((t - 0.6) / 0.4)) * flicker;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(Qt::NoBrush);
    for (const QVector<QPointF>& arm : support::genie::rimArms(r, std::min({radius, r.height() / 2, r.width() / 2}))) {
      const QVector<QPointF> pts = support::genie::spanTo(arm, traced);
      if (pts.size() < 2 || fade <= 0) continue;
      support::genie::glowLine(p, pts, accent, fade, {{9.0, 0.12}, {4.0, 0.38}, {1.8, 0.95}}, 0.8);
      if (on && traced < 1) support::genie::flareAt(p, pts.back(), accent, 7, 1);
    }
    if (on && t > 0.55) support::genie::flareAt(p, r.center(), accent, std::max(r.width(), r.height()) * 0.7, 0.35 * fade);
    p.restore();
  }

  inline constexpr const char* REVEAL_NEON_OBJECT_NAME = "stencilRevealNeon";
  // A badge's light frames its whole content box, clear of its text (browser revealControls `whole`), as its slot slides.
  inline constexpr const char* NEON_WHOLE_PROPERTY = "neonWhole";
  // The rim the light last traced, in its window's coordinates.
  inline constexpr const char* NEON_RIM_PROPERTY = "stencilNeonRim";
  // Clearance (px) between a whole-framed badge's content and its rim (browser RIM_GAP_PX).
  inline constexpr int RIM_GAP_PX = 4;

  // The rim over a group photographed at `g` whose slot is `slot` wide now: `whole`, its content box (inside `margins`)
  // with RIM_GAP_PX all round; else the slot inside `g` (browser rimBox).
  inline QRect neonRimBox(const QRect& g, int slot, const QMargins& margins, bool whole) {
    if (whole) return g.marginsRemoved(margins).adjusted(-RIM_GAP_PX, -RIM_GAP_PX, RIM_GAP_PX, RIM_GAP_PX);
    return slot >= 2 ? QRect(g.topLeft(), QSize(std::min(slot, g.width()), g.height())) : g;
  }
  // A control's own rim traced in and out, ms (browser projectNameField.js neonReveal).
  inline constexpr int NEON_REVEAL_IN_MS = 260;
  inline constexpr int NEON_REVEAL_OUT_MS = 220;

  // A group led out of its opener opens almost at once and folds only as the light goes home (browser NEON_GROW_EASE
  // cubic-bezier(0.1, 0.9, 0.2, 1), NEON_FOLD_EASE cubic-bezier(0.9, 0, 1, 0.4)).
  QEasingCurve neonGrowEase();
  QEasingCurve neonFoldEase();

  // The fields a led group traces, group-local as laid out now (browser fieldsOf: input, textarea, select).
  QVector<QRect> neonFieldsOf(QWidget* group);

  // Neon's show (`on`) or hide over `group`, whose picture `shot` stands at `at` (its window's coordinates, natural
  // size) and stays veiled under the light: each of `fields` rimmed at once when `from` is given, else the group's own
  // rim; each part wipes in or is cut away as it is lit. `done` runs as it lands; false where nothing can paint.
  bool playNeonReveal(QWidget* group, bool on, int ms, const QPixmap& shot, const QRect& at,
                      const QVector<QRect>& fields, QWidget* from, std::function<void()> done = {});

}  // namespace stencil::gui
