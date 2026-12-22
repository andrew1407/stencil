// MainWindow GUI e2e — a tilted project shared while open (contracts/pair §6a): the host hands its guests
// the picture as shown, already turned, and a layout with no `imageTurn`, so a guest turns it exactly once.
// Loopback only.
#include "../../MainWindowPair.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "PairHostStore.hpp"

using namespace stencil::gui;
namespace pair = stencil::net::pair;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void anOpenTiltedProjectIsSharedTurnedOnce() {
    MainWindow host(nullptr, false);
    host.show();
    host.parts.sourceOpener.createBlankImage(QColor("#ffffff"), 40, 30);
    host.projectHost.createLocalProject(QStringLiteral("tilted %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString id = host.projectHost.activeProjectId;
    QVERIFY(host.canvas->tiltImage(30) != 0.0);
    bool hosted = false;
    host.pairing->host({id}, [&hosted](bool ok, QString) { hosted = ok; });
    QVERIFY(waitFor([&hosted] { return hosted; }));
    pair::PairHostStore* store = host.pairing->session()->store();

    pair::PairFile file;
    QCOMPARE(store->getFile(id, QStringLiteral("original"), file), QString());
    const QImage shared = QImage::fromData(file.bytes);
    QCOMPARE(shared.size(), QSize(host.canvas->imageWidth(), host.canvas->imageHeight()));
    QVERIFY2(shared.pixelColor(0, 0).alpha() == 0 && shared.pixelColor(20, 15).alpha() == 255,
             "the picture crosses as shown: its corner already uncovered by the turn");
    QJsonObject project;
    QJsonValue layout;
    QVERIFY(store->get(id, project, layout));
    QVERIFY2(!layout.toObject().contains(QStringLiteral("imageTurn")),
             "the layout carries no turn, so a guest never turns the turned picture again");
    host.pairing->leave();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.pairTilt.gui.moc"
