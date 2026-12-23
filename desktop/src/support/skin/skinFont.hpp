#pragma once
// The face a skin lends the application for its session, and the one it found given back: the application's own, or
// each window's while two windows wear different looks (look/lookDress.hpp). Header-only.
#include "../look/lookDress.hpp"

#include <QApplication>
#include <QEvent>
#include <QFont>
#include <QFontDatabase>
#include <QStringList>
#include <QVariant>
#include <QWidget>

namespace stencil::support {

  // The first family the host has of `families`; the last entry is the generic fallback.
  inline QFont skinFont(const QStringList& families, int px, bool antialiased) {
    const QStringList have = QFontDatabase::families();
    QString family = families.isEmpty() ? QString() : families.last();
    for (const QString& f : families)
      if (have.contains(f, Qt::CaseInsensitive)) { family = f; break; }
    QFont font(family);
    font.setPixelSize(px);   // the QSS sizes every control to the same number
    if (!antialiased) font.setStyleStrategy(QFont::NoAntialias);
    return font;
  }

  inline void holdSkinFont(const QFont& font) {
    lookSlot<HeldFont>() = {true, font};
    dressFonts();
  }

  // The browser's body face (layout/shell.css body: Arial) under the app wherever no skin lends one: set on the font
  // a held skin face gives back, so the skin leaving lands on it too.
  inline void wearBodyFont() {
    static const QString FAMILY = skinFont({"Arial", "Helvetica", "Liberation Sans", "sans-serif"}, 13, true).family();
    detail::DressState& worn = detail::dressState();
    QFont base = worn.isFontHeld ? worn.prior : QApplication::font();
    if (base.family() == FAMILY) return;
    base.setFamily(FAMILY);
    if (worn.isFontHeld) { worn.prior = base; return; }
    QApplication::setFont(base);
    // Qt passes the change to standing widgets only once its loop runs: one built before that keeps the old face.
    for (QWidget* w : QApplication::allWidgets()) {
      QEvent changed(QEvent::ApplicationFontChange);
      QApplication::sendEvent(w, &changed);
    }
  }

  inline void releaseSkinFont() {
    if (!lookSlot<HeldFont>().isHeld) return;
    lookSlot<HeldFont>().isHeld = false;
    dressFonts();
  }

  // A title in capitals while `on`, `spacingPct` apart (0 keeps its spacing); the property `mark` gives its case back.
  inline void setCapsTitle(QWidget* w, bool on, const char* mark, int spacingPct = 0) {
    // A sheet's font rule re-set on a repolish drops the capitals under a standing mark (user report).
    if (on == w->property(mark).toBool() && on == (w->font().capitalization() == QFont::AllUppercase)) return;
    QFont f = w->font();
    f.setCapitalization(on ? QFont::AllUppercase : QFont::MixedCase);
    if (spacingPct) f.setLetterSpacing(QFont::PercentageSpacing, on ? spacingPct : 100);
    w->setProperty(mark, on ? QVariant(true) : QVariant());
    static bool isSetting = false;   // the font's FontChange comes back here, the capitals not yet on under a window's own sheet
    if (isSetting) return;
    isSetting = true;
    w->setFont(f);
    isSetting = false;
  }

  // Every title still marked `mark` given its case back, as the skin leaves.
  inline void dropCapsTitles(const char* mark, int spacingPct = 0) {
    for (QWidget* w : QApplication::allWidgets())
      if (w->property(mark).toBool() && isWornHere(w)) setCapsTitle(w, false, mark, spacingPct);
  }

}  // namespace stencil::support
