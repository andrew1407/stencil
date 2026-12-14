#include "iconDrag.hpp"
#include "dragOverlays.hpp"
#include "AppTooltip.hpp"
#include <QAbstractButton>
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QTimer>
#include <QToolTip>
#include <algorithm>

namespace stencil::support {

  namespace {

    const char* const FILTER_NAME = "stencilIconDrag";

    // While a drag lives no tip shows: Qt's, the app's (gone at once, its dust with it, and held
    // off until the drag ends) and any window marked as a tip.
    void holdTips(bool on) {
      if (on) QToolTip::hideText();
      // Guarded: hiding one tip can delete another top-level (its dust, its owner) mid-walk (a crash report).
      QList<QPointer<QWidget>> tops;
      for (QWidget* top : QApplication::topLevelWidgets()) tops << top;
      for (const QPointer<QWidget>& top : tops) {
        if (!top) continue;
        if (top->objectName() == QLatin1String(gui::AppTooltip::OBJECT_NAME))
          static_cast<gui::AppTooltip*>(top.data())->holdOff(on);
        else if (on && top->isVisible() && top->property(gui::TIP_WINDOW_PROPERTY).toBool())
          top->hide();
      }
    }

    // The source's press runs untouched until the drag starts; from then on it sees no moves, and a
    // button sees the pointer leave (its release clicks nothing) where any other loses the release.
    class IconDragFilter : public QObject {
     public:
      IconDragFilter(QWidget* source, IconDragHooks hooks)
          : QObject(source),
            source(source),
            machine(deferred(std::move(hooks)), [this] { return origin(); },
                    [](const QPoint& g) { return QApplication::widgetAt(g); }) {
        setObjectName(QLatin1String(FILTER_NAME));
        ghostWanted = machine.hooks.ghost;
      }

      // A source destroyed mid-drag (its row rebuilt) sees no release: its overlays, the targets it
      // lit and the app-wide count go here. No cancel hook runs, as its owner may be going too.
      ~IconDragFilter() override {
        if (!counted) return;
        end();
        clearDropTargets();
        settle();
      }

      bool active() const { return machine.active(); }

     protected:
      bool eventFilter(QObject* obj, QEvent* ev) override {
        if (grabbed && ev->type() == QEvent::ToolTip) return true;   // no tip shows while a drag is live
        if (obj != source) return appEvent(ev);
        switch (ev->type()) {
          case QEvent::MouseButtonPress:
          case QEvent::MouseButtonDblClick: {   // a double-click's second press drags as a first does
            auto* me = static_cast<QMouseEvent*>(ev);
            if (me->button() != Qt::LeftButton || !source->isEnabled()) return false;
            held = machine.hooks.grab ? machine.hooks.grab(me->globalPosition().toPoint()) : QRect();
            pressedAt = me->globalPosition().toPoint();
            if (!machine.hooks.grab || !held.isEmpty()) machine.press(pressedAt);
            return false;
          }
          case QEvent::MouseMove: {
            if (leaving) return false;
            if (grabbed && !machine.active()) return true;   // an Escaped drag: the press stays spent
            auto* me = static_cast<QMouseEvent*>(ev);
            const bool was = machine.active();
            if (!(me->buttons() & Qt::LeftButton) || !machine.move(me->globalPosition().toPoint())) return false;
            if (!was) begin();
            ghostFollow(me->globalPosition().toPoint());
            return true;
          }
          case QEvent::MouseButtonRelease: {
            auto* me = static_cast<QMouseEvent*>(ev);
            if (me->button() != Qt::LeftButton) return false;
            const bool spent = grabbed && !button();
            grabbed = false;
            end();
            machine.release(me->globalPosition().toPoint());
            settle();
            return spent;
          }
          default:
            return false;
        }
      }

     private:
      // The drop and the cancel wait for the next turn: the button has its release first.
      IconDragHooks deferred(IconDragHooks h) {
        auto later = [this](std::function<void()> fn) {
          QTimer::singleShot(0, source.data(), std::move(fn));
        };
        if (h.drop) h.drop = [later, fn = h.drop](const IconDragPoint& p) { later([fn, p] { fn(p); }); };
        if (h.cancel) h.cancel = [later, fn = h.cancel] { later(fn); };
        // Tips go before the start hook runs, so nothing it photographs carries one.
        h.start = [fn = h.start](const QPoint& from, const QPoint& global) {
          holdTips(true);
          const bool ok = !fn || fn(from, global);
          if (!ok) holdTips(false);
          return ok;
        };
        return h;
      }

      QAbstractButton* button() const { return qobject_cast<QAbstractButton*>(source.data()); }
      QRect origin() const {
        return held.isEmpty() ? QRect(source->mapToGlobal(QPoint(0, 0)), source->size()) : held;
      }

      void begin() {
        grabbed = counted = true;
        iconDragBegan();
        leaving = true;
        QMouseEvent away(QEvent::MouseMove, QPointF(-1e5, -1e5), QPointF(-1e5, -1e5), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        if (button()) QApplication::sendEvent(button(), &away);
        leaving = false;
        // The press is the drag's now: the control stands at rest, so neither it nor its ghost
        // wears the hover or pressed look (the browser's clone carries neither).
        if (button()) button()->setDown(false);
        source->setAttribute(Qt::WA_UnderMouse, false);
        source->update();
        mark = new DragSourceMark(source, origin());
        if (ghostWanted)
          ghost = new DragGhost(source, machine.hooks.ghostCentred ? source->rect().center()
                                                                   : source->mapFromGlobal(pressedAt),
                                machine.hooks.face ? machine.hooks.face() : QPixmap());
        qApp->installEventFilter(this);
      }

      void ghostFollow(const QPoint& global) {
        if (ghost) ghost->follow(global);
      }

      void end() {
        qApp->removeEventFilter(this);
        delete ghost.data();
        delete mark.data();
        if (grabbed || machine.active()) holdTips(false);
      }

      // After the drop, which the release queued first: what waited on the drag (afterIconDrag) runs.
      void settle() {
        if (counted) QTimer::singleShot(0, qApp, [] { iconDragEnded(); });
        counted = false;
      }

      bool appEvent(QEvent* ev) {
        if (!machine.active()) return false;
        // A source hidden mid-drag (a fullscreen row folding up) loses the pointer to the window.
        if (!source->isVisible() && (ev->type() == QEvent::MouseMove || ev->type() == QEvent::MouseButtonRelease)) {
          const QPoint g = static_cast<QMouseEvent*>(ev)->globalPosition().toPoint();
          if (ev->type() == QEvent::MouseMove) { machine.move(g); ghostFollow(g); return false; }
          grabbed = false;
          end();
          machine.release(g);
          settle();
          return true;
        }
        const bool escape = (ev->type() == QEvent::KeyPress || ev->type() == QEvent::ShortcutOverride) &&
                            static_cast<QKeyEvent*>(ev)->key() == Qt::Key_Escape;
        if (!escape && ev->type() != QEvent::ApplicationDeactivate) return false;
        end();
        machine.abort();
        settle();
        if (escape) ev->accept();
        return escape;
      }

      QPointer<QWidget> source;
      QRect held;   // what the press took hold of (IconDragHooks::grab); empty: the whole source
      IconDragMachine machine;
      QPointer<DragGhost> ghost;
      QPoint pressedAt;   // global: the ghost is held where it was pressed, as the browser's (pressAt)
      QPointer<DragSourceMark> mark;
      bool ghostWanted = true;
      bool grabbed = false;   // from the drag's start to the release, Escape or not
      bool leaving = false;
      bool counted = false;   // this drag holds anyIconDragActive() until it settles
    };

    // A source may carry one filter per part it drags from (a table's swatch cells and its number cells): the live one first.
    IconDragFilter* filterOf(const QWidget* source) {
      if (!source) return nullptr;
      IconDragFilter* first = nullptr;
      for (QObject* o : source->findChildren<QObject*>(QLatin1String(FILTER_NAME), Qt::FindDirectChildrenOnly))
        if (auto* f = dynamic_cast<IconDragFilter*>(o)) {
          if (f->active()) return f;
          if (!first) first = f;
        }
      return first;
    }

  }  // namespace

  void installIconDrag(QWidget* source, IconDragHooks hooks) {
    if (!source || (filterOf(source) && !hooks.grab)) return;
    source->installEventFilter(new IconDragFilter(source, std::move(hooks)));
  }

  bool iconDragActive(const QWidget* source) {
    const IconDragFilter* f = filterOf(source);
    return f && f->active();
  }

}  // namespace stencil::support
