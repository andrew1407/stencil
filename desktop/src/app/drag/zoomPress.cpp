#include "zoomPress.hpp"
#include "zoomCore.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/vsync/FramePulse.hpp"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <algorithm>
#include <cmath>
#include <memory>

// The zoom press and hold, from a button or a key. Browser twin: browser/js/ui/bindings/viewport/holdZoom.js.

namespace stencil::gui {

  namespace {
    constexpr const char* PRESS_NAME = "stencilZoomPress";
    constexpr int LAND_MS = 150;   // ms the rest of a click glides in (holdZoom.js LAND_MS)
  }  // namespace

  PressKind pressKind(bool big) {
    return big ? PressKind{core::ZOOM_CLICK_FACTOR_BIG, core::ZOOM_HOLD_RATE_BIG}
               : PressKind{core::ZOOM_CLICK_FACTOR, core::ZOOM_HOLD_RATE};
  }
  double zoomClickMs(PressKind kind) { return 1000.0 * std::log(kind.factor) / std::log(kind.rate); }
  double heldZoom(double z0, int sign, double ms, PressKind kind) { return z0 * std::pow(kind.rate, sign * ms / 1000.0); }
  double clickZoom(double z0, int sign, PressKind kind) { return z0 * std::pow(kind.factor, sign); }

  ZoomPress::ZoomPress(QObject* parent, ZoomView view, std::function<qint64()> clock)
      : QObject(parent), view(std::move(view)), now(std::move(clock)),
        frames(new support::FrameTicker(this, [this] { tick(); })) {
    if (!now) {
      auto t = std::make_shared<QElapsedTimer>();
      t->start();
      now = [t] { return t->elapsed(); };
    }
  }

  void ZoomPress::attach(QAbstractButton* b, int s) {
    button = b;
    buttonSign = s;
    b->installEventFilter(this);
  }

  void ZoomPress::stop() {
    frames->stop();
    pressedAt.reset();
    landing.reset();
  }

  bool ZoomPress::eventFilter(QObject* obj, QEvent* ev) {
    if (obj != button || !view.zoom || !view.hold) return false;
    const bool down = ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::MouseButtonDblClick;
    if (!down && ev->type() != QEvent::MouseButtonRelease) return false;
    if (static_cast<QMouseEvent*>(ev)->button() != Qt::LeftButton) return false;
    if (down && button->isEnabled()) press(buttonSign);
    if (!down && pressed()) {
      button->setDown(false);   // an undown button's release clicks nothing
      release();
    }
    return false;
  }

  void ZoomPress::press(int towards, PressKind k) {
    if (!view.zoom || !view.hold) return;
    const double gliding = landing ? landing->to : 0.0;
    stop();
    sign = towards;
    kind = k;
    if (gliding > 0) view.hold().at(gliding);   // a press during a click's glide starts where it lands
    held = view.hold();
    z0 = view.zoom();
    pressedAt = now();
    frames->start();
  }

  void ZoomPress::tap(int towards, PressKind k) {
    press(towards, k);
    release();
  }

  void ZoomPress::release() {
    if (!pressed()) return;
    const qint64 t = now();
    const double elapsed = static_cast<double>(t - *pressedAt);
    stop();
    if (elapsed >= zoomClickMs(kind)) return;
    const double to = core::clampScale(clickZoom(z0, sign, kind));
    if (support::motionReduced()) {
      held.at(to);
      return;
    }
    landing = Landing{view.zoom(), to, t};
    frames->start();
  }

  void ZoomPress::tick() {
    const qint64 t = now();
    if (pressed()) {
      held.at(core::clampScale(heldZoom(z0, sign, static_cast<double>(t - *pressedAt), kind)));
      return;
    }
    if (!landing) {
      frames->stop();
      return;
    }
    const double p = std::min(1.0, static_cast<double>(t - landing->at) / LAND_MS);
    held.at(landing->from * std::pow(landing->to / landing->from, 1.0 - (1.0 - p) * (1.0 - p)));
    if (p >= 1.0) stop();
  }

  ZoomPress* installZoomPress(QAbstractButton* button, int sign, ZoomView view, std::function<qint64()> clock) {
    if (!button) return nullptr;
    if (auto* had = dynamic_cast<ZoomPress*>(
            button->findChild<QObject*>(QLatin1String(PRESS_NAME), Qt::FindDirectChildrenOnly)))
      return had;
    auto* press = new ZoomPress(button, std::move(view), std::move(clock));
    press->setObjectName(QLatin1String(PRESS_NAME));
    press->attach(button, sign);
    return press;
  }

}  // namespace stencil::gui
