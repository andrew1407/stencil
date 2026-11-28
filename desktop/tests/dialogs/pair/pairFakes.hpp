#pragma once
// The pairing window suites' ground: a loopback signaling seam whose invite N carries the
// verification code N×111111 and whose answer code is the invite's plus "/ANSWER" (or "/ANSWER-DROP",
// which decodes and then loses its connection), the windows' hooks over a real PairController, and
// the helpers that find what they show.
#include "PairController.hpp"
#include "PairDialog.hpp"
#include "pairWindowState.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHash>
#include <QLabel>
#include <QPushButton>
#include <QThread>
#include <QTimer>
#include <functional>

namespace pairfakes {

  namespace pair = stencil::net::pair;
  using stencil::gui::PairController;
  using stencil::gui::PairDialog;

  inline bool pumpUntil(const std::function<bool()>& ready, int ms = 4000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      QThread::msleep(2);
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return ready();
  }

  // One loopback pair per invite: the code names it, the answer code hands the guest its end.
  struct Pending {
    pair::LoopbackLink* host = nullptr;
    pair::LoopbackLink* guest = nullptr;
    QString secret;
    QString verification;
  };
  inline QHash<QString, Pending> pending;
  inline QHash<QString, pair::PairAnswer*> answers;

  class FakeInvite : public pair::PairInvite {
   public:
    explicit FakeInvite(QObject* parent) : pair::PairInvite(parent) {
      const int n = int(pending.size()) + 1;
      mine = QStringLiteral("FAKE-OFFER:%1").arg(n);
      const auto [h, g] = pair::loopbackPair(nullptr);
      pending.insert(mine, {h, g, QStringLiteral("fake-secret"), QString::number(n * 111111).right(6)});
      QTimer::singleShot(0, this, [this] { emit codeReady(mine); });
    }
    void accept(const QString& answer) override {
      if (answer == mine + QStringLiteral("/ANSWER-DROP")) {
        emit answered();
        QTimer::singleShot(0, this, [this] { emit failed(QStringLiteral("the link dropped")); });
        return;
      }
      if (answer != mine + QStringLiteral("/ANSWER")) return emit failed(QStringLiteral("invalid pairing code (prefix)"));
      emit answered();
      emit accepted(pending.value(mine).host, QStringLiteral("Guest"), pending.value(mine).verification);
      // The app's context, not the invite's: the controller drops a spent invite, timer and all.
      QTimer::singleShot(0, QCoreApplication::instance(), [code = mine] {
        if (pair::PairAnswer* a = answers.value(code)) emit a->linked(pending.value(code).guest);
      });
    }
    void cancel() override { ++cancels; }
    QString secret() const override { return pending.value(mine).secret; }
    static inline int cancels = 0;   // offers withdrawn, every invite together

   private:
    QString mine;
  };

  class FakeAnswer : public pair::PairAnswer {
   public:
    FakeAnswer(const QString& code, QObject* parent) : pair::PairAnswer(parent) {
      answers.insert(code, this);
      QTimer::singleShot(0, this, [this, code] {
        if (!pending.contains(code)) return emit failed(QStringLiteral("invalid pairing code (prefix)"));
        emit answerReady(code + QStringLiteral("/ANSWER"), pending.value(code).secret, QStringLiteral("Host"),
                         pending.value(code).verification);
      });
    }
    void cancel() override {}
  };

  inline void installFakeSignaling() {
    pair::signaling().invite = [](const QString&, const pair::IceServers&, QObject* p) -> pair::PairInvite* { return new FakeInvite(p); };
    pair::signaling().answer = [](const QString& code, const QString&, const pair::IceServers&, QObject* p) -> pair::PairAnswer* {
      return new FakeAnswer(code, p);
    };
  }

  inline PairDialog::Hooks hooksFor(PairController* c) {
    return PairDialog::Hooks{
        [c] { return stencil::gui::pairWindowState(*c); },
        [c](const QStringList& ids, PairDialog::Done d) { c->host(ids, std::move(d)); },
        [c](PairDialog::Made d) { c->invite(std::move(d)); },
        [c](int id, const QString& code, PairDialog::Done d) { c->letIn(id, code, std::move(d)); },
        [c](int id) { c->cancelInvite(id); },
        [c](int id) { return c->inviteOpen(id); },
        [c](const QString& code, PairDialog::Done a, PairDialog::Done j) { c->joinCode(code, std::move(a), std::move(j)); },
        [c] { c->leave(); },
        stencil::gui::pairAdvancedHooks(c),
        [c](bool on) { c->setFollowing(on); },
        [c](bool on) { c->setChatShare(on); },
        [c](int id) { c->removeGuest(id); },
        [c](int id, const QString& access) { c->setGuestAccess(id, access); },
        [c](int id, const QString& access) { c->setInviteAccess(id, access); },
        [c](const QString& id, bool on) { if (on) c->share(id); else c->unshare(id); },
    };
  }

  template <typename T>
  T* find(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

  // The open invite cards, in the order they were made.
  inline QList<QWidget*> cardsOf(QWidget* dlg) {
    QList<QWidget*> open;
    for (QWidget* c : dlg->findChildren<QWidget*>(QStringLiteral("pairInviteCard")))
      if (!c->isHidden() && !c->parentWidget()->isHidden()) open << c;   // the card, then its slot
    return open;
  }

  // The band's guest rows, "name · code" each, in the order they arrived.
  inline QStringList peerRowsOf(QWidget* dlg) {
    QStringList rows;
    for (QWidget* r : dlg->findChildren<QWidget*>(QStringLiteral("pairPeerRow"))) {
      if (r->isHidden()) continue;
      const auto* code = r->findChild<QLabel*>(QStringLiteral("pairPeerCode"));
      const QString name = r->findChild<QLabel*>(QStringLiteral("pairPeerName"))->property(PairDialog::FULL_TEXT_PROPERTY).toString();
      rows << (code ? name + QStringLiteral(" · ") + code->text() : name);
    }
    return rows;
  }

  // A card's button by object name, when the card shows it.
  inline QPushButton* shown(QWidget* card, const char* name) {
    auto* b = card->findChild<QPushButton*>(QLatin1String(name));
    return b && !b->isHidden() ? b : nullptr;
  }

}  // namespace pairfakes
