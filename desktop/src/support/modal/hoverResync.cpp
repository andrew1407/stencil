#include "hoverResync.hpp"
#include "modalReveal.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QCursor>
#include <QDialog>
#include <QEnterEvent>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <QWindow>

namespace stencil::support {

  namespace {
    constexpr const char* FILTER_NAME = "stencilHoverResync";
    constexpr const char* HOLD_NAME = "stencilHoverHold";

    // App-wide while it lives: eats the pointer's way into a hover inside its surface; gone when the surface hides.
    class HoverHold : public QObject {
     public:
      explicit HoverHold(QWidget* surface) : QObject(surface), surface(surface) {
        setObjectName(QString::fromLatin1(HOLD_NAME));
        qApp->installEventFilter(this);
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        const QEvent::Type t = e->type();
        if (o == surface && t == QEvent::Hide) { deleteLater(); return false; }
        if (t != QEvent::Enter && t != QEvent::HoverEnter && t != QEvent::HoverMove && t != QEvent::MouseMove) return false;
        auto* w = qobject_cast<QWidget*>(o);
        if (!w || (w != surface && !surface->isAncestorOf(w))) return false;
        if (w->testAttribute(Qt::WA_UnderMouse)) dropHoversInside(w);
        return true;
      }

     private:
      QWidget* surface;
    };
    constexpr const char* PENDING_PROPERTY = "stencilHoverResyncPending";
    constexpr int BUTTON_WAIT_MS = 50, BUTTON_WAIT_TRIES = 40;   // a press that closed it: 2s to lift

    // Through a different shape first: Qt skips a cursor it believes the window already wears,
    // while the screen may still show the closed window's.
    void reapplyCursor(QWindow* handle, const QCursor& cursor) {
      handle->setCursor(cursor.shape() == Qt::ArrowCursor ? Qt::IBeamCursor : Qt::ArrowCursor);
      handle->setCursor(cursor);
    }

    void resyncSoon(QWidget* window, int tries) {
      QPointer<QWidget> guard(window);
      QTimer::singleShot(tries ? BUTTON_WAIT_MS : 0, window, [guard, tries] {
        if (!guard) return;
        if (QGuiApplication::mouseButtons() != Qt::NoButton) {
          if (tries < BUTTON_WAIT_TRIES) resyncSoon(guard, tries + 1);
          return;
        }
        resyncHover(guard);
      });
    }

    // Another app or window came over it with the pointer on a control, and no Leave came: hover held as it
    // stood (user report). It leaves now; the next move, or its activation, enters what the pointer is really on.
    void leaveWindow(QWidget* w) {
      QWindow* handle = w->windowHandle();
      if (!handle || !w->isVisible() || QApplication::activePopupWidget() || QGuiApplication::mouseButtons() != Qt::NoButton) return;
      QEvent leave(QEvent::Leave);
      QCoreApplication::sendEvent(handle, &leave);
      w->setProperty(PENDING_PROPERTY, true);
    }

    // Fullscreen in or out moved every control under a pointer that may not have moved: now, and once the
    // system's own flight has ended.
    constexpr int SYSTEM_FLIGHT_MS = 800;
    void resyncAfterResize(QWidget* w) {
      QPointer<QWidget> guard(w);
      for (const int ms : {0, SYSTEM_FLIGHT_MS})
        QTimer::singleShot(ms, w, [guard] {
          if (!guard || !guard->isActiveWindow()) return;
          dropStaleHovers(guard);
          resyncHover(guard);
        });
    }

    class HoverResyncFilter : public QObject {
     public:
      explicit HoverResyncFilter(QObject* parent) : QObject(parent) {
        setObjectName(QString::fromLatin1(FILTER_NAME));
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        const QEvent::Type t = e->type();
        // Entering a button: a sibling still lit from a window it opened, whose Leave never came, goes dark (user report:
        // five toolbar lenses glowing at once).
        if (t == QEvent::Enter && qobject_cast<QAbstractButton*>(o) && static_cast<QWidget*>(o)->parentWidget()) {
          for (QWidget* sib : static_cast<QWidget*>(o)->parentWidget()->findChildren<QAbstractButton*>(Qt::FindDirectChildrenOnly))
            if (sib != o) dropStaleHover(sib);
          return QObject::eventFilter(o, e);
        }
        if (t != QEvent::Hide && t != QEvent::WindowActivate && t != QEvent::WindowDeactivate && t != QEvent::WindowStateChange)
          return QObject::eventFilter(o, e);
        auto* w = qobject_cast<QWidget*>(o);
        if (!w || !w->isWindow()) return QObject::eventFilter(o, e);
        if (t == QEvent::WindowDeactivate) {
          leaveWindow(w);
          return QObject::eventFilter(o, e);
        }
        if (t == QEvent::WindowStateChange) {
          resyncAfterResize(w);
          return QObject::eventFilter(o, e);
        }
        if (t == QEvent::WindowActivate) {
          // macOS hands the window its key status a beat after the modal session ends.
          if (w->property(PENDING_PROPERTY).toBool()) {
            w->setProperty(PENDING_PROPERTY, false);
            resyncSoon(w, 0);
          }
          return QObject::eventFilter(o, e);
        }
        auto* dlg = qobject_cast<QDialog*>(w);
        if (!dlg || e->spontaneous() || dlg->windowModality() == Qt::NonModal) return QObject::eventFilter(o, e);
        frontTopModal(dlg);
        QWidget* host = dialogHost(dlg);
        if (!host) host = QApplication::topLevelAt(QCursor::pos());
        if (!host || host == dlg) return QObject::eventFilter(o, e);
        if (!host->isActiveWindow()) host->setProperty(PENDING_PROPERTY, true);
        resyncSoon(host, 0);
        return QObject::eventFilter(o, e);
      }
    };
  }  // namespace

  void resyncHover(QWidget* window) {
    QWidget* top = window ? window->window() : nullptr;
    if (!top || !top->isVisible() || QApplication::activeModalWidget() ||
        QApplication::activePopupWidget() || QGuiApplication::overrideCursor())
      return;
    // The control that opened the modal took the click's Enter, and the modal took the pointer before its Leave.
    dropStaleHovers(top);
    QWindow* handle = top->windowHandle();
    const QPoint global = QCursor::pos();
    QWidget* under = QApplication::widgetAt(global);
    if (!handle || !under || under->window() != top) return;
    if (!under->underMouse()) {
      // The window's own Leave then Enter: Qt leaves what it last recorded and enters the widget
      // really under the pointer, whose cursor it applies on the way in.
      QEvent leave(QEvent::Leave);
      QCoreApplication::sendEvent(handle, &leave);
      const QPointF local = handle->mapFromGlobal(QPointF(global));
      QEnterEvent enter(local, local, QPointF(global));
      QCoreApplication::sendEvent(handle, &enter);
    }
    QWidget* native = under->internalWinId() ? under : under->nativeParentWidget();
    if (QWindow* shown = native ? native->windowHandle() : nullptr) reapplyCursor(shown, under->cursor());
  }

  void frontTopModal(QWidget* closed) {
    QPointer<QWidget> gone(closed);
    const auto front = [gone] {
      QWidget* top = QApplication::activeModalWidget();
      if (!top || top == gone || !top->isVisible() || top->isActiveWindow()) return;
      top->raise();
      top->activateWindow();
    };
    front();   // before the window server draws a frame with the wrong window on top
    QTimer::singleShot(0, qApp, front);
  }

  void dropStaleHover(QWidget* w) {
    if (!w || !w->underMouse() || w->rect().contains(w->mapFromGlobal(QCursor::pos()))) return;
    w->setAttribute(Qt::WA_UnderMouse, false);   // what :hover and State_MouseOver read
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(w, &leave);
    w->update();
  }

  void dropStaleHovers(QWidget* w) {
    for (QWidget* c : w->findChildren<QWidget*>()) dropStaleHover(c);
  }

  void dropHoversInside(QWidget* w) {
    if (!w) return;
    QList<QPointer<QWidget>> all{w};
    for (QWidget* c : w->findChildren<QWidget*>()) all << c;
    for (const QPointer<QWidget>& c : all) {
      if (!c || !c->testAttribute(Qt::WA_UnderMouse)) continue;
      c->setAttribute(Qt::WA_UnderMouse, false);
      QEvent leave(QEvent::Leave);
      QCoreApplication::sendEvent(c, &leave);
      c->update();
    }
  }

  void holdHoversOff(QWidget* w, bool on) {
    if (!w) return;
    QObject* held = w->findChild<QObject*>(QString::fromLatin1(HOLD_NAME), Qt::FindDirectChildrenOnly);
    if (on && !held && w->isVisible()) new HoverHold(w);
    else if (!on) delete held;
  }

  void installHoverResync() {
    QCoreApplication* app = QCoreApplication::instance();
    if (!app || app->findChild<QObject*>(QString::fromLatin1(FILTER_NAME), Qt::FindDirectChildrenOnly))
      return;
    app->installEventFilter(new HoverResyncFilter(app));
  }

}  // namespace stencil::support
