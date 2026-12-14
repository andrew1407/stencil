// The Save/Copy Image option popups off the toolbar's split buttons, and the Alt+hover preview on
// each variant row (browser export/optionsMenu.js).
#include "ExportMenus.hpp"
#include "WindowActions.hpp"
#include "exportPreview.hpp"
#include "iconDrag.hpp"   // dragsStarted
#include "menuReveal.hpp"
#include "menuRowPolish.hpp"
#include "uiTimings.hpp"

#include <QCursor>
#include <QGuiApplication>
#include <QHash>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QTimer>
#include <QToolButton>
#include <memory>

// The export-variant menus' Alt+hover previews and the toolbar buttons' export-options popups.

namespace stencil::gui {

  namespace {
    // Watches `menu` AND every ancestor QMenu: a hover-opened submenu holds no key grab, so Qt may deliver a bare Alt to the root.
    class AltPreviewFilter : public QObject {
     public:
      AltPreviewFilter(QMenu* menu, std::function<QImage(QAction*)> renderFor)
          : QObject(menu), menu(menu), renderFor(std::move(renderFor)) {
        for (QWidget* w = menu; qobject_cast<QMenu*>(w); w = w->parentWidget()) {
          w->installEventFilter(this);
          watched.push_back(w);
        }
      }

     protected:
      bool eventFilter(QObject* obj, QEvent* e) override {
        if (!watched.contains(qobject_cast<QWidget*>(obj))) return false;
        // Gliding OFF the previewed row hides the preview (browser wireAltPreview mouseleave parity).
        if (e->type() == QEvent::MouseMove && support::exportPreviewOwner() == menu) {
          auto* mm = qobject_cast<QMenu*>(obj);
          QAction* act =
              mm ? mm->actionAt(static_cast<QMouseEvent*>(e)->position().toPoint()) : nullptr;
          if (mm != menu || !act || mm->actionGeometry(act) != support::exportPreviewOwnerRect())
            support::hideExportPreview();
        }
        if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Alt) {
          // Autorepeats are consumed but must not re-show the preview.
          if (QAction* act = static_cast<QKeyEvent*>(e)->isAutoRepeat() ? nullptr
                                                                        : menu->activeAction()) {
            const QImage img = renderFor(act);
            // A KEY-triggered appearance forms from the CURSOR.
            if (!img.isNull())
              support::showExportPreview(img, menu, menu->actionGeometry(act), QCursor::pos());
          }
          // Consumed: a bare Alt reaching the menu bar enters mnemonic mode and closes this popup.
          return true;
        } else if (e->type() == QEvent::KeyRelease && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Alt) {
          if (!static_cast<QKeyEvent*>(e)->isAutoRepeat())
            support::hideExportPreview(QCursor::pos());
          return true;
        }
        return false;
      }

     private:
      QMenu* menu;
      QVector<QWidget*> watched;
      std::function<QImage(QAction*)> renderFor;
    };

    // Double-click / right-click on a copy/download TOOLBAR button opens its export-options popup (browser export/optionsMenu.js);
    // a plain click is deferred so a following dblclick can cancel it. The button's defaultAction sync is untouched.
    class ExportPopupFilter : public QObject {
     public:
      ExportPopupFilter(QToolButton* btn, QAction* act, QMenu* menu)
          : QObject(btn), btn(btn), act(act), menu(menu) {
        timer.setSingleShot(true);
        timer.setInterval(support::uiTimings().doubleClickMs);
        QObject::connect(&timer, &QTimer::timeout, this, [this] {
          if (this->act->isEnabled()) this->act->trigger();
        });
      }

     protected:
      bool eventFilter(QObject* obj, QEvent* e) override {
        if (obj != btn) return false;
        switch (e->type()) {
          case QEvent::MouseButtonPress:
            drags = support::dragsStarted();
            return static_cast<QMouseEvent*>(e)->button() == Qt::LeftButton;
          case QEvent::MouseButtonRelease:
            if (static_cast<QMouseEvent*>(e)->button() != Qt::LeftButton) return false;
            if (act->isEnabled() && drags == support::dragsStarted()) timer.start();   // a drag's release clicks nothing
            return true;
          case QEvent::MouseButtonDblClick:
            if (static_cast<QMouseEvent*>(e)->button() != Qt::LeftButton) return false;
            popup();
            return true;
          case QEvent::ContextMenu:
            popup();
            return true;
          default:
            return false;
        }
      }

     private:
      void popup() {
        timer.stop();
        if (!act->isEnabled()) return;
        menu->popup(btn->mapToGlobal(QPoint(0, btn->height())));
      }
      QToolButton* btn;
      QAction* act;
      QMenu* menu;
      QTimer timer;
      unsigned drags = 0;   // support::dragsStarted() at the press
    };
  }  // namespace

  // Wire the Alt+hover preview onto one export-variant menu — once, right after its actions are added.
  void ExportMenus::wireExportPreviewHover(QMenu* menu) {
    // One render per row per open: hovered re-fires on every move and renderToImage is a full composite.
    auto cache = std::make_shared<QHash<QAction*, QImage>>();
    auto renderFor = [this, cache](QAction* act) {
      const auto it = cache->constFind(act);
      if (it != cache->constEnd()) return it.value();
      const QImage img = exportVariantPreviewImage(act);
      cache->insert(act, img);
      return img;
    };
    QObject::connect(menu, &QMenu::hovered, hooks.window, [menu, renderFor](QAction* act) {
      if (QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier)) {
        const QImage img = renderFor(act);
        if (!img.isNull()) { support::showExportPreview(img, menu, menu->actionGeometry(act)); return; }
      }
      support::hideExportPreview();
    });
    QObject::connect(menu, &QMenu::aboutToShow, hooks.window, [cache] { cache->clear(); });
    QObject::connect(menu, &QMenu::aboutToHide, hooks.window, [cache] {
      cache->clear();
      support::hideExportPreview();
    });
    menu->installEventFilter(new AltPreviewFilter(menu, renderFor));
  }

  // The toolbar buttons' export-options popups (browser export/optionsMenu.js), built once after buildToolbar().
  void ExportMenus::wireExportOptionsPopups() {
    auto buildMenu = [this](bool copy) {
      auto* m = new QMenu(hooks.window);
      populateExportVariantMenu(m, copy);
      support::wireMenuRowPolish(m, hooks.window, /*compact=*/true);
      return m;
    };
    hooks.acts->copyImageOptionsMenu = buildMenu(/*copy=*/true);
    hooks.acts->saveImageOptionsMenu = buildMenu(/*copy=*/false);

    // NOT buttonForAction(): it finds only a VISIBLE button, and the Image cluster starts hidden. The QToolButton persists, so a defaultAction() match is permanent.
    auto wireButton = [this](QAction* act, QMenu* menu) {
      QToolButton* btn = nullptr;
      for (QToolButton* b : hooks.window->findChildren<QToolButton*>())
        if (b->defaultAction() == act) { btn = b; break; }
      if (!btn) return;
      support::revealMenuFrom(*menu, btn);
      btn->installEventFilter(new ExportPopupFilter(btn, act, menu));
    };
    wireButton(hooks.acts->copyImage, hooks.acts->copyImageOptionsMenu);
    wireButton(hooks.acts->saveImage, hooks.acts->saveImageOptionsMenu);
  }

  // The Download or Copy image button's list once more, its top-left on `global` and grown from there, gone
  // once it closes: the button dragged off and dropped (browser ui/popup/pointMenu.js).
  void ExportMenus::popupOptionsAt(const QPoint& global, bool copy) {
    auto* m = new QMenu(hooks.window);
    populateExportVariantMenu(m, copy);
    support::wireMenuRowPolish(m, hooks.window, /*compact=*/true);
    QObject::connect(m, &QMenu::aboutToHide, m, &QObject::deleteLater);
    support::revealMenu(*m, global);
    m->popup(global);
  }
}  // namespace stencil::gui

