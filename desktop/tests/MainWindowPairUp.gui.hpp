#pragma once
// MainWindowGuiTest::pairOver, the pairing every pair suite starts from, as its PairPlan says. It reaches the windows'
// parts, which only the suite's class may (MainWindow befriends ::MainWindowGuiTest, the macro each suite's file is
// built under), so the class declares it, `static bool pairOver(MainWindow&, MainWindow&, const PairPlan&, QString* =
// nullptr);`, and the file includes this after its class. `sharedId`, when given, gets the host's project id.
#include "MainWindowPair.gui.hpp"
#include "app/remote/coEditGui.hpp"
#include "../src/app/pair/PairFollow.hpp"

inline bool MainWindowGuiTest::pairOver(MainWindow& host, MainWindow& guest, const stencil::guitest::PairPlan& plan, QString* sharedId) {
  using Plan = stencil::guitest::PairPlan;
  stencil::gui::PairFollow::writeOn(true);
  if (plan.show) {
    host.show();
    guest.show();
  }
  if (plan.project.isEmpty()) {
    host.parts.sourceOpener.createBlankImage(QColor("#ffffff"), 200, 150);
  } else {
    host.loadImageWithLayout(QImage::fromData(stencil::guitest::pngOf(Qt::white)), stencil::guitest::layoutOf({}));
    host.projectHost.createLocalProject(QStringLiteral("%1 %2").arg(plan.project).arg(QDateTime::currentMSecsSinceEpoch()), false);
  }
  const QString id = host.projectHost.activeProjectId;
  if (sharedId) *sharedId = id;
  if (!linkPair(*host.pairing, *guest.pairing, plan.access, plan.secret)) return false;
  switch (plan.land) {
    case Plan::JOINED: return true;
    case Plan::IMAGE: return waitFor([&guest] { return guest.canvas->hasImage(); });
    case Plan::LINKED_IMAGE: return waitFor([&] { return guest.remote.session->getLink().id == id && guest.canvas->hasImage(); });
    case Plan::IMAGE_THEN_ADDRESS:
      return waitFor([&guest] { return guest.canvas->hasImage(); }) &&
             waitFor([&guest] { return guest.remote.session->getLink().address == guest.pairing->state().address; });
  }
  return false;
}
