#pragma once
// The QApplication that runs every event of a window in that window's look: a paint, a timer, a click in one of its
// dialogs. While the windows share one look it only passes the event on. main.cpp derives from it; the GUI suites run it bare.
#include "LookRooms.hpp"

#include <QApplication>
#include <QEvent>
#include <QThread>

namespace stencil::support {

  class LookApplication : public QApplication {
   public:
    using QApplication::QApplication;

    bool notify(QObject* receiver, QEvent* e) final {
      if (!LookRooms::isSplit() || QThread::currentThread() != thread()) return deliver(receiver, e);
      const bool isShowing = (e->type() == QEvent::Polish || e->type() == QEvent::Show) && receiver->isWidgetType() &&
                             static_cast<QWidget*>(receiver)->isWindow();
      QWidget* top = isShowing ? static_cast<QWidget*>(receiver) : nullptr;
      if (top && !top->parent()) {
        const LookRoomPtr own = roomOf(top);
        if (!own || own->window != top) LookRooms::adopt(top, currentRoom());
      }
      const LookRoomPtr room = roomOf(receiver);
      if (!room) return deliver(receiver, e);
      if (e->type() == QEvent::WindowActivate) LookRooms::rest(room);
      const LookScope scope(room);
      if (top && room->window != top) stampTopLevel(top);
      return deliver(receiver, e);
    }

   protected:
    virtual bool deliver(QObject* receiver, QEvent* e) { return QApplication::notify(receiver, e); }
  };

}  // namespace stencil::support
