#include "RtcHandshake.hpp"
#include "RtcThreading.hpp"
#include "RtcLink.hpp"
#include "PairConfig.hpp"

#include <QMetaObject>
#include <QTimer>
#include <rtc/rtc.hpp>

namespace stencil::net::pair {

  namespace {
    // The structured TURN entry, never a URL with the login in it; an isTurnAddress one, port 3478 unsaid.
    rtc::IceServer relayOf(const TurnServer& t) {
      QString host = t.url.mid(int(qstrlen("turn:")));
      int port = 3478;
      const int colon = host.lastIndexOf(QLatin1Char(':'));
      if (colon > host.lastIndexOf(QLatin1Char(']'))) {
        port = host.mid(colon + 1).toInt();
        host.truncate(colon);
      }
      if (host.startsWith(QLatin1Char('['))) host = host.mid(1, host.size() - 2);
      return rtc::IceServer(host.toStdString(), uint16_t(port), t.username.toStdString(), t.password.toStdString(),
                            rtc::IceServer::RelayType::TurnUdp);
    }
  }  // namespace

  RtcHandshake::RtcHandshake(Side side, const RtcOptions& opts, QObject* parent)
      : QObject(parent), side(side), opts(opts) {
    gatherTimer = new QTimer(this);
    gatherTimer->setSingleShot(true);
    connect(gatherTimer, &QTimer::timeout, this, &RtcHandshake::onGathered);
    openTimer = new QTimer(this);
    openTimer->setSingleShot(true);
    connect(openTimer, &QTimer::timeout, this, [this] { fail(QStringLiteral("the peer did not connect in time")); });
  }

  RtcHandshake::~RtcHandshake() { closeQuietly(pc, channel); }

  void RtcHandshake::start(const QString& offerSdp) {
    ensureMbedThreading();
    rtc::Configuration cfg;
    try {
      if (!opts.stun.isEmpty()) cfg.iceServers.emplace_back(opts.stun.toStdString());
      if (opts.turn.isSet() && isTurnAddress(opts.turn.url)) cfg.iceServers.push_back(relayOf(opts.turn));
      if (!opts.bindAddress.isEmpty()) cfg.bindAddress = opts.bindAddress.toStdString();
      cfg.maxMessageSize = size_t(config().caps.maxFrameBytes);   // §4: what a peer may queue here is a frame at most
      pc = std::make_shared<rtc::PeerConnection>(cfg);
      opts.turn = TurnServer();   // the connection holds its own copy of the login
      watch();
      if (side == Side::OFFER) {
        channel = pc->createDataChannel(config().channelLabel.toStdString());
        watchChannel();
      } else {
        pc->setRemoteDescription(rtc::Description(offerSdp.toStdString(), rtc::Description::Type::Offer));
      }
    } catch (const std::exception&) {
      fail(side == Side::OFFER ? QStringLiteral("WebRTC could not start") : QStringLiteral("that invite holds no usable offer"));
      return;
    }
    gatherTimer->start(opts.gatherTimeoutMs);
    // An offer waits for its answer as long as its invite lives (§8); its clock starts in applyAnswer.
    if (side == Side::ANSWER) openTimer->start(opts.openTimeoutMs);
  }

  // Library threads post here; a post landing after the hand-over or a failure finds `done`.
  void RtcHandshake::watch() {
    const auto post = [this](std::function<void()> fn) { QMetaObject::invokeMethod(this, std::move(fn), Qt::QueuedConnection); };
    pc->onGatheringStateChange([this, post](rtc::PeerConnection::GatheringState s) {
      if (s == rtc::PeerConnection::GatheringState::Complete) post([this] { onGathered(); });
    });
    pc->onStateChange([this, post](rtc::PeerConnection::State s) {
      if (s == rtc::PeerConnection::State::Failed) post([this] { fail(QStringLiteral("the connection failed")); });
    });
    // The offer made its one channel itself; the answer adopts the first under the pairing's label.
    if (side == Side::OFFER) return pc->onDataChannel(closeStray);
    pc->onDataChannel([this, post, label = config().channelLabel.toStdString()](std::shared_ptr<rtc::DataChannel> dc) {
      if (dc->label() != label) return closeStray(dc);
      post([this, dc] {
        if (done || channel) return closeStray(dc);
        channel = dc;
        watchChannel();
      });
    });
  }

  void RtcHandshake::watchChannel() {
    const auto open = [this] {
      if (done || !pc || !channel) return;
      done = true;
      gatherTimer->stop();
      openTimer->stop();
      // Ours until a listener takes it as its child.
      auto* link = new RtcLink(std::exchange(pc, nullptr), std::exchange(channel, nullptr), this);
      emit opened(link);
    };
    channel->onOpen([this, open] { QMetaObject::invokeMethod(this, open, Qt::QueuedConnection); });
    if (channel->isOpen()) QMetaObject::invokeMethod(this, open, Qt::QueuedConnection);
  }

  void RtcHandshake::onGathered() {
    if (!sdp.isEmpty() || !pc || done) return;
    gatherTimer->stop();
    const auto desc = pc->localDescription();
    if (!desc) return fail(QStringLiteral("no local description was gathered"));
    sdp = QString::fromStdString(std::string(*desc));
    emit gathered(sdp);
  }

  void RtcHandshake::applyAnswer(const QString& answerSdp) {
    if (side != Side::OFFER || !pc || done) {
      emit failed(QStringLiteral("this invite is closed"));
      return;
    }
    try {
      pc->setRemoteDescription(rtc::Description(answerSdp.toStdString(), rtc::Description::Type::Answer));
    } catch (const std::exception&) {
      return fail(QStringLiteral("that answer holds no usable description"));
    }
    openTimer->start(opts.openTimeoutMs);
  }

  void RtcHandshake::fail(const QString& why) {
    if (done) return;
    cancel();
    emit failed(why);
  }

  void RtcHandshake::cancel() {
    done = true;
    gatherTimer->stop();
    openTimer->stop();
    closeQuietly(std::exchange(pc, nullptr), std::exchange(channel, nullptr));
  }

}  // namespace stencil::net::pair
