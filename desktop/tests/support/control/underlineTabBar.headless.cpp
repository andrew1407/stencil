// Headless checks for support/control/UnderlineTabBar's hover (browser .oi-tab): the hand over a tab, not-allowed
// over a greyed one, the arrow over the slack; the strip wears the hovered tab's tip, and a tip changed under a
// resting pointer is worn on its next move.
#include "../../../src/support/control/UnderlineTabBar.hpp"
#include "tipContent.hpp"

#include <QApplication>
#include <QHoverEvent>
#include <QTest>

#include "../check.hpp"

using stencil::gui::UnderlineTabBar;

namespace {
  void hoverAt(QTabBar& bar, const QPoint& at, QEvent::Type type = QEvent::HoverMove) {
    QHoverEvent e(type, QPointF(at), QPointF(bar.mapToGlobal(at)), QPointF(at));
    QApplication::sendEvent(&bar, &e);
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  QWidget host;   // a child, as in a dialog: a window keeps its cursor attribute when unset
  UnderlineTabBar bar(&host);
  bar.addTab(QStringLiteral("Host"));
  bar.addTab(QStringLiteral("Join"));
  bar.setTabToolTip(0, QStringLiteral("Host a pairing"));
  bar.setTabToolTip(1, QStringLiteral("Join a pairing"));
  bar.setTabEnabled(1, false);
  bar.resize(bar.sizeHint().width() + 120, bar.sizeHint().height());
  host.resize(bar.size());
  host.show();
  check(QTest::qWaitForWindowExposed(&host), "the strip is on show");
  const QPoint onHost = bar.tabRect(0).center(), onJoin = bar.tabRect(1).center();
  const QPoint slack(bar.width() - 10, bar.height() / 2);
  const auto tipReads = [&bar](const QString& plain) {
    return bar.toolTip() == plain || bar.property(stencil::gui::PLAIN_TIP_PROPERTY).toString() == plain;
  };

  hoverAt(bar, slack, QEvent::HoverEnter);
  check(!bar.testAttribute(Qt::WA_SetCursor), "over the slack: no hand");
  hoverAt(bar, onHost);
  check(bar.cursor().shape() == Qt::PointingHandCursor && tipReads(QStringLiteral("Host a pairing")), "over a tab: the hand and its tip");
  hoverAt(bar, onHost + QPoint(2, 1));
  check(bar.cursor().shape() == Qt::PointingHandCursor, "a move within the tab keeps it");
  bar.setTabToolTip(0, QStringLiteral("Hosting: one guest"));
  hoverAt(bar, onHost + QPoint(3, 0));
  check(tipReads(QStringLiteral("Hosting: one guest")), "a tip changed under the pointer is worn on the next move");
  hoverAt(bar, onJoin);
  check(bar.cursor().shape() == Qt::ForbiddenCursor && tipReads(QStringLiteral("Join a pairing")), "over a greyed tab: not-allowed, and its tip");
  bar.setTabEnabled(1, true);
  hoverAt(bar, onJoin + QPoint(1, 0));
  check(bar.cursor().shape() == Qt::PointingHandCursor, "the same tab made live gives the hand on the next move");
  hoverAt(bar, slack);
  check(!bar.testAttribute(Qt::WA_SetCursor) && bar.toolTip().isEmpty(), "back over the slack: the arrow, no tip");
  return failures ? 1 : 0;
}
