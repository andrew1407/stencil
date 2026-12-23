#pragma once
// How a look reaches Qt: its sheet, palette, font and base style go on the application while every window wears the same,
// and on each window (its dialogs inherit the sheet; stampTopLevel gives them the rest) while two differ.
#include "Look.hpp"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QString>
#include <QStyle>
#include <QWidget>

#include <functional>

namespace stencil::support {

  // What the theme pass last built for a look (ThemePainterPaint.cpp), and what it was built from.
  struct WornSheet {
    bool dark = false;
    int skin = 0;
    QString accent, themeMode, sheet;
    QPalette palette;
  };
  // The face a skin lends (skinFont.hpp) and the factory name of the base style (SnappyTooltipStyle.hpp); "" is the app's.
  struct HeldFont { bool isHeld = false; QFont font; };
  struct BaseStyle { QString name; };

  inline QWidget* windowOf(const LookRoomPtr& r) { return static_cast<QWidget*>(r->window.data()); }

  namespace detail {
    struct DressState {
      bool sheetsApart = false, fontsApart = false, stylesApart = false;   // on the windows, not the application
      QFont prior;                // the application's own face while a held one stands in
      bool isFontHeld = false;
      QString appStyle;           // the style the application wears
      std::function<QStyle*(const QString&)> makeStyle;
    };
    inline DressState& dressState() { static DressState s; return s; }
    inline constexpr const char* PALETTE_STAMP = "lookPalette";
    inline constexpr const char* FONT_STAMP = "lookFont";
    inline constexpr const char* SHEET_STAMP = "lookSheet";
    inline constexpr const char* STYLE_STAMP = "lookStyle";

    inline QList<LookRoomPtr> windowRooms() {
      QList<LookRoomPtr> out;
      const auto& rooms = lookState().rooms;
      for (auto it = rooms.cbegin(); it != rooms.cend(); ++it) if ((*it)->window == it.key()) out << *it;
      return out;
    }
    template <typename Same> bool looksAgree(Same same) {
      for (const LookRoomPtr& r : windowRooms()) if (r->look != currentLook() && !same(*r->look, *currentLook())) return false;
      return true;
    }
    inline void stampPalette(QWidget* w, const QPalette& p) {   // on a top-level alone: no owner gives one a palette of its own
      w->setProperty(PALETTE_STAMP, true);
      w->setPalette(p);
    }
    inline void dropPalette(QWidget* w) {
      if (!w->property(PALETTE_STAMP).toBool()) return;
      w->setProperty(PALETTE_STAMP, QVariant());
      w->setPalette(QPalette());
    }
    inline void stampFont(QWidget* w, const HeldFont& held) {
      if (held.isHeld) {
        if (w->testAttribute(Qt::WA_SetFont) && !w->property(FONT_STAMP).toBool()) return;
        w->setProperty(FONT_STAMP, true);
        w->setFont(held.font);
      } else if (w->property(FONT_STAMP).toBool()) {
        w->setProperty(FONT_STAMP, QVariant());
        w->setFont(QFont());
      }
    }
  }  // namespace detail

  // A dialog, menu or popup of a window, as it is about to show: palettes and fonts stop at a window edge, and a popup
  // with no parent inherits no sheet either.
  inline void stampTopLevel(QWidget* top) {
    const detail::DressState& s = detail::dressState();
    const WornSheet& worn = lookSlot<WornSheet>();
    if (s.sheetsApart && !worn.sheet.isEmpty()) {
      detail::stampPalette(top, worn.palette);
      const bool isOurs = top->styleSheet().isEmpty() || top->property(detail::SHEET_STAMP).toBool();
      if (!top->parent() && isOurs && top->styleSheet() != worn.sheet) {
        top->setProperty(detail::SHEET_STAMP, true);
        top->setStyleSheet(worn.sheet);
      }
    }
    if (s.fontsApart) detail::stampFont(top, lookSlot<HeldFont>());
  }

  namespace detail {
    // Every top-level but the windows themselves, in the look of the window that put it up.
    inline void restampTopLevels() {
      const DressState& s = dressState();
      for (QWidget* top : QApplication::topLevelWidgets()) {
        const LookRoomPtr room = roomOf(top);
        if (!room || room->window == top) continue;
        if (!s.sheetsApart) {
          dropPalette(top);
          if (top->property(SHEET_STAMP).toBool()) { top->setProperty(SHEET_STAMP, QVariant()); top->setStyleSheet(QString()); }
        }
        if (!s.fontsApart) stampFont(top, HeldFont());
        const LookScope scope(room);
        if ((s.sheetsApart || s.fontsApart) && top->testAttribute(Qt::WA_WState_Polished)) stampTopLevel(top);
      }
    }
  }  // namespace detail

  // The sheet `w` is under now.
  inline QString sheetOver(const QWidget& w) { return detail::dressState().sheetsApart ? w.styleSheet() : qApp->styleSheet(); }

  // The current look's WornSheet put where it belongs.
  inline void dressSheets() {
    detail::DressState& s = detail::dressState();
    const WornSheet worn = lookSlot<WornSheet>();
    if (worn.sheet.isEmpty()) return;
    const bool wasApart = s.sheetsApart;
    s.sheetsApart = !detail::looksAgree([](Look& a, Look& b) { return a.slot<WornSheet>().sheet == b.slot<WornSheet>().sheet; });
    if (!s.sheetsApart) {
      qApp->setPalette(worn.palette);
      qApp->setStyleSheet(worn.sheet);
      if (!wasApart) return;
      for (const LookRoomPtr& r : detail::windowRooms()) {
        detail::dropPalette(windowOf(r));   // first: what is laid out as the sheet leaves reads its ink from it
        windowOf(r)->setStyleSheet(QString());
      }
      return detail::restampTopLevels();
    }
    for (const LookRoomPtr& r : detail::windowRooms()) {
      const WornSheet& own = r->look->slot<WornSheet>();
      if (own.sheet.isEmpty() || windowOf(r)->styleSheet() == own.sheet) continue;
      windowOf(r)->setStyleSheet(own.sheet);
      detail::stampPalette(windowOf(r), own.palette);   // after the sheet: its polish gives back the palette it found
    }
    // Emptied, not left on: a rule of one skin's sheet would show through another's.
    if (!qApp->styleSheet().isEmpty()) qApp->setStyleSheet(QString());
    detail::restampTopLevels();
  }

  // The palette of the look in force, for a painter that asks the application rather than a widget.
  inline QPalette lookPalette() {
    const WornSheet& worn = lookSlot<WornSheet>();
    return detail::dressState().sheetsApart && !worn.sheet.isEmpty() ? worn.palette : QGuiApplication::palette();
  }
  inline QFont lookFont() {
    const HeldFont& held = lookSlot<HeldFont>();
    return detail::dressState().fontsApart && held.isHeld ? held.font : QApplication::font();
  }

  inline void dressFonts() {
    detail::DressState& s = detail::dressState();
    const HeldFont held = lookSlot<HeldFont>();
    const bool wasApart = s.fontsApart;
    s.fontsApart = !detail::looksAgree([](Look& a, Look& b) {
      const HeldFont &x = a.slot<HeldFont>(), &y = b.slot<HeldFont>();
      return x.isHeld == y.isHeld && (!x.isHeld || x.font == y.font);
    });
    if (!s.fontsApart && held.isHeld) {
      if (!s.isFontHeld) s.prior = QApplication::font();
      s.isFontHeld = true;
      QApplication::setFont(held.font);
    } else if (s.isFontHeld) {
      s.isFontHeld = false;
      QApplication::setFont(s.prior);
    }
    if (!s.fontsApart && !wasApart) return;
    for (const LookRoomPtr& r : detail::windowRooms())
      detail::stampFont(windowOf(r), s.fontsApart ? r->look->slot<HeldFont>() : HeldFont());
    detail::restampTopLevels();
  }

  // A style passes down a window's tree, dialogs included, with the window's own sheet.
  inline void dressStyles() {
    detail::DressState& s = detail::dressState();
    const QString name = lookSlot<BaseStyle>().name;
    const bool wasApart = s.stylesApart;
    s.stylesApart = !detail::looksAgree([](Look& a, Look& b) { return a.slot<BaseStyle>().name == b.slot<BaseStyle>().name; });
    if (!s.stylesApart) {
      QStyle* made = name.isEmpty() || !s.makeStyle ? nullptr : s.makeStyle(name);
      if (made) { QApplication::setStyle(made); s.appStyle = name; }
      if (!wasApart) return;
    }
    for (const LookRoomPtr& r : detail::windowRooms()) {
      const QString own = r->look->slot<BaseStyle>().name;
      const QString want = !s.stylesApart || own == s.appStyle ? QString() : own;
      if (windowOf(r)->property(detail::STYLE_STAMP).toString() == want) continue;
      auto* old = windowOf(r)->findChild<QStyle*>(QLatin1String(detail::STYLE_STAMP), Qt::FindDirectChildrenOnly);
      QStyle* made = want.isEmpty() || !s.makeStyle ? nullptr : s.makeStyle(want);
      if (made) { made->setParent(windowOf(r)); made->setObjectName(QLatin1String(detail::STYLE_STAMP)); }
      windowOf(r)->setProperty(detail::STYLE_STAMP, want);
      windowOf(r)->setStyle(made);
      if (old) old->deleteLater();
    }
  }

}  // namespace stencil::support
