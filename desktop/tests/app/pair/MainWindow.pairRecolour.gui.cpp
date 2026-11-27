// MainWindow GUI e2e — a guest's recolour of a shut shared blank (contracts/pair §6a): the host redraws
// it on the pool at the size of the picture it holds, and a size only a guest named draws nothing.
// Loopback only.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "PairHostStore.hpp"

#include <QImageReader>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static bool waitFor(const std::function<bool()>& ready, int ms = 5000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) QTest::qWait(20);
    return ready();
  }

  static QString recolour(pair::PairHostStore* store, const QString& id, const char* colour) {
    QJsonObject project, out;
    QJsonValue layout;
    store->get(id, project, layout);
    return store->update(id, QJsonObject{{"blankColor", colour}, {"version", project.value("version")}}, out, /*guest=*/true);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aShutBlankIsRedrawnAtTheSizeTheHostHolds() {
    MainWindow host(nullptr, false);
    host.show();
    host.parts.sourceOpener.createBlankImage(QColor("#ffffff"), 40, 30);
    host.projectHost.createLocalProject(QStringLiteral("blank %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    const QString blank = host.projectHost.activeProjectId;
    host.projectHost.flows.resetToBlankEditor();
    QVERIFY(host.projectHost.activeProjectId.isEmpty());
    bool hosted = false;
    host.pairing->host({blank}, [&hosted](bool ok, QString) { hosted = ok; });
    QVERIFY(waitFor([&hosted] { return hosted; }));
    pair::PairHostStore* store = host.pairing->session()->store();

    QJsonObject made;
    const QJsonObject hostile{{"name", "huge"}, {"blankColor", "#ffffff"}, {"hasImage", true}, {"imageW", 65535}, {"imageH", 65535}};
    QCOMPARE(store->create(hostile, /*guest=*/true, made), QString());
    const QString huge = made.value("id").toString();
    QCOMPARE(recolour(store, huge, "#000000"), QString());
    pair::PairFile file;
    QTest::qWait(400);
    QVERIFY2(!store->getFile(huge, QStringLiteral("original"), file).isEmpty(), "a size only a guest named draws nothing");

    QCOMPARE(recolour(store, blank, "#336699"), QString());
    const auto drawn = [&] {
      return store->getFile(blank, QStringLiteral("original"), file).isEmpty() ? QImage::fromData(file.bytes) : QImage();
    };
    QVERIFY2(waitFor([&] { return drawn().pixelColor(5, 5) == QColor("#336699"); }), "the host redraws its shut blank");
    const Project* held = host.projectHost.findProject(blank.toStdString());
    QVERIFY(held && !held->imagePath.isEmpty());
    QCOMPARE(drawn().size(), QImageReader(held->imagePath).size());   // the picture the host holds, at its size
    host.pairing->leave();
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairRecolour.gui.moc"
