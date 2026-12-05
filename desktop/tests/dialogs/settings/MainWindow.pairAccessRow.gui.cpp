// MainWindow GUI e2e — the Settings' "New guests join as" choice (contracts/pair §6b): one choice for the whole
// process, so every open window's pairing hears it move, not only the window that applied it.
// Shared ground: MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"

#include <QSignalSpy>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aNewGuestAccessReachesEveryWindowsPairing() {
    MainWindow a(nullptr, /*restoreLast=*/false), b(nullptr, /*restoreLast=*/false);
    QVERIFY(a.pairing && b.pairing);
    const QString was = stencil::net::pair::newGuestAccess();
    const QString picked = was == QLatin1String("view") ? QStringLiteral("edit") : QStringLiteral("view");
    QSignalSpy heardA(a.pairing.get(), &stencil::gui::PairController::changed);
    QSignalSpy heardB(b.pairing.get(), &stencil::gui::PairController::changed);
    stencil::gui::Settings s = a.settings;
    s.pairAccess = picked;
    a.applySettings(s, /*persist=*/false);
    QCOMPARE(stencil::net::pair::newGuestAccess(), picked);
    QVERIFY2(heardA.count() >= 1, "the window that applied it hears it");
    QVERIFY2(heardB.count() >= 1, "and so does its sibling, whose open Pairing window follows it too");
    s.pairAccess = was;
    a.applySettings(s, /*persist=*/false);
    QCOMPARE(stencil::net::pair::newGuestAccess(), was);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pairAccessRow.gui.moc"
