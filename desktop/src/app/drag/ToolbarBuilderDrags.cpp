#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "zoomPress.hpp"
#include "CanvasWidget.hpp"
#include "DockZonesOverlay.hpp"
#include "Notifications.hpp"
#include "DataExportController.hpp"
#include "modalReveal.hpp"   // DialogLanding

#include <QApplication>
#include <QDialog>
#include <QScrollArea>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVariantAnimation>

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

    // A popover still up unwinds first, so what a drop opens comes once its loop has returned.
    void afterPopover(const Hooks* h, MainWindow& w, std::function<void()> open) {
      QDialog* up = h->parts->popover.openDialog();
      if (!up) return open();
      QObject::connect(up, &QObject::destroyed, &w, [&w, open] { QTimer::singleShot(0, &w, open); },
                       Qt::SingleShotConnection);
      h->parts->popover.dismiss();
    }

    // The icons a click opens a dialog with: the popover's set, but the chat and the console, and crop.
    void buildDialogDrags(const Hooks* h, MainWindow& w, const QList<QToolButton*>& icons) {
      QSet<QAction*> dialogs = h->parts->popover.getDialogActions();
      for (QAction* nonDialog : {h->acts->chat, h->acts->console}) dialogs.remove(nonDialog);
      dialogs.insert(h->acts->crop);
      for (QToolButton* icon : icons) {
        QAction* act = icon->defaultAction();
        if (!act || !dialogs.contains(act)) continue;
        installDialogDrag(icon, dragBegin(h, icon), [h, &w, act](const QPoint& at) {
          afterPopover(h, w, [h, act = QPointer<QAction>(act), at] {
            if (h->tearingDown() || !act || !act->isEnabled()) return;
            h->parts->popover.clearAnchor();   // the full modal a click opens, never the compact popover
            const support::DialogLanding landing(at);
            act->trigger();
          });
        });
      }
    }

    // Copy image, Download, Share and Make a copy dropped away: the list each opens under its button
    // (double-click, Alt or right-click; Make a copy's click), its top-left on the drop instead and grown from there.
    void buildMenuDrops(const Hooks* h, MainWindow& w, const std::function<QToolButton*(QAction*)>& iconFor) {
      using Show = std::function<void(QToolButton*, const QPoint&)>;
      const std::pair<QAction*, Show> menus[] = {
          {h->acts->copyImage, [h](QToolButton*, const QPoint& at) { h->parts->exportMenus.popupOptionsAt(at, true); }},
          {h->acts->saveImage, [h](QToolButton*, const QPoint& at) { h->parts->exportMenus.popupOptionsAt(at, false); }},
          {h->acts->shareImage, [h](QToolButton* icon, const QPoint& at) {
             const auto share = [h, icon = QPointer<QToolButton>(icon)](const QString& v) { h->dataExport()->shareImage(icon, v); };
             h->projectHost->copy.showShareMenu(icon, at, share, /*atDrop=*/true);
           }},
          {h->acts->copyProject, [h](QToolButton*, const QPoint& at) { h->projectHost->copy.showToolbarMenu(at); }},
      };
      for (const auto& menu : menus) {
        QToolButton* icon = iconFor(menu.first);
        if (!icon) continue;
        const QPointer<QAction> live(menu.first);
        const Show& show = menu.second;
        installDialogDrag(icon, dragBegin(h, icon), [h, &w, live, show, icon = QPointer<QToolButton>(icon)](const QPoint& at) {
          afterPopover(h, w, [h, act = live, show, icon, at] {
            if (!h->tearingDown() && act && act->isEnabled() && icon) show(icon, at);
          });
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

    ZoomView zoomDragView(const Hooks* h) { return h->parts->view.zoomView(); }

    // Over the canvas the zoom eases to fit; leaving eases back to the view from before.
    CanvasPreview fitPreview(const Hooks* h) {
      auto from = std::make_shared<EditorView::ViewAnchor>();
      CanvasPreview p;
      p.show = [h, from] {
        *from = h->parts->view.viewAnchor();
        h->parts->view.zoomToFit();
      };
      p.hide = [h, from] { h->parts->view.glideToAnchor(*from); };
      return p;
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
    buildMenuDrops(&hooks, w, iconFor);

    if (QToolButton* chat = iconFor(hooks.acts->chat)) installChatDrag(chat, begin(chat), chatPlacing(&hooks));

    buildPreviewDrags(iconFor, begin);

    ZoomView view = zoomDragView(&hooks);
    QToolButton* out = iconFor(hooks.acts->zoomOut);
    QToolButton* in = iconFor(hooks.acts->zoomIn);
    installZoomDrag(out, begin(out), -1, view, installZoomPress(out, -1, view));
    installZoomDrag(in, begin(in), +1, view, installZoomPress(in, +1, view));
    installFitDrag(hooks.tools->zoomFitBtn, out, in, begin(hooks.tools->zoomFitBtn), view,
                   [this]() -> QWidget* { return hooks.scroll(); }, fitPreview(&hooks));
  }

}  // namespace stencil::gui
