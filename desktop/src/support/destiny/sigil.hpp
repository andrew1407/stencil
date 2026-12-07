#pragma once
// The picture the destiny word puts on the canvas (common/config/destiny.json `image`): on a dark ground, a fire halo
// and a swirling burst of glowing embers round the alchemical fire triangle, a heavy glowing band in a dark rim with
// embers spiralling inside it. Twin of browser/js/ui/destiny/image.js; a canvas shadowBlur is a blurred layer here.
#include "config.hpp"

#include <QImage>

namespace stencil::support {

  // Painted once per call, at the table's size.
  QImage paintDestinyImage();

}  // namespace stencil::support
