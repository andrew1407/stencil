#pragma once
// The genie flight: a snapshot poured into (or out of) its icon along genieWarp.hpp's funnel, on a
// ghost that spans both. The Sliding motion mode's window open/close (support/modal/modalRevealFlight.hpp).
// Browser port: js/ui/motion/genie/flight.js.
#include "genieWarp.hpp"
#include "neonPaint.hpp"
#include "stripPaint.hpp"

#include <QEasingCurve>
#include <memory>
#include <QImage>
#include <QPixmap>
#include <QPointer>
#include <QRegion>
#include <QVector>
#include <QWidget>
#include <functional>
#include <optional>

namespace stencil::support::genie {

  // The tuned lengths at the default speed (ms): the open is the unhurried half.
  inline constexpr int OPEN_MS = 560;
  inline constexpr int CLOSE_MS = 480;
  // Room past the union of window and icon, so the funnel's rounding never clips (px).
  inline constexpr int MARGIN_PX = 4;
  // From this area (px²) a Neon flight steps at half the display rate (GenieGhost.cpp fly).
  inline constexpr int NEON_HALF_RATE_PX = 600 * 400;
  // How long a landed ghost stays over what it unveiled (ms): two frames at 60 Hz.
  inline constexpr int LANDING_HOLD_MS = 34;
  // Strips per damage rect: a frame repaints the funnel's footprint, not the ghost's whole box, so the
  // widgets underneath (the canvas, a sliding dock) repaint only where the picture was or now is.
  inline constexpr int DAMAGE_STRIPS = 8;
  // A fold's space beside its flight: closing, it waits for the picture's far edge to start moving (the warp's
  // LAG through the close's InOutSine, a time share); the flight outlasts the slide so it covers the landing.
  inline constexpr double CLOSE_SPACE_WAIT = 0.4;
  inline constexpr int SPACE_TAIL_MS = 40;
  struct SpaceClock { int delayMs; int ms; };
  inline SpaceClock spaceClock(bool isOpening, int ms) {
    const int wait = isOpening ? 0 : static_cast<int>(ms * CLOSE_SPACE_WAIT);
    return {wait, ms - wait};
  }

  class GenieGhost : public QWidget {
   public:
    // `win` and `icon` are in the coordinates of the ghost's parent (global for a window ghost).
    GenieGhost(QWidget* parent, QPixmap shot, const QRect& win, const QRect& icon, Side side);
    QRect span() const { const int m = neon ? NEON_PAD_PX : MARGIN_PX; return win.united(icon).adjusted(-m, -m, m, m); }
    void place() { setGeometry(span()); }
    // Re-cuts the bands for progress `p` and repaints only where the picture was or now is.
    void setProgress(double p);
    bool isNeon() const { return neon; }

   protected:
    void paintEvent(QPaintEvent* e) override;

   private:
    // A sideways flow still cut in many full-height columns: painted transposed (stripPaint.hpp).
    bool isTransposing() const { return (side == Side::RIGHT || side == Side::LEFT) && drawn.size() > TRANSPOSE_MIN_DRAWS; }
    // The strips' cover in parent coordinates, DAMAGE_STRIPS to a rect, a pixel past the seam overlap.
    QRegion footprint() const;

    // Under Neon the frame is painted as light (neonPaint.hpp), the accent read once as the flight starts.
    bool neon = false;
    std::optional<NeonLook> look;
    std::shared_ptr<light::Buffers> buffers;   // the light's own, freed with the ghost
    double progress = 0.0;
    QPixmap shot;
    QRect win;
    QRect icon;
    Side side;
    QVector<Strip> strips;
    QVector<Strip> drawn, drawnT;   // `strips` merged for painting, and transposed for a sideways flow
    QImage shotT;                   // `shot` transposed, made at the first sideways paint
    QImage scratch;                 // drawStripsAcross's column buffer, kept across frames
    QRegion painted;   // the last frame's footprint, cleared by the next
  };

  // The flight's curve, which a fold's space slide shares so the two land together.
  inline QEasingCurve flightEase(bool isOpening) { return isOpening ? QEasingCurve::OutSine : QEasingCurve::InOutSine; }

  // Steps `ghost` end to end on the app's frame pulse (support/vsync), after the space beside it, on
  // the clock alone so a slow frame never slows the flight; then runs `done` and retires the ghost.
  // A window's flight length (ms, before the speed setting): CLOSE_MS, or OPEN_MS × NEON_MODAL_OPEN_PACE under Neon.
  int windowFlightMs(bool isOpening);

  void runGhost(GenieGhost* ghost, bool isOpening, int ms, std::function<void()> done);

  // The flight on `host` (a child ghost) or as its own frameless window (`asWindow`, rects GLOBAL); false without a host or
  // picture. `ms` unset plays OPEN_MS / CLOSE_MS; `flown` takes the ghost, whose deletion ends it, `done` unrun.
  // A point (global) as the 16×2 strip a pour narrows into and opens out of (browser genie/window.js pointBox).
  inline QRect originStrip(const QPoint& at) { return QRect(at.x() - 8, at.y() - 1, 16, 2); }

  bool fly(QWidget* host, const QPixmap& shot, const QRect& winGlobal, const QRect& iconGlobal,
           bool isOpening, bool asWindow, std::function<void()> done, std::optional<int> ms = std::nullopt,
           QPointer<QWidget>* flown = nullptr, const QRect& clipGlobal = QRect());

}  // namespace stencil::support::genie
