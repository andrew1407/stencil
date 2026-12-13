// A pairing over real WebRTC (libdatachannel) between two peers in this process on 127.0.0.1: the
// invite and answer codes, the same verification code on both sides, the guest listing the host's
// projects through the RtcLink, a guest edit reaching the host, and every link deleted after leaving.
// Then a STUN address is asked (a responder in this process), and where the machine has a .local
// name, a host whose candidate names it still connects.
#include "PairSession.hpp"
#include "RtcLink.hpp"
#include "ServerClient.hpp"
#include "pairRtcParts.hpp"

#include <QHostInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSysInfo>
#include <QUdpSocket>
#include <QtEndian>
#include <cstring>

#include "../../support/check.hpp"

using namespace stencil::net::pair;
using stencil::net::ConnectionManager;
using stencil::net::ServerClient;
using namespace pairrtc;

namespace {

  // RFC 5389's Binding answer: the asker's own address back, XOR'd with the magic cookie.
  struct StunResponder {
    QUdpSocket sock;
    int asked = 0;
    StunResponder() {
      sock.bind(QHostAddress::LocalHost, 0);
      QObject::connect(&sock, &QUdpSocket::readyRead, &sock, [this] {
        while (sock.hasPendingDatagrams()) {
          QHostAddress from;
          quint16 port = 0;
          QByteArray req(int(sock.pendingDatagramSize()), '\0');
          sock.readDatagram(req.data(), req.size(), &from, &port);
          if (req.size() < 20 || qFromBigEndian<quint16>(req.constData()) != 0x0001) continue;
          ++asked;
          QByteArray res(32, '\0');
          qToBigEndian<quint16>(0x0101, res.data());
          qToBigEndian<quint16>(12, res.data() + 2);
          std::memcpy(res.data() + 4, req.constData() + 4, 16);   // the cookie and the transaction id
          qToBigEndian<quint16>(0x0020, res.data() + 20);
          qToBigEndian<quint16>(8, res.data() + 22);
          res[25] = 1;
          qToBigEndian<quint16>(port ^ 0x2112, res.data() + 26);
          qToBigEndian<quint32>(from.toIPv4Address() ^ 0x2112A442u, res.data() + 28);
          sock.writeDatagram(res, from, port);
        }
      });
    }
  };

  void pairOverRtc(const RtcOptions& opts) {
    QObject owner;
    const Handover h = handOver(&owner, opts);
    check(h.why.isEmpty(), qPrintable("the invite and answer open a channel (" + h.why + ")"));
    if (!h.why.isEmpty()) return;
    QJsonObject offer;
    QString reason;
    decodeCode(CodeKind::OFFER, h.offer, offer, reason);
    const QString sdp = offer.value("sdp").toString();
    check(sdp.contains(QLatin1String("a=candidate")) && !sdp.contains(QLatin1String(".local")),
          "the offer carries plain host candidates, no mDNS names");
    check(h.hostVerify.size() == 8 && h.hostVerify == h.guestVerify, "both sides show the same eight digits");
    check(h.hostLink->kind() == QLatin1String("rtc") && h.hostLink->maxChunk() == config().chunkRtc,
          "the link is a WebRTC one, chunked at chunk.rtc");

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
    check(pumpUntil([&joined] { return !joined.isEmpty(); }) && isPairAddress(joined), qPrintable("the guest joins over the data channel (" + joined + ")"));
    ServerClient* c = guestMgr.find(joined);
    QStringList names;
    bool listed = false;
    if (c) c->listProjectsAsync([&](bool ok, QVector<stencil::net::ServerProject> ps) {
      for (const auto& p : ps) names << p.name;
      listed = ok;
    });
    check(pumpUntil([&listed] { return listed; }) && names == QStringList{"Shared"}, "the guest lists the host's projects");
    bool put = false;
    if (c) c->updateProjectAsync("p1", QString(), QJsonObject{{"lines", QJsonArray{QJsonObject{{"tag", "g1"}}}}}, 0,
                                 [&put](bool ok, qint64, bool) { put = ok; });
    pumpUntil([&put] { return put; });
    QJsonObject project;
    QJsonValue layout;
    check(put && host.store()->get("p1", project, layout) && layout.toObject().value("lines").toArray().size() == 1,
          "a guest edit reaches the host's store over WebRTC");
    host.leave();
    check(pumpUntil([&guest] { return guest.getStatus() == PairSession::Status::ENDED; }), "the host leaving ends the guest");
    pumpUntil([&owner] { return owner.findChildren<RtcLink*>().isEmpty(); }, 3000);
    check(owner.findChildren<RtcLink*>().isEmpty() && hostMgr.getClients().isEmpty() && guestMgr.getClients().isEmpty(),
          "every RtcLink and connection is deleted after leaving");
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  check(config().chunkRtc > 0 && !config().channelLabel.isEmpty(), "pair.json's rtc words are read");
  RtcOptions loopback = rtcOptions({});
  loopback.bindAddress = QStringLiteral("127.0.0.1");
  loopback.gatherTimeoutMs = 3000;
  pairOverRtc(loopback);

  {
    StunResponder stun;
    RtcOptions asked = loopback;
    asked.stun = QStringLiteral("stun:127.0.0.1:%1").arg(stun.sock.localPort());
    QObject owner;
    const Handover h = handOver(&owner, asked);
    QJsonObject offer;
    QString reason;
    decodeCode(CodeKind::OFFER, h.offer, offer, reason);
    check(h.why.isEmpty() && stun.asked > 0 && offer.value("sdp").toString().contains(QLatin1String("typ srflx")),
          qPrintable(QStringLiteral("a STUN address is asked, and the code carries what it saw (%1 asks, %2)").arg(stun.asked).arg(h.why)));
  }

  // A browser's host candidate is an mDNS name; the system resolver must turn it into the address.
  const QString host = QHostInfo::localHostName();
  const QString mdns = host.endsWith(QLatin1String(".local")) ? host : host + QStringLiteral(".local");
  const QHostInfo info = QHostInfo::fromName(mdns);
  if (info.error() != QHostInfo::NoError || info.addresses().isEmpty()) {
    std::printf("  SKIP: %s does not resolve here, no mDNS check\n", qPrintable(mdns));
  } else {
    QObject owner;
    RtcOptions lan = rtcOptions({});
    lan.gatherTimeoutMs = 3000;
    const Handover h = handOver(&owner, lan, [&](QString sdp) {
      static const QRegularExpression cand(QStringLiteral("(a=candidate:\\S+ \\d+ (?:udp|UDP) \\d+ )(\\S+)( \\d+ typ host)"));
      return sdp.replace(cand, QStringLiteral("\\1") + mdns + QStringLiteral("\\3"));
    });
    check(h.why.isEmpty(), qPrintable("a candidate named by .local is resolved and connects (" + h.why + ")"));
  }
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
