// The Pairing window's motion where it has nothing to move, with motion ON and fake hooks: a section whose
// page is not on show takes its state at once, the window never slid for it, and a popover's Disconnect
// forms out of a cloud inside its own window, not over the editor that window stands in.
#include "DisintegrateOverlay.hpp"
#include "FoldSection.hpp"
#include "motionPrefs.hpp"
#include "pairFakes.hpp"

#include <QApplication>
#include <QPushButton>
#include <QTabWidget>

#include "../../support/check.hpp"

using namespace stencil::gui;
using namespace pairfakes;

int main(int argc, char** argv) {
  qunsetenv("STENCIL_NO_ANIM");   // what plays is the subject here
  QApplication app(argc, argv);
  if (!stencil::support::isDustAllowed()) {
    std::printf("SKIPPED: no dust in this motion mode\n");
    return 0;
  }
  const auto pumpFor = [](int ms) { pumpUntil([] { return false; }, ms); };

  PairDialog::State hosting{QStringLiteral("host"), QStringLiteral("hosting"), {}, {}, {}, true, false};
  PairDialog::Hooks h;
  h.state = [&hosting] { return hosting; };
  PairDialog dlg(h, {});
  dlg.show();
  pumpFor(300);
  auto* tabs = find<QTabWidget>(&dlg, "pairTabs");
  tabs->setCurrentIndex(2);
  pumpFor(900);   // the tab's own height ease has landed
  hosting.peers = {{QStringLiteral("Ann"), QStringLiteral("123456"), 3, QStringLiteral("view")}};
  dlg.refresh();
  check(tabs->currentIndex() == 2 && !FoldSection::sliding(&dlg),
        "a guest arriving while Advanced is on show slides no window: Connected guests is on a hidden page");
  check(!find<QWidget>(&dlg, "pairGuestHead")->parentWidget()->isHidden(), "…and the section is there when Host is next shown");

  PairDialog::State idle{{}, QStringLiteral("idle"), {}, {}, {}, true, false};
  PairDialog::Hooks ph;
  ph.state = [&idle] { return idle; };
  QWidget editor;
  editor.resize(900, 760);
  auto* pop = new PairDialog(ph, {}, &editor);
  pop->setWindowFlags(Qt::Widget);   // a plain child, as a popover's window is (PopoverControllerExec.cpp)
  pop->move(40, 40);
  editor.show();
  pop->show();
  pumpFor(300);
  idle.role = QStringLiteral("host");
  idle.status = QStringLiteral("hosting");
  pop->refresh();
  const QString cloud = QString::fromLatin1(DisintegrateOverlay::OBJECT_NAME);
  check(!find<QPushButton>(pop, "pairDisconnect")->isHidden() && !pop->findChildren<QWidget*>(cloud, Qt::FindDirectChildrenOnly).isEmpty(),
        "a popover's Disconnect forms out of a cloud inside its own window");
  check(editor.findChildren<QWidget*>(cloud, Qt::FindDirectChildrenOnly).isEmpty(), "…never over the editor it stands in");
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
