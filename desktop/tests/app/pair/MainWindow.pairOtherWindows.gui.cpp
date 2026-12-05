// MainWindow GUI e2e — two windows of one machine pairing over the window relay (contracts/pair §8): each
// window built with a relay once the app installs one, the host finding the other by its project, the
// question asked over the guest's own window, the pair joined with no code copied, and every name gone after.
#include "../../MainWindow.gui.hpp"
#include "../../dialogs/pair/pairFakes.hpp"
#include "PairController.hpp"
#include "PairWindows.hpp"
#include "WindowRelay.hpp"

#include <QDialog>
#include <QDir>
#include <QTemporaryDir>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

namespace {
  // The process's signaling put back however a case ends: a failed check returns early.
  struct KeepSignaling {
    pair::PairSignaling before = pair::signaling();
    ~KeepSignaling() { pair::signaling() = before; }
  };
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  // No relay installed, as in every other suite: a window has no windows to list.
  void noRelayNoWindows() {
    MainWindow win(nullptr, false);
    QVERIFY(!win.pairing->windows);
  }

  void twoWindowsPairOverTheRelay() {
    QTemporaryDir scratch;
    const QString dir = scratch.path() + QStringLiteral("/pairWindows");
    const KeepSignaling restore;
    pairfakes::installFakeSignaling();
    pair::installWindowRelay(dir);
    {
      MainWindow host(nullptr, false), guest(nullptr, false);
      host.show();
      guest.show();
      QVERIFY(QTest::qWaitForWindowExposed(&guest));
      QVERIFY(host.pairing->windows && guest.pairing->windows);
      QList<PairWindowsSection::Window> seen;
      bool isFound = false;
      host.pairing->windows->sectionHooks().discover([&](const QList<PairWindowsSection::Window>& w) {
        seen = w;
        isFound = true;
      });
      QTRY_VERIFY(isFound);
      QCOMPARE(seen.size(), 1);
      QCOMPARE(seen.first().id, guest.pairing->windows->getRelay()->id());
      QCOMPARE(seen.first().label, QStringLiteral("Window with no project"));

      QWidget* askedOver = nullptr;
      QTimer join;
      connect(&join, &QTimer::timeout, &join, [&] {
        auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dlg || dlg->objectName() != QLatin1String("stencilConfirmModal")) return;
        join.stop();
        askedOver = dlg->parentWidget();
        dlg->accept();
      });
      join.start(10);
      bool isLetIn = false;
      host.pairing->windows->open(seen.first().id, QStringLiteral("edit"), [&](bool ok, const QString&, bool) { isLetIn = ok; });
      QTRY_VERIFY_WITH_TIMEOUT(guest.pairing->state().status == QLatin1String("joined"), 5000);
      QTRY_VERIFY(isLetIn);
      QCOMPARE(askedOver, static_cast<QWidget*>(&guest));
      QCOMPARE(host.pairing->state().peers.size(), 1);
      guest.pairing->leave();
      host.pairing->leave();
    }
    QVERIFY2(QDir(dir).entryList(QDir::Files).isEmpty(), "both windows took their names back on close");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pairOtherWindows.gui.moc"
