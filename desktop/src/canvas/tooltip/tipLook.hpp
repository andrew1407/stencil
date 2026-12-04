#pragma once
// The canvas hover tooltip's look in the skin worn now: css/components/controls.css .tooltip and .tooltip-table over
// the --bg-tooltip / --bg-tt-th / --bg-tt-td / --border-tooltip / --text-tooltip / --text-tt-header tokens, with each
// skin's .tooltip rule laid on (css/{aqua,webcore}/notices.css, css/retrowave/windows.css, css/vice/windows.css).
#include <QColor>
#include <QFont>
#include <QMargins>
#include <QRect>

class QPainter;

namespace stencil::gui {

  struct TipLook {
    QColor box, edge;          // the box's ground and its rim (--bg-tooltip, --border-tooltip)
    QColor th, td;             // the header and body cells' grounds
    QColor thInk, tdInk;       // their words (--text-tt-header, --text-tooltip)
    QColor grid;               // the 1px cell lines (--border-tooltip)
    QColor muted, shadow;      // the Shift hint's ink; the box-shadow's colour
    qreal edgePx = 2;          // the box's rim, px; 0 = none
    qreal radius = 6;          // px
    QMargins pad;              // the box's padding round the table, px
    int shadowY = 4, shadowBlur = 12;   // box-shadow: 0 Y BLUR; a blur of 0 = no shadow
    int glowRoom = 0;          // px round the box for a skin's own light (retrowave's tube glow); 0 = none
    QFont font;                // the table's 15px face; a cell's bold is this one at Bold
  };

  // `dark`: the face worn (support::skinDark()).
  TipLook tipLookNow(bool dark);
  // A skin's own light on the box: `over` false under it (the glow), true over the finished table (the tube). Retrowave
  // only (windows.css .tooltip); every other skin's rim is the look's edge.
  void paintTipLight(QPainter& p, const QRect& box, bool over);

}  // namespace stencil::gui
