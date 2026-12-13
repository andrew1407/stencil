// MainWindow GUI e2e — A held project row brings the ⋯ beside the Projects window's title: held
// there, the row's own menu pops up, hovering lights an item, and the item released on runs.
// Browser twin: tests/ui/projects/list/dragReorder.test.js.
#include "projectsHeld.gui.hpp"
#include "../../../src/dialogs/projects/row/projectsRowChrome.hpp"
#include "../../../src/dialogs/projects/ProjectsDialog.hpp"
#include "../../../src/dialogs/projects/list/ProjectDragZones.hpp"

#include <QComboBox>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Resting on Rename in the menu the ⋯ popped up only lights it; released there it runs on the held
  // row once the drag loop is gone, and that release reorders nothing and opens no zone.
  void heldRowRunsTheMenuItemItIsReleasedOn() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog drags need the offscreen platform");
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QImage img(40, 30, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    const QString idA = win.parts.chatAppliers.addImageProjectEntry(img, "held-alpha");
    const QString idB = win.parts.chatAppliers.addImageProjectEntry(img, "held-beta");
    QVERIFY(!idA.isEmpty() && !idB.isEmpty());
    const QString sortWas = stencil::gui::g_projectsSortMode;

    bool hidden = false, formed = false, menuUp = false, lit = false, waited = false, folded = false;
    bool inert = false, left = false, renaming = false;
    QTimer::singleShot(0, [&] {
      ProjectsWindow w = projectsWindow();
      if (!w.list || !w.more) {
        if (w.dlg) w.dlg->reject();
        return;
      }
      hidden = !w.more->isVisible();
      w.list->setCurrentItem(rowFor(w.list, idA));
      w.list->onDragStart();
      formed = w.more->isVisible();
      holdAt(w.more->mapToGlobal(w.more->rect().center()));
      QMenu* menu = shownMenuWith(w.dlg, QStringLiteral("Rename"));
      menuUp = menu != nullptr;
      QAction* rename = nullptr;
      if (menu)
        for (QAction* a : menu->actions())
          if (a->text() == QLatin1String("Rename")) rename = a;
      if (rename) {
        holdAt(menu->mapToGlobal(menu->actionGeometry(rename).center()), 60);
        lit = menu->activeAction() == rename;
        QTest::qWait(700);
        waited = menu->isVisible() && !w.dlg->findChild<QWidget*>(QStringLiteral("projectsRenameBox"));
      }
      w.list->onDragEnd();
      folded = menu && !menu->isVisible();
      w.list->onReorder(w.list->row(rowFor(w.list, idA)), w.list->count() - 1);
      w.list->onDragOut(w.list->row(rowFor(w.list, idA)));
      inert = stencil::gui::g_projectsSortMode == sortWas;
      left = !w.more->isVisible();
      settle([&] {
        auto* box = w.dlg->findChild<QWidget*>(QStringLiteral("projectsRenameBox"));
        return box && box->isVisible();
      }, 2000);
      auto* box = w.dlg->findChild<QWidget*>(QStringLiteral("projectsRenameBox"));
      renaming = box && box->isVisible();
      w.dlg->reject();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(hidden, "the ⋯ is only there while a row is held");
    QVERIFY2(formed, "picking a row up brought the ⋯");
    QVERIFY2(menuUp, "held over the ⋯, the row's own menu popped up");
    QVERIFY2(lit, "the item under the held row is lit as a hover lights it");
    QVERIFY2(waited, "resting on it runs nothing, however long");
    QVERIFY2(folded, "the release took it, and the menu folded");
    QVERIFY2(inert, "the release reordered nothing");
    QVERIFY2(left, "the ⋯ left with the drag");
    QVERIFY2(renaming, "Rename ran on the held row once the drag let go");
  }

  // A listing that lands mid-drag rebuilds the rows: the release acts on the row that was picked
  // up, found again by its id, never on whatever row now sits at the index the press saw.
  void aRebuildMidDragKeepsTheHeldRow() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog drags need the offscreen platform");
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QImage img(40, 30, QImage::Format_RGB32);
    img.fill(Qt::darkGreen);
    const QString idA = win.parts.chatAppliers.addImageProjectEntry(img, "rebuilt-alpha");
    const QString idB = win.parts.chatAppliers.addImageProjectEntry(img, "rebuilt-beta");
    const QString sortWas = stencil::gui::g_projectsSortMode;
    const QStringList orderWas = stencil::gui::g_projectsManualOrder;
    int pressedAt = -1;
    QString atPressNow, opened;
    QTimer::singleShot(0, [&] {
      ProjectsWindow w = projectsWindow();
      QComboBox* sort = nullptr;
      for (QComboBox* c : w.dlg ? w.dlg->findChildren<QComboBox*>() : QList<QComboBox*>())
        if (c->findData(QStringLiteral("manual")) >= 0) sort = c;
      if (!w.list || !sort || !rowFor(w.list, idA) || !rowFor(w.list, idB)) {
        if (w.dlg) w.dlg->reject();
        return;
      }
      w.list->setCurrentItem(rowFor(w.list, idA));
      pressedAt = w.list->currentRow();
      w.list->onDragStart();
      // The rebuild: a manual order with the two rows swapped.
      QStringList order;
      for (int i = 0; i < w.list->count(); ++i) {
        const QString id = w.list->item(i)->data(Qt::UserRole).toString();
        const QString key = w.list->item(i)->data(Qt::UserRole + 1).toString() + "|";
        order << key + (id == idA ? idB : id == idB ? idA : id);
      }
      stencil::gui::g_projectsManualOrder = order;
      sort->setCurrentIndex(sort->findData(QStringLiteral("manual")) == 0 ? 1 : 0);
      sort->setCurrentIndex(sort->findData(QStringLiteral("manual")));
      atPressNow = w.list->item(pressedAt)->data(Qt::UserRole).toString();
      // Q_OBJECT-free, so found by dynamic_cast (a findChildren<> cast would take any widget).
      for (QWidget* c : win.findChildren<QWidget*>()) {
        auto* z = dynamic_cast<stencil::gui::ProjectDragZones*>(c);
        if (!z) continue;
        const QRect here = stencil::gui::ProjectDragZones::zoneRect(stencil::gui::ProjectDragZones::Zone::HERE, z->size());
        holdAt(z->mapToGlobal(QPoint(here.left() + 20, here.bottom() - 20)));
      }
      QPointer<QTimer> decline = answerClose(QStringLiteral("Cancel"));
      w.list->onDragEnd();
      w.list->onDragOut(pressedAt);
      opened = static_cast<stencil::gui::ProjectsDialog*>(w.dlg)->getSelectedId();
      settle([&] { return !decline; }, 2000);
      delete decline.data();
      w.dlg->reject();
    });
    win.projectHost.flows.openProjects();
    stencil::gui::g_projectsSortMode = sortWas;
    stencil::gui::g_projectsManualOrder = orderWas;
    QVERIFY2(pressedAt >= 0, "both rows were listed");
    QCOMPARE(atPressNow, idB);   // the rebuild put the other row where the press was
    QCOMPARE(opened, idA);
  }

  // Released on the Remove zone, a local row asks first (Remove project) and goes once answered.
  void aRowReleasedOnRemoveAsksThenGoes() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog drags need the offscreen platform");
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QImage img(40, 30, QImage::Format_RGB32);
    img.fill(Qt::darkRed);
    const QString id = win.parts.chatAppliers.addImageProjectEntry(img, "dropped-on-remove");
    const auto listed = [&win, &id] {
      for (const auto& p : win.projectHost.projectList)
        if (QString::fromStdString(p.meta.id) == id) return true;
      return false;
    };
    QVERIFY(listed());
    Asked asked;
    QTimer::singleShot(0, [&] {
      ProjectsWindow w = projectsWindow();
      if (!w.list || !rowFor(w.list, id)) { if (w.dlg) w.dlg->reject(); return; }
      w.list->setCurrentItem(rowFor(w.list, id));
      w.list->onDragStart();
      for (QWidget* c : win.findChildren<QWidget*>())   // Q_OBJECT-free: dynamic_cast, as above
        if (auto* z = dynamic_cast<stencil::gui::ProjectDragZones*>(c))   // a corner the dialog does not cover
          holdAt(z->mapToGlobal(stencil::gui::ProjectDragZones::zoneRect(stencil::gui::ProjectDragZones::Zone::REMOVE, z->size()).bottomLeft() + QPoint(20, -10)));
      QPointer<QTimer> yes = answerClose(QStringLiteral("OK"), &asked);
      w.list->onDragEnd();
      w.list->onDragOut(w.list->currentRow());
      settle([&] { return !listed(); }, 3000);
      delete yes.data();
      w.dlg->reject();
    });
    win.projectHost.flows.openProjects();
    QCOMPARE(asked.title, QStringLiteral("Remove project"));
    QVERIFY2(!listed(), "answered, the dropped row's project is gone");
  }

  // A row lit under the held row plays the row menu's hover shimmer, as a pointer's hover does.
  void heldRowHoverPlaysTheRowShimmer() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog drags need the offscreen platform");
    const auto motion = withMotion();
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QImage img(40, 30, QImage::Format_RGB32);
    img.fill(Qt::darkYellow);
    const QString id = win.parts.chatAppliers.addImageProjectEntry(img, "shimmer-held");
    QVERIFY(!id.isEmpty());

    bool overlay = false, swept = false;
    QTimer::singleShot(0, [&] {
      ProjectsWindow w = projectsWindow();
      if (!w.list || !w.more) {
        if (w.dlg) w.dlg->reject();
        return;
      }
      w.list->setCurrentItem(rowFor(w.list, id));
      w.list->onDragStart();
      holdAt(w.more->mapToGlobal(w.more->rect().center()), 600);
      QMenu* menu = shownMenuWith(w.dlg, QStringLiteral("Rename"));
      QWidget* sheen = menu ? menu->findChild<QWidget*>(QStringLiteral("menuShimmerOverlay")) : nullptr;
      overlay = sheen != nullptr;
      if (sheen) {
        QAction* color = nullptr;
        QAction* rename = nullptr;
        for (QAction* a : menu->actions()) {
          if (a->text() == QLatin1String("Set color")) color = a;
          if (a->text() == QLatin1String("Rename")) rename = a;
        }
        holdAt(menu->mapToGlobal(menu->actionGeometry(color).center()), 900);
        holdAt(menu->mapToGlobal(menu->actionGeometry(rename).center()), 0);
        for (int i = 0; i < 60 && !swept; ++i) {
          const qreal p = sheen->property("sweepProgress").toReal();
          swept = p > 0.0 && p < 1.0;
          QTest::qWait(5);
        }
      }
      holdAt(w.dlg->mapToGlobal(QPoint(w.dlg->width() / 2, w.dlg->height() - 20)));
      w.list->onDragEnd();
      w.dlg->reject();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(overlay, "the held menu carries the row menu's shimmer");
    QVERIFY2(swept, "the row lit under the drag sweeps it, as a hover does");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.projectsDrag.gui.moc"
