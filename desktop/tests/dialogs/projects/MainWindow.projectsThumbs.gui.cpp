// MainWindow GUI e2e — the Projects dialog's thumbnails: the rows open before their pictures, each
// picture arrives composed at thumbnail scale, and a reopen serves it cached; a server row whose
// files give no picture falls back to its listed source URL through the strict guard only.
// Shared ground is in projectsHeld.gui.hpp, over MainWindow.gui.hpp.
#include "projectsHeld.gui.hpp"
#include "../../support/connectNow.hpp"
#include "../../support/mockRest.hpp"
#include <QTcpServer>

namespace {

  QListWidgetItem* rowOf(QListWidget* list, const QString& id) {
    for (int i = 0; list && i < list->count(); ++i)
      if (list->item(i)->data(Qt::UserRole).toString() == id) return list->item(i);
    return nullptr;
  }

  QPixmap thumbOf(QListWidgetItem* it) {
    return it ? it->data(Qt::UserRole + 2).value<QPixmap>() : QPixmap();
  }

  QListWidget* openList() {
    for (int i = 0; i < 200; ++i) {
      if (auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
        if (auto* list = dlg->findChild<QListWidget*>("projectsList")) return list;
      QTest::qWait(10);
    }
    return nullptr;
  }

  void closeDialog() {
    if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->reject();
  }

}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void thumbnailsArriveLazilyAndReopenCached() {
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QImage img(2400, 1600, QImage::Format_RGB32);
    img.fill(Qt::white);
    const QString id = win.parts.chatAppliers.addImageProjectEntry(img, QStringLiteral("thumb-row"));
    QVERIFY(!id.isEmpty());
    stencil::gui::Project* pr = win.projectHost.findProject(id.toStdString());
    QVERIFY(pr);
    stencil::core::Line line;
    line.points = {{0, 800}, {2400, 800}};
    line.color = "#ff0000";
    line.thickness = 60;
    pr->lines = {line};
    pr->cropRect = stencil::core::CropRect{0, 0, 2400, 1600};
    pr->meta.updatedAt += 1;

    bool placeholderFirst = false;
    QPixmap arrived;
    QTimer::singleShot(0, [&] {
      QListWidget* list = openList();
      placeholderFirst = rowOf(list, id) && thumbOf(rowOf(list, id)).isNull();
      for (int i = 0; i < 500 && thumbOf(rowOf(list, id)).isNull(); ++i) QTest::qWait(10);
      arrived = thumbOf(rowOf(list, id));
      closeDialog();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(placeholderFirst, "the row waited for its picture instead of opening at once");
    QVERIFY2(!arrived.isNull(), "the row's picture never arrived");
    QCOMPARE(arrived.size(), QSize(320, 213));
    const QImage shot = arrived.toImage();
    const QColor mid = shot.pixelColor(160, 106);
    QVERIFY2(mid.red() > 200 && mid.green() < 80, "the line was not composed onto the thumbnail");
    QCOMPARE(shot.pixelColor(160, 20), QColor(Qt::white));

    bool cachedAtOnce = false;
    QTimer::singleShot(0, [&] {
      QListWidget* list = openList();
      cachedAtOnce = !thumbOf(rowOf(list, id)).isNull();
      closeDialog();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(cachedAtOnce, "an unchanged project was composed again instead of served cached");

    // An edit changes what the picture shows, so the next open composes it afresh.
    pr->lines.clear();
    pr->meta.updatedAt += 1;
    bool staleServed = true;
    QPixmap redone;
    QTimer::singleShot(0, [&] {
      QListWidget* list = openList();
      staleServed = !thumbOf(rowOf(list, id)).isNull();
      for (int i = 0; i < 500 && thumbOf(rowOf(list, id)).isNull(); ++i) QTest::qWait(10);
      redone = thumbOf(rowOf(list, id));
      closeDialog();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(!staleServed, "an edited project was served its old picture");
    QVERIFY(!redone.isNull());
    QCOMPARE(redone.toImage().pixelColor(160, 106), QColor(Qt::white));
  }

  // A shared record's `source` is the record writer's choice: the fallback fetch is strict, so a
  // loopback address it names is never dialled (a URL the user typed may reach loopback; this may not).
  void aServerRowsSourceFallbackNeverDialsLoopback() {
    QTcpServer sink;
    QVERIFY(sink.listen(QHostAddress::LocalHost, 0));
    int dialled = 0;
    QObject::connect(&sink, &QTcpServer::newConnection, [&] {
      while (QTcpSocket* s = sink.nextPendingConnection()) { ++dialled; s->close(); }
    });
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    stencil::test::MockProject& p = mock.projects[QStringLiteral("p1")];
    p.name = QStringLiteral("Shared");
    p.original = "not a picture";   // listed with a picture, yet none decodes: the source is next
    p.source = QStringLiteral("http://127.0.0.1:%1/picture.png").arg(sink.serverPort());
    MainWindow win(nullptr, false);
    QVERIFY(held::showForProjects(win));
    QString err;
    QVERIFY2(stencil::test::connectNow(*win.ensureConnections(), mock.url(), QString(), err), qPrintable(err));
    bool listed = false, fellBack = false;
    QPixmap thumb;
    QTimer::singleShot(0, [&] {
      QListWidget* list = openList();
      for (int i = 0; i < 300 && !rowOf(list, QStringLiteral("p1")); ++i) QTest::qWait(10);
      listed = rowOf(list, QStringLiteral("p1")) != nullptr;
      for (int i = 0; i < 300 && mock.originalGets == 0; ++i) QTest::qWait(10);
      fellBack = mock.originalGets > 0;
      QTest::qWait(600);   // the source fetch would be under way by now: an absence has no event to wait for
      thumb = thumbOf(rowOf(list, QStringLiteral("p1")));
      closeDialog();
    });
    win.projectHost.flows.openProjects();
    QVERIFY2(listed && fellBack, "the server row never reached its source fallback");
    QCOMPARE(dialled, 0);
    QVERIFY2(thumb.isNull(), "a refused source still drew a picture");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.projectsThumbs.gui.moc"
