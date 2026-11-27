#pragma once
// The TURN relay's login (contracts/pair/pair-contract.md §8): its address, username and password as
// one record in this process's memory only, for at most pair.json turn.sessionTtlMinutes, as the
// assistant's session key is (llm/client/SessionKey) — never QSettings, the settings JSON, the
// connection store, a log, a URL or a code. Browser twin: js/net/pair/rtc/turnLogin.js.
#include "PairConfig.hpp"
#include "SessionLease.hpp"

#include <QDateTime>
#include <QObject>
#include <functional>

namespace stencil::gui {

  class TurnLogin : public QObject {
    Q_OBJECT
   public:
    // The process-wide record every Pairing window and invite reads, wiped when the application quits.
    static TurnLogin& instance();

    // `ttlMs` 0 = pair.json turn.sessionTtlMinutes; `clock` is the wall clock (a test's fake one).
    explicit TurnLogin(qint64 ttlMs = 0, std::function<QDateTime()> clock = {}, QObject* parent = nullptr);
    ~TurnLogin() override;

    // Holds the login for the TTL from now and returns its expiry; a part missing or an address
    // isTurnAddress refuses forgets instead (invalid).
    QDateTime hold(const stencil::net::pair::TurnServer& login);
    // The held login, or an empty one: an expired one is dropped here first, so no invite carries it.
    stencil::net::pair::TurnServer login();
    // Invalid when nothing is held.
    QDateTime expiresAt();
    void forget();

   signals:
    // Held, forgotten or expired.
    void changed();

   private:
    void wipe();

    support::SessionLease lease;
    stencil::net::pair::TurnServer held;
  };

}  // namespace stencil::gui
