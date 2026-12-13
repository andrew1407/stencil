#pragma once
// Turning the event loop in suites without QtTest: for a span (qWait's twin), or until a condition
// holds within a budget. Prefer a condition where one is clear.
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QEventLoop>
#include <QThread>

#include <functional>

inline void pumpFor(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
}

namespace stencil::test {

  // How a wait turns the loop: the longest processEvents slice; a sleep between turns, for suites
  // whose peer runs on another thread (the pair's rtc and relay threads); and whether deleteLater()s
  // are delivered before the last read, so a closed link is gone when the suite looks.
  struct Pace {
    int sliceMs;
    int sleepMs;
    bool flushDeletes;
  };

  inline constexpr Pace PACE_10MS{10, 0, false};
  inline constexpr Pace PACE_20MS{20, 0, false};
  inline constexpr Pace PACE_5MS{5, 0, false};
  inline constexpr Pace PACE_5MS_SLEEP_1{5, 1, false};
  inline constexpr Pace PACE_THREADED{20, 2, false};
  inline constexpr Pace PACE_THREADED_FLUSH{20, 2, true};

  // Turns the loop until ready() holds or budgetMs pass; answers ready() as it stands at the end.
  inline bool pumpUntil(const std::function<bool()>& ready, int budgetMs, Pace pace) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < budgetMs) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, pace.sliceMs);
      if (pace.sleepMs > 0) QThread::msleep(static_cast<unsigned long>(pace.sleepMs));
    }
    if (pace.flushDeletes) QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return ready();
  }

  // A suite's wait with its default budget and pace stated once; called like the function, with
  // or without a budget of its own.
  struct Pump {
    int budgetMs;
    Pace pace;
    bool operator()(const std::function<bool()>& ready) const { return pumpUntil(ready, budgetMs, pace); }
    bool operator()(const std::function<bool()>& ready, int ms) const { return pumpUntil(ready, ms, pace); }
  };

}  // namespace stencil::test
