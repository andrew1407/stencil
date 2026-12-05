// MainWindow GUI e2e — the Projects window rebuilt under the user: a server poll that brings nothing
// new rebuilds nothing, an inline rename outlives a rebuild that keeps its row, and a row menu's
// action runs on the row it was opened on however the rebuild re-ordered the list.
// Shared ground is in projectsHeld.gui.hpp, over MainWindow.gui.hpp.
#include "projectsHeld.gui.hpp"
#include "../../support/connectNow.hpp"
#include "../../support/mockRest.hpp"
#include "ProjectsDialog.hpp"
#include "../../../src/dialogs/projects/row/projectsRowChrome.hpp"
#include <QBuffer>
#include <QLineEdit>

namespace {

  QListWidgetItem* rowOf(QListWidget* list, const QString& id, const QString& server = QString()) {
    for (int i = 0; i < list->count(); ++i)
      if (list->item(i)->data(Qt::UserRole).toString() == id &&
          list->item(i)->data(Qt::UserRole + 1).toString() == server)
        return list->item(i);
    return nullptr;
  }

  QListWidget* projectsList(QDialog*& dlg) {
    QListWidget* list = nullptr;
    for (int i = 0; i < 200 && !list; ++i) {
      dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (dlg) list = dlg->findChild<QListWidget*>("projectsList");
      if (!list) QTest::qWait(10);
    }
    return list;
  }

  // The row's ⋯ menu: `whileOpen` runs with it up, then `action` is triggered.
  void runRowMenu(QListWidget* list, QListWidgetItem* it, const QString& action, std::function<void()> whileOpen) {
    list->setCurrentItem(it);
    QTimer::singleShot(0, [action, whileOpen] {
      QMenu* menu = nullptr;
      for (int i = 0; i < 200 && !menu; ++i) {
        menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) QTest::qWait(10);
      }
      if (!menu) return;
      if (whileOpen) whileOpen();
      QAction* picked = nullptr;
      for (QAction* a : menu->actions())
        if (a->text() == action) picked = a;
      menu->close();   // first, as a real pick does: the menu's leave hands focus back before the action runs
      if (picked) picked->trigger();
    });
    emit list->customContextMenuRequested(list->visualItemRect(it).center());
  }

  QWidget* renameBox(QDialog* dlg) { return dlg->findChild<QWidget*>(QStringLiteral("projectsRenameBox")); }

}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QString addProject(MainWindow& win, const char* name) {
    QImage img(40, 30, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    return win.parts.chatAppliers.addImageProjectEntry(img, name);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aPollThatBringsNothingNewRebuildsNothing() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog gestures need the offscreen platform");
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    mock.projects[QStringLiteral("p1")].name = QStringLiteral("Remote");
    {
      QImage img(40, 30, QImage::Format_RGB32);   // the listing shows only projects with a picture
      img.fill(Qt::white);
      QBuffer buf(&mock.projects[QStringLiteral("p1")].original);
      buf.open(QIODevice::WriteOnly);
      img.save(&buf, "PNG");
    }
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QString err;
    QVERIFY2(stencil::test::connectNow(*win.ensureConnections(), mock.url(), QString(), err), qPrintable(err));
    bool polled = false, kept = false;
    QTimer::singleShot(0, [&] {
      QDialog* dlg = nullptr;
      QListWidget* list = projectsList(dlg);
      if (!list) return;
      QListWidgetItem* item = nullptr;
      settle([&] { return (item = rowOf(list, QStringLiteral("p1"), mock.url())) != nullptr; }, 3000);
      const int gets = mock.listGets;
      settle([&] { return mock.listGets > gets && !mock.server.hasPendingConnections(); }, 7000);
      QTest::qWait(200);
      polled = mock.listGets > gets;
      kept = item && rowOf(list, QStringLiteral("p1"), mock.url()) == item;
      dlg->reject();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(polled, "the window never polled the server again");
    QVERIFY2(kept, "an unchanged listing rebuilt the rows");
    beat();
  }

  void anInlineRenameOutlivesARebuildThatKeepsItsRow() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog gestures need the offscreen platform");
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    const QString id = addProject(win, "rename-me");
    QVERIFY(!id.isEmpty());
    bool opened = false, kept = false, arrived = false;
    QTimer::singleShot(0, [&] {
      QDialog* dlg = nullptr;
      QListWidget* list = projectsList(dlg);
      QListWidgetItem* item = list ? rowOf(list, id) : nullptr;
      if (!item) { if (dlg) dlg->reject(); return; }
      runRowMenu(list, item, QStringLiteral("Rename"), [] { QTest::qWait(50); });   // the menu settles open first
      settle([&] { return renameBox(dlg) && renameBox(dlg)->isVisible(); }, 2000);
      QLineEdit* edit = renameBox(dlg) ? renameBox(dlg)->findChild<QLineEdit*>() : nullptr;
      opened = edit != nullptr;
      if (edit) edit->setText(QStringLiteral("half-typed"));
      const QString other = addProject(win, "arrives-meanwhile");
      if (auto* pd = qobject_cast<stencil::gui::ProjectsDialog*>(dlg)) pd->setProjects(win.projectHost.projectList);
      arrived = rowOf(list, other) != nullptr;
      QTest::qWait(100);
      QWidget* box = renameBox(dlg);
      QListWidgetItem* row = rowOf(list, id);
      kept = box && box->isVisible() && box->findChild<QLineEdit*>()->text() == QStringLiteral("half-typed") && row &&
             list->visualItemRect(row).contains(QPoint(list->visualItemRect(row).center().x(), box->geometry().center().y()));
      dlg->reject();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(opened, "the row menu's Rename opened no editor");
    QVERIFY2(arrived, "the rebuild did not bring the new row");
    QVERIFY2(kept, "the rebuild threw away the rename in progress, or left it off its row");
    beat();
  }

  void aRowMenuActsOnItsOwnRowAfterARebuild() {
    if (qApp->platformName() != QLatin1String("offscreen"))
      QSKIP("modal-dialog gestures need the offscreen platform");
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    const QString sortWas = stencil::gui::g_projectsSortMode;
    stencil::gui::g_projectsSortMode = QStringLiteral("name");   // the rebuild's newcomer sorts in above the row
    const QString older = addProject(win, "menu-m");
    const QString newer = addProject(win, "menu-n");
    QVERIFY(!older.isEmpty() && !newer.isEmpty());
    bool current = false, onRow = false;
    QTimer::singleShot(0, [&] {
      QDialog* dlg = nullptr;
      QListWidget* list = projectsList(dlg);
      QListWidgetItem* item = list ? rowOf(list, newer) : nullptr;
      if (!item) { if (dlg) dlg->reject(); return; }
      runRowMenu(list, item, QStringLiteral("Rename"), [&] {
        QTest::qWait(50);   // the menu settles open first
        addProject(win, "menu-a");
        if (auto* pd = qobject_cast<stencil::gui::ProjectsDialog*>(dlg)) pd->setProjects(win.projectHost.projectList);
        current = list->currentItem() == rowOf(list, newer);
      });
      settle([&] { return renameBox(dlg) && renameBox(dlg)->isVisible(); }, 2000);
      QWidget* box = renameBox(dlg);
      QListWidgetItem* row = rowOf(list, newer);
      onRow = box && row && list->visualItemRect(row).contains(QPoint(10, box->geometry().center().y()));
      dlg->reject();
    });
    win.projectHost.flows.openProjects();
    stencil::gui::g_projectsSortMode = sortWas;
    QVERIFY2(current, "the rebuild under the open menu moved the current row off the menu's row");
    QVERIFY2(onRow, "the menu's Rename opened on another row than the one it was opened on");
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.projectsPoll.gui.moc"
