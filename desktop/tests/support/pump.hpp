#pragma once
// Run the event loop for a span, for suites that wait on a clock rather than a condition (QtTest's
// qWait without QtTest). Prefer pumping until a condition holds where one is clear.
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>

inline void pumpFor(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
}
