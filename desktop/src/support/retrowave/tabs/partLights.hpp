#pragma once
// A widget whose parts glow past its own edge under the retrowave skin — an UnderlineTabBar's open and hovered tabs
// (browser tiles.css .oi-tab box-shadow): the paint filter lights them in the widget's host, under the widget, as it
// lights a control's outer glow, so the light is never cut at the widget's rect.
#include <QRect>
#include <QVector>

namespace stencil::support {

  struct RwPartLight {
    QRect box;           // in the widget's coordinates
    double hover = 0;    // 0–1, how far the pointer's light has come
    bool open = false;   // the chosen part, lit in full
  };

  class RwLitParts {
   public:
    virtual ~RwLitParts() = default;
    virtual QVector<RwPartLight> rwPartLights() const = 0;
  };

}  // namespace stencil::support
