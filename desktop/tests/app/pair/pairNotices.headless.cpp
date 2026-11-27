// The pairing's toasts (PairController::notice) between two real controllers over a loopback link: a
// guest's join names its access, the host's change to it is told both sides, a guest's removed file names
// what and where, a removal and a lost link say why, and this side's own Disconnect says nothing.
// Browser twin: tests/ui/pair/notices.test.js.
#include "PairController.hpp"
#include "ServerClient.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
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

  PairController::Hooks hooksFor(stencil::net::ConnectionManager* mgr, const QString& name) {
    PairController::Hooks h;
    h.connections = [mgr] { return mgr; };
    h.localName = [name] { return name; };
    return h;
  }

  // Each notice as "kind: text".
  QStringList* heard(PairController& c, QObject* owner) {
    auto* said = new QStringList;
    QObject::connect(owner, &QObject::destroyed, [said] { delete said; });
    QObject::connect(&c, &PairController::notice, owner, [said](const QString& text, const QString& kind) { *said << kind + ": " + text; });
    return said;
  }

  // `guest` joins `host` as a viewer; true once welcomed.
  bool join(PairController& host, PairController& guest) {
    const auto [hostEnd, guestEnd] = pair::loopbackPair(nullptr);
    pair::PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("view"); };
    opts.secret = QStringLiteral("notices-secret");
    host.addGuestLink(hostEnd, opts);
    bool joined = false;
    guest.join(guestEnd, opts.secret, [&joined](bool ok, QString) { joined = ok; });
    return pumpUntil([&joined] { return joined; });
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  check(pair::newGuestAccess() == QLatin1String("view"), "a new guest is a viewer until Settings say otherwise");
  pair::setNewGuestAccess(QStringLiteral("edit"));
  check(pair::newGuestAccess() == QLatin1String("edit"), "Settings' Editor is every new guest's start");
  pair::setNewGuestAccess(QStringLiteral("owner"));
  check(pair::newGuestAccess() == QLatin1String("view"), "an unknown word falls back to pair.json's viewer");
  QObject owner;
  PairController host(&owner, hooksFor(new stencil::net::ConnectionManager(&owner), "Desk"));
  PairController guest(&owner, hooksFor(new stencil::net::ConnectionManager(&owner), "Ann"));
  QStringList* hostSaid = heard(host, &owner);
  QStringList* guestSaid = heard(guest, &owner);
  bool hosted = false;
  host.host({}, [&hosted](bool ok, QString) { hosted = ok; });
  check(pumpUntil([&hosted] { return hosted; }), "the host is up");
  check(join(host, guest), "the guest joins");
  check(pumpUntil([guestSaid] { return !guestSaid->isEmpty(); }) &&
            guestSaid->first() == QStringLiteral("ok: Joined Desk as a viewer — its projects are read-only here"),
        "the guest's join names its host and its access");
  check(!hostSaid->isEmpty() && hostSaid->first() == QStringLiteral("ok: Ann joined as a viewer"), "the host hears the guest come with its access");

  const int id = host.state().peers.value(0).id;
  host.setGuestAccess(id, QStringLiteral("edit"));
  check(pumpUntil([guestSaid] { return guestSaid->size() == 2; }) && guestSaid->last() == QStringLiteral("ok: Desk made you an editor"),
        "the guest hears it was made an editor");
  check(hostSaid->last() == QStringLiteral("ok: Ann is now an editor"), "the host's change is confirmed");
  auto* session = host.findChild<pair::PairSession*>();
  pair::PairHost::GuestView ann;
  ann.name = QStringLiteral("Ann");
  for (const char* kind : {"variant3", "video", "chat"})
    if (session) emit session->fileRemoved(ann, QStringLiteral("p1"), QString::fromLatin1(kind), QStringLiteral("Shared"));
  const QStringList removals = hostSaid->mid(hostSaid->size() - 3);
  check(session && removals == QStringList{QStringLiteral("info: Ann removed variant 3 of “Shared”"),
                                           QStringLiteral("info: Ann removed the video of “Shared”"),
                                           QStringLiteral("info: Ann removed the saved chat of “Shared”")},
        "the host hears a guest remove a shared file, named as the browser names it");
  host.setGuestAccess(id, QStringLiteral("view"));
  check(pumpUntil([guestSaid] { return guestSaid->size() == 3; }) &&
            guestSaid->last() == QStringLiteral("info: Desk made you a viewer — its projects are read-only here"),
        "and a viewer again");

  host.removeGuest(id);
  check(pumpUntil([guestSaid] { return guestSaid->size() == 4; }) &&
            guestSaid->last() == QStringLiteral("fail: Disconnected from Desk — the host removed you"),
        "a removed guest is told why");
  check(pumpUntil([hostSaid] { return hostSaid->last() == QStringLiteral("info: Removed Ann"); }), "the host's removal is confirmed");

  check(join(host, guest), "the guest joins again");
  const int before = hostSaid->size();
  check(pumpUntil([guestSaid] { return guestSaid->size() == 5; }), "and hears it");
  guest.leave();
  check(pumpUntil([hostSaid, before] { return hostSaid->size() == before + 1; }) && hostSaid->last() == QStringLiteral("info: Ann left"),
        "the host hears a guest leave");
  QCoreApplication::processEvents();
  check(guestSaid->size() == 5, "the guest's own Disconnect says nothing");

  check(join(host, guest), "a third join");
  const int heardBefore = hostSaid->size();
  host.leave();
  check(pumpUntil([guestSaid] { return guestSaid->last() == QStringLiteral("info: Desk ended the pairing session — its shared projects were closed here"); }),
        "the host leaving is told to the guest as its session ending");
  check(hostSaid->size() == heardBefore, "and nothing to the host that left, not one line per guest");
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
