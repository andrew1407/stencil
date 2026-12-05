// The popover icons: the deferred single click, the sticky opens, the anchors a dialog grows from
// and lands on, the drag and selector-glide hand-offs, and Escape on an open popover.
#include "PopoverController.hpp"
#include "WindowActions.hpp"
#include "../../../support/uiTimings.hpp"
#include "comboAltPeek.hpp"   // altKeyHeld

#include <QAction>
#include <QDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QTimer>
#include <QToolButton>

namespace stencil::gui {

  void PopoverController::wireIcons(const QSet<QAction*>& dialogActions) {
    state.dialogActions = dialogActions;
    state.clickTimer = new QTimer(hooks.window);
    state.clickTimer->setSingleShot(true);
    state.clickTimer->setInterval(support::uiTimings().doubleClickMs);
    QObject::connect(state.clickTimer, &QTimer::timeout, hooks.window, [this] {
      if (QAction* act = state.pendingAction.data()) {
        state.pendingAction.clear();
        act->trigger();
      }
    });
  }

  void PopoverController::addButton(QToolButton* btn, QAction* act) { state.buttons.insert(btn, act); }

  QDialog* PopoverController::openDialog() const { return state.active.data(); }

  QWidget* PopoverController::getDialogAnchor() const { return state.dialogAnchor.data(); }

  QAction* PopoverController::actionOf(const QObject* button) const {
    return state.buttons.value(const_cast<QObject*>(button), nullptr);
  }

  void PopoverController::openSticky(QToolButton* btn, QAction* act) {
    if (state.clickTimer) state.clickTimer->stop();
    state.peekAction.clear();   // a deliberate open is sticky — Alt release keeps it
    stopLingerPoll();         // a lingering window's poll must not close THIS open
    state.anchor = btn;
    act->trigger();
  }

  bool PopoverController::consumeDismissClick() {
    if (!state.dismissClick) return false;
    state.dismissClick = false;
    return true;
  }

  QWidget* PopoverController::takeAnchor() {
    QWidget* anchor = state.anchor.data();
    state.anchor.clear();
    return anchor;
  }

  void PopoverController::setDialogOrigin(QWidget* anchor, const QRect& rect) {
    state.dialogAnchor = anchor;
    state.dialogAnchorRect = rect;
  }

  void PopoverController::noteActionOrigin(QAction* act, QWidget* button) {
    state.dialogAnchor = button;   // resolved at trigger time; buttons come later
    state.dialogAnchorRect = (state.menuRowAction == act) ? state.menuRowRect : QRect();
    state.dialogCloseRect = nullptr;   // the handler about to run names its own, or there is none
  }

  void PopoverController::noteMenuRow(QAction* act, const QRect& rowGlobal) {
    state.menuRowAction = act;
    state.menuRowRect = rowGlobal;
  }

  void PopoverController::clearMenuRow() { state.menuRowAction = nullptr; state.menuRowRect = QRect(); }

  void PopoverController::yieldToDrag(QToolButton* icon) {
    QAction* own = state.buttons.value(icon, nullptr);
    if (state.clickTimer) state.clickTimer->stop();
    state.pendingAction.clear();
    state.dblClickAction.clear();
    if (own && state.peekAction == own) state.peekAction.clear();
    if (own) state.swallowRelease = true;
    if (state.active) dismiss();
  }

  void PopoverController::glideFrom(QWidget* opener) {
    QPointer<QToolButton> btn = qobject_cast<QToolButton*>(opener);
    QPointer<QAction> next = state.buttons.value(opener, nullptr);
    if (state.active) {
      if (opener && state.overlay && state.overlay->isAncestorOf(opener)) return;
      state.peekNextButton = btn;   // exec opens it once this one is down
      state.peekNextAction = next;
      state.peekAction.clear();
      dismiss();
      return;
    }
    closeCompactChatFor(opener);
    if (btn && next)
      QTimer::singleShot(0, hooks.window, [this, btn, next] { if (btn && next) altPeekOpen(btn, next); });
  }

  // Escape, app-wide (KeyPress AND ShortcutOverride): closes a popover first.
  std::optional<bool> PopoverController::filterEscape(QObject* obj, QEvent* event) {
    if (state.active &&
        (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride) &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
      auto* widget = qobject_cast<QWidget*>(obj);
      if (widget && (widget->window() == hooks.window || widget == state.active.data() ||
                state.active->isAncestorOf(widget))) {
        state.peekAction.clear();   // Escape is deliberate: it ends a peek for good
        dismiss();
        return true;
      }
    }
    return {};
  }

  std::optional<bool> PopoverController::filterButton(QObject* obj, QEvent* event) {
    // The logo is IN pop.buttons for the Alt-peek machinery but keeps its own click/dblclick gestures.
    if (QAction* act = state.buttons.value(obj, nullptr); act && obj != hooks.logoButton()) {
      auto* btn = static_cast<QToolButton*>(obj);
      if (event->type() == QEvent::Enter && support::altKeyHeld()) {
        altPeekOpenSoon(btn, act);   // the mouse route always peeks
        return false;   // hover styling must still see the Enter
      }
      if (event->type() == QEvent::MouseButtonPress &&
          static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        state.swallowRelease = false;   // a fresh press always starts clean
        state.dblClickAction.clear();
      }
      if (event->type() == QEvent::MouseButtonDblClick &&
          static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        state.clickTimer->stop();
        state.pendingAction.clear();
        // A DISABLED icon opens nothing; swallow without arming, or a stale pop.anchor pins the NEXT dialog here.
        if (!act->isEnabled()) { btn->setDown(false); return true; }
        state.dblClickAction = act;
        return false;   // the press goes on to the icon, whose drag may take the gesture over
      }
      if (event->type() == QEvent::MouseButtonRelease &&
          static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        const bool inside = btn->rect().contains(
            static_cast<QMouseEvent*>(event)->position().toPoint());
        btn->setDown(false);   // we consume the release, so un-sink the button ourselves
        if (state.dblClickAction == act) {
          state.dblClickAction.clear();
          state.peekAction.clear();   // a deliberate open is sticky — Alt release keeps it
          stopLingerPoll();         // a lingering window's poll must not close THIS open
          state.anchor = btn;
          act->trigger();
        } else if (state.dismissClick) {
          state.dismissClick = false;   // this click closed a popover; that was its job
        } else if (state.swallowRelease) {
          state.swallowRelease = false;
        } else if (inside && act->isEnabled()) {
          state.pendingAction = act;
          state.clickTimer->start();
        }
        return true;
      }
    }
    return {};   // nothing here answered — the chain goes on
  }

}  // namespace stencil::gui
