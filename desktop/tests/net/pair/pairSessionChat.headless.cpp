// The shared chat on the wire (contracts/pair/pair-contract.md §6c) in the pairing session suite: a guest hears
// nothing until the host shares, then the transcript and each entry after; a message while not shared is 409,
// an empty one 400; a replaced entry keeps its place; a viewer joining later is sent all of it and may post;
// stopping says so.
// Browser twin: browser/tests/net/pair/sharedChat.test.js.
#include "pairSessionParts.hpp"

#include "PairLink.hpp"

using namespace stencil::net::pair;

namespace pairsession {

  void chatIsTheHosts(Pairing& p) {
    QList<QMetaObject::Connection> links;   // each lambda holds this section's locals: gone with it
    QList<std::optional<bool>> ons;
    QList<PairChatEntry> heard;
    links << QObject::connect(p.guestSession, &PairSession::chatShared, &p.owner, [&ons](bool on) { ons << on; });
    links << QObject::connect(p.guestSession, &PairSession::chatEntryArrived, &p.owner, [&heard](const PairChatEntry& e) { heard << e; });
    QList<bool> readies;
    links << QObject::connect(p.guestSession, &PairSession::chatReady, &p.owner, [&readies](bool r) { readies << r; });
    QStringList posted;
    links << QObject::connect(p.hostSession, &PairSession::chatPosted, &p.owner,
                     [&posted](const PairHost::GuestView& g, const QString& text) { posted << g.name + ":" + g.access + ":" + text; });
    int status = -1;
    p.guestSession->postChat(QStringLiteral("hi"), [&status](int s) { status = s; });
    check(pumpUntil([&status] { return status >= 0; }) && status == 409, "a message while not shared is 409");
    p.hostSession->chatEntry({1, QStringLiteral("user"), QStringLiteral("not yet"), QStringLiteral("Host"), false, {}});
    pumpUntil([] { return false; }, 30);
    check(ons.isEmpty() && heard.isEmpty(), "an entry while not shared is dropped");

    p.hostSession->shareChat(QList<PairChatEntry>{{1, QStringLiteral("user"), QStringLiteral("hello"), QStringLiteral("Host"), false, {}},
                                                  {2, QStringLiteral("assistant"), QStringLiteral("…"), QString(), true, {}}});
    check(pumpUntil([&] { return heard.size() == 2; }), "the transcript from the start");
    check(ons == QList<std::optional<bool>>{true} && heard[0].text == QLatin1String("hello") && heard[0].by == QLatin1String("Host")
              && heard[1].pending, "on, then each entry as it stands");
    p.hostSession->chatEntry({2, QStringLiteral("assistant"), QStringLiteral("Done."), QStringLiteral("ignored"), false, {}});
    check(pumpUntil([&] { return heard.size() == 3; }) && heard[2].id == 2 && !heard[2].pending && heard[2].by.isEmpty(),
          "an entry after, replacing by id; an assistant entry names no sender");
    check(readies == QList<bool>{false}, "after the transcript, whether the host's assistant answers");
    p.hostSession->chatStatus(true);
    check(pumpUntil([&] { return readies.size() == 2; }) && readies[1], "and each change of it");

    status = -1;
    p.guestSession->postChat(QStringLiteral("  what is this?  "), [&status](int s) { status = s; });
    check(pumpUntil([&status] { return status >= 0; }) && status == 202, "a message while shared is taken");
    check(pumpUntil([&posted] { return posted.size() == 1; }) && posted[0] == QLatin1String("Guest:edit:what is this?"),
          "the host hears it by the guest's name, trimmed");
    status = -1;
    p.guestSession->postChat(QStringLiteral("   "), [&status](int s) { status = s; });
    check(pumpUntil([&status] { return status >= 0; }) && status == 400, "an empty message is 400");

    // A replaced entry keeps its place (§6c): a guest joining later hears the entries in the order they began.
    p.hostSession->chatEntry({3, QStringLiteral("user"), QStringLiteral("and tint it"), QStringLiteral("Host"), false, {}});
    p.hostSession->chatEntry({1, QStringLiteral("user"), QStringLiteral("hello again"), QStringLiteral("Host"), false, {}});

    // A viewer joining while the host shares is sent all of it, and may ask.
    const auto [hostEnd, guestEnd] = loopbackPair(&p.owner);
    PairHost::LinkOptions opts;
    opts.secret = p.secret;
    opts.access = [] { return QStringLiteral("view"); };
    p.hostSession->addGuestLink(hostEnd, opts);
    ConnectionManager mgr;
    PairSession viewer(&mgr, QStringLiteral("Viewer"), QString(), nullptr);
    QList<int> replayed;
    QObject::connect(&viewer, &PairSession::chatEntryArrived, &p.owner, [&replayed](const PairChatEntry& e) { replayed << int(e.id); });
    bool joined = false;
    viewer.join(guestEnd, p.secret, [&joined](bool ok, QString) { joined = ok; });
    check(pumpUntil([&] { return joined && replayed.size() == 3; }), "a guest joining later is sent the whole transcript");
    check(replayed == QList<int>{1, 2, 3}, "a replaced entry kept its place in it");
    status = -1;
    viewer.postChat(QStringLiteral("may I?"), [&status](int s) { status = s; });
    check(pumpUntil([&status] { return status >= 0; }) && status == 202, "a viewer may post (§6b's one write)");
    check(pumpUntil([&posted] { return posted.size() == 2; }) && posted[1] == QLatin1String("Viewer:view:may I?"),
          "and the host learns it views");

    p.hostSession->shareChat(std::nullopt);
    check(pumpUntil([&ons] { return ons.size() == 2; }) && ons[1] == false, "stopping says so");
    p.hostSession->chatStatus(false);
    pumpUntil([] { return false; }, 30);
    check(readies.size() == 2, "and nothing of the assistant is sent after");
    viewer.leave();
    pumpUntil([&] { return p.hostSession->peers().size() == 1; }, 1000);
    for (const auto& c : links) QObject::disconnect(c);
  }

}  // namespace pairsession
