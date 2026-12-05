// eventFilter chain, the popover gestures. Order and verdicts: MainWindowEvents.cpp.
#include "PopoverController.hpp"
#include "WindowActions.hpp"
#include "popupGuards.hpp"
#include "comboAltPeek.hpp"   // a selector list the popover opened is still the popover
#include "ChatDock.hpp"
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDialog>
#include <QKeyEvent>
#include <QMainWindow>
#include <QPushButton>
#include <QToolButton>
#include <QWindow>

namespace stencil::gui {

  namespace {
    // Spin boxes and editable combos are their line edit's FOCUS PROXY, so the container reports.
    bool typingFocus() {
      QWidget* f = QApplication::focusWidget();
      if (!f) return false;
      if (qobject_cast<QLineEdit*>(f) || qobject_cast<QTextEdit*>(f) ||
          qobject_cast<QPlainTextEdit*>(f) || qobject_cast<QAbstractSpinBox*>(f))
        return true;
      auto* combo = qobject_cast<QComboBox*>(f);
      return combo && combo->isEditable();
    }
    // The accent popover's colour row under the pointer now — geometry, not a hover record the
    // preview's theme swap can leave stale.
    QPushButton* accentRowAt(QDialog* box, const QPoint& at) {
      if (!box || box->objectName() != QLatin1String("accentPopover")) return nullptr;
      for (QPushButton* row : box->findChildren<QPushButton*>())
        if (row->isVisible() && !row->property("accentKey").toString().isEmpty() &&
            QRect(row->mapToGlobal(QPoint(0, 0)), row->size()).contains(at))
          return row;
      return nullptr;
    }
    // `top`'s window is `win`, or one it owns or is transient for (the popover, a floating dock).
    bool ownedBy(const QWidget* top, const QWidget* win) {
      const QWindow* wh = win->windowHandle();
      for (const QWidget* t = top ? top->window() : nullptr; t; t = t->parentWidget() ? t->parentWidget()->window() : nullptr)
        if (t == win || (wh && t->windowHandle() && t->windowHandle()->transientParent() == wh)) return true;
      return false;
    }
    // Every window filters app-wide: an Alt press belongs to the window holding the keyboard.
    bool altIsFor(QObject* obj, const QWidget* win) {
      auto* widget = qobject_cast<QWidget*>(obj);
      return ownedBy(widget ? widget : QApplication::activeWindow(), win);
    }
    // Another editor window stacked over `win` at the pointer, hiding the icons geometry alone would find there.
    bool coveredByAnotherEditor(const QWidget* win) {
      const QWidget* t = QApplication::topLevelAt(QCursor::pos());
      while (t && t->parentWidget()) t = t->parentWidget()->window();
      return t && t != win && qobject_cast<const QMainWindow*>(t);
    }
  }  // namespace

  std::optional<bool> PopoverController::filterGestures(QObject* obj, QEvent* event) {
    // The pointer on the open popover's box, or on a list one of its selectors opened.
    const auto pointerOnPopover = [this] {
      return popoverRectGlobal().contains(QCursor::pos()) || support::pointerInPopupOf(state.overlay);
    };
    // A press back on this window dismisses the popover (its exec() is modal, so the press would be discarded);
    // a press in a NESTED dialog belongs to another window and is left alone.
    if (state.active && event->type() == QEvent::MouseButtonPress) {
      if (auto* widget = qobject_cast<QWidget*>(obj)) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (handlePopoverPress(widget, me->globalPosition().toPoint(), me->button()))
          return true;   // a consumed logo gesture goes no further
      }
    }
    if (hooks.chatCompactShowing() && event->type() == QEvent::MouseButtonPress) {
      auto* widget = qobject_cast<QWidget*>(obj);
      // The chat icon keeps its own gestures — dismissing on ITS press would turn the toggle into a reopen.
      const bool onChatBtn = widget && state.buttons.value(widget, nullptr) == hooks.acts->chat;
      if (widget && widget->window() == hooks.window && !onChatBtn && hooks.acts->chat) hooks.acts->chat->setChecked(false);
    }
    // The RELEASE is swallowed and replaced with a deferred trigger (exec() would block before a dblclick arrived).
    // Skipped while a QMenu popup is open: it owns Alt itself, and the cursor check would open a popover on top of it.
    const bool aMenuPopupIsOpen = qobject_cast<QMenu*>(QApplication::activePopupWidget()) != nullptr;
    if (!aMenuPopupIsOpen && event->type() == QEvent::KeyPress &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt &&
        !static_cast<QKeyEvent*>(event)->isAutoRepeat() && !typingFocus() && altIsFor(obj, hooks.window) &&
        !(state.altPress == event && state.altPressAt == static_cast<QKeyEvent*>(event)->timestamp())) {
      state.altPress = event;
      state.altPressAt = static_cast<QKeyEvent*>(event)->timestamp();
      // Export-options popups (browser export/optionsMenu.js altHover) are plain QMenus, so there is no exec()/pop.active
      // to fold them into. Checked FIRST and exclusive per keypress: one Alt hover opens at most one thing.
      bool spent = false;   // this press opened something
      if (!state.active && !state.peekExportMenu) {
        auto tryOpen = [this](QAction* act, QMenu* menu) {
          if (!act || !menu || !act->isEnabled()) return false;
          QWidget* btn = hooks.buttonForAction(act);
          if (!btn || !btn->isVisible()) return false;
          if (!(btn->underMouse() || (!coveredByAnotherEditor(hooks.window) && btn->rect().contains(btn->mapFromGlobal(QCursor::pos())))))
            return false;
          state.peekExportMenu = menu;
          menu->popup(btn->mapToGlobal(QPoint(0, btn->height())));
          return true;
        };
        spent =
            tryOpen(hooks.acts->copyImage, hooks.acts->copyImageOptionsMenu) || tryOpen(hooks.acts->saveImage, hooks.acts->saveImageOptionsMenu);
      }
      // Resting ON an open popover is not resting on the icons its box covers (same guard as the glide poll).
      const bool onOpenBox = state.active && pointerOnPopover();
      if (!spent) {
        for (auto it = state.buttons.cbegin(); it != state.buttons.cend(); ++it) {
          auto* btn = static_cast<QToolButton*>(it.key());
          if (!it.value()->isEnabled()) continue;   // a disabled icon opens nothing
          // underMouse() is what the offscreen GUI test can mock, but it is blind to an icon the open box COVERS — hence onOpenBox.
          if (btn->isVisible() && (btn->underMouse() ||
                                   (!onOpenBox && !coveredByAnotherEditor(hooks.window) &&
                                    btn->rect().contains(btn->mapFromGlobal(QCursor::pos()))))) {
            if (state.active && btn == state.openAnchor) break;
            if (state.active) {
              // A popover already shows: the reject unwinds exec(), and execMaybePopover opens the next.
              state.peekNextButton = btn;
              state.peekNextAction = it.value();
              dismiss();
            } else {
              altPeekOpen(btn, it.value());
            }
            spent = true;
            break;
          }
        }
      }
      // Spent: the peek's exec() spans the Alt RELEASE, which clears altPress, so the press
      // climbing on to the next parent would read as a fresh one and reopen what just closed.
      if (spent) {
        event->accept();
        return true;
      }
    }
    // Releasing Alt ends the peek; an ENGAGED peek (cursor inside, or typed content) LINGERS via startLingerPoll.
    if (event->type() == QEvent::KeyRelease &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt &&
        !static_cast<QKeyEvent*>(event)->isAutoRepeat()) {
      state.altPress = nullptr;
      if (QAction* act = state.peekAction.data()) {
        state.peekAction.clear();
        // A colour peek released on a row picks it and lingers: the pointer is still inside.
        if (QPushButton* row = act == hooks.acts->accent ? accentRowAt(state.active, QCursor::pos()) : nullptr) {
          hooks.commitAccent(row->property("accentKey").toString());
          startLingerPoll();
        } else if (state.active) {
          if (pointerOnPopover() || hasTypedContentInside(state.active))
            startLingerPoll();
          else
            dismiss();
        } else if (act == hooks.acts->chat && hooks.acts->chat->isChecked()) {
          const bool engaged = hooks.chatDock() && hooks.chatDock()->isFloating() &&
              (hooks.chatDock()->frameGeometry().contains(QCursor::pos()) || hooks.chatDock()->hasComposerText());
          if (engaged) startLingerPoll();
          else hooks.acts->chat->setChecked(false);
        }
      }
      // Same rule for an export-options popup: a plain QMenu closes itself on any outside click, so no lingerPoll.
      if (QMenu* menu = state.peekExportMenu.data()) {
        state.peekExportMenu.clear();
        if (!menu->geometry().contains(QCursor::pos())) menu->close();
      }
    }
    // Losing the keyboard (Cmd-Tab eats a peek's Alt keyup) also ends the popover — except a NESTED dialog or a list
    // of its own selector took the focus for us (some platforms activate a popup), or the user has typed into the form.
    if (event->type() == QEvent::WindowDeactivate && state.active && obj == hooks.window &&
        !support::popupOf(state.overlay)) {
      bool nested = false;   // a dialog the popover opened took the focus for us
      for (QWidget* widget : QApplication::topLevelWidgets())
        if (widget != hooks.window && widget->isVisible() && widget->isWindow() && qobject_cast<QDialog*>(widget)) {
          nested = true;
          break;
        }
      if (!nested && !hasTypedContentInside(state.active)) {
        state.peekAction.clear();
        dismiss();
      }
    }
    return {};   // nothing here answered — the chain goes on
  }

}  // namespace stencil::gui
