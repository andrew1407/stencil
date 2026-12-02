#pragma once
// A revealed group's slot inside a toolbar row (support/control/WrapRow.hpp): laid out top-down as it slides, and
// measured where it lands. Browser twin: control/revealControls.js, whose row the page lays out in one pass.
class QPoint;
class QSize;
class QVariantAnimation;
class QWidget;

namespace stencil::gui::ctl {

  // `g`'s row laid out now, from its WrapRow down to `g`'s parent; false when `g` stands in none.
  bool layOutRow(QWidget* g);

  // `g` laid out at its natural size (capped at `savedMax`), which it returns, and where it lands in its window.
  QSize measureOpening(QWidget* g, int savedMax, QPoint* landing);

  // Every step of `slide` (over `g`'s width) lays `g`'s row out at once.
  void followRow(QVariantAnimation* slide, QWidget* g);

}  // namespace stencil::gui::ctl
