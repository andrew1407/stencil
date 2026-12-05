#pragma once
// Tightens a menu's icon-to-label gap to the browser's 8px (.ctx-item gap). Qt already reserves
// an icon column wherever a row has an icon or a check, so the app-wide 24px left pad doubles it.
// Also the compact icon+label popups; browser twin: .project-menu / .chat-row-menu.
#include "skinPrefs.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "theme.hpp"

#include <QAction>
#include <QMenu>

#include <algorithm>

namespace stencil::gui {

  inline void fitMenuWidth(QMenu& menu) {
    if (support::skinTraits().hasGlassMenus) menu.ensurePolished();   // measured in the skin's own face, not the default
    int label = 0;
    for (QAction* a : menu.actions())
      label = std::max(label, menu.fontMetrics().horizontalAdvance(a->text()));
    // 6 left pad + 16 icon + ~8 icon-text gap + 10 right pad + menu pads/margins.
    menu.setFixedWidth(label + 52);
  }

  inline void compactIconMenu(QMenu& menu) {
    menu.setStyleSheet(compactMenuQss(support::skinTraits().hasGlassMenus));   // shared with MenuHotkeyChips' compact mode
    fitMenuWidth(menu);
  }

}  // namespace stencil::gui

namespace stencil::support {

  // 6px past Qt's column (glyph + 4) lands the label 8px past the glyph. Menus without the
  // column keep the app pad, so a plain label is never flush with the rounded hover.
  inline void tightenIconColumn(QMenu& menu) {
    if (!skinTraits().isMenuColumnTight) return;
    const auto walk = [](QMenu* m, const auto& self) -> void {
      bool column = false;
      for (QAction* a : m->actions()) {
        column = column || !a->icon().isNull() || a->isCheckable();
        if (a->menu()) self(a->menu(), self);
      }
      m->setProperty("iconColumn", column);
    };
    walk(&menu, walk);
    const int pad = skinTraits().menuIconPadPx;
    menu.setStyleSheet(menu.styleSheet() + QStringLiteral("\nQMenu[iconColumn=\"true\"]::item{padding-left:%1px;}").arg(pad));
  }

}  // namespace stencil::support
