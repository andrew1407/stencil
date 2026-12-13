// The toolbar's lists and views over the Siamese with two lines: the portrait crop, the filter
// list, the compare split, the export options (every variant shows once a filter and the split are
// on), the page sizes, the page fit on a place mode with its anchor picker, and Visuals & Settings'
// top menu editor. Browser twin: usecases/capture-runner/browser/editSteps.mjs.
#include "captureStrip.hpp"

#include "CanvasWidget.hpp"
#include "ProjectTitleController.hpp"
#include "SharedState.hpp"
#include "fileStore.hpp"

#include <QComboBox>
#include <QDateTime>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>

using namespace stencil::gui;

namespace {
  // The window dimmed but for `lit` (its own controls, drawn bright again) and the open `list`, cropped to them.
  void saveLit(const QString& name, MainWindow& win, QWidget* list, const QList<QWidget*>& lit) {
    QImage base = grabLive(&win).toImage();
    const qreal dpr = base.devicePixelRatio();
    QPainter p(&base);
    p.fillRect(win.rect(), QColor(0, 0, 0, 80));
    const QPoint listAt = list->geometry().topLeft() - win.geometry().topLeft();
    QRect used(listAt, list->size());
    for (QWidget* w : lit) {
      const QRect at(w->mapTo(&win, QPoint()), w->size());
      p.drawPixmap(at.topLeft(), w->grab());
      used |= at;
    }
    p.drawPixmap(listAt, list->grab());
    p.end();
    const int pad = MODAL_MARGIN_PX / 2;
    const QRect box = used.adjusted(-pad, -pad, pad, pad) & win.rect();
    QImage out = base.copy(QRect(box.topLeft() * dpr, box.size() * dpr));
    out.setDevicePixelRatio(dpr);
    save(name, out);
  }

  // A combo's list, opened as a click opens it and grabbed where it drops, the window dimmed; `lit` keeps those
  // controls bright beside it.
  void comboList(MainWindow& win, QComboBox* combo, const QString& name, const QList<QWidget*>& lit = {}) {
    QWidget* list = nullptr;
    if (combo) {
      combo->showPopup();
      waitUntil([&] { list = QApplication::activePopupWidget(); return list && list->isVisible(); }, 2000);
    }
    if (!list) { std::printf("  %s SKIPPED (the list did not open)\n", qPrintable(name)); return; }
    pumpFor(400);
    if (!lit.isEmpty()) saveLit(name, win, list, lit); else saveLayers(name, &win, {list}, false);
    combo->hidePopup();
    pumpFor(200);
  }

  // The Download button's options: its right-click menu, dropped under the button.
  void exportMenu(MainWindow& win, const QAction* download, QMenu* menu) {
    QToolButton* btn = nullptr;
    for (QToolButton* b : win.findChildren<QToolButton*>())
      if (b->defaultAction() == download && b->isVisible()) btn = b;
    if (!btn || !menu) { std::printf("  export-menu SKIPPED (no Download button)\n"); return; }
    menu->popup(btn->mapToGlobal(QPoint(0, btn->height())));
    waitUntil([menu] { return menu->isVisible(); }, 2000);
    pumpFor(400);
    saveLayers(QStringLiteral("export-menu"), &win, {menu}, false);
    menu->close();
    pumpFor(200);
  }

  // Visuals & Settings ▸ Top menu look ▸ Edit…: the editor exec()s inside the settings' own loop, and is
  // grabbed from a loop of its own over the window, then both close.
  void topMenuEditor(MainWindow& win) {
    bool done = false;
    QTimer::singleShot(0, [&] {
      QWidget* settings = nullptr;
      waitUntil([&] { settings = QApplication::activeModalWidget(); return settings && settings->isVisible(); }, 4000);
      auto* edit = settings ? settings->findChild<QPushButton*>(QStringLiteral("toolbarLookEdit")) : nullptr;
      if (!edit) std::printf("  top-menu-editor SKIPPED (no Top menu look row)\n");
      else {
        QTimer::singleShot(0, [&] {
          QWidget* look = nullptr;
          waitUntil([&] { look = QApplication::activeModalWidget(); return look && look != settings && look->isVisible(); }, 4000);
          if (look == settings || !look) return;
          pumpFor(600);
          saveOver(QStringLiteral("top-menu-editor"), &win, look);
          if (auto* d = qobject_cast<QDialog*>(look)) d->reject(); else look->close();
        });
        edit->click();
      }
      done = true;
      if (auto* d = qobject_cast<QDialog*>(settings)) d->reject(); else if (settings) settings->close();
    });
    QObject safety;
    QTimer::singleShot(10000, &safety, [] { while (QWidget* stuck = QApplication::activeModalWidget()) stuck->close(); });
    QAction* visuals = actionNamed(win, QStringLiteral("Visuals & Settings…"));
    if (visuals) visuals->trigger();
    waitUntil([&] { return done || !visuals; }, 11000);
    pumpFor(200);
  }
}  // namespace

void MainWindowGuiTest::useProject(MainWindow& win, const char* id, const char* name, const QImage& picture) {
  if (!win.projectHost.findProject(id)) {
    Project pr;
    pr.meta.id = id;
    pr.meta.name = name;
    pr.meta.createdAt = pr.meta.updatedAt = QDateTime::currentMSecsSinceEpoch();
    pr.meta.expiresAt = pr.meta.createdAt + 7LL * 24 * 3'600'000;   // a week, the app's default period
    win.projectHost.projectList.push_back(pr);
    SharedState::instance().saveProjects(&win);
  }
  win.projectHost.activeProjectId = QString::fromLatin1(id);
  fileStore::markProjectOpened(win.projectHost.activeProjectId, QDateTime::currentMSecsSinceEpoch());
  win.findChild<CanvasWidget*>()->loadFromImage(picture);
  win.projectHost.docSource.blankColor.clear();
  win.applyImageFilter(QStringLiteral("none"));
  win.projectTitle->updateProjectTitle();
  win.refreshActions();
  win.updateImageSizeInfo();
}

void MainWindowGuiTest::toolbarShots(MainWindow& win, const ShotSet& shots) {
  if (!shots.hasAny({QStringLiteral("crop-dialog"), QStringLiteral("filter-menu"), QStringLiteral("compare-split"),
                     QStringLiteral("export-menu"), QStringLiteral("page-size"), QStringLiteral("page-fit"),
                     QStringLiteral("top-menu-editor")}))
    return;
  useProject(win, "cat", "Cat sketch", subject());
  win.findChild<CanvasWidget*>()->setLines(catLines());
  fit(win);
  pumpFor(300);
  // A landscape page's box covers the whole landscape cat, so the shot flips it to Portrait: the
  // box narrows round the face (the centre is the face's), the cut sides darken, the read-out says so.
  if (shots.has("crop-dialog"))
    grabModal(win, actionNamed(win, QStringLiteral("Crop Image…")), "crop-dialog", [](QWidget* dlg) {
      for (auto* button : dlg->findChildren<QPushButton*>())
        if (button->text() == QStringLiteral("Landscape")) button->click();
      pumpFor(900);   // the box flies to its portrait place
    });
  if (shots.has("filter-menu")) comboList(win, win.tools.imageFilter, QStringLiteral("filter-menu"));

  // Sepia on, and the original beside the edit: the split the toolbar's Compare list names "Split ↔".
  win.applyImageFilter(QStringLiteral("sepia"));
  win.parts.styleControls.setCompareModeUi(QStringLiteral("vertical"));
  pumpFor(300);
  if (shots.has("compare-split")) save("compare-split", &win);
  if (shots.has("export-menu")) exportMenu(win, win.acts.saveImage, win.acts.saveImageOptionsMenu);
  win.parts.styleControls.setCompareModeUi(QStringLiteral("none"));
  win.applyImageFilter(QStringLiteral("none"));
  pumpFor(200);

  if (shots.has("page-size")) comboList(win, win.units.pageSize, QStringLiteral("page-size"));
  // A place mode keeps the whole picture on a page of its own shape, at the anchor the picker beside it names.
  if (shots.has("page-fit")) {
    const auto pick = [](QComboBox* combo, const QString& key) { combo->setCurrentIndex(combo->findData(key)); };
    pick(win.tools.pageFit, QStringLiteral("placePortrait"));
    pick(win.tools.pageAnchor, QStringLiteral("topCenter"));
    fit(win);
    pumpFor(300);
    comboList(win, win.tools.pageFit, QStringLiteral("page-fit"), {win.tools.pageFit, win.tools.pageAnchor});
    pick(win.tools.pageFit, Settings().pageFit);
    pick(win.tools.pageAnchor, Settings().pageAnchor);
    fit(win);
  }
  if (shots.has("top-menu-editor")) topMenuEditor(win);
}
