#pragma once
// The face a skin lends the application for its session, and the one it found given back. Header-only;
// one held font for every skin, as one skin is on at a time.
#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QStringList>
#include <QVariant>
#include <QWidget>

namespace stencil::support {

  namespace detail {
    inline QFont& priorFontState() { static QFont f; return f; }
    inline bool& fontHeldState() { static bool held = false; return held; }
  }  // namespace detail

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
    if (!detail::fontHeldState()) {
      detail::priorFontState() = QApplication::font();
      detail::fontHeldState() = true;
    }
    QApplication::setFont(font);
  }

  inline void releaseSkinFont() {
    if (!detail::fontHeldState()) return;
    QApplication::setFont(detail::priorFontState());
    detail::fontHeldState() = false;
  }

  // A title in capitals while `on`, `spacingPct` apart (0 keeps its spacing); the property `mark` gives its case back.
  inline void setCapsTitle(QWidget* w, bool on, const char* mark, int spacingPct = 0) {
    // A sheet's font rule re-set on a repolish drops the capitals under a standing mark (user report).
    if (on == w->property(mark).toBool() && on == (w->font().capitalization() == QFont::AllUppercase)) return;
    QFont f = w->font();
    f.setCapitalization(on ? QFont::AllUppercase : QFont::MixedCase);
    if (spacingPct) f.setLetterSpacing(QFont::PercentageSpacing, on ? spacingPct : 100);
    w->setProperty(mark, on ? QVariant(true) : QVariant());   // before the font: its FontChange comes back here
    w->setFont(f);
  }

  // Every title still marked `mark` given its case back, as the skin leaves.
  inline void dropCapsTitles(const char* mark, int spacingPct = 0) {
    for (QWidget* w : QApplication::allWidgets())
      if (w->property(mark).toBool()) setCapsTitle(w, false, mark, spacingPct);
  }

}  // namespace stencil::support
