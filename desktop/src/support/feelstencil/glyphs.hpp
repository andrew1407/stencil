#pragma once
// The feelstencil skin's pictograms (browser js/ui/feelstencil/icons.js): a dozen redrawn solid (the shortcuts a cog, the
// picture a disc, the network a globe, a pin a pushpin…); every other one the line-art on its 24 grid in a heavier,
// square-cut stroke, so its hover hooks keep their origins. Flat currentColor: the caller's ink fills it.
#include <QString>
#include <QStringList>

namespace stencil::support {

  QStringList feelStencilSolidNames();
  // `name`'s face as markup on the 24 grid in currentColor, its globe's cut lines in `cut`; empty for a name the
  // line-art does not have.
  QString feelStencilIconArt(const QString& name, const QString& cut);

}  // namespace stencil::support
