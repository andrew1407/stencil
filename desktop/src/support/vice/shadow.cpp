#include "shadow.hpp"

#include "../cssShadow/textRun.hpp"

namespace stencil::support {

  bool paintWithViceShadow(QWidget* w, QPaintEvent* e, ViceShadow kind) {
    QVector<TextShadow> layers;
    for (const ViceShadowLayer& l : viceShadowLayers(kind)) layers.push_back({l.at, 0, l.color});
    return paintWithTextShadow(w, e, layers);
  }

}  // namespace stencil::support
