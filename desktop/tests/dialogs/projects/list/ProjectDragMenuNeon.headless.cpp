// The held row's ⋯ under Neon (dialogs/projects/list/ProjectDragMenuMotion.cpp, browser twin
// ui/projects/list/dragMenu.js): it arrives and leaves in the header controls' light, its slot sliding,
// never popping in or out.
#include "ProjectDragMenu.hpp"
#include "controlReveal.hpp"
#include "motionPrefs.hpp"
#include "revealNeon.hpp"

#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>   // the header's QPointer<QMenu> needs the type here
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

#include "../../../support/check.hpp"

using stencil::gui::ProjectDragMenu;

namespace {
  // Pumps until `done` holds or `ms` pass; whether it held.
  bool waitFor(const std::function<bool()>& done, int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
      if (done()) return true;
      QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    return done();
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  stencil::support::setMotionMode(stencil::support::MotionMode::NEON);
  QDialog dlg;
  dlg.resize(560, 420);
  auto* outer = new QVBoxLayout(&dlg);
  auto* header = new QWidget(&dlg);
  auto* row = new QHBoxLayout(header);
  auto* title = new QLabel(QStringLiteral("Projects"), header);
  auto* pill = new QPushButton(QStringLiteral("Close"), header);
  row->addWidget(title);
  row->addStretch(1);
  row->addWidget(pill);
  outer->addWidget(header);
  outer->addStretch(1);
  dlg.show();
  waitFor([] { return false; }, 50);

  ProjectDragMenu drag(title, pill, &dlg);
  QToolButton* more = drag.button();
  const auto light = [&dlg] {
    return dlg.findChild<QWidget*>(QString::fromLatin1(stencil::gui::REVEAL_NEON_OBJECT_NAME));
  };
  const int inMs = stencil::gui::CONTROL_REVEAL_IN_MS + 1500;
  const int outMs = stencil::gui::CONTROL_REVEAL_OUT_MS + 1500;

  std::printf("the ⋯ under Neon:\n");
  const int headerH = header->height();
  drag.begin(false);
  check(waitFor([&] { return light() != nullptr; }, inMs), "a held row brings it in the header controls' light");
  check(more->isVisible(), "…while its slot slides open");
  check(waitFor([&] { return !light() && more->graphicsEffect() == nullptr; }, inMs), "the light lands and lets it be");
  check(more->width() > 0, "…standing at its own width");
  check(header->height() == headerH, "…and the header keeps its height, so the list below never moves");

  drag.finish(dlg.mapToGlobal(QPoint(500, 380)));
  check(light() != nullptr || waitFor([&] { return light() != nullptr; }, 100), "the drag over, it leaves in that light");
  check(more->isVisible(), "…folding in place, not popping out");
  check(waitFor([&] { return !more->isVisible() && !light(); }, outMs), "and once folded it is gone");
  check(header->height() == headerH, "…the header the height it was");

  std::printf(failures ? "\nFAILED (%d)\n" : "\nOK\n", failures);
  return failures ? 1 : 0;
}
