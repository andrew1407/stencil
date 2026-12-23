// The one main of a GUI area binary: QTEST_MAIN's application, the app's own kind (support/look/LookApplication.hpp), then every registered class in
// name order, or only the class named first (ctest runs one per process, as one binary each did);
// the arguments after it go to QtTest. `--suites` lists the classes.
#include "MainWindowSuite.gui.hpp"
#include "../src/support/look/LookApplication.hpp"

#include <QApplication>
#include <QtTest>
#include <algorithm>
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
  stencil::support::LookApplication app(argc, argv);
  app.setAttribute(Qt::AA_Use96Dpi, true);
  std::vector<stencil::guitest::GuiSuite> suites = stencil::guitest::guiSuites();
  std::sort(suites.begin(), suites.end(),
            [](const auto& a, const auto& b) { return std::strcmp(a.name, b.name) < 0; });
  if (argc > 1 && std::strcmp(argv[1], "--suites") == 0) {
    for (const auto& s : suites) std::printf("%s\n", s.name);
    return 0;
  }
  if (argc > 1 && argv[1][0] != '-') {
    for (const auto& s : suites)
      if (std::strcmp(s.name, argv[1]) == 0) {
        std::vector<char*> rest{argv[0]};
        rest.insert(rest.end(), argv + 2, argv + argc);
        const auto test = s.make();
        return QTest::qExec(test.get(), static_cast<int>(rest.size()), rest.data());
      }
    std::fprintf(stderr, "no GUI suite named %s here; --suites lists them\n", argv[1]);
    return 2;
  }
  int failed = 0;
  for (const auto& s : suites) {
    const auto test = s.make();
    failed += QTest::qExec(test.get(), argc, argv);
  }
  return failed ? 1 : 0;
}
