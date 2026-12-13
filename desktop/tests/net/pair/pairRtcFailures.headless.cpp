// WebRTC going wrong between two real libdatachannel peers on 127.0.0.1 (contracts/pair §2, §8): an
// answer with no one behind it gives up within the open timeout with no link left; the channel
// closing mid-request fails that request and ends the guest instead of hanging; a second answer to a spent
// invite is refused and leaves the first guest's link open; an invite or answer destroyed midway. Browser twin:
// tests/net/pair/rtcFailures.test.js.
#include "PairSession.hpp"
#include "RtcLink.hpp"
#include "ServerClient.hpp"
#include "pairRtcParts.hpp"

#include <QElapsedTimer>
#include <QJsonArray>

#include "../../support/check.hpp"
#include "../../support/pump.hpp"

using namespace stencil::net::pair;
using stencil::net::ConnectionManager;
using stencil::net::ServerClient;
using namespace pairrtc;

namespace {

  constexpr int OPEN_MS = 3000;

  // The guest answers, then goes before the host applies it: the host's ICE finds no one there.
  void nothingReachable(const RtcOptions& opts) {
    QObject owner;
    auto* invite = new RtcInvite(QStringLiteral("Host"), opts, &owner);
    QString offer, why;
    PairLink* hostLink = nullptr;
    QObject::connect(invite, &PairInvite::codeReady, &owner, [&offer](const QString& c) { offer = c; });
    QObject::connect(invite, &PairInvite::failed, &owner, [&why](const QString& w) { why = w; });
    QObject::connect(invite, &PairInvite::accepted, &owner, [&hostLink](PairLink* l, const QString&, const QString&) { hostLink = l; });
    pumpUntil([&offer] { return !offer.isEmpty(); });
    auto* answer = new RtcAnswer(offer, QStringLiteral("Guest"), opts, &owner);
    QString code;
    QObject::connect(answer, &PairAnswer::answerReady, &owner, [&code](const QString& c, const QString&, const QString&, const QString&) { code = c; });
    pumpUntil([&code] { return !code.isEmpty(); });
    answer->cancel();
    QElapsedTimer t;
    t.start();
    invite->accept(code);
    check(pumpUntil([&why] { return !why.isEmpty(); }, OPEN_MS * 3) && !hostLink,
          qPrintable("an answer with no one behind it gives up (" + why + ")"));
    check(t.elapsed() < OPEN_MS * 3, "within the open timeout, not the pairing's hello wait");
    pumpUntil([&owner] { return owner.findChildren<RtcLink*>().isEmpty(); }, OPEN_MS);
    check(owner.findChildren<RtcLink*>().isEmpty(), "and leaves no link behind");
  }

  void channelClosesMidRequest(const RtcOptions& opts) {
    QObject owner;
    const Handover h = handOver(&owner, opts);
    check(h.why.isEmpty(), qPrintable("a pairing to break opens (" + h.why + ")"));
    if (!h.why.isEmpty()) return;
    ConnectionManager hostMgr, guestMgr;
    PairSession host(&hostMgr, QStringLiteral("Host"), QString(), &owner);
    bool hosted = false;
    host.host({PairEntry{QJsonObject{{"id", "p1"}, {"name", "Shared"}, {"updatedAt", 5}}, QJsonObject{{"lines", QJsonArray()}}, {}}},
              {}, [&hosted](bool ok, QString) { hosted = ok; });
    pumpUntil([&hosted] { return hosted; });
    PairHost::LinkOptions lopts;
    lopts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    lopts.secret = h.secret;
    host.addGuestLink(h.hostLink, lopts);
    PairSession guest(&guestMgr, QStringLiteral("Guest"), QString(), &owner);
    QString joined;
    guest.join(h.guestLink, h.secret, [&joined](bool ok, QString r) { joined = ok ? r : "!" + r; });
    check(pumpUntil([&joined] { return !joined.isEmpty(); }) && isPairAddress(joined), "the guest joins");
    ServerClient* c = guestMgr.find(joined);
    int answered = 0;
    if (c) c->listProjectsAsync([&answered](bool ok, QVector<stencil::net::ServerProject>) { answered = ok ? 1 : -1; });
    h.guestLink->close(QStringLiteral("linkLost"));   // the channel goes while the request is out
    check(pumpUntil([&answered] { return answered != 0; }, OPEN_MS) && answered == -1, "the request fails at once, no hang");
    check(pumpUntil([&guest] { return guest.getStatus() == PairSession::Status::ENDED; }, OPEN_MS) &&
              guest.getEndCode() == QLatin1String("linkLost"),
          "and the guest's pairing ends with linkLost");
    check(pumpUntil([&host] { return host.peers().isEmpty(); }, OPEN_MS * 2), "the host drops that guest");
    check(host.getStatus() == PairSession::Status::HOSTING, "and keeps hosting");
    host.leave();
  }

  void secondAnswerRefused(const RtcOptions& opts) {
    QObject owner;
    auto* invite = new RtcInvite(QStringLiteral("Host"), opts, &owner);
    QString offer, why;
    PairLink* hostLink = nullptr;
    QObject::connect(invite, &PairInvite::codeReady, &owner, [&offer](const QString& c) { offer = c; });
    QObject::connect(invite, &PairInvite::failed, &owner, [&why](const QString& w) { why = w; });
    QObject::connect(invite, &PairInvite::accepted, &owner, [&hostLink](PairLink* l, const QString&, const QString&) { hostLink = l; });
    pumpUntil([&offer] { return !offer.isEmpty(); });
    auto* answer = new RtcAnswer(offer, QStringLiteral("Guest"), opts, &owner);
    QString code;
    PairLink* guestLink = nullptr;
    QObject::connect(answer, &PairAnswer::answerReady, &owner, [&code](const QString& c, const QString&, const QString&, const QString&) { code = c; });
    QObject::connect(answer, &PairAnswer::linked, &owner, [&guestLink](PairLink* l) { guestLink = l; });
    pumpUntil([&code] { return !code.isEmpty(); });
    invite->accept(code);
    check(pumpUntil([&] { return hostLink && guestLink; }), "the first answer opens the channel");
    invite->accept(code);
    check(pumpUntil([&why] { return !why.isEmpty(); }) && why.contains(QLatin1String("already answered")),
          qPrintable("a second answer is refused (" + why + ")"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 200);
    check(hostLink && guestLink && !hostLink->isClosed() && !guestLink->isClosed(), "and the first guest's link stays open");
  }

  // An invite or an answer destroyed while it gathers, and an invite destroyed between its answer and the open:
  // nothing fires into a gone object, and no link is left.
  void destroyedMidway(const RtcOptions& opts) {
    {
      QObject owner;
      auto* invite = new RtcInvite(QStringLiteral("Host"), opts, &owner);
      QString offer;
      QObject::connect(invite, &PairInvite::codeReady, &owner, [&offer](const QString& c) { offer = c; });
      pumpUntil([&offer] { return !offer.isEmpty(); });
      auto* gathering = new RtcInvite(QStringLiteral("Host"), opts, &owner);
      delete gathering;
      auto* answer = new RtcAnswer(offer, QStringLiteral("Guest"), opts, &owner);
      delete answer;
      pumpFor(300);   // real time for a late gathering callback to land (processEvents alone returns at once)
      check(owner.findChildren<RtcLink*>().isEmpty(), "an invite and an answer destroyed while gathering leave nothing");
    }
    {
      QObject owner;
      auto* invite = new RtcInvite(QStringLiteral("Host"), opts, &owner);
      QString offer, code;
      QObject::connect(invite, &PairInvite::codeReady, &owner, [&offer](const QString& c) { offer = c; });
      pumpUntil([&offer] { return !offer.isEmpty(); });
      auto* answer = new RtcAnswer(offer, QStringLiteral("Guest"), opts, &owner);
      QObject::connect(answer, &PairAnswer::answerReady, &owner,
                       [&code](const QString& c, const QString&, const QString&, const QString&) { code = c; });
      pumpUntil([&code] { return !code.isEmpty(); });
      invite->accept(code);
      delete invite;   // between applyAnswer and the open
      delete answer;
      pumpFor(500);
      check(!code.isEmpty() && owner.findChildren<RtcLink*>().isEmpty(), "an invite destroyed before its channel opens leaves no link");
    }
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  RtcOptions loopback = rtcOptions({});
  loopback.bindAddress = QStringLiteral("127.0.0.1");
  loopback.gatherTimeoutMs = 3000;
  loopback.openTimeoutMs = OPEN_MS;
  nothingReachable(loopback);
  channelClosesMidRequest(loopback);
  secondAnswerRefused(loopback);
  destroyedMidway(loopback);
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
