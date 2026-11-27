#pragma once
// How long a session-held secret lives (llm-providers.md §5, contracts/pair/pair-contract.md §8): a
// TTL from the last hold, one timer, and the wall clock read again before every use, so a machine that
// slept past the TTL still drops the secret before its next use. Held by llm::SessionKey and the
// pairing's TurnLogin; browser twins: js/llm/sessionKey.js, js/net/pair/rtc/turnLogin.js.
#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <functional>

namespace stencil::support {

  class SessionLease : public QObject {
    Q_OBJECT
   public:
    // `clock` is the wall clock (a test's fake one) when empty.
    SessionLease(qint64 ttlMs, std::function<QDateTime()> clock, QObject* parent = nullptr);

    // Runs the TTL from now and returns the expiry.
    QDateTime start();
    void stop();
    // Started, and the clock not yet at the expiry.
    bool live() const;
    // Invalid when stopped.
    QDateTime expiry() const { return until; }

   signals:
    // The TTL ran out with nothing reading the secret.
    void lapsed();

   private:
    void arm();

    qint64 ttlMs;
    std::function<QDateTime()> clock;
    QDateTime until;
    QTimer timer;
  };

}  // namespace stencil::support
