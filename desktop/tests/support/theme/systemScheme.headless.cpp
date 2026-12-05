// The late system-scheme answer's listeners (support/theme/theme.hpp SchemeListeners): each runs on
// a notify, and one whose window is gone is dropped, not kept for the session.
#include "theme.hpp"
#include <QApplication>
#include <QWidget>
#include <cstdio>

#include "../check.hpp"

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  stencil::gui::SchemeListeners listeners;
  int kept = 0, gone = 0;
  QWidget stays;
  auto* leaves = new QWidget;
  listeners.listen(&stays, [&] { ++kept; });
  listeners.listen(leaves, [&] { ++gone; });
  listeners.notify();
  check(kept == 1 && gone == 1, "a notify runs every listener");
  delete leaves;
  listeners.notify();
  check(kept == 2 && gone == 1, "…never one whose context is gone");
  check(listeners.size() == 1, "…which leaves the list instead of piling up");
  for (int i = 0; i < 50; ++i) {
    QWidget w;
    listeners.listen(&w, [] {});
  }
  listeners.listen(&stays, [] {});
  check(listeners.size() == 2, "windows that came and went leave no listener behind");

  std::printf("%s (%d failure(s))\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
