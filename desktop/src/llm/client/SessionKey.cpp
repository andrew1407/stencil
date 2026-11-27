// The anthropic session key's holder (llm-providers.md §5): the key over a SessionLease, so a
// machine that slept past the TTL still drops it before the next request. Browser twin:
// js/llm/sessionKey.js.
#include "SessionKey.hpp"
#include "llmSettings.hpp"

#include <QCoreApplication>
#include <QPointer>

namespace stencil::llm {

  SessionKey& SessionKey::instance() {
    static QPointer<SessionKey> held;
    if (!held) {
      held = new SessionKey(0, {}, QCoreApplication::instance());
      if (QCoreApplication::instance())
        connect(qApp, &QCoreApplication::aboutToQuit, held.data(), &SessionKey::forget);
    }
    return *held;
  }

  SessionKey::SessionKey(qint64 ttlMs, std::function<QDateTime()> clock, QObject* parent)
      : QObject(parent), lease(ttlMs > 0 ? ttlMs : qint64(sessionKeyTtlMinutes()) * 60 * 1000, std::move(clock)) {
    connect(&lease, &support::SessionLease::lapsed, this, &SessionKey::forget);
  }

  SessionKey::~SessionKey() { value.fill(QChar(u'\0')); }

  QDateTime SessionKey::hold(const QString& entered) {
    const QString k = entered.trimmed();
    if (k.isEmpty()) {
      forget();
      return QDateTime();
    }
    value.fill(QChar(u'\0'));
    value = k;
    const QDateTime until = lease.start();
    emit changed();
    return until;
  }

  QString SessionKey::key() {
    if (!value.isEmpty() && !lease.live()) forget();
    return value;
  }

  QDateTime SessionKey::expiresAt() { return key().isEmpty() ? QDateTime() : lease.expiry(); }

  void SessionKey::forget() {
    const bool had = !value.isEmpty();
    value.fill(QChar(u'\0'));   // our own buffer; a copy a request still holds is its own
    value.clear();
    lease.stop();
    if (had) emit changed();
  }

}  // namespace stencil::llm
