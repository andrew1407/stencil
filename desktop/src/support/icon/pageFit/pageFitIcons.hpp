#pragma once
// One glyph per page fit and per anchor (model/pageFitCore.hpp keys), painted from the browser's
// 16-unit drawings and played on hover like the motion modes' (support/icon/motionIcons.hpp).
#include "../motionIcons.hpp"

namespace stencil::gui { class SearchComboBox; }

namespace stencil::support {

  // A hover's length (ms) for a fit or anchor key; a big `ms` paints the rest pose.
  double pageFitIconMs(const QString& key);
  void paintPageFitIcon(QPainter& p, const QRectF& box, const QString& key, const QColor& colour, double ms = 1e9);
  // At rest while motion is reduced (support::motionReduced).
  QIcon pageFitIconFrame(const QString& key, const QColor& colour, double ms = 1e9, int px = 16, double dpr = 2.0);
  const GlyphSet& pageFitGlyphs();

  // Each row's glyph at rest, the popup rows played as hovered, the face on change and hover;
  // the face shows the glyph alone, at its width, and the rows the labels.
  void installPageFitGlyphs(gui::SearchComboBox* combo);

}  // namespace stencil::support
