#include "PairFollow.hpp"
#include "fileStore.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSaveFile>
#include <QTimer>
#include <utility>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    QString prefPath() { return fileStore::stateDir() + QStringLiteral("/pairFollow.json"); }
    // The flag as last read or written, under the state dir it was read for: STENCIL_STATE_DIR is all
    // that moves that dir inside a process, so asking again opens no file.
    struct Kept {
      QString dir;
      bool on = true, known = false;
    };
    Kept& kept() {
      static Kept k;
      return k;
    }
    QString dirKey() { return qEnvironmentVariable("STENCIL_STATE_DIR"); }
  }  // namespace

  PairFollow::PairFollow(Hooks hooks, QObject* parent) : QObject(parent), h(std::move(hooks)), leadTimer(new QTimer(this)) {
    leadTimer->setSingleShot(true);
    // The next turn: a new image's project is filed just after the editor reports it.
    connect(leadTimer, &QTimer::timeout, this, [this] { leadNow(leadShares); });
  }

  bool PairFollow::readOn() {
    Kept& k = kept();
    const QString dir = dirKey();
    if (k.known && k.dir == dir) return k.on;
    QFile f(prefPath());
    const bool on = !f.open(QIODevice::ReadOnly) ||
                    QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("follow")).toBool(true);
    k = Kept{dir, on, true};
    return on;
  }

  void PairFollow::writeOn(bool on) {
    kept() = Kept{dirKey(), on, true};
    QSaveFile f(prefPath());
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(QJsonObject{{"follow", on}}).toJson(QJsonDocument::Compact));
    f.commit();
  }

  void PairFollow::setOn(bool on) {
    writeOn(on);
    lead();
  }

  void PairFollow::lead(bool share) {
    leadShares = share;
    leadTimer->start(0);
  }

  void PairFollow::leadNow(bool share) {
    pair::PairSession* s = h.session ? h.session() : nullptr;
    if (!s || s->getRole() != pair::PairSession::Role::HOST || !s->isActive()) return;
    if (!isOn()) return s->focus(std::nullopt);
    ++seq;
    const QString id = h.activeId ? h.activeId() : QString();
    if (!id.isEmpty() && share && s->store() && !s->store()->has(id) && h.share) h.share(id);
    const bool shared = !id.isEmpty() && s->store() && s->store()->has(id);
    s->focus(shared ? pair::PairFocus{id, h.projectName ? h.projectName(id) : QString()} : pair::PairFocus{});
  }

  void PairFollow::follow(const pair::PairFocus& f) {
    pair::PairSession* s = h.session ? h.session() : nullptr;
    if (!s || s->getRole() != pair::PairSession::Role::GUEST) return;
    // Parked while it joins, and while the one question stands: nothing opens under an open prompt.
    if (s->getStatus() != pair::PairSession::Status::JOINED || asking) {
      pending = f;
      return;
    }
    const int mine = ++seq;
    const QString address = s->getAddress();
    const QString linked = h.linkedTo ? h.linkedTo(address) : QString();
    // An empty editor on the host replaces nothing here, so it never spends the one question.
    if (f.projectId.isEmpty()) {
      if (!linked.isEmpty() && h.clear) h.clear();
      return;
    }
    const bool first = !std::exchange(asked, true);
    if (linked == f.projectId) return;
    if (first && linked.isEmpty() && h.hasWork && h.hasWork()) {
      const QString host = s->getPeerName();
      asking = true;
      const QPointer<PairFollow> self(this);
      const bool yes = !h.confirm || h.confirm(host.isEmpty() ? tr("The host") : host, f.name.isEmpty() ? tr("a project") : f.name);
      if (!self || mine != seq) return;   // the window, or the pairing, ended under the question
      asking = false;
      const std::optional<pair::PairFocus> later = std::exchange(pending, std::nullopt);
      if (!yes) return;
      if (later) return follow(*later);   // the host moved on meanwhile: the yes opens where it is now
    }
    if (h.open) h.open(address, f.projectId, f.name);
  }

  void PairFollow::joined() {
    const std::optional<pair::PairFocus> f = std::exchange(pending, std::nullopt);
    if (f) follow(*f);
  }

  void PairFollow::reset() {
    leadTimer->stop();
    pending.reset();
    asked = false;
    asking = false;
    ++seq;
  }

}  // namespace stencil::gui
