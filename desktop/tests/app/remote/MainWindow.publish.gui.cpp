// MainWindow GUI e2e — creating a server project against the in-process REST stand-in: the canvas
// goes up as the project's original, its PNG encoded off the GUI thread, and the window links it.
// A blank copied on its server keeps its colour. Shared ground is in MainWindow.gui.hpp and coEditGui.hpp.
#include "../../MainWindow.gui.hpp"
#include "../../support/connectNow.hpp"
#include "../../support/recordingSink.hpp"
#include "coEditGui.hpp"
#include "ProjectCopy.hpp"
#include "../../../src/app/remote/RemoteSession.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void createOnServerUploadsTheOriginalAndLinks() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    QPointer<MainWindow> win = new MainWindow(nullptr, false);
    win->setAttribute(Qt::WA_DeleteOnClose);
    CanvasWidget* canvas = openLoaded(*win);
    QVERIFY(canvas->hasImage());
    QString err;
    QVERIFY2(stencil::test::connectNow(*win->ensureConnections(), mock.url(), QString(), err),
             qPrintable(err));

    bool linked = false;
    win->projectHost.flows.createServerProject(mock.url(), QStringLiteral("Published"), [&] { linked = true; });
    QTRY_VERIFY(linked);
    QCOMPARE(mock.created, 1);
    const QImage uploaded = QImage::fromData(mock.projects.value(QStringLiteral("p1")).original, "PNG");
    QCOMPARE(uploaded.size(), QSize(canvas->imageWidth(), canvas->imageHeight()));
    QCOMPARE(uploaded.pixelColor(12, 12), canvas->getImage().pixelColor(12, 12));
    QCOMPARE(win->remote.session->getLink().id, QStringLiteral("p1"));

    win->close();
    QTRY_VERIFY(win.isNull());
  }

  // An original that never went up leaves the window unlinked: a later save sends no original.
  void aFailedUploadLinksNothing() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    mock.holdUploads = true;
    QPointer<MainWindow> win = new MainWindow(nullptr, false);
    win->setAttribute(Qt::WA_DeleteOnClose);
    CanvasWidget* canvas = openLoaded(*win);
    QVERIFY(canvas->hasImage());
    auto owned = std::make_unique<stencil::test::RecordingSink>();
    stencil::test::RecordingSink* notices = owned.get();
    win->notify->setSystemSink(std::move(owned));
    win->notify->setChannel(stencil::gui::NotifyChannel::SYSTEM);
    QString err;
    QVERIFY2(stencil::test::connectNow(*win->ensureConnections(), mock.url(), QString(), err), qPrintable(err));

    bool linked = false;
    win->projectHost.flows.createServerProject(mock.url(), QStringLiteral("Published"), [&] { linked = true; });
    QTRY_COMPARE(mock.heldOriginals.size(), 1);
    mock.heldOriginals.first().socket->abort();
    QTRY_COMPARE(notices->count(QStringLiteral("image upload failed")), 1);
    QVERIFY(!linked);
    QVERIFY(win->remote.session->getLink().address.isEmpty());

    win->close();
    QTRY_VERIFY(win.isNull());
  }

  // The create request carries the blank's fill (browser createRemoteProject): without it the copy is a
  // plain picture that the Blank swatch can no longer recolour.
  void aBlankCopiedOnItsServerKeepsItsColour() {
    stencil::test::MockRest mock;
    QVERIFY(mock.listen());
    seedProject(mock, QStringLiteral("p1"), QStringLiteral("Shared"), QColor("#112233"));
    QPointer<MainWindow> win = newShownWindow();
    QString err;
    QVERIFY2(stencil::test::connectNow(*win->ensureConnections(), mock.url(), QString(), err), qPrintable(err));
    win->projectHost.flows.openServerProject(mock.url(), QStringLiteral("p1"));
    QTRY_VERIFY(win->canvas->hasImage());
    QTRY_VERIFY(!win->remote.reloading);
    win->projectHost.docSource.blankColor = QStringLiteral("#112233");
    stencil::gui::CopyRequest req;
    req.what = stencil::support::CopyScope::IMAGE;
    bool finished = false, ok = false;
    win->projectHost.copy.run(req, [&](bool made, QString, QString) { finished = true; ok = made; });
    QTRY_VERIFY(finished);
    QVERIFY(ok);
    QCOMPARE(mock.lastCreate.value("blankColor").toString(), QStringLiteral("#112233"));
    win->close();
    QTRY_VERIFY(win.isNull());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.publish.gui.moc"
