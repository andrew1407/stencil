#pragma once
// One side of a WebRTC hand-over: the offer (which makes the one channel, labelled
// `rtc.channelLabel`) or the answer, the complete SDP once ICE gathering ends or
// `timing.gatherTimeoutMs` passes (no trickle), then the open RtcLink. Host candidates are plain
// addresses; a peer's `.local` one is looked up by the system resolver. Browser twin:
// browser/js/net/pair/rtc/link.js startOffer/answerOffer.
#include "PairConfig.hpp"

#include <QObject>
#include <QString>
#include <memory>

class QTimer;

namespace rtc {
  class PeerConnection;
  class DataChannel;
}

namespace stencil::net::pair {

  class RtcLink;

  struct RtcOptions {
    // "stun:host:port"; empty = no STUN server.
    QString stun;
    // A relay over UDP with its login, used when set; the login never enters an SDP.
    TurnServer turn;
    // A local address to gather on alone (the suites' 127.0.0.1); empty = every interface.
    QString bindAddress;
    int gatherTimeoutMs = 0;
    int openTimeoutMs = 0;
  };

  class RtcHandshake : public QObject {
    Q_OBJECT
   public:
    enum class Side { OFFER, ANSWER };

    RtcHandshake(Side side, const RtcOptions& opts, QObject* parent);
    ~RtcHandshake() override;

    // The offer side needs no remote SDP; the answer side starts from the host's offer.
    void start(const QString& offerSdp = QString());
    // The offer side, once the guest's answer arrives.
    void applyAnswer(const QString& answerSdp);
    const QString& localSdp() const { return sdp; }
    void cancel();

   signals:
    void gathered(const QString& sdp);
    // The caller takes `link`.
    void opened(stencil::net::pair::RtcLink* link);
    void failed(const QString& why);

   private:
    void watch();
    void watchChannel();
    void onGathered();
    void fail(const QString& why);

    Side side;
    RtcOptions opts;
    std::shared_ptr<rtc::PeerConnection> pc;
    std::shared_ptr<rtc::DataChannel> channel;
    QTimer* gatherTimer;
    QTimer* openTimer;
    QString sdp;
    bool done = false;
  };

}  // namespace stencil::net::pair
