#pragma once
// A row menu's highlight colours. A destructive row wears its colour on BOTH halves (browser
// .is-danger): Qt has no per-action colour once QStyleSheetStyle owns QMenu::item, so it is the
// menu's DEFAULT item, styled via `QMenu::item:default`. A row menu hovers in the accent.
#include "skinPrefs.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QAction>
#include <QColor>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include "../sheets/solidBorders.hpp"

namespace stencil::support {

  // `icon` with its resting glyph re-inked; the hovered and dead ones kept.
  inline QIcon inkedRest(const QIcon& icon, const QColor& ink, int px = 16) {
    QIcon out;
    for (const QIcon::Mode mode : {QIcon::Active, QIcon::Selected, QIcon::Disabled})
      for (const qreal dpr : {1.0, 2.0}) out.addPixmap(icon.pixmap(QSize(px, px), dpr, mode), mode);
    for (const qreal dpr : {1.0, 2.0}) {
      QPixmap rest = icon.pixmap(QSize(px, px), dpr);
      QPainter p(&rest);
      p.setCompositionMode(QPainter::CompositionMode_SourceIn);
      p.fillRect(QRect(QPoint(0, 0), QSize(px, px)), ink);
      p.end();
      out.addPixmap(rest, QIcon::Normal);
    }
    return out;
  }

  // Call AFTER any helper that replaces the menu's stylesheet — this appends to it.
  inline void markDangerRow(QMenu& menu, QAction* action, const QColor& danger) {
    if (!action) return;
    menu.setDefaultAction(action);
    const SkinLookStrategy::DangerRowLook look = skinLook().dangerRowLook();
    if (!look.sheet.isEmpty()) {
      if (look.glyph.isValid() && !action->icon().isNull()) action->setIcon(inkedRest(action->icon(), look.glyph));
      menu.setStyleSheet(stencil::support::solidSheet(menu.styleSheet() + QStringLiteral("\nQMenu::item:default{font-weight:normal;}") + look.sheet));
      return;
    }
    if (const QColor ink = look.ink; ink.isValid()) {
      if (look.inkGlyph && !action->icon().isNull()) action->setIcon(inkedRest(action->icon(), ink));
      // windows.css .is-danger:not(:hover): the red rests only; under the pointer the row's words wear the hot ink.
      const QColor hot = skinLook().ink(SkinLookStrategy::Ink::HOT_ROW_WORDS, skinDark());
      menu.setStyleSheet(stencil::support::solidSheet(menu.styleSheet() + QStringLiteral("\nQMenu::item:default{font-weight:normal;color:%1;}").arg(ink.name()) +
                         (hot.isValid() ? QStringLiteral("\nQMenu::item:default:selected{color:%1;}").arg(hot.name()) : QString())));
      return;
    }
    if (skinTraits().hasPlainDangerRow) {
      QString sheet = QStringLiteral("\nQMenu::item:default{font-weight:normal;}");
      if (const int pct = skinTraits().dangerRowWashPct) {   // windows.css .is-danger:hover: color-mix(danger pct%) to clear
        QColor wash = danger;
        wash.setAlphaF(pct / 100.0f);
        sheet += QStringLiteral("\nQMenu::item:default:selected{color:#ffffff;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                                "stop:0 rgba(%1,%2,%3,%4),stop:1 rgba(%1,%2,%3,0));}")
                     .arg(wash.red()).arg(wash.green()).arg(wash.blue()).arg(wash.alphaF());
      }
      menu.setStyleSheet(stencil::support::solidSheet(menu.styleSheet() + sheet));
      return;
    }
    menu.setStyleSheet(stencil::support::solidSheet(
        menu.styleSheet()
        + QStringLiteral(
              "\nQMenu::item:default{color:%1;font-weight:normal;}"
              "\nQMenu::item:default:selected{background:%1;color:#ffffff;}")
              .arg(danger.name())));
  }

  // A hovered remove row's glyph: the skin's own, its hot row's ink where its words rest in their own red, else white.
  inline QColor dangerHotGlyph() {
    const SkinLookStrategy::DangerRowLook look = skinLook().dangerRowLook();
    if (look.hotGlyph.isValid()) return look.hotGlyph;
    const QColor hot = skinLook().ink(SkinLookStrategy::Ink::HOT_ROW_WORDS, skinDark());
    return look.ink.isValid() && hot.isValid() ? hot : QColor(Qt::white);
  }

  // The row menus (browser .project-menu-item, .chat-row-menu-item) highlight in the accent: the
  // `accentRows` property keys menus.qss, and each glyph takes `ink` as its Active pixmap, the mode
  // Qt draws a highlighted item's icon in, at the rows' 15px (menuIconColumn.hpp); a skin's hot-row ink (feelstencil's
  // white on its tile) over `ink`. The danger row's red highlight takes white glyphs.
  inline void markAccentRows(QMenu& menu, const QColor& ink, QAction* danger = nullptr, int px = 15) {
    menu.setProperty("accentRows", true);
    for (QAction* a : menu.actions()) {
      if (QMenu* sub = a->menu()) markAccentRows(*sub, ink, danger, px);
      if (a->icon().isNull() || skinTraits().hasHaloedGlyphs) continue;   // the skin's glyphs keep their own halo
      QIcon icon = a->icon();
      const QSize size(px, px);
      for (const qreal dpr : {1.0, 2.0}) {
        QPixmap lit = icon.pixmap(size, dpr);
        if (lit.isNull()) continue;
        QPainter p(&lit);
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        const QColor hot = skinLook().hotRowGlyph();
        p.fillRect(QRect(QPoint(0, 0), size), a == danger ? dangerHotGlyph() : hot.isValid() ? hot : ink);
        p.end();
        icon.addPixmap(lit, QIcon::Active);
      }
      a->setIcon(icon);
    }
  }

}  // namespace stencil::support
