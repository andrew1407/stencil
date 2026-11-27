#pragma once
// The link every pairing body implements — send, message, close, maxChunk, bufferedAmount
// (contracts/pair/pair-contract.md §2) — and the in-memory loopback pair. One message is one frame.
// Browser twin: browser/js/net/pair/link.js.
#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <utility>

namespace stencil::net::pair {

  class PairLink : public QObject {
    Q_OBJECT
   public:
    PairLink(int maxChunk, const QString& kind, QObject* parent);

    int maxChunk() const { return chunk; }
    const QString& kind() const { return kindWord; }
    bool isClosed() const { return closed; }
    const QString& closeCode() const { return code; }
    // Bytes handed to send() and not yet on the wire.
    virtual qint64 bufferedAmount() const { return 0; }
    // True for a body that emits drained() once bufferedAmount falls to `rtc.bufferedLowBytes`;
    // a writer polls any other (browser link.js drained()).
    virtual bool signalsDrain() const { return false; }
    // False once closed, or for a message over maxChunk.
    virtual bool send(const QByteArray& bytes) = 0;
    virtual void close(const QString& code = QStringLiteral("leaving")) { ended(code); }
    int listenerCount() const;

   signals:
    void message(const QByteArray& bytes);
    // Once, with the close code; nothing is delivered after it.
    void linkClosed(const QString& code);
    void drained();

   protected:
    void deliver(const QByteArray& bytes);
    void ended(const QString& code);

   private:
    int chunk;
    QString kindWord;
    bool closed = false;
    QString code;
  };

  class LoopbackLink : public PairLink {
    Q_OBJECT
   public:
    LoopbackLink(int maxChunk, QObject* parent, const QString& kind = QStringLiteral("loopback")) : PairLink(maxChunk, kind, parent) {}

    qint64 bufferedAmount() const override { return queued; }
    bool signalsDrain() const override { return true; }
    bool send(const QByteArray& bytes) override;
    void close(const QString& code = QStringLiteral("leaving")) override;
    void setPeer(LoopbackLink* p) { peer = p; }

   private:
    QPointer<LoopbackLink> peer;
    qint64 queued = 0;
  };

  // Two ends of one in-memory link, delivering in order from the event loop. `maxChunk` 0 = `chunk.loopback`;
  // `kind` stands in for the transport a test simulates, read by labels only.
  std::pair<LoopbackLink*, LoopbackLink*> loopbackPair(QObject* parent, int maxChunk = 0, const QString& kind = QStringLiteral("loopback"));

}  // namespace stencil::net::pair
