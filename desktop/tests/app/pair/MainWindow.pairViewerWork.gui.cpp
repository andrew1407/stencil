// MainWindow GUI e2e — a guest's work beside its host (contracts/pair §6a, §6b): a viewer is never asked
// "host or here?", its new picture stays a local project, and every door that would write to the host
// (Save, Move or Copy to host, a project created there) refuses with the view-only reason before any
// request; an editor's unsent edit is dropped, not refused, when it is made a viewer, its canvas the
// host's again; a drag cut short puts its line back; and a skin's scene leaves the host's project
// rather than landing on it. Loopback only.
#include "../../MainWindow.gui.hpp"
#include "ProjectsDialog.hpp"

#include "../remote/coEditGui.hpp"
#include "../../../src/app/pair/PairController.hpp"
#include "../../../src/app/pair/PairTarget.hpp"
#include "ProjectTransferController.hpp"
#include "RemoteSyncController.hpp"

#include <QMouseEvent>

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

  // `host` shares its open local project (a white picture); `guest` joins it as an editor and follows.
  static bool pairUp(MainWindow& host, MainWindow& guest) {
    PairFollow::writeOn(true);
    host.show();
    guest.show();
    host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    host.projectHost.createLocalProject(QStringLiteral("viewer work %1").arg(QDateTime::currentMSecsSinceEpoch()), false);
    bool hosted = false, joined = false;
    host.pairing->host({}, [&hosted](bool ok, QString) { hosted = ok; });
    if (!waitFor([&hosted] { return hosted; })) return false;
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };
    opts.secret = QStringLiteral("viewer-work-secret");
    host.pairing->addGuestLink(hostEnd, opts);
    guest.pairing->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return waitFor([&] { return joined && guest.canvas->hasImage(); }) &&
           waitFor([&] { return guest.remote.session->getLink().address == guest.pairing->state().address; });
  }

  static bool makeViewer(MainWindow& host, MainWindow& guest) {
    int id = 0;
    for (const pair::PairHost::GuestView& g : host.pairing->state().peers)
      if (!g.own) id = g.id;
    return host.pairing->setGuestAccess(id, QStringLiteral("view")) &&
           waitFor([&] { return guest.pairing->state().access == QLatin1String("view"); });
  }

  static bool toastSays(MainWindow& w, const QString& words) {
    const QLabel* t = w.notify->toasts()->lastToast();
    return t && t->text().contains(words);
  }

  static qsizetype hostProjects(MainWindow& host) { return host.pairing->session()->store()->ids().size(); }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aViewersNewWorkStaysHere() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    QVERIFY(pairUp(host, guest));
    const QString address = guest.pairing->state().address;
    QCOMPARE(pairTarget::targetUrls(guest.pairing.get(), {address}), QStringList{address});   // an editor is offered its host
    QVERIFY(makeViewer(host, guest));
    QVERIFY(guest.pairing->viewer());
    QVERIFY2(pairTarget::targetUrls(guest.pairing.get(), {address}).isEmpty(), "a viewer's pickers leave the host out");
    QVERIFY2(pairTarget::projectsPair(guest.pairing.get()).viewer, "its Projects rows offer no Save, Move or Copy to host");
    int asked = 0;
    const pairTarget::Ask ask = [&asked](const QString&) -> std::optional<bool> { ++asked; return true; };
    QVERIFY2(!pairTarget::placeNewImage(guest.pairing.get(), QString(), address, true, ask, {}), "a pick of the host is refused");
    const std::optional<pairTarget::Placed> local = pairTarget::placeNewImage(guest.pairing.get(), QString(), QString(), false, ask, {});
    QVERIFY2(local && local->address.isEmpty() && asked == 0, "a viewer is never asked: its new image stays here");

    const qsizetype before = hostProjects(host);
    const std::optional<pairTarget::Placed> placed = guest.parts.sourceOpener.placeNewImage(QString(), false);
    QVERIFY2(placed && placed->address.isEmpty() && placed->fresh, "on the host's project it starts a fresh local editor");
    QVERIFY(guest.remote.session->getLink().address.isEmpty());
    guest.parts.sourceOpener.createBlankImage(QColor("#00ff00"), 120, 80);
    QVERIFY2(guest.canvas->hasImage() && !guest.projectHost.activeProjectId.isEmpty() &&
                 guest.remote.session->getLink().address.isEmpty(), "the new blank is a local project");

    const QString mine = guest.projectHost.activeProjectId;
    guest.projectTransfer->moveLocalProjectToServer(address, mine, /*keepLocal=*/true);
    QVERIFY2(toastSays(guest, QString::fromUtf8(pairTarget::VIEW_ONLY)), "Save to host says why it refuses");
    guest.projectTransfer->copyLocalProjectToServer(address, mine, QStringLiteral("copy"));
    QVERIFY(toastSays(guest, QString::fromUtf8(pairTarget::VIEW_ONLY)));
    guest.projectHost.flows.createServerProject(address, QStringLiteral("refused"));
    QVERIFY(toastSays(guest, QString::fromUtf8(pairTarget::VIEW_ONLY)));
    QTest::qWait(400);
    QCOMPARE(hostProjects(host), before);
    QVERIFY2(!guest.pairing->links.all().contains(mine) && guest.remote.session->getLink().address.isEmpty(), "nothing was linked");
    host.pairing->leave();
  }

  // Made a viewer before its edit's push went out: the push is dropped unsent, so no failure is shown,
  // and the editor shows the host's project again.
  void anUnsentEditGoesWhenMadeAViewer() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    QVERIFY(pairUp(host, guest));
    QVERIFY(host.canvas->allLines().empty());
    // The push waits its full 1.5 s max-wait: the flip lands well inside it, and the wait below outlasts it.
    guest.remoteSync->setPushDelay(1500);
    guest.canvas->commitLines({stencil::guitest::lineAt(20)});
    QVERIFY(makeViewer(host, guest));
    QVERIFY(waitFor([&] { return guest.canvas->compareReadOnly(); }));
    QVERIFY2(waitFor([&] { return guest.canvas->allLines().empty(); }), "the canvas is the host's again");
    QTest::qWait(1800);
    QVERIFY2(host.canvas->allLines().empty() && guest.canvas->allLines().empty(), "the edit reached the host neither way");
    QVERIFY2(!toastSays(guest, QStringLiteral("Server save failed")), "no failed push is shown");
    host.pairing->leave();
  }

  // What the flip to viewer does to a drag in flight: its line goes back, and the rest of the press commits nothing.
  void aCancelledDragPutsItsLineBack() {
    CanvasWidget c;
    QImage img(300, 200, QImage::Format_RGB32);
    img.fill(Qt::gray);
    c.loadFromImage(img);
    c.resize(c.imageWidth(), c.imageHeight());
    stencil::core::Line line;
    line.points = {{50, 50}, {150, 50}, {150, 150}};
    c.commitLines({line});
    const int steps = c.historySize();
    const auto send = [&c](QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons held) {
      QMouseEvent e(type, QPointF(at), c.mapToGlobal(at), button, held, Qt::AltModifier);
      QCoreApplication::sendEvent(&c, &e);
    };
    send(QEvent::MouseButtonPress, {100, 50}, Qt::LeftButton, Qt::LeftButton);
    send(QEvent::MouseMove, {100, 60}, Qt::NoButton, Qt::LeftButton);
    QCOMPARE(c.getLines()[0].points[0].y, 60.0);   // the segment is on the move
    c.cancelGesture();
    QCOMPARE(c.getLines()[0].points[0].y, 50.0);
    send(QEvent::MouseMove, {100, 70}, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, {100, 70}, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(c.getLines()[0].points[1].y, 50.0);
    QCOMPARE(c.historySize(), steps);
  }

  // A guest's own empty project on the host, and the skin's word on that empty editor: the scene is
  // local work, never the host's project's.
  void aSkinSceneLeavesTheHostsProject() {
    MainWindow host(nullptr, false), guest(nullptr, false);
    QVERIFY(pairUp(host, guest));
    const QString address = guest.pairing->state().address;
    guest.projectHost.flows.resetToBlankEditor();
    QVERIFY(waitFor([&] { return !guest.canvas->hasImage(); }));
    const qsizetype before = hostProjects(host);
    guest.projectHost.flows.createServerProject(address, QStringLiteral("empty on the host"));
    QVERIFY(waitFor([&] { return hostProjects(host) == before + 1 && guest.remote.session->getLink().address == address; }));
    const QString onHost = guest.remote.session->getLink().id;
    QVERIFY(!guest.canvas->hasImage());
    guest.parts.theme.toggleWebcore();
    // A skin project kept from before opens instead of a new scene; its picture decodes off the GUI thread.
    QVERIFY2(waitFor([&] { return guest.remote.session->getLink().address.isEmpty(); }), "the scene leaves the host's project first");
    QVERIFY2(waitFor([&] { return guest.canvas->hasImage() && !guest.projectHost.activeProjectId.isEmpty(); }), "and lands as a local project");
    QTest::qWait(600);
    QJsonObject record;
    QJsonValue layout;
    QVERIFY(host.pairing->session()->store()->get(onHost, record, layout));
    int lw = 0, lh = 0;
    QVERIFY2(!layout.isObject() || fileStore::parseLayoutJson(layout.toObject(), lw, lh).empty(), "no skin line reached the host");
    guest.parts.theme.toggleWebcore();   // off again

    // The host's own editor on an image-less shared project: the scene leaves its pairing link too.
    const QString own = host.pairing->state().address;
    host.projectHost.flows.resetToBlankEditor();
    QVERIFY(waitFor([&] { return !host.canvas->hasImage(); }));
    host.projectHost.flows.createServerProject(own, QStringLiteral("empty, shared by the host"));
    QVERIFY(waitFor([&] { return host.remote.session->getLink().address == own; }));
    const QString shared = host.remote.session->getLink().id;
    host.parts.theme.toggleWebcore();
    // Off the empty shared project; a host following its editor may share the scene's own project in turn (§6a).
    QVERIFY2(waitFor([&] { return host.canvas->hasImage() && host.remote.session->getLink().id != shared; }),
             "the host's scene is not the empty shared project's picture");
    QTest::qWait(600);
    QVERIFY(host.pairing->session()->store()->get(shared, record, layout));
    QVERIFY2(!layout.isObject() || fileStore::parseLayoutJson(layout.toObject(), lw, lh).empty(), "no skin line reached the shared project");
    host.parts.theme.toggleWebcore();
    host.pairing->leave();
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.pairViewerWork.gui.moc"
