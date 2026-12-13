// The Pairing window's Other Stencil windows under usecases/docs/desktop/img: a second window of this
// machine listed on the Host page with its Viewer / Editor and Invite, as tests/app/pair/
// MainWindow.pairOtherWindows.gui.cpp finds one. Both windows are made here, after the window relay
// main.cpp installs is put in for them alone: the capture's own window has none, so it is never listed.
#include "../captureStrip.hpp"

#include "PairWindowsSection.hpp"
#include "pair/PairController.hpp"
#include "PairSignaling.hpp"
#include "WindowRelay.hpp"

#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest/QTest>

using namespace stencil::gui;
namespace pair = stencil::net::pair;

void MainWindowGuiTest::pairWindowsShot(const QSize& size, const ShotSet& shots) {
  if (!shots.has("pair-windows")) return;
  QTemporaryDir relayDir;
  const auto restore = qScopeGuard([before = pair::signaling().windows] { pair::signaling().windows = before; });
  pair::installWindowRelay(relayDir.path() + QStringLiteral("/pairWindows"));
  MainWindow host(nullptr, /*restoreLast=*/false), other(nullptr, /*restoreLast=*/false);
  host.resize(size);
  other.resize(size);
  host.show();
  other.show();
  if (!QTest::qWaitForWindowExposed(&other) || !host.pairing->windows || !other.pairing->windows) {
    std::printf("  pair-windows SKIPPED (no window relay)\n");
    return;
  }
  host.pairing->h.localName = [] { return QStringLiteral("Studio"); };
  useProject(host, "poster", "Shared poster", subject());
  useProject(other, "cat", "Cat sketch", subject());
  fit(host);

  bool done = false;
  QTimer::singleShot(0, [&] {
    QWidget* dlg = nullptr;
    waitUntil([&] { dlg = QApplication::activeModalWidget(); return dlg && dlg->isVisible(); }, 4000);
    auto* section = dlg ? dlg->findChild<PairWindowsSection*>() : nullptr;
    if (section && waitUntil([section] { return section->rows() > 0; }, 6000)) {
      QWidget* head = section->findChild<QWidget*>(QStringLiteral("pairWindowsHead"));
      if (head && !head->property("expanded").toBool()) QTest::mouseClick(head, Qt::LeftButton);
      pumpFor(800);
      saveOver(QStringLiteral("pair-windows"), &host, dlg);
    } else {
      std::printf("  pair-windows SKIPPED (no other window listed)\n");
    }
    done = true;
    if (auto* d = qobject_cast<QDialog*>(dlg)) d->reject(); else if (dlg) dlg->close();
  });
  QObject safety;
  QTimer::singleShot(12000, &safety, [] { if (QWidget* stuck = QApplication::activeModalWidget()) stuck->close(); });
  host.acts.pair->trigger();
  waitUntil([&] { return done; }, 13000);
  pumpFor(200);
}
