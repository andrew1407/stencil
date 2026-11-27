#include "SessionLease.hpp"

#include <algorithm>
#include <climits>

namespace stencil::support {

  SessionLease::SessionLease(qint64 ttlMs, std::function<QDateTime()> clock, QObject* parent)
      : QObject(parent), ttlMs(ttlMs),
        clock(clock ? std::move(clock) : [] { return QDateTime::currentDateTime(); }) {
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this] {
      if (!until.isValid()) return;
      if (live()) arm();   // fired early: wait out the rest
      else emit lapsed();
    });
  }

  QDateTime SessionLease::start() {
    until = clock().addMSecs(ttlMs);
    arm();
    return until;
  }

  void SessionLease::stop() {
    until = QDateTime();
    timer.stop();
  }

  bool SessionLease::live() const { return until.isValid() && clock() < until; }

  void SessionLease::arm() {
    const qint64 left = std::max<qint64>(0, clock().msecsTo(until));
    timer.start(int(std::min<qint64>(left, INT_MAX)));
  }

}  // namespace stencil::support
