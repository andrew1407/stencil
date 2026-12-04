#pragma once
// Whether the pointer rests on the canvas: its shown part, with nothing that takes input over it. One rule for the
// hover tip (CanvasHover.cpp) and the coordinate latch (app/meta/HoverTipLatch.cpp), so the two cannot disagree.
#include <QApplication>
#include <QCursor>
#include <QWidget>

namespace stencil::gui {

  // A tip's arrival (its dust, its pour) is a click-through window round the pointer: it counts as the canvas, while
  // a window that takes input, or a widget of the canvas's own window laid over it, does not.
  inline bool pointerOnCanvas(const QWidget* canvas) {
    const QPoint at = QCursor::pos();
    if (!canvas->visibleRegion().contains(canvas->mapFromGlobal(at))) return false;
    const QWidget* win = canvas->window();
    if (QApplication::topLevelAt(at) != win) {
      for (const QWidget* top : QApplication::topLevelWidgets())
        if (top != win && top->isVisible() && top->geometry().contains(at)
            && !(top->windowFlags() & Qt::WindowTransparentForInput) && !top->testAttribute(Qt::WA_TransparentForMouseEvents))
          return false;
    }
    const QWidget* over = win->childAt(win->mapFromGlobal(at));
    return !over || over == canvas;
  }

}  // namespace stencil::gui
