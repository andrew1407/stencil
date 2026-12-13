#pragma once
#include <QColor>
#include <QHash>
#include <QPointer>
#include <QString>
#include <QWidget>

class QAction;

namespace stencil::gui {

  // The look the window last painted, so a repeat apply is a no-op, and the theme wipe in flight.
  struct PaintedTheme {
    bool done = false;
    bool dark = false;
    QString accent;
    QString passKey;   // dark, accent, skin, menu bar and theme mode of the last palette pass
    // The wipe in flight; a second toggle is ignored. QPointer — it deleteLater()s itself.
    QPointer<QWidget> wipe;
    bool swapping() const { return !wipe.isNull(); }
    bool silent = false;   // a restyle nobody sees (the theme lens's photograph): no wipe
    // A skin dressing an already painted window: the full pass runs again, but the application sheet goes on
    // only when it differs, so W windows dressing set it once, not once each.
    bool redress = false;
    // A skin word adopting its look: the settings land first and the window's one forced pass (dressWindow) paints
    // them, so the pass applySettings would run on the way is held (two full passes stalled the word's toast).
    bool held = false;
    // The ink the action icons were last drawn in, and each action's icon to redraw with it.
    QColor iconColor{Qt::black};
    QHash<QAction*, QString> iconNames;
  };

}  // namespace stencil::gui
