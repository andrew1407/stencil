#pragma once
// The picture the retrowave word puts on the canvas (common/config/retrowave.json `image`): a starry night, a
// violet-to-cyan slit sun in its glow, neon wireframe ridges and palms, and a magenta grid floor to a glowing horizon.
// Twin of browser/js/ui/retrowave/image.js + scenery.js; a canvas shadowBlur is a blurred half-size layer here.
#include <QImage>

namespace stencil::support {

  // Painted once per call, at the table's size.
  QImage paintRetrowaveImage();

}  // namespace stencil::support
