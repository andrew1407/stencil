// Following the host (contracts/pair §6a) over loopback links between real PairControllers: the
// focus sent on each welcome and each editor move, a project opened by the host shared on the way,
// a guest asking once (kept on a no) and clearing on null only over a host project, an unshare
// leading to null, the setting off sending nothing, and focusOf dropping what is not a focus; the
// setting kept in memory after one read, and an invite made while hosting still starts.
#include "PairController.hpp"
#include "ServerClient.hpp"
#include "fileStore.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <functional>
#include <memory>

#include "../../support/check.hpp"

using namespace stencil::gui;
namespace pair = stencil::net::pair;

namespace {

  bool pumpUntil(const std::function<bool()>& ready, int ms = 3000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      QThread::msleep(2);
    }
    return ready();
  }

  void settle(int ms = 150) { pumpUntil([] { return false; }, ms); }

  struct Guest {
    stencil::net::ConnectionManager* mgr = nullptr;
    std::unique_ptr<PairController> c;
    QString linkAddress, linkId;
    bool work = true, answer = true;
    int asks = 0, clears = 0, feed = 0;
    QStringList opened;
  };

  std::unique_ptr<Guest> makeGuest(QObject* owner, const QString& name, bool work, bool answer) {
    auto g = std::make_unique<Guest>();
    g->mgr = new stencil::net::ConnectionManager(owner);
    g->work = work;
    g->answer = answer;
    Guest* p = g.get();
    PairController::Hooks h{[p] { return p->mgr; }, [name] { return name; }, {}, {}, {}, {}, {},
                            {}, {}, {}, {}, {}, {}};
    h.linkAddress = [p] { return p->linkAddress; };
    h.linkId = [p] { return p->linkId; };
    h.hasWork = [p] { return p->work; };
    h.confirmFollow = [p](const QString&, const QString&) { ++p->asks; return p->answer; };
    h.openRemote = [p](const QString&, const QString& id) { p->opened << id; };
    h.clearEditor = [p] { ++p->clears; };
    g->c = std::make_unique<PairController>(owner, h);
    return g;
  }

  bool join(PairController& host, Guest& g) {
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = QStringLiteral("follow-secret");
    host.addGuestLink(hostEnd, opts);
    bool joined = false;
    g.c->join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    if (!pumpUntil([&joined] { return joined; })) return false;
    if (auto* client = g.mgr->find(g.c->state().address))
      QObject::connect(client->transportFeed(), &stencil::net::TransportFeed::projectUpdated, g.mgr, [p = &g] { ++p->feed; });
    return true;
  }

  void checkFocusOf() {
    pair::PairFocus f;
    check(pair::focusOf(QJsonObject{{"type", "focus"}, {"projectId", QJsonValue()}, {"name", "x"}}, f) &&
              f.projectId.isEmpty() && f.name.isEmpty(), "a null focus names no project and no name");
    check(!pair::focusOf(QJsonObject{{"projectId", QString(pair::config().caps.maxIdChars + 1, 'a')}}, f),
          "an id past caps.maxIdChars is dropped");
    check(!pair::focusOf(QJsonObject{{"projectId", ""}}, f) && !pair::focusOf(QJsonObject{{"projectId", 7}}, f) &&
              !pair::focusOf(QJsonObject{{"name", "no id"}}, f), "an empty, a numeric and a missing id are dropped");
    const QString longName = QStringLiteral("a\x01" "b\x7f") + QString(400, 'n');
    check(pair::focusOf(QJsonObject{{"projectId", "p1"}, {"name", longName}}, f) && f.projectId == QLatin1String("p1") &&
              f.name.startsWith(QLatin1String("abn")) && f.name.size() == pair::config().caps.maxProjectNameChars,
          "a name loses its control characters and is cut to caps.maxProjectNameChars");
  }

  // The flag is read from its file once per state dir and kept: asking again opens nothing.
  void checkFollowPref() {
    PairFollow::writeOn(false);
    check(!PairFollow::readOn(), "readOn answers what writeOn stored");
    QFile f(fileStore::stateDir() + QStringLiteral("/pairFollow.json"));
    check(f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write("{\"follow\":true}") > 0, "the file is rewritten behind it");
    f.close();
    check(!PairFollow::readOn(), "a second readOn does not reopen the file");
    const QByteArray home = qgetenv("STENCIL_STATE_DIR");
    QTemporaryDir other;
    qputenv("STENCIL_STATE_DIR", other.path().toUtf8());
    check(PairFollow::readOn(), "another state dir is read afresh: no file there reads as on");
    if (home.isEmpty()) qunsetenv("STENCIL_STATE_DIR");
    else qputenv("STENCIL_STATE_DIR", home);
  }

  // A radio's invite as far as the controller needs one: its code is ready on the next turn.
  class StubInvite : public pair::PairInvite {
   public:
    explicit StubInvite(QObject* parent) : pair::PairInvite(parent) {
      QTimer::singleShot(0, this, [this] { emit codeReady(QStringLiteral("STUB-OFFER")); });
    }
    void accept(const QString&) override {}
    void cancel() override {}
    QString secret() const override { return QStringLiteral("stub-secret"); }
  };

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  checkFocusOf();
  checkFollowPref();
  pair::signaling().invite = [](const QString&, const pair::IceServers&, QObject* p) -> pair::PairInvite* { return new StubInvite(p); };
  PairFollow::writeOn(true);
  QObject owner;
  auto* hostMgr = new stencil::net::ConnectionManager(&owner);
  QString shown = QStringLiteral("p1");
  QStringList relinked;
  PairController::Hooks hh{[hostMgr] { return hostMgr; }, [] { return QStringLiteral("Desk"); }, [&shown] { return shown; },
                           [](const QString& id) -> std::optional<pair::PairEntry> {
                             if (!id.startsWith('p')) return std::nullopt;
                             return pair::PairEntry{QJsonObject{{"id", id}, {"name", "Name " + id}, {"createdAt", 1}, {"updatedAt", 1}},
                                                    QJsonValue::Null, {}};
                           },
                           {}, [&relinked](const QString&, const QString& id, qint64) { relinked << id; }, {},
                           {}, {}, {}, {}, {}, {}};
  PairController host(&owner, hh);
  check(host.state().follow, "guests follow the host's editor by default");
  bool hosted = false;
  host.host({QStringLiteral("p1"), QStringLiteral("p2")}, [&hosted](bool ok, QString) { hosted = ok; });
  int invited = 0;   // New invite pressed before the start has answered: 1 made, -1 refused
  host.invite([&invited](bool ok, int, QString) { invited = ok ? 1 : -1; });
  check(pumpUntil([&hosted] { return hosted; }) && relinked == QStringList{"p1"}, "the host's open project goes through its responder");
  check(pumpUntil([&invited] { return invited != 0; }) && invited == 1 && host.openInvites() == 1 &&
            host.session()->store()->has(QStringLiteral("p1")) && host.session()->store()->has(QStringLiteral("p2")),
        "an invite made while hosting starts waits for that start: every ticked project stays shared");
  host.dropInvites();

  auto ann = makeGuest(&owner, QStringLiteral("Ann"), /*work=*/true, /*answer=*/false);
  check(join(host, *ann), "Ann joins");
  check(pumpUntil([&ann] { return ann->asks == 1; }), "the focus sent with the welcome asks a guest holding work, once");
  settle();
  check(ann->opened.isEmpty(), "a no keeps the guest's own work");

  shown = QStringLiteral("p2");
  host.editorMoved();
  check(pumpUntil([&ann] { return ann->opened == QStringList{"p2"}; }), "a switch on the host leads the guest there");
  check(ann->asks == 1, "every later focus is followed without asking");
  check(ann->feed == 0, "a focus never reaches the guest's live feed");

  ann->linkAddress = ann->c->state().address;
  ann->linkId = QStringLiteral("p2");
  shown.clear();
  host.editorMoved();
  check(pumpUntil([&ann] { return ann->clears == 1; }), "an empty host editor clears a guest showing a host project");
  ann->linkAddress.clear();
  shown = QStringLiteral("p2");
  host.editorMoved();
  pumpUntil([&ann] { return ann->opened.size() == 2; });
  shown.clear();
  host.editorMoved();
  settle();
  check(ann->clears == 1, "a guest showing its own work is not cleared");

  shown = QStringLiteral("p3");
  host.editorMoved();
  check(pumpUntil([&ann] { return ann->opened.last() == QLatin1String("p3"); }) &&
            host.session()->store()->has(QStringLiteral("p3")) && relinked.last() == QLatin1String("p3"),
        "a project the host opens is shared, relinked and led to");

  auto bob = makeGuest(&owner, QStringLiteral("Bob"), /*work=*/true, /*answer=*/true);
  check(join(host, *bob), "Bob joins");
  check(pumpUntil([&bob] { return bob->opened == QStringList{"p3"}; }) && bob->asks == 1,
        "a later guest is led to what the host shows on its welcome, after a yes");

  ann->linkAddress = ann->c->state().address;
  ann->linkId = QStringLiteral("p3");
  host.unshare(QStringLiteral("p3"));
  check(pumpUntil([&ann] { return ann->clears == 2; }) && !host.session()->store()->has(QStringLiteral("p3")),
        "unsharing the open project leads to an empty editor rather than sharing it again");

  // The host shows nothing as Dee joins: that empty lead replaces nothing of hers, so it does not spend her one question.
  shown.clear();
  host.editorMoved();
  auto dee = makeGuest(&owner, QStringLiteral("Dee"), /*work=*/true, /*answer=*/false);
  check(join(host, *dee), "Dee joins");
  settle(300);
  check(dee->asks == 0 && dee->clears == 0, "an empty editor on the host asks nothing and clears nothing of the guest's own");
  shown = QStringLiteral("p2");
  host.editorMoved();
  check(pumpUntil([&dee] { return dee->asks == 1; }), "the first real lead still asks");
  settle();
  check(dee->opened.isEmpty(), "and a no keeps her work");
  pumpUntil([&ann] { return ann->opened.last() == QLatin1String("p2"); });   // the others have followed before the next step counts

  host.setFollowing(false);
  check(!host.state().follow && !PairFollow::readOn(), "the setting turns off and is kept");
  const int annOpened = int(ann->opened.size());
  shown = QStringLiteral("p1");
  host.editorMoved();
  settle();   // the switch reaches the host's links on the next turn of the loop
  auto cid = makeGuest(&owner, QStringLiteral("Cid"), /*work=*/false, /*answer=*/true);
  check(join(host, *cid), "Cid joins");
  settle(300);
  check(int(ann->opened.size()) == annOpened && cid->opened.isEmpty(), "a host that stops leading sends nothing, to anyone");

  host.leave();
  check(pumpUntil([&ann] { return ann->c->state().status == QLatin1String("ended"); }), "the pairing ends for the guests");
  PairFollow::writeOn(true);
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
