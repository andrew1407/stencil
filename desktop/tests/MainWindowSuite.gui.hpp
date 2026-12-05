#pragma once
// The GUI areas' suite registry: each MainWindow.<x>.gui.cpp registers its QtTest class with
// STENCIL_GUI_SUITE in place of QTEST_MAIN, so one binary per area holds every class there and
// MainWindowSuite.gui.cpp runs them all, or the one ctest names.
#include <QObject>
#include <functional>
#include <memory>
#include <vector>

namespace stencil::guitest {
  struct GuiSuite {
    const char* name;
    std::function<std::unique_ptr<QObject>()> make;
  };

  inline std::vector<GuiSuite>& guiSuites() {
    static std::vector<GuiSuite> all;
    return all;
  }

  inline bool registerGuiSuite(const char* name, std::function<std::unique_ptr<QObject>()> make) {
    guiSuites().push_back({name, std::move(make)});
    return true;
  }
}  // namespace stencil::guitest

// Made only once the QApplication stands, as QTEST_MAIN makes its class. Class is expanded first:
// gui.cmake defines MainWindowGuiTest per file, so each suite registers under its own name.
#define STENCIL_GUI_SUITE(Class) STENCIL_GUI_SUITE_NAMED(Class)
#define STENCIL_GUI_SUITE_NAMED(Class)                                             \
  static const bool stencilGuiSuite##Class = ::stencil::guitest::registerGuiSuite( \
      #Class, [] { return std::unique_ptr<QObject>(new Class); });
