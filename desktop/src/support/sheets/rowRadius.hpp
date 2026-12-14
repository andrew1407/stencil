#pragma once
// A pop-up list row's lit corner per skin, px: the sheets fill %ROW_RADIUS% with it (#searchComboList::item, or its
// :hover where a skin squares the lit row alone), and a row dragged out of the list rounds its ghost to it.
// Browser twin: the row's computed border-radius (ui/drag/listItemDrag.js rowLook).
#include "../skinPrefs.hpp"

#include <QString>

namespace stencil::support {

  inline int rowRadiusPx(Skin s) {
    switch (s) {
      case Skin::WEBCORE: case Skin::AQUA: case Skin::DESTINY: case Skin::CREED: return 0;
      case Skin::PLAYSTENCIL: return 6;
      default: return 5;   // the app sheet's row, which a skin without a corner of its own keeps
    }
  }
  inline int rowRadiusPx() { return rowRadiusPx(skin()); }
  // As a sheet spells it: "0" bare, else "<n>px".
  inline QString rowRadiusCss(Skin s) { return rowRadiusPx(s) ? QStringLiteral("%1px").arg(rowRadiusPx(s)) : QStringLiteral("0"); }

}  // namespace stencil::support
