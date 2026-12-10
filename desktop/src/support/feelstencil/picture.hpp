#pragma once
// The picture the feelstencil word puts on an empty canvas (common/config/feelstencil.json `image`): the grey studio
// ground, the pivots row, the green tiles round a charcoal panel with the focus tile in a white rim; the panel holds the
// orb and a caption. Twin of browser/js/ui/feelstencil/image.js paintFeelStencilImage.
#include <QImage>

namespace stencil::support {

  QImage paintFeelStencilImage();

}  // namespace stencil::support
