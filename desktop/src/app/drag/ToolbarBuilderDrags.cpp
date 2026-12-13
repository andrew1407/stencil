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

  namespace {
    using Hooks = ToolbarBuilder::Hooks;

    // The drag takes the gesture over: no deferred click or double-click fires after it, the icon's
    // own Alt peek no longer closes on Alt's release, a popover icon's release clicks nothing, and a
    // popover still up goes now, as the browser's press outside it takes it (its drop opens the window).
    DragBegin dragBegin(const Hooks* h, QToolButton* icon) {
      return [h, icon = QPointer<QToolButton>(icon)] {
        if (!icon || QApplication::activeModalWidget()) return false;
        h->parts->popover.yieldToDrag(icon.data());
        return true;
      };
    }

    // The icons a click opens a dialog with: the popover's set, but the chat and the console, and crop. A popover
    // still up unwinds first, so the full window opens once its loop has returned.
    void buildDialogDrags(const Hooks* h, MainWindow& w, const QList<QToolButton*>& icons) {
      QSet<QAction*> dialogs = h->parts->popover.getDialogActions();
      for (QAction* nonDialog : {h->acts->chat, h->acts->console}) dialogs.remove(nonDialog);
      dialogs.insert(h->acts->crop);
      for (QToolButton* icon : icons) {
        QAction* act = icon->defaultAction();
        if (!act || !dialogs.contains(act)) continue;
        installDialogDrag(icon, dragBegin(h, icon), [h, &w, act](const QPoint& at) {
          const auto open = [h, act = QPointer<QAction>(act), at] {
            if (h->tearingDown() || !act || !act->isEnabled()) return;
            h->parts->popover.clearAnchor();   // the full modal a click opens, never the compact popover
            const support::DialogLanding landing(at);
            act->trigger();
          };
          QDialog* up = h->parts->popover.openDialog();
          if (!up) return open();
          QObject::connect(up, &QObject::destroyed, &w, [&w, open] { QTimer::singleShot(0, &w, open); },
                           Qt::SingleShotConnection);
          h->parts->popover.dismiss();
        });
      }
    }

    ChatPlacing chatPlacing(const Hooks* h) {
      ChatPlacing placing;
      placing.showZones = [h](std::function<bool()> live) {
        h->parts->dockChrome.showChatDockZones(std::move(live));
      };
      placing.zones = [h] { return static_cast<DockZonesOverlay*>(h->overlays->dockZones); };
      // A placement is the user's own layout: no lingering peek closes it after.
      placing.dock = [h](Qt::DockWidgetArea area) {
        h->parts->popover.stopLingerPoll();
        h->parts->chatDockHost.openChatDocked(area);
      };
      placing.floatAt = [h](const QPoint& at) {
        h->parts->popover.stopLingerPoll();
        h->parts->chatDockHost.openChatFloatingAt(at);
      };
      return placing;
    }

    ZoomView zoomDragView(const Hooks* h) {
      ZoomView view;
      view.zoom = [h] { return h->canvas()->getScale(); };
      view.hold = [h] {
        const EditorView::ViewAnchor from = h->parts->view.viewAnchor();
        ZoomHold held;
        held.at = [h, from](double z) {
          EditorView::ViewAnchor at = from;
          at.scale = z;
          at.fit = false;
          h->parts->view.restoreAnchor(at);
        };
        held.restore = [h, from] { h->parts->view.restoreAnchor(from); };
        return held;
      };
      return view;
    }
  }  // namespace

  void ToolbarBuilder::buildIconDrags() {
    QList<QToolButton*> icons;
    for (QToolBar* bar : w.findChildren<QToolBar*>()) icons += bar->findChildren<QToolButton*>();
    const auto iconFor = [&icons](QAction* act) -> QToolButton* {
      for (QToolButton* b : icons)
        if (act && b->defaultAction() == act) return b;
      return nullptr;
    };
    const auto begin = [this](QToolButton* icon) { return dragBegin(&hooks, icon); };
    buildDialogDrags(&hooks, w, icons);

    if (QToolButton* chat = iconFor(hooks.acts->chat)) installChatDrag(chat, begin(chat), chatPlacing(&hooks));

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

    ZoomView view = zoomDragView(&hooks);
    QToolButton* out = iconFor(hooks.acts->zoomOut);
    QToolButton* in = iconFor(hooks.acts->zoomIn);
    installZoomDrag(out, begin(out), -1, view);
    installZoomDrag(in, begin(in), +1, view);
    installFitDrag(hooks.tools->zoomFitBtn, out, in, begin(hooks.tools->zoomFitBtn), view);
  }

}  // namespace stencil::gui
