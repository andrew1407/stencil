#include "keyless.hpp"

#include <QApplication>
#include <QCursor>
#include <QEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QWidget>

namespace stencil::gui {

  void setKeylessCursor(Qt::CursorShape shape);   // keylessMac.mm, or the no-op below

  namespace {
    // The shape Qt would show over `w`: its own, else its nearest ancestor's in the same window.
    Qt::CursorShape shapeOver(const QWidget* w) {
      for (; w; w = w->parentWidget()) {
        if (w->testAttribute(Qt::WA_SetCursor)) return w->cursor().shape();
        if (w->isWindow()) break;
      }
      return Qt::ArrowCursor;
    }

    class KeylessCursorFilter : public QObject {
     public:
      using QObject::QObject;

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        const QEvent::Type t = e->type();
        if (t == QEvent::MouseMove && QApplication::mouseButtons() == Qt::NoButton)
          if (auto* menu = qobject_cast<QMenu*>(o)) {   // a row is no widget: the action under the pointer (pointerCursor.cpp)
            const QAction* a = menu->actionAt(static_cast<QMouseEvent*>(e)->position().toPoint());
            setKeylessCursor(a && !a->isSeparator() && a->isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
            return false;
          }
        if ((t != QEvent::Enter && t != QEvent::Leave && t != QEvent::HoverMove) || !o->isWidgetType()) return false;
        const QWidget* win = static_cast<QWidget*>(o)->window();
        const bool keyless = win->windowType() == Qt::Popup || (win->windowType() == Qt::Tool && !win->isActiveWindow());
        if (!keyless || QApplication::mouseButtons() != Qt::NoButton) return false;
        const QWidget* under = QApplication::widgetAt(QCursor::pos());
        if (under && under->window() == win) setKeylessCursor(shapeOver(under));
        return false;
      }
    };
  }  // namespace

#ifndef Q_OS_MACOS
  void setKeylessCursor(Qt::CursorShape) {}
#endif

  void installKeylessCursor(QApplication* app) {
    if (app) app->installEventFilter(new KeylessCursorFilter(app));
  }

}  // namespace stencil::gui
