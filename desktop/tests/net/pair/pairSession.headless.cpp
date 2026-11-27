// A pairing end to end over loopback links (contracts/pair/pair-contract.md): the host shares a
// project and links its own editor through its responder, a guest joins with the invite secret,
// both editors run the real RemoteSyncController, a wrong secret is refused, the host removes one
// guest of two, and leaving gives back every connection, link, endpoint and timer. Headless.
#include "pairSessionParts.hpp"

#include <algorithm>

#include "PairLink.hpp"

using namespace stencil::net::pair;

namespace pairsession {

  bool setUp(Pairing& p) {
    p.host = std::make_unique<Editor>(&p.owner);
    p.guest = std::make_unique<Editor>(&p.owner);
    p.baseline = int(p.owner.findChildren<QObject*>().size());
    p.hostSession = new PairSession(p.host->mgr, QStringLiteral("Host"), QString(), &p.owner);
    PairEntry entry{QJsonObject{{"id", "p1"}, {"name", "Shared"}, {"createdAt", 1000}, {"updatedAt", 2000}},
                    QJsonObject{{"lines", QJsonArray()}},
                    {}};
    PairBacking backing;
    backing.updated = [&p](const QJsonObject&, const QJsonValue& layout) { p.written = layout; };
    bool hosted = false;
    p.hostSession->host({entry}, backing, [&p, &hosted](bool ok, QString address) {
      hosted = ok;
      p.address = address;
    });
    check(pumpUntil([&hosted] { return hosted; }), "the host's own guest is live in its manager");
    check(isPairAddress(p.address), "the host's connection lives under its pair address");
    check(p.host->mgr->getClients().size() == 1 && p.host->mgr->snapshot().isEmpty(),
          "a pair address is connected but never in the saved set");
    bool minted = true;
    p.host->mgr->find(p.address)->mintInviteAsync([&minted](bool ok, QString) { minted = ok; });
    check(!minted, "a pairing mints no invite link");
    p.host->bindTo(p.address, QStringLiteral("p1"));

    p.secret = QStringLiteral("s3cret-of-the-invite");
    const auto [hostEnd, guestEnd] = loopbackPair(&p.owner);
    PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = p.secret;
    check(p.hostSession->addGuestLink(hostEnd, opts), "the host takes a joining link");
    p.guestSession = new PairSession(p.guest->mgr, QStringLiteral("Guest"), QString(), &p.owner);
    QString joined;
    p.guestSession->join(guestEnd, p.secret, [&joined](bool ok, QString result) { joined = ok ? result : "!" + result; });
    check(pumpUntil([&joined] { return !joined.isEmpty(); }) && joined == p.address,
          "the guest joins under the same pair address");
    check(p.guestSession->getPeerName() == QLatin1String("Host"), "the guest sees the host's name");
    const auto peers = p.hostSession->peers();
    check(peers.size() == 1 && peers.first().name == QLatin1String("Guest"), "the host lists the guest, not its own");
    p.guest->bindTo(p.address, QStringLiteral("p1"));
    check(p.guest->session.id() == QLatin1String("p1") && p.host->session.id() == QLatin1String("p1"),
          "both editors hold the shared project");
    return p.guest->session.id() == QLatin1String("p1");
  }

  void wrongSecretRefused(Pairing& p) {
    const qsizetype links = p.owner.findChildren<PairLink*>().size();
    const auto [hostEnd, guestEnd] = loopbackPair(&p.owner);
    PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = p.secret;
    p.hostSession->addGuestLink(hostEnd, opts);
    ConnectionManager mgr;
    PairSession intruder(&mgr, QStringLiteral("Mallory"), QString(), nullptr);
    QString result;
    intruder.join(guestEnd, QStringLiteral("not-the-secret"), [&result](bool ok, QString r) { result = ok ? r : "!" + r; });
    pumpUntil([&result] { return !result.isEmpty(); });
    check(result == QLatin1String("!badSecret"), "a wrong secret is refused with badSecret");
    check(intruder.getStatus() == PairSession::Status::ENDED && mgr.getClients().isEmpty(),
          "the refused guest ends with nothing connected");
    pumpUntil([&p] { return p.hostSession->store() && p.hostSession->peers().size() == 1; }, 200);
    check(p.hostSession->peers().size() == 1, "the host still lists only the invited guest");
    check(p.owner.findChildren<PairLink*>().size() == links, "the refused link and its endpoint are deleted");
  }

  // A second guest joins and is removed: it alone ends, with `removed`; the own guest is never removable.
  void oneGuestRemoved(Pairing& p) {
    const qsizetype links = p.owner.findChildren<PairLink*>().size();
    const auto [hostEnd, guestEnd] = loopbackPair(&p.owner);
    PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = p.secret;
    p.hostSession->addGuestLink(hostEnd, opts);
    ConnectionManager mgr;
    PairSession second(&mgr, QStringLiteral("Second"), QString(), nullptr);
    bool joined = false;
    second.join(guestEnd, p.secret, [&joined](bool ok, QString) { joined = ok; });
    check(pumpUntil([&] { return joined && p.hostSession->peers().size() == 2; }), "a second guest joins");
    const auto* host = p.hostSession->findChild<PairHost*>();
    int own = 0, secondId = 0;
    for (const PairHost::GuestView& g : host ? host->guests() : QList<PairHost::GuestView>()) {
      if (g.own) own = g.id;
      else if (g.name == QLatin1String("Second")) secondId = g.id;
    }
    check(secondId > 0 && !p.hostSession->removeGuest(own) && !p.hostSession->removeGuest(9999),
          "neither the own guest nor an unknown id is removed");
    check(p.hostSession->removeGuest(secondId), "the host removes the second guest");
    check(pumpUntil([&second] { return second.getStatus() == PairSession::Status::ENDED; }) &&
              second.getEndCode() == QLatin1String("removed") && mgr.getClients().isEmpty(),
          "the removed guest's pairing ends with removed, nothing left connected");
    const auto peers = p.hostSession->peers();
    check(peers.size() == 1 && peers.first().name == QLatin1String("Guest") &&
              p.guestSession->getStatus() == PairSession::Status::JOINED &&
              p.hostSession->getStatus() == PairSession::Status::HOSTING,
          "the other guest and the pairing stay");
    check(!p.hostSession->removeGuest(secondId), "a removed guest's id is gone");
    pumpUntil([&] { return p.owner.findChildren<PairLink*>().size() == links; }, 500);
    check(p.owner.findChildren<PairLink*>().size() == links, "the removed guest's link is deleted");
  }

  // Reconnect all and a bare disconnect are the servers' (§7): the pairing's connection keeps its link.
  void serverActionsLeaveThePairing(Pairing& p) {
    ConnectionManager* mgr = p.guest->mgr;
    ServerClient* paired = mgr->find(p.address);
    const QString token = paired->getToken();
    mgr->adopt(new ServerClient(QStringLiteral("http://127.0.0.1:9")));
    mgr->reorder(int(mgr->getClients().size()) - 1, 0);
    int changed = 0;
    QObject ctx;
    QObject::connect(mgr, &ConnectionManager::changed, &ctx, [&changed] { ++changed; });
    mgr->reconnectAllAsync();
    pumpUntil([&changed] { return changed > 0; });
    check(mgr->find(p.address) == paired && paired->getToken() == token, "Reconnect all leaves the pairing's connection as it was");
    mgr->disconnectFrom(QString());
    check(mgr->getClients().size() == 1 && mgr->find(p.address) == paired, "a bare disconnect drops the server, never the pairing");
    mgr->disconnectFrom(QString());
    check(mgr->find(p.address) == paired, "with no server left a bare disconnect leaves the pairing");
  }

  void everythingGivenBack(Pairing& p) {
    const int hostLinks = p.owner.findChildren<PairLink*>().size();
    check(hostLinks > 0, "the pairing holds its links while live");
    p.hostSession->leave();
    check(pumpUntil([&p] { return p.guestSession->getStatus() == PairSession::Status::ENDED; }),
          "the host leaving ends the guest's pairing too");
    check(p.guestSession->getEndCode() == QLatin1String("leaving"), "the guest hears why: leaving");
    pumpUntil([&p] { return p.owner.findChildren<PairLink*>().isEmpty(); }, 500);
    check(p.host->mgr->getClients().isEmpty() && p.guest->mgr->getClients().isEmpty(),
          "both pairing connections leave their managers");
    const auto paired = [](const QStringList& urls) {
      return std::any_of(urls.begin(), urls.end(), [](const QString& u) { return isPairAddress(u); });
    };
    check(!paired(p.host->mgr->getForgotten()) && !paired(p.guest->mgr->getForgotten()),
          "and no pair address is kept among the forgotten servers");
    check(p.hostSession->findChildren<QObject*>().isEmpty() && p.guestSession->findChildren<QObject*>().isEmpty(),
          "every store, host, tunnel, endpoint and timer is deleted");
    check(p.owner.findChildren<PairLink*>().isEmpty(), "every link is deleted");
    check(p.owner.findChildren<QObject*>().size() == p.baseline + 2,
          "the objects under the window are back to baseline, the two ended sessions aside");
    p.host->sync->stopRemotePoll();
    p.guest->sync->stopRemotePoll();
  }

}  // namespace pairsession

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  pairsession::Pairing p;
  if (pairsession::setUp(p)) {
    pairsession::serverActionsLeaveThePairing(p);
    pairsession::editsCrossTheLink(p);
    pairsession::concurrentEditsMerge(p);
    pairsession::wrongSecretRefused(p);
    pairsession::oneGuestRemoved(p);
    pairsession::accessIsTheHosts(p);
    pairsession::chatIsTheHosts(p);
    pairsession::chatPicturesCross(p);
    pairsession::everythingGivenBack(p);
  }
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
