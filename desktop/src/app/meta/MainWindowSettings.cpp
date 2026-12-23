#include "MainWindow.hpp"
#include "ChatFullscreen.hpp"
#include "../../support/console/consolePace.hpp"
#include "ModalBackdrop.hpp"
#include "ChatSessionController.hpp"
#include "Notifications.hpp"
#include "PairController.hpp"
#include "PlanAwait.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QSpinBox>
#include "mainWindowShared.hpp"
#include "windowMotion.hpp"
#include "CanvasWidget.hpp"
#include "RemoteSyncController.hpp"
#include "SharedState.hpp"
#include "../theme/ownLook.hpp"
#include "SiblingWindows.hpp"
#include "StencilFileSync.hpp"
#include "SelectedLineBar.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/control/reveal/controlReveal.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QDialog>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QTimer>
#include <QLineEdit>
#include <QToolButton>

// Show/close, the theme toggle and applying the Settings dialog's result.

namespace stencil::gui {

  // A boot restore still decoding holds the window unseen until it lands, as the constructor's own
  // decode once held the first show; restoreSession then fades it in.
  void MainWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    if (!firstShow) return;
    firstShow = false;
    setWindowOpacity(0.0);
    projectHost.docSource.revealHeld = parts.persistence.sessionRestorePending();
    if (!projectHost.docSource.revealHeld) fadeInWindow(this);
  }

  // Closing is immediate on every path, no confirmation; autosave preserves the work.
  void MainWindow::closeEvent(QCloseEvent* event) {
    // Inside a nested loop or mid-plan the close is re-posted once the loops have unwound and the
    // lapsed awaits have answered, both queued ahead of it (PopoverController::unwindForClose).
    QWidget* modal = QApplication::activeModalWidget();
    bool ownModal = false;   // isAncestorOf stops at a window edge, and a dialog is its own window
    for (QWidget* p = modal ? modal->parentWidget() : nullptr; p && !ownModal; p = p->parentWidget())
      ownModal = p == this;
    if (parts.popover.holdsClose() || ownModal) {
      event->ignore();
      parts.popover.unwindForClose();
      if (auto* dlg = ownModal ? qobject_cast<QDialog*>(modal) : nullptr) dlg->reject();
      QTimer::singleShot(0, this, [self = QPointer<MainWindow>(this)] { if (self) self->close(); });
      return;
    }
    // A linked .stencil save still inside its debounce lands now; a layout push pending or in
    // flight holds the close until its PUT settles, as the baked result does below.
    projectHost.flows.flushPendingClear();   // a Clear still waiting on the bar's leave is the state to keep
    if (stencilSync && stencilSync->autosavePending()) stencilSync->flushAutosave();
    if (remoteSync && remoteSync->holdCloseForPush([self = QPointer<MainWindow>(this)] {
          if (self) self->close();
        })) {
      event->ignore();
      hide();
      return;
    }
    // The server's baked result lags the layout by its throttle; the window waits for the last one.
    if (remoteSync && remoteSync->holdCloseForResult([self = QPointer<MainWindow>(this)] {
          if (self) self->close();
        })) {
      event->ignore();
      hide();
      return;
    }
    // A pairing ends first, so the shared project the editor holds is saved locally below.
    if (pairing) pairing->leave();
    // The chat dock rides along but resets on boot (session-transient); incognito never writes
    // (persistSettings).
    if (narrow) narrow->settleWide();   // the dock layout is saved as the wide window lays it out
    settings.windowState = QString::fromLatin1(editor->saveState(TOOLBAR_LAYOUT_VERSION).toBase64());
    persistSettings();
    session.flushPending();
    fileStore::flushWrites();   // any debounced registry write still inside its window
    QMainWindow::closeEvent(event);
    SiblingWindows::noteClosed(this);
  }

  namespace {
    // The view toggles and the formula row take the settings under blockers, so nothing re-persists.
    void seedViewToggles(const WindowActions& acts, const ToolbarControls& tools, const Settings& s) {
      QSignalBlocker bp(acts.showPoints);
      QSignalBlocker bl(acts.showLines);
      QSignalBlocker bt(acts.tooltip);
      acts.showPoints->setChecked(s.showPoints);
      acts.showLines->setChecked(s.showLines);
      acts.tooltip->setChecked(s.tooltipEnabled);
      // The blocked actions never tell the toolbar's bound checkboxes, so they are set here too.
      for (auto [box, on] : {std::pair{tools.showPointsCheck, s.showPoints}, std::pair{tools.showLinesCheck, s.showLines}})
        if (box) { QSignalBlocker bb(box); box->setChecked(on); }
    }

    void seedFormulaRow(const WindowActions& acts, const ToolbarControls& tools, const Settings& s) {
      if (tools.allowFormulas) {
        QSignalBlocker ba(tools.allowFormulas);
        QSignalBlocker bx(tools.formulaX);
        QSignalBlocker by(tools.formulaY);
        tools.allowFormulas->setChecked(s.allowFormulas);
        tools.formulaX->setText(s.formulaX);
        tools.formulaY->setText(s.formulaY);
        revealControls(tools.formulaGroup, s.allowFormulas, true, tools.allowFormulas);
        tools.formulaError->setVisible(false);
        if (acts.allowFormulas) {
          QSignalBlocker baf(acts.allowFormulas);
          acts.allowFormulas->setChecked(s.allowFormulas);
        }
      }
    }

    // The style row's seeds, under signal blockers so seeding does not re-persist; the filter is applied once at
    // the end, and the chips are repainted by applyTheme(): `settings = s` already holds the new theme, and
    // painting now bakes it into the wipe's snapshot.
    void seedStyleControls(ToolbarControls& tools, const Settings& s) {
      tools.lineColorValue = QColor(s.defaultColor);
      tools.filterColorValue = QColor(s.filterColor);
      if (tools.lineThickness) {
        QSignalBlocker bt(tools.lineThickness);
        tools.lineThickness->setValue(qRound(s.defaultThickness));
      }
      if (tools.pointSize) {
        QSignalBlocker bm(tools.pointSize);
        tools.pointSize->setValue(qRound(s.defaultPointSize));
      }
      if (tools.lineStyle) {
        QSignalBlocker bs(tools.lineStyle);
        const int idx = tools.lineStyle->findData(s.defaultStyle);
        tools.lineStyle->setCurrentIndex(idx < 0 ? 0 : idx);
      }
      if (tools.imageFilter) {
        QSignalBlocker bf(tools.imageFilter);
        const int idx = tools.imageFilter->findData(s.imageFilter);
        tools.imageFilter->setCurrentIndex(idx < 0 ? 0 : idx);
      }
      if (tools.filterColorBtn) tools.filterColorBtn->setVisible(s.imageFilter == "custom");
    }
  }  // namespace


  void MainWindow::applySettings(const Settings& s, bool persist) {
    const support::LookScope worn(this);
    ownMovedLook(this, s, projectHost.incognito, persist);
    // A new line colour never recolours points that were following it (ToolbarBuilderStyle.cpp).
    if (s.defaultColor != settings.defaultColor && s.defaultPointColor.isEmpty() && settings.defaultPointColor.isEmpty()) {
      Settings pinned = s;
      pinned.defaultPointColor = settings.defaultColor;
      applySettings(pinned, persist);
      return;
    }
    // Re-probe the provider only when its config moved: the live-apply dialog routes every click here.
    const bool llmChanged = settings.llmProvider != s.llmProvider
        || settings.llmBaseUrl != s.llmBaseUrl || settings.llmModel != s.llmModel
        || settings.llmApiKey != s.llmApiKey || settings.llmServerUrl != s.llmServerUrl;
    // A theme the user chooses ends a skin's forced one; a motion switch the user moves ends its override.
    if (s.themeMode != settings.themeMode) support::clearForcedDark();
    const bool channelMoved = s.notifyChannel != settings.notifyChannel;
    const bool motionMoved = s.motionMode != settings.motionMode || s.drawingAnimations != settings.drawingAnimations;
    settings = s;
    parts.toolbarBuilder.arrangeSavedToolbar();   // only when the stored look moved
    support::setMotionSpeed(settings.motionSpeed = support::clampMotionSpeed(s.motionSpeed));
    support::setConsoleSpeed(settings.consoleSpeed = support::clampConsoleSpeed(s.consoleSpeed));
    if (stencil::net::pair::setNewGuestAccess(s.pairAccess))   // one choice for the process: every window's Pairing follows it
      for (MainWindow* each : SiblingWindows::windows()) if (each->pairing) emit each->pairing->changed();
    // Motion first: every animation asks these switches, the dialog's own closing flight included.
    support::setMotionMode(support::motionModeFromKey(s.motionMode));
    support::setDrawingStyle(support::drawingStyleFromKey(s.drawingAnimations));
    const bool collapse = support::multiWindow() && !s.multiWindow, spread = !support::multiWindow() && s.multiWindow;
    support::setMultiWindow(s.multiWindow);
    support::setHoverPreview(s.hoverPreview);
    if (collapse) parts.popover.collapseToOneWindow();
    if (spread) parts.popover.setWindowsSideBySide(true);
    if (motionMoved) support::clearMotionOverride();
    if (parts.fullscreen.state.chat) parts.fullscreen.state.chat->sync();   // the edges turned off: no lock, and an unpinned chat comes back to stay
    if (parts.fullscreen.state.active) parts.fullscreen.fsHoverTick();
    if (notify) {
      const NotifyChannel channel = notifyChannelFromKey(s.notifyChannel);
      notify->setChannel(channel);
      if (channelMoved && channel == NotifyChannel::SYSTEM && !notify->isSystemAvailable())
        notify->info(tr("System notifications are not available here — showing them in the app"));
    }
    canvas->setDefaults(s.defaultColor, s.defaultThickness, s.defaultPointSize,
                         s.defaultStyle, s.defaultPointColor);
    canvas->setHoldDrawDelay(s.holdDrawDelay);
    canvas->setHighlightColors(QColor(s.selGlowColor), QColor(s.hoverRingColor),
                                QColor(s.focusRingColor));
    selectedLineBar->setDefaultFillColor(QColor(s.defaultFillColor));
    seedViewToggles(acts, tools, s);
    parts.view.syncUnitControls();
    parts.view.applyUnitToPageCombo();  // page-format labels in the restored unit
    canvas->setShowPoints(s.showPoints);
    canvas->setShowLines(s.showLines);
    {
      QSignalBlocker b(units.pageSize);
      const int idx = units.pageSize->findData(s.pageSize);
      if (idx >= 0) units.pageSize->setCurrentIndex(idx);
    }
    if (units.customW) {
      parts.view.applyUnitToPageInputs();
      revealControls(units.customGroup, s.pageSize == "custom");
    }
    seedFormulaRow(acts, tools, s);
    seedStyleControls(tools, s);
    canvas->setImageFilter(s.imageFilter, tools.filterColorValue);
    if (chatDock && llmChanged) chatSession->refreshLlmStatus();  // re-describe + re-probe the AI provider
    parts.menuBuilder.placeMenuBar(persist);   // before the theme pass, whose macOS retint reads it
    applyTheme(/*keyed=*/true);
    if (persist) persistSettings();
  }

  void MainWindow::persistSettings() {
    SharedState::instance().saveSettings(settings, this, /*toDisk=*/!projectHost.incognito);
  }

}  // namespace stencil::gui
