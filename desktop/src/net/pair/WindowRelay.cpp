// The window relay's listening end: its name in the folder, the roll calls it answers and the offers made
// to this window; the dialling end is WindowRelayDial.cpp. Browser twin:
// browser/js/net/pair/rtc/tabs.js TabRelay.
#include "WindowRelay.hpp"
#include "PairConfig.hpp"
#include "PairSignaling.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QTimer>
#include <algorithm>

namespace stencil::net::pair {

  namespace {
    constexpr int ID_CHARS = 10;
    constexpr int LISTEN_TRIES = 3;     // a fresh id per try: one already listened on is never taken over
    constexpr int CLOSE_GRACE_MS = 1000;
    const char* const OFFER_PROPERTY = "relayOffer";
    const char* const SPEAK_TIMER = "relaySpeak";
    const char* const ANSWERED_PROPERTY = "relayAnswered";
  }  // namespace

  int maxRelayedCode() { return config().code.value(QLatin1String("maxCodeChars")).toInt(32767); }

  std::optional<QString> relayedWord(const QJsonValue& v, int max) {
    if (!v.isString()) return std::nullopt;
    const QString s = v.toString();
    if (s.size() > 2 * max || charCount(s) > max) return std::nullopt;
    return s;
  }

  void closeWhenSent(QLocalSocket* s) {
    if (!s) return;
    QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
    QTimer::singleShot(CLOSE_GRACE_MS, s, [s] { s->abort(); s->deleteLater(); });
    s->disconnectFromServer();
    if (s->state() == QLocalSocket::UnconnectedState) s->deleteLater();
  }

  bool readLines(QLocalSocket* s, const std::function<void(const QJsonObject&)>& each) {
    while (s->canReadLine()) {
      const QByteArray line = s->readLine(WindowRelay::maxLine() + 1);
      if (!line.endsWith('\n')) return false;
      const QJsonDocument d = QJsonDocument::fromJson(line);
      if (d.isObject()) each(d.object());
    }
    return s->bytesAvailable() <= WindowRelay::maxLine();
  }

  void writeLine(QLocalSocket* s, const QJsonObject& m) {
    if (s) s->write(QJsonDocument(m).toJson(QJsonDocument::Compact) + '\n');
  }

#ifndef Q_OS_WIN
  bool listenFirst(QLocalServer* server, const QString& name) { return server->listen(name); }
#endif

  int WindowRelay::maxLine() { return maxRelayedCode() + 4 * std::max(1, config().caps.maxNameChars) + 256; }

  bool WindowRelay::isId(const QString& s) {
    static const QRegularExpression re(QStringLiteral("^[a-z0-9]{%1}$").arg(ID_CHARS));
    return re.match(s).hasMatch();
  }

  QString WindowRelay::serverName(const QString& id) { return QStringLiteral("stencil-pair-") + id; }

  QString WindowRelay::markerOf(const QString& id) const { return dir + QLatin1Char('/') + id; }

  bool WindowRelay::isAnswered(const QLocalSocket* s) { return s && s->property(ANSWERED_PROPERTY).toBool(); }

  // Written afresh, or put back when a roll call took it for a crashed window's.
  void WindowRelay::touchMarker() const {
    QFile marker(markerOf(own));
    if (marker.open(QIODevice::WriteOnly)) marker.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
  }

  WindowRelay::WindowRelay(const QString& dir, QObject* parent) : QObject(parent), dir(dir) {
    if (dir.isEmpty() || !QDir().mkpath(dir)) return;
    QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    server = new QLocalServer(this);
    server->setSocketOptions(QLocalServer::UserAccessOption);
    for (int i = 0; i < LISTEN_TRIES && !isListening; ++i) {
      own = randomWord(ID_CHARS);
      isListening = listenFirst(server, serverName(own));
    }
    if (!isListening) return;
    QFile marker(markerOf(own));
    if (!marker.open(QIODevice::WriteOnly)) {
      server->close();
      isListening = false;
      return;
    }
    connect(server, &QLocalServer::newConnection, this, &WindowRelay::accepted);
    auto* touch = new QTimer(this);
    connect(touch, &QTimer::timeout, this, &WindowRelay::touchMarker);
    touch->start(TOUCH_MS);
  }

  // A socket that closes as it is deleted signals nothing back into a relay already half gone.
  WindowRelay::~WindowRelay() {
    if (isListening) QFile::remove(markerOf(own));
    for (QLocalSocket* s : findChildren<QLocalSocket*>()) s->disconnect();
  }

  void WindowRelay::accepted() {
    while (QLocalSocket* s = server->nextPendingConnection()) {
      if (server->findChildren<QLocalSocket*>(Qt::FindDirectChildrenOnly).size() > MAX_INCOMING) {
        s->abort();
        s->deleteLater();
        continue;
      }
      auto* quiet = new QTimer(s);
      quiet->setObjectName(QLatin1String(SPEAK_TIMER));
      quiet->setSingleShot(true);
      connect(quiet, &QTimer::timeout, s, [s] { s->abort(); });
      quiet->start(SPEAK_MS);
      connect(s, &QLocalSocket::readyRead, this, [this, s] {
        if (!readLines(s, [this, s](const QJsonObject& m) { heard(s, m); })) s->abort();
      });
      connect(s, &QLocalSocket::disconnected, this, [this, s] {
        const int id = s->property(OFFER_PROPERTY).toInt();
        // Closing once answered is how an invite ends; before that it is the inviter giving up.
        if (id && offers.value(id) == s) isAnswered(s) ? void(offers.remove(id)) : dropOffer(id);
        s->deleteLater();
      });
    }
  }

  void WindowRelay::heard(QLocalSocket* s, const QJsonObject& m) {
    static const QHash<QString, Heard> BY_TYPE{
        {QStringLiteral("who"), &WindowRelay::heardWho},
        {QStringLiteral("offer"), &WindowRelay::heardOffer},
        {QStringLiteral("withdraw"), &WindowRelay::heardWithdraw},
    };
    if (const Heard h = BY_TYPE.value(m.value(QLatin1String("t")).toString())) (this->*h)(s, m);
  }

  void WindowRelay::heardWho(QLocalSocket* s, const QJsonObject&) {
    if (!busy || !busy())
      writeLine(s, {{"t", "here"}, {"name", cutChars(name ? name() : QString(), config().caps.maxNameChars)}});
    closeWhenSent(s);
  }

  void WindowRelay::heardOffer(QLocalSocket* s, const QJsonObject& m) {
    if (s->property(OFFER_PROPERTY).toInt()) return;
    const auto code = relayedWord(m.value(QLatin1String("code")), maxRelayedCode());
    if (!code) {
      writeLine(s, {{"t", "decline"}, {"unusable", true}});
      return closeWhenSent(s);
    }
    const int id = ++lastOffer;
    s->setProperty(OFFER_PROPERTY, id);
    if (auto* quiet = s->findChild<QTimer*>(QLatin1String(SPEAK_TIMER))) quiet->stop();
    offers.insert(id, s);
    // A window that closed takes its offer with it; past caps.maxGuests the oldest one unanswered goes all the same.
    while (offers.size() > std::max(1, config().caps.maxGuests)) {
      QList<int> waiting;
      for (auto it = offers.cbegin(); it != offers.cend(); ++it)
        if (!isAnswered(it.value())) waiting << it.key();
      if (waiting.isEmpty()) break;
      dropOffer(*std::min_element(waiting.cbegin(), waiting.cend()));
    }
    emit offered(id, relayedWord(m.value(QLatin1String("name")), config().caps.maxNameChars).value_or(QString()), *code);
  }

  void WindowRelay::heardWithdraw(QLocalSocket* s, const QJsonObject&) {
    if (const int id = s->property(OFFER_PROPERTY).toInt()) dropOffer(id);
  }

  void WindowRelay::dropOffer(int offerId) {
    closeWhenSent(offers.take(offerId));
    emit withdrawn(offerId);
  }

  void WindowRelay::answer(int offerId, const QString& code) {
    QLocalSocket* s = offers.value(offerId);
    if (!s) return;
    s->setProperty(ANSWERED_PROPERTY, true);
    writeLine(s, {{"t", "answer"}, {"code", code}});
  }

  void WindowRelay::decline(int offerId, bool isBusy, bool isUnusable) {
    QPointer<QLocalSocket> s = offers.take(offerId);
    writeLine(s, {{"t", "decline"}, {"busy", isBusy}, {"unusable", isUnusable}});
    closeWhenSent(s);
  }

  void WindowRelay::close(int offerId) { closeWhenSent(offers.take(offerId)); }

  void installWindowRelay(const QString& dir) {
    signaling().windows = [dir](QObject* parent) { return new WindowRelay(dir, parent); };
  }

}  // namespace stencil::net::pair
