#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "CanvasWidget.hpp"
#include "DockZonesOverlay.hpp"
#include "Notifications.hpp"
#include "modalReveal.hpp"   // DialogLanding

#include <QApplication>
#include <QDialog>
#include <QScrollArea>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>

// The toolbar icons' drags reaching into the window: which icons drag, and what each drop opens,
// places or applies. Every other toolbar icon has no drag. Browser twin:
// browser/js/ui/bindings/controls/toolbarDrags.js.

namespace stencil::gui {

  void ToolbarBuilder::buildIconDrags() {
    QList<QToolButton*> icons;
    for (QToolBar* bar : w.findChildren<QToolBar*>()) icons += bar->findChildren<QToolButton*>();
    const auto iconFor = [&icons](QAction* act) -> QToolButton* {
      for (QToolButton* b : icons)
        if (act && b->defaultAction() == act) return b;
      return nullptr;
    };
    // The drag takes the gesture over: no deferred click or double-click fires after it, the icon's
    // own Alt peek no longer closes on Alt's release, a popover icon's release clicks nothing, and a
    // popover still up goes now, as the browser's press outside it takes it (its drop opens the window).
    const auto begin = [this](QToolButton* icon) -> DragBegin {
      return [this, icon = QPointer<QToolButton>(icon)] {
        if (!icon || QApplication::activeModalWidget()) return false;
        hooks.parts->popover.yieldToDrag(icon.data());
        return true;
      };
    };

    // The icons a click opens a dialog with: the popover's set, but the chat and the console, and crop. A popover
    // still up unwinds first, so the full window opens once its loop has returned.
    QSet<QAction*> dialogs = hooks.parts->popover.getDialogActions();
    for (QAction* nonDialog : {hooks.acts->chat, hooks.acts->console}) dialogs.remove(nonDialog);
    dialogs.insert(hooks.acts->crop);
    for (QToolButton* icon : icons) {
      QAction* act = icon->defaultAction();
      if (!act || !dialogs.contains(act)) continue;
      installDialogDrag(icon, begin(icon), [this, act](const QPoint& at) {
        const auto open = [this, act = QPointer<QAction>(act), at] {
          if (hooks.tearingDown() || !act || !act->isEnabled()) return;
          hooks.parts->popover.clearAnchor();   // the full modal a click opens, never the compact popover
          const support::DialogLanding landing(at);
          act->trigger();
        };
        QDialog* up = hooks.parts->popover.openDialog();
        if (!up) return open();
        QObject::connect(up, &QObject::destroyed, &w, [this, open] { QTimer::singleShot(0, &w, open); },
                         Qt::SingleShotConnection);
        hooks.parts->popover.dismiss();
      });
    }

    if (QToolButton* chat = iconFor(hooks.acts->chat)) {
      ChatPlacing placing;
      placing.showZones = [this](std::function<bool()> live) {
        hooks.parts->dockChrome.showChatDockZones(std::move(live));
      };
      placing.zones = [this] { return static_cast<DockZonesOverlay*>(hooks.overlays->dockZones); };
      // A placement is the user's own layout: no lingering peek closes it after.
      placing.dock = [this](Qt::DockWidgetArea area) {
        hooks.parts->popover.stopLingerPoll();
        hooks.parts->chatDockHost.openChatDocked(area);
      };
      placing.floatAt = [this](const QPoint& at) {
        hooks.parts->popover.stopLingerPoll();
        hooks.parts->chatDockHost.openChatFloatingAt(at);
      };
      installChatDrag(chat, begin(chat), std::move(placing));
    }

    const auto canvas = [this]() -> QWidget* { return hooks.scroll(); };
    QToolButton* clear = iconFor(hooks.acts->clearAll);
    // The drop is the decision: no confirm, still one undo step and the confirmed clear's notice.
    installCanvasDrag(clear, begin(clear), canvas, [this] {
      if (!hooks.acts->clearAll->isEnabled()) return;
      hooks.canvas()->clearAll();
      if (hooks.notify()) hooks.notify()->success(MainWindow::tr("All lines cleared"));
    });
    for (QAction* act : {hooks.acts->rotateLeft, hooks.acts->rotateRight, hooks.acts->flipImage}) {
      QToolButton* icon = iconFor(act);
      installCanvasDrag(icon, begin(icon), canvas, [act] {
        if (act->isEnabled()) act->trigger();
      });
    }

    ZoomView view;
    view.zoom = [this] { return hooks.canvas()->getScale(); };
    view.hold = [this] {
      const EditorView::ViewAnchor from = hooks.parts->view.viewAnchor();
      ZoomHold held;
      held.at = [this, from](double z) {
        EditorView::ViewAnchor at = from;
        at.scale = z;
        at.fit = false;
        hooks.parts->view.restoreAnchor(at);
      };
      held.restore = [this, from] { hooks.parts->view.restoreAnchor(from); };
      return held;
    };
    QToolButton* out = iconFor(hooks.acts->zoomOut);
    QToolButton* in = iconFor(hooks.acts->zoomIn);
    installZoomDrag(out, begin(out), -1, view);
    installZoomDrag(in, begin(in), +1, view);
    installFitDrag(hooks.tools->zoomFitBtn, out, in, begin(hooks.tools->zoomFitBtn), view);
  }

}  // namespace stencil::gui
