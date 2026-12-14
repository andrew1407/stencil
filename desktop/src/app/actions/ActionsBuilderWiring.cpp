// MainWindow's action wiring. Part of the buildActions() phase chain.
#include "MainWindow.hpp"
#include "ActionsBuilder.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "QuarterTurnOverlay.hpp"
#include "../../support/modal/modalChrome.hpp"   // confirmModal — the browser-styled question
#include "tipContent.hpp"
#include "zoomKeys.hpp"
#include "keySeq.hpp"
#include "HotkeyTable.hpp"

#include <QPointer>
#include <QScrollArea>

namespace stencil::gui {

  void ActionsBuilder::wireActionHandlers() {
    // Incognito is togglable only before an image is loaded (browser behaviour).
    hooks.acts->incognito->setCheckable(true);
    // setActionTip(), not setToolTip(): a plain set drops the ⌥I newAction() put on it.
    hooks.setActionTip(hooks.acts->incognito, "Incognito — edit without saving");
    // The greyed-out reason as the amber reason line (browser: data-disabled-reason).
    setTipReason(hooks.acts->incognito, "Choose incognito before adding an image");

    // A toggle: the button shows the accent "active" fill while fullscreen is on.
    hooks.acts->fullscreen->setCheckable(true);
    hooks.acts->showPoints->setCheckable(true);
    hooks.acts->showLines->setCheckable(true);
    hooks.acts->panel->setCheckable(true);
    hooks.acts->panel->setChecked(true);
    hooks.acts->toolbars->setCheckable(true);
    hooks.acts->toolbars->setChecked(true);
    wireImageActions();
    wireEditActions();
    wireWindowActions();
  }

  void ActionsBuilder::wireImageActions() {
    QObject::connect(hooks.acts->open, &QAction::triggered, &w, [this] { hooks.parts->sourceOpener.openImage(); });
    QObject::connect(hooks.acts->openAnother, &QAction::triggered, &w, [this] { hooks.parts->sourceOpener.openImage(); });
    QObject::connect(hooks.acts->crop, &QAction::triggered, &w, [this] { hooks.openCropDialog(); });
    auto rotate = [this](bool clockwise) {
      if (!hooks.canvas()->hasImage()) {
        hooks.notify()->error("Open an image first");
        return;
      }
      QWidget* vp = hooks.scroll()->viewport();
      const QRect from = QuarterTurnOverlay::boxIn(hooks.canvas(), vp);
      // The centred point turns with the picture (core::rotateLinePointsQuarter), so the zoom survives it.
      EditorView::ViewAnchor a = hooks.parts->view.viewAnchor();
      const double ow = hooks.canvas()->imageWidth(), oh = hooks.canvas()->imageHeight();
      const double ax = a.x;
      a.x = clockwise ? oh - a.y : a.y;
      a.y = clockwise ? ax : ow - ax;
      hooks.canvas()->rotateImage(clockwise);
      hooks.parts->view.restoreAnchor(a);
      hooks.refreshActions();
      QuarterTurnOverlay::play(hooks.canvas(), vp, from, clockwise ? 1 : -1);
    };
    // Alt+R fires before keyPressEvent: with a line selected it arms the line-rotate chord instead of rotating the image.
    QObject::connect(hooks.acts->rotateLeft, &QAction::triggered, &w, [this, rotate] {
      if (hooks.canvas() && hooks.canvas()->selectionCount() >= 1) { hooks.held->r = true; return; }
      rotate(false);
    });
    QObject::connect(hooks.acts->rotateRight, &QAction::triggered, &w, [rotate] { rotate(true); });
    QObject::connect(hooks.acts->flipImage, &QAction::triggered, &w, [this] {
      if (!hooks.canvas()->hasImage()) {
        hooks.notify()->error("Open an image first");
        return;
      }
      QWidget* vp = hooks.scroll()->viewport();
      const QRect from = QuarterTurnOverlay::boxIn(hooks.canvas(), vp);
      EditorView::ViewAnchor a = hooks.parts->view.viewAnchor();
      a.x = hooks.canvas()->imageWidth() - a.x;
      hooks.canvas()->flipImage();
      hooks.parts->view.restoreAnchor(a);
      hooks.refreshActions();
      QuarterTurnOverlay::play(hooks.canvas(), vp, from, 0);
    });
    // One step along none → bw → sepia → invert → contour → custom, wrapping (dir -1 = back; browser
    // hotkeyActions.js stepFilter). A tint is chosen ahead too.
    const auto stepFilter = [this](int dir) {
      static const QStringList order{"none",   "bw",      "sepia",
                                     "invert", "contour", "custom"};
      const int cur = order.indexOf(hooks.settings->imageFilter);
      hooks.applyImageFilter(order[(cur + dir + order.size()) % order.size()], true);
    };
    QObject::connect(hooks.acts->cycleFilter, &QAction::triggered, &w, [stepFilter] { stepFilter(1); });
    QObject::connect(hooks.acts->cycleFilterPrev, &QAction::triggered, &w, [stepFilter] { stepFilter(-1); });
    QObject::connect(hooks.acts->cycleCompare, &QAction::triggered, &w, [this] {
      if (!hooks.canvas()->hasImage()) return;
      static const QStringList order{"none", "original", "vertical", "horizontal"};
      const int cur = order.indexOf(hooks.canvas()->getCompareMode());
      hooks.parts->styleControls.setCompareModeUi(order[(cur + 1) % order.size()]);
    });
  }

  // The zoom keys press and hold as the − / + buttons do; the View menu's items and the actions' own
  // shortcuts (a text box keeps the keys) are one click step each.
  void ActionsBuilder::wireZoomKeys() {
    ZoomKeys::Hooks keyHooks;
    keyHooks.window = [this]() -> QWidget* { return &w; };
    keyHooks.enabled = [this] { return hooks.acts->zoomIn->isEnabled(); };
    keyHooks.bigYields = [this] { return hooks.canvas()->selectionCount() >= 1 && !hooks.canvas()->compareReadOnly(); };
    keyHooks.bound = [this](const QString& id) {
      return QKeySequence(platformizeSeq(qtKeySeq(hooks.keys->value(id, hooks.keys->defaults.value(id)))));
    };
    auto* keys = new ZoomKeys(&w, hooks.parts->view.zoomView(), std::move(keyHooks));
    for (QAction* a : {hooks.acts->zoomIn, hooks.acts->zoomOut}) a->setAutoRepeat(false);
    QObject::connect(hooks.acts->zoomIn, &QAction::triggered, keys, [keys] { keys->tap(+1); });
    QObject::connect(hooks.acts->zoomOut, &QAction::triggered, keys, [keys] { keys->tap(-1); });
  }

  void ActionsBuilder::wireEditActions() {
    QObject::connect(hooks.acts->startDraw, &QAction::triggered, hooks.canvas(),
                     &CanvasWidget::startDrawingMode);
    QObject::connect(hooks.acts->stopDraw, &QAction::triggered, hooks.canvas(),
                     &CanvasWidget::stopDrawingMode);
    QObject::connect(hooks.acts->newLine, &QAction::triggered, hooks.canvas(), &CanvasWidget::startNewLine);
    QObject::connect(hooks.acts->undo, &QAction::triggered, hooks.canvas(), &CanvasWidget::undo);
    QObject::connect(hooks.acts->redo, &QAction::triggered, hooks.canvas(), &CanvasWidget::redo);
    // Bare Backspace: delete the SELECTED line(s) when not mid-stroke, else the last point. On a MacBook "delete" IS Backspace.
    QObject::connect(hooks.acts->deleteLast, &QAction::triggered, &w, [this] {
      if (!hooks.canvas()->getIsDrawing() && !hooks.canvas()->selectedIndices().empty())
        hooks.canvas()->deleteSelectedLine();
      else
        hooks.canvas()->deleteLastPoint();
    });
    // Alt+Delete: a focused POINT narrows it to that point.
    QObject::connect(hooks.acts->deleteLine, &QAction::triggered, &w, [this] {
      if (hooks.canvas()->getSelectedPoint() >= 0)
        hooks.canvas()->deletePoint(hooks.canvas()->getSelectedPoint());
      else
        hooks.canvas()->deleteSelectedLine();
    });
    QObject::connect(hooks.acts->deletePoint, &QAction::triggered, &w,
                     [this] { hooks.canvas()->deletePoint(hooks.canvas()->getSelectedPoint()); });
    QObject::connect(hooks.acts->clearAll, &QAction::triggered, &w,
                     [this] { askClearAllLines(&w, hooks.canvas(), hooks.notify(), QRect()); });
    QObject::connect(hooks.acts->deselect, &QAction::triggered, hooks.canvas(), &CanvasWidget::deselect);
    wireZoomKeys();
    QObject::connect(hooks.acts->fit, &QAction::triggered, &w, [this] { hooks.parts->view.zoomToFit(); });
    QObject::connect(hooks.acts->showPoints, &QAction::toggled, &w, [this](bool on) {
      hooks.canvas()->setShowPoints(on);
      hooks.settings->showPoints = on;
      hooks.persistSettings();
    });
    QObject::connect(hooks.acts->showLines, &QAction::toggled, &w, [this](bool on) {
      hooks.canvas()->setShowLines(on);
      hooks.settings->showLines = on;
      hooks.persistSettings();
    });
  }

  void ActionsBuilder::wireWindowActions() {
    QObject::connect(hooks.acts->theme, &QAction::triggered, &w, [this] { hooks.parts->theme.toggleTheme(); });
    // Panel + toolbars show/hide, animated; overlays, View menu and hotkeys all route through these actions.
    QObject::connect(hooks.acts->panel, &QAction::toggled, &w, [this](bool on) { hooks.setPanelShown(on, true); });
    QObject::connect(hooks.acts->toolbars, &QAction::toggled, &w, [this](bool on) { hooks.parts->view.setToolbarsShown(on, true); });
    QObject::connect(hooks.acts->fullscreen, &QAction::triggered, &w, [this] { hooks.parts->fullscreen.toggleFullscreenKind(false); });
    QObject::connect(hooks.acts->settings, &QAction::triggered, &w, [this] { hooks.parts->dialogs.openSettings(); });
    QObject::connect(hooks.acts->projects, &QAction::triggered, &w, [this] { hooks.projectHost->flows.openProjects(); });
    QObject::connect(hooks.acts->connect, &QAction::triggered, &w, [this] { hooks.projectHost->flows.openConnections(); });
    QObject::connect(hooks.acts->links, &QAction::triggered, &w, [this] { hooks.parts->sourceOpener.openLinks(); });
    QObject::connect(hooks.acts->description, &QAction::triggered, &w, [this] { hooks.projectHost->flows.openDescription(); });
    QObject::connect(hooks.acts->keywords, &QAction::triggered, &w, [this] { hooks.projectHost->flows.openKeywords(); });
    // Shared hotkeysConfig openAssistantSettings.
    hooks.acts->assistantSettings = newAction("AI Assistant Settings…", hooks.keys->value("openAssistantSettings", "Alt+Shift+G"));
    hooks.setActionTip(hooks.acts->assistantSettings, "AI assistant settings — provider, model & voice");
    QObject::connect(hooks.acts->assistantSettings, &QAction::triggered, &w, [this] { hooks.parts->dialogs.openAssistantSettings(); });
    QObject::connect(hooks.acts->openIn, &QAction::triggered, &w, [this] { hooks.projectHost->flows.openInAnotherApp(); });
    QObject::connect(hooks.acts->copyProject, &QAction::triggered, &w, [this] { hooks.projectHost->copy.showToolbarMenu(); });
    QObject::connect(hooks.acts->newProject, &QAction::triggered, &w,
                     [this] { hooks.projectHost->flows.newProjectFromCanvas(); });
    QObject::connect(hooks.acts->saveProject, &QAction::triggered, &w,
                     [this] { hooks.projectHost->saveToActiveProject(); });
    QObject::connect(hooks.acts->clearProject, &QAction::triggered, &w,
                     [this] { hooks.projectHost->flows.clearCurrentProject(); });
    QObject::connect(hooks.acts->closeProject, &QAction::triggered, &w,
                     [this] { hooks.projectHost->flows.closeActiveProject(); });
    QObject::connect(hooks.acts->saveSession, &QAction::triggered, &w, [this] {
      hooks.saveSessionNow();
    });
    hooks.acts->shortcuts = newAction("Keyboard Shortcuts…", hooks.keys->value("openHotkeys", "Alt+K"));
    hooks.setActionTip(hooks.acts->shortcuts, "Keyboard shortcuts");   // the browser #settings-btn title
    QObject::connect(hooks.acts->shortcuts, &QAction::triggered, &w,
                     [this] { hooks.parts->dialogs.openShortcuts(); });
    // Shared hotkeysConfig contextMenu; no menu-bar entry, the menu IS the entry.
    hooks.acts->contextMenu = newAction("Canvas Context Menu", hooks.keys->value("contextMenu", "Shift+F10"));
    hooks.setActionTip(hooks.acts->contextMenu, "Open the canvas context menu at the pointer (or the canvas centre)");
    QObject::connect(hooks.acts->contextMenu, &QAction::triggered, &w, [this] { hooks.parts->canvasMenu.showContextMenuFromKeyboard(); });
  }

  // A wipe asks first, in the same confirm the trash uses.
  void askClearAllLines(QWidget* parent, CanvasWidget* canvas, Notifications* notify, const QRect& from) {
    if (!canvas) return;
    ConfirmSpec spec;
    spec.title = MainWindow::tr("Clear all lines");
    spec.message = MainWindow::tr("Wipe ALL lines from the canvas? This cannot be undone except via Undo.");
    spec.confirmIcon = QStringLiteral("trash");
    spec.danger = true;
    spec.flight.openRect = from;
    const QPointer<CanvasWidget> c = canvas;
    if (!confirmModal(parent, spec)) {
      if (notify) notify->info(MainWindow::tr("Clear canceled"));   // declined = a notice, not a failure
      return;
    }
    if (!c) return;
    c->clearAll();
    if (notify) notify->success(MainWindow::tr("All lines cleared"));
  }

}  // namespace stencil::gui
