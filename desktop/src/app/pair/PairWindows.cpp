// PairWindows: a host's invites to the other windows of this machine and a guest's one question about an
// invite from one. An invite is an ordinary controller invite whose two codes cross the relay instead of
// a person. Browser twins: browser/js/net/pair/rtc/tabInvites.js and ui/pair/modal.js onTabOffer.
#include "PairWindows.hpp"
#include "PairConfig.hpp"
#include "PairController.hpp"
#include "WindowRelay.hpp"
#include "modalChrome.hpp"

#include <QDialog>
#include <QHash>
#include <QTimer>
#include <QWidget>
#include <optional>

namespace stencil::gui {

  namespace pair = stencil::net::pair;
  using Failure = pair::WindowRelay::Failure;

  namespace {
    const QString PROMPT_NAME = QStringLiteral("stencilConfirmModal");   // the object name every confirm question carries
  }  // namespace

  PairWindows::PairWindows(PairController* c, pair::WindowRelay* relay, QWidget* window, std::function<QString()> name)
      : QObject(c), c(c), relay(relay), window(window), name(std::move(name)) {
    relay->setParent(this);
    relay->name = [this] { return this->name ? this->name() : QString(); };
    // A window already pairing, or asking about an invite, is not one to invite.
    relay->busy = [this] { return asking || joining || (this->c && this->c->occupied()); };
    connect(relay, &pair::WindowRelay::offered, this, &PairWindows::offered);
    connect(relay, &pair::WindowRelay::withdrawn, this, &PairWindows::heardWithdrawn);
    connect(c, &PairController::changed, this, &PairWindows::followInvites);
  }

  void PairWindows::attach(PairController* c, QWidget* window, std::function<QString()> name) {
    if (c && pair::signaling().windows) c->windows = new PairWindows(c, pair::signaling().windows(nullptr), window, std::move(name));
  }

  QString PairWindows::label(const QString& name) {
    return name.isEmpty() ? tr("Window with no project") : tr("Window · %1").arg(name);
  }

  QList<PairWindowsSection::Window> PairWindows::labelled(const QList<QPair<QString, QString>>& idAndName) {
    QHash<QString, int> total, seen;
    for (const auto& w : idAndName) ++total[w.second];
    QList<PairWindowsSection::Window> out;
    for (const auto& w : idAndName) {
      const int n = ++seen[w.second];
      out << PairWindowsSection::Window{w.first, total.value(w.second) > 1 ? QStringLiteral("%1 (%2)").arg(label(w.second)).arg(n)
                                                                           : label(w.second)};
    }
    return out;
  }

  PairWindowsSection::Hooks PairWindows::sectionHooks() {
    PairWindowsSection::Hooks k;
    QPointer<PairWindows> self(this);
    k.discover = [self](std::function<void(const QList<PairWindowsSection::Window>&)> done) {
      if (!self) return done({});
      self->relay->discover([done = std::move(done)](const QList<pair::WindowRelay::Window>& found) {
        QList<QPair<QString, QString>> named;
        for (const pair::WindowRelay::Window& w : found) named << qMakePair(w.id, w.name);
        done(labelled(named));
      });
    };
    k.invite = [self](const QString& id, const QString& access, PairWindowsSection::Done done) {
      if (self) self->open(id, access, std::move(done));
      else done(false, tr("the pairing has ended"), false);
    };
    k.cancel = [self](const QString& id) { if (self) self->cancel(id); };
    k.setAccess = [self](const QString& id, const QString& access) { if (self) self->setAccess(id, access); };
    return k;
  }

  void PairWindows::open(const QString& windowId, const QString& access, PairWindowsSection::Done done) {
    if (!c) return done(false, tr("the pairing has ended"), false);
    if (c->occupied() && c->session()->getRole() == pair::PairSession::Role::GUEST) return done(false, tr("Only the host invites"), false);
    if (pending.contains(windowId)) cancel(windowId);
    const int seq = ++lastSeq;
    pending.insert(windowId, Pending{seq, 0, access, std::move(done)});
    QPointer<PairWindows> self(this);
    c->invite([self, windowId, seq](bool ok, int inviteId, QString codeOrWhy) {
      if (!self) return;
      const auto it = self->pending.constFind(windowId);
      const bool isLive = it != self->pending.constEnd() && it->seq == seq;
      if (ok && !isLive && self->c) self->c->cancelInvite(inviteId);
      if (!ok || !isLive) return self->settle(windowId, seq, false, codeOrWhy, false);
      Pending& held = self->pending[windowId];
      held.inviteId = inviteId;
      self->c->setInviteAccess(inviteId, held.access);
      const auto answered = [self, windowId, seq, inviteId](const QString& answer, std::optional<Failure> failure) {
        if (!self) return;
        if (failure || !self->c) {
          const Failure why = failure.value_or(Failure::GONE);
          self->settle(windowId, seq, false, pair::WindowRelay::reason(why), why == Failure::CANCELLED);
          if (self && self->c) self->c->cancelInvite(inviteId);
          return;
        }
        self->pending[windowId].isLettingIn = true;
        self->c->letIn(inviteId, answer, [self, windowId, seq](bool ok, QString result) {
          if (!self) return;
          self->relay->finish(windowId);
          self->settle(windowId, seq, ok, result, false);
        });
      };
      self->relay->invite(windowId, codeOrWhy, self->name ? self->name() : QString(), answered, pair::config().timing.helloTimeoutMs);
    });
  }

  // Taken back at any point: while the offer gathers, while the answer is awaited, or while it connects.
  void PairWindows::cancel(const QString& windowId) { drop(windowId, tr("the invite was withdrawn"), true); }

  // Off the list before anything below can call back here: a cancelled invite says the controller changed.
  void PairWindows::drop(const QString& windowId, const QString& why, bool withdrawn) {
    if (!pending.contains(windowId)) return;
    const Pending p = pending.take(windowId);
    relay->withdraw(windowId);
    if (p.inviteId && c) c->cancelInvite(p.inviteId);
    if (p.done) p.done(false, why, withdrawn);
  }

  void PairWindows::followInvites() {
    if (!c) return;
    QStringList closed;
    for (auto it = pending.cbegin(); it != pending.cend(); ++it)
      if (it->inviteId && !it->isLettingIn && !c->inviteOpen(it->inviteId)) closed << it.key();
    for (const QString& id : closed) drop(id, tr("the invite closed"), false);
  }

  void PairWindows::setAccess(const QString& windowId, const QString& access) {
    if (!pending.contains(windowId) || !pair::isAccess(access)) return;
    pending[windowId].access = access;
    if (const int id = pending.value(windowId).inviteId; id && c) c->setInviteAccess(id, access);
  }

  void PairWindows::settle(const QString& windowId, int seq, bool ok, const QString& why, bool withdrawn) {
    if (!pending.contains(windowId) || pending.value(windowId).seq != seq) return;
    const PairWindowsSection::Done done = pending.take(windowId).done;
    if (done) done(ok, why, withdrawn);
  }

  // One pairing at a time, and one question: a window busy with either says so without asking.
  void PairWindows::offered(int offerId, const QString& hostName, const QString& code) {
    if (!c || c->occupied() || asking || joining) return relay->decline(offerId, true);
    asking = offerId;
    wasWithdrawn = false;
    QTimer::singleShot(0, this, [this, offerId, hostName, code] { ask(offerId, hostName, code); });
  }

  // Only the question asked here closes: whatever the window already had open stays.
  void PairWindows::heardWithdrawn(int offerId) {
    if (offerId == joining) {
      joining = 0;
      if (c) c->leave();
      if (c) emit c->notice(tr("The other window withdrew its invite"), QStringLiteral("info"));
      return;
    }
    if (offerId != asking) return;
    wasWithdrawn = true;
    if (question) question->reject();
  }

  void PairWindows::ask(int offerId, const QString& hostName, const QString& code) {
    ConfirmSpec spec;
    spec.title = tr("Pairing invite");
    spec.titleIcon = QStringLiteral("peers");
    spec.message = tr("“%1” invites this window to co-edit. Join?").arg(label(hostName));
    spec.confirmLabel = tr("Join");
    spec.confirmIcon = QStringLiteral("peers");
    spec.cancelLabel = tr("Decline");
    // The question is the one prompt its own loop's first turn finds that was not open before: a
    // prompt nested over it later is another flow's, and stays when the invite is withdrawn.
    const QList<QDialog*> before = window ? window->findChildren<QDialog*>(PROMPT_NAME) : QList<QDialog*>();
    QPointer<PairWindows> self(this);
    QTimer::singleShot(0, this, [this, before] {
      if (!window || !asking) return;
      for (QDialog* d : window->findChildren<QDialog*>(PROMPT_NAME))
        if (!before.contains(d)) {
          question = d;
          return;
        }
    });
    const bool isJoining = window && !wasWithdrawn && confirmModal(window, spec);
    if (!self) return;
    asking = 0;
    question = nullptr;
    if (wasWithdrawn) {
      if (c) emit c->notice(tr("“%1” withdrew its invite").arg(label(hostName)), QStringLiteral("info"));
      return;
    }
    if (!isJoining || !c) return relay->decline(offerId);
    if (c->occupied()) return relay->decline(offerId, true);
    join(offerId, code);
  }

  // The answer goes back over the offer's connection, which stays until the join ends: a withdraw on it ends the join.
  void PairWindows::join(int offerId, const QString& code) {
    joining = offerId;
    QPointer<PairWindows> self(this);
    const auto over = [self, offerId] {
      if (!self || self->joining != offerId) return;
      self->joining = 0;
      self->relay->close(offerId);
    };
    c->joinCode(code, [self, offerId](bool ok, QString result) {
      if (!self || self->joining != offerId) return;
      if (ok) return self->relay->answer(offerId, result);
      self->joining = 0;
      self->relay->decline(offerId, self->c && self->c->occupied());
    }, [over](bool, QString) { over(); });
  }

}  // namespace stencil::gui
