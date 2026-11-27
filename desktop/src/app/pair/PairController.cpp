#include "PairController.hpp"
#include "PairDialog.hpp"

#include <QPointer>
#include <QTimer>
#include <QUuid>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    QString statusWord(pair::PairSession::Status s) {
      switch (s) {
        case pair::PairSession::Status::HOSTING: return QStringLiteral("hosting");
        case pair::PairSession::Status::JOINING: return QStringLiteral("joining");
        case pair::PairSession::Status::JOINED: return QStringLiteral("joined");
        case pair::PairSession::Status::ENDED: return QStringLiteral("ended");
        default: return QStringLiteral("idle");
      }
    }

    void refuse(pair::PairLink* link, QObject* owner) {
      link->setParent(owner);
      link->close(QStringLiteral("refused"));
      link->deleteLater();
    }
  }  // namespace

  PairController::PairController(QObject* parent, Hooks hooks)
      : QObject(parent), links([this] {
          return current && current->getRole() == pair::PairSession::Role::GUEST &&
                         current->getStatus() == pair::PairSession::Status::JOINED ? current->getAddress() : QString();
        }),
        h(std::move(hooks)),
        clientId(QStringLiteral("desktop-") + QUuid::createUuid().toString(QUuid::WithoutBraces)),
        follower(makeFollow()) {}

  PairController::~PairController() {
    dropInvites();
    dropAnswer();
    if (current) current->disconnect(this);
  }

  PairController::State PairController::state() const {
    State s;
    s.verification = verification;
    s.status = QStringLiteral("idle");
    s.follow = following();
    s.chatShare = chatShare;
    if (!current) return s;
    const auto role = current->getRole();
    s.role = role == pair::PairSession::Role::HOST ? QStringLiteral("host")
           : role == pair::PairSession::Role::GUEST ? QStringLiteral("guest") : QString();
    s.status = statusWord(current->getStatus());
    s.address = current->getAddress();
    s.peerName = current->getPeerName();
    s.endCode = current->getEndCode();
    if (role == pair::PairSession::Role::GUEST) s.access = current->getAccess();
    for (const pair::PairHost::GuestView& g : current->peers()) s.peers << g;
    return s;
  }

  pair::PairSession* PairController::begin() {
    if (occupied()) return nullptr;
    if (current) current->deleteLater();
    auto* s = new pair::PairSession(h.connections ? h.connections() : nullptr,
                                    h.localName ? h.localName() : QString(), clientId, this);
    current = s;
    connect(s, &pair::PairSession::statusChanged, this, [this, s] { onStatus(s); });
    connect(s, &pair::PairSession::peer, this, &PairController::sayPeer);
    connect(s, &pair::PairSession::fileRemoved, this, &PairController::sayRemoved);
    connect(s, &pair::PairSession::chatShared, this, &PairController::chatShared);
    connect(s, &pair::PairSession::chatEntryArrived, this, &PairController::chatEntryArrived);
    connect(s, &pair::PairSession::chatReady, this, &PairController::chatReady);
    connect(s, &pair::PairSession::chatPosted, this, [this](const pair::PairHost::GuestView& g, const QString& text,
                                                           const QList<pair::PairChatImage>& images) { emit chatPosted(g.id, g.name, text, images); });
    // From the event loop (the one question never runs inside the link's dispatch), and only while `s` is still the pairing.
    connect(s, &pair::PairSession::focused, follower, [this, s = QPointer(s), f = follower](const QString& id, const QString& name) {
      QTimer::singleShot(0, f, [this, s, f, id, name] { if (s && s == current) f->follow({id, name}); });
    });
    // From the event loop too: the editor it clears may be mid-reload of that same project.
    connect(s, &pair::PairSession::dropped, this, [this, s = QPointer<pair::PairSession>(s)](const QString& id) {
      QTimer::singleShot(0, this, [this, s, id] {
        if (s && s == current && s->getRole() == pair::PairSession::Role::GUEST && h.hostDropped)
          h.hostDropped(s->getAddress(), id);
      });
    });
    return s;
  }

  void PairController::onStatus(pair::PairSession* s) {
    if (s != current) return;
    if (s->getStatus() == pair::PairSession::Status::ENDED) {
      s->disconnect(this);
      chatShare = false;
      dropInvites();
      dropAnswer();
      verification.clear();
      follower->reset();
      if (s->getRole() == pair::PairSession::Role::GUEST && h.guestEnded) h.guestEnded(links);
      links.clear();
      shownId.clear();
      const QString localId = std::exchange(relinkedId, QString());
      if (!localId.isEmpty() && h.unlink) h.unlink(localId);
    }
    if (s->getStatus() == pair::PairSession::Status::JOINED) follower->joined();
    sayStatus();
    emit changed();
  }

  void PairController::host(const QStringList& ids, Done done) {
    pair::PairSession* s = begin();
    if (!s) return done(false, QStringLiteral("already pairing — leave first"));
    const QString active = h.activeProjectId ? h.activeProjectId() : QString();
    QList<pair::PairEntry> entries;
    for (const QString& id : ids.isEmpty() && !active.isEmpty() ? QStringList{active} : ids)
      if (auto e = h.entryOf ? h.entryOf(id) : std::nullopt) entries << *e;
    s->host(entries, h.backing ? h.backing() : pair::PairBacking(), [this, active, done](bool ok, QString result) {
      if (ok) {
        shownId = active;
        relink(active);
        follower->lead();
      }
      emit changed();
      done(ok, result);
    });
  }

  bool PairController::addGuestLink(pair::PairLink* link, const pair::PairHost::LinkOptions& opts) {
    if (current) return current->addGuestLink(link, opts);
    refuse(link, this);
    return false;
  }

  void PairController::joinCode(const QString& offerCode, Done answered, Done joined) {
    if (!webrtcAvailable()) return answered(false, QStringLiteral("this build carries no WebRTC"));
    if (occupied()) return answered(false, QStringLiteral("already pairing — leave first"));
    dropInvites();
    dropAnswer();
    pendingAnswer = pair::signaling().answer(offerCode, h.localName ? h.localName() : QString(), ice(), this);
    auto secret = std::make_shared<QString>();
    connect(pendingAnswer, &pair::PairAnswer::answerReady, this,
            [this, secret, answered](const QString& code, const QString& s, const QString& hostName, const QString& v) {
              *secret = s;
              joiningHost = hostName;
              verification = v;
              emit changed();
              answered(true, code);
            });
    connect(pendingAnswer, &pair::PairAnswer::failed, this, [this, answered](const QString& why) {
      emit notice(tr("Couldn't join — %1").arg(why), QStringLiteral("fail"));
      answered(false, why);
    });
    connect(pendingAnswer, &pair::PairAnswer::linked, this, [this, secret, joined](pair::PairLink* link) {
      join(link, *secret, joined);
    });
  }

  void PairController::join(pair::PairLink* link, const QString& secret, Done done) {
    pair::PairSession* s = begin();
    if (!s) {
      refuse(link, this);
      return done(false, QStringLiteral("already pairing — leave first"));
    }
    s->join(link, secret, [this, done](bool ok, QString result) {
      emit changed();
      done(ok, result);
    });
    emit changed();
  }

  void PairController::leave(const QString& code) {
    leftHere = current;
    dropInvites();
    dropAnswer();
    if (current) current->leave(code);
  }

  void PairController::dropAnswer() {
    if (!pendingAnswer) return;
    pendingAnswer->disconnect(this);
    pendingAnswer->cancel();
    pendingAnswer->deleteLater();
  }

}  // namespace stencil::gui
