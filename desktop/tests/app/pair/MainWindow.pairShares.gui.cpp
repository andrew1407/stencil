// MainWindow GUI e2e — the Pairing window's Projects to share: folded above five projects, its
// count, and the user's choice kept; Select all / Clear all ticking every row, its words following,
// never folding the list; and the list's four-row cap keeping the window's height. Fake hooks only.
#include "../../MainWindow.gui.hpp"
#include "PairDialog.hpp"

#include <QListWidget>

using namespace stencil::gui;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QList<PairDialog::ShareRow> rows(int n) {
    QList<PairDialog::ShareRow> out;
    for (int i = 0; i < n; ++i) out << PairDialog::ShareRow{QStringLiteral("p%1").arg(i), QStringLiteral("project %1").arg(i), i == 0};
    return out;
  }

  static PairDialog::State stateOf(const char* status, const char* role = "") {
    return PairDialog::State{QLatin1String(role), QLatin1String(status), {}, {}, {}, true, false};
  }

  template <typename T>
  static T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  static void showUp(QDialog& dlg) {
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTest::qWait(50);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Every opening starts folded, however many projects (user report), the header counting ticked of all; a toggle
  // stands while the window lives.
  void projectsToShareOpenFolded() {
    PairDialog::Hooks h;
    h.state = [] { return stateOf("idle"); };
    PairDialog five(h, rows(5));
    showUp(five);
    QVERIFY(!find<QWidget>(&five, "pairShareHead")->property("expanded").toBool());
    QVERIFY(!find<QListWidget>(&five, "pairShareList")->isVisible());
    QCOMPARE(find<QLabel>(&five, "pairShareCount")->text(), QString("1 of 5"));
    PairDialog seven(h, rows(7));
    showUp(seven);
    auto* head = find<QWidget>(&seven, "pairShareHead");
    auto* list = find<QListWidget>(&seven, "pairShareList");
    auto* count = find<QLabel>(&seven, "pairShareCount");
    QVERIFY2(!head->property("expanded").toBool() && !list->isVisible(), "seven projects open folded");
    QCOMPARE(count->text(), QString("1 of 7"));
    QVERIFY(count->isVisible());
    QTest::mouseClick(head, Qt::LeftButton);
    QTRY_VERIFY2(list->isVisible() && head->property("expanded").toBool(), "a click on the header opens the list");
    list->item(3)->setCheckState(Qt::Checked);
    QCOMPARE(count->text(), QString("2 of 7"));
    seven.refresh();
    QVERIFY2(list->isVisible(), "the user's choice stands through a refresh");
    QTest::keyClick(head, Qt::Key_Space);
    QTRY_VERIFY2(!list->isVisible(), "Space on the header folds it again");
    PairDialog none(h, {});
    showUp(none);
    QVERIFY(find<QLabel>(&none, "pairShareCount")->isHidden());
    QTest::mouseClick(find<QWidget>(&none, "pairShareHead"), Qt::LeftButton);
    const QString line = QStringLiteral("No saved projects yet — save a project to share it");
    QLabel* empty = nullptr;
    for (QLabel* l : none.findChildren<QLabel*>(QStringLiteral("pairHint"))) empty = l->text() == line ? l : empty;
    QTRY_VERIFY2(empty && empty->isVisible(), "no projects: the empty line stands in for the list");
  }

  // The header's toggle ticks or unticks every row, its words following; it never folds the list.
  void selectAllTicksEveryProject() {
    PairDialog::State s = stateOf("idle");
    PairDialog::Hooks h;
    h.state = [&s] { return s; };
    PairDialog dlg(h, rows(3));
    showUp(dlg);
    auto* all = find<QPushButton>(&dlg, "pairShareAll");
    auto* list = find<QListWidget>(&dlg, "pairShareList");
    auto* head = find<QWidget>(&dlg, "pairShareHead");
    QTest::mouseClick(head, Qt::LeftButton);
    QTRY_VERIFY(list->isVisible());
    QCOMPARE(all->text(), QString("Select all"));
    QTest::mouseClick(all, Qt::LeftButton);
    for (int i = 0; i < list->count(); ++i) QCOMPARE(list->item(i)->checkState(), Qt::Checked);
    QCOMPARE(all->text(), QString("Clear all"));
    QCOMPARE(find<QLabel>(&dlg, "pairShareCount")->text(), QString("3 of 3"));
    QVERIFY2(head->property("expanded").toBool() && list->isVisible(), "the click folds nothing");
    QTest::mouseClick(all, Qt::LeftButton);
    for (int i = 0; i < list->count(); ++i) QCOMPARE(list->item(i)->checkState(), Qt::Unchecked);
    QCOMPARE(all->text(), QString("Select all"));
    list->item(1)->setCheckState(Qt::Checked);
    QCOMPARE(all->text(), QString("Select all"));
    s = stateOf("joined", "guest");
    dlg.refresh();
    QVERIFY2(!all->isEnabled() && !list->isEnabled(), "greyed with the list for a guest: only the host shares");
    QTest::mouseClick(all, Qt::LeftButton);
    QVERIFY2(head->property("expanded").toBool() && list->item(0)->checkState() == Qt::Unchecked,
             "a press on the greyed toggle neither ticks nor folds");
    PairDialog none(h, {});
    QVERIFY(!find<QPushButton>(&none, "pairShareAll")->isEnabled());
  }

  // Past four rows the list scrolls: forty projects open no taller than five.
  void manyProjectsKeepTheWindowsHeight() {
    PairDialog::Hooks h;
    h.state = [] { return stateOf("idle"); };
    PairDialog five(h, rows(5));
    showUp(five);
    QTest::mouseClick(find<QWidget>(&five, "pairShareHead"), Qt::LeftButton);
    QTRY_VERIFY(find<QListWidget>(&five, "pairShareList")->isVisible());
    PairDialog forty(h, rows(40));
    showUp(forty);
    QTest::mouseClick(find<QWidget>(&forty, "pairShareHead"), Qt::LeftButton);
    QTRY_VERIFY(find<QListWidget>(&forty, "pairShareList")->isVisible());
    QTRY_COMPARE(forty.height(), five.height());
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairShares.gui.moc"
