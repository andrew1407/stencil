// A guest's access (contracts/pair/pair-contract.md §6b) in the pairing session suite: an invite's
// chosen access is the welcome's, read as the guest is welcomed; a viewer reads but its write is refused
// and changes nothing; the host changes one guest's access, which that guest hears; an unknown word, the
// own guest and an id gone change nothing. Browser twin: browser/tests/net/pair/access.test.js.
#include "pairSessionParts.hpp"

#include "PairLink.hpp"

using namespace stencil::net::pair;

namespace pairsession {

  void accessIsTheHosts(Pairing& p) {
    auto chosen = std::make_shared<QString>(QStringLiteral("edit"));
    const auto [hostEnd, guestEnd] = loopbackPair(&p.owner);
    PairHost::LinkOptions opts;
    opts.secret = p.secret;
    opts.access = [chosen] { return *chosen; };
    p.hostSession->addGuestLink(hostEnd, opts);
    *chosen = QStringLiteral("view");   // chosen after the link came in, before the welcome: it counts
    ConnectionManager mgr;
    PairSession viewer(&mgr, QStringLiteral("Viewer"), QString(), nullptr);
    bool joined = false;
    viewer.join(guestEnd, p.secret, [&joined](bool ok, QString) { joined = ok; });
    check(pumpUntil([&joined] { return joined; }), "a third guest joins");
    check(viewer.getAccess() == QLatin1String("view"), "the welcome names the invite's access, read as it is welcomed");
    int id = 0, own = 0;
    QString listedAs;
    for (const PairHost::GuestView& g : p.hostSession->findChild<PairHost*>()->guests()) {
      if (g.own) own = g.id;
      else if (g.name == QLatin1String("Viewer")) id = g.id, listedAs = g.access;
    }
    check(listedAs == QLatin1String("view"), "the host lists that guest with its access");
    ServerClient* c = mgr.find(p.address);
    bool listed = false;
    c->listProjectsAsync([&listed](bool ok, QVector<stencil::net::ServerProject> ps) { listed = ok && ps.size() == 1; });
    check(pumpUntil([&listed] { return listed; }), "a viewer lists the shared projects");
    QJsonObject project;
    QJsonValue layout;
    p.hostSession->store()->get(QStringLiteral("p1"), project, layout);
    const qint64 version = qint64(project.value("version").toDouble());
    int answered = 0;
    c->updateProjectFieldsAsync(QStringLiteral("p1"), QJsonObject{{"name", "Mine"}}, version,
                                [&answered](bool ok, qint64, bool) { answered = ok ? 1 : -1; });
    check(pumpUntil([&answered] { return answered != 0; }) && answered == -1, "a viewer's write is refused");
    p.hostSession->store()->get(QStringLiteral("p1"), project, layout);
    check(project.value("name").toString() == QLatin1String("Shared") && qint64(project.value("version").toDouble()) == version,
          "and changes nothing");
    check(p.hostSession->setGuestAccess(id, QStringLiteral("edit")), "the host makes the viewer an editor");
    check(pumpUntil([&viewer] { return viewer.getAccess() == QLatin1String("edit"); }), "that guest hears it");
    for (const PairHost::GuestView& g : p.hostSession->peers())
      if (g.id == id) check(g.access == QLatin1String("edit"), "and the host's list follows");
    answered = 0;
    c->updateProjectFieldsAsync(QStringLiteral("p1"), QJsonObject{{"name", "Mine"}}, version,
                                [&answered](bool ok, qint64, bool) { answered = ok ? 1 : -1; });
    check(pumpUntil([&answered] { return answered != 0; }) && answered == 1, "an editor's write lands");
    check(!p.hostSession->setGuestAccess(id, QStringLiteral("admin")) && !p.hostSession->setGuestAccess(own, QStringLiteral("view")) &&
              !p.hostSession->setGuestAccess(9999, QStringLiteral("view")),
          "an unknown word, the own guest and an unknown id change nothing");
    check(p.guestSession->getAccess() == QLatin1String("edit"), "the other guest was never told");
    viewer.leave();
    pumpUntil([&] { return p.hostSession->peers().size() == 1; }, 1000);
  }

}  // namespace pairsession
