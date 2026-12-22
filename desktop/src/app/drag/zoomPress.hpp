#pragma once
// A zoom press, from the − / + buttons or the zoom keys: the zoom moves from the press on at core
// ZOOM_HOLD_RATE about the view's centre and stops on the release; a release inside the click window
// glides on to ZOOM_CLICK_FACTOR. A button's own click is spent, so its action does not step again.
// Browser twin: browser/js/ui/bindings/viewport/holdZoom.js.
#include "toolbarDrags.hpp"

#include <QObject>
#include <QPointer>
#include <functional>
#include <optional>

class QAbstractButton;

namespace stencil::support {
  class FrameTicker;
}

namespace stencil::gui {

  // A press's click factor and held rate per second; big is the Shift zoom keys'.
  struct PressKind {
    double factor, rate;
  };
  PressKind pressKind(bool big = false);
  // ms a press released sooner is a click: the held zoom has not yet reached the click's factor.
  double zoomClickMs(PressKind kind = pressKind());
  // The zoom `ms` into a press from z0, and where a click from z0 lands; `sign` +1 in, -1 out.
  double heldZoom(double z0, int sign, double ms, PressKind kind = pressKind());
  double clickZoom(double z0, int sign, PressKind kind = pressKind());

  class ZoomPress : public QObject {
   public:
    // `clock` reads ms; none = the frame clock (FramePulse::now).
    ZoomPress(QObject* parent, ZoomView view, std::function<qint64()> clock = {});

    // Presses and releases with the left button on `button`, zooming toward `sign`.
    void attach(QAbstractButton* button, int sign);
    // A press during a click's glide starts where the glide lands.
    void press(int sign, PressKind kind = pressKind());
    void release();
    // A press released at once: one click step.
    void tap(int sign, PressKind kind = pressKind());
    // Ends the press and any click glide where the zoom stands.
    void stop();
    bool pressed() const { return pressedAt.has_value(); }
    // The zoom the press started from, and its hold over that view, for a drag taking the press over.
    double startZoom() const { return z0; }
    // Still inside its click window: a drag taking it over undoes it; past it, the drag goes on from where it stands.
    bool clicking() const { return pressed() && static_cast<double>(now() - *pressedAt) < zoomClickMs(kind); }
    ZoomHold hold() const { return held; }

   protected:
    bool eventFilter(QObject* obj, QEvent* ev) override;

   private:
    void tick();

    QPointer<QAbstractButton> button;
    int buttonSign = 1;
    int sign = 1;
    PressKind kind = pressKind();
    ZoomView view;
    std::function<qint64()> now;
    support::FrameTicker* frames;
    ZoomHold held;
    double z0 = 1.0;
    std::optional<qint64> pressedAt;
    struct Landing {
      double from = 0, to = 0;
      qint64 at = 0;
    };
    std::optional<Landing> landing;   // a click's glide
  };

  // Once per button: a second call returns the first press.
  ZoomPress* installZoomPress(QAbstractButton* button, int sign, ZoomView view, std::function<qint64()> clock = {});

}  // namespace stencil::gui
