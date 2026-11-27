// A guest's links (contracts/pair §7): notes only for the live host, one local project per host id,
// what the editor does at a pairing's end or when the host stops sharing a project, and a real
// PairController handing its links over on a guest's end only, before it clears them.
#include "PairController.hpp"
#include "ServerClient.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QThread>
#include <functional>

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

  void checkLinks() {
    const QString host = pair::pairAddress(QStringLiteral("abcdefghijklmnop"));
    QString live;
    PairLinks links([&live] { return live; });
    links.note("l1", host, "r1");
    check(links.find("r1").isEmpty(), "nothing is noted while not joined");
    live = host;
    links.note("l1", QStringLiteral("https://elsewhere.example"), "r1");
    check(links.find("r1").isEmpty(), "a link to any other address is ignored");

    links.note("l1", host, "r1");
    links.note("l2", host, "r1");
    check(links.find("r1") == QLatin1String("l2") && links.all() == (QHash<QString, QString>{{"l2", "r1"}}),
          "a host id stands for one local project");
    links.note("mine", host, "r2");

    live.clear();
    check(links.all().isEmpty(), "the links read empty once not joined");
    check(links.find("r2") == QLatin1String("mine"), "and still name the guest's own project on the end");
    GuestEnd e = links.guestEnd(host, "r9");
    check(e.unlink && e.clear && e.keep.isEmpty(), "an editor on the host's work unlinks and clears");
    e = links.guestEnd(host, "r2");
    check(e.unlink && !e.clear && e.keep == QLatin1String("mine"), "an editor on the guest's own saved project keeps it");
    e = links.guestEnd(QStringLiteral("https://server.example"), "s1");
    check(!e.unlink && !e.clear && e.keep.isEmpty(), "an editor on its own server or local work is left alone");

    live = host;
    e = links.drop(host, "r2", "r2");
    check(e.unlink && !e.clear && e.keep == QLatin1String("mine") && links.find("r2").isEmpty(),
          "the host unsharing the guest's own shown project: kept as its own, the link forgotten");
    e = links.drop(host, "r7", "r7");
    check(e.unlink && e.clear && e.keep.isEmpty(), "the host unsharing its own shown project clears the editor");
    e = links.drop(host, "r7", "r1");
    check(!e.unlink && !e.clear && e.keep.isEmpty() && links.find("r1").isEmpty(), "one not shown is only forgotten");
    links.clear();
    check(links.all().isEmpty(), "clear forgets every link");
  }

  PairController::Hooks hooksFor(stencil::net::ConnectionManager* mgr, const QString& name, int* ends, QString* kept) {
    PairController::Hooks h;
    h.connections = [mgr] { return mgr; };
    h.localName = [name] { return name; };
    h.guestEnded = [ends, kept](const PairLinks& links) {
      ++*ends;
      *kept = links.find(QStringLiteral("r2"));
    };
    return h;
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  checkLinks();
  QObject owner;
  int hostEnds = 0, guestEnds = 0;
  QString hostKept, guestKept;
  PairController host(&owner, hooksFor(new stencil::net::ConnectionManager(&owner), "Desk", &hostEnds, &hostKept));
  PairController guest(&owner, hooksFor(new stencil::net::ConnectionManager(&owner), "Ann", &guestEnds, &guestKept));
  bool hosted = false, joined = false;
  host.host({}, [&hosted](bool ok, QString) { hosted = ok; });
  check(pumpUntil([&hosted] { return hosted; }), "the host is up");
  const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
  pair::PairHost::LinkOptions opts;
  opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
  opts.secret = QStringLiteral("links-secret");
  host.addGuestLink(hostEnd, opts);
  guest.join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
  check(pumpUntil([&joined] { return joined; }), "the guest joins");
  const QString address = guest.state().address;
  guest.links.note("mine", address, "r2");
  host.leave();
  check(pumpUntil([&guest] { return guest.state().status == QLatin1String("ended"); }), "the pairing ends for the guest");
  check(guestEnds == 1 && guestKept == QLatin1String("mine"), "the guest's end hands over its links once");
  check(guest.links.find("r2").isEmpty(), "and the links are cleared after");
  check(hostEnds == 0, "a host's end drops nothing");
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
