#pragma once
// A widget's own fixed size, kept across skin changes: a skin sheet's min/max sizes it for as long as it is worn, and
// Qt's unpolish leaves 0 / QWIDGETSIZE_MAX behind, never the size the code set. Browser twin: none (CSS has no residue).
#include <QSize>

class QWidget;

namespace stencil::support {

  // setFixedSize, remembered on the widget for restorePinnedSizes().
  void pinSize(QWidget* w, QSize size);
  // Every pinned widget under `root` that no worn sheet sizes back at its pinned size.
  void restorePinnedSizes(QWidget* root);

}  // namespace stencil::support
