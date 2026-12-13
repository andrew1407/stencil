#pragma once
// Tightens a menu's icon-to-label gap to the browser's 8px (.ctx-item gap). Qt already reserves
// an icon column wherever a row has an icon or a check, so the app-wide 24px left pad doubles it.
// Also the icon+label popups, each on its browser twin's rows: .project-menu, .chat-row-menu, .chat-more-menu.
#include "skinPrefs.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "theme.hpp"

#include <QAction>
#include <QMenu>

#include <algorithm>
#include "../sheets/solidBorders.hpp"

namespace stencil::gui {

  // A browser icon-row popup: its menu pad, row pads, glyph px, glyph-to-words gap and narrowest width.
  struct IconMenuRows { int pad, padV, padL, padR, glyph, gap, minWidth; };
  inline constexpr IconMenuRows CHAT_MORE_ROWS{4, 6, 8, 8, 14, 8, 168};     // layering.css .chat-more-menu
  inline constexpr IconMenuRows CHAT_ROW_ROWS{5, 7, 9, 9, 15, 9, 0};        // rowMenu.css .chat-row-menu
  inline constexpr IconMenuRows PROJECT_ROWS{5, 8, 10, 10, 15, 9, 148};     // rowMenu.css .project-menu

  // Qt centres the glyph in its icon pad and sets the words its row pad + glyph + 4 in, so a pad of twice the
  // browser's row pad lands the glyph, and the row pad less 4 past the gap the words; aqua's rows: menus.css.
  inline QString iconMenuQss(IconMenuRows r, bool aqua) {
    if (aqua) r.padV = 3, r.padL = 12, r.padR = 18;
    return QStringLiteral("QMenu{padding:%1;icon-size:%2px;}QMenu::item{margin:%3px 0px;padding:%4px %5px %4px %6px;}"
                          "QMenu::icon{margin:0px;border:0px;padding-left:%7px;}")
        .arg(aqua ? QStringLiteral("4px 0px") : QStringLiteral("%1px").arg(r.pad)).arg(r.glyph).arg(aqua ? 0 : 1)
        .arg(r.padV).arg(r.padR).arg(r.padL + r.gap - 4).arg(2 * r.padL);
  }

  inline void fitMenuWidth(QMenu& menu, IconMenuRows r = PROJECT_ROWS) {
    const bool aqua = support::skinTraits().hasGlassMenus;
    if (aqua) menu.ensurePolished(), r.pad = 0, r.padL = 12, r.padR = 18;   // measured in the skin's own face, not the default
    int label = 0;
    bool sub = false;
    for (QAction* a : menu.actions()) {
      label = std::max(label, menu.fontMetrics().horizontalAdvance(a->text()));
      sub = sub || a->menu();
    }
    // The browser's max-content row: rims, pads, glyph, gap and words, and a submenu's 13px arrow past its own gap.
    const int row = 2 * (1 + r.pad) + r.padL + r.glyph + r.gap + label + r.padR + (sub ? 13 + r.gap : 0);
    menu.setFixedWidth(std::max(r.minWidth, row + 4));
  }

  // The browser's rows under every skin's menu rules; re-run when a skin swaps.
  inline void compactIconMenu(QMenu& menu, IconMenuRows rows = PROJECT_ROWS) {
    menu.setStyleSheet(stencil::support::solidSheet(iconMenuQss(rows, support::skinTraits().hasGlassMenus)));
    fitMenuWidth(menu, rows);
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
    menu.setStyleSheet(stencil::support::solidSheet(menu.styleSheet() + QStringLiteral("\nQMenu[iconColumn=\"true\"]::item{padding-left:%1px;}").arg(pad)));
  }

}  // namespace stencil::support
