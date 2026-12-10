// Running a dialog as an anchored popover rather than a window: the reveal, the chord forwarding
// while its own event loop runs, the close flight back to whatever opened it, and the dismissal.
#include "PopoverController.hpp"
#include "WindowActions.hpp"
#include "popoverFlight.hpp"
#include "popoverHalo.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"   // the canvas scatters when cleared
#include "mainWindowShellParts.hpp"
#include "popover.hpp"
#include "comboAltPeek.hpp"   // a selector list the popover opened is still the popover
#include "hoverResync.hpp"
#include "modalReveal.hpp"
#include "imageAnchor.hpp"   // toolbarAway

#include <QEasingCurve>
#include <QGuiApplication>
#include <QScreen>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QPixmap>
#include <QPointer>
#include <QPalette>
#include <QLabel>
#include <QAction>
#include <QApplication>
#include <QTimer>
#include <QToolButton>
#include <functional>

namespace stencil::gui {

  int PopoverController::exec(QDialog& dlg, QAction* opener) {
    if (support::multiWindow() && !state.anchor) return runSideBySide(dlg);
    const QList<QPointer<QShortcut>> chords = wireWindowSwitching(dlg, state.dialogActions, opener);
    // A dialog kept for another run (the console) carries none of this one's.
    const QScopeGuard drop([&chords] { for (const QPointer<QShortcut>& sc : chords) delete sc; });
    // Park the originals while the dialog owns those chords.
    QList<QPair<QAction*, Qt::ShortcutContext>> parked;
    for (QAction* a : state.dialogActions) {
      if (!a || a->shortcut().isEmpty()) continue;
      parked.append({a, a->shortcutContext()});
      a->setShortcutContext(Qt::WidgetShortcut);
    }
    const QScopeGuard restore([&] {
      for (const auto& [a, ctx] : parked) a->setShortcutContext(ctx);
    });
    QWidget* anchor = state.anchor.data();
    state.anchor.clear();
    // Claimed either way: a popover flies itself back into the icon it grew out of.
    std::function<QRect(bool)> closeRectFor;
    closeRectFor.swap(state.dialogCloseRect);
    if (!anchor) {
      support::revealDialog(dlg, state.dialogAnchor.data(), state.dialogAnchorRect, QRect(),
                            std::move(closeRectFor));
      return runModal(dlg);
    }
    if (support::multiWindow()) closeSideBySideKind(dlg);
    return execAnchored(dlg, anchor);
  }

  int PopoverController::execAnchored(QDialog& dlg, QWidget* anchor) {
    // A CHILD WIDGET, never its own window: a small frameless top-level does not animate on macOS.
    // This branch flies itself — opt out of the app-wide DialogRevealFilter or its flight piles on.
    dlg.setProperty(support::NO_DIALOG_REVEAL_PROPERTY, true);
    const QRect anchorGlobal(anchor->mapToGlobal(QPoint(0, 0)), anchor->size());
    const QScreen* screenOf = QGuiApplication::screenAt(anchorGlobal.center());
    if (!screenOf) screenOf = hooks.window->screen();
    const QRect seen = support::visiblePart(QRect(hooks.window->mapToGlobal(QPoint(0, 0)), hooks.window->size()),
                                            screenOf ? screenOf->availableGeometry() : QRect());
    // Never wider than the part of the window on screen, less its margins (support::popoverRect clamps the place).
    const QSize cap(qMin(420, qMax(200, seen.width() - 16)), qMin(560, int(seen.height() * 0.78)));
    dlg.setMinimumSize(0, 0);
    dlg.setMaximumSize(cap);
    const bool shell = dlg.findChild<QWidget*>(QStringLiteral("modalShell")) != nullptr;
    const QSize want(shell ? cap.width() : qMin(dlg.sizeHint().width(), cap.width()),
                     qMin(dlg.sizeHint().height(), cap.height()));

    auto* overlay = new QWidget(hooks.window);
    overlay->setObjectName(QStringLiteral("popoverOverlay"));   // themed + found by tests
    // The popover extends the logo's hover (browser: the menu lives inside .app-logo-wrap).
    if (anchor == hooks.logoButton()) hooks.holdLogoHover(overlay);
    overlay->setAutoFillBackground(true);
    dlg.setParent(overlay);
    dlg.setWindowFlags(Qt::Widget);   // a plain child now: no frame, no title, no window
    dlg.setGeometry(QRect(QPoint(0, 0), want));
    dlg.show();

    // WINDOW coordinates, kept inside the part of the window its screen shows.
    const QRect box(hooks.window->mapFromGlobal(support::popoverRect(anchorGlobal, want, seen)
                                      .topLeft()),
                    want);
    const QRect fromBox(hooks.window->mapFromGlobal(anchorGlobal.topLeft()), anchorGlobal.size());
    // Final geometry first — grab() below needs the landed size.
    overlay->setGeometry(box);
    overlay->raise();
    overlay->show();
    dlg.setFocus(Qt::PopupFocusReason);   // Escape and typing go to the popover
    // Falls back to a plain grow+fade when the flight declines.
    if (!support::motionReduced()) {
      const QPixmap shot = overlay->grab();
      gui::DisintegrateOverlay* dust =
          shot.isNull() ? nullptr
                        : gui::DisintegrateOverlay::overSurface(
                              shot, box, hooks.window, fromBox.center(), /*gather=*/true,
                              POPOVER_OPEN_MS, overlay->palette().color(QPalette::WindowText),
                              support::DIALOG_DUST_MAX_CELLS);
      QGraphicsOpacityEffect* fx = gui::veilBehindDust(overlay);
      if (dust) {
        auto* fade = new QPropertyAnimation(fx, "opacity", overlay);
        fade->setDuration(support::motionMs(POPOVER_OPEN_MS));
        fade->setKeyValueAt(0.0, 0.0);
        fade->setKeyValueAt(0.55, 0.0);
        fade->setKeyValueAt(1.0, 1.0);
        fade->start(QAbstractAnimation::DeleteWhenStopped);
      } else {
        popoverEntrance(hooks.window, overlay, fx, shot, fromBox, box, popoverFlightMs(dlg, true));
      }
    }
    installPopoverHalo(overlay);
    state.active = &dlg;
    state.openAnchor = anchor;
    state.overlay = overlay;
    // Alt-GLIDE: the modal loop blocks Enter/hover events, so a poll watches the cursor.
    QTimer glide;
    glide.setInterval(80);
    QObject::connect(&glide, &QTimer::timeout, hooks.window, [this, anchor] {
      if (!state.active) return;
      // altHeldForTest: the offscreen GUI test's stand-in for a held Alt (QTest never sets platform modifier state).
      if (!support::altKeyHeld() && !hooks.altHeldForTest())
        return;
      if (support::pointerInPopupOf(state.overlay)) return;   // in a list one of its selectors opened
      const bool onBox = popoverRectGlobal().contains(QCursor::pos());
      for (auto it = state.buttons.cbegin(); it != state.buttons.cend(); ++it) {
        auto* b = static_cast<QToolButton*>(it.key());
        if (b == anchor || !b->isVisible() || !it.value()->isEnabled()) continue;
        // The cursor-rect half is blind to what COVERS the icon; underMouse() sees the overlay, so only the fallback is guarded.
        const bool hovering = b->underMouse() ||
                              (!onBox && b->rect().contains(b->mapFromGlobal(QCursor::pos())));
        if (!hovering) continue;
        state.peekNextButton = b;
        state.peekNextAction = it.value();
        dismiss();
        break;
      }
    });
    glide.start();
    // A nested loop, not exec(): the caller still blocks and reads a DialogCode, but there is no modal window at all.
    QPointer<QDialog> alive(&dlg);
    QPointer<QWidget> overlayAlive(overlay);
    // Home is read at the close: the icon's row may have folded away since (fullscreen's strip hiding),
    // and the popover then rises through the top edge over it, never to the icon's stale spot.
    QPointer<QWidget> anchorAlive(anchor);
    const auto homeBox = [this, anchorAlive, fromBox] {
      if (!anchorAlive) return fromBox;
      const QRect now(anchorAlive->mapTo(hooks.window, QPoint(0, 0)), anchorAlive->size());
      return toolbarAway(anchorAlive) ? QRect(fromBox.center().x() - 4, 0, 8, 2) : now;   // its x as it opened
    };
    QEventLoop loop;
    const PopoverState::LoopScope loopScope(state, loop);
    bool ended = false, closing = false;
    const auto end = [&ended, &loop] { ended = true; loop.quit(); };
    // ONE close path for every ending: freeze the picture into the overlay, then collapse it back into the icon.
    QObject::connect(&dlg, &QDialog::finished, &loop, [&] {
      if (closing) return;   // a second reject during the collapse is a no-op
      closing = true;
      if (!overlayAlive || support::motionReduced()) return end();
      const QPixmap shot = alive ? alive->grab() : QPixmap();
      if (alive) {
        auto* frozen = new QLabel(overlayAlive);
        frozen->setPixmap(shot);
        frozen->setGeometry(alive->geometry());
        frozen->show();
      }
      if (!shot.isNull() && gui::DisintegrateOverlay::overSurface(
                                shot, overlayAlive->geometry(), hooks.window, homeBox().center(),
                                /*gather=*/false, POPOVER_CLOSE_MS,
                                overlayAlive->palette().color(QPalette::WindowText),
                                support::DIALOG_DUST_MAX_CELLS)) {
        overlayAlive->hide();
        return end();
      }
      // The flight's ghost belongs to the window and can land after this frame has returned.
      popoverExit(hooks.window, overlayAlive, shot, homeBox(), popoverFlightMs(dlg, false),
                  [loopAlive = QPointer<QEventLoop>(&loop), end] { if (loopAlive) end(); });
    });
    QObject::connect(&dlg, &QObject::destroyed, &loop, end);
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, &loop, end);
    if (!ended) loop.exec();
    glide.stop();
    state.active.clear();
    state.openAnchor.clear();
    state.overlay.clear();
    const int result = alive ? alive->result() : int(QDialog::Rejected);
    // The dialog is a stack object — never leave it parented to the overlay about to be deleted.
    if (alive) {
      alive->hide();
      alive->setParent(nullptr);
    }
    if (overlayAlive) {
      overlayAlive->hide();   // off the hit test now, not when the deferred delete runs
      overlayAlive->deleteLater();
    }
    support::resyncHover(hooks.window);
    openAfterPopover();
    return result;
  }

  // exec() centred, or as a compact popover when a gesture armed state.anchor. Fade out before
  // reject (the ghost shows only after unmap); state.active drops first (re-entrancy).
  void PopoverController::dismiss() {
    if (!state.active) return;
    // The linger poll would otherwise spend the closing animation watching the floating chat dock.
    stopLingerPoll();
    // reject() is the whole dismissal; execMaybePopover's finished() handler owns the collapse.
    state.active->reject();
  }

}  // namespace stencil::gui
