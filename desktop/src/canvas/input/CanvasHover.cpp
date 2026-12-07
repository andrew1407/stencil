#include "CanvasWidget.hpp"
#include "pointerOver.hpp"

#include <QCursor>
#include <QKeyEvent>

// The hover cursor, the modifier refresh and the pointer leaving the canvas.

namespace stencil::gui {

  namespace {
    // Cocoa sends the canvas a Leave for a tip's click-through arrival round the pointer: the tip hid and re-arrived.
    bool stillHovered(const QWidget* canvas) { return QApplication::activeWindow() && pointerOnCanvas(canvas); }
  }  // namespace

  // Alt -> move/grab depending on what's under the cursor; otherwise a pointer over a line.
  // Reads the hover updateHover just took at `ip` (hover.pointIdx, hover.overLineIdx).
  void CanvasWidget::applyHoverCursor(const core::Point& ip, Qt::KeyboardModifiers mods, QPoint at) {
    // cursor.css: the aim belongs to the <canvas>, the image's own box; the ground round it keeps the arrow.
    if (at.x() >= imageWidth() * scale || at.y() >= imageHeight() * scale) { unsetCursor(); return; }
    if (mods & Qt::AltModifier) {
      bool overTarget;
      if (mods & Qt::ShiftModifier) {
        overTarget = hover.overLineIdx != -1;
      } else {
        overTarget = (hover.pointIdx >= 0) ||
                     model::segmentAt(lines, shownMarks(), ip.x, ip.y, grabHitRadius()).has_value();
      }
      setCursor(overTarget ? Qt::SizeAllCursor : Qt::OpenHandCursor);
    } else if (!isDrawing) {
      // Crosshair says "click to place a point" (browser parity: layout.css's unconditional
      // `cursor: crosshair` whenever the canvas is drawable). A line still gets its pointing hand.
      setCursor(hover.overLineIdx != -1 ? Qt::PointingHandCursor : Qt::CrossCursor);
    } else {
      setCursor(Qt::CrossCursor);   // actively drawing: the aim, not a plain arrow
    }
  }

  // App-wide filter: on a modifier press/release with the cursor over the canvas, re-apply hover
  // so tooltip + cursor update without a mouse move (browser parity: same keydown/keyup handlers).
  bool CanvasWidget::eventFilter(QObject* watched, QEvent* event) {
    const QEvent::Type t = event->type();
    if (t == QEvent::KeyPress || t == QEvent::KeyRelease) {
      auto* ke = static_cast<QKeyEvent*>(event);
      if (!ke->isAutoRepeat()) {
        const int key = ke->key();
        if (key == Qt::Key_Shift
            || key == Qt::Key_Control
            || key == Qt::Key_Alt
            || key == Qt::Key_AltGr
            || key == Qt::Key_Meta) {
          // A Ctrl/⌘ press waits the tip delay, so a double tap (app/meta/coordLatch.hpp) never flashes it.
          refreshHoverForModifiers(!(t == QEvent::KeyPress && (key == Qt::Key_Control || key == Qt::Key_Meta)));
        }
      }
    }
    return QWidget::eventFilter(watched, event);
  }

  void CanvasWidget::refreshHoverForModifiers(bool immediate) {
    // Only while idly hovering the canvas — never mid-gesture.
    if (image.isNull() || !(underMouse() || stillHovered(this))) return;
    if (gesture.is(Gesture::PAN) || gesture.is(Gesture::RECT_DRAW) || gesture.is(Gesture::ZOOM_RECT) ||
        gesture.dragging()) {
      return;
    }
    const QPoint wp = mapFromGlobal(QCursor::pos());
    if (!rect().contains(wp)) return;

    const core::Point ip = toImageSpace(wp.x(), wp.y());
    // queryKeyboardModifiers() reports the live physical state, which (unlike the
    // key event's own modifiers()) already includes the key being pressed.
    const Qt::KeyboardModifiers mods = QGuiApplication::queryKeyboardModifiers();
    // Same split as the mouse path: a compare view keeps the readout + tooltip but
    // no hover ring or edit cursor.
    if (compareReadOnly()) {
      unsetCursor();
    } else {
      const int wasHover = hover.lineIdx, wasOver = hover.overLineIdx;
      if (updateHover(ip.x, ip.y)) update(hoverDirty(wasHover, wasOver));
      applyHoverCursor(ip, mods, wp);
    }
    emit hovered(ip.x, ip.y);
    emit hoverDetail(ip.x, ip.y, QCursor::pos(), mods, immediate);
  }

  void CanvasWidget::leaveEvent(QEvent* event) {
    if (!stillHovered(this)) emit hoverLeft();   // a tip's own effect passing over keeps the tip; the rest still clears
    emit canvasLeft();
    if (hover.lineIdx != -1 || hover.pointIdx != -1 || hover.overLineIdx != -1) {
      const QRect dirty = hoverDirty(hover.lineIdx, hover.overLineIdx);
      hover.lineIdx = -1;
      hover.pointIdx = -1;
      hover.overLineIdx = -1;
      emit canvasHoverChanged(-1, -1, -1);   // panel row tints clear too
      bounds.ask(dirty);
      update(dirty);
    }
    idle.setHover(false);
    QWidget::leaveEvent(event);
  }

}  // namespace stencil::gui
