// The TURN relay's session login (src/app/pair/TurnLogin, contracts/pair §8): pair.json's TTL on a
// fake clock, all three parts or none, an address isTurnAddress refuses, forget, the expiry timer,
// the wipe when the application quits, and nothing of it in QSettings.
#include "TurnLogin.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSettings>
#include <QTimer>
#include <cstdio>

#include "../../support/check.hpp"

using stencil::gui::TurnLogin;
using stencil::net::pair::TurnServer;

namespace {
  const QString PASS = QStringLiteral("s3cret-turn-pass");

  bool settingsHold(const QString& secret) {
    QSettings qs;
    for (const QString& k : qs.allKeys())
      if (k.contains(secret) || qs.value(k).toString().contains(secret)) return true;
    return false;
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  QCoreApplication::setOrganizationName(QStringLiteral("StencilTests"));
  QCoreApplication::setApplicationName(QStringLiteral("turnLogin"));
  const TurnServer login{QStringLiteral(" turn:relay.example.org:3478 "), QStringLiteral(" ann "), PASS};

  std::printf("ttl on a fake clock:\n");
  {
    const QDateTime t0(QDate(2026, 11, 21), QTime(9, 0));
    QDateTime now = t0;
    TurnLogin held(0, [&now] { return now; });
    int changes = 0;
    QObject::connect(&held, &TurnLogin::changed, &held, [&changes] { ++changes; });
    check(!held.login().isSet() && !held.expiresAt().isValid(), "nothing is held at first");
    const QDateTime until = held.hold(login);
    check(until == t0.addSecs(720 * 60), "held for pair.json turn.sessionTtlMinutes (720)");
    const TurnServer got = held.login();
    check(got.url == "turn:relay.example.org:3478" && got.username == "ann" && got.password == PASS,
          "the address and username are held trimmed, the password as typed");
    check(held.expiresAt() == until && changes == 1, "the expiry is reported and the hold announced");
    now = until.addMSecs(-1);
    check(held.login().isSet(), "still held a millisecond before the expiry");
    now = until;
    const TurnServer gone = held.login();
    check(gone.url.isEmpty() && gone.username.isEmpty() && gone.password.isEmpty(),
          "address, username and password are dropped together at the expiry");
    check(!held.expiresAt().isValid() && changes == 2, "the drop is announced once");
    check(!settingsHold(PASS) && !settingsHold(QStringLiteral("relay.example.org")), "nothing reached QSettings");
  }

  std::printf("all three, or none:\n");
  {
    TurnLogin held;
    int changes = 0;
    QObject::connect(&held, &TurnLogin::changed, &held, [&changes] { ++changes; });
    check(!held.hold({login.url, login.username, QString()}).isValid() && changes == 0, "no password: nothing held");
    check(!held.hold({login.url, QString(), PASS}).isValid() && changes == 0, "no username: nothing held");
    check(!held.hold({QStringLiteral("turns:relay.example.org:5349"), login.username, PASS}).isValid() &&
              !held.hold({QStringLiteral("turn:ann:pw@relay.example.org"), login.username, PASS}).isValid(),
          "a turns: address or a login inside the address is refused");
    held.hold(login);
    held.forget();
    check(!held.login().isSet() && !held.expiresAt().isValid() && changes == 2, "forget drops it");
    held.forget();
    check(changes == 2, "forgetting nothing announces nothing");
    held.hold(login);
    check(!held.hold({QString(), QString(), QString()}).isValid() && !held.login().isSet(), "an empty login forgets");
  }

  std::printf("the expiry timer:\n");
  {
    TurnLogin held(80);
    bool dropped = false;
    QObject::connect(&held, &TurnLogin::changed, &held, [&held, &dropped] { dropped = !held.expiresAt().isValid(); });
    held.hold(login);
    QElapsedTimer waited;
    waited.start();
    while (!dropped && waited.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
    check(dropped, "the timer drops the login at the TTL with nothing reading it");
    check(waited.elapsed() >= 70, "not before the TTL");
  }

  std::printf("the process-wide record:\n");
  {
    TurnLogin& held = TurnLogin::instance();
    check(&held == &TurnLogin::instance() && held.parent() == &app, "one record, owned by the app");
    held.hold(login);
    check(!settingsHold(PASS), "held, still nothing in QSettings");
    QTimer::singleShot(0, &app, &QCoreApplication::quit);
    app.exec();
    check(!held.login().isSet(), "quitting the application wipes the login");
  }

  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
