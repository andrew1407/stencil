// The window relay (contracts/pair §8) over real local sockets in a scratch folder: the roll call finds the
// other windows and never this one, a busy window keeps quiet, a stale name is cleared, an over-long line,
// a silent connection and one past the cap are cut off; an invite answered, declined, withdrawn, orphaned and
// crowded out; and a relay closing with connections open calls nothing back.
#include "PairConfig.hpp"
#include "WindowRelay.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <QThread>
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "../../support/check.hpp"
#include "../../support/pump.hpp"

using stencil::net::pair::WindowRelay;
using Failure = WindowRelay::Failure;

namespace {

  const stencil::test::Pump pumpUntil{4000, stencil::test::PACE_THREADED_FLUSH};

  QList<WindowRelay::Window> rollOf(WindowRelay& r) {
    QList<WindowRelay::Window> got;
    bool isDone = false;
    r.discover([&](const QList<WindowRelay::Window>& w) { got = w; isDone = true; }, 200);
    pumpUntil([&] { return isDone; });
    return got;
  }

  struct Result {
    bool isDone = false;
    QString answer;
    std::optional<Failure> failure;
  };
  WindowRelay::Answered into(Result& r) {
    return [&r](const QString& a, std::optional<Failure> f) { r = {true, a, f}; };
  }

  // A connection to `id` as any process could open one, already connected; `line` sent when given.
  std::unique_ptr<QLocalSocket> dialRaw(const QString& id, const QByteArray& line = {}) {
    auto s = std::make_unique<QLocalSocket>();
    s->connectToServer(WindowRelay::serverName(id));
    s->waitForConnected(1000);
    if (!line.isEmpty()) s->write(line + '\n');
    s->flush();
    return s;
  }
  QByteArray offerLine(const QString& code) {
    return QJsonDocument(QJsonObject{{"t", "offer"}, {"name", "Raw"}, {"code", code}}).toJson(QJsonDocument::Compact);
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  QTemporaryDir scratch;
  const QString dir = scratch.path() + QStringLiteral("/pairWindows");
  {
    WindowRelay a(dir), b(dir);
    b.name = [] { return QStringLiteral("Bee"); };
    check(a.available() && b.available() && a.id() != b.id() && QFile::exists(dir + "/" + a.id()), "two relays listen, each named in the folder");
#ifndef Q_OS_WIN
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                                            QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    const QFileDevice::Permissions mode = QFile::permissions(dir);
    check((mode & QFileDevice::ReadOwner) && (mode & QFileDevice::WriteOwner) && (mode & QFileDevice::ExeOwner) && !(mode & others),
          "the folder of window names is the user's alone (0700)");
#endif
    QFile stale(dir + QStringLiteral("/zzzzzzzzzz"));
    check(stale.open(QIODevice::WriteOnly), "a stale name is planted");
    stale.close();
    const auto roll = rollOf(a);
    check(roll.size() == 1 && roll.first().id == b.id() && roll.first().name == QLatin1String("Bee"), "the roll finds the other window, never this one");
    check(pumpUntil([&] { return !QFile::exists(stale.fileName()); }, 1000), "a name nothing listens on is cleared");
    b.busy = [] { return true; };
    check(rollOf(a).isEmpty(), "a window already pairing answers no roll call");
    b.busy = {};

    QList<std::tuple<int, QString, QString>> offers;
    QList<int> withdrawn;
    QObject::connect(&b, &WindowRelay::offered, &b, [&](int id, const QString& n, const QString& c) { offers << std::make_tuple(id, n, c); });
    QObject::connect(&b, &WindowRelay::withdrawn, &b, [&](int id) { withdrawn << id; });
    Result r;
    a.invite(b.id(), QStringLiteral("OFFER-1"), QStringLiteral("Ay"), into(r), 4000);
    check(pumpUntil([&] { return offers.size() == 1; }) && std::get<1>(offers[0]) == QLatin1String("Ay") &&
              std::get<2>(offers[0]) == QLatin1String("OFFER-1"), "an invite reaches the other window with its name and code");
    b.answer(std::get<0>(offers[0]), QStringLiteral("ANSWER-1"));
    check(pumpUntil([&] { return r.isDone; }) && !r.failure && r.answer == QLatin1String("ANSWER-1"), "…and its answer comes back");

    r = {};
    a.invite(b.id(), QStringLiteral("OFFER-2"), QString(), into(r), 4000);
    pumpUntil([&] { return offers.size() == 2; });
    b.decline(std::get<0>(offers[1]), true);
    check(pumpUntil([&] { return r.isDone; }) && r.failure == Failure::BUSY && WindowRelay::reason(Failure::BUSY).contains(QLatin1String("pairing")),
          "a busy decline says busy, in words");

    r = {};
    a.invite(b.id(), QStringLiteral("OFFER-3"), QString(), into(r), 4000);
    pumpUntil([&] { return offers.size() == 3; });
    a.withdraw(b.id());
    check(r.isDone && r.failure == Failure::CANCELLED, "a withdrawal settles the host's invite at once");
    check(pumpUntil([&] { return withdrawn.contains(std::get<0>(offers[2])); }), "…and closes the other window's question");

    r = {};
    Result newer;
    a.invite(b.id(), QStringLiteral("OFFER-OLD"), QString(), into(r), 150);
    pumpUntil([&] { return offers.size() == 4; });
    a.withdraw(b.id());
    a.invite(b.id(), QStringLiteral("OFFER-NEW"), QString(), into(newer), 4000);
    pumpUntil([] { return false; }, 400);
    check(r.failure == Failure::CANCELLED && !newer.isDone, "an earlier invite's clock never fails a newer one to the same window");
    pumpUntil([&] { return offers.size() == 5; });
    b.answer(std::get<0>(offers[4]), QStringLiteral("ANSWER-NEW"));
    check(pumpUntil([&] { return newer.isDone; }) && newer.answer == QLatin1String("ANSWER-NEW"), "…which is answered in its own time");
    const qsizetype heldBefore = withdrawn.size();
    a.withdraw(b.id());
    check(pumpUntil([&] { return withdrawn.contains(std::get<0>(offers[4])); }), "a withdraw after the answer still reaches the other window");

    Result kept;
    a.invite(b.id(), QStringLiteral("OFFER-KEPT"), QString(), into(kept), 4000);
    pumpUntil([&] { return offers.size() == 6; });
    b.answer(std::get<0>(offers[5]), QStringLiteral("ANSWER-KEPT"));
    pumpUntil([&] { return kept.isDone; });
    a.finish(b.id());
    pumpUntil([] { return false; }, 200);
    check(withdrawn.size() == heldBefore + 1, "an answered invite that finishes closes without a withdrawal");
    b.close(std::get<0>(offers[5]));

    Result unusable;
    a.invite(b.id(), QString(stencil::net::pair::maxRelayedCode() + 1, 'c'), QString(), into(unusable), 4000);
    check(pumpUntil([&] { return unusable.isDone; }) && unusable.failure == Failure::BAD_CODE && offers.size() == 6,
          "a code past maxCodeChars is declined as unusable at once, never offered");

    const int cap = std::max(1, stencil::net::pair::config().caps.maxGuests);
    std::vector<std::unique_ptr<QLocalSocket>> crowd;
    for (int i = 0; i <= cap; ++i) crowd.push_back(dialRaw(b.id(), offerLine(QStringLiteral("CROWD-%1").arg(i))));
    check(pumpUntil([&] { return offers.size() == 6 + cap + 1; }) && withdrawn.contains(std::get<0>(offers[6])),
          "past caps.maxGuests offers waiting, the oldest is withdrawn");
    crowd.clear();
    check(pumpUntil([&] { return withdrawn.size() == 4 + cap; }), "an inviting window that closes takes its offer back");

    auto quiet = dialRaw(b.id());
    QElapsedTimer heard;
    heard.start();
    check(pumpUntil([&] { return quiet->state() == QLocalSocket::UnconnectedState; }, WindowRelay::SPEAK_MS + 2000) &&
              heard.elapsed() >= WindowRelay::SPEAK_MS - 200, "a connection that says nothing is closed after SPEAK_MS");

    std::vector<std::unique_ptr<QLocalSocket>> silent;
    for (int i = 0; i < WindowRelay::MAX_INCOMING + 4; ++i) silent.push_back(dialRaw(b.id()));
    const auto shut = [&] {
      return std::count_if(silent.begin(), silent.end(), [](const auto& s) { return s->state() == QLocalSocket::UnconnectedState; });
    };
    QElapsedTimer crowded;
    crowded.start();
    check(pumpUntil([&] { return shut() >= 4; }, 1000) && crowded.elapsed() < WindowRelay::SPEAK_MS, "connections past MAX_INCOMING are closed unread");
    silent.clear();

    auto raw = dialRaw(b.id(), QByteArray(WindowRelay::maxLine() + 64, 'x'));
    check(pumpUntil([&] { return raw->state() == QLocalSocket::UnconnectedState; }) && offers.size() == 6 + cap + 1,
          "a line past the cap is cut off unread");

    r = {};
    auto c = std::make_unique<WindowRelay>(dir);
    a.invite(c->id(), QStringLiteral("OFFER-4"), QString(), into(r), 4000);
    pumpUntil([] { return false; }, 100);
    const QString cName = dir + "/" + c->id();
    c.reset();
    check(pumpUntil([&] { return r.isDone; }) && r.failure == Failure::GONE && !QFile::exists(cName),
          "a window that closes takes its name, and its invite settles gone");

    Result toClosing;
    auto d = std::make_unique<WindowRelay>(dir);
    auto held = dialRaw(d->id(), offerLine(QStringLiteral("HELD")));
    d->invite(b.id(), QStringLiteral("OFFER-5"), QString(), into(toClosing), 4000);
    pumpUntil([&] { return offers.size() == 7 + cap + 1; });
    d.reset();
    check(pumpUntil([&] { return held->state() == QLocalSocket::UnconnectedState; }) && !toClosing.isDone,
          "a relay closing with an offer held and an invite out closes both and calls back nothing");
  }
  {
    // An answer sent before the withdrawal reaches the guest's window crosses it: the host's invite stays withdrawn.
    WindowRelay a(dir), b(dir);
    QList<int> offered;
    QObject::connect(&b, &WindowRelay::offered, &b, [&](int id, const QString&, const QString&) { offered << id; });
    int settled = 0;
    Result r;
    a.invite(b.id(), QStringLiteral("OFFER-X"), QString(), [&](const QString& ans, std::optional<Failure> f) { ++settled; r = {true, ans, f}; }, 4000);
    check(pumpUntil([&] { return offered.size() == 1; }), "an invite to cross is offered");
    a.withdraw(b.id());
    b.answer(offered.first(), QStringLiteral("ANSWER-LATE"));
    pumpUntil([] { return false; }, 300);
    check(settled == 1 && r.failure == Failure::CANCELLED && r.answer.isEmpty(), "an answer that crossed the withdrawal settles nothing again");
  }
  check(QDir(dir).entryList(QDir::Files).isEmpty(), "every relay took its name back on close");
  return failures ? 1 : 0;
}
