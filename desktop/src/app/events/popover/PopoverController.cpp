#include "PopoverController.hpp"
#include "WindowActions.hpp"
#include "popupGuards.hpp"
#include "ShortcutsDialog.hpp"
#include "../../../support/tip/altPeek.hpp"
#include "../../../support/menu/comboAltPeek.hpp"
#include "../../../support/motionPrefs.hpp"
#include "ChatDock.hpp"

#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QPointer>
#include <QTimer>
#include <QToolButton>

// Alt-peek popovers: the linger poll, the outside-press test and dismissal.

namespace stencil::gui {

  // Alt+hover peek (browser popover.js altHover parity); never adopts the machine's own open
  // window.
  void PopoverController::altPeekOpen(QToolButton* btn, QAction* act) {
    if (!btn || !act || !act->isEnabled() || state.active) return;
    // Another dialog is up: a peek under it would be unreachable.
    if (QApplication::activeModalWidget()) return;
    support::glideFrom(hooks.window, btn);   // a selector's peek closes as the icon's opens
    if (act != hooks.acts->chat) closeCompactChatFor(btn);
    stopLingerPoll();
    if (state.clickTimer) state.clickTimer->stop();
    state.pendingAction.clear();
    // A chat already on screen takes the same animated swap the right-click route does, but is
    // never adopted as a peek.
    if (act == hooks.acts->chat && hooks.acts->chat->isChecked()) {
      state.anchor.clear();
      state.peekAction.clear();
      hooks.openChatCompact(btn);
      return;
    }
    state.anchor = btn;
    state.peekAction = act;
    act->trigger();
    // exec() blocks until the dialog closes, so reaching here ends the peek; only the non-blocking
    // chat keeps its flag until Alt release.
    if (act != hooks.acts->chat) state.peekAction.clear();
  }

  // exec() inside the Enter left Qt's last mouse receiver stale for the whole peek, so every
  // move re-entered widgets; a tick later the hover record is current.
  void PopoverController::altPeekOpenSoon(QToolButton* btn, QAction* act) {
    QTimer::singleShot(0, hooks.window, [this, b = QPointer<QToolButton>(btn), a = QPointer<QAction>(act)] {
      if (b && a && support::altKeyHeld()) altPeekOpen(b, a);
    });
  }

  // A docked panel or a user-chosen float is never touched.
  void PopoverController::closeCompactChatFor(QWidget* opener) {
    if (!hooks.acts->chat || !hooks.acts->chat->isChecked() || !hooks.chatCompactShowing()) return;
    if (ChatDock* dock = hooks.chatDock(); opener && dock && dock->isAncestorOf(opener)) return;
    state.peekAction.clear();
    hooks.acts->chat->setChecked(false);
  }

  // Linger poll: close once the pointer is outside, unless a field or the composer holds typed
  // content.
  void PopoverController::startLingerPoll() {
    if (!state.lingerPoll) {
      state.lingerPoll = new QTimer(hooks.window);
      state.lingerPoll->setInterval(120);
      QObject::connect(state.lingerPoll, &QTimer::timeout, hooks.window, [this] {
        ChatDock* dock = hooks.chatDock();
        QWidget* surface = state.active
            ? static_cast<QWidget*>(state.active.data())
            : ((dock && dock->isFloating() && dock->isVisible()) ? dock : nullptr);
        if (!surface) { state.lingerPoll->stop(); return; }
        const QRect box = state.active ? popoverRectGlobal() : surface->frameGeometry();
        if (box.contains(QCursor::pos()) || support::pointerInPopupOf(surface)) return;
        if (hasTypedContentInside(surface)) return;
        if (surface == dock && dock->hasComposerText()) return;
        state.lingerPoll->stop();
        if (state.active) dismiss();
        else if (hooks.acts->chat && hooks.acts->chat->isChecked()) hooks.acts->chat->setChecked(false);
      });
    }
    state.lingerPoll->start();
  }

  void PopoverController::stopLingerPoll() { if (state.lingerPoll) state.lingerPoll->stop(); }

  QRect PopoverController::popoverRectGlobal() const {
    if (state.overlay)
      return QRect(state.overlay->mapToGlobal(QPoint(0, 0)), state.overlay->size());
    return state.active ? state.active->frameGeometry() : QRect();
  }

  bool PopoverController::handlePopoverPress(QWidget* target, const QPoint& globalPos,
                                      Qt::MouseButton button) {
    if (!state.active) return false;
    PopoverState::PressFacts f;
    // The popover lives inside this window, so this test tells inside from outside.
    f.insidePopover = popoverRectGlobal().contains(globalPos);
    if (target) {
      // A press in a nested dialog (a confirm, a native picker) is left alone.
      f.otherWindowOwns = target->window() != hooks.window;
    } else {
      // Polled press: any other visible top-level owns that click.
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top != hooks.window && top != state.active.data() && top->isVisible() &&
            top->frameGeometry().contains(globalPos))
          f.otherWindowOwns = true;
    }
    f.onLogo =
        hooks.logoButton() && (target ? target == hooks.logoButton()
                            : QRect(hooks.logoButton()->mapToGlobal(QPoint(0, 0)), hooks.logoButton()->size())
                                  .contains(globalPos));
    f.accentPopover = state.active->objectName() == QLatin1String("accentPopover");
    f.peekingAccent = state.peekAction.data() == hooks.acts->accent;
    // The press travels on, but must not re-open what it just dismissed — the popover is non-
    // modal, so it reaches the button.
    f.onPopoverIcon = target && (target == hooks.logoButton() || state.buttons.contains(target));

    const auto verdict = PopoverState::judgePress(f, button);
    if (verdict.clearPeek) state.peekAction.clear();
    // A click on another popover icon opens that icon's window once this loop unwinds (browser parity); on its
    // own icon, only side by side, it grows into the full window. The logo keeps its own click gestures.
    QAction* const next = target && target != hooks.logoButton() ? state.buttons.value(target, nullptr) : nullptr;
    const bool ownIcon = target == state.openAnchor;
    if (verdict.dismiss && button == Qt::LeftButton && next && (!ownIcon || support::multiWindow()))
      state.fullNextAction = next;
    if (verdict.dismiss) dismiss();
    if (verdict.armDismissClick) state.dismissClick = true;
    return verdict.consume;
  }
}  // namespace stencil::gui
