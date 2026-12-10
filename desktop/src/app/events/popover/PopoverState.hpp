#pragma once
#include <QEventLoop>
#include <QHash>
#include <QList>
#include <functional>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QtGlobal>

class QAction;
class QDialog;
class QMenu;
class QObject;
class QTimer;
class QToolButton;
class QWidget;

namespace stencil::gui {

  class PlanAwait;

  // Modal popovers (support/tip/popover.hpp): dblclick / right-click opens the dialog as a compact
  // popover; a plain click is deferred one double-click interval so exec() cannot swallow it.
  class PopoverState {
   public:
    QSet<QAction*> dialogActions;         // the actions whose buttons get the gestures
    QHash<QObject*, QAction*> buttons;    // button → its action, for the event filter
    QTimer* clickTimer = nullptr;         // the deferred single click (one at a time)
    QPointer<QWidget> anchor;             // set right before trigger → popover shape
    // The rect revealDialog animates from; dialogAnchorRect is the menu row's global rect for when
    // the icon is hidden.
    QPointer<QWidget> dialogAnchor;
    QRect dialogAnchorRect;
    // Where the NEXT dialog lands, asked at close time with its outcome; taken by execMaybePopover.
    std::function<QRect(bool)> dialogCloseRect;
    // Recorded on QMenu::hovered — Qt hides the menu before emitting triggered().
    QPointer<QAction> menuRowAction;
    QRect menuRowRect;
    QPointer<QAction> pendingAction;      // the action a deferred click will trigger
    // A double-click's popover, opened on that press's release (the browser's dblclick follows the
    // second mouseup), so a drag starting from the press can still take the gesture over.
    QPointer<QAction> dblClickAction;
    QPointer<QDialog> active;             // the popover being exec'd (outside-click close)
    QPointer<QWidget> openAnchor;   // the icon `active` grew out of
    // One Alt press propagates up the parents and meets the app-wide filter at every step: act once.
    const void* altPress = nullptr;
    quint64 altPressAt = 0;
    QPointer<QWidget> overlay;            // the in-window box hosting it
    // A double-click already acted: swallow its trailing release, or it toggles a non-modal target
    // straight back off.
    bool swallowRelease = false;
    // A dismissing press must not re-open through the icon it landed on.
    bool dismissClick = false;
    // Releasing Alt closes exactly this; a dblclick / right-click open clears it and stays sticky.
    QPointer<QAction> peekAction;
    // The export-options popups are plain QMenus, kept apart from the popover machinery;
    // KeyRelease(Alt) closes unless the cursor moved inside.
    QPointer<QMenu> peekExportMenu;
    // Alt-glide: execMaybePopover rejects the current dialog and opens this one's peek next (the
    // modal loop blocks hover events).
    QPointer<QAction> peekNextAction;
    QPointer<QToolButton> peekNextButton;
    // Side by side: a click on the open popover's own icon opens its full window once the popover is down.
    QPointer<QAction> fullNextAction;
    // The side-by-side windows (support::multiWindow), oldest first; each caller waits in a nested loop.
    QList<QPointer<QDialog>> windows;
    QTimer* lingerPoll = nullptr;
    // Every nested loop the window is suspended in (the popover's modal exec): a close ends them
    // first, since a window deleted inside one takes the stack dialog it waits on.
    QList<QPointer<QEventLoop>> loops;
    // Every plan or script await in flight (PlanAwait): a close lapses each, so its run answers first.
    QList<PlanAwait*> awaits;
    class LoopScope {
     public:
      LoopScope(PopoverState& host, QEventLoop& loop) : loops(host.loops), loop(&loop) {
        loops.append(this->loop);
      }
      ~LoopScope() { loops.removeAll(loop); }
      LoopScope(const LoopScope&) = delete;
      LoopScope& operator=(const LoopScope&) = delete;

     private:
      QList<QPointer<QEventLoop>>& loops;
      QPointer<QEventLoop> loop;
    };

    // `consume` stops the press; `dismiss` closes the popover; `armDismissClick` keeps the icon
    // from re-opening what it just closed.
    struct Press {
      bool consume = false;
      bool dismiss = false;
      bool armDismissClick = false;
      bool clearPeek = false;
    };
    struct PressFacts {
      bool insidePopover = false;    // the point is within the popover's on-screen rect
      bool otherWindowOwns = false;  // a nested dialog / menu owns that point
      bool onLogo = false;           // …and the accent popover is the one that is open
      bool accentPopover = false;
      bool peekingAccent = false;    // the accent popover is an unengaged Alt peek
      bool onPopoverIcon = false;    // the press landed on the logo or a popover button
    };
    // The logo's own accent popover (browser accentMenu.js): a right press promotes a peek to sticky
    // and closes a sticky one, a left press mid-peek is a no-op, a left on sticky cycles under the list.
    static Press judgePress(const PressFacts& f, Qt::MouseButton button) {
      if (f.insidePopover || f.otherWindowOwns) return {};
      if (f.onLogo && f.accentPopover) {
        if (button == Qt::RightButton) return f.peekingAccent ? Press{true, false, false, true} : Press{true, true, true, false};
        if (button == Qt::LeftButton) return {f.peekingAccent, false, false, false};
      }
      // Only a left press becomes a click that could re-open; any other would leave the swallow
      // armed for the next real click on that icon (a logo click that then cycled nothing).
      return {false, true, f.onPopoverIcon && button == Qt::LeftButton, false};
    }
  };

}  // namespace stencil::gui
