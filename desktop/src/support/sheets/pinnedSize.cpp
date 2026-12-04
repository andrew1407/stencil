#include "pinnedSize.hpp"

#include <QVariant>
#include <QWidget>

namespace stencil::support {

  namespace {
    constexpr char PINNED[] = "stencilPinnedSize";
    // QStyleSheetStyle's own marks for a min/max it set from a rule (qstylesheetstyle.cpp setGeometry). A sheet that
    // fixes a dimension (min and max) owns it while worn; one that only floors it (min-height) yields to the pin.
    bool sheetFixes(const QWidget* w, const char* min, const char* max) {
      return w->property(min).isValid() && w->property(max).isValid();
    }
    void restore(QWidget* w) {
      const QVariant pinned = w->property(PINNED);
      if (!pinned.isValid()) return;
      const QSize size = pinned.toSize();
      if (!sheetFixes(w, "_q_stylesheet_minw", "_q_stylesheet_maxw") &&
          (w->minimumWidth() != size.width() || w->maximumWidth() != size.width()))
        w->setFixedWidth(size.width());
      if (!sheetFixes(w, "_q_stylesheet_minh", "_q_stylesheet_maxh") &&
          (w->minimumHeight() != size.height() || w->maximumHeight() != size.height()))
        w->setFixedHeight(size.height());
    }
  }  // namespace

  void pinSize(QWidget* w, QSize size) {
    w->setFixedSize(size);
    w->setProperty(PINNED, size);
  }

  void restorePinnedSizes(QWidget* root) {
    if (!root) return;
    restore(root);
    for (QWidget* w : root->findChildren<QWidget*>()) restore(w);
  }

}  // namespace stencil::support
