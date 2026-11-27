// PairController's WebRTC invites (contracts/pair §8 Invites): several open at once by id, never more
// open invites, links awaiting their hello and guests together than caps.maxGuests, each spent once its answer decodes, and
// withdrawn when unanswered for inviteTtlMs. Browser twin: browser/js/net/pair/controller.js invite().
#include "PairConfig.hpp"
#include "PairController.hpp"
#include "TurnLogin.hpp"

#include <QTimer>
#include <algorithm>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  pair::IceServers PairController::ice() const { return pair::IceServers{stun, TurnLogin::instance().login()}; }

  int PairController::guestCap() { return std::max(1, pair::config().caps.maxGuests); }

  bool PairController::full() const {
    const bool hosting = current && current->getRole() == pair::PairSession::Role::HOST && isActive();
    const int guests = hosting ? current->guestLinks() : 0;   // a link awaiting its hello holds one (§8)
    return int(invites.size()) + guests >= guestCap();
  }

  void PairController::invite(Made done) {
    if (!webrtcAvailable()) return done(false, 0, QStringLiteral("this build carries no WebRTC"));
    if (current && current->getRole() == pair::PairSession::Role::HOST && isActive()) return makeInvite(done);
    if (occupied() && current->getRole() == pair::PairSession::Role::HOST) return inviteOnceHosting(done);
    host({}, [this, done](bool ok, QString result) { ok ? makeInvite(done) : done(false, 0, result); });
  }

  void PairController::inviteOnceHosting(Made done) {
    auto* wait = new QObject(this);
    connect(this, &PairController::changed, wait, [this, wait, s = QPointer<pair::PairSession>(current), done] {
      if (s && s == current && s->getStatus() == pair::PairSession::Status::IDLE) return;
      disconnect(this, nullptr, wait, nullptr);
      wait->deleteLater();
      if (s && s == current && isActive()) return makeInvite(done);
      done(false, 0, s && !s->getEndCode().isEmpty() ? s->getEndCode() : QStringLiteral("the pairing has ended"));
    });
  }

  void PairController::makeInvite(Made done) {
    if (full())
      return done(false, 0, tr("At most %1 guests at once — cancel an invite, or wait for a guest to leave").arg(guestCap()));
    const int id = ++lastInviteId;
    pair::PairInvite* inv = pair::signaling().invite(h.localName ? h.localName() : QString(), ice(), this);
    invites.insert(id, Invite{inv});
    // Parented to the offer, so the clock goes wherever the offer goes.
    auto* ttl = new QTimer(inv);
    ttl->setObjectName(QStringLiteral("inviteTtl"));
    ttl->setSingleShot(true);
    connect(ttl, &QTimer::timeout, this, [this, id] {
      withdraw(id);
      emit changed();
    });
    ttl->start(std::max(1, inviteTtlMs));
    connect(inv, &pair::PairInvite::codeReady, this, [this, inv, id, done](const QString& code) {
      QObject::disconnect(inv, &pair::PairInvite::failed, this, nullptr);
      QObject::disconnect(inv, &pair::PairInvite::codeReady, this, nullptr);
      watchOffer(id, inv);
      emit changed();
      done(true, id, code);
    });
    connect(inv, &pair::PairInvite::failed, this, [this, id, done](const QString& why) {
      withdraw(id);
      emit changed();
      done(false, id, why);
    });
  }

  // An offer that dies before its answer gives its place back and says so, rather than waiting on a dead card.
  void PairController::watchOffer(int inviteId, pair::PairInvite* inv) {
    connect(inv, &pair::PairInvite::failed, this, [this, inviteId](const QString& why) {
      withdraw(inviteId);
      emit changed();
      emit notice(tr("An invite closed — %1").arg(why), QStringLiteral("fail"));
    });
  }

  void PairController::letIn(int inviteId, const QString& answerCode, Done done) {
    pair::PairInvite* inv = invites.value(inviteId).offer;
    if (!inv) return done(false, tr("That invite is gone — make a new one"));
    inv->disconnect(this);
    connect(inv, &pair::PairInvite::answered, this, [this, inv, inviteId] {
      invites[inviteId].spent = true;
      if (auto* ttl = inv->findChild<QTimer*>(QStringLiteral("inviteTtl"))) ttl->stop();
    });
    // An answer that does not decode leaves the offer open and watched as before; any later failure spends it.
    connect(inv, &pair::PairInvite::failed, this, [this, inv, inviteId, done](const QString& why) {
      inv->disconnect(this);
      if (!invites.value(inviteId).spent) {
        watchOffer(inviteId, inv);
        return done(false, why);
      }
      withdraw(inviteId);
      emit changed();
      done(false, why);
    });
    connect(inv, &pair::PairInvite::accepted, this,
            [this, inv, inviteId, done](pair::PairLink* link, const QString& peerName, const QString& code) {
              pair::PairHost::LinkOptions opts;
              opts.secret = inv->secret();
              opts.verification = code;
              opts.access = [a = invites.value(inviteId).access] { return *a; };
              invites.remove(inviteId);
              inv->disconnect(this);
              const bool ok = addGuestLink(link, opts);
              inv->deleteLater();
              emit changed();
              done(ok, ok ? peerName : QStringLiteral("the pairing has ended"));
            });
    inv->accept(answerCode);
  }

  void PairController::setInviteAccess(int inviteId, const QString& access) {
    if (invites.contains(inviteId) && pair::isAccess(access)) *invites[inviteId].access = access;
  }

  QString PairController::guestAccess(int id) const {
    if (current)
      for (const pair::PairHost::GuestView& g : current->peers())
        if (g.id == id) return g.access;
    return QString();
  }

  bool PairController::setGuestAccess(int guestId, const QString& access) {
    const bool ok = current && current->setGuestAccess(guestId, access);
    if (ok) emit changed();
    return ok;
  }

  void PairController::cancelInvite(int inviteId) {
    withdraw(inviteId);
    emit changed();
  }

  // The offer cancelled and gone, its place free.
  void PairController::withdraw(int inviteId) {
    pair::PairInvite* inv = invites.take(inviteId).offer;
    if (!inv) return;
    inv->disconnect(this);
    inv->cancel();
    inv->deleteLater();
  }

  void PairController::dropInvites() {
    for (const int id : invites.keys()) withdraw(id);
  }

}  // namespace stencil::gui
