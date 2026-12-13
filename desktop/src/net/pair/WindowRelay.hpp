#pragma once
// The same-machine relay for pairing codes (contracts/pair §8): every Stencil window of this user listens
// on a local socket named in one private folder, answers a roll call, and trades an invite's two codes
// with the window that asked. A message is data: a code still goes through decodeCode and its caps.
// Browser twin: browser/js/net/pair/rtc/tabs.js (a BroadcastChannel there).
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>
#include <optional>

class QJsonObject;
class QJsonValue;
class QLocalServer;
class QLocalSocket;

namespace stencil::net::pair {

  class WindowRelay : public QObject {
    Q_OBJECT
   public:
    static constexpr int ROLL_CALL_MS = 300;
    static constexpr int MAX_WINDOWS = 32;    // folder entries read per roll call; stale ones are removed
    static constexpr int MAX_INCOMING = 16;   // connections held open at once; one more is closed unread
    static constexpr int SPEAK_MS = 2000;     // an incoming connection says what it wants within this, or goes
    static constexpr int TOUCH_MS = 10 * 60 * 1000;    // a live window renews its name this often…
    static constexpr int STALE_MS = 60 * 60 * 1000;    // …so a refused name this much older is a crashed window's
    struct Window {
      QString id;
      QString name;   // a peer's bytes, at most caps.maxNameChars code points
    };
    enum class Failure { REFUSED, BUSY, CANCELLED, REPLACED, TIMEOUT, GONE, BAD_CODE };
    // The answer code, or why there is none.
    using Answered = std::function<void(const QString& answer, std::optional<Failure> failure)>;

    // Listens and names itself in `dir`; unavailable when it cannot do either.
    explicit WindowRelay(const QString& dir, QObject* parent = nullptr);
    ~WindowRelay() override;

    bool available() const { return isListening; }
    QString id() const { return own; }
    std::function<QString()> name;   // what the other windows list this one as
    std::function<bool()> busy;      // a window already pairing answers no roll call

    // The other windows that answer within `ms`.
    void discover(std::function<void(const QList<Window>&)> done, int ms = ROLL_CALL_MS);
    // An invite to window `to`, answered once; a newer one to the same window replaces it.
    void invite(const QString& to, const QString& code, const QString& hostName, Answered done, int timeoutMs);
    // Takes back an invite at any point, answered or not: the other window's prompt or join ends.
    void withdraw(const QString& to);
    // The invite to `to` is over, let in or not: its connection closes, saying nothing more.
    void finish(const QString& to);
    // This window's answer to offer `offerId`, its connection kept until close(); or its refusal.
    void answer(int offerId, const QString& code);
    void decline(int offerId, bool isBusy = false, bool isUnusable = false);
    void close(int offerId);

    // What a failure says, as a reason after "Pairing failed — ".
    static QString reason(Failure failure);
    // A line's cap in bytes: a code, a name and the JSON around them.
    static int maxLine();
    static bool isId(const QString& s);
    // The socket a window of id `id` listens on.
    static QString serverName(const QString& id);

   signals:
    void offered(int offerId, const QString& hostName, const QString& code);
    // The inviting window took offer `offerId` back, or closed before it was answered.
    void withdrawn(int offerId);

   private:
    struct Outgoing {
      QPointer<QLocalSocket> socket;
      Answered done;   // empty once answered: the connection waits for finish() or withdraw()
    };
    using Heard = void (WindowRelay::*)(QLocalSocket* s, const QJsonObject& m);
    using Replied = void (WindowRelay::*)(const QString& to, const QJsonObject& m);
    void accepted();
    void heard(QLocalSocket* s, const QJsonObject& m);
    void heardWho(QLocalSocket* s, const QJsonObject& m);
    void heardOffer(QLocalSocket* s, const QJsonObject& m);
    void heardWithdraw(QLocalSocket* s, const QJsonObject& m);
    void repliedAnswer(const QString& to, const QJsonObject& m);
    void repliedDecline(const QString& to, const QJsonObject& m);
    void settleOutgoing(const QString& to, const QString& answer, std::optional<Failure> failure);
    void dropOffer(int offerId);
    void touchMarker() const;
    // An offer's socket that has been answered.
    static bool isAnswered(const QLocalSocket* s);
    QLocalSocket* dial(const QString& to, QObject* owner);
    QString markerOf(const QString& id) const;

    QString dir;
    QString own;
    bool isListening = false;
    QLocalServer* server = nullptr;
    QHash<int, QPointer<QLocalSocket>> offers;   // offer id -> the inviting window's connection
    QHash<QString, Outgoing> outgoing;           // window id -> the invite waiting on its answer
    int lastOffer = 0;
  };

  // The relay's words (§4 caps): a code at most maxCodeChars, a word at most `max` code points, else none.
  int maxRelayedCode();
  std::optional<QString> relayedWord(const QJsonValue& v, int max);
  // Closed once what was written has left, or after a grace at the latest.
  void closeWhenSent(QLocalSocket* s);
  // Lines of one JSON object each, read off `s` through maxLine(); false once a line broke the cap.
  bool readLines(QLocalSocket* s, const std::function<void(const QJsonObject&)>& each);
  void writeLine(QLocalSocket* s, const QJsonObject& m);
  // `server` listening on `name`, never joining a listener already there: a taken socket file fails the listen
  // anyway; on Windows the pipe name's first instance is taken first (WindowRelayWin.cpp).
  bool listenFirst(QLocalServer* server, const QString& name);
  // The listener `s` reached runs as this user. A pipe name any local process may take on Windows, so there
  // the server's process token is compared (logged once when not); elsewhere the private folder settles it.
#ifdef Q_OS_WIN
  bool listenerIsOwn(QLocalSocket* s);
#else
  inline bool listenerIsOwn(QLocalSocket*) { return true; }
#endif

  // Every window of this process takes a relay named in `dir`, the folder all of this user's windows share.
  void installWindowRelay(const QString& dir);

}  // namespace stencil::net::pair
