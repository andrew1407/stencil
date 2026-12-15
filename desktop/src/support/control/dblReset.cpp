// The app-wide double-click filter behind installDblReset (dblReset.hpp): the timing a selector, a check, a number
// field, a caption and a menu row each need. Browser twin: js/ui/control/reset/dblReset.js.
#include "dblReset.hpp"

#include <QAbstractSpinBox>
#include <QGuiApplication>

namespace stencil::support {

  namespace {
    // A combo with a default opens its list only once the double-click window (POPOVER.doubleClickMs) passes, as
    // a colour field does (browser dblReset.js): an open list would take the second press, and the list blink.
    // A check toggles on each click, so its reset waits for the release after the double-click.
    class DblResetFilter : public QObject {
     public:
      using QObject::QObject;

     protected:
      bool eventFilter(QObject* obj, QEvent* ev) override {
        const QEvent::Type t = ev->type();
        // The platform sends a double-click's second press as MouseButtonDblClick, a synthetic pair as two presses.
        if (t == QEvent::MouseButtonPress || t == QEvent::MouseButtonDblClick) {
          if (!obj->isWidgetType()) return false;   // the window's copy of a press: its widget's copy follows
          QComboBox* c = comboOf(obj);
          if (!c || c->isEditable() || !c->isEnabled() || static_cast<QMouseEvent*>(ev)->button() != Qt::LeftButton)
            return t == QEvent::MouseButtonDblClick ? dblClick(obj, ev) : false;
          if (opening && opening->isActive() && openFor == c && drags == dragsStarted()) {   // a double-click's second press
            opening->stop();
            resetCombo(c);
            return true;
          }
          if (t == QEvent::MouseButtonDblClick) return true;   // one after a reset, or past the window: no open
          c->setFocus(Qt::MouseFocusReason);
          openFor = c;
          drags = dragsStarted(), onRelease = false;
          if (!opening) {
            opening = new QTimer(this);
            opening->setSingleShot(true);
            connect(opening, &QTimer::timeout, this, [this] { openNow(QGuiApplication::mouseButtons() & Qt::LeftButton); });
          }
          opening->start(uiTimings().doubleClickMs);
          return !lifts(c);   // a lifting selector sees its press: past the slop it drags its value
        }
        if (t == QEvent::MouseButtonRelease && onRelease && obj == openFor.data()) openNow(false);
        if (t == QEvent::MouseButtonRelease && pendingAction) {
          QPointer<QAction> a = pendingAction;
          pendingAction.clear();
          QTimer::singleShot(0, a, [a] { if (a) resetAction(a); });
        }
        if (t == QEvent::MouseButtonRelease && pendingCheck) {
          QPointer<QAbstractButton> b = pendingCheck;
          pendingCheck.clear();
          QTimer::singleShot(0, b, [b] { if (b) resetCheck(b); });
        }
        return false;
      }

     private:
      static bool lifts(const QObject* c) { return c && c->property(LIFTS_VALUE_PROPERTY).toBool(); }
      void openNow(bool held) {
        onRelease = openFor && lifts(openFor) && held;
        if (openFor && openFor->isVisible() && !onRelease && (!lifts(openFor) || drags == dragsStarted())) openFor->showPopup();
      }
      // An ignored double-click climbs to the parents: only a hit is recorded, never a miss.
      bool dblClick(QObject* obj, QEvent* ev) {
        if (pendingCheck || pendingAction) return false;
        if (auto* m = qobject_cast<QMenu*>(obj))
          pendingAction = m->actionAt(static_cast<QMouseEvent*>(ev)->position().toPoint());
        else if (auto* b = qobject_cast<QCheckBox*>(obj)) pendingCheck = b;
        else if (QPointer<QAbstractSpinBox> spin = resettableSpin(obj))   // after its own word selection has run
          QTimer::singleShot(0, spin, [spin] { if (spin) resetToDefault(spin); });
        else if (auto* cap = qobject_cast<QWidget*>(obj)) {
          pendingCheck = qobject_cast<QAbstractButton*>(cap->property(CAPTION_BOX_PROPERTY).value<QObject*>());
          QPointer<QWidget> field = qobject_cast<QWidget*>(cap->property(CAPTION_FIELD_PROPERTY).value<QObject*>());
          if (!pendingCheck && field) {
            if (auto* box = qobject_cast<QAbstractButton*>(field.data())) pendingCheck = box;
            else QTimer::singleShot(0, field, [field] { if (field) resetToDefault(field); });
          }
        }
        return false;
      }
      // A number field with a default, double-clicked in its text or on its arrows (browser dblReset.js isField).
      static QAbstractSpinBox* resettableSpin(QObject* obj) {
        auto* spin = qobject_cast<QAbstractSpinBox*>(obj);
        if (!spin && qobject_cast<QLineEdit*>(obj)) spin = qobject_cast<QAbstractSpinBox*>(obj->parent());
        return spin && (spin->property(RESET_DEFAULT_PROPERTY).isValid() || resetHookOf(spin)) ? spin : nullptr;
      }
      static QComboBox* comboOf(QObject* obj) {
        for (QObject* o = obj; o; o = o->parent()) {
          if (auto* c = qobject_cast<QComboBox*>(o)) return c->property(RESET_DEFAULT_PROPERTY).isValid() ? c : nullptr;
          if (auto* w = qobject_cast<QWidget*>(o); w && w->isWindow()) return nullptr;
        }
        return nullptr;
      }
      QPointer<QTimer> opening;      // a plain click's list, opened once no second click came
      QPointer<QComboBox> openFor;
      unsigned drags = 0; bool onRelease = false;   // dragsStarted() at the press; a lifting selector's open waits for its release
      QPointer<QAbstractButton> pendingCheck;
      QPointer<QAction> pendingAction;
    };
  }  // namespace

  void installDblReset() {
    static QPointer<DblResetFilter> filter;
    if (!filter) qApp->installEventFilter(filter = new DblResetFilter(qApp));
  }

}  // namespace stencil::support
