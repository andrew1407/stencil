#pragma once
// The WebRTC body of a pairing link: one ordered, reliable data channel of binary messages, at
// most `chunk.rtc` bytes each (contracts/pair/pair-contract.md §2). libdatachannel calls back on
// its own threads; every callback is posted to this object's thread, and none runs once it ends.
// Browser twin: browser/js/net/pair/rtc/link.js (RtcLink).
#include "PairLink.hpp"

#include <atomic>
#include <memory>
#include <mutex>

namespace rtc {
  class PeerConnection;
  class DataChannel;
}

namespace stencil::net::pair {

  class RtcLink : public PairLink {
    Q_OBJECT
   public:
    // Takes an open channel and its connection; their callbacks become this link's.
    RtcLink(std::shared_ptr<rtc::PeerConnection> pc, std::shared_ptr<rtc::DataChannel> channel, QObject* parent);
    ~RtcLink() override;

    qint64 bufferedAmount() const override;
    bool signalsDrain() const override { return true; }
    bool send(const QByteArray& bytes) override;
    void close(const QString& code = QStringLiteral("leaving")) override;

   private:
    void end(const QString& code);
    // Takes messages off the channel while under `rtc.bufferedHighBytes` are posted and undelivered,
    // so a busy GUI thread leaves the rest to the channel's own flow control. Any thread.
    void pull();

    std::shared_ptr<rtc::PeerConnection> pc;
    std::shared_ptr<rtc::DataChannel> channel;
    std::atomic<qint64> held{0};
    std::mutex pulling;
  };

  // Callbacks dropped, then the channel and the connection closed; safe on a null or closed one.
  void closeQuietly(const std::shared_ptr<rtc::PeerConnection>& pc, const std::shared_ptr<rtc::DataChannel>& channel);
  // A link is one channel (§2): any other the peer opens is closed as it arrives, so none waits unread,
  // holding what the peer sends on it. A connection's onDataChannel, on the library's thread.
  void closeStray(std::shared_ptr<rtc::DataChannel> channel);

}  // namespace stencil::net::pair
