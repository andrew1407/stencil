#pragma once
// Whether part of a widget really shows: isVisible() stays true for one an ancestor clips away (a folding row, a
// scrolled list), and an effect mounted on the window would play over what covers it. Browser twin: js/utils/onScreen.js.
#include <QRect>
#include <QWidget>

namespace stencil::support {

  // `r` in `w`'s coordinates, cut by every ancestor up to the window. Never visibleRegion(): an overlay empties that.
  inline bool isOnScreen(const QWidget* w, QRect r) {
    if (!w || !w->isVisible()) return false;
    for (; !w->isWindow() && w->parentWidget(); w = w->parentWidget()) {
      r = r.translated(w->pos()) & w->parentWidget()->rect();
      if (r.isEmpty()) return false;
    }
    return true;
  }

}  // namespace stencil::support
