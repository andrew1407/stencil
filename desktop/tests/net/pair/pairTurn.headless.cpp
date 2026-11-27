// A TURN relay over real WebRTC (contracts/pair/pair-contract.md §8): libjuice's own TURN server in
// this process on 127.0.0.1 with one login, and two peers pairing with it: the relay's candidate in
// both codes, the channel open, and neither code holding the login. Then a wrong login: no relay
// candidate, and the direct path still connects.
#include "pairRtcParts.hpp"

#include <QJsonDocument>
#include <juice/juice.h>
#include <memory>

#include "../../support/check.hpp"

using namespace pairrtc;

namespace {

  const QString USER = QStringLiteral("stencil-turn-user");
  const QString PASS = QStringLiteral("s3cret-turn-pass-42");

  // UDP on an ephemeral port of 127.0.0.1, relaying from that address too.
  struct TurnRelay {
    QByteArray user = USER.toUtf8(), pass = PASS.toUtf8();
    juice_server_credentials_t login{user.constData(), pass.constData(), 8};
    juice_server_t* server = nullptr;

    TurnRelay() {
      juice_server_config_t cfg{};
      cfg.credentials = &login;
      cfg.credentials_count = 1;
      cfg.max_allocations = 8;
      cfg.max_peers = 16;
      cfg.bind_address = "127.0.0.1";
      cfg.external_address = "127.0.0.1";
      cfg.realm = "stencil.test";
      server = juice_server_create(&cfg);
    }
    ~TurnRelay() {
      if (server) juice_server_destroy(server);
    }
    QString url() const { return QStringLiteral("turn:127.0.0.1:%1").arg(juice_server_get_port(server)); }
  };

  QString payloadOf(CodeKind kind, const QString& code) {
    QJsonObject o;
    QString reason;
    decodeCode(kind, code, o, reason);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
  }

  bool holdsLogin(const QString& text) { return text.contains(USER) || text.contains(PASS); }

  // Both links handed over end with their owner's scope.
  void dropLinks(const Handover& h) {
    std::unique_ptr<PairLink> host(h.hostLink), guest(h.guestLink);
    if (host) host->close();
    if (guest) guest->close();
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  TurnRelay relay;
  check(relay.server != nullptr, "libjuice's TURN server starts on 127.0.0.1");
  if (!relay.server) {
    std::printf("FAILED (%d failures)\n", failures);
    return 1;
  }
  RtcOptions direct = rtcOptions({});
  direct.bindAddress = QStringLiteral("127.0.0.1");
  direct.gatherTimeoutMs = 3000;

  std::printf("a TURN login:\n");
  {
    RtcOptions relayed = direct;
    relayed.turn = TurnServer{relay.url(), USER, PASS};
    QObject owner;
    const Handover h = handOver(&owner, relayed);
    const QString offer = payloadOf(CodeKind::OFFER, h.offer), answer = payloadOf(CodeKind::ANSWER, h.answer);
    check(h.why.isEmpty() && h.hostLink && h.guestLink, qPrintable("the channel opens with a TURN login (" + h.why + ")"));
    check(offer.contains(QLatin1String("typ relay")), "the offer carries the relay's candidate");
    check(answer.contains(QLatin1String("typ relay")), "the answer carries the relay's candidate");
    check(!offer.isEmpty() && !answer.isEmpty() && !holdsLogin(offer) && !holdsLogin(answer),
          "neither code's payload holds the username or the password");
    check(!holdsLogin(h.offer) && !holdsLogin(h.answer), "nor does either code's text");
    dropLinks(h);
  }

  std::printf("a wrong TURN login:\n");
  {
    RtcOptions refused = direct;
    refused.turn = TurnServer{relay.url(), USER, QStringLiteral("not-the-password")};
    QObject owner;
    const Handover h = handOver(&owner, refused);
    const QString offer = payloadOf(CodeKind::OFFER, h.offer);
    check(!offer.isEmpty() && !offer.contains(QLatin1String("typ relay")), "a refused login gathers no relay candidate");
    check(h.why.isEmpty() && h.hostLink && h.guestLink, qPrintable("the direct path still connects (" + h.why + ")"));
    dropLinks(h);
  }

  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
