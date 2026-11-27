// The two editors over the pairing: an edit on either side reaches the other by the tunnel's
// event feed (well inside the poll's live-feed slowdown), and two edits at once meet in the
// responder's version guard, the loser's 409 merging both.
#include "pairSessionParts.hpp"

namespace pairsession {

  void editsCrossTheLink(Pairing& p) {
    QElapsedTimer t;
    t.start();
    p.host->edit(QStringLiteral("h1"));
    check(pumpUntil([&p] { return p.guest->has(QStringLiteral("h1")); }, 3000),
          "a host edit reaches the guest's canvas");
    check(t.elapsed() < stencil::gui::RemoteSyncController::POLL_MS, "it rides the event feed, not the poll");
    check(p.guest->reloads >= 1, "the guest reloads off the host's event");
    check(p.written.toObject().value("lines").toArray().size() == 1, "the accepted write reaches the host's backing");
    p.guest->edit(QStringLiteral("g1"));
    check(pumpUntil([&p] { return p.host->has(QStringLiteral("g1")); }, 3000), "a guest edit reaches the host's canvas");
    check(p.host->session.version() == p.guest->session.version(), "both editors hold the same version");
  }

  void concurrentEditsMerge(Pairing& p) {
    const int conflicts = p.host->conflicts + p.guest->conflicts;
    p.host->lines.append(line(QStringLiteral("h2")));
    p.guest->lines.append(line(QStringLiteral("g2")));
    p.host->sync->scheduleRemotePush();
    p.guest->sync->scheduleRemotePush();
    const auto converged = [&p] {
      return !p.host->pushing && !p.guest->pushing && p.host->has(QStringLiteral("g2")) &&
             p.guest->has(QStringLiteral("h2")) && p.host->session.version() == p.guest->session.version() &&
             p.host->lines.size() == p.guest->lines.size();
    };
    check(pumpUntil(converged, 6000), "two edits at once converge on both editors");
    check(p.host->conflicts + p.guest->conflicts > conflicts, "the second writer met a 409 and merged");
    for (const char* tag : {"h1", "g1", "h2", "g2"})
      check(p.host->has(QLatin1String(tag)) && p.guest->has(QLatin1String(tag)),
            qPrintable(QStringLiteral("no stroke is lost: %1").arg(QLatin1String(tag))));
  }

}  // namespace pairsession
