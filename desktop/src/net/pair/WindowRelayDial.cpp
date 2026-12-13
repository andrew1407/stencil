// The window relay's dialling end: the roll call over the folder's names, clearing those nothing listens
// on, and the invites sent to one window each, settled once. Browser twin:
// browser/js/net/pair/rtc/tabs.js TabRelay discover() and invite().
#include "WindowRelay.hpp"
#include "PairConfig.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
#include <algorithm>
#include <array>
#include <memory>
#include <utility>

namespace stencil::net::pair {

  namespace {
    struct Reason {
      WindowRelay::Failure failure;
      const char* words;
    };
    constexpr std::array<Reason, 7> REASONS{{
        {WindowRelay::Failure::REFUSED, QT_TRANSLATE_NOOP("WindowRelay", "the other window declined")},
        {WindowRelay::Failure::BUSY, QT_TRANSLATE_NOOP("WindowRelay", "that window is already pairing")},
        {WindowRelay::Failure::CANCELLED, QT_TRANSLATE_NOOP("WindowRelay", "the invite was withdrawn")},
        {WindowRelay::Failure::REPLACED, QT_TRANSLATE_NOOP("WindowRelay", "a newer invite went to that window")},
        {WindowRelay::Failure::TIMEOUT, QT_TRANSLATE_NOOP("WindowRelay", "the other window did not answer")},
        {WindowRelay::Failure::GONE, QT_TRANSLATE_NOOP("WindowRelay", "the other window closed")},
        {WindowRelay::Failure::BAD_CODE, QT_TRANSLATE_NOOP("WindowRelay", "the other window sent no usable answer")},
    }};
  }  // namespace

  QString WindowRelay::reason(Failure failure) {
    const auto it = std::find_if(REASONS.begin(), REASONS.end(), [failure](const Reason& r) { return r.failure == failure; });
    return it == REASONS.end() ? QString() : tr(it->words);
  }

  QLocalSocket* WindowRelay::dial(const QString& to, QObject* owner) {
    if (!isListening || !isId(to) || to == own) return nullptr;
    return new QLocalSocket(owner);
  }

  void WindowRelay::discover(std::function<void(const QList<Window>&)> done, int ms) {
    auto found = std::make_shared<QList<Window>>();
    auto* round = new QObject(this);
    QStringList ids = isListening ? QDir(dir).entryList(QDir::Files, QDir::Time) : QStringList();
    ids.removeIf([this](const QString& id) { return id == own || !isId(id); });
    for (const QString& id : ids.mid(0, MAX_WINDOWS)) {
      QLocalSocket* s = dial(id, round);
      // A listener not of this user is no window of the roll call: it hears nothing and leaves no trace.
      connect(s, &QLocalSocket::connected, s, [s] {
        if (listenerIsOwn(s)) return writeLine(s, {{"t", "who"}});
        s->disconnect();   // closed after `connected` has returned: the socket is still settling inside it
        QMetaObject::invokeMethod(s, [s] { s->abort(); }, Qt::QueuedConnection);
      });
      connect(s, &QLocalSocket::readyRead, s, [s, id, found] {
        const bool fits = readLines(s, [&](const QJsonObject& m) {
          const bool isSeen = std::any_of(found->begin(), found->end(), [&](const Window& w) { return w.id == id; });
          if (m.value(QLatin1String("t")).toString() != QLatin1String("here") || isSeen) return;
          found->append({id, relayedWord(m.value(QLatin1String("name")), config().caps.maxNameChars).value_or(QString())});
        });
        if (!fits) s->abort();
      });
      // A window that closed without taking its name back: nothing listens there now.
      // A refusal is also a busy window's full backlog: only a name not renewed for STALE_MS is a crashed window's.
      connect(s, &QLocalSocket::errorOccurred, s, [this, id](QLocalSocket::LocalSocketError e) {
        const QFileInfo marker(markerOf(id));
        const bool isStale = marker.lastModified().msecsTo(QDateTime::currentDateTime()) > STALE_MS;
        if (e == QLocalSocket::ServerNotFoundError) QFile::remove(marker.filePath());
        if (e != QLocalSocket::ConnectionRefusedError || !isStale) return;
        QFile::remove(marker.filePath());
        QLocalServer::removeServer(serverName(id));
      });
      s->connectToServer(serverName(id));
    }
    QTimer::singleShot(std::max(0, ms), round, [round, found, done = std::move(done)] {
      round->deleteLater();
      done(*found);
    });
  }

  void WindowRelay::invite(const QString& to, const QString& code, const QString& hostName, Answered done, int timeoutMs) {
    settleOutgoing(to, QString(), Failure::REPLACED);
    QLocalSocket* s = dial(to, this);
    if (!s) return done(QString(), Failure::GONE);
    outgoing.insert(to, Outgoing{s, std::move(done)});
    QTimer::singleShot(std::max(1, timeoutMs), s, [this, s, to] {
      if (outgoing.value(to).socket == s && outgoing.value(to).done) settleOutgoing(to, QString(), Failure::TIMEOUT);
    });
    const QString name = cutChars(hostName, config().caps.maxNameChars);
    connect(s, &QLocalSocket::connected, this, [this, s, to, code, name] {
      if (listenerIsOwn(s)) return writeLine(s, {{"t", "offer"}, {"name", name}, {"code", code}});
      // The code never leaves and no reply is heard; settled once `connected` has returned.
      s->disconnect(this);
      QMetaObject::invokeMethod(this, [this, s, to] {
        if (outgoing.value(to).socket == s) settleOutgoing(to, QString(), Failure::GONE);
      }, Qt::QueuedConnection);
    });
    connect(s, &QLocalSocket::readyRead, this, [this, s, to] {
      static const QHash<QString, Replied> BY_TYPE{
          {QStringLiteral("answer"), &WindowRelay::repliedAnswer},
          {QStringLiteral("decline"), &WindowRelay::repliedDecline},
      };
      const bool fits = readLines(s, [this, s, to](const QJsonObject& m) {
        const Replied r = BY_TYPE.value(m.value(QLatin1String("t")).toString());
        if (r && outgoing.value(to).socket == s) (this->*r)(to, m);
      });
      if (!fits) settleOutgoing(to, QString(), Failure::BAD_CODE);
    });
    const auto gone = [this, s, to] {
      if (outgoing.value(to).socket != s) return;
      outgoing.value(to).done ? settleOutgoing(to, QString(), Failure::GONE) : finish(to);
    };
    connect(s, &QLocalSocket::disconnected, this, gone);
    connect(s, &QLocalSocket::errorOccurred, this, gone);
    s->connectToServer(serverName(to));
  }

  // The connection stays: the other window's join ends only with finish() or withdraw().
  void WindowRelay::repliedAnswer(const QString& to, const QJsonObject& m) {
    const auto code = relayedWord(m.value(QLatin1String("code")), maxRelayedCode());
    if (!code || !outgoing.value(to).done) return settleOutgoing(to, QString(), Failure::BAD_CODE);
    const Answered done = std::exchange(outgoing[to].done, Answered());
    done(*code, std::nullopt);
  }

  void WindowRelay::repliedDecline(const QString& to, const QJsonObject& m) {
    const bool isBusy = m.value(QLatin1String("busy")).toBool();
    const bool isUnusable = m.value(QLatin1String("unusable")).toBool();
    settleOutgoing(to, QString(), isUnusable ? Failure::BAD_CODE : isBusy ? Failure::BUSY : Failure::REFUSED);
  }

  void WindowRelay::withdraw(const QString& to) {
    if (!outgoing.contains(to)) return;
    writeLine(outgoing.value(to).socket, {{"t", "withdraw"}});
    outgoing.value(to).done ? settleOutgoing(to, QString(), Failure::CANCELLED) : finish(to);
  }

  void WindowRelay::finish(const QString& to) {
    const Outgoing o = outgoing.take(to);
    if (!o.socket) return;
    o.socket->disconnect(this);
    closeWhenSent(o.socket);
  }

  void WindowRelay::settleOutgoing(const QString& to, const QString& answer, std::optional<Failure> failure) {
    if (!outgoing.contains(to)) return;
    const Outgoing o = outgoing.take(to);
    if (o.socket) {
      o.socket->disconnect(this);
      closeWhenSent(o.socket);
    }
    if (o.done) o.done(answer, failure);
  }

}  // namespace stencil::net::pair
