#pragma once
// Neon's keyword chip: it shines in, rim and word glowing, then the light fades to its resting look; it leaves blinking
// out like a dying tube before its width folds. Browser twin: css/components/projects/meta.css kwChipNeonIn /
// kwChipNeonLeave (--kw-neon, --kw-neon-glow).
#include <QColor>
#include <QRectF>
#include <functional>

class QGraphicsOpacityEffect;
class QPainter;
class QWidget;

namespace stencil::gui {

  // One frame at `t` (0–1): the chip's opacity, the glow's strength (its reach and alpha alike, as box-shadow
  // interpolates from none) and how far its border is still the neon (1) rather than its own (0).
  struct ChipNeonFrame {
    double opacity = 1.0;
    double glow = 0.0;
    double rim = 0.0;
  };
  ChipNeonFrame chipNeonAt(bool in, double t);

  // The slot is held while the tube blinks out (kwChipNeonLeave 48%); then its width folds.
  inline constexpr double CHIP_NEON_LEAVE_HOLD = 0.48;
  // The width left (1–0) at `t` of the leave: held, then cubic-bezier(0.2, 0.8, 0.2, 1) over the rest.
  double chipNeonFold(double t);

  // How far the light reaches past the pill, px: the 28px blur's 3σ plus the 1.5px ring.
  inline constexpr int CHIP_NEON_REACH = 44;

  // The light: the accent, or the retrowave skin's tube (--rw-a).
  QColor chipNeonColor(const QColor& accent);

  // The halo outside the pill `box` and its border's neon, in `p`'s coordinates (--kw-neon-glow under `opacity`).
  void paintChipNeonHalo(QPainter& p, const QRectF& box, const QColor& neon, const ChipNeonFrame& f);

  // `chip`, a pill inside `host`, shines in (`in`) or blinks out over `ms`, its opacity carried by `veil`; `done` once
  // the light is out. False with nothing to light.
  bool playChipNeon(QWidget* host, QWidget* chip, QGraphicsOpacityEffect* veil, bool in, int ms,
                    std::function<void()> done = {});

}  // namespace stencil::gui
