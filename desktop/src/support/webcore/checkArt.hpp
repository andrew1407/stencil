#pragma once
// Webcore's radio as a picture (browser css/webcore/fields.css input[type=radio]): its bevel bends round the well, which
// no QSS border image can; and its check's pixel tick.
#include "../sheets/boxArt.hpp"

namespace stencil::support {

  // The sunken bands round a 15px well (an inset shadow follows the corner), or `ring`, the 2px one under the pointer.
  QString webcoreRadioPath(bool dark, bool isOn, const QColor& ring = QColor());
  // css/webcore/tokens.css --accent-tick: eight 2px steps on a 12px grid.
  QString webcoreTickPath(bool dark);

}  // namespace stencil::support
