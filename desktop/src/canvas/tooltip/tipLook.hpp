#pragma once
// The canvas hover tooltip's look in the skin worn now: css/components/controls.css .tooltip and .tooltip-table over
// the --bg-tooltip / --bg-tt-th / --bg-tt-td / --border-tooltip / --text-tooltip / --text-tt-header tokens, with each
// skin's .tooltip rule laid on (css/{aqua,webcore}/notices.css, css/retrowave/windows.css, css/vice/windows.css).
#include "../../support/skin/SkinLookStrategy.hpp"
#include <QRect>

class QPainter;

namespace stencil::gui {

  using TipLook = support::TipFrame;

  // `dark`: the face worn (support::skinDark()).
  TipLook tipLookNow(bool dark);
  // A skin's own light on the box: `over` false under it (the glow), true over the finished table (the tube).
  void paintTipLight(QPainter& p, const QRect& box, bool over);

}  // namespace stencil::gui
