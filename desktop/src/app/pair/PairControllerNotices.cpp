// The pairing's toasts: this side's joins, access changes and ends, and a host's guests coming,
// changing, going and removing a shared file (sayStatus, sayPeer, sayRemoved).
// Browser twin: ui/pair/peers.js wireNotices.
#include "PairController.hpp"
#include "PairDialog.hpp"

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    QString roleOf(const QString& access) {
      return access == QLatin1String("view") ? PairController::tr("a viewer") : PairController::tr("an editor");
    }
    // A guest's own access, said with what a viewer cannot do.
    QString roleLine(const QString& access) {
      return access == QLatin1String("view") ? PairController::tr("a viewer — its projects are read-only here") : roleOf(access);
    }
    QString why(const QString& code) {
      if (code == QLatin1String("leaving")) return PairController::tr("the other side left");
      const QString r = PairDialog::endReason(code);
      return !r.isEmpty() ? r : code.isEmpty() ? PairDialog::endReason(QStringLiteral("linkLost")) : code;
    }
    // A file kind a guest may delete (§6): `video`, `chat` (the saved assistant chat) or `variant1`–`variant8`.
    QString fileWords(const QString& kind) {
      if (kind == QLatin1String("video")) return PairController::tr("the video");
      if (kind == QLatin1String("chat")) return PairController::tr("the saved chat");
      if (kind.startsWith(QLatin1String("variant"))) return PairController::tr("variant %1").arg(kind.mid(7));
      return kind;
    }
  }  // namespace

  // Browser twin: ui/pair/peers.js wireNotices.
  void PairController::sayStatus() {
    const State now = state();
    const State prev = std::exchange(said, now);
    const QString host = !now.peerName.isEmpty() ? now.peerName : !joiningHost.isEmpty() ? joiningHost : tr("the host");
    const bool joined = now.status == QLatin1String("joined");
    if (joined && prev.status != QLatin1String("joined")) emit notice(tr("Joined %1 as %2").arg(host, roleLine(now.access)), QStringLiteral("ok"));
    else if (joined && now.access != prev.access) emit notice(tr("%1 made you %2").arg(host, roleLine(now.access)), now.access == QLatin1String("view") ? QStringLiteral("info") : QStringLiteral("ok"));
    if (now.status != QLatin1String("ended") || prev.status == QLatin1String("ended")) return;
    joiningHost.clear();
    if (current && current == leftHere) return;
    if (now.role == QLatin1String("host")) emit notice(tr("Hosting ended — %1").arg(why(now.endCode)), QStringLiteral("fail"));
    else if (prev.status == QLatin1String("joined") && now.endCode == QLatin1String("leaving"))
      emit notice(tr("%1 ended the pairing session — its shared projects were closed here").arg(host), QStringLiteral("info"));
    else if (prev.status == QLatin1String("joined"))
      emit notice(tr("Disconnected from %1 — %2").arg(host, why(now.endCode)), QStringLiteral("fail"));
    else emit notice(tr("Couldn't join %1 — %2").arg(host, why(now.endCode)), QStringLiteral("fail"));
  }

  void PairController::sayPeer(const QString& type, const pair::PairHost::GuestView& g, const QString& code) {
    const QString name = g.name.isEmpty() ? tr("A guest") : g.name;
    if (type == QLatin1String("joined"))
      emit notice(g.verification.isEmpty() ? tr("%1 joined as %2").arg(name, roleOf(g.access))
                                           : tr("%1 joined as %2 — code %3").arg(name, roleOf(g.access), g.verification), QStringLiteral("ok"));
    else if (type == QLatin1String("access")) emit notice(tr("%1 is now %2").arg(name, roleOf(g.access)), QStringLiteral("ok"));
    else if (type == QLatin1String("left"))
      emit notice(code == QLatin1String("removed") ? tr("Removed %1").arg(name) : code == QLatin1String("leaving") ? tr("%1 left").arg(name)
                  : tr("%1 dropped out — %2").arg(name, why(code)), QStringLiteral("info"));
  }

  void PairController::sayRemoved(const pair::PairHost::GuestView& g, const QString&, const QString& kind, const QString& project) {
    const QString name = g.name.isEmpty() ? tr("A guest") : g.name;
    emit notice(tr("%1 removed %2 of “%3”").arg(name, fileWords(kind), project.isEmpty() ? tr("a shared project") : project),
                QStringLiteral("info"));
  }

}  // namespace stencil::gui
