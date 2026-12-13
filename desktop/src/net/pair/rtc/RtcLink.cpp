#include "RtcLink.hpp"
#include "PairConfig.hpp"

#include <QMetaObject>
#include <QPointer>
#include <rtc/rtc.hpp>

namespace stencil::net::pair {

  void closeQuietly(const std::shared_ptr<rtc::PeerConnection>& pc, const std::shared_ptr<rtc::DataChannel>& channel) {
    // resetCallbacks() waits out a callback in flight, so nothing posts after it returns.
    if (channel) {
      channel->resetCallbacks();
      try { channel->close(); } catch (...) {}
    }
    if (pc) {
      pc->resetCallbacks();
      try { pc->close(); } catch (...) {}
    }
  }

  void closeStray(std::shared_ptr<rtc::DataChannel> channel) {
    try { channel->close(); } catch (...) {}
  }

  RtcLink::RtcLink(std::shared_ptr<rtc::PeerConnection> pc, std::shared_ptr<rtc::DataChannel> channel, QObject* parent)
      : PairLink(config().chunkRtc, QStringLiteral("rtc"), parent), pc(std::move(pc)), channel(std::move(channel)) {
    this->pc->resetCallbacks();
    this->pc->onDataChannel(closeStray);
    // Replaced one by one: the channel's resetCallbacks() would also forget that it opened, and
    // then never hand over a message.
    this->channel->onOpen(nullptr);
    const auto post = [this](std::function<void()> fn) { QMetaObject::invokeMethod(this, std::move(fn), Qt::QueuedConnection); };
    this->channel->onMessage(std::function<void(rtc::message_variant)>());
    this->channel->onAvailable([this] { pull(); });
    this->channel->setBufferedAmountLowThreshold(size_t(config().bufferedLowBytes));
    this->channel->onBufferedAmountLow([this, post] { post([this] { emit drained(); }); });
    this->channel->onClosed([this, post] { post([this] { end(QStringLiteral("linkLost")); }); });
    this->pc->onStateChange([this, post](rtc::PeerConnection::State s) {
      if (s == rtc::PeerConnection::State::Failed || s == rtc::PeerConnection::State::Closed)
        post([this] { end(QStringLiteral("linkLost")); });
    });
    if (!this->channel->isOpen()) post([this] { end(QStringLiteral("linkLost")); });
    pull();
  }

  void RtcLink::pull() {
    // One puller at a time keeps the posts in the channel's order.
    const std::lock_guard<std::mutex> lock(pulling);
    while (held.load() < config().bufferedHighBytes) {
      std::optional<rtc::message_variant> next;
      try { next = channel->receive(); } catch (...) { return; }
      if (!next) return;
      const auto* data = std::get_if<rtc::binary>(&*next);
      if (!data || data->size() > size_t(config().caps.maxFrameBytes)) {   // judged before a byte is copied
        const QString code = data ? QStringLiteral("frameTooLarge") : QStringLiteral("badFrame");
        QMetaObject::invokeMethod(this, [this, code] { end(code); }, Qt::QueuedConnection);
        return;
      }
      QByteArray bytes(reinterpret_cast<const char*>(data->data()), qsizetype(data->size()));
      held += bytes.size();
      QMetaObject::invokeMethod(this, [this, bytes] {
        held -= bytes.size();
        const QPointer<RtcLink> self(this);
        deliver(bytes);
        if (self && !isClosed()) pull();
      }, Qt::QueuedConnection);
    }
  }

  RtcLink::~RtcLink() { closeQuietly(pc, channel); }

  qint64 RtcLink::bufferedAmount() const { return channel ? qint64(channel->bufferedAmount()) : 0; }

  bool RtcLink::send(const QByteArray& bytes) {
    if (isClosed() || !channel || !channel->isOpen() || bytes.size() > maxChunk()) return false;
    try {
      channel->send(reinterpret_cast<const std::byte*>(bytes.constData()), size_t(bytes.size()));
    } catch (...) {
      return false;
    }
    return true;
  }

  void RtcLink::close(const QString& code) { end(code); }

  void RtcLink::end(const QString& code) {
    if (isClosed()) return;
    closeQuietly(pc, channel);
    ended(code);
  }

}  // namespace stencil::net::pair
