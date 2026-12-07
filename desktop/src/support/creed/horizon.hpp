#pragma once
// The picture the creed word puts on the canvas (common/config/creed.json `image`): a misty teal sky, soft haze, a sea
// of glowing motes on a ground plane running to a bright, gently waving horizon, and big out-of-focus bokeh floating
// over it. Twin of browser/js/ui/creed/image.js; every light adds ('lighter' is CompositionMode_Plus).
#include "config.hpp"

#include <QImage>

namespace stencil::support {

  // Painted once per call, at the table's size.
  QImage paintCreedImage();

}  // namespace stencil::support
