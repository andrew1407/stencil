#include "MainWindow.hpp"
#include "MenuBuilder.hpp"
#include "menuReveal.hpp"
#include "menuRowPolish.hpp"

#include <QActionGroup>
#include <QMenuBar>

// MainWindow's menu bar: its placement and its menus.

namespace stencil::gui {

  void MenuBuilder::buildMenus() {
    // Native = the platform's own bar (macOS, Unity/GNOME appmenu). The opt-out exists because Qt's export
    // leaves an EMPTY in-window bar on some GNOME setups; Windows ignores the flag.
    w.menuBar()->setNativeMenuBar(hooks.settings->nativeMenuBar);
    buildFileEditMenus();
    buildDataMenu();
    buildViewMenu();
    buildProjectHelpMenus();
    noteMenuRows();
  }

  void MenuBuilder::buildFileEditMenus() {
    // Mnemonics avoid the Alt+letter hotkeys (Alt+F fullscreen, Alt+P points, Alt+L lines, …).
    auto* file = w.menuBar()->addMenu("F&ile");
    file->addAction(hooks.acts->open);
    file->addAction(hooks.acts->crop);
    file->addAction(hooks.acts->flipImage);
    file->addAction(hooks.acts->rotateLeft);
    file->addAction(hooks.acts->rotateRight);
    file->addAction(hooks.acts->saveSession);
    file->addSeparator();
    file->addActions({hooks.acts->closeWindow, hooks.acts->quit});
    support::revealMenuBarMenu(*file, *w.menuBar());

    auto* edit = w.menuBar()->addMenu("&Edit");
    edit->addAction(hooks.acts->startDraw);
    edit->addAction(hooks.acts->stopDraw);
    // Instant line/rect sit beside Start/Stop, as the browser's Draw section pairs them. A plain QAction can be shared
    // across menus; the Image Filter rows below cannot (QWidgetActions).
    edit->addAction(hooks.ctxMenu->drawLineNow);
    edit->addAction(hooks.ctxMenu->drawRectNow);
    // Same exclusive lineStyleGroup as the context menu's copy, so the two stay in sync.
    auto* lineStyle = edit->addMenu("Line St&yle");
    lineStyle->addAction(hooks.ctxMenu->styleSolid);
    lineStyle->addAction(hooks.ctxMenu->styleDashed);
    lineStyle->addAction(hooks.ctxMenu->styleDotted);
    support::revealSubmenu(*lineStyle, *edit, *lineStyle->menuAction());
    edit->addSeparator();
    edit->addAction(hooks.acts->undo);
    edit->addAction(hooks.acts->redo);
    edit->addSeparator();
    edit->addAction(hooks.acts->newLine);
    edit->addAction(hooks.acts->deleteLast);
    edit->addAction(hooks.acts->deleteLine);
    edit->addAction(hooks.acts->deletePoint);
    edit->addAction(hooks.acts->clearAll);
    edit->addAction(hooks.acts->deselect);
    support::revealMenuBarMenu(*edit, *w.menuBar());
  }

  void MenuBuilder::buildDataMenu() {
    // Data menu (browser toolbar.js Image/Layout cluster).
    auto* data = w.menuBar()->addMenu("&Data");
    data->addAction(hooks.acts->console);
    data->addAction(hooks.acts->script);
    data->addSeparator();
    data->addAction(hooks.acts->downloadJson);
    data->addAction(hooks.acts->uploadJson);
    data->addSeparator();
    data->addAction(hooks.acts->openProjectFile);
    data->addAction(hooks.acts->saveProjectFile);
    data->addAction(hooks.acts->stencilLiveSync);
    data->addAction(hooks.acts->deleteProjectFile);
    data->addSeparator();
    data->addAction(hooks.acts->copyLayout);
    data->addAction(hooks.acts->pasteLayout);
    data->addSeparator();
    // Same variant actions as the context menu and the toolbar options popups.
    QMenu* copyImgMenu = data->addMenu("Copy Image");
    hooks.parts->exportMenus.populateExportVariantMenu(copyImgMenu, /*copy=*/true);
    QMenu* dlImgMenu = data->addMenu("Download Image");
    hooks.parts->exportMenus.populateExportVariantMenu(dlImgMenu, /*copy=*/false);
    // Row polish, parity with the context menu and export-options popups; both menus live for the app's whole life (menuRowPolish.hpp).
    for (QMenu* m : {copyImgMenu, dlImgMenu}) support::wireMenuRowPolish(m, &w, /*compact=*/true);
    support::revealSubmenu(*copyImgMenu, *data, *copyImgMenu->menuAction());
    support::revealSubmenu(*dlImgMenu, *data, *dlImgMenu->menuAction());
    data->addAction(hooks.acts->pasteImage);
    support::revealMenuBarMenu(*data, *w.menuBar());
  }

  void MenuBuilder::buildViewMenu() {
    auto* view = w.menuBar()->addMenu("&View");
    view->addAction(hooks.acts->zoomIn);
    view->addAction(hooks.acts->zoomOut);
    view->addAction(hooks.acts->fit);
    view->addSeparator();
    view->addAction(hooks.acts->showPoints);
    view->addAction(hooks.acts->showLines);
    // The context menu's radio submenu is QWidgetActions, which cannot appear in a second menu, so the menu bar gets the plain cycle actions (Alt+B, Alt+Shift+B).
    view->addAction(hooks.acts->cycleFilter);
    view->addAction(hooks.acts->cycleFilterPrev);
    auto* compareMenu = view->addMenu("&Compare");
    hooks.ctxMenu->compareGroup = new QActionGroup(&w);
    auto mkCompare = [&](const QString& text, const QString& value) {
      auto* a = compareMenu->addAction(text);
      a->setCheckable(true);
      a->setData(value);
      a->setChecked(value == "none");
      hooks.ctxMenu->compareGroup->addAction(a);
      QObject::connect(a, &QAction::triggered, &w, [this, value] { hooks.parts->styleControls.setCompareModeUi(value); });
    };
    mkCompare("None", "none");
    mkCompare("Original only", "original");
    mkCompare("Vertical split (original | edit)", "vertical");
    mkCompare("Horizontal split (original / edit)", "horizontal");
    compareMenu->addSeparator();
    compareMenu->addAction(hooks.acts->cycleCompare);
    support::revealSubmenu(*compareMenu, *view, *compareMenu->menuAction());
    view->addAction(hooks.acts->panel);
    view->addAction(hooks.acts->chat);
    view->addAction(hooks.acts->assistantSettings);
    view->addAction(hooks.acts->toolbars);
    view->addAction(hooks.acts->tooltip);
    view->addAction(hooks.acts->allowFormulas);
    auto* units = view->addMenu("&Units");
    units->addActions({hooks.units->unitCm, hooks.units->unitMm, hooks.units->unitIn});
    support::revealSubmenu(*units, *view, *units->menuAction());
    view->addSeparator();
    view->addAction(hooks.acts->theme);
    view->addAction(hooks.acts->fullscreen);
    view->addAction(hooks.acts->fullscreenWindow);
    view->addSeparator();
    view->addAction(hooks.acts->incognito);
    view->addAction(hooks.acts->settings);
    view->addAction(hooks.acts->toolbarLook);
    support::revealMenuBarMenu(*view, *w.menuBar());
  }

  void MenuBuilder::buildProjectHelpMenus() {
    auto* project = w.menuBar()->addMenu("P&roject");
    project->addAction(hooks.acts->projects);
    project->addActions({hooks.acts->connect, hooks.acts->pair});
    project->addAction(hooks.acts->newProject);
    project->addAction(hooks.acts->saveProject);
    project->addAction(hooks.acts->clearProject);
    project->addAction(hooks.acts->closeProject);
    project->addSeparator();
    project->addAction(hooks.acts->renameProject);
    // Per-project name colour; enabled only with an active project (updateProjectTitle).
    hooks.acts->projectColor = project->addAction("Project &color…", &w, [this] { hooks.projectHost->flows.chooseProjectColor(); });
    hooks.acts->projectColorClear =
        project->addAction("Use theme &default color", &w, [this] { hooks.projectHost->flows.setActiveProjectColor(QString()); });
    hooks.acts->projectColor->setEnabled(false);
    hooks.acts->projectColorClear->setEnabled(false);
    project->addSeparator();
    project->addAction(hooks.acts->description);
    project->addAction(hooks.acts->keywords);
    project->addAction(hooks.acts->links);
    project->addAction(hooks.acts->openIn);
    support::revealMenuBarMenu(*project, *w.menuBar());

    auto* help = w.menuBar()->addMenu("&Help");
    help->addAction(hooks.acts->info);
    help->addAction(hooks.acts->shortcuts);
    support::revealMenuBarMenu(*help, *w.menuBar());
  }

  void MenuBuilder::noteMenuRows() {
    // Remember WHICH ROW a menu command came from, so its dialog grows out of that row when the toolbar icon is hidden.
    // Recorded on HOVER: Qt hides the menu before triggered(), so there is no popup left to ask then. Keyboard navigation emits hovered() too.
    for (QMenu* m : w.menuBar()->findChildren<QMenu*>()) {
      QObject::connect(m, &QMenu::hovered, &w, [this, m](QAction* a) {
        const QRect r = m->actionGeometry(a);
        hooks.parts->popover.noteMenuRow(a, r.isValid() ? QRect(m->mapToGlobal(r.topLeft()), r.size()) : QRect());
      });
      // Drop it once the menu is gone, or a hovered row keeps claiming to be the origin; deferred because triggered() lands AFTER the hide.
      QObject::connect(m, &QMenu::aboutToHide, &w, [this] {
        QTimer::singleShot(0, &w, [this] { hooks.parts->popover.clearMenuRow(); });
      });
    }
  }

}  // namespace stencil::gui
