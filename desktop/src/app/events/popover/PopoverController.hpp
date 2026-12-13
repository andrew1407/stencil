#pragma once
#include "PopoverState.hpp"

#include <functional>
#include <optional>
#include <QPoint>
#include <QRect>
#include <Qt>
#include <QWidget>

class QAction;
class QDialog;
class QEvent;
class QObject;
class QToolButton;
class MainWindowGuiTest;

namespace stencil::gui {

  class ChatDock;
  class PlanAwait;
  struct WindowActions;

  // The toolbar's compact popovers and dialog windows (browser popover.js): the icon gestures and
  // their event-filter stages, the Alt peek and its glide, the anchored exec, side-by-side windows.
  class PopoverController {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // the popovers' window: a press outside it is another window's
      WindowActions* acts = nullptr;
      std::function<ChatDock*()> chatDock;
      std::function<QToolButton*()> logoButton;
      std::function<void(QWidget* anchor)> openChatCompact;
      std::function<bool()> chatCompactShowing;
      std::function<QWidget*(QAction*)> buttonForAction;
      std::function<void(const QString& key)> commitAccent;
      std::function<bool()> altHeldForTest;
      std::function<void(QWidget* overlay)> holdLogoHover;   // the logo's hover lasts while its popover is up
    };
    explicit PopoverController(Hooks hooks) : hooks(std::move(hooks)) {}

    // The icons whose buttons get the gestures, and the deferred single click they share.
    void wireIcons(const QSet<QAction*>& dialogActions);
    const QSet<QAction*>& getDialogActions() const { return state.dialogActions; }
    void addButton(QToolButton* btn, QAction* act);
    QAction* actionOf(const QObject* button) const;
    // A dblclick / right-click open: sticky, so an Alt release keeps it.
    void openSticky(QToolButton* btn, QAction* act);
    bool consumeDismissClick();
    bool dismissClickArmed() const { return state.dismissClick; }

    bool isOpen() const { return !state.active.isNull(); }
    QDialog* openDialog() const;
    void dismiss();
    // `dlg` as the armed anchor's compact popover, else as a centred modal or a side-by-side window.
    int exec(QDialog& dlg, QAction* opener = nullptr);

    void armAnchor(QWidget* anchor) { state.anchor = anchor; }
    void clearAnchor() { state.anchor.clear(); }
    bool anchorArmed() const { return !state.anchor.isNull(); }
    QWidget* takeAnchor();

    // Where the next dialog grows from (an icon, else a rect) and where it lands at close.
    void setDialogOrigin(QWidget* anchor, const QRect& rect);
    void setDialogOriginRect(const QRect& rect) { state.dialogAnchorRect = rect; }
    bool hasDialogOrigin() const { return state.dialogAnchor || state.dialogAnchorRect.isValid(); }
    QWidget* getDialogAnchor() const;
    QRect getDialogAnchorRect() const { return state.dialogAnchorRect; }
    void setDialogCloseRect(std::function<QRect(bool)> rect) { state.dialogCloseRect = std::move(rect); }
    // An action's dialog grows out of its toolbar button, or out of the menu row it was picked from.
    void noteActionOrigin(QAction* act, QWidget* button);
    void noteMenuRow(QAction* act, const QRect& rowGlobal);
    void clearMenuRow();

    // An icon drag takes the gesture over: no deferred click, no peek release, the popover goes.
    void yieldToDrag(QToolButton* icon);
    // A selector's peek opened at `opener`: what it does not sit inside closes, an icon there peeks.
    void glideFrom(QWidget* opener);

    // The eventFilter stages (order: MainWindowEvents.cpp); an answer ends the chain.
    std::optional<bool> filterEscape(QObject* obj, QEvent* event);
    std::optional<bool> filterGestures(QObject* obj, QEvent* event);
    std::optional<bool> filterButton(QObject* obj, QEvent* event);

    // Browser popover.js altHover parity. Closes a compact chat the glide moved off first.
    void altPeekOpen(QToolButton* btn, QAction* act);
    // The same once Qt has dispatched the Enter that asked for it, and only while Alt is down.
    void altPeekOpenSoon(QToolButton* btn, QAction* act);
    // A peek opening elsewhere closes a compact chat, unless `opener` sits inside it.
    void closeCompactChatFor(QWidget* opener);
    void startLingerPoll();
    void stopLingerPoll();
    // The popover is this window's child, so its frameGeometry() is not a screen rect.
    QRect popoverRectGlobal() const;
    bool handlePopoverPress(QWidget* target, const QPoint& globalPos,
                            Qt::MouseButton button);

    // Side by side (support::multiWindow, browser modal/shell.js): `dlg` as a non-modal window beside
    // the others while its caller waits; a second open of its kind closes the one up instead.
    int runSideBySide(QDialog& dlg);
    // One window at a time: `dlg` modal (window-modal when it plays video), in the same loop, so a
    // later switch to side by side can re-show it non-modal (exec's own loop ends on any hide).
    int runModal(QDialog& dlg);
    // Every open window re-shown under the mode's modality; on, the backdrops fade away.
    void setWindowsSideBySide(bool on);
    // A popover gesture re-shapes the side-by-side window of `dlg`'s kind: that window closes.
    void closeSideBySideKind(const QDialog& dlg);
    // Once a popover's loop has unwound: the Alt glide's next peek, or the icon's full window.
    void openAfterPopover();
    // `dlg` hidden and re-shown where it stood, under `modality` (Qt takes one only across a show).
    void remodal(QDialog* dlg, Qt::WindowModality modality);
    // Multiple windows switched off: the focused side-by-side window stays (the settings dialog
    // whose box was unticked), else the newest; the rest close, a popover too (browser registry.js).
    void collapseToOneWindow();
    // Any side-by-side window still on screen.
    bool anyWindowUp() const;
    void rejectWindows();

    // A close inside a nested loop or mid-plan waits: every loop ends and every await lapses first.
    bool holdsClose() const { return !state.loops.isEmpty() || !state.awaits.isEmpty(); }
    void unwindForClose();
    void trackAwait(PlanAwait* await) { state.awaits.append(await); }
    void untrackAwait(PlanAwait* await) { state.awaits.removeAll(await); }

   private:
    friend class ::MainWindowGuiTest;
    int holdOpen(QDialog& dlg);
    int execAnchored(QDialog& dlg, QWidget* anchor);
    // filterGestures' stages: an Alt press opening an export popup or the popover under the pointer (true when
    // one opened), and the Alt release ending the peek. The pointer on the box, or on a list its selector opened.
    bool openExportPeek();
    bool altPeekUnderPointer();
    void endAltPeek();
    bool pointerOnPopover() const;
    QWidget* mountAnchored(QDialog& dlg, QWidget* anchor, const QSize& want);   // execAnchored's overlay, shown
    void glideTick(QWidget* anchor);   // Alt held over another popover icon swaps to it
    int unmountAnchored(QDialog* dlg, QWidget* overlay);   // the dialog's result, the overlay gone
    Hooks hooks;
    PopoverState state;
  };

}  // namespace stencil::gui
