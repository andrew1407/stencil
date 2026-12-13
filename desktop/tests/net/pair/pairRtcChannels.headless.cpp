// The one channel a link is (contracts/pair/pair-contract.md §2), over real WebRTC on 127.0.0.1 against a bare
// libdatachannel peer: a channel that peer opens under another label, and a second under the pairing's own, are
// closed by this end, offering or answering, and the link carries on. Twin: cli/tests/pair/rtc_channels_test.zig.
#include "RtcHandshake.hpp"
#include "RtcLink.hpp"
#include "RtcThreading.hpp"
#include "pairRtcParts.hpp"

#include <atomic>
#include <rtc/rtc.hpp>
#include <vector>

#include "../../support/check.hpp"

using namespace stencil::net::pair;
using namespace pairrtc;

namespace {

  // The other end: no pairing code, only what any WebRTC peer may do.
  struct BarePeer {
    std::shared_ptr<rtc::PeerConnection> pc;
    std::shared_ptr<rtc::DataChannel> channel;   // the pairing's own
    std::vector<std::shared_ptr<rtc::DataChannel>> spares;
    std::atomic<bool> gathered{false}, adopted{false};
    std::atomic<int> closed{0};

    BarePeer() {
      rtc::Configuration cfg;
      cfg.bindAddress = "127.0.0.1";
      pc = std::make_shared<rtc::PeerConnection>(cfg);
      pc->onGatheringStateChange([this](rtc::PeerConnection::GatheringState s) {
        if (s == rtc::PeerConnection::GatheringState::Complete) gathered = true;
      });
    }
    ~BarePeer() {
      for (const auto& dc : spares) closeQuietly(nullptr, dc);
      closeQuietly(pc, channel);
    }
    QString sdp() const { return QString::fromStdString(std::string(*pc->localDescription())); }
    void spare(const QString& label) {
      spares.push_back(pc->createDataChannel(label.toStdString()));
      spares.back()->onClosed([this] { ++closed; });
    }
  };

  // After the hand-over the bare peer opens two more channels: both close, and the first still carries a message.
  void sparesClosed(RtcHandshake::Side side, const RtcOptions& opts, const char* who) {
    QObject owner;
    BarePeer bare;
    RtcHandshake hs(side, opts, &owner);
    QString local, why;
    RtcLink* link = nullptr;
    QObject::connect(&hs, &RtcHandshake::gathered, &owner, [&local](const QString& s) { local = s; });
    QObject::connect(&hs, &RtcHandshake::failed, &owner, [&why](const QString& w) { why = w; });
    QObject::connect(&hs, &RtcHandshake::opened, &owner, [&link](RtcLink* l) { link = l; });
    const auto settled = [&local, &why] { return !local.isEmpty() || !why.isEmpty(); };
    if (side == RtcHandshake::Side::OFFER) {
      bare.pc->onDataChannel([&bare](std::shared_ptr<rtc::DataChannel> dc) {
        bare.channel = dc;
        bare.adopted = true;
      });
      hs.start();
      pumpUntil(settled);
      bare.pc->setRemoteDescription(rtc::Description(local.toStdString(), rtc::Description::Type::Offer));
      pumpUntil([&bare] { return bare.gathered.load(); });
      hs.applyAnswer(bare.sdp());
    } else {
      bare.channel = bare.pc->createDataChannel(config().channelLabel.toStdString());
      bare.adopted = true;
      pumpUntil([&bare] { return bare.gathered.load(); });
      hs.start(bare.sdp());
      pumpUntil(settled);
      bare.pc->setRemoteDescription(rtc::Description(local.toStdString(), rtc::Description::Type::Answer));
    }
    const bool up = pumpUntil([&] { return link && bare.adopted && bare.channel->isOpen(); });
    check(up && why.isEmpty(), qPrintable(QStringLiteral("%1: the hand-over opens the link (%2)").arg(QLatin1String(who), why)));
    if (!up) return;

    bare.spare(QStringLiteral("not-the-pairing"));
    bare.spare(config().channelLabel);
    check(pumpUntil([&bare] { return bare.closed == 2; }, 8000),
          qPrintable(QStringLiteral("%1: both channels the peer opens beside the link are closed (%2 of 2)").arg(QLatin1String(who)).arg(bare.closed.load())));
    QByteArray got;
    QObject::connect(link, &PairLink::message, &owner, [&got](const QByteArray& b) { got = b; });
    bare.channel->send(reinterpret_cast<const std::byte*>("ping"), 4);
    check(pumpUntil([&got] { return !got.isEmpty(); }) && got == "ping" && !link->isClosed(),
          qPrintable(QStringLiteral("%1: and the link carries on").arg(QLatin1String(who))));
    link->close();
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  ensureMbedThreading();
  RtcOptions loopback = rtcOptions({});
  loopback.bindAddress = QStringLiteral("127.0.0.1");
  loopback.gatherTimeoutMs = 3000;
  sparesClosed(RtcHandshake::Side::OFFER, loopback, "offering");
  sparesClosed(RtcHandshake::Side::ANSWER, loopback, "answering");
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
