#pragma once
#include <QtGlobal>

namespace stencil::gui {

  // Keys the window is holding down: R and T, for the selected-line rotate chords; and when ~ last went down.
  struct HeldKeys {
    bool r = false;
    bool t = false;   // Alt+T+←/→: the turn about the cursor
    quint64 tildeAtMs = 0;   // event timestamp; 0 = no first press pending
  };

}  // namespace stencil::gui
