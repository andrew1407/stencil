#pragma once
// Neon's check and uncheck (controlSwap.cpp swapCheckIndicator): ticked, the box's rim is traced in neon from its left
// side and the tick is shot in as a laser line with a hot tip; unticked, the tick burns out with a flicker and the
// rim retracts. A child of the window over the box, in the accent. Browser twin: js/ui/motion/control/checkNeon.js.
#include <QColor>
#include <QElapsedTimer>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QRectF>
#include <QWidget>

namespace stencil::gui {

  inline constexpr int CHECK_NEON_MS = 380;
  inline constexpr const char* CHECK_NEON_OBJECT_NAME = "stencilCheckNeon";

  // One frame at `t` (0–1) of a check (`on`) or an uncheck over the box `r`, in `p`'s coordinates.
  void paintCheckNeon(QPainter& p, const QRectF& r, bool on, double t, const QColor& accent);

  class CheckNeonOverlay : public QWidget {
   public:
    // Plays over `box` (in `host` coordinates); a newer one on the same box replaces it. `ticked` is the box as it is
    // when on: it comes up as the light lands, and burns out under it.
    static CheckNeonOverlay* play(QWidget* host, const QRect& box, bool on, const QPixmap& ticked);
    int durationMs() const { return ms; }

   protected:
    void paintEvent(QPaintEvent*) override;

   private:
    CheckNeonOverlay(QWidget* host, const QRect& box, bool on, const QPixmap& ticked);
    QRectF box;   // the indicator, in this widget's coordinates
    bool on;
    QPixmap ticked;
    QColor accent;
    QElapsedTimer clock;
    int ms;
    double t = 0.0;
  };

}  // namespace stencil::gui
