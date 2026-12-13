#pragma once
// A toolbar popover's own entrance and exit (MainWindow::execMaybePopover): Sliding pours its picture
// out of the icon and back into it (support/genie/), as a window's; else it grows from and shrinks
// into the icon, fading. Rects are in `host`'s coordinates; `ms` is the tuned length.
#include <QPixmap>
#include <QRect>
#include <functional>

class QGraphicsOpacityEffect;
class QWidget;

namespace stencil::gui {

  // `fx` veils the overlay until it lands.
  void popoverEntrance(QWidget* host, QWidget* overlay, QGraphicsOpacityEffect* fx, const QPixmap& shot,
                       const QRect& fromBox, const QRect& box, int ms);
  // The anchored popover's opening: its picture gathers out of `fromBox` as dust, the overlay fading in behind,
  // or, when the dust declines, popoverEntrance's flight of `flightMs`.
  void popoverOpen(QWidget* host, QWidget* overlay, const QRect& fromBox, const QRect& box, int flightMs);
  // Its closing picture, frozen over the overlay as a label so the dialog can leave; true when that picture
  // scattered home to `home` as dust (the overlay is hidden then), false when it must fly.
  bool popoverCloseDust(QWidget* host, QWidget* overlay, QWidget* dlg, const QPoint& home, QPixmap& shot);
  // `end` runs once the overlay has gone home.
  void popoverExit(QWidget* host, QWidget* overlay, const QPixmap& shot, const QRect& fromBox, int ms,
                   std::function<void()> end);

}  // namespace stencil::gui
