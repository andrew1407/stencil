#include "TurnLogin.hpp"

#include <QCoreApplication>
#include <QPointer>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  TurnLogin& TurnLogin::instance() {
    static QPointer<TurnLogin> one;
    if (!one) {
      one = new TurnLogin(0, {}, QCoreApplication::instance());
      if (QCoreApplication::instance())
        connect(qApp, &QCoreApplication::aboutToQuit, one.data(), &TurnLogin::forget);
    }
    return *one;
  }

  TurnLogin::TurnLogin(qint64 ttlMs, std::function<QDateTime()> clock, QObject* parent)
      : QObject(parent),
        lease(ttlMs > 0 ? ttlMs : qint64(pair::config().turnSessionTtlMinutes) * 60 * 1000, std::move(clock)) {
    connect(&lease, &support::SessionLease::lapsed, this, &TurnLogin::forget);
  }

  TurnLogin::~TurnLogin() { wipe(); }

  QDateTime TurnLogin::hold(const pair::TurnServer& login) {
    const pair::TurnServer next{login.url.trimmed(), login.username.trimmed(), login.password};
    if (!next.isSet() || !pair::isTurnAddress(next.url)) {
      forget();
      return QDateTime();
    }
    wipe();
    held = next;
    const QDateTime until = lease.start();
    emit changed();
    return until;
  }

  pair::TurnServer TurnLogin::login() {
    if (held.isSet() && !lease.live()) forget();
    return held;
  }

  QDateTime TurnLogin::expiresAt() { return login().isSet() ? lease.expiry() : QDateTime(); }

  void TurnLogin::forget() {
    const bool had = held.isSet();
    wipe();
    lease.stop();
    if (had) emit changed();
  }

  // Our own buffers; a copy an invite still holds is its own.
  void TurnLogin::wipe() {
    held.password.fill(QChar(u'\0'));
    held = pair::TurnServer();
  }

}  // namespace stencil::gui
